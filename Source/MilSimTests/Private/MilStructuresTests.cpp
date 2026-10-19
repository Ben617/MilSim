#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel Strukturen (H-M1 ff.)
namespace MilStructuresTest
{
	bool NavigationReady(UWorld* World)
	{
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		return Navigation && !Navigation->IsNavigationBuildInProgress();
	}

	const UMilStructureDefinition* LoadBuilding(const TCHAR* Name)
	{
		return LoadObject<UMilStructureDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Structures/%s.%s"), Name, Name));
	}

	// Gebaeude am Boden (Location) aufstellen; liefert den Bauwerksindex
	int32 SpawnBuilding(UWorld* World, const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, const FGameplayTag& Faction)
	{
		const FTransform Transform(FRotator(0.f, Yaw, 0.f), Location + FVector(0.f, 0.f, Definition.GetTotalHeight() * 0.5f));
		AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		Actor->Definition = &Definition;
		Actor->Faction = Faction;
		Actor->FinishSpawning(Transform);
		return Actor->GetStructureIndex();
	}
}

// H-M1: Katalog - Geschosse, Plaetze je Art, Platz in Weltkoordinaten mit Geschosshoehe
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBuildingCatalogTest, "MilSim.Core.Structures.Catalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBuildingCatalogTest::RunTest(const FString& Parameters)
{
	using namespace MilStructuresTest;
	FMilStructureSlot Slot;
	Slot.Offset = FVector2D(500.f, 0.f);
	Slot.Floor = 2;
	const FVector World = MilSim::Structure::SlotLocation(FVector(1000.f, 0.f, 50.f), 90.f, Slot, 300.f);
	TestTrue(TEXT("Platz gedreht und auf Geschosshoehe"), World.Equals(FVector(1000.f, 500.f, 650.f), 1.f));
	for (const TCHAR* Name : { TEXT("DA_Building_House"), TEXT("DA_Building_Rowhouse"), TEXT("DA_Building_Apartment"), TEXT("DA_Building_Highrise"),
		TEXT("DA_Building_Warehouse"), TEXT("DA_Building_Farmhouse"), TEXT("DA_Building_Barn"), TEXT("DA_Building_Church"), TEXT("DA_Building_Industry"),
		TEXT("DA_Building_FuelStation") })
	{
		const UMilStructureDefinition* Definition = LoadBuilding(Name);
		if (!TestNotNull(Name, Definition))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s: Geschosse und Waende"), Name), Definition->Floors >= 1 && Definition->bSolid && !Definition->Entrances.IsEmpty());
		TestTrue(FString::Printf(TEXT("%s: Fenster je Geschoss (%d)"), Name, Definition->CountSlots(EMilSlotKind::Window)),
			Definition->CountSlots(EMilSlotKind::Window) >= 4 * Definition->Floors);
		TestTrue(FString::Printf(TEXT("%s: Tuer je Eingang"), Name), Definition->CountSlots(EMilSlotKind::Door) == Definition->Entrances.Num());
		bool bOutside = true;
		for (const FMilStructureSlot& S : Definition->Slots)
		{
			if (S.Kind == EMilSlotKind::Window)
			{
				bOutside &= !MilSim::Structure::Contains(FVector::ZeroVector, 0.f, Definition->HalfExtent, FVector(S.Offset.X, S.Offset.Y, 0.f));
			}
			TestTrue(FString::Printf(TEXT("%s: Geschoss im Bereich"), Name), S.Floor <= Definition->Floors);
		}
		TestTrue(FString::Printf(TEXT("%s: Fensterplaetze vor der Wand"), Name), bOutside);
	}
	return true;
}

// H-M1: Wohnhaus im PIE - angemeldet mit Plaetzen, Waende sperren Sicht, Navmesh-Loch
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBuildingIntegrationTest, "MilSim.Game.Integration.BuildingSolid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBuildingIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilStructuresTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	TSharedRef<int32> Frames = MakeShared<int32>(0);
	const FVector Center(-3000.f, -5000.f, 0.f);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Center]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0 || !NavigationReady(World))
		{
			return false;
		}
		const UMilStructureDefinition* House = LoadBuilding(TEXT("DA_Building_House"));
		if (!TestNotNull(TEXT("Wohnhaus"), House))
		{
			return true;
		}
		const int32 Index = SpawnBuilding(World, *House, Center, 0.f, FGameplayTag());
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		if (!TestTrue(TEXT("Angemeldet"), Engineering->GetStructures().IsValidIndex(Index)))
		{
			return true;
		}
		TestEqual(TEXT("Boden des Gebaeudes"), static_cast<float>(Engineering->GetStructures()[Index].Location.Z), 0.f, 30.f);
		FHitResult Hit;
		const bool bBlocked = World->LineTraceSingleByChannel(Hit, Center + FVector(-2000.f, 0.f, 150.f), Center + FVector(2000.f, 0.f, 150.f), ECC_WorldStatic);
		TestTrue(TEXT("Waende sperren die Sicht"), bBlocked);
		const bool bOver = World->LineTraceSingleByChannel(Hit, Center + FVector(-2000.f, 0.f, 900.f), Center + FVector(2000.f, 0.f, 900.f), ECC_WorldStatic);
		TestFalse(TEXT("Ueber dem Dach frei"), bOver);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Frames, Center]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		if (++(*Frames) < 5 || !NavigationReady(World))
		{
			return false;
		}
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		FNavLocation Projected;
		TestFalse(TEXT("Kein Navmesh im Gebaeude"), Navigation->ProjectPointToNavigation(Center, Projected, FVector(50.f, 50.f, 300.f)));
		TestTrue(TEXT("Navmesh vor der Tuer"), Navigation->ProjectPointToNavigation(Center + FVector(-800.f, 0.f, 0.f), Projected, FVector(100.f, 100.f, 300.f)));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
