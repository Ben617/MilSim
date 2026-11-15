#include "MilScenarioSubsystem.h"
#include "MilPreparedPositions.h"
#include "MilStructure.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldSubsystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilScenarioSettingsActor.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilSaveGame.h"
#include "MilUnitSubsystem.h"

bool UMilScenarioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UMilScenarioSubsystem::BuildScenario(const FMilScenarioSetup& InSetup, FString* OutError)
{
	const UMilMapInfo* Map = LoadObject<UMilMapInfo>(nullptr, *InSetup.MapInfo);
	if (!Map)
	{
		if (OutError)
		{
			*OutError = FString::Printf(TEXT("Karteninfo fehlt: %s"), *InSetup.MapInfo);
		}
		return false;
	}
	return BuildScenario(InSetup, *Map, OutError);
}

bool UMilScenarioSubsystem::BuildScenario(const FMilScenarioSetup& InSetup, const UMilMapInfo& Map, FString* OutError)
{
	auto Fail = [OutError](const FString& Message) { if (OutError) { *OutError = Message; } UE_LOG(LogMilSim, Warning, TEXT("Szenario: %s"), *Message); return false; };
	if (InSetup.Sides.Num() != 2)
	{
		return Fail(TEXT("genau zwei Seiten noetig"));
	}
	UWorld* World = GetWorld();
	UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
	UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
	UMilFormationSubsystem* FormationSubsystem = World->GetSubsystem<UMilFormationSubsystem>();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!Orgs)
	{
		return Fail(TEXT("Organisationssystem fehlt"));
	}
	Setup = InSetup;
	Zones = Map.Zones;
	// Weltgenerierung zur Laufzeit (W-M8): erst die Welt, dann die Kraefte - die Aufstellungsraeume kommen aus dem
	// Generator (die leere Grundkarte hat keine).
	if (InSetup.bGenerateWorld)
	{
		UMilWorldSubsystem* WorldSubsystem = World->GetSubsystem<UMilWorldSubsystem>();
		UMilGameInstance* GameInstance = Cast<UMilGameInstance>(World->GetGameInstance());
		UMilWorldDescription* Edited = GameInstance ? GameInstance->GetEditedWorld() : nullptr;
		FString Reason;
		FMilWorldGenReport Report;
		// Karteneditor (W-M9): eine im Menue bearbeitete Welt wird gebaut, sonst neu erzeugt
		const bool bWorldReady = Edited ? (WorldSubsystem && WorldSubsystem->Build(Edited, &Reason))
			: (WorldSubsystem && WorldSubsystem->GenerateAndBuild(MilSim::Scenario::MakeGenParams(InSetup.World), &Report, &Reason));
		if (!bWorldReady)
		{
			return Fail(FString::Printf(TEXT("Welt konnte nicht erzeugt werden: %s"), *Reason));
		}
		Zones.Reset();
		for (const FMilWorldZone& Zone : WorldSubsystem->GetZones())
		{
			FMilDeploymentZone Converted;
			Converted.Name = Zone.DisplayName.IsEmpty() ? FString::Printf(TEXT("Raum %d"), Zone.Side) : Zone.DisplayName.ToString();
			Converted.Side = FMath::Max(0, Zone.Side);
			Converted.Center = Zone.Center;
			// Front: Drehung des Raums (Karteneditor), sonst zur Kartenmitte
			const FVector2D ToCentre = WorldSubsystem->GetDescription()->Center - Zone.Center;
			Converted.FacingYaw = !FMath::IsNearlyZero(Zone.Yaw) ? Zone.Yaw
				: ToCentre.IsNearlyZero() ? 0.f : static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ToCentre.Y, ToCentre.X)));
			// Der Aufstellungsraum wird im eigenen System beschrieben: X = Tiefe (in Blickrichtung), Y = Breite.
			// Die Weltbeschreibung haelt die Ausdehnung dagegen in Weltachsen - bei Nord-Sued-Front also vertauscht.
			const bool bDepthAlongY = FMath::Abs(FMath::Cos(FMath::DegreesToRadians(Converted.FacingYaw))) < 0.5f;
			Converted.HalfExtent = bDepthAlongY ? FVector2D(Zone.Extent.Y, Zone.Extent.X) : Zone.Extent;
			if (Zone.Side >= 0)
			{
				Zones.Add(Converted);
			}
		}
		if (!Zones.ContainsByPredicate([](const FMilDeploymentZone& Z) { return Z.Side == 0; })
			|| !Zones.ContainsByPredicate([](const FMilDeploymentZone& Z) { return Z.Side == 1; }))
		{
			return Fail(TEXT("die erzeugte Welt hat keine zwei Aufstellungsraeume"));
		}
		// Das Navmesh entsteht erst um die neuen Bauwerke; der Aufbau der Kraefte projiziert ohnehin auf den Boden.
		UE_LOG(LogMilSim, Log, TEXT("Szenario: Welt erzeugt (%d Raeume aus dem Generator)"), Zones.Num());
	}
	ApplyOptions(Setup.Options);
	BuildPreparedPositions();
	int32 Spawned = 0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		SideOrgs[Side].Reset();
		const FMilScenarioSide& SideSetup = Setup.Sides[Side];
		const FMilDeploymentZone* Zone = FindZone(Side);
		if (!Zone)
		{
			return Fail(FString::Printf(TEXT("Karte %s ohne Aufstellungsraum fuer Seite %d"), *Map.DisplayName.ToString(), Side));
		}
		// Templates (Anzahl ausgerollt) und Platzbedarf; Reihenfolge nach Gattung (F1-M6): Kampftruppen vorn, Versorgung hinten
		TArray<const UMilOrgTemplate*> Templates;
		TArray<bool> Mounted;
		TArray<FVector2D> Footprints;
		TArray<FGameplayTag> Formations;
		TArray<bool> ExplicitFormations; // im Szenario ausdruecklich gewaehlt (sonst: Unterverbaende nebeneinander)
		TArray<int32> RowGroups;
		TArray<const FMilScenarioForce*> Sorted;
		for (const FMilScenarioForce& Force : SideSetup.Forces)
		{
			Sorted.Add(&Force);
		}
		TMap<const FMilScenarioForce*, const UMilOrgTemplate*> Resolved;
		for (const FMilScenarioForce* Force : Sorted)
		{
			FString Error;
			if (const UMilOrgTemplate* Template = MilSim::Scenario::ResolveTemplate(*Force, this, &Error))
			{
				Resolved.Add(Force, Template);
				if (Template->HasAnyFlags(RF_Transient))
				{
					CustomTemplates.Add(const_cast<UMilOrgTemplate*>(Template));
				}
			}
			else
			{
				UE_LOG(LogMilSim, Warning, TEXT("Szenario: %s"), *Error);
			}
		}
		Sorted.StableSort([&Resolved](const FMilScenarioForce& A, const FMilScenarioForce& B)
		{
			const UMilOrgTemplate* const* TA = Resolved.Find(&A);
			const UMilOrgTemplate* const* TB = Resolved.Find(&B);
			return (TA ? MilSim::Scenario::DeploymentOrder(**TA) : 9) < (TB ? MilSim::Scenario::DeploymentOrder(**TB) : 9);
		});
		for (const FMilScenarioForce* Force : Sorted)
		{
			const UMilOrgTemplate* const* Found = Resolved.Find(Force);
			if (!Found)
			{
				continue;
			}
			const UMilOrgTemplate* Template = *Found;
			// Platzbedarf: wenn moeglich aus den Formationsregeln gerechnet (genau), sonst aus der Gliederung geschaetzt
			FVector2D Footprint = FormationSubsystem ? FormationSubsystem->EstimateDeploymentFootprint(*Template) : FVector2D::ZeroVector;
			if (Footprint.IsNearlyZero())
			{
				Footprint = MilSim::Scenario::Footprint(*Template);
			}
			Footprint = FVector2D(FMath::Max(Footprint.X, 500.f), FMath::Max(Footprint.Y, 500.f));
			const bool bExplicitFormation = Force->Formation.IsValid();
			const FGameplayTag Formation = bExplicitFormation ? Force->Formation : MilSim::Scenario::DeploymentFormation(Template->Echelon);
			for (int32 k = 0; k < FMath::Max(1, Force->Count); ++k)
			{
				Templates.Add(Template);
				Mounted.Add(Force->bMounted);
				Footprints.Add(Footprint);
				Formations.Add(Formation);
				ExplicitFormations.Add(bExplicitFormation);
				RowGroups.Add(MilSim::Scenario::DeploymentOrder(*Template));
			}
		}
		// zusammenhaengend im Raum (F1-M1; Standardformationen und Platzierungsphase spaeter)
		TArray<FVector> Centers;
		MilSim::Scenario::LayoutContiguous(*Zone, Footprints, Centers, RowGroups);
		for (int32 k = 0; k < Templates.Num(); ++k)
		{
			FVector At = Centers[k];
			// Gelaendehoehe (W-M2/W-M8): auf einer erzeugten Welt gibt es beim Aufbau noch kein Navmesh - die Hoehe
			// kommt dann aus dem Hoehenfeld, sonst wie bisher aus der Navmesh-Projektion.
			const UMilWorldSubsystem* WorldHeights = World->GetSubsystem<UMilWorldSubsystem>();
			if (WorldHeights && WorldHeights->HasRelief())
			{
				At.Z = WorldHeights->GetHeightAt(At);
			}
			FNavLocation Projected;
			if (Navigation && Navigation->ProjectPointToNavigation(At, Projected, FVector(3000.f, 3000.f, 5000.f)))
			{
				At = Projected.Location;
			}
			const FTransform Transform(FRotator(0.f, Zone->FacingYaw, 0.f), At);
			const FMilOrgId Org = Orgs->SpawnFromTemplate(*Templates[k], SideSetup.Faction, Transform, 250.f);
			if (!Org.IsValid())
			{
				continue;
			}
			// Standardformation beim Aufstellen (F1-M6): eine im Szenario gewaehlte Form gilt fuer den obersten
			// Verband, sonst stellt jede Ebene ihre Unterverbaende nebeneinander auf (kein Zug wird aufgeteilt).
			if (ExplicitFormations[k])
			{
				Orgs->GetModelMutable().SetFormation(Org, Formations[k]);
			}
			else
			{
				MilSim::Scenario::ApplyDeploymentFormations(Orgs->GetModelMutable(), Org);
			}
			if (FormationSubsystem)
			{
				FormationSubsystem->SnapOrgToFormation(Org, Transform, UMilFormationSubsystem::DeploymentSpacingScale);
			}
			if (Mounted[k] && Crew)
			{
				Crew->MountImmediately(Org);
			}
			// Jede Einheit und jedes Fahrzeug auf die Gelaendehoehe setzen (die Formation verteilt sie in der Ebene)
			if (const UMilWorldSubsystem* Heights = World->GetSubsystem<UMilWorldSubsystem>(); Heights && Heights->HasRelief())
			{
				TArray<FMilUnitId> Units;
				Orgs->GetModel().CollectUnitsRecursive(Org, Units);
				FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
				for (const FMilUnitId Unit : Units)
				{
					if (FMilUnitTransform* UnitTransform = Store.FindTransformMutable(Unit))
					{
						UnitTransform->Location.Z = Heights->GetHeightAt(UnitTransform->Location);
					}
				}
				Store.CapturePreviousTransforms();
				TArray<FMilVehicleId> OrgVehicles;
				Orgs->GetModel().CollectVehiclesRecursive(Org, OrgVehicles);
				FMilVehicleStore& VStore = World->GetSubsystem<UMilVehicleSubsystem>()->GetStoreMutable();
				for (const FMilVehicleId Vehicle : OrgVehicles)
				{
					const int32 Index = VStore.IndexOf(Vehicle);
					if (Index != INDEX_NONE)
					{
						VStore.GetTransformsMutable()[Index].Location.Z = Heights->GetHeightAt(VStore.GetTransforms()[Index].Location);
					}
				}
			}
			SideOrgs[Side].Add(Org);
			++Spawned;
		}
	}
	bBuilt = true;
	bDecided = false;
	Winner = INDEX_NONE;
	VictoryTimer = 0.f;
	Elapsed = 0.f;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		InitialStrength[Side] = GetCurrentStrength(Side);
	}
	IssueAIOrders(Map);
	UE_LOG(LogMilSim, Log, TEXT("Szenario aufgebaut: %s, %d Verbaende (Blau %d Soldaten, Rot %d Soldaten)"), *Map.DisplayName.ToString(), Spawned,
		InitialStrength[0], InitialStrength[1]);
	if (Setup.Options.bPlacementPhase)
	{
		BeginPlacementPhase();
	}
	return true;
}

