#include "Misc/AutomationTest.h"
#include "MilGameplayTags.h"
#include "MilCommandSubsystem.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCrewSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilRoadActor.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilSurfaceSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel H2 Strukturen (docs/CONCEPT_STRUCTURES2.md)

namespace MilStruct2Test
{
	UWorld* World() { return AutomationCommon::GetAnyGameWorld(); }

	const UMilStructureDefinition* LoadStructure(const TCHAR* Name)
	{
		return LoadObject<UMilStructureDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Structures/%s.%s"), Name, Name));
	}

	// Vorhandene Einheiten der Testkarte weit weg
	void ClearMap(UWorld* W)
	{
		FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
		TArray<FMilUnitId> All;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { All.Add(Identity.Id); }
		W->GetSubsystem<UMilFormationSubsystem>()->SetDetached(All, true);
		for (int32 i = 0; i < All.Num(); ++i)
		{
			Store.FindTransformMutable(All[i])->Location = FVector(-300000.f - i * 300.f, 300000.f, 0.f);
			Store.FindPathMutable(All[i])->Reset();
		}
		Store.CapturePreviousTransforms();
	}

	FMilOrgId Spawn(UWorld* W, const TCHAR* Name, const FVector& At, bool bMount)
	{
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), Name, Name));
		const FMilOrgId Org = Template ? W->GetSubsystem<UMilOrganizationSubsystem>()->SpawnFromTemplate(*Template,
			FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")), FTransform(At), 250.f) : FMilOrgId();
		if (bMount && Org.IsValid())
		{
			W->GetSubsystem<UMilCrewSubsystem>()->MountImmediately(Org);
		}
		W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(2);
		return Org;
	}

	FMilVehicleId FirstVehicle(UWorld* W, FMilOrgId Org)
	{
		TArray<FMilVehicleId> Vehicles;
		W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectVehiclesRecursive(Org, Vehicles);
		return Vehicles.IsEmpty() ? FMilVehicleId() : Vehicles[0];
	}

	void AddSurface(UWorld* W, const TCHAR* Tag, const FVector& Center, const FVector& Extent)
	{
		AMilSurfaceVolume* Volume = W->SpawnActorDeferred<AMilSurfaceVolume>(AMilSurfaceVolume::StaticClass(), FTransform(Center));
		Volume->Surface = FGameplayTag::RequestGameplayTag(Tag);
		Volume->Priority = 20;
		Volume->Box->SetBoxExtent(Extent);
		Volume->FinishSpawning(FTransform(Center));
		W->GetSubsystem<UMilSurfaceSubsystem>()->RegisterVolume(Volume);
	}

	// Navmesh-Aufbau abwarten (laeuft ueber mehrere Bilder)
	void WaitForNavigation()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
		{
			UNavigationSystemV1* Navigation = World() ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World()) : nullptr;
			return Navigation && !Navigation->IsNavigationBuildInProgress();
		}));
	}
}

