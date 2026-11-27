#include "MilBattleSubsystem.h"
#include "Engine/World.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MilBattleGateway.h"
#include "MilExperience.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilSimLog.h"
#include "MilTraining.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

namespace
{
	FVector2D MapCenterOf(const UWorld* World)
	{
		const UMilWorldSubsystem* Worlds = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		const UMilWorldDescription* Description = Worlds ? Worlds->GetDescription() : nullptr;
		return Description ? Description->Center : FVector2D::ZeroVector;
	}

	bool IsLost(const FMilUnitStore& Store, FMilUnitId Unit)
	{
		const FMilUnitHealth* Health = Store.FindHealth(Unit);
		return !Health || Health->Condition == MilSimTags::Condition_Dead;
	}

	bool IsWounded(const FMilUnitStore& Store, FMilUnitId Unit)
	{
		const FMilUnitHealth* Health = Store.FindHealth(Unit);
		return Health && (Health->Condition == MilSimTags::Condition_Wounded || Health->Condition == MilSimTags::Condition_Incapacitated);
	}
}

bool UMilBattleSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilBattleSubsystem::SetRequest(const FMilBattleRequest& InRequest, const int32 InRequestSides[2])
{
	Request = InRequest;
	bHasRequest = true;
	Tracking = FMilBattleTracking();
	Tracking.RequestSideOfScenario0 = InRequestSides ? InRequestSides[0] : 0;
	Tracking.RequestSideOfScenario1 = InRequestSides ? InRequestSides[1] : 1;
}

const FMilBattleFormation* UMilBattleSubsystem::FindRequestFormation(FName FormationId, int32* OutIndex) const
{
	const int32 Index = Request.Formations.IndexOfByPredicate([FormationId](const FMilBattleFormation& F) { return F.FormationId == FormationId; });
	if (OutIndex)
	{
		*OutIndex = Index;
	}
	return Index != INDEX_NONE ? &Request.Formations[Index] : nullptr;
}

bool UMilBattleSubsystem::GetDeploymentPoint(FName FormationId, const FMilDeploymentZone& Zone, float Margin, FVector& InOutAt) const
{
	const FMilBattleFormation* Formation = bHasRequest && Request.Map.bGeoReferenced ? FindRequestFormation(FormationId) : nullptr;
	if (!Formation || (Formation->Position.Latitude == 0.0 && Formation->Position.Longitude == 0.0))
	{
		return false;
	}
	const FVector2D Local = MapCenterOf(GetWorld()) + MilSim::BattleContract::GeoToLocal(Request.Map.Center, Formation->Position);
	const FVector2D At = MilSim::BattleGateway::ClampIntoZone(Zone, Local, Margin);
	InOutAt.X = At.X;
	InOutAt.Y = At.Y;
	return true;
}