void UMilScenarioSubsystem::ApplyOptions(const FMilScenarioOptions& Options)
{
	AMilScenarioSettingsActor* Settings = const_cast<AMilScenarioSettingsActor*>(AMilScenarioSettingsActor::Find(GetWorld()));
	if (!Settings)
	{
		Settings = GetWorld()->SpawnActor<AMilScenarioSettingsActor>();
	}
	if (Settings)
	{
		Settings->bCommandDelay = Options.bCommandDelay;
		Settings->bWounding = Options.bWounding;
		Settings->bAntiPersonnelMines = Options.bAntiPersonnelMines;
		Settings->WindDirectionYaw = Options.WindDirectionYaw;
		Settings->WindSpeed = Options.WindSpeed;
	}
}

void UMilScenarioSubsystem::IssueAIOrders(const UMilMapInfo& Map)
{
	UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>();
	const FMilOrganizationModel& Model = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
	const FMilUnitStore& Store = GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	for (int32 Side = 0; Side < 2 && Commands; ++Side)
	{
		const EMilScenarioAIOrder Order = Setup.Sides[Side].AIOrder;
		const FMilDeploymentZone* Enemy = FindZone(1 - Side);
		if (Order == EMilScenarioAIOrder::None)
		{
			continue;
		}
		for (const FMilOrgId Org : SideOrgs[Side])
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Org, Units);
			FVector Center;
			if (Units.IsEmpty() || !Store.ComputeCentroid(Units, Center))
			{
				continue;
			}
			FMilCommandRequest Request;
			Request.IssuerFaction = Setup.Sides[Side].Faction;
			Request.Units = Units;
			if (Order == EMilScenarioAIOrder::Attack && Enemy)
			{
				Request.CommandType = MilSimTags::Command_Assault;
				Request.TargetLocation = FVector(Enemy->Center.X, Enemy->Center.Y, Center.Z);
			}
			else
			{
				Request.CommandType = MilSimTags::Command_Defend;
				Request.TargetLocation = Center;
			}
			Commands->SubmitRequest(Request);
		}
	}
}

