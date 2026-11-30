#include "MilBattleGateway.h"
#include "GameplayTagContainer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MilOrgTemplate.h"
#include "MilSimSettings.h"
#include "MilWorldGenerator.h"
#include "MilScenarioSetup.h"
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
			if (Name.IsEmpty() || Name == TEXT("None"))	// leerer FName der Weltkarte ("None") = ohne Staat
			{
				return FGameplayTag();
			}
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
			// KG-M5: erlaubter Bereich der Gefechtsseite bis 20 x 40 km (Vertrag ohne Obergrenze, CONCEPT_MAPSIZE §5)
			// nur nach oben: kleine Karten ab 500 m (Vertrag) bleiben wie angefragt
			if ((Setup.World.SizeMetersX > MilSim::Scenario::MaxWorldSideMeters || Setup.World.SizeMetersY > MilSim::Scenario::MaxWorldSideMeters
				|| Setup.World.SizeMetersX * Setup.World.SizeMetersY > MilSim::Scenario::MaxWorldAreaSqKm * 1e6f)
				&& MilSim::Scenario::ClampWorldArea(Setup.World, true))
			{
				UE_LOG(LogMilSim, Warning, TEXT("Gefechtsanfrage: Kartengroesse %.0f x %.0f m auf %.0f x %.0f m begrenzt (hoechstens 40 km je Seite, %.0f km2)"),
					Request.Map.SizeMetersX, Request.Map.SizeMetersY, Setup.World.SizeMetersX, Setup.World.SizeMetersY, MilSim::Scenario::MaxWorldAreaSqKm);
			}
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
			if (!Side.Nation.IsEmpty() && Side.Nation != TEXT("None") && !Out.Nation.IsValid() && !Side.Nation.StartsWith(TEXT("state:")))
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

	void AssignPersonnel(int32 NumSoldiers, TConstArrayView<FMilBattlePersonnel> Personnel, TArray<int32>& OutCategoryOfSoldier)
	{
		OutCategoryOfSoldier.Init(Personnel.IsEmpty() ? -2 : INDEX_NONE, FMath::Max(NumSoldiers, 0));
		if (Personnel.IsEmpty())
		{
			return;
		}
		int32 Next = 0;
		for (int32 c = 0; c < Personnel.Num() && Next < NumSoldiers; ++c)
		{
			for (int32 n = 0; n < FMath::Max(Personnel[c].Deployable, 0) && Next < NumSoldiers; ++n)
			{
				OutCategoryOfSoldier[Next++] = c;
			}
		}
	}

	void AssignSystems(TConstArrayView<FString> VehicleDefinitionNames, TConstArrayView<FMilBattleSystem> Systems,
		TArray<int32>& OutSystemOfVehicle, TArray<bool>& OutDamaged)
	{
		const int32 Num = VehicleDefinitionNames.Num();
		OutSystemOfVehicle.Init(Systems.IsEmpty() ? -2 : INDEX_NONE, Num);
		OutDamaged.Init(false, Num);
		if (Systems.IsEmpty())
		{
			return;
		}
		TArray<int32> Free;
		TArray<int32> Used;
		for (const FMilBattleSystem& System : Systems)
		{
			Free.Add(FMath::Max(System.Operational, 0) + FMath::Max(System.Damaged, 0));
			Used.Add(0);
		}
		auto Take = [&](int32 v, int32 s)
		{
			OutSystemOfVehicle[v] = s;
			OutDamaged[v] = Used[s] < FMath::Max(Systems[s].Damaged, 0);
			++Used[s];
			--Free[s];
		};
		// nach Namen
		for (int32 v = 0; v < Num; ++v)
		{
			for (int32 s = 0; s < Systems.Num(); ++s)
			{
				FString Key = Systems[s].SystemId.ToString();
				Key.RemoveFromStart(TEXT("system:"), ESearchCase::IgnoreCase);
				if (Free[s] > 0 && Key.Len() >= 3 && VehicleDefinitionNames[v].Contains(Key, ESearchCase::IgnoreCase))
				{
					Take(v, s);
					break;
				}
			}
		}
		// der Rest der Reihe nach auf freie Plaetze
		for (int32 v = 0; v < Num; ++v)
		{
			if (OutSystemOfVehicle[v] != INDEX_NONE)
			{
				continue;
			}
			for (int32 s = 0; s < Systems.Num(); ++s)
			{
				if (Free[s] > 0)
				{
					Take(v, s);
					break;
				}
			}
		}
	}

	void DistributeFuel(double Available, TConstArrayView<float> TankCapacities, TArray<float>& OutFuel)
	{
		double Total = 0.0;
		for (const float Capacity : TankCapacities)
		{
			Total += FMath::Max(Capacity, 0.f);
		}
		const double Fraction = Total > 0.0 ? FMath::Clamp(FMath::Max(Available, 0.0) / Total, 0.0, 1.0) : 0.0;
		OutFuel.Reset(TankCapacities.Num());
		for (const float Capacity : TankCapacities)
		{
			OutFuel.Add(static_cast<float>(FMath::Max(Capacity, 0.f) * Fraction));
		}
	}

	double FindSupply(TConstArrayView<FMilBattleSupply> Supply, const TCHAR* Term, double* OutMaximumConsumption)
	{
		double Sum = -1.0;
		double Maximum = -1.0;
		for (const FMilBattleSupply& Entry : Supply)
		{
			if (Entry.ResourceId.ToString().Contains(Term, ESearchCase::IgnoreCase))
			{
				Sum = FMath::Max(Sum, 0.0) + FMath::Max(Entry.Available, 0.0);
				if (Entry.MaximumConsumption >= 0.0)
				{
					Maximum = FMath::Max(Maximum, 0.0) + Entry.MaximumConsumption;
				}
			}
		}
		if (OutMaximumConsumption)
		{
			*OutMaximumConsumption = Maximum;
		}
		return Sum;
	}

	int32 LevelOfFraction(float Fraction, int32 NumLevels)
	{
		if (Fraction < 0.f || NumLevels <= 0)
		{
			return INDEX_NONE;
		}
		return FMath::Clamp(FMath::RoundToInt(FMath::Clamp(Fraction, 0.f, 1.f) * (NumLevels - 1)), 0, NumLevels - 1);
	}

	float FractionOfLevel(int32 Level, int32 NumLevels)
	{
		return NumLevels > 1 && Level >= 0 ? FMath::Clamp(static_cast<float>(Level) / (NumLevels - 1), 0.f, 1.f) : 0.f;
	}

	float FatigueOfReadiness(float Readiness)
	{
		return FMath::Clamp((1.f - FMath::Clamp(Readiness, 0.f, 1.f)) * 0.5f, 0.f, 1.f);
	}

	float DisplacementKm(const FVector2D& Start, const FVector2D& End, const FVector2D& TowardEnemy)
	{
		const FVector2D Direction = TowardEnemy.GetSafeNormal();
		return Direction.IsNearlyZero() ? 0.f : static_cast<float>(FVector2D::DotProduct(End - Start, Direction) / 100000.0);
	}

	EMilBattleEndReason EndReasonOf(bool bDecided, int32 Winner, bool bTimeLimit, bool bAborted)
	{
		if (bDecided && Winner != INDEX_NONE)
		{
			return EMilBattleEndReason::Victory;
		}
		if (bDecided && bTimeLimit)
		{
			return EMilBattleEndReason::TimeLimit;
		}
		return bAborted ? EMilBattleEndReason::Aborted : bDecided ? EMilBattleEndReason::TimeLimit : EMilBattleEndReason::None;
	}

	FVector2D ClampIntoZone(const FMilDeploymentZone& Zone, const FVector2D& Point, float Margin)
	{
		const float Yaw = FMath::DegreesToRadians(Zone.FacingYaw);
		const FVector2D AxisX(FMath::Cos(Yaw), FMath::Sin(Yaw));
		const FVector2D AxisY(-AxisX.Y, AxisX.X);
		const FVector2D Local = Point - Zone.Center;
		const float HX = FMath::Max(Zone.HalfExtent.X - Margin, 0.f);
		const float HY = FMath::Max(Zone.HalfExtent.Y - Margin, 0.f);
		const float X = FMath::Clamp(static_cast<float>(FVector2D::DotProduct(Local, AxisX)), -HX, HX);
		const float Y = FMath::Clamp(static_cast<float>(FVector2D::DotProduct(Local, AxisY)), -HY, HY);
		return Zone.Center + AxisX * X + AxisY * Y;
	}
}