// H2-M1: Strasse als Linienzug (Navmesh-Flaeche, Untergrund), Fahrzeug nimmt den Umweg ueber die Strasse; ueber einen Fluss waehlt ein Jeep
// eine tragfaehige Bruecke (nicht den Fusssteg), ein Kampfpanzer die einzige 70-t-Bruecke und faehrt hinueber
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoadsBridgesTest, "MilSim.Game.Integration.RoadsBridges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRoadsBridgesTest::RunTest(const FString& Parameters)
{
	using namespace MilStruct2Test;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		if (!W || W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num() == 0)
		{
			return false;
		}
		ClearMap(W);
		// Strasse in U-Form suedlich der direkten Linie
		AMilRoadActor* Road = W->SpawnActorDeferred<AMilRoadActor>(AMilRoadActor::StaticClass(), FTransform::Identity);
		Road->Points = { FVector(-7000.f, -3000.f, 0.f), FVector(-7000.f, -8500.f, 0.f), FVector(7000.f, -8500.f, 0.f), FVector(7000.f, -3000.f, 0.f) };
		Road->RoadClass = EMilRoadClass::Main;
		Road->FinishSpawning(FTransform::Identity);
		TestTrue(TEXT("Untergrund Strasse auf dem Linienzug"), W->GetSubsystem<UMilSurfaceSubsystem>()->GetSurfaceAt(FVector(0.f, -8500.f, 0.f))
			== FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road")));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	WaitForNavigation();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		const UMilVehicleMovementSubsystem* Movement = W->GetSubsystem<UMilVehicleMovementSubsystem>();
		// Strassenvorzug
		TArray<FVector> Path;
		Movement->PlanLandPath(FVector(-7000.f, -3000.f, 0.f), FVector(7000.f, -3000.f, 0.f), Path, FGameplayTag(), 3.f);
		float MinY = 0.f;
		for (const FVector& P : Path) { MinY = FMath::Min(MinY, static_cast<float>(P.Y)); }
		TestTrue(FString::Printf(TEXT("Fahrzeug nimmt die Strasse (tiefster Punkt y = %.0f)"), MinY), MinY < -7000.f);
		// Fluss ueber die ganze Karte (x = 0) mit Fusssteg (0,5 t), Strassenbruecke (30 t) und Faltbruecke (70 t)
		AddSurface(W, TEXT("MilSim.Surface.Water"), FVector(0.f, 0.f, 0.f), FVector(800.f, 30000.f, 400.f));
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		Engineering->RegisterStructure(*LoadStructure(TEXT("DA_Terrain_Footbridge")), FVector(0.f, 4500.f, 0.f), 0.f, FGameplayTag());
		Engineering->RegisterStructure(*LoadStructure(TEXT("DA_Terrain_Bridge")), FVector(0.f, 1500.f, 0.f), 0.f, FGameplayTag());
		Engineering->RegisterStructure(*LoadStructure(TEXT("DA_Terrain_BridgeAVLB")), FVector(0.f, 8000.f, 0.f), 0.f, FGameplayTag());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	WaitForNavigation();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		const UMilVehicleMovementSubsystem* Movement = W->GetSubsystem<UMilVehicleMovementSubsystem>();
		// Flussquerung: Jeep (3 t) nicht ueber den Fusssteg, Panzer (60 t) nur ueber die Faltbruecke
		auto CrossingY = [&](float Weight, const FVector& From, const FVector& To)
		{
			TArray<FVector> Way;
			Movement->PlanLandPath(From, To, Way, FGameplayTag(), Weight);
			for (const FVector& P : Way)
			{
				if (FMath::Abs(P.X) < 300.f) { return static_cast<float>(P.Y); }
			}
			return -100000.f;
		};
		const float JeepY = CrossingY(3.f, FVector(-5000.f, 4500.f, 0.f), FVector(5000.f, 4500.f, 0.f));
		TestTrue(FString::Printf(TEXT("Jeep quert ueber eine tragfaehige Bruecke (y = %.0f)"), JeepY), FMath::IsNearlyEqual(JeepY, 1500.f, 50.f) || FMath::IsNearlyEqual(JeepY, 8000.f, 50.f));
		const float TankY = CrossingY(60.f, FVector(-5000.f, 4500.f, 0.f), FVector(5000.f, 4500.f, 0.f));
		TestTrue(FString::Printf(TEXT("Panzer plant ueber die Faltbruecke (y = %.0f)"), TankY), FMath::IsNearlyEqual(TankY, 8000.f, 50.f));
		// Panzer faehrt hinueber
		const FMilOrgId Crew = Spawn(W, TEXT("DA_Org_TankCrew"), FVector(-5000.f, 4500.f, 0.f), true);
		const FMilVehicleId Tank = FirstVehicle(W, Crew);
		if (!TestTrue(TEXT("Panzer"), Tank.IsValid()))
		{
			return true;
		}
		W->GetSubsystem<UMilVehicleMovementSubsystem>()->ExecuteMove({ Tank }, FVector(5000.f, 4500.f, 0.f), true);
		W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(1600);
		const FVector At = W->GetSubsystem<UMilVehicleSubsystem>()->GetStore().FindTransform(Tank)->Location;
		TestTrue(FString::Printf(TEXT("Panzer ist drueben (%s)"), *At.ToCompactString()), At.X > 2000.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// H2-M2: Fluss sperrt Infanterie - Gruppe nimmt die Furt; ist die Furt weit weg, schwimmt sie (langsam); Furt fuer Fahrzeuge jeder Last
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFordTest, "MilSim.Game.Integration.Ford",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFordTest::RunTest(const FString& Parameters)
{
	using namespace MilStruct2Test;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		if (!W || W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num() == 0)
		{
			return false;
		}
		ClearMap(W);
		// Fluss ueber die ganze Karte (x = 0), einzige Querung: Furt bei y = 6000
		AddSurface(W, TEXT("MilSim.Surface.Water"), FVector(0.f, 0.f, 0.f), FVector(800.f, 30000.f, 400.f));
		const UMilStructureDefinition* Ford = LoadStructure(TEXT("DA_Terrain_Ford"));
		if (!TestTrue(TEXT("Furt-Definition"), Ford && Ford->bFord))
		{
			return true;
		}
		W->GetSubsystem<UMilEngineeringSubsystem>()->RegisterStructure(*Ford, FVector(0.f, 6000.f, 0.f), 0.f, FGameplayTag());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	WaitForNavigation();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		const UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		TestTrue(TEXT("Furt traegt jede Last"), Engineering->BridgeLoadAt(FVector(0.f, 6000.f, 0.f)) >= 100.f);
		// Kampfpanzer (60 t) plant ueber die Furt
		TArray<FVector> Way;
		W->GetSubsystem<UMilVehicleMovementSubsystem>()->PlanLandPath(FVector(-5000.f, 4000.f, 0.f), FVector(5000.f, 4000.f, 0.f), Way, FGameplayTag(), 60.f);
		TestTrue(TEXT("Panzer quert in der Furt"), Way.ContainsByPredicate([](const FVector& P) { return FMath::Abs(P.X) < 300.f && FMath::IsNearlyEqual(P.Y, 6000.f, 50.f); }));

		FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		auto Order = [&](const TArray<FMilUnitId>& Units, const FVector& Target)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_MoveFast;
			Request.Units = Units;
			Request.TargetLocation = Target;
			W->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
			W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(1);
		};
		auto UsesFord = [&](const TArray<FMilUnitId>& Units)
		{
			return Units.ContainsByPredicate([&](FMilUnitId U)
			{
				const FMilUnitPath* Path = Store.FindPath(U);
				return Path && Path->Waypoints.ContainsByPredicate([](const FVector& P) { return FMath::Abs(P.X) < 300.f && FMath::IsNearlyEqual(P.Y, 6000.f, 50.f); });
			});
		};
		TArray<FMilUnitId> Squad, Swimmers;
		W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(Spawn(W, TEXT("DA_Org_Squad"), FVector(-4000.f, 4500.f, 0.f), false), Squad);
		W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(Spawn(W, TEXT("DA_Org_Squad"), FVector(-2000.f, -8000.f, 0.f), false), Swimmers);
		if (!TestTrue(TEXT("Gruppen erzeugt"), !Squad.IsEmpty() && !Swimmers.IsEmpty()))
		{
			return true;
		}
		// Gruppe nahe der Furt nimmt sie, Gruppe weit weg schwimmt
		Order(Squad, FVector(4000.f, 4500.f, 0.f));
		TestTrue(TEXT("Gruppe plant ueber die Furt"), UsesFord(Squad));
		Order(Swimmers, FVector(2000.f, -8000.f, 0.f));
		TestFalse(TEXT("Entfernte Gruppe plant nicht ueber die Furt (schwimmt)"), UsesFord(Swimmers));
		const FVector SwimStart = Store.FindTransform(Swimmers[0])->Location;
		W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(1200);
		int32 Across = 0, SwimmersAcross = 0;
		for (const FMilUnitId U : Squad) { Across += Store.FindTransform(U)->Location.X > 1000.f ? 1 : 0; }
		for (const FMilUnitId U : Swimmers) { SwimmersAcross += Store.FindTransform(U)->Location.X > 1000.f ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Gruppe ist ueber die Furt drueben (%d/%d)"), Across, Squad.Num()), Across * 2 > Squad.Num());
		TestTrue(FString::Printf(TEXT("Schwimmer sind drueben (%d/%d, Start %s)"), SwimmersAcross, Swimmers.Num(), *SwimStart.ToCompactString()), SwimmersAcross * 2 > Swimmers.Num());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