void UMilScenarioSubsystem::BeginPlacementPhase()
{
	if (bPlacementPhase || !bBuilt)
	{
		return;
	}
	bPlacementPhase = true;
	if (UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>())
	{
		Simulation->SetTimeScale(0.f); // Simulation haelt an, die Kamera bleibt bedienbar
	}
	UE_LOG(LogMilSim, Log, TEXT("Aufstellungsphase: Verbaende koennen im eigenen Raum versetzt werden"));
}

void UMilScenarioSubsystem::EndPlacementPhase()
{
	if (!bPlacementPhase)
	{
		return;
	}
	bPlacementPhase = false;
	if (UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>())
	{
		Simulation->SetTimeScale(1.f);
	}
	UE_LOG(LogMilSim, Log, TEXT("Aufstellungsphase beendet, Gefecht beginnt"));
}

FMilOrgId UMilScenarioSubsystem::FindForceOf(FMilUnitId Unit, int32* OutSide) const
{
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	if (!Orgs)
	{
		return FMilOrgId();
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (const FMilOrgId Org : SideOrgs[Side])
		{
			TArray<FMilUnitId> Units;
			Orgs->GetModel().CollectUnitsRecursive(Org, Units);
			if (Units.Contains(Unit))
			{
				if (OutSide)
				{
					*OutSide = Side;
				}
				return Org;
			}
		}
	}
	return FMilOrgId();
}

