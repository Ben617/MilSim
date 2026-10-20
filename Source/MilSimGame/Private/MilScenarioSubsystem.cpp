#include "MilScenarioSubsystem.h"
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
	UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!Orgs)
	{
		return Fail(TEXT("Organisationssystem fehlt"));
	}
	Setup = InSetup;
	ApplyOptions(Setup.Options);
	int32 Spawned = 0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		SideOrgs[Side].Reset();
		const FMilScenarioSide& SideSetup = Setup.Sides[Side];
		const FMilDeploymentZone* Zone = Map.FindZone(Side);
		if (!Zone)
		{
			return Fail(FString::Printf(TEXT("Karte %s ohne Aufstellungsraum fuer Seite %d"), *Map.DisplayName.ToString(), Side));
		}
		// Templates (Anzahl ausgerollt) und Platzbedarf
		TArray<const UMilOrgTemplate*> Templates;
		TArray<bool> Mounted;
		TArray<FVector2D> Footprints;
		for (const FMilScenarioForce& Force : SideSetup.Forces)
		{
			FString Error;
			const UMilOrgTemplate* Template = MilSim::Scenario::ResolveTemplate(Force, this, &Error);
			if (!Template)
			{
				UE_LOG(LogMilSim, Warning, TEXT("Szenario: %s"), *Error);
				continue;
			}
			if (Template->HasAnyFlags(RF_Transient))
			{
				CustomTemplates.Add(const_cast<UMilOrgTemplate*>(Template));
			}
			const FVector2D Footprint = MilSim::Scenario::Footprint(MilSim::Scenario::ComputeStrength(*Template));
			for (int32 k = 0; k < FMath::Max(1, Force.Count); ++k)
			{
				Templates.Add(Template);
				Mounted.Add(Force.bMounted);
				Footprints.Add(Footprint);
			}
		}
		// zusammenhaengend im Raum (F1-M1; Standardformationen und Platzierungsphase spaeter)
		TArray<FVector> Centers;
		MilSim::Scenario::LayoutContiguous(*Zone, Footprints, Centers);
		for (int32 k = 0; k < Templates.Num(); ++k)
		{
			FVector At = Centers[k];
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
			if (Formations)
			{
				Formations->SnapOrgToFormation(Org, Transform);
			}
			if (Mounted[k] && Crew)
			{
				Crew->MountImmediately(Org);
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
		const FMilDeploymentZone* Enemy = Map.FindZone(1 - Side);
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
	if (!bBuilt || bDecided || GetWorld()->IsPaused())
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
	UGameplayStatics::OpenLevel(this, FName(MenuMap));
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
