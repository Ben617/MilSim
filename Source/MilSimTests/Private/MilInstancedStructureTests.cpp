#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilEngineeringSubsystem.h"
#include "MilInstancedStructures.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest 2026-11-16: Hecken als Instanzen. Sie sind der Simulation bekannt wie vorher, sperren Sicht und Schuss
// (Abfrage auf WorldStatic), verschwinden zerstoert und kommen instand gesetzt zurueck.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilInstancedStructureTest, "MilSim.Game.Integration.InstancedHedges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilInstancedStructureTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* Worlds = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilStructureDefinition* Hedge = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Terrain_Hedge.DA_Terrain_Hedge"));
		if (!Worlds || !Engineering || !TestNotNull(TEXT("Hecke"), Hedge))
		{
			return true;
		}
		TestTrue(TEXT("Hecke ist als Instanz vorgesehen"), Hedge->bWorldInstance && AMilInstancedStructures::CanInstance(*Hedge));
		UMilWorldDescription* World = NewObject<UMilWorldDescription>(W);
		World->InitGrid(600.f, 600.f, 10.f, 20.f, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"), false));
		const FVector2D At = World->OriginCm() + World->HeightField.SizeCm() * 0.5;
		World->AddStructure(Hedge, At, 0.f);	// Laengsachse Y, 10 m lang, 1,2 m breit
		World->SetZone(0, At + FVector2D(-20000.0, 0.0), FVector2D(5000.0, 5000.0), FText::FromString(TEXT("Blau")));
		World->SetZone(1, At + FVector2D(20000.0, 0.0), FVector2D(5000.0, 5000.0), FText::FromString(TEXT("Rot")));
		const int32 Before = Engineering->GetStructures().Num();
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt gebaut (%s)"), *Reason), Worlds->Build(World, &Reason)))
		{
			return true;
		}
		TestEqual(TEXT("eine Instanz, kein Actor"), Worlds->NumInstancedStructures(), 1);
		TestEqual(TEXT("als Bauwerk gezaehlt"), Worlds->NumBuiltStructures(), 1);
		int32 Index = INDEX_NONE;
		for (int32 s = Before; s < Engineering->GetStructures().Num(); ++s)
		{
			Index = Engineering->GetStructures()[s].Definition == Hedge ? s : Index;
		}
		if (!TestTrue(TEXT("der Simulation bekannt"), Index != INDEX_NONE))
		{
			return true;
		}
		TestFalse(TEXT("ohne Actor"), Engineering->GetStructures()[Index].Actor.IsValid());
		AMilInstancedStructures* Instanced = nullptr;
		for (TActorIterator<AMilInstancedStructures> It(W); It; ++It)
		{
			Instanced = *It;
		}
		if (!TestNotNull(TEXT("Instanz-Actor"), Instanced))
		{
			return true;
		}
		// Sicht und Schuss: quer durch die Hecke (entlang X) in 1 m Hoehe
		const FVector Ground = Engineering->GetStructures()[Index].Location;
		auto Blocked = [W, Ground]()
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(MilHedgeTest), false);
			return W->LineTraceSingleByChannel(Hit, Ground + FVector(-1000.f, 0.f, 100.f), Ground + FVector(1000.f, 0.f, 100.f), ECC_WorldStatic, Params);
		};
		TestTrue(TEXT("die Hecke sperrt Sicht und Schuss"), Blocked());
		TestTrue(TEXT("sichtbar"), Instanced->IsShown(Index));
		Engineering->DestroyStructure(Index);
		TestFalse(TEXT("zerstoert: verschwunden"), Instanced->IsShown(Index));
		TestFalse(TEXT("zerstoert: sperrt nicht mehr"), Blocked());
		Engineering->OnStructureRestored.Broadcast(Index);
		TestTrue(TEXT("instand gesetzt: wieder da"), Instanced->IsShown(Index) && Blocked());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
