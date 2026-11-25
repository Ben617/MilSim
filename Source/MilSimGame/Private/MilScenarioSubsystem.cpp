#include "MilScenarioSubsystem.h"
#include "MilBattleGateway.h"
#include "MilPreparedPositions.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDefinition.h"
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
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "MilControlMeasureSubsystem.h"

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
	ResetBattleInitialState();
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
	if (InSetup.BattleZones.ContainsByPredicate([](const FMilDeploymentZone& Z) { return Z.Side == 0; })
		&& InSetup.BattleZones.ContainsByPredicate([](const FMilDeploymentZone& Z) { return Z.Side == 1; }))
	{
		Zones = InSetup.BattleZones;
	}
	ApplyOptions(Setup.Options);
	BuildPreparedPositions();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FortBudget[Side] = static_cast<float>(FMath::Max(0, Setup.Sides[Side].FortificationPoints));
	}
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
		TArray<FName> OriginIds;	// Kapitel GS: Herkunft auf der Weltkarte
		TArray<bool> HasBattlePositions;
		TArray<FVector2D> BattlePositions;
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
				OriginIds.Add(k == 0 ? Force->OriginId : NAME_None);
				HasBattlePositions.Add(k == 0 && Force->bHasBattlePosition);
				BattlePositions.Add(Force->BattlePosition);
				Footprints.Add(Footprint);
				Formations.Add(Formation);
				ExplicitFormations.Add(bExplicitFormation);
				RowGroups.Add(MilSim::Scenario::DeploymentOrder(*Template));
			}
		}
		// zusammenhaengend im Raum (F1-M1; Standardformationen und Platzierungsphase spaeter)
		TArray<FVector> Centers;
		MilSim::Scenario::LayoutContiguous(*Zone, Footprints, Centers, RowGroups);
		for (int32 k = 0; k < Centers.Num() && k < HasBattlePositions.Num(); ++k)
		{
			if (HasBattlePositions[k])
			{
				Centers[k].X = BattlePositions[k].X;
				Centers[k].Y = BattlePositions[k].Y;
			}
		}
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
				// Spieltest 2026-11-16 ("manche Einheiten spawnen an Orten, von denen sie mit Fahrzeugen nicht wegkommen"):
				// Landfahrzeuge nicht auf Wasser bzw. an einen Hang, den ihr Fahrgestell nicht schafft - sonst gibt der
				// Fahrbefehl gleich am Start auf ("kein Weg an Wasser bzw. Hang vorbei"). Naechster befahrbarer Punkt in
				// Ringen bis 200 m; die Ecken des Fahrzeugs (3 m) zaehlen mit.
				static const FGameplayTag WaterTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
				auto Drivable = [Heights](const FVector& At, const UMilVehicleDefinition& Def)
				{
					const float Limit = Def.Movement.MaxSlopeDegrees * 0.8f;
					for (const FVector2D Offset : { FVector2D(0.0, 0.0), FVector2D(300.0, 0.0), FVector2D(-300.0, 0.0), FVector2D(0.0, 300.0), FVector2D(0.0, -300.0) })
					{
						const FVector P(At.X + Offset.X, At.Y + Offset.Y, 0.f);
						if (!Heights->GetDescription()->Contains(P) || Heights->GetSurfaceAt(P) == WaterTag || Heights->GetSlopeDegreesAt(P) > Limit)
						{
							return false;
						}
					}
					return true;
				};
				int32 Moved = 0;
				for (const FMilVehicleId Vehicle : OrgVehicles)
				{
					const int32 Index = VStore.IndexOf(Vehicle);
					if (Index == INDEX_NONE)
					{
						continue;
					}
					FVector& Location = VStore.GetTransformsMutable()[Index].Location;
					const UMilVehicleDefinition* Def = VStore.GetDefinitions()[Index];
					if (Def && Def->Category == EMilVehicleCategory::Land && Heights->GetDescription() && !Drivable(Location, *Def))
					{
						bool bFound = false;
						for (float Radius = 1000.f; Radius <= 20000.f && !bFound; Radius += 1000.f)
						{
							const int32 Steps = FMath::Max(8, FMath::CeilToInt(2.f * PI * Radius / 1000.f));
							for (int32 Step = 0; Step < Steps && !bFound; ++Step)
							{
								const float Angle = 2.f * PI * Step / Steps;
								const FVector Candidate = Location + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;
								if (Drivable(Candidate, *Def))
								{
									Location = Candidate;
									bFound = true;
									++Moved;
								}
							}
						}
					}
					Location.Z = Heights->GetHeightAt(Location);
				}
				if (Moved > 0)
				{
					UE_LOG(LogMilSim, Log, TEXT("Aufstellung: %d Fahrzeuge von Wasser bzw. zu steilem Hang auf befahrbaren Grund versetzt"), Moved);
				}
			}
			if (!OriginIds[k].IsNone())
			{
				Orgs->GetModelMutable().SetOrgOriginId(Org, OriginIds[k]);
			}
			SideOrgs[Side].Add(Org);
			++Spawned;
		}
	}
	if (UMilControlMeasureSubsystem* Measures = World->GetSubsystem<UMilControlMeasureSubsystem>())
	{
		for (const FMilScenarioBattleObjective& Objective : Setup.BattleObjectives)
		{
			const FGameplayTag Faction = Setup.Sides.IsValidIndex(Objective.HeldBySide)
				? Setup.Sides[Objective.HeldBySide].Faction : FGameplayTag();
			Measures->Add(EMilControlMeasureType::Objective, Faction, { Objective.Position }, -1.f,
				Objective.ObjectiveId.ToString());
		}
	}
	// GS-M3: Eine Weltkartenanfrage beschreibt den tatsaechlichen Ist-Bestand. Erst jetzt existieren die
	// Template-Entitaeten; vor Anfangsstaerke und KI werden sie deshalb gekuerzt und initialisiert.
	if (UMilGameInstance* GameInstance = Cast<UMilGameInstance>(World->GetGameInstance()); GameInstance && GameInstance->HasBattleRequest())
	{
		const int32 RequestSides[2] = { GameInstance->GetRequestSideOf(0), GameInstance->GetRequestSideOf(1) };
		TArray<FString> Problems;
		if (!MilSim::BattleGateway::ApplyInitialState(GameInstance->GetBattleRequest(), *this, RequestSides, Problems))
		{
			return Fail(FString::Printf(TEXT("Ist-Staerke konnte nicht gesetzt werden: %s"), *FString::Join(Problems, TEXT("; "))));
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
	else
	{
		// KE-M6: ohne Aufstellungsphase bauen beide Seiten ihr Budget selbst aus und besetzen
		AutoFortify(0);
		AutoFortify(1);
		OccupyFortifications();
	}
	return true;
}

void UMilScenarioSubsystem::ResetBattleInitialState()
{
	BattlePersonnelCategories.Reset();
	BattleSystemCategories.Reset();
	BattleInitiallyDamagedSystems.Reset();
	BattleInitialSupply.Reset();
	BattleInitialExperience.Reset();
}

FName UMilScenarioSubsystem::GetBattlePersonnelCategory(FMilUnitId Unit) const
{
	const FName* Found = BattlePersonnelCategories.Find(Unit);
	return Found ? *Found : NAME_None;
}

FName UMilScenarioSubsystem::GetBattleSystemCategory(FMilVehicleId Vehicle) const
{
	const FName* Found = BattleSystemCategories.Find(Vehicle);
	return Found ? *Found : NAME_None;
}

void UMilScenarioSubsystem::SetBattleInitialSupply(FName FormationId, FName ResourceId, double Amount)
{
	BattleInitialSupply.Add(FormationId.ToString() + TEXT("|") + ResourceId.ToString(), FMath::Max(0.0, Amount));
}

double UMilScenarioSubsystem::GetBattleInitialSupply(FName FormationId, FName ResourceId) const
{
	const double* Found = BattleInitialSupply.Find(FormationId.ToString() + TEXT("|") + ResourceId.ToString());
	return Found ? *Found : 0.0;
}

float UMilScenarioSubsystem::GetBattleInitialExperience(FName FormationId) const
{
	const float* Found = BattleInitialExperience.Find(FormationId);
	return Found ? *Found : 0.f;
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
	// KE-M6: Die KI-Seite baut erst jetzt (der Spieler sieht ihre Stellungen nicht beim Aufstellen); eine vom Spieler
	// gefuehrte Seite mit KI-Auftrag ebenso. Danach besetzen alle ihre Stellungen.
	AutoFortify(1);
	if (Setup.Sides[0].AIOrder != EMilScenarioAIOrder::None)
	{
		AutoFortify(0);
	}
	OccupyFortifications();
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

bool UMilGameInstance::StartBattle(const FMilBattleRequest& Request, FString* OutError)
{
	FMilScenarioSetup Setup;
	TArray<FString> Problems;
	int32 Sides[2] = { 0, 1 };
	if (!MilSim::BattleGateway::MakeSetup(Request, Setup, Problems, Sides))
	{
		if (OutError)
		{
			*OutError = FString::Join(Problems, TEXT("; "));
		}
		UE_LOG(LogMilSim, Warning, TEXT("Gefechtsanfrage %s abgelehnt: %s"), *Request.RequestId.ToString(), *FString::Join(Problems, TEXT("; ")));
		return false;
	}
	BattleRequest = MakeShared<FMilBattleRequest>(Request);
	bHasBattleRequest = true;
	BattleResult.Reset();
	bHasBattleResult = false;
	BattleResultPath.Reset();
	bHasReturnedBattleResult = false;
	RequestSides[0] = Sides[0];
	RequestSides[1] = Sides[1];
	SetEditedWorld(nullptr);
	UE_LOG(LogMilSim, Log, TEXT("Gefechtsanfrage %s (Paket %s): %d Kraefte Blau, %d Kraefte Rot"), *Request.RequestId.ToString(),
		*Request.PackageId.ToString(), Setup.Sides[0].Forces.Num(), Setup.Sides[1].Forces.Num());
	return StartScenario(Setup, OutError);
}

const FMilBattleRequest& UMilGameInstance::GetBattleRequest() const
{
	static const FMilBattleRequest Empty;
	return BattleRequest.IsValid() ? *BattleRequest : Empty;
}

const FMilBattleResult& UMilGameInstance::GetBattleResult() const
{
	static const FMilBattleResult Empty;
	return BattleResult.IsValid() ? *BattleResult : Empty;
}

void UMilGameInstance::RestoreBattleContext(const FMilBattleRequest& Request, int32 SideBlue, int32 SideRed)
{
	BattleRequest = MakeShared<FMilBattleRequest>(Request);
	bHasBattleRequest = true;
	RequestSides[0] = FMath::Clamp(SideBlue, 0, 1);
	RequestSides[1] = FMath::Clamp(SideRed, 0, 1);
	BattleResult.Reset();
	bHasBattleResult = false;
	BattleResultPath.Reset();
	bHasReturnedBattleResult = false;
}

void UMilGameInstance::ConsumeReturnedBattleResult()
{
	bHasReturnedBattleResult = false;
	bHasBattleRequest = false;
	bHasBattleResult = false;
	BattleResult.Reset();
	BattleResultPath.Reset();
	BattleRequest.Reset();
}

bool UMilGameInstance::CompleteBattle(const UMilScenarioSubsystem& Scenario, EMilBattleEndReason EndReason,
	FString* OutError, int32 WinningScenarioSide)
{
	if (bHasBattleResult)
	{
		return true; // idempotent: Siegbedingung, Ergebnisfenster und Menueknopf duerfen denselben Abschluss anfordern
	}
	if (!bHasBattleRequest || !BattleRequest.IsValid())
	{
		if (OutError) { *OutError = TEXT("Kein Gefecht der Weltkarte aktiv"); }
		return false;
	}
	TArray<FString> Problems;
	FMilBattleResult Result;
	if (!MilSim::BattleGateway::BuildResult(*BattleRequest, Scenario, RequestSides, EndReason, Result, Problems, WinningScenarioSide))
	{
		if (OutError) { *OutError = FString::Join(Problems, TEXT("; ")); }
		UE_LOG(LogMilSim, Error, TEXT("Gefechtsresultat %s konnte nicht erzeugt werden: %s"),
			*BattleRequest->RequestId.ToString(), *FString::Join(Problems, TEXT("; ")));
		return false;
	}
	FString Json;
	FString SafeId = BattleRequest->RequestId.ToString();
	for (TCHAR& Character : SafeId)
	{
		if (!FChar::IsAlnum(Character) && Character != TEXT('-') && Character != TEXT('_')) { Character = TEXT('_'); }
	}
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Battles");
	IFileManager::Get().MakeDirectory(*Folder, true);
	BattleResultPath = Folder / FString::Printf(TEXT("BattleResult_%s.json"), *SafeId);
	if (!MilSim::BattleContract::ToJson(Result, Json) || !FFileHelper::SaveStringToFile(Json, *BattleResultPath))
	{
		if (OutError) { *OutError = FString::Printf(TEXT("Ergebnisdatei konnte nicht geschrieben werden: %s"), *BattleResultPath); }
		BattleResultPath.Reset();
		return false;
	}
	BattleResult = MakeShared<FMilBattleResult>(MoveTemp(Result));
	bHasBattleResult = true;
	UE_LOG(LogMilSim, Log, TEXT("Gefechtsresultat gespeichert: %s"), *BattleResultPath);
	return true;
}

bool UMilGameInstance::RestartScenario()
{
	BattleResult.Reset();
	bHasBattleResult = false;
	BattleResultPath.Reset();
	bHasReturnedBattleResult = false;
	return bHasSetup && StartScenario(FMilScenarioSetup(PendingSetup));
}

void UMilGameInstance::ReturnToMenu()
{
	if (bHasBattleRequest && !bHasBattleResult)
	{
		if (const UWorld* World = GetWorld())
		{
			if (const UMilScenarioSubsystem* Scenario = World->GetSubsystem<UMilScenarioSubsystem>(); Scenario && Scenario->IsBuilt())
			{
				FString Error;
				if (!CompleteBattle(*Scenario, EMilBattleEndReason::Aborted, &Error, 1))
				{
					UE_LOG(LogMilSim, Warning, TEXT("Abgebrochenes Gefecht ohne Ergebnis: %s"), *Error);
				}
			}
		}
	}
	bHasSetup = false;
	bHasBattleRequest = false;
	if (bHasBattleResult && BattleRequest.IsValid())
	{
		bHasReturnedBattleResult = true;
	}
	else
	{
		BattleRequest.Reset();
		bHasReturnedBattleResult = false;
	}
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
	if (!Save->BattleRequestJson.IsEmpty())
	{
		FMilBattleRequest Request;
		FString ContractError;
		if (!MilSim::BattleContract::FromJson(Save->BattleRequestJson, Request, &ContractError))
		{
			if (OutError) { *OutError = FString::Printf(TEXT("Gefechtsanfrage im Spielstand ist ungueltig: %s"), *ContractError); }
			return false;
		}
		RestoreBattleContext(Request, Save->BattleRequestSideBlue, Save->BattleRequestSideRed);
	}
	else
	{
		bHasBattleRequest = false;
		BattleRequest.Reset();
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
	Out.BattlePersonnelCategories.Reset();
	for (const TPair<FMilUnitId, FName>& Pair : BattlePersonnelCategories)
	{
		FMilSavedBattlePersonnelCategory& Entry = Out.BattlePersonnelCategories.AddDefaulted_GetRef();
		Entry.Unit = Pair.Key;
		Entry.CategoryId = Pair.Value;
	}
	Out.BattleSystemCategories.Reset();
	for (const TPair<FMilVehicleId, FName>& Pair : BattleSystemCategories)
	{
		FMilSavedBattleSystemCategory& Entry = Out.BattleSystemCategories.AddDefaulted_GetRef();
		Entry.Vehicle = Pair.Key;
		Entry.SystemId = Pair.Value;
		Entry.bInitiallyDamaged = BattleInitiallyDamagedSystems.Contains(Pair.Key);
	}
	Out.BattleSupplyBaselines.Reset();
	for (const TPair<FString, double>& Pair : BattleInitialSupply)
	{
		FString Formation, Resource;
		if (Pair.Key.Split(TEXT("|"), &Formation, &Resource))
		{
			FMilSavedBattleSupplyBaseline& Entry = Out.BattleSupplyBaselines.AddDefaulted_GetRef();
			Entry.FormationId = FName(*Formation);
			Entry.ResourceId = FName(*Resource);
			Entry.Amount = Pair.Value;
		}
	}
	Out.BattleExperienceBaselines.Reset();
	for (const TPair<FName, float>& Pair : BattleInitialExperience)
	{
		FMilSavedBattleExperienceBaseline& Entry = Out.BattleExperienceBaselines.AddDefaulted_GetRef();
		Entry.FormationId = Pair.Key;
		Entry.Value = Pair.Value;
	}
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
	ResetBattleInitialState();
	for (const FMilSavedBattlePersonnelCategory& Entry : In.BattlePersonnelCategories)
	{
		BattlePersonnelCategories.Add(Entry.Unit, Entry.CategoryId);
	}
	for (const FMilSavedBattleSystemCategory& Entry : In.BattleSystemCategories)
	{
		BattleSystemCategories.Add(Entry.Vehicle, Entry.SystemId);
		if (Entry.bInitiallyDamaged) { BattleInitiallyDamagedSystems.Add(Entry.Vehicle); }
	}
	for (const FMilSavedBattleSupplyBaseline& Entry : In.BattleSupplyBaselines)
	{
		SetBattleInitialSupply(Entry.FormationId, Entry.ResourceId, Entry.Amount);
	}
	for (const FMilSavedBattleExperienceBaseline& Entry : In.BattleExperienceBaselines)
	{
		BattleInitialExperience.Add(Entry.FormationId, Entry.Value);
	}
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

// ---------------------------------------------------------------- KE-M6: Befestigen in der Aufstellungsphase

float UMilScenarioSubsystem::FortCost(const UMilStructureDefinition& Definition)
{
	return FMath::Max(1.f, FMath::RoundToFloat(Definition.BuildWork / 60.f));
}

float UMilScenarioSubsystem::FortCost(const UMilStructureDefinition& Definition, TConstArrayView<FVector> Points) const
{
	if (Points.Num() < 2)
	{
		return FortCost(Definition);
	}
	const UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	if (!Engineering)
	{
		return FortCost(Definition);
	}
	TArray<FMilLineSegment> Segments;
	Engineering->PlanStructureLine(Definition, Points, Points[0], false, Segments);
	float Cost = 0.f;
	for (const FMilLineSegment& Segment : Segments)
	{
		Cost += FortCost(Segment.Definition ? *Segment.Definition : Definition);
	}
	return Cost;
}

bool UMilScenarioSubsystem::PlaceFortification(int32 Side, const UMilStructureDefinition& Definition, TConstArrayView<FVector> Points, float Yaw,
	FString* OutReason, float* OutCost, bool bOutsidePhase)
{
	auto Fail = [OutReason](const FString& Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	if (Side != 0 && Side != 1)
	{
		return Fail(TEXT("keine Seite"));
	}
	if (!bPlacementPhase && !bOutsidePhase)
	{
		return Fail(TEXT("keine Aufstellungsphase"));
	}
	if (Points.IsEmpty() || Definition.bTunnel)
	{
		return Fail(TEXT("diese Befestigung laesst sich hier nicht setzen"));
	}
	const bool bLine = UMilEngineeringSubsystem::IsLineStructure(Definition);
	if (bLine && Points.Num() < 2)
	{
		return Fail(TEXT("eine Linie braucht Anfang und Ende"));
	}
	const FMilDeploymentZone* Zone = FindZone(Side);
	if (!Zone)
	{
		return Fail(TEXT("kein Aufstellungsraum"));
	}
	const FTransform Frame(FRotator(0.f, Zone->FacingYaw, 0.f), FVector(Zone->Center.X, Zone->Center.Y, 0.f));
	for (const FVector& Point : Points)
	{
		const FVector Local = Frame.InverseTransformPosition(Point);
		if (FMath::Abs(Local.X) > Zone->HalfExtent.X || FMath::Abs(Local.Y) > Zone->HalfExtent.Y)
		{
			return Fail(TEXT("nur im eigenen Aufstellungsraum"));
		}
	}
	const float Cost = FortCost(Definition, Points);
	if (OutCost)
	{
		*OutCost = Cost;
	}
	if (Cost > FortBudget[Side] + KINDA_SMALL_NUMBER)
	{
		return Fail(FString::Printf(TEXT("zu wenig Bau-Punkte (%.0f noetig, %.0f uebrig)"), Cost, FortBudget[Side]));
	}
	UMilWorldSubsystem* WorldSubsystem = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
	if (!WorldSubsystem)
	{
		return Fail(TEXT("kein Weltsystem"));
	}
	FMilWorldFortification Entry;
	Entry.Definition = const_cast<UMilStructureDefinition*>(&Definition);
	Entry.Yaw = Yaw;
	Entry.Side = Side;
	for (const FVector& Point : Points)
	{
		Entry.Points.Add(FVector2D(Point));
	}
	if (!bLine)
	{
		Entry.Points.SetNum(1);
	}
	const int32 Placed = WorldSubsystem->PlaceFortifications({ Entry }, {}, Zone->Center, Zone->Center, Zone->Center);
	if (Placed <= 0)
	{
		return Fail(TEXT("Bauplatz ungueltig"));
	}
	FortBudget[Side] -= Cost;
	UE_LOG(LogMilSim, Log, TEXT("Aufstellung: Seite %d setzt %s fuer %.0f Bau-Punkte (%d Bauwerke, Rest %.0f)"), Side,
		*Definition.DisplayName.ToString(), Cost, Placed, FortBudget[Side]);
	return true;
}

int32 UMilScenarioSubsystem::AutoFortify(int32 Side)
{
	if ((Side != 0 && Side != 1) || FortBudget[Side] < 1.f)
	{
		return 0;
	}
	const FMilDeploymentZone* Zone = FindZone(Side);
	if (!Zone)
	{
		return 0;
	}
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	MilSim::Prepared::FKit Kit;
	Kit.Trench = Settings->PreparedTrench.LoadSynchronous();
	Kit.FightPosition = Settings->PreparedFightPosition.LoadSynchronous();
	Kit.Dugout = Settings->PreparedDugout.LoadSynchronous();
	Kit.Obstacle = Settings->PreparedObstacle.LoadSynchronous();
	const UMilWorldSubsystem* WorldSubsystem = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
	// Groesste Stufe, deren Anlage das Budget bezahlt; die vorbereiteten Stellungen (KE-M5) liegen an derselben Stelle,
	// darum ein anderer Startwert (die Anlage rueckt etwas zur Seite)
	for (int32 Level = 3; Level >= 1; --Level)
	{
		TArray<FMilWorldFortification> Plan;
		MilSim::Prepared::Generate(Zone->Center, Zone->HalfExtent, Zone->FacingYaw, Level, Setup.World.Seed + 1000, Side, Kit, Plan);
		float Total = 0.f;
		TArray<TArray<FVector>> Points;
		for (const FMilWorldFortification& Entry : Plan)
		{
			TArray<FVector>& Ground = Points.AddDefaulted_GetRef();
			for (const FVector2D& Point : Entry.Points)
			{
				Ground.Add(WorldSubsystem ? WorldSubsystem->GroundAt(Point) : FVector(Point, 0.f));
			}
			Total += FortCost(*Entry.Definition.Get(), Ground);
		}
		if (Plan.IsEmpty() || Total > FortBudget[Side])
		{
			continue;
		}
		int32 Placed = 0;
		for (int32 k = 0; k < Plan.Num(); ++k)
		{
			Placed += PlaceFortification(Side, *Plan[k].Definition.Get(), Points[k], Plan[k].Yaw, nullptr, nullptr, true) ? 1 : 0;
		}
		UE_LOG(LogMilSim, Log, TEXT("Aufstellung: Seite %d baut selbst Stufe %d (%d Anlagen, Rest %.0f Bau-Punkte)"), Side, Level, Placed, FortBudget[Side]);
		return Placed;
	}
	return 0;
}

int32 UMilScenarioSubsystem::OccupyFortifications()
{
	UWorld* World = GetWorld();
	UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
	UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
	const UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilUnitSubsystem* UnitSubsystem = World->GetSubsystem<UMilUnitSubsystem>();
	if (!Engineering || !Commands || !Orgs || !UnitSubsystem)
	{
		return 0;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TConstArrayView<FMilStructureState> Structures = Engineering->GetStructures();
	auto Usable = [&Structures](int32 s, const FGameplayTag& Faction)
	{
		return Structures.IsValidIndex(s) && Structures[s].Definition && Structures[s].BuildProgress >= 1.f && !Structures[s].bDestroyed
			&& (!Structures[s].Faction.IsValid() || Structures[s].Faction == Faction);
	};
	int32 Orders = 0;
	auto Submit = [&](const FGameplayTag& Faction, const TArray<FMilUnitId>& Units, const FVector& Target)
	{
		FMilCommandRequest Request;
		Request.IssuerFaction = Faction;
		Request.CommandType = MilSimTags::Command_Occupy;
		Request.bImmediate = true;	// Aufstellung: kein Befehlsverzug
		Request.Units = Units;
		Request.TargetLocation = Target;
		Orders += Commands->SubmitRequest(Request).IsAccepted() ? 1 : 0;
	};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FGameplayTag Faction = Setup.Sides[Side].Faction;
		// Spieltest 2026-11-16: Die Spielerseite besetzt Stellungen nur auf ausdruecklichen Befehl - auch wer daneben steht
		const bool bAISide = Side == 1 || Setup.Sides[Side].AIOrder != EMilScenarioAIOrder::None;
		if (!bAISide)
		{
			continue;
		}
		TSet<int32> Taken;
		// 1) Wer schon an einer Stellung steht (bis 6 m daneben), besetzt sie; gruppiert je Bauwerk
		TMap<int32, TArray<FMilUnitId>> Groups;
		TArray<FMilOrgId> Waiting;
		for (const FMilOrgId Org : SideOrgs[Side])
		{
			TArray<FMilUnitId> Units;
			Orgs->GetModel().CollectUnitsRecursive(Org, Units);
			bool bAny = false;
			for (const FMilUnitId Unit : Units)
			{
				const FMilUnitTransform* Transform = Store.FindTransform(Unit);
				const int32 s = Transform ? Engineering->FindOccupiableAt(Transform->Location, 600.f) : INDEX_NONE;
				if (Usable(s, Faction))
				{
					Groups.FindOrAdd(s).Add(Unit);
					bAny = true;
				}
			}
			if (!bAny)
			{
				Waiting.Add(Org);
			}
		}
		for (const TPair<int32, TArray<FMilUnitId>>& Group : Groups)
		{
			FVector Centroid;
			Store.ComputeCentroid(Group.Value, Centroid);
			Submit(Faction, Group.Value, Engineering->IsTrenchLinePiece(Group.Key) ? Centroid : Structures[Group.Key].Location);
			Taken.Add(Group.Key);
		}
		// 2) KI-Seite ohne Angriffsauftrag: die uebrigen Verbaende gehen in die naechste freie Stellung (Bunker,
		// Kampfstand, Unterstand bzw. Grabenstueck) - dafuer sind vorbereitete Stellungen da
		if (Setup.Sides[Side].AIOrder == EMilScenarioAIOrder::Attack)
		{
			continue;
		}
		for (const FMilOrgId Org : Waiting)
		{
			TArray<FMilUnitId> Units;
			Orgs->GetModel().CollectUnitsRecursive(Org, Units);
			FVector Centroid;
			if (Units.IsEmpty() || !Store.ComputeCentroid(Units, Centroid))
			{
				continue;
			}
			int32 Best = INDEX_NONE;
			double BestDistance = 30000.0;	// hoechstens 300 m entfernt
			for (int32 s = 0; s < Structures.Num(); ++s)
			{
				if (Taken.Contains(s) || !Usable(s, Faction) || !Structures[s].Faction.IsValid()
					|| !(UMilEngineeringSubsystem::IsOccupiable(*Structures[s].Definition) || Engineering->IsTrenchLinePiece(s)))
				{
					continue;
				}
				const double Distance = FVector::Dist2D(Structures[s].Location, Centroid);
				if (Distance < BestDistance)
				{
					BestDistance = Distance;
					Best = s;
				}
			}
			if (Best != INDEX_NONE)
			{
				Submit(Faction, Units, Structures[Best].Location);
				Taken.Add(Best);
			}
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Aufstellung: %d Befehle Stellung besetzen"), Orders);
	return Orders;
}
