#include "MilBattleGateway.h"
#include "GameplayTagContainer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MilOrgTemplate.h"
#include "MilSimSettings.h"
#include "MilWorldGenerator.h"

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
}