FMilOrgId UMilScenarioSubsystem::FindForceOfVehicle(FMilVehicleId Vehicle, int32* OutSide) const
{
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	if (!Orgs || !Vehicle.IsValid())
	{
		return FMilOrgId();
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (const FMilOrgId Org : SideOrgs[Side])
		{
			TArray<FMilVehicleId> Vehicles;
			Orgs->GetModel().CollectVehiclesRecursive(Org, Vehicles);
			if (Vehicles.Contains(Vehicle))
			{
				if (OutSide)
				{
					*OutSide = Side;
				}
				return Org;
			}
		}
	}
	return FMilOrgId();
}

bool UMilScenarioSubsystem::MoveForce(FMilOrgId Org, const FVector& Location, float Yaw, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	if (!bPlacementPhase)
	{
		return Fail(TEXT("keine Aufstellungsphase"));
	}
	const int32 Side = SideOrgs[0].Contains(Org) ? 0 : SideOrgs[1].Contains(Org) ? 1 : INDEX_NONE;
	if (Side != 0)
	{
		return Fail(TEXT("kein eigener Verband der Aufstellung"));
	}
	const FMilDeploymentZone* Zone = FindZone(0);
	if (!Zone)
	{
		return Fail(TEXT("kein Aufstellungsraum"));
	}
	const FTransform Frame(FRotator(0.f, Zone->FacingYaw, 0.f), FVector(Zone->Center.X, Zone->Center.Y, 0.f));
	const FVector Local = Frame.InverseTransformPosition(Location);
	if (FMath::Abs(Local.X) > Zone->HalfExtent.X || FMath::Abs(Local.Y) > Zone->HalfExtent.Y)
	{
		return Fail(TEXT("ausserhalb des eigenen Aufstellungsraums"));
	}
	FVector At = Location;
	FNavLocation Projected;
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		Navigation && Navigation->ProjectPointToNavigation(Location, Projected, FVector(3000.f, 3000.f, 5000.f)))
	{
		At = Projected.Location;
	}
	if (UMilFormationSubsystem* FormationSubsystem = GetWorld()->GetSubsystem<UMilFormationSubsystem>())
	{
		FormationSubsystem->SnapOrgToFormation(Org, FTransform(FRotator(0.f, Yaw, 0.f), At));
	}
	if (UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>())
	{
		Crew->MountImmediately(Org); // Besatzungen und Aufgesessene stehen wieder an ihren Fahrzeugen
	}
	return true;
}

