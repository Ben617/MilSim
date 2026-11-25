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
#include "MilCrewSubsystem.h"
#include "MilExperience.h"
#include "MilFatigue.h"
#include "MilGameplayTags.h"
#include "MilSimLog.h"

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
			Force.bHasBattlePosition = true;
			Force.BattlePosition = MilSim::BattleContract::GeoToLocal(Request.Map.Center, Formation.Position);
			const int32 ScenarioSide = Formation.Side == Map2[0] ? 0 : 1;
			Setup.Sides[ScenarioSide].Forces.Add(Force);
		}
		// GS-M5: Aufstellungsraeume um die tatsaechlichen strategischen Positionen. Sie ersetzen bei einem
		// Weltkartengefecht die generischen Karten-/Generatorraeume, bleiben aber innerhalb der Gefechtskarte.
		FVector2D SideCenter[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
		int32 SideCount[2] = { 0, 0 };
		for (const int32 Index : Top)
		{
			const FMilBattleFormation& Formation = Request.Formations[Index];
			if (Formation.Side == 0 || Formation.Side == 1)
			{
				SideCenter[Formation.Side] += MilSim::BattleContract::GeoToLocal(Request.Map.Center, Formation.Position);
				++SideCount[Formation.Side];
			}
		}
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (SideCount[Side] > 0) { SideCenter[Side] /= SideCount[Side]; }
		}
		const FVector2D MapHalf(Request.Map.SizeMetersX * 50.f, Request.Map.SizeMetersY * 50.f);
		for (int32 ScenarioSide = 0; ScenarioSide < 2; ++ScenarioSide)
		{
			const int32 RequestSide = Map2[ScenarioSide];
			FVector2D Spread = FVector2D::ZeroVector;
			for (const int32 Index : Top)
			{
				const FMilBattleFormation& Formation = Request.Formations[Index];
				if (Formation.Side == RequestSide)
				{
					const FVector2D Local = MilSim::BattleContract::GeoToLocal(Request.Map.Center, Formation.Position);
					Spread.X = FMath::Max(Spread.X, FMath::Abs(Local.X - SideCenter[RequestSide].X));
					Spread.Y = FMath::Max(Spread.Y, FMath::Abs(Local.Y - SideCenter[RequestSide].Y));
				}
			}
			FMilDeploymentZone Zone;
			Zone.Name = FString::Printf(TEXT("Geo-Raum Seite %d"), RequestSide);
			Zone.Side = ScenarioSide;
			Zone.HalfExtent = FVector2D(FMath::Clamp(Spread.X + 10000.f, 5000.f, FMath::Max(5000.f, MapHalf.X)),
				FMath::Clamp(Spread.Y + 10000.f, 5000.f, FMath::Max(5000.f, MapHalf.Y)));
			Zone.Center.X = FMath::Clamp(SideCenter[RequestSide].X, -MapHalf.X + Zone.HalfExtent.X, MapHalf.X - Zone.HalfExtent.X);
			Zone.Center.Y = FMath::Clamp(SideCenter[RequestSide].Y, -MapHalf.Y + Zone.HalfExtent.Y, MapHalf.Y - Zone.HalfExtent.Y);
			const FVector2D ToEnemy = SideCenter[1 - RequestSide] - SideCenter[RequestSide];
			Zone.FacingYaw = ToEnemy.IsNearlyZero() ? 0.f
				: static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ToEnemy.Y, ToEnemy.X)));
			Setup.BattleZones.Add(Zone);
		}
		for (const FMilBattleObjective& Objective : Request.Objectives)
		{
			FMilScenarioBattleObjective& Out = Setup.BattleObjectives.AddDefaulted_GetRef();
			Out.ObjectiveId = Objective.ObjectiveId;
			Out.Position = MilSim::BattleContract::GeoToLocal(Request.Map.Center, Objective.Position);
			Out.HeldBySide = Objective.HeldBySide == Map2[0] ? 0 : Objective.HeldBySide == Map2[1] ? 1 : -1;
		}
		OutSetup = MoveTemp(Setup);
		return OutProblems.Num() == Before;
	}

	bool ApplyInitialState(const FMilBattleRequest& Request, UMilScenarioSubsystem& Scenario,
		const int32 SideOfRequest[2], TArray<FString>& OutProblems)
	{
		const int32 Before = OutProblems.Num();
		if (!MilSim::BattleContract::Validate(Request, OutProblems) || !Scenario.GetWorld())
		{
			return false;
		}
		UWorld* World = Scenario.GetWorld();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilUnitSubsystem* Units = World->GetSubsystem<UMilUnitSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
		if (!Orgs || !Units || !Vehicles || !Crew)
		{
			OutProblems.Add(TEXT("Ist-Staerke braucht Organisations-, Einheiten-, Fahrzeug- und Besatzungssystem"));
			return false;
		}
		Scenario.ResetBattleInitialState();
		for (int32 ScenarioSide = 0; ScenarioSide < 2; ++ScenarioSide)
		{
			for (const FMilOrgId Root : Scenario.GetSideOrgs(ScenarioSide))
			{
				const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Root);
				const FMilBattleFormation* Source = Node ? Request.Formations.FindByPredicate(
					[Node](const FMilBattleFormation& F) { return F.FormationId == Node->OriginId; }) : nullptr;
				if (!Source || Source->Side != SideOfRequest[ScenarioSide])
				{
					OutProblems.Add(FString::Printf(TEXT("Szenarioverband %s passt zu keiner Formation seiner Anfrageseite"), *Root.ToString()));
					continue;
				}

				TArray<FMilUnitId> FormationUnits;
				Orgs->GetModel().CollectUnitsRecursive(Root, FormationUnits);
				int32 PersonnelTarget = 0;
				for (const FMilBattlePersonnel& Category : Source->Personnel) { PersonnelTarget += Category.Deployable; }
				const int32 PersonnelKeep = FMath::Min(PersonnelTarget, FormationUnits.Num());
				if (PersonnelTarget > FormationUnits.Num())
				{
					UE_LOG(LogMilSim, Warning, TEXT("%s: Request hat %d einsatzbereite Soldaten, Template nur %d"),
						*Source->FormationId.ToString(), PersonnelTarget, FormationUnits.Num());
				}
				for (int32 Index = FormationUnits.Num() - 1; Index >= PersonnelKeep; --Index)
				{
					const FMilUnitId Unit = FormationUnits[Index];
					Crew->Unseat(Unit, false);
					Orgs->GetModelMutable().UnassignUnit(Unit);
					Units->RemoveUnit(Unit);
					FormationUnits.RemoveAt(Index);
				}
				int32 UnitIndex = 0;
				for (const FMilBattlePersonnel& Category : Source->Personnel)
				{
					for (int32 Count = 0; Count < Category.Deployable && UnitIndex < FormationUnits.Num(); ++Count, ++UnitIndex)
					{
						Scenario.SetBattlePersonnelCategory(FormationUnits[UnitIndex], Category.CategoryId);
					}
				}
				const UMilExperienceDefinition* Experience = Units->GetExperienceDefinition();
				const int32 ExperienceLevel = Experience && !Experience->Levels.IsEmpty()
					? FMath::RoundToInt(FMath::Clamp(Source->Experience, 0.f, 1.f) * (Experience->Levels.Num() - 1)) : INDEX_NONE;
				Scenario.SetBattleInitialExperience(Source->FormationId,
					Experience && Experience->Levels.Num() > 1 && ExperienceLevel != INDEX_NONE
					? static_cast<float>(ExperienceLevel) / (Experience->Levels.Num() - 1) : 0.f);
				for (const FMilUnitId Unit : FormationUnits)
				{
					if (FMilUnitMorale* Morale = Units->GetStoreMutable().FindMoraleMutable(Unit))
					{
						Morale->Morale = FMath::Clamp(Source->Morale, 0.f, 1.f);
					}
					if (FMilUnitFatigue* Fatigue = Units->GetStoreMutable().FindFatigueMutable(Unit))
					{
						Fatigue->Value = 1.f - FMath::Clamp(Source->Readiness, 0.f, 1.f);
					}
					if (ExperienceLevel != INDEX_NONE) { Units->SetExperienceLevel(Unit, ExperienceLevel); }
				}

				TArray<FMilVehicleId> FormationVehicles;
				Orgs->GetModel().CollectVehiclesRecursive(Root, FormationVehicles);
				int32 SystemTarget = 0;
				for (const FMilBattleSystem& System : Source->Systems) { SystemTarget += System.Operational; }
				const int32 SystemKeep = FMath::Min(SystemTarget, FormationVehicles.Num());
				if (SystemTarget > FormationVehicles.Num())
				{
					UE_LOG(LogMilSim, Warning, TEXT("%s: Request hat %d einsatzbereite Systeme, Template nur %d"),
						*Source->FormationId.ToString(), SystemTarget, FormationVehicles.Num());
				}
				for (int32 Index = FormationVehicles.Num() - 1; Index >= SystemKeep; --Index)
				{
					const FMilVehicleId Vehicle = FormationVehicles[Index];
					if (const FMilVehicleRuntime* Runtime = Vehicles->GetStore().FindRuntime(Vehicle))
					{
						const TArray<FMilUnitId> Occupants(Runtime->Seats);
						for (const FMilUnitId Occupant : Occupants) { if (Occupant.IsValid()) { Crew->Unseat(Occupant, false); } }
					}
					Vehicles->RemoveVehicle(Vehicle);
					FormationVehicles.RemoveAt(Index);
				}
				int32 VehicleIndex = 0;
				for (const FMilBattleSystem& System : Source->Systems)
				{
					for (int32 Count = 0; Count < System.Operational && VehicleIndex < FormationVehicles.Num(); ++Count, ++VehicleIndex)
					{
						const FMilVehicleId Vehicle = FormationVehicles[VehicleIndex];
						Scenario.SetBattleSystemCategory(Vehicle, System.SystemId);
						if (Count < System.Damaged)
						{
							const int32 StoreIndex = Vehicles->GetStore().IndexOf(Vehicle);
							FMilVehicleRuntime& Runtime = Vehicles->GetStoreMutable().GetRuntimesMutable()[StoreIndex];
							const UMilVehicleDefinition* Definition = Vehicles->GetStore().GetDefinitions()[StoreIndex];
							if (Definition && !Definition->Zones.IsEmpty() && !Runtime.ZoneHealth.IsEmpty())
							{
								Runtime.ZoneHealth[0] = FMath::Min(Runtime.ZoneHealth[0], Definition->Zones[0].MaxHealth * 0.75f);
								Scenario.MarkBattleSystemInitiallyDamaged(Vehicle);
							}
						}
					}
				}

				// Vorrat auf die physische Kapazitaet des gekuerzten Verbandes abbilden. Unbekannte Ressourcen bleiben
				// unberuehrt; GS-M3 deckt die heute taktisch modellierten Ressourcen Munition und Kraftstoff ab.
				double FuelFull = 0.0, AmmoFull = 0.0;
				for (const FMilUnitId Unit : FormationUnits)
				{
					const FMilUnitWeaponState* Weapon = Units->GetStore().FindWeaponState(Unit);
					const FMilWeaponStats* Stats = Units->GetStore().FindWeaponStats(Unit);
					if (Weapon && Stats) { AmmoFull += Stats->MagazineCapacity * Weapon->Magazines.Num(); }
				}
				for (const FMilVehicleId Vehicle : FormationVehicles)
				{
					const int32 Index = Vehicles->GetStore().IndexOf(Vehicle);
					const UMilVehicleDefinition* Definition = Vehicles->GetStore().GetDefinitions()[Index];
					if (!Definition) { continue; }
					FuelFull += Definition->Fuel.Capacity;
					for (const FMilWeaponStationDef& Station : Definition->WeaponStations)
					{
						for (const FMilAmmoLoad& Load : Station.Ammo) { AmmoFull += Load.Rounds; }
					}
				}
				// Der Request ist autoritativ: Fehlt eine modellierte Ressource, wurde davon nichts uebergeben.
				double FuelAvailable = 0.0, AmmoAvailable = 0.0;
				for (const FMilBattleSupply& Supply : Source->Supply)
				{
					const FString Resource = Supply.ResourceId.ToString();
					if (Resource.Contains(TEXT("fuel"), ESearchCase::IgnoreCase)) { FuelAvailable = FMath::Min(FuelFull, Supply.Available); }
					if (Resource.Contains(TEXT("ammo"), ESearchCase::IgnoreCase) || Resource.Contains(TEXT("munition"), ESearchCase::IgnoreCase))
					{
						AmmoAvailable = FMath::Min(AmmoFull, Supply.Available);
					}
				}
				const double FuelFraction = FuelFull > 0.0 ? FuelAvailable / FuelFull : 0.0;
				const double AmmoFraction = AmmoFull > 0.0 ? AmmoAvailable / AmmoFull : 0.0;
				for (const FMilUnitId Unit : FormationUnits)
				{
					FMilUnitWeaponState* Weapon = Units->GetStoreMutable().FindWeaponStateMutable(Unit);
					const FMilWeaponStats* Stats = Units->GetStore().FindWeaponStats(Unit);
					if (Weapon && Stats)
					{
						for (int32& Rounds : Weapon->Magazines) { Rounds = FMath::FloorToInt(Stats->MagazineCapacity * AmmoFraction); }
					}
				}
				for (const FMilVehicleId Vehicle : FormationVehicles)
				{
					const int32 Index = Vehicles->GetStore().IndexOf(Vehicle);
					const UMilVehicleDefinition* Definition = Vehicles->GetStore().GetDefinitions()[Index];
					Vehicles->GetStoreMutable().GetStatesMutable()[Index].Fuel = Definition ? Definition->Fuel.Capacity * FuelFraction : 0.f;
					FMilVehicleRuntime& Runtime = Vehicles->GetStoreMutable().GetRuntimesMutable()[Index];
					for (int32 Station = 0; Definition && Station < Runtime.Stations.Num() && Station < Definition->WeaponStations.Num(); ++Station)
					{
						for (int32 Ammo = 0; Ammo < Runtime.Stations[Station].Rounds.Num() && Ammo < Definition->WeaponStations[Station].Ammo.Num(); ++Ammo)
						{
							Runtime.Stations[Station].Rounds[Ammo] = FMath::FloorToInt(Definition->WeaponStations[Station].Ammo[Ammo].Rounds * AmmoFraction);
						}
					}
				}
				double ActualFuel = 0.0, ActualAmmo = 0.0;
				for (const FMilUnitId Unit : FormationUnits)
				{
					if (const FMilUnitWeaponState* Weapon = Units->GetStore().FindWeaponState(Unit))
					{
						for (const int32 Rounds : Weapon->Magazines) { ActualAmmo += Rounds; }
					}
				}
				for (const FMilVehicleId Vehicle : FormationVehicles)
				{
					const FMilVehicleState* State = Vehicles->GetStore().FindState(Vehicle);
					const FMilVehicleRuntime* Runtime = Vehicles->GetStore().FindRuntime(Vehicle);
					if (State) { ActualFuel += State->Fuel; }
					if (Runtime)
					{
						for (const FMilWeaponStationState& Station : Runtime->Stations)
						{
							for (const int32 Rounds : Station.Rounds) { ActualAmmo += Rounds; }
						}
					}
				}
				for (const FMilBattleSupply& Supply : Source->Supply)
				{
					const FString Resource = Supply.ResourceId.ToString();
					Scenario.SetBattleInitialSupply(Source->FormationId, Supply.ResourceId,
						Resource.Contains(TEXT("fuel"), ESearchCase::IgnoreCase) ? ActualFuel
						: Resource.Contains(TEXT("ammo"), ESearchCase::IgnoreCase) || Resource.Contains(TEXT("munition"), ESearchCase::IgnoreCase)
						? ActualAmmo : Supply.Available);
				}
			}
		}
		return OutProblems.Num() == Before;
	}

	namespace
	{
		void AddPersonnelLosses(const FMilBattleFormation& Source, const UMilScenarioSubsystem& Scenario,
			TConstArrayView<FMilUnitId> Units, const UMilUnitSubsystem& UnitSubsystem, FMilBattleFormationResult& Out)
		{
			TMap<FName, FMilBattlePersonnelLoss> ByCategory;
			for (const FMilUnitId Unit : Units)
			{
				const FMilUnitHealth* Health = UnitSubsystem.GetStore().FindHealth(Unit);
				if (!Health || (Health->Condition != MilSimTags::Condition_Dead && Health->Condition != MilSimTags::Condition_Wounded
					&& Health->Condition != MilSimTags::Condition_Incapacitated && Health->Condition != MilSimTags::Condition_Captured))
				{
					continue;
				}
				FName Category = Scenario.GetBattlePersonnelCategory(Unit);
				if (Category.IsNone() && !Source.Personnel.IsEmpty()) { Category = Source.Personnel[0].CategoryId; }
				FMilBattlePersonnelLoss& Loss = ByCategory.FindOrAdd(Category);
				Loss.CategoryId = Category;
				Loss.Killed += Health->Condition == MilSimTags::Condition_Dead ? 1 : 0;
				Loss.Wounded += Health->Condition == MilSimTags::Condition_Wounded ? 1 : 0;
				Loss.Missing += Health->Condition == MilSimTags::Condition_Incapacitated ? 1 : 0;
				Loss.Captured += Health->Condition == MilSimTags::Condition_Captured ? 1 : 0;
			}
			for (const FMilBattlePersonnel& Category : Source.Personnel)
			{
				if (FMilBattlePersonnelLoss* Loss = ByCategory.Find(Category.CategoryId))
				{
					Out.PersonnelLosses.Add(*Loss);
				}
			}
		}

		void AddSystemLosses(const FMilBattleFormation& Source, const UMilScenarioSubsystem& Scenario,
			TConstArrayView<FMilVehicleId> Vehicles, const UMilVehicleSubsystem& VehicleSubsystem,
			FMilBattleFormationResult& Out)
		{
			TMap<FName, FMilBattleSystemLoss> BySystem;
			for (const FMilVehicleId Vehicle : Vehicles)
			{
				const int32 Index = VehicleSubsystem.GetStore().IndexOf(Vehicle);
				if (Index == INDEX_NONE) { continue; }
				FName System = Scenario.GetBattleSystemCategory(Vehicle);
				if (System.IsNone() && !Source.Systems.IsEmpty()) { System = Source.Systems[0].SystemId; }
				FMilBattleSystemLoss& Loss = BySystem.FindOrAdd(System);
				Loss.SystemId = System;
				const FMilVehicleState& State = VehicleSubsystem.GetStore().GetStates()[Index];
				if (State.bDestroyed)
				{
					++Loss.Destroyed;
					continue;
				}
				const UMilVehicleDefinition* Definition = VehicleSubsystem.GetStore().GetDefinitions()[Index];
				const FMilVehicleRuntime& Runtime = VehicleSubsystem.GetStore().GetRuntimes()[Index];
				bool bDamaged = false;
				for (int32 Zone = 0; Definition && Zone < Runtime.ZoneHealth.Num() && Zone < Definition->Zones.Num(); ++Zone)
				{
					bDamaged |= Runtime.ZoneHealth[Zone] + KINDA_SMALL_NUMBER < Definition->Zones[Zone].MaxHealth;
				}
				Loss.Damaged += bDamaged && !Scenario.WasBattleSystemInitiallyDamaged(Vehicle) ? 1 : 0;
			}
			for (const FMilBattleSystem& System : Source.Systems)
			{
				if (const FMilBattleSystemLoss* Loss = BySystem.Find(System.SystemId);
					Loss && Loss->Destroyed + Loss->Damaged > 0)
				{
					Out.SystemLosses.Add(*Loss);
				}
			}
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
				AddPersonnelLosses(*Source, Scenario, FormationUnits, *Units, FormationResult);
				double FuelNow = 0.0, AmmoNow = 0.0;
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
					if (Definition && Definition->Fuel.Capacity > 0.f)
					{
						FuelNow += State.Fuel;
					}
					if (Definition)
					{
						for (int32 Station = 0; Station < Runtime.Stations.Num() && Station < Definition->WeaponStations.Num(); ++Station)
						{
							for (const int32 Rounds : Runtime.Stations[Station].Rounds) { AmmoNow += Rounds; }
						}
					}
				}
				AddSystemLosses(*Source, Scenario, FormationVehicles, *Vehicles, FormationResult);
				for (const FMilBattleSupply& Supply : Source->Supply)
				{
					const FString Resource = Supply.ResourceId.ToString();
					const double Initial = Scenario.GetBattleInitialSupply(Source->FormationId, Supply.ResourceId);
					const double Current = Resource.Contains(TEXT("fuel"), ESearchCase::IgnoreCase) ? FuelNow
						: Resource.Contains(TEXT("ammo"), ESearchCase::IgnoreCase) || Resource.Contains(TEXT("munition"), ESearchCase::IgnoreCase)
						? AmmoNow : Initial;
					const double Limit = Supply.MaximumConsumption >= 0.0
						? FMath::Min(Supply.Available, Supply.MaximumConsumption) : Supply.Available;
					const double Consumed = FMath::Clamp(Initial - Current, 0.0, Limit);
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
				if (const UMilExperienceDefinition* Experience = Units->GetExperienceDefinition(); Experience && Experience->Levels.Num() > 1)
				{
					float CurrentExperience = 0.f;
					int32 ExperienceCount = 0;
					for (const FMilUnitId Unit : FormationUnits)
					{
						if (const FMilUnitExperience* Value = Units->GetStore().FindExperience(Unit); Value && Value->Level != INDEX_NONE)
						{
							CurrentExperience += static_cast<float>(Value->Level) / (Experience->Levels.Num() - 1);
							++ExperienceCount;
						}
					}
					const float Current = ExperienceCount > 0 ? CurrentExperience / ExperienceCount
						: Scenario.GetBattleInitialExperience(Source->FormationId);
					FormationResult.ExperienceDelta = FMath::Clamp(Current - Scenario.GetBattleInitialExperience(Source->FormationId), 0.f, 1.f);
				}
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
