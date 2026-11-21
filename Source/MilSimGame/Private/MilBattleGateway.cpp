#include "MilBattleGateway.h"
#include "GameplayTagContainer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MilOrgTemplate.h"
#include "MilSimSettings.h"
#include "MilWorldGenerator.h"
#include "MilScenarioSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDefinition.h"

namespace MilSim::BattleGateway
{
	namespace
	{
		FString AssetPath(const FString& Folder, const FString& Name)
		{
			return FString::Printf(TEXT("%s/%s.%s"), *Folder, *Name, *Name);
		}

		FGameplayTag TagOf(const FString& Name)
		{
			return Name.IsEmpty() ? FGameplayTag() : FGameplayTag::RequestGameplayTag(FName(*Name), false);
		}

		// Staat der Weltkarte ("state:de") -> Staat des Gefechts (Data/Battle/state_nations.csv); ein Gameplay-Tag
		// ("MilSim.Nation.Germany") gilt direkt. Unbekannt = allgemeine Kraefte (kein Fehler: nicht jeder Staat hat
		// eigene Gefechtsdaten). PLATZHALTER Packaging: die Tabelle liegt unter Data/, nicht im Content.
		FGameplayTag NationOf(const FString& Name)
		{
			if (!Name.StartsWith(TEXT("state:")))
			{
				return TagOf(Name);
			}
			static TMap<FString, FString> Table;
			static bool bLoaded = false;
			if (!bLoaded)
			{
				bLoaded = true;
				TArray<FString> Lines;
				FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectDir() / TEXT("Data/Battle/state_nations.csv")));
				for (int32 l = 1; l < Lines.Num(); ++l)
				{
					TArray<FString> Cells;
					Lines[l].ParseIntoArray(Cells, TEXT(","), false);
					if (Cells.Num() >= 2)
					{
						Table.Add(Cells[0].TrimStartAndEnd(), Cells[1].TrimStartAndEnd());
					}
				}
			}
			const FString* Tag = Table.Find(Name);
			return Tag ? TagOf(*Tag) : FGameplayTag();
		}

		EMilTerrainKind TerrainOf(const FString& Name)
		{
			return Name.Equals(TEXT("Flat"), ESearchCase::IgnoreCase) ? EMilTerrainKind::Flat
				: Name.Equals(TEXT("Mountains"), ESearchCase::IgnoreCase) || Name.Equals(TEXT("Highland"), ESearchCase::IgnoreCase)
				? EMilTerrainKind::Highland : EMilTerrainKind::Hills;
		}
	}

	FString ResolveTemplatePath(FName TacticalTemplateId)
	{
		const FString Id = TacticalTemplateId.ToString();
		if (TacticalTemplateId.IsNone())
		{
			return FString();
		}
		if (Id.StartsWith(TEXT("/")))
		{
			return LoadObject<UMilOrgTemplate>(nullptr, *Id) ? Id : FString();
		}
		for (const TCHAR* Folder : { TEXT("/Game/MilSim/Data/Real/Organizations"), TEXT("/Game/MilSim/Data/Organizations") })
		{
			const FString Path = AssetPath(Folder, Id);
			if (LoadObject<UMilOrgTemplate>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				return Path;
			}
		}
		return FString();
	}

	FString ResolveMapInfo(const FMilBattleMap& Map, bool& bOutGenerate)
	{
		bOutGenerate = false;
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		if (!Map.MapInfo.IsEmpty())
		{
			const FString Path = Map.MapInfo.StartsWith(TEXT("/")) ? Map.MapInfo : AssetPath(TEXT("/Game/MilSim/Data/Maps"), Map.MapInfo);
			return LoadObject<UMilMapInfo>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet) ? Path : FString();
		}
		if (!Map.MapAssetPath.IsEmpty())
		{
			for (const TSoftObjectPtr<UMilMapInfo>& Candidate : Settings->MenuMaps)
			{
				const UMilMapInfo* Info = Candidate.LoadSynchronous();
				if (Info && (Info->MapPackage == Map.MapAssetPath || Info->MapPackage.StartsWith(Map.MapAssetPath + TEXT("."))))
				{
					return Candidate.ToSoftObjectPath().ToString();
				}
			}
			return FString();
		}
		bOutGenerate = true;
		return Settings->GeneratedMapInfo.ToSoftObjectPath().ToString();
	}

	bool MakeSetup(const FMilBattleRequest& Request, FMilScenarioSetup& OutSetup, TArray<FString>& OutProblems, int32 OutSideOfRequest[2])
	{
		const int32 Before = OutProblems.Num();
		if (!MilSim::BattleContract::Validate(Request, OutProblems))
		{
			return false;
		}
		bool bGenerate = false;
		const FString MapInfo = ResolveMapInfo(Request.Map, bGenerate);
		if (MapInfo.IsEmpty())
		{
			OutProblems.Add(FString::Printf(TEXT("Gefechtskarte nicht gefunden (MapInfo \"%s\", Kartenpaket \"%s\")"),
				*Request.Map.MapInfo, *Request.Map.MapAssetPath));
		}
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(MapInfo);
		Setup.bGenerateWorld = bGenerate;
		if (bGenerate)
		{
			Setup.World.Seed = Request.Map.Seed;
			Setup.World.SizeMetersX = Request.Map.SizeMetersX;
			Setup.World.SizeMetersY = Request.Map.SizeMetersY;
			Setup.World.TerrainKind = TerrainOf(Request.Map.Terrain);
			Setup.World.SettlementsPerSqKm = Request.Map.SettlementsPerSqKm;
			Setup.World.ForestFraction = Request.Map.ForestFraction;
		}
		// Umwelt, Zeit, Startwert
		Setup.Options.HourOfDay = Request.Environment.HourOfDay;
		Setup.Options.Precipitation = Request.Environment.Precipitation;
		Setup.Options.Fog = Request.Environment.Fog;
		Setup.Options.WindDirectionYaw = Request.Environment.WindDirectionYaw;
		Setup.Options.WindSpeed = Request.Environment.WindSpeed;
		Setup.Options.bPlacementPhase = Request.bPlacementPhase;
		if (Request.TimeLimitMinutes > 0.f)
		{
			Setup.Options.Victory = EMilVictoryCondition::TimeLimit;
			Setup.Options.TimeLimitMinutes = Request.TimeLimitMinutes;
		}
		// Seiten: Mensch auf Szenarioseite 0 (Spielerfraktion), sonst Reihenfolge der Anfrage
		const int32 First = Request.Sides.IsValidIndex(1) && Request.Sides[1].Control == EMilBattleControl::Player
			&& Request.Sides[0].Control != EMilBattleControl::Player ? 1 : 0;
		const int32 Map2[2] = { First, 1 - First };	// Szenarioseite -> Seite der Anfrage
		for (int32 S = 0; S < 2 && Request.Sides.IsValidIndex(Map2[S]); ++S)
		{
			const FMilBattleSide& Side = Request.Sides[Map2[S]];
			FMilScenarioSide& Out = Setup.Sides[S];
			const FGameplayTag Faction = TagOf(Side.Faction);
			if (S == 0 && Side.Control == EMilBattleControl::Player && GetDefault<UMilSimSettings>()->DefaultPlayerFaction.IsValid())
			{
				Out.Faction = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
			}
			else if (Faction.IsValid())
			{
				Out.Faction = Faction;
			}
			Out.Nation = NationOf(Side.Nation);
			if (!Side.Nation.IsEmpty() && !Out.Nation.IsValid() && !Side.Nation.StartsWith(TEXT("state:")))
			{
				OutProblems.Add(FString::Printf(TEXT("Seite %s: Staat \"%s\" unbekannt"), *Side.ActorId.ToString(), *Side.Nation));
			}
			Out.AIOrder = Side.Control == EMilBattleControl::Player ? EMilScenarioAIOrder::None
				: Side.Order == EMilBattleOrder::Attack ? EMilScenarioAIOrder::Attack
				: Side.Order == EMilBattleOrder::Defend ? EMilScenarioAIOrder::Defend : EMilScenarioAIOrder::None;
			Out.Strategy = Side.Strategy;
			Out.Forces.Reset();
		}
		if (OutSideOfRequest)
		{
			OutSideOfRequest[0] = Map2[0];
			OutSideOfRequest[1] = Map2[1];
		}
		// Kraefte: oberste Verbaende der Anfrage
		TArray<int32> Top;
		MilSim::BattleContract::TopLevelFormations(Request, Top);
		for (const int32 Index : Top)
		{
			const FMilBattleFormation& Formation = Request.Formations[Index];
			const FString Path = ResolveTemplatePath(Formation.TacticalTemplateId);
			if (Path.IsEmpty())
			{
				OutProblems.Add(FString::Printf(TEXT("%s: Gliederung \"%s\" gibt es im Gefecht nicht"), *Formation.FormationId.ToString(),
					*Formation.TacticalTemplateId.ToString()));
				continue;
			}
			FMilScenarioForce Force;
			Force.Template = Path;
			Force.Count = 1;
			Force.bMounted = Formation.bMounted;
			Force.OriginId = Formation.FormationId;
			const int32 ScenarioSide = Formation.Side == Map2[0] ? 0 : 1;
			Setup.Sides[ScenarioSide].Forces.Add(Force);
		}
		OutSetup = MoveTemp(Setup);
		return OutProblems.Num() == Before;
	}

	namespace
	{
		void AddPersonnelLosses(const FMilBattleFormation& Source, const UMilUnitSubsystem::FStrength& Strength,
			FMilBattleFormationResult& Out)
		{
			int32 Killed = Strength.Dead;
			int32 Wounded = Strength.Wounded;
			int32 Missing = Strength.Incapacitated;
			int32 Captured = Strength.Captured;
			for (const FMilBattlePersonnel& Category : Source.Personnel)
			{
				FMilBattlePersonnelLoss Loss;
				Loss.CategoryId = Category.CategoryId;
				int32 Left = Category.Deployable;
				auto Take = [&Left](int32& Pool)
				{
					const int32 Count = FMath::Min(Left, Pool);
					Left -= Count;
					Pool -= Count;
					return Count;
				};
				Loss.Killed = Take(Killed);
				Loss.Captured = Take(Captured);
				Loss.Missing = Take(Missing);
				Loss.Wounded = Take(Wounded);
				if (Loss.Killed + Loss.Wounded + Loss.Missing + Loss.Captured > 0)
				{
					Out.PersonnelLosses.Add(Loss);
				}
			}
		}

		void AddSystemLosses(const FMilBattleFormation& Source, int32 Destroyed, int32 Damaged,
			FMilBattleFormationResult& Out)
		{
			for (const FMilBattleSystem& System : Source.Systems)
			{
				FMilBattleSystemLoss Loss;
				Loss.SystemId = System.SystemId;
				Loss.Destroyed = FMath::Min(System.Operational, Destroyed);
				Destroyed -= Loss.Destroyed;
				Loss.Damaged = FMath::Min(System.Operational - Loss.Destroyed, Damaged);
				Damaged -= Loss.Damaged;
				if (Loss.Destroyed + Loss.Damaged > 0)
				{
					Out.SystemLosses.Add(Loss);
				}
			}
		}

		double BoundedConsumption(const FMilBattleSupply& Supply, double Fraction)
		{
			const double Limit = Supply.MaximumConsumption >= 0.0
				? FMath::Min(Supply.Available, Supply.MaximumConsumption) : Supply.Available;
			return FMath::Clamp(Supply.Available * FMath::Clamp(Fraction, 0.0, 1.0), 0.0, Limit);
		}
	}

	bool BuildResult(const FMilBattleRequest& Request, const UMilScenarioSubsystem& Scenario, const int32 SideOfRequest[2],
		EMilBattleEndReason EndReason, FMilBattleResult& OutResult, TArray<FString>& OutProblems, int32 WinningScenarioSide)
	{
		const int32 Before = OutProblems.Num();
		if (!Scenario.IsBuilt() || !Scenario.GetWorld())
		{
			OutProblems.Add(TEXT("Gefechtszustand ist nicht aufgebaut"));
			return false;
		}
		if (!MilSim::BattleContract::Validate(Request, OutProblems))
		{
			return false;
		}
		const UWorld* World = Scenario.GetWorld();
		const UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		const UMilUnitSubsystem* Units = World->GetSubsystem<UMilUnitSubsystem>();
		const UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		if (!Orgs || !Units || !Vehicles)
		{
			OutProblems.Add(TEXT("Verbaende, Soldaten oder Fahrzeuge des Gefechts fehlen"));
			return false;
		}

		FMilBattleResult Result;
		Result.Schema = MilSim::BattleContract::SchemaVersion;
		Result.ResultId = FName(*(FString(TEXT("battle-result:")) + Request.RequestId.ToString()));
		Result.RequestId = Request.RequestId;
		Result.PackageId = Request.PackageId;
		Result.PackageHash = Request.PackageHash;
		Result.OperationId = Request.OperationId;
		if (EndReason == EMilBattleEndReason::None)
		{
			EndReason = Scenario.GetSetup().Options.Victory == EMilVictoryCondition::TimeLimit
				&& Request.TimeLimitMinutes > 0.f && Scenario.GetElapsedSeconds() + 0.01f >= Request.TimeLimitMinutes * 60.f
				? EMilBattleEndReason::TimeLimit : EMilBattleEndReason::Victory;
		}
		Result.EndReason = EndReason;
		const int32 Winner = WinningScenarioSide == INDEX_NONE ? Scenario.GetWinner() : WinningScenarioSide;
		Result.WinningSide = Winner == 0 || Winner == 1 ? SideOfRequest[Winner] : -1;
		Result.PlayedMinutes = FMath::Max(0.f, Scenario.GetElapsedSeconds() / 60.f);
		Result.Objectives = Request.Objectives;
		if (Result.WinningSide >= 0 && EndReason == EMilBattleEndReason::Victory)
		{
			for (FMilBattleObjective& Objective : Result.Objectives)
			{
				Objective.HeldBySide = Result.WinningSide;
			}
		}

		float AdvanceBySide[2] = { 0.f, 0.f };
		int32 AdvanceCount[2] = { 0, 0 };
		int32 TotalKilled = 0, TotalWounded = 0, TotalMissing = 0, TotalCaptured = 0;
		for (int32 ScenarioSide = 0; ScenarioSide < 2; ++ScenarioSide)
		{
			for (const FMilOrgId Root : Scenario.GetSideOrgs(ScenarioSide))
			{
				const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Root);
				const FMilBattleFormation* Source = Node ? Request.Formations.FindByPredicate(
					[Node](const FMilBattleFormation& F) { return F.FormationId == Node->OriginId; }) : nullptr;
				if (!Source)
				{
					OutProblems.Add(FString::Printf(TEXT("Szenarioverband %s hat keine FormationId der Anfrage"), *Root.ToString()));
					continue;
				}
				TArray<FMilUnitId> FormationUnits;
				TArray<FMilVehicleId> FormationVehicles;
				Orgs->GetModel().CollectUnitsRecursive(Root, FormationUnits);
				Orgs->GetModel().CollectVehiclesRecursive(Root, FormationVehicles);
				const UMilUnitSubsystem::FStrength Strength = Units->ComputeStrength(FormationUnits);
				TotalKilled += Strength.Dead;
				TotalWounded += Strength.Wounded;
				TotalMissing += Strength.Incapacitated;
				TotalCaptured += Strength.Captured;

				FMilBattleFormationResult FormationResult;
				FormationResult.FormationId = Source->FormationId;
				AddPersonnelLosses(*Source, Strength, FormationResult);
				int32 Destroyed = 0, Damaged = 0;
				double FuelNow = 0.0, FuelFull = 0.0, AmmoNow = 0.0, AmmoFull = 0.0;
				FVector Center = FVector::ZeroVector;
				int32 CenterCount = 0;
				for (const FMilUnitId Unit : FormationUnits)
				{
					if (const FMilUnitTransform* Transform = Units->GetStore().FindTransform(Unit))
					{
						Center += Transform->Location;
						++CenterCount;
					}
					const FMilUnitWeaponState* Weapon = Units->GetStore().FindWeaponState(Unit);
					const FMilWeaponStats* Stats = Units->GetStore().FindWeaponStats(Unit);
					if (Weapon && Stats && Stats->MagazineCapacity > 0)
					{
						for (const int32 Rounds : Weapon->Magazines) { AmmoNow += Rounds; }
						AmmoFull += Stats->MagazineCapacity * Weapon->Magazines.Num();
					}
				}
				for (const FMilVehicleId Vehicle : FormationVehicles)
				{
					const int32 Index = Vehicles->GetStore().IndexOf(Vehicle);
					if (Index == INDEX_NONE) { continue; }
					const UMilVehicleDefinition* Definition = Vehicles->GetStore().GetDefinitions()[Index];
					const FMilVehicleState& State = Vehicles->GetStore().GetStates()[Index];
					const FMilVehicleRuntime& Runtime = Vehicles->GetStore().GetRuntimes()[Index];
					Center += Vehicles->GetStore().GetTransforms()[Index].Location;
					++CenterCount;
					Destroyed += State.bDestroyed ? 1 : 0;
					bool bDamaged = false;
					for (int32 Zone = 0; Definition && Zone < Runtime.ZoneHealth.Num() && Zone < Definition->Zones.Num(); ++Zone)
					{
						bDamaged |= Runtime.ZoneHealth[Zone] + KINDA_SMALL_NUMBER < Definition->Zones[Zone].MaxHealth;
					}
					Damaged += !State.bDestroyed && bDamaged ? 1 : 0;
					if (Definition && Definition->Fuel.Capacity > 0.f)
					{
						FuelNow += State.Fuel;
						FuelFull += Definition->Fuel.Capacity;
					}
					if (Definition)
					{
						for (int32 Station = 0; Station < Runtime.Stations.Num() && Station < Definition->WeaponStations.Num(); ++Station)
						{
							for (const int32 Rounds : Runtime.Stations[Station].Rounds) { AmmoNow += Rounds; }
							for (const FMilAmmoLoad& Load : Definition->WeaponStations[Station].Ammo) { AmmoFull += Load.Rounds; }
						}
					}
				}
				AddSystemLosses(*Source, Destroyed, Damaged, FormationResult);
				for (const FMilBattleSupply& Supply : Source->Supply)
				{
					const FString Resource = Supply.ResourceId.ToString();
					const double UsedFraction = Resource.Contains(TEXT("fuel"), ESearchCase::IgnoreCase)
						? (FuelFull > 0.0 ? 1.0 - FuelNow / FuelFull : 0.0)
						: Resource.Contains(TEXT("ammo"), ESearchCase::IgnoreCase) || Resource.Contains(TEXT("munition"), ESearchCase::IgnoreCase)
						? (AmmoFull > 0.0 ? 1.0 - AmmoNow / AmmoFull : 0.0) : 0.0;
					const double Consumed = BoundedConsumption(Supply, UsedFraction);
					if (Consumed > UE_KINDA_SMALL_NUMBER)
					{
						FMilBattleConsumption& Entry = FormationResult.Consumption.AddDefaulted_GetRef();
						Entry.ResourceId = Supply.ResourceId;
						Entry.Consumed = Consumed;
					}
				}
				float Morale = 0.f;
				int32 MoraleCount = 0;
				for (const FMilUnitId Unit : FormationUnits)
				{
					if (const FMilUnitMorale* Value = Units->GetStore().FindMorale(Unit))
					{
						Morale += Value->Morale;
						++MoraleCount;
					}
				}
				FormationResult.MoraleDelta = FMath::Clamp((MoraleCount > 0 ? Morale / MoraleCount : Source->Morale) - Source->Morale, -1.f, 1.f);
				if (CenterCount > 0)
				{
					Center /= CenterCount;
					FormationResult.EndPosition = MilSim::BattleContract::LocalToGeo(Request.Map.Center, FVector2D(Center));
					const FVector2D StartLocal = MilSim::BattleContract::GeoToLocal(Request.Map.Center, Source->Position);
					FVector2D EnemyCenter = FVector2D::ZeroVector;
					int32 EnemyCount = 0;
					for (const FMilBattleFormation& Other : Request.Formations)
					{
						if (Other.Side != Source->Side)
						{
							EnemyCenter += MilSim::BattleContract::GeoToLocal(Request.Map.Center, Other.Position);
							++EnemyCount;
						}
					}
					const FVector2D Forward = EnemyCount > 0 ? (EnemyCenter / EnemyCount - StartLocal).GetSafeNormal() : FVector2D::ZeroVector;
					FormationResult.DisplacementKm = FVector2D::DotProduct(FVector2D(Center) - StartLocal, Forward) / 100000.f;
				}
				else
				{
					FormationResult.EndPosition = Source->Position;
				}
				FormationResult.bWithdrew = (EndReason == EMilBattleEndReason::Withdrawal || EndReason == EMilBattleEndReason::Aborted)
					&& Result.WinningSide >= 0 && Source->Side != Result.WinningSide;
				AdvanceBySide[Source->Side] += FormationResult.DisplacementKm;
				++AdvanceCount[Source->Side];
				Result.Formations.Add(MoveTemp(FormationResult));
			}
		}
		const float Side0 = AdvanceCount[0] > 0 ? AdvanceBySide[0] / AdvanceCount[0] : 0.f;
		const float Side1 = AdvanceCount[1] > 0 ? AdvanceBySide[1] / AdvanceCount[1] : 0.f;
		Result.TerritorialShiftKm = 0.5f * (Side0 - Side1);
		Result.Summary = FString::Printf(TEXT("%s nach %.1f min; Verluste: %d gefallen, %d verwundet, %d vermisst, %d gefangen"),
			Result.WinningSide >= 0 ? *FString::Printf(TEXT("Seite %d gewinnt"), Result.WinningSide) : TEXT("Kein Sieger"),
			Result.PlayedMinutes, TotalKilled, TotalWounded, TotalMissing, TotalCaptured);
		MilSim::BattleContract::Seal(Result);
		if (!MilSim::BattleContract::Validate(Result, &Request, OutProblems))
		{
			return false;
		}
		OutResult = MoveTemp(Result);
		return OutProblems.Num() == Before;
	}
}