int32 UMilScenarioSubsystem::GetCurrentStrength(int32 Side) const
{
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!Orgs || !Units)
	{
		return 0;
	}
	int32 Count = 0;
	for (const FMilOrgId Org : SideOrgs[FMath::Clamp(Side, 0, 1)])
	{
		TArray<FMilUnitId> OrgUnits;
		Orgs->GetModel().CollectUnitsRecursive(Org, OrgUnits);
		for (const FMilUnitId Unit : OrgUnits)
		{
			Count += Units->GetStore().CanAct(Unit) ? 1 : 0;
		}
	}
	return Count;
}

void UMilScenarioSubsystem::Tick(float DeltaTime)
{
	if (!bBuilt || bDecided || bPlacementPhase || GetWorld()->IsPaused())
	{
		return;
	}
	VictoryTimer += DeltaTime;
	if (VictoryTimer >= 1.f)
	{
		VictoryTimer = 0.f;
		EvaluateVictory();
	}
}

void UMilScenarioSubsystem::EvaluateVictory()
{
	if (!bBuilt || bDecided)
	{
		return;
	}
	if (const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>())
	{
		Elapsed = static_cast<float>(Simulation->GetSimulatedSteps()) / FMath::Max(1.f, GetDefault<UMilSimSettings>()->SimulationRate);
	}
	const FMilScenarioOptions& Options = Setup.Options;
	float Remaining[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Remaining[Side] = InitialStrength[Side] > 0 ? static_cast<float>(GetCurrentStrength(Side)) / InitialStrength[Side] : 1.f;
	}
	if (Options.Victory == EMilVictoryCondition::Annihilate)
	{
		const bool bBlueBroken = InitialStrength[0] > 0 && Remaining[0] < Options.VictoryStrengthFraction;
		const bool bRedBroken = InitialStrength[1] > 0 && Remaining[1] < Options.VictoryStrengthFraction;
		if (bBlueBroken || bRedBroken)
		{
			bDecided = true;
			Winner = bBlueBroken && bRedBroken ? INDEX_NONE : (bRedBroken ? 0 : 1);
		}
	}
	else if (Options.Victory == EMilVictoryCondition::TimeLimit && Elapsed >= Options.TimeLimitMinutes * 60.f)
	{
		bDecided = true;
		Winner = FMath::IsNearlyEqual(Remaining[0], Remaining[1], 0.01f) ? INDEX_NONE : (Remaining[0] > Remaining[1] ? 0 : 1);
	}
	if (bDecided)
	{
		UE_LOG(LogMilSim, Log, TEXT("Szenario entschieden: %s"), *GetResultText());
	}
}

