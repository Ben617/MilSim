#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"

#if WITH_DEV_AUTOMATION_TESTS

// Wie schnell entsteht das Navmesh um eine neu aufgestellte Gruppe in einer erzeugten Welt? (2026-11-10)
// Ausgangslage, gemessen im Test LongRoute: 202 s bis zum ersten Navmesh am Standort, rund 3 Bauauftraege je
// Sekunde - der Schalter "nur um die Rufer" erreichte die Navmesh-Generatoren nicht, gebaut wurde die ganze Karte.
// Umgebungsvariable MILSIM_NAVDIAG (Bitmaske) fuer Vergleichslaeufe: 1 = Welt ohne Ortschaften,
// 2 = Simulation waehrend des Wartens nicht weiterschalten.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNavBuildRateTest, "MilSim.Game.Integration.NavBuildRate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	struct FNavRateState
	{
		FVector At = FVector::ZeroVector;
		double Start = 0.0;
		double LastReport = 0.0;
		double StepSeconds = 0.0;
		int32 Frames = 0;
		int32 Flags = 0;
		double ReadyAfter = -1.0;
		bool bValid = false;
	};
}

bool FMilNavBuildRateTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	const TSharedRef<FNavRateState> State = MakeShared<FNavRateState>();
	State->Flags = FCString::Atoi(*FPlatformMisc::GetEnvironmentVariable(TEXT("MILSIM_NAVDIAG")));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* Worlds = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		if (!Worlds || !Orgs)
		{
			return false;
		}
		FMilWorldGenSetup Setup;
		if (State->Flags & 1)
		{
			Setup.SettlementsPerSqKm = 0.f;
		}
		FMilWorldGenReport Report;
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt erzeugt (%s)"), *Reason),
			Worlds->GenerateAndBuild(MilSim::Scenario::MakeGenParams(Setup), &Report, &Reason)))
		{
			return true;
		}
		const UMilWorldDescription* Description = Worlds->GetDescription();
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		// Ein Punkt an Land, ein Stueck von der Kartenmitte entfernt (dort steht die Kamera)
		const FVector2D Origin = Description->OriginCm();
		const FVector2D Size = Description->HeightField.SizeCm();
		for (float Fx = 0.25f; Fx < 0.8f && !State->bValid; Fx += 0.05f)
		{
			const FVector Flat(Origin.X + Size.X * Fx, Origin.Y + Size.Y * 0.25f, 0.f);
			if (Description->SurfaceAt(Flat) != Water)
			{
				State->At = FVector(Flat.X, Flat.Y, Worlds->GetHeightAt(Flat));
				State->bValid = true;
			}
		}
		if (!TestTrue(TEXT("Punkt an Land gefunden"), State->bValid))
		{
			return true;
		}
		const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
		for (const ANavigationData* Data : Navigation->NavDataSet)
		{
			if (const ARecastNavMesh* Recast = Cast<ARecastNavMesh>(Data))
			{
				AddInfo(FString::Printf(TEXT("Navmesh %s: Kachel %.0f cm, Zelle %.1f cm, Zellhoehe %.1f cm, Agent r=%.0f h=%.0f, Kacheln jetzt %d"),
					*Recast->GetName(), Recast->TileSizeUU, Recast->GetCellSize(ENavigationDataResolution::Default),
					Recast->GetCellHeight(ENavigationDataResolution::Default), Recast->AgentRadius, Recast->AgentHeight,
					Recast->GetNavMeshTilesCount()));
			}
		}
		AddInfo(FString::Printf(TEXT("Welt %.0f x %.0f m, %d Bauwerke, Schalter %d"), Size.X / 100.f, Size.Y / 100.f,
			Description->Structures.Num(), State->Flags));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		Orgs->SpawnFromTemplate(*Template, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")),
			FTransform(FRotator::ZeroRotator, State->At), 250.f);
		W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(40);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		if (!State->bValid)
		{
			return true;
		}
		const double Now = FPlatformTime::Seconds();
		if (State->Start <= 0.0)
		{
			State->Start = Now;
		}
		++State->Frames;
		if (!(State->Flags & 2))
		{
			const double Before = FPlatformTime::Seconds();
			W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(1);
			State->StepSeconds += FPlatformTime::Seconds() - Before;
		}
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
		FNavLocation Projected;
		const double Waited = Now - State->Start;
		const bool bReady = Navigation->ProjectPointToNavigation(State->At, Projected, FVector(500.f, 500.f, 1000.f));
		if (bReady && State->ReadyAfter < 0.0)
		{
			State->ReadyAfter = Waited;
		}
		const bool bDone = Waited > 60.0 || (bReady && Navigation->GetNumRemainingBuildTasks() == 0);
		if (Waited - State->LastReport > 10.0 || bDone)
		{
			State->LastReport = Waited;
			FString Tiles;
			for (const ANavigationData* Data : Navigation->NavDataSet)
			{
				if (const ARecastNavMesh* Recast = Cast<ARecastNavMesh>(Data))
				{
					Tiles += FString::Printf(TEXT(" %s=%d"), *Recast->GetName(), Recast->GetNavMeshTilesCount());
				}
			}
			AddInfo(FString::Printf(TEXT("%.0f s: %d Bilder (%.0f ms je Bild, davon Simulation %.1f ms), offen %d, laufend %d, Kacheln%s, Navmesh am Standort %s"),
				Waited, State->Frames, Waited * 1000.0 / State->Frames, State->StepSeconds * 1000.0 / State->Frames,
				Navigation->GetNumRemainingBuildTasks(), Navigation->GetNumRunningBuildTasks(), *Tiles,
				State->ReadyAfter >= 0.0 ? *FString::Printf(TEXT("nach %.0f s"), State->ReadyAfter) : TEXT("nein")));
		}
		if (bDone)
		{
			// Vor der Korrektur: 202 s (das Navmesh wurde trotz Rufern ueber die ganze Karte gebaut, in 128-m-Kacheln).
			// Danach gemessen: 9 s. Die Schranke laesst Luft fuer langsamere Rechner und einen vollen Testlauf.
			TestTrue(FString::Printf(TEXT("Navmesh am Standort einer neu aufgestellten Gruppe binnen 45 s (%.0f s)"), State->ReadyAfter),
				State->ReadyAfter >= 0.0 && State->ReadyAfter < 45.0);
		}
		return bDone;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
