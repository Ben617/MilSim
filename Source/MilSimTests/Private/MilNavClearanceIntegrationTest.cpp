#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilNavClearanceSubsystem.h"
#include "MilSimulationSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Freiraum-Cache (P3-M6) auf der Stress-Karte: Sicherheitseigenschaft "frei => Navmesh-Strahl nicht blockiert" fuer
// 3 000 zufaellige Strecken im Hindernisfeld, Punkte in Gebaeuden sind nicht frei, offenes Gelaende ist frei.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNavClearanceIntegrationTest, "MilSim.Game.Integration.NavClearance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilNavClearanceIntegrationTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilNavClearanceSubsystem* Clearance = World ? World->GetSubsystem<UMilNavClearanceSubsystem>() : nullptr;
		UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		if (!Clearance || !Navigation || !World->GetSubsystem<UMilSimulationSubsystem>() || Navigation->IsNavigationBuildInProgress())
		{
			return false;
		}

		FRandomStream Random(42);
		int32 Unsafe = 0, Clear = 0, Blocked = 0;
		for (int32 i = 0; i < 3000; ++i)
		{
			// Hindernisfeld liegt bei |x| < 150 m, |y| < 360 m; Strecken bis 6 m (typische Bewegungen zwischen Pruefungen)
			const FVector A(Random.FRandRange(-17000.f, 17000.f), Random.FRandRange(-36000.f, 36000.f), 0.f);
			const FVector B = A + FVector(Random.FRandRange(-600.f, 600.f), Random.FRandRange(-600.f, 600.f), 0.f);
			FNavLocation PA, PB;
			if (!Navigation->ProjectPointToNavigation(A, PA, FVector(1.f, 1.f, 300.f)) || !Navigation->ProjectPointToNavigation(B, PB, FVector(1.f, 1.f, 300.f)))
			{
				continue; // Start/Ende in einem Hindernis
			}
			FVector Hit;
			const bool bBlocked = UNavigationSystemV1::NavigationRaycast(World, PA.Location, PB.Location, Hit);
			const bool bClear = Clearance->IsSegmentClear(PA.Location, PB.Location);
			Clear += bClear ? 1 : 0;
			Blocked += bBlocked ? 1 : 0;
			if (bClear && bBlocked)
			{
				++Unsafe;
				AddError(FString::Printf(TEXT("Als frei gemeldet, aber blockiert: %s -> %s"), *PA.Location.ToString(), *PB.Location.ToString()));
			}
		}
		TestEqual(TEXT("Sicherheit: frei => nie blockiert"), Unsafe, 0);
		TestTrue(FString::Printf(TEXT("Grossteil frei erkannt (%d von 3000)"), Clear), Clear > 1500);
		TestTrue(FString::Printf(TEXT("Stichprobe enthaelt blockierte Strecken (%d)"), Blocked), Blocked > 0);

		// Gebaeudemitte (15 x 15 m bei x = 0, y = -33 m) ist nicht frei; offenes Gelaende weit hinter den Fronten ist frei
		TestFalse(TEXT("Punkt im Gebaeude nicht frei"), Clearance->IsPointClear(FVector(0.f, -33000.f, 0.f)));
		TestTrue(TEXT("Offenes Gelaende frei"), Clearance->IsPointClear(FVector(-50000.f, 0.f, 0.f)));
		AddInfo(FString::Printf(TEXT("Zellen im Cache: %d"), Clearance->NumCachedCells()));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