FString UMilScenarioSubsystem::GetResultText() const
{
	const FString Outcome = !bDecided ? TEXT("Gefecht laeuft") : Winner == 0 ? TEXT("Sieg") : Winner == 1 ? TEXT("Niederlage") : TEXT("Unentschieden");
	const int32 Minutes = FMath::FloorToInt(Elapsed / 60.f), Seconds = FMath::FloorToInt(Elapsed) % 60;
	return FString::Printf(TEXT("%s nach %d:%02d min - Blau %d von %d kampffaehig, Rot %d von %d kampffaehig"), *Outcome, Minutes, Seconds,
		GetCurrentStrength(0), InitialStrength[0], GetCurrentStrength(1), InitialStrength[1]);
}

// ------------------------------------------------------------------------------------------------ Spielinstanz

bool UMilGameInstance::StartScenario(const FMilScenarioSetup& InSetup, FString* OutError)
{
	const UMilMapInfo* Map = LoadObject<UMilMapInfo>(nullptr, *InSetup.MapInfo);
	if (!Map || Map->MapPackage.IsEmpty())
	{
		if (OutError)
		{
			*OutError = TEXT("Karte fehlt");
		}
		return false;
	}
	PendingSetup = InSetup;
	bHasSetup = true;
	MilSim::Scenario::SaveSetup(InSetup, LastSetupName); // Schnellstart
	UGameplayStatics::OpenLevel(this, FName(*Map->MapPackage));
	return true;
}

bool UMilGameInstance::RestartScenario()
{
	return bHasSetup && StartScenario(FMilScenarioSetup(PendingSetup));
}

void UMilGameInstance::ReturnToMenu()
{
	bHasSetup = false;
	PendingLoadSlot.Reset();
	UGameplayStatics::OpenLevel(this, FName(MenuMap));
}

bool UMilGameInstance::LoadGame(const FString& SlotName, FString* OutError)
{
	const UMilSaveGame* Save = Cast<UMilSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Save)
	{
		if (OutError) { *OutError = TEXT("Spielstand nicht lesbar"); }
		return false;
	}
	if (Save->MapPackage.IsEmpty())
	{
		if (OutError) { *OutError = TEXT("Spielstand nennt keine Karte"); }
		return false;
	}
	if (Save->FormatVersion > UMilSaveGame::CurrentFormatVersion)
	{
		if (OutError) { *OutError = TEXT("Spielstand stammt aus einer neueren Fassung"); }
		return false;
	}
	// Keine Aufstellung aufbauen - der Spielstand bringt Kraefte, Welt und Szenario selbst mit.
	bHasSetup = false;
	PendingLoadSlot = SlotName;
	UE_LOG(LogMilSim, Log, TEXT("Spielstand \"%s\" wird geladen, Karte %s"), *SlotName, *Save->MapPackage);
	UGameplayStatics::OpenLevel(this, FName(*Save->MapPackage));
	return true;
}

bool UMilGameInstance::ShouldBuildIn(const UWorld* World, bool* bOutSuppressSpawners) const
{
	if (!bHasSetup || !World)
	{
		return false;
	}
	const UMilMapInfo* Map = LoadObject<UMilMapInfo>(nullptr, *PendingSetup.MapInfo);
	if (!Map)
	{
		return false;
	}
	const FString WorldPackage = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	const bool bMatch = WorldPackage == Map->MapPackage;
	if (bOutSuppressSpawners)
	{
		*bOutSuppressSpawners = bMatch && Map->bSuppressMapSpawners;
	}
	return bMatch;
}