void UMilBattleSubsystem::PrepareFormation(FName FormationId, FMilOrgId Org, int32 ScenarioSide)
{
	int32 RequestIndex = INDEX_NONE;
	const FMilBattleFormation* Formation = bHasRequest ? FindRequestFormation(FormationId, &RequestIndex) : nullptr;
	UWorld* World = GetWorld();
	UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	UMilVehicleSubsystem* Vehicles = World ? World->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
	if (!Formation || !Orgs || !Units || !Vehicles || !Org.IsValid())
	{
		return;
	}
	FMilBattleTrackedFormation Tracked;
	Tracked.FormationId = FormationId;
	Tracked.RequestIndex = RequestIndex;
	Tracked.ScenarioSide = ScenarioSide;
	Tracked.Org = Org;

	// Systeme: ueber der Ist-Staerke entfernen, beschaedigte vorbelegen (alle Bereiche auf die Haelfte - PLATZHALTER)
	TArray<FMilVehicleId> OrgVehicles;
	Orgs->GetModel().CollectVehiclesRecursive(Org, OrgVehicles);
	TArray<FString> Names;
	for (const FMilVehicleId Vehicle : OrgVehicles)
	{
		const UMilVehicleDefinition* Definition = Vehicles->GetStore().FindDefinition(Vehicle);
		Names.Add(Definition ? Definition->GetName() : FString());
	}
	TArray<int32> SystemOf;
	TArray<bool> Damaged;
	MilSim::BattleGateway::AssignSystems(Names, Formation->Systems, SystemOf, Damaged);
	int32 RemovedVehicles = 0;
	FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
	for (int32 v = 0; v < OrgVehicles.Num(); ++v)
	{
		if (SystemOf[v] == INDEX_NONE)
		{
			Vehicles->RemoveVehicle(OrgVehicles[v]);
			++RemovedVehicles;
			continue;
		}
		if (Damaged[v])
		{
			const UMilVehicleDefinition* Definition = VStore.FindDefinition(OrgVehicles[v]);
			if (FMilVehicleRuntime* Runtime = VStore.FindRuntimeMutable(OrgVehicles[v]); Runtime && Definition)
			{
				for (int32 z = 0; z < Runtime->ZoneHealth.Num() && z < Definition->Zones.Num(); ++z)
				{
					Runtime->ZoneHealth[z] = FMath::Min(Runtime->ZoneHealth[z], Definition->Zones[z].MaxHealth * 0.5f);
				}
			}
		}
		FMilBattleTrackedVehicle& Entry = Tracked.Vehicles.AddDefaulted_GetRef();
		Entry.Vehicle = OrgVehicles[v];
		Entry.System = SystemOf[v];
		Entry.bStartDamaged = Damaged[v];
	}
	// Kraftstoff (Liter) nach Tankgroesse
	const double Fuel = MilSim::BattleGateway::FindSupply(Formation->Supply, TEXT("fuel"));
	if (Fuel >= 0.0 && !Tracked.Vehicles.IsEmpty())
	{
		TArray<float> Capacities;
		for (const FMilBattleTrackedVehicle& Entry : Tracked.Vehicles)
		{
			const UMilVehicleDefinition* Definition = VStore.FindDefinition(Entry.Vehicle);
			Capacities.Add(Definition ? Definition->Fuel.Capacity : 0.f);
		}
		TArray<float> Fill;
		MilSim::BattleGateway::DistributeFuel(Fuel, Capacities, Fill);
		for (int32 v = 0; v < Tracked.Vehicles.Num(); ++v)
		{
			if (FMilVehicleState* State = VStore.FindStateMutable(Tracked.Vehicles[v].Vehicle))
			{
				State->Fuel = Fill[v];
			}
		}
	}

	// Personal: Gruppe fuer Gruppe bis zur einsatzbereiten Zahl, der Rest tritt nicht an
	FMilOrganizationModel& Model = Orgs->GetModelMutable();
	TArray<FMilUnitId> OrgUnits;
	Model.CollectUnitsRecursive(Org, OrgUnits);
	TArray<int32> CategoryOf;
	MilSim::BattleGateway::AssignPersonnel(OrgUnits.Num(), Formation->Personnel, CategoryOf);
	int32 RemovedUnits = 0;
	for (int32 u = 0; u < OrgUnits.Num(); ++u)
	{
		if (CategoryOf[u] == INDEX_NONE)
		{
			Model.UnassignUnit(OrgUnits[u]);
			Units->RemoveUnit(OrgUnits[u]);
			++RemovedUnits;
			continue;
		}
		FMilBattleTrackedUnit& Entry = Tracked.Units.AddDefaulted_GetRef();
		Entry.Unit = OrgUnits[u];
		Entry.Category = CategoryOf[u];
	}
	// leere Gruppen entfallen (von unten nach oben, der Verband selbst bleibt)
	TArray<FMilOrgId> Subtree;
	Model.CollectSubtree(Org, Subtree);
	for (int32 k = Subtree.Num() - 1; k >= 0; --k)
	{
		const FMilOrgNode* Node = Model.FindOrg(Subtree[k]);
		if (Subtree[k] != Org && Node && Node->Units.IsEmpty() && Node->Vehicles.IsEmpty() && Node->Children.IsEmpty())
		{
			Model.RemoveOrg(Subtree[k]);
		}
	}

	// Moral, Erfahrung, Ausbildung (Veteranen), Bereitschaft
	FMilUnitStore& Store = Units->GetStoreMutable();
	const UMilExperienceDefinition* Experience = Units->GetExperienceDefinition();
	const UMilTrainingDefinition* Training = Units->GetTrainingDefinition();
	const int32 ExperienceLevel = Experience ? MilSim::BattleGateway::LevelOfFraction(Formation->Experience, Experience->Levels.Num()) : INDEX_NONE;
	const int32 CraftLevel = Training ? MilSim::BattleGateway::LevelOfFraction(Formation->CraftTraining, Training->CraftLevels.Num()) : INDEX_NONE;
	const int32 PhysicalLevel = Training ? MilSim::BattleGateway::LevelOfFraction(Formation->PhysicalTraining, Training->PhysicalLevels.Num()) : INDEX_NONE;
	const float StartFatigue = MilSim::BattleGateway::FatigueOfReadiness(Formation->Readiness);
	for (const FMilBattleTrackedUnit& Entry : Tracked.Units)
	{
		if (FMilUnitMorale* Morale = Store.FindMoraleMutable(Entry.Unit))
		{
			Morale->Morale = FMath::Clamp(Formation->Morale, 0.f, 1.f);
		}
		if (FMilUnitFatigue* Fatigue = Store.FindFatigueMutable(Entry.Unit))
		{
			Fatigue->Value = StartFatigue;
		}
		if (ExperienceLevel != INDEX_NONE)
		{
			Units->SetExperienceLevel(Entry.Unit, ExperienceLevel);
		}
		if (CraftLevel != INDEX_NONE)
		{
			Units->SetCraftLevel(Entry.Unit, CraftLevel);
		}
		if (PhysicalLevel != INDEX_NONE)
		{
			Units->SetPhysicalLevel(Entry.Unit, PhysicalLevel);
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Gefechtsanfrage: %s mit %d Soldaten (%d nicht aufgestellt), %d Fahrzeugen (%d nicht aufgestellt)"),
		*FormationId.ToString(), Tracked.Units.Num(), RemovedUnits, Tracked.Vehicles.Num(), RemovedVehicles);
	Tracking.Formations.Add(MoveTemp(Tracked));
}

FVector2D UMilBattleSubsystem::CenterOf(const FMilBattleTrackedFormation& Formation) const
{
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	FVector2D Sum = FVector2D::ZeroVector;
	int32 Count = 0;
	for (const FMilBattleTrackedUnit& Entry : Formation.Units)
	{
		if (Units && !IsLost(Units->GetStore(), Entry.Unit))
		{
			if (const FMilUnitTransform* Transform = Units->GetStore().FindTransform(Entry.Unit))
			{
				Sum += FVector2D(Transform->Location);
				++Count;
			}
		}
	}
	for (const FMilBattleTrackedVehicle& Entry : Formation.Vehicles)
	{
		const FMilVehicleState* State = Vehicles ? Vehicles->GetStore().FindState(Entry.Vehicle) : nullptr;
		const FMilVehicleTransform* Transform = Vehicles ? Vehicles->GetStore().FindTransform(Entry.Vehicle) : nullptr;
		if (State && Transform && !State->bDestroyed)
		{
			Sum += FVector2D(Transform->Location);
			++Count;
		}
	}
	return Count > 0 ? Sum / Count : Formation.StartCenter;
}

void UMilBattleSubsystem::Averages(const FMilBattleTrackedFormation& Formation, float& OutMorale, float& OutExperience, float& OutCraft,
	float& OutPhysical) const
{
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const UMilExperienceDefinition* Experience = Units ? Units->GetExperienceDefinition() : nullptr;
	const UMilTrainingDefinition* Training = Units ? Units->GetTrainingDefinition() : nullptr;
	double Morale = 0.0, Exp = 0.0, Craft = 0.0, Physical = 0.0;
	int32 Count = 0;
	for (const FMilBattleTrackedUnit& Entry : Formation.Units)
	{
		if (!Units || IsLost(Units->GetStore(), Entry.Unit))
		{
			continue;
		}
		const FMilUnitStore& Store = Units->GetStore();
		const FMilUnitMorale* M = Store.FindMorale(Entry.Unit);
		const FMilUnitExperience* E = Store.FindExperience(Entry.Unit);
		const FMilUnitTraining* T = Store.FindTraining(Entry.Unit);
		Morale += M ? M->Morale : 1.f;
		Exp += E && Experience ? MilSim::BattleGateway::FractionOfLevel(E->Level, Experience->Levels.Num()) : 0.f;
		Craft += T && Training ? MilSim::BattleGateway::FractionOfLevel(T->CraftLevel, Training->CraftLevels.Num()) : 0.f;
		Physical += T && Training ? MilSim::BattleGateway::FractionOfLevel(T->PhysicalLevel, Training->PhysicalLevels.Num()) : 0.f;
		++Count;
	}
	// ohne Ueberlebende: Ausgangswerte (kein Zuwachs, Moral unveraendert)
	OutMorale = Count > 0 ? static_cast<float>(Morale / Count) : Formation.StartMorale;
	OutExperience = Count > 0 ? static_cast<float>(Exp / Count) : Formation.StartExperience;
	OutCraft = Count > 0 ? static_cast<float>(Craft / Count) : Formation.StartCraft;
	OutPhysical = Count > 0 ? static_cast<float>(Physical / Count) : Formation.StartPhysical;
}

void UMilBattleSubsystem::CaptureStart()
{
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	for (FMilBattleTrackedFormation& Formation : Tracking.Formations)
	{
		Formation.StartCenter = CenterOf(Formation);
		Averages(Formation, Formation.StartMorale, Formation.StartExperience, Formation.StartCraft, Formation.StartPhysical);
		for (FMilBattleTrackedVehicle& Entry : Formation.Vehicles)
		{
			const FMilVehicleState* State = Vehicles ? Vehicles->GetStore().FindState(Entry.Vehicle) : nullptr;
			Entry.StartFuel = State ? State->Fuel : 0.f;
		}
	}
}

FMilBattleResult UMilBattleSubsystem::BuildResult(bool bAborted) const
{
	FMilBattleResult Result;
	Result.Schema = MilSim::BattleContract::SchemaVersion;
	Result.ResultId = FName(*(Request.RequestId.ToString() + TEXT(":result")));
	Result.RequestId = Request.RequestId;
	Result.PackageId = Request.PackageId;
	Result.PackageHash = Request.PackageHash;
	Result.OperationId = Request.OperationId;
	const UWorld* World = GetWorld();
	const UMilScenarioSubsystem* Scenario = World ? World->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
	const UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	const UMilVehicleSubsystem* Vehicles = World ? World->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
	if (!Scenario || !Units || !Vehicles)
	{
		return Result;
	}
	const bool bDecided = Scenario->IsDecided();
	const int32 Winner = Scenario->GetWinner();
	Result.EndReason = MilSim::BattleGateway::EndReasonOf(bDecided, Winner, Scenario->GetSetup().Options.Victory == EMilVictoryCondition::TimeLimit, bAborted);
	Result.WinningSide = Result.EndReason == EMilBattleEndReason::Victory ? RequestSideOf(Winner) : -1;
	Result.PlayedMinutes = Scenario->GetElapsedSeconds() / 60.f;
	const int32 PlayerRequestSide = Request.Sides.IndexOfByPredicate([](const FMilBattleSide& S) { return S.Control == EMilBattleControl::Player; });

	// Richtung zum Gegner: Mitte der eigenen Seite beim Start -> Mitte der anderen
	FVector2D SideStart[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
	int32 SideCount[2] = { 0, 0 };
	for (const FMilBattleTrackedFormation& Formation : Tracking.Formations)
	{
		const int32 S = FMath::Clamp(Formation.ScenarioSide, 0, 1);
		SideStart[S] += Formation.StartCenter;
		++SideCount[S];
	}
	for (int32 S = 0; S < 2; ++S)
	{
		SideStart[S] = SideCount[S] > 0 ? SideStart[S] / SideCount[S] : FVector2D::ZeroVector;
	}
	const FVector2D MapCenter = MapCenterOf(World);
	double Shift[2] = { 0.0, 0.0 };
	int32 ShiftCount[2] = { 0, 0 };
	const FMilUnitStore& Store = Units->GetStore();
	const FMilVehicleStore& VStore = Vehicles->GetStore();
	for (const FMilBattleTrackedFormation& Formation : Tracking.Formations)
	{
		const FMilBattleFormation* Source = Request.Formations.IsValidIndex(Formation.RequestIndex) ? &Request.Formations[Formation.RequestIndex] : nullptr;
		if (!Source)
		{
			continue;
		}
		FMilBattleFormationResult& Out = Result.Formations.AddDefaulted_GetRef();
		Out.FormationId = Formation.FormationId;
		// Personal
		for (const FMilBattlePersonnel& Category : Source->Personnel)
		{
			FMilBattlePersonnelLoss& Loss = Out.PersonnelLosses.AddDefaulted_GetRef();
			Loss.CategoryId = Category.CategoryId;
		}
		for (const FMilBattleTrackedUnit& Entry : Formation.Units)
		{
			if (!Out.PersonnelLosses.IsValidIndex(Entry.Category))
			{
				continue;
			}
			if (IsLost(Store, Entry.Unit))
			{
				++Out.PersonnelLosses[Entry.Category].Killed;
			}
			else if (IsWounded(Store, Entry.Unit))
			{
				++Out.PersonnelLosses[Entry.Category].Wounded;
			}
		}
		// Systeme und Kraftstoff
		for (const FMilBattleSystem& System : Source->Systems)
		{
			FMilBattleSystemLoss& Loss = Out.SystemLosses.AddDefaulted_GetRef();
			Loss.SystemId = System.SystemId;
		}
		double FuelUsed = 0.0;
		for (const FMilBattleTrackedVehicle& Entry : Formation.Vehicles)
		{
			const FMilVehicleState* State = VStore.FindState(Entry.Vehicle);
			const bool bDestroyed = !State || State->bDestroyed;
			FuelUsed += FMath::Max(Entry.StartFuel - (State && !bDestroyed ? State->Fuel : 0.f), 0.f);
			if (!Out.SystemLosses.IsValidIndex(Entry.System))
			{
				continue;
			}
			if (bDestroyed)
			{
				++Out.SystemLosses[Entry.System].Destroyed;
				continue;
			}
			const UMilVehicleDefinition* Definition = VStore.FindDefinition(Entry.Vehicle);
			const FMilVehicleRuntime* Runtime = VStore.FindRuntime(Entry.Vehicle);
			bool bDamagedNow = false;
			for (int32 z = 0; Definition && Runtime && z < Runtime->ZoneHealth.Num() && z < Definition->Zones.Num(); ++z)
			{
				bDamagedNow |= Runtime->ZoneHealth[z] < Definition->Zones[z].MaxHealth - 0.01f;
			}
			if (bDamagedNow && !Entry.bStartDamaged)
			{
				++Out.SystemLosses[Entry.System].Damaged;
			}
		}
		double MaximumFuel = -1.0;
		const double AvailableFuel = MilSim::BattleGateway::FindSupply(Source->Supply, TEXT("fuel"), &MaximumFuel);
		if (AvailableFuel >= 0.0)
		{
			const FMilBattleSupply* FuelEntry = Source->Supply.FindByPredicate([](const FMilBattleSupply& S)
			{
				return S.ResourceId.ToString().Contains(TEXT("fuel"), ESearchCase::IgnoreCase);
			});
			FMilBattleConsumption& Consumption = Out.Consumption.AddDefaulted_GetRef();
			Consumption.ResourceId = FuelEntry->ResourceId;
			Consumption.Consumed = FMath::Min(FuelUsed, AvailableFuel);
			if (MaximumFuel >= 0.0)
			{
				Consumption.Consumed = FMath::Min(Consumption.Consumed, MaximumFuel);
			}
		}
		// Moral, Erfahrung, Ausbildung
		float Morale, Experience, Craft, Physical;
		Averages(Formation, Morale, Experience, Craft, Physical);
		Out.MoraleDelta = FMath::Clamp(Morale - Formation.StartMorale, -1.f, 1.f);
		Out.ExperienceDelta = FMath::Clamp(Experience - Formation.StartExperience, 0.f, 1.f);
		Out.CraftDelta = FMath::Clamp(Craft - Formation.StartCraft, 0.f, 1.f);
		Out.PhysicalDelta = FMath::Clamp(Physical - Formation.StartPhysical, 0.f, 1.f);
		// Lage
		const int32 S = FMath::Clamp(Formation.ScenarioSide, 0, 1);
		const FVector2D End = CenterOf(Formation);
		Out.DisplacementKm = MilSim::BattleGateway::DisplacementKm(Formation.StartCenter, End, SideStart[1 - S] - SideStart[S]);
		if (Request.Map.bGeoReferenced)
		{
			Out.EndPosition = MilSim::BattleContract::LocalToGeo(Request.Map.Center, End - MapCenter);
		}
		const int32 RequestSide = RequestSideOf(S);
		Out.bWithdrew = (Result.EndReason == EMilBattleEndReason::Aborted && RequestSide == PlayerRequestSide)
			|| (Result.EndReason == EMilBattleEndReason::Victory && Result.WinningSide != RequestSide && Out.DisplacementKm < 0.f);
		if (RequestSide == 0 || RequestSide == 1)
		{
			Shift[RequestSide] += Out.DisplacementKm;
			++ShiftCount[RequestSide];
		}
	}
	// Raumgewinn: Seite 0 der Anfrage vorgerueckt bzw. Seite 1 zurueckgewichen
	const double Advance0 = ShiftCount[0] > 0 ? Shift[0] / ShiftCount[0] : 0.0;
	const double Advance1 = ShiftCount[1] > 0 ? Shift[1] / ShiftCount[1] : 0.0;
	Result.TerritorialShiftKm = static_cast<float>((Advance0 - Advance1) * 0.5);
	// Ziele: gehalten von der Seite mit mehr handlungsfaehigen Soldaten im Umkreis von 150 m, sonst wie bisher
	for (const FMilBattleObjective& Objective : Request.Objectives)
	{
		FMilBattleObjective& Out = Result.Objectives.Add_GetRef(Objective);
		if (!Request.Map.bGeoReferenced)
		{
			continue;
		}
		const FVector2D At = MapCenter + MilSim::BattleContract::GeoToLocal(Request.Map.Center, Objective.Position);
		int32 Near[2] = { 0, 0 };
		for (const FMilBattleTrackedFormation& Formation : Tracking.Formations)
		{
			for (const FMilBattleTrackedUnit& Entry : Formation.Units)
			{
				const FMilUnitTransform* Transform = Store.FindTransform(Entry.Unit);
				if (Transform && Store.CanAct(Entry.Unit) && FVector2D::DistSquared(FVector2D(Transform->Location), At) <= 15000.f * 15000.f)
				{
					++Near[FMath::Clamp(RequestSideOf(Formation.ScenarioSide), 0, 1)];
				}
			}
		}
		if (Near[0] != Near[1])
		{
			Out.HeldBySide = Near[0] > Near[1] ? 0 : 1;
		}
	}
	const TCHAR* ReasonText = Result.EndReason == EMilBattleEndReason::Victory ? TEXT("Sieg")
		: Result.EndReason == EMilBattleEndReason::TimeLimit ? TEXT("Zeitlimit")
		: Result.EndReason == EMilBattleEndReason::Aborted ? TEXT("abgebrochen")
		: Result.EndReason == EMilBattleEndReason::Withdrawal ? TEXT("Rueckzug") : TEXT("offen");
	Result.Summary = FString::Printf(TEXT("Taktisches Gefecht %s nach %.1f min (%s): %s"), *Request.RequestId.ToString(), Result.PlayedMinutes,
		ReasonText, *Scenario->GetResultText());
	return Result;
}

FString UMilBattleSubsystem::ResultFilePath(FName RequestId)
{
	FString Name = RequestId.ToString();
	for (TCHAR& C : Name)
	{
		if (!FChar::IsAlnum(C) && C != TEXT('-') && C != TEXT('_'))
		{
			C = TEXT('_');
		}
	}
	return FPaths::ProjectSavedDir() / TEXT("Battles") / (Name + TEXT(".result.json"));
}

bool UMilBattleSubsystem::FinishBattle(bool bAborted, FMilBattleResult* OutResult)
{
	if (!bHasRequest || Tracking.bFinished)
	{
		return false;
	}
	FMilBattleResult Result = BuildResult(bAborted);
	MilSim::BattleContract::Seal(Result);
	Tracking.bFinished = true;
	TArray<FString> Problems;
	if (!MilSim::BattleContract::Validate(Result, &Request, Problems))
	{
		UE_LOG(LogMilSim, Warning, TEXT("Gefechtsergebnis %s mit Befunden: %s"), *Result.ResultId.ToString(), *FString::Join(Problems, TEXT("; ")));
	}
	FString Json;
	if (MilSim::BattleContract::ToJson(Result, Json))
	{
		FFileHelper::SaveStringToFile(Json, *ResultFilePath(Request.RequestId), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
	if (UMilGameInstance* Instance = GetWorld() ? Cast<UMilGameInstance>(GetWorld()->GetGameInstance()) : nullptr)
	{
		Instance->SetBattleResult(Result);
	}
	UE_LOG(LogMilSim, Log, TEXT("Gefechtsergebnis %s: %s"), *Result.ResultId.ToString(), *Result.Summary);
	if (OutResult)
	{
		*OutResult = Result;
	}
	return true;
}

void UMilBattleSubsystem::Tick(float DeltaTime)
{
	if (!bHasRequest || Tracking.bFinished)
	{
		return;
	}
	const UMilScenarioSubsystem* Scenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>();
	if (Scenario && Scenario->IsBuilt() && Scenario->IsDecided())
	{
		FinishBattle(false);
	}
}

void UMilBattleSubsystem::CaptureState(FString& OutRequestJson, FString& OutTrackingJson) const
{
	OutRequestJson.Reset();
	OutTrackingJson.Reset();
	if (bHasRequest)
	{
		MilSim::BattleContract::ToJson(Request, OutRequestJson);
		FJsonObjectConverter::UStructToJsonObjectString(Tracking, OutTrackingJson);
	}
}

void UMilBattleSubsystem::RestoreState(const FString& RequestJson, const FString& TrackingJson)
{
	bHasRequest = false;
	Tracking = FMilBattleTracking();
	if (RequestJson.IsEmpty() || !MilSim::BattleContract::FromJson(RequestJson, Request))
	{
		return;
	}
	bHasRequest = true;
	FJsonObjectConverter::JsonObjectStringToUStruct(TrackingJson, &Tracking);
	if (UMilGameInstance* Instance = GetWorld() ? Cast<UMilGameInstance>(GetWorld()->GetGameInstance()) : nullptr)
	{
		const int32 Sides[2] = { Tracking.RequestSideOfScenario0, Tracking.RequestSideOfScenario1 };
		Instance->RestoreBattleRequest(Request, Sides);
	}
}