float UMilScenarioSubsystem::SeaStateSpeedFactor(float WeightTons) const
{
	// Entscheidung CONCEPT_SEA.md Paragraph 9 Nr. 2: ruhig 1,0 / mittel 0,85 / rau 0,6 - und kleine Boote staerker
	// betroffen als grosse Schiffe. Ab 500 t gilt der Grundwert, ein 2-t-Schlauchboot verliert noch einmal die
	// Haelfte des Abzugs.
	const float Base = Setup.Options.SeaState == EMilSeaState::Rough ? 0.6f
		: Setup.Options.SeaState == EMilSeaState::Moderate ? 0.85f : 1.f;
	if (Base >= 1.f)
	{
		return 1.f;
	}
	const float Small = 1.f - FMath::Clamp(WeightTons / 500.f, 0.f, 1.f);	// 1 = winziges Boot, 0 = grosses Schiff
	return FMath::Clamp(Base - (1.f - Base) * 0.5f * Small, 0.2f, 1.f);
}

void UMilScenarioSubsystem::CaptureState(FMilSavedScenario& Out) const
{
	Out.bBuilt = bBuilt;
	Out.Elapsed = Elapsed;
	Out.bDecided = bDecided;
	Out.Winner = Winner;
	Out.InitialStrengthBlue = InitialStrength[0];
	Out.InitialStrengthRed = InitialStrength[1];
	Out.OrgsBlue = SideOrgs[0];
	Out.OrgsRed = SideOrgs[1];
	Out.Zones = Zones;
}

void UMilScenarioSubsystem::RestoreState(const FMilSavedScenario& In)
{
	bBuilt = In.bBuilt;
	Elapsed = In.Elapsed;
	bDecided = In.bDecided;
	Winner = In.Winner;
	InitialStrength[0] = In.InitialStrengthBlue;
	InitialStrength[1] = In.InitialStrengthRed;
	SideOrgs[0] = In.OrgsBlue;
	SideOrgs[1] = In.OrgsRed;
	Zones = In.Zones;
	// Die Platzierungsphase ist nach dem Laden vorbei: Ein Spielstand haelt ein laufendes Gefecht, kein Aufstellen.
	bPlacementPhase = false;
	VictoryTimer = 0.f;
}

void UMilScenarioSubsystem::BuildPreparedPositions()
{
	// KE-M5: vorbereitete Stellungen je Seite im eigenen Aufstellungsraum, reproduzierbar aus dem Startwert der Welt
	UWorld* World = GetWorld();
	UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	if (!WorldSubsystem)
	{
		return;
	}
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	MilSim::Prepared::FKit Kit;
	Kit.Trench = Settings->PreparedTrench.LoadSynchronous();
	Kit.FightPosition = Settings->PreparedFightPosition.LoadSynchronous();
	Kit.Dugout = Settings->PreparedDugout.LoadSynchronous();
	Kit.Obstacle = Settings->PreparedObstacle.LoadSynchronous();
	FVector2D Rear[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
	TArray<FMilWorldFortification> Fortifications;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FMilDeploymentZone* Zone = FindZone(Side);
		if (!Zone)
		{
			continue;
		}
		Rear[Side] = Zone->Center;
		const int32 Level = static_cast<int32>(Setup.Sides[Side].PreparedPositions);
		MilSim::Prepared::Generate(Zone->Center, Zone->HalfExtent, Zone->FacingYaw, Level, Setup.World.Seed, Side, Kit, Fortifications);
	}
	if (Fortifications.IsEmpty())
	{
		return;
	}
	const int32 Placed = WorldSubsystem->PlaceFortifications(Fortifications, {}, Rear[0], Rear[1], (Rear[0] + Rear[1]) * 0.5);
	UE_LOG(LogMilSim, Log, TEXT("Szenario: vorbereitete Stellungen Blau %d, Rot %d - %d Bauwerke"),
		static_cast<int32>(Setup.Sides[0].PreparedPositions), static_cast<int32>(Setup.Sides[1].PreparedPositions), Placed);
}
