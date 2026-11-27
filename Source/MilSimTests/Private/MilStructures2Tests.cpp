#include "Misc/AutomationTest.h"
#include "MilSettlement.h"
#include "MilStructureActor.h"
#include "MilBuildingLayout.h"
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
	// ZG-M8: Nach mehreren vorherigen Karten kam die Strassenflaeche gelegentlich erst nach dem Warten im Navmesh an
	// (der Umbau hatte nach 0,5 s noch nicht begonnen) - bis zu 10 s auf den Strassenweg warten
	const double RoadWaitStart = FPlatformTime::Seconds();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, RoadWaitStart]()
	{
		UWorld* W = World();
		const UMilVehicleMovementSubsystem* Movement = W->GetSubsystem<UMilVehicleMovementSubsystem>();
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
		// Strassenvorzug
		TArray<FVector> Path;
		Movement->PlanLandPath(FVector(-7000.f, -3000.f, 0.f), FVector(7000.f, -3000.f, 0.f), Path, FGameplayTag(), 3.f);
		float MinY = 0.f;
		for (const FVector& P : Path) { MinY = FMath::Min(MinY, static_cast<float>(P.Y)); }
		if (MinY >= -7000.f && FPlatformTime::Seconds() - RoadWaitStart < 10.0)
		{
			return false;
		}
		if (Navigation && Navigation->IsNavigationBuildInProgress())
		{
			return false;
		}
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

// H2-M3: Gebaeudegenerator - gueltige Grundrisse (Raeume decken den Grundriss, alles vom Eingang erreichbar, Treppenhaus je Geschoss),
// Raumfolge ueber Treppen, Halle als ein Raum, alle Gebaeudetypen als Vorgaben
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBuildingGeneratorTest, "MilSim.Core.Structures2.BuildingGenerator",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBuildingGeneratorTest::RunTest(const FString& Parameters)
{
	using namespace MilStruct2Test;
	// Wohnhaus 10 x 8 m, 3 Geschosse, Eingang hinten
	FMilBuildingParams Params;
	Params.RoomSize = 400.f;
	Params.InteriorPerFloor = 3;
	Params.RoofSlots = 2;
	FMilBuildingLayout Layout;
	const TArray<FVector2D> Entrances = { FVector2D(-500.f, 0.f) };
	MilSim::Building::Generate(FVector2D(500.f, 400.f), 3, Entrances, Params, Layout);
	FString Error;
	TestTrue(FString::Printf(TEXT("Grundriss gueltig (%s)"), *Error), MilSim::Building::Validate(Layout, FVector2D(500.f, 400.f), &Error));
	TestEqual(TEXT("3 x 2 Raeume je Geschoss"), Layout.Rooms.Num(), 18);
	TestEqual(TEXT("Treppen: 2 Geschosse + Dach"), Layout.Stairs.Num(), 3);
	TestEqual(TEXT("Innenplaetze"), Layout.Slots.FilterByPredicate([](const FMilStructureSlot& S) { return S.Kind == EMilSlotKind::Interior; }).Num(), 9);
	TestEqual(TEXT("Dachplaetze"), Layout.Slots.FilterByPredicate([](const FMilStructureSlot& S) { return S.Kind == EMilSlotKind::Roof && S.Floor == 3; }).Num(), 2);
	TestTrue(TEXT("kein Fenster vor der Tuer"), !Layout.Openings.ContainsByPredicate([](const FMilBuildingOpening& O)
		{ return O.Kind == EMilSlotKind::Window && O.Floor == 0 && FVector2D::Distance(O.Position, FVector2D(-500.f, 0.f)) < 150.f; }));
	// vom Eingang in den hintersten Raum des Dachgeschosses: ueber die Treppenhaeuser
	const int32 Entry = Layout.RoomAt(0, FVector2D(-450.f, 0.f));
	const int32 Far = Layout.RoomAt(2, FVector2D(450.f, 350.f));
	TArray<int32> Way;
	TestTrue(TEXT("Raumfolge gefunden"), MilSim::Building::FindRoomPath(Layout, Entry, Far, Way));
	TestTrue(FString::Printf(TEXT("Raumfolge fuehrt durch die Treppenhaeuser (%d Raeume)"), Way.Num()),
		Way.Num() >= 5 && Way.ContainsByPredicate([&](int32 R) { return Layout.Rooms[R].bStairwell && Layout.Rooms[R].Floor == 1; }));
	// ohne Tueren im Obergeschoss nicht gueltig
	FMilBuildingLayout Broken = Layout;
	Broken.Doors.RemoveAll([&](const FMilBuildingDoor& D) { return Broken.Rooms[D.RoomA].Floor == 2; });
	TestFalse(TEXT("Grundriss ohne Tueren ungueltig"), MilSim::Building::Validate(Broken, FVector2D(500.f, 400.f)));
	// Halle: ein Raum je Geschoss
	Params.bOpenPlan = true;
	const TArray<FVector2D> HallEntrances = { FVector2D(-2000.f, 0.f) };
	MilSim::Building::Generate(FVector2D(2000.f, 1000.f), 1, HallEntrances, Params, Layout);
	TestEqual(TEXT("Halle: ein Raum"), Layout.Rooms.Num(), 1);
	Error.Reset();
	TestTrue(FString::Printf(TEXT("Halle gueltig (%s)"), *Error), MilSim::Building::Validate(Layout, FVector2D(2000.f, 1000.f), &Error));

	// Alle Gebaeudetypen als Vorgaben des Generators
	const TCHAR* Buildings[] = { TEXT("DA_Building_House"), TEXT("DA_Building_Rowhouse"), TEXT("DA_Building_Apartment"), TEXT("DA_Building_Highrise"),
		TEXT("DA_Building_Warehouse"), TEXT("DA_Building_Farmhouse"), TEXT("DA_Building_Barn"), TEXT("DA_Building_Church"), TEXT("DA_Building_Industry"),
		TEXT("DA_Building_FuelStation") };
	for (const TCHAR* Name : Buildings)
	{
		const UMilStructureDefinition* Definition = LoadStructure(Name);
		if (!TestNotNull(Name, Definition))
		{
			continue;
		}
		const FMilBuildingLayout& L = Definition->GetLayout();
		Error.Reset();
		TestTrue(FString::Printf(TEXT("%s: Grundriss gueltig (%s)"), Name, *Error), MilSim::Building::Validate(L, Definition->HalfExtent, &Error));
		TestTrue(FString::Printf(TEXT("%s: Raeume je Geschoss (%d)"), Name, L.Rooms.Num()), L.Rooms.Num() >= Definition->Floors);
		TestTrue(FString::Printf(TEXT("%s: Fenster vorhanden"), Name), L.Openings.ContainsByPredicate([](const FMilBuildingOpening& O) { return O.Kind == EMilSlotKind::Window; }));
		AddInfo(FString::Printf(TEXT("%s: %d Raeume, %d Tueren, %d Treppen, %d Oeffnungen, %d Plaetze"), Name, L.Rooms.Num(), L.Doors.Num(), L.Stairs.Num(),
			L.Openings.Num(), L.Slots.Num()));
	}
	return true;
}

// H2-M4: begehbare Gebaeude - Gruppe besetzt ein Wohnhaus, laeuft vom Eingang ueber Tueren und die Treppe zu ihren Plaetzen (auch im
// Obergeschoss und auf dem Dach), kommt nach und nach an; Schnittansicht schaltet die Darstellung um
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWalkableBuildingTest, "MilSim.Game.Integration.WalkableBuilding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWalkableBuildingTest::RunTest(const FString& Parameters)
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
		const UMilStructureDefinition* House = LoadStructure(TEXT("DA_Building_House"));
		if (!TestTrue(TEXT("Wohnhaus mit zwei Geschossen"), House && House->Floors == 2))
		{
			return true;
		}
		const FVector Center(-3000.f, 5000.f, 0.f);
		const FTransform Transform(FRotator::ZeroRotator, Center + FVector(0.f, 0.f, House->GetTotalHeight() * 0.5f));
		AMilStructureActor* Actor = W->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		Actor->Definition = House;
		Actor->FinishSpawning(Transform);
		const int32 Building = Actor->GetStructureIndex();
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
		TArray<FMilUnitId> Squad;
		W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(Spawn(W, TEXT("DA_Org_Squad"), FVector(-6000.f, 5000.f, 0.f), false), Squad);
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const int32 Accepted = Engineering->StartOccupy(Squad, Center, Blue);
		TestTrue(FString::Printf(TEXT("Besetzen angenommen (%d)"), Accepted), Accepted > 0);
		// Eintreten abwarten: Laufwege im Gebaeude
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		bool bUpstairsRoute = false, bWalked = false;
		float MaxWalkers = 0.f;
		for (int32 Step = 0; Step < 2400; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			MaxWalkers = FMath::Max(MaxWalkers, static_cast<float>(Engineering->NumIndoorWalkers()));
			for (const FMilUnitId U : Squad)
			{
				TArray<FVector> Route;
				if (Engineering->GetIndoorRoute(U, Route))
				{
					bWalked = true;
					bUpstairsRoute |= Route.ContainsByPredicate([&](const FVector& P) { return P.Z > Center.Z + House->FloorHeight * 0.9f; });
				}
			}
			if (Step > 200 && Engineering->NumIndoorWalkers() == 0 && Engineering->CountOccupants(Building) == Accepted)
			{
				break;
			}
		}
		TestTrue(TEXT("Soldaten laufen im Gebaeude zu ihren Plaetzen"), bWalked);
		TestTrue(TEXT("Laufweg fuehrt die Treppe hinauf"), bUpstairsRoute);
		TestTrue(FString::Printf(TEXT("mehrere gleichzeitig unterwegs (%.0f)"), MaxWalkers), MaxWalkers >= 2.f);
		TestEqual(TEXT("alle angekommen"), Engineering->NumIndoorWalkers(), 0);
		TestEqual(TEXT("alle im Gebaeude"), Engineering->CountOccupants(Building), Accepted);
		int32 Upstairs = 0;
		for (const FMilUnitId U : Squad) { Upstairs += Store.FindTransform(U)->Location.Z > Center.Z + House->FloorHeight * 0.9f ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Plaetze im Obergeschoss bzw. auf dem Dach besetzt (%d)"), Upstairs), Upstairs > 0);
		// Schnittansicht
		Actor->SetCutaway(true);
		TestTrue(TEXT("Schnittansicht an"), Actor->IsCutaway());
		Actor->SetCutaway(false);
		TestFalse(TEXT("Schnittansicht aus"), Actor->IsCutaway());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// H2-M5: Raeumen Raum fuer Raum - Gruppe raeumt ein besetztes Wohnhaus: Raeume nacheinander (auch im Obergeschoss ueber die Treppe),
// Dauer je Raum, Verteidiger fallen aus
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoomClearingTest, "MilSim.Game.Integration.RoomClearing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRoomClearingTest::RunTest(const FString& Parameters)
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
		const UMilStructureDefinition* House = LoadStructure(TEXT("DA_Building_House"));
		if (!TestNotNull(TEXT("Wohnhaus"), House))
		{
			return true;
		}
		const FVector Center(-3000.f, -5000.f, 0.f);
		const FTransform Transform(FRotator::ZeroRotator, Center + FVector(0.f, 0.f, House->GetTotalHeight() * 0.5f));
		AMilStructureActor* Actor = W->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		Actor->Definition = House;
		Actor->FinishSpawning(Transform);
		const int32 Building = Actor->GetStructureIndex();
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		// Rot (Trupp) besetzt das Haus
		const UMilOrgTemplate* TeamTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Fireteam.DA_Org_Fireteam"));
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const FMilOrgId RedTeam = Orgs->SpawnFromTemplate(*TeamTemplate, Red, FTransform(FVector(-1500.f, -5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> RedUnits, BlueUnits;
		Orgs->GetModel().CollectUnitsRecursive(RedTeam, RedUnits);
		Engineering->StartOccupy(RedUnits, Center, Red);
		for (int32 k = 0; k < 1800 && (Engineering->CountOccupants(Building) < RedUnits.Num() || Engineering->NumIndoorWalkers() > 0); ++k) { Simulation->RunStepsImmediately(1); }
		if (!TestEqual(TEXT("Rot im Haus"), Engineering->CountOccupants(Building), RedUnits.Num()))
		{
			return true;
		}
		// Blau (Gruppe) raeumt
		Orgs->GetModel().CollectUnitsRecursive(Spawn(W, TEXT("DA_Org_Squad"), FVector(-6500.f, -5000.f, 0.f), false), BlueUnits);
		TestTrue(TEXT("Raeumen gestartet"), Engineering->StartClearing(BlueUnits, Center, Blue));
		TSet<int32> Visited;
		bool bUpstairs = false;
		int32 Steps = 0;
		// KA-M9: Sicherung und Verluste des Feuerwechsels nur waehrend des Raeumens abfragbar (danach ist der Auftrag weg)
		int32 MaxSecuring = 0;
		int32 HitsTaken = 0;
		int32 HitsDealt = 0;
		for (; Steps < 3600 && Engineering->IsClearing(Building); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
			const int32 Room = Engineering->GetClearingRoom(Building);
			if (Room != INDEX_NONE)
			{
				Visited.Add(Room);
				bUpstairs |= House->GetLayout().Rooms[Room].Floor > 0;
			}
			MaxSecuring = FMath::Max(MaxSecuring, Engineering->GetSecuringCount(Building));
			HitsTaken = FMath::Max(HitsTaken, Engineering->GetClearingFireHitsTaken(Building));
			HitsDealt = FMath::Max(HitsDealt, Engineering->GetClearingFireHitsDealt(Building));
		}
		int32 RedAlive = 0;
		for (const FMilUnitId U : RedUnits) { RedAlive += Store.CanAct(U) ? 1 : 0; }
		AddInfo(FString::Printf(TEXT("Raeumen: %d Raeume besucht, %.1f s, Rot uebrig %d"), Visited.Num(), Steps / 20.f, RedAlive));
		AddInfo(FString::Printf(TEXT("KA-M9: hoechstens %d Sicherungsposten, Feuerwechsel %d Treffer auf den Stosstrupp / %d auf die Verteidiger"),
			MaxSecuring, HitsTaken, HitsDealt));
		TestFalse(TEXT("Raeumen beendet"), Engineering->IsClearing(Building));
		TestTrue(FString::Printf(TEXT("Raum fuer Raum (%d Raeume)"), Visited.Num()), Visited.Num() >= 3);
		TestTrue(TEXT("Obergeschoss ueber die Treppe geraeumt"), bUpstairs);
		TestTrue(FString::Printf(TEXT("Raeumen dauert (%.1f s)"), Steps / 20.f), Steps >= 3 * 20 * UMilEngineeringSubsystem::ClearEmptyRoomSeconds);
		TestTrue(FString::Printf(TEXT("Verteidiger ausgefallen (%d von %d uebrig)"), RedAlive, RedUnits.Num()), RedAlive < RedUnits.Num());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// KA-M9 (C5): Feuerkampf im Raum und Sicherung geraeumter Raeume. Der Test liegt bei den Strukturen, weil das
// Raeumen hier zu Hause ist (H2-M5). Anders als MilSim.Game.Integration.RoomClearing verteidigt hier eine ganze
// Gruppe, und der Stosstrupp hat keine Handgranaten - so bleibt der Raum beim Eintritt besetzt und der
// Feuerwechsel entscheidet, statt dass die Handgranate den Raum vorher leerraeumt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoomFightTest, "MilSim.Game.Integration.RoomFight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRoomFightTest::RunTest(const FString& Parameters)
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
		const UMilStructureDefinition* House = LoadStructure(TEXT("DA_Building_House"));
		if (!TestNotNull(TEXT("Wohnhaus"), House))
		{
			return true;
		}
		const FVector Center(-3000.f, -5000.f, 0.f);
		const FTransform Transform(FRotator::ZeroRotator, Center + FVector(0.f, 0.f, House->GetTotalHeight() * 0.5f));
		AMilStructureActor* Actor = W->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		Actor->Definition = House;
		Actor->FinishSpawning(Transform);
		const int32 Building = Actor->GetStructureIndex();
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		// Rot (Trupp) besetzt das Haus. Eine ganze Gruppe im Haus haelt den Angriff ohne Handgranaten auf
		// (so geht der Stosstrupp im Nahkampf unter); der Trupp besetzt mehrere Raeume und ist zu nehmen.
		const UMilOrgTemplate* SquadTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Fireteam.DA_Org_Fireteam"));
		if (!TestNotNull(TEXT("Truppvorlage"), SquadTemplate))
		{
			return true;
		}
		const FMilOrgId RedSquad = Orgs->SpawnFromTemplate(*SquadTemplate, Red, FTransform(FVector(-1500.f, -5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> RedUnits, BlueUnits;
		Orgs->GetModel().CollectUnitsRecursive(RedSquad, RedUnits);
		Engineering->StartOccupy(RedUnits, Center, Red);
		for (int32 k = 0; k < 2400 && (Engineering->CountOccupants(Building) < RedUnits.Num() || Engineering->NumIndoorWalkers() > 0); ++k) { Simulation->RunStepsImmediately(1); }
		const int32 RedInside = Engineering->CountOccupants(Building);
		if (!TestTrue(FString::Printf(TEXT("Rot im Haus (%d von %d)"), RedInside, RedUnits.Num()), RedInside >= 3))
		{
			return true;
		}
		// Blau (Gruppe) raeumt, dicht am Haus aufgestellt, damit der Stosstrupp zusammen eintritt
		Orgs->GetModel().CollectUnitsRecursive(Spawn(W, TEXT("DA_Org_Squad"), FVector(-4200.f, -5000.f, 0.f), false), BlueUnits);
		// Ohne Handgranaten: der Raum ist beim Eintritt noch besetzt (sonst raeumt die Handgranate ihn vorher)
		for (const FMilUnitId U : BlueUnits) { Store.GetCombatMutable()[Store.IndexOf(U)].Grenades = 0; }
		TestTrue(TEXT("Raeumen gestartet"), Engineering->StartClearing(BlueUnits, Center, Blue));
		int32 Steps = 0;
		int32 MaxSecuring = 0;
		int32 HitsTaken = 0;
		int32 HitsDealt = 0;
		TSet<int32> Visited;
		for (; Steps < 6000 && Engineering->IsClearing(Building); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
			const int32 Room = Engineering->GetClearingRoom(Building);
			if (Room != INDEX_NONE) { Visited.Add(Room); }
			MaxSecuring = FMath::Max(MaxSecuring, Engineering->GetSecuringCount(Building));
			HitsTaken = FMath::Max(HitsTaken, Engineering->GetClearingFireHitsTaken(Building));
			HitsDealt = FMath::Max(HitsDealt, Engineering->GetClearingFireHitsDealt(Building));
		}
		int32 BlueDown = 0, RedAlive = 0;
		for (const FMilUnitId U : BlueUnits) { BlueDown += Store.CanAct(U) ? 0 : 1; }
		for (const FMilUnitId U : RedUnits) { RedAlive += Store.CanAct(U) ? 1 : 0; }
		AddInfo(FString::Printf(TEXT("Raeumen ohne Handgranaten: %.1f s, %d Raeume, hoechstens %d Sicherungsposten"), Steps / 20.f, Visited.Num(), MaxSecuring));
		AddInfo(FString::Printf(TEXT("Feuerwechsel: %d Treffer auf den Stosstrupp, %d auf die Verteidiger; Blau ausgefallen %d, Rot uebrig %d von %d"),
			HitsTaken, HitsDealt, BlueDown, RedAlive, RedUnits.Num()));
		// C5: Der Eintritt in einen besetzten Raum ist ein Feuerkampf - beide Seiten treffen, der Verteidiger
		// an der Tuer oefter (das belegt der Kerntest MilSim.Core.RoomFight.Exchange)
		TestTrue(FString::Printf(TEXT("Verteidiger schiessen auf die Eintretenden (%d Treffer)"), HitsTaken), HitsTaken > 0);
		TestTrue(FString::Printf(TEXT("Eintretende erwidern (%d Treffer)"), HitsDealt), HitsDealt > 0);
		TestTrue(FString::Printf(TEXT("der Eintritt kostet Blau etwas (%d ausgefallen)"), BlueDown), BlueDown > 0);
		// C5: geraeumte Raeume bleiben gesichert, solange der Stosstrupp stark genug ist
		TestTrue(FString::Printf(TEXT("geraeumte Raeume gesichert (%d Posten)"), MaxSecuring), MaxSecuring > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// KA-M10 (C6): Brand im Gebaeude - ein Raum brennt, das Feuer greift auf Nachbarraeume ueber und steigt, die
// Besatzung des brennenden Raumes raeumt ihn (nicht gleich das ganze Haus), brennende Raeume sind unbenutzbar,
// und Pioniere loeschen auf Befehl. Vorher brannte ein Haus nur als Ganzes und niemand konnte loeschen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBuildingFireTest, "MilSim.Game.Integration.BuildingFire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBuildingFireTest::RunTest(const FString& Parameters)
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
		const UMilStructureDefinition* House = LoadStructure(TEXT("DA_Building_House"));
		if (!TestNotNull(TEXT("Wohnhaus"), House) || !TestTrue(TEXT("Wohnhaus ist entzuendlich"), House->Flammability > 0.1f))
		{
			return true;
		}
		const FVector Center(-3000.f, -5000.f, 0.f);
		const FTransform Transform(FRotator::ZeroRotator, Center + FVector(0.f, 0.f, House->GetTotalHeight() * 0.5f));
		AMilStructureActor* Actor = W->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		Actor->Definition = House;
		Actor->FinishSpawning(Transform);
		const int32 Building = Actor->GetStructureIndex();
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FMilBuildingLayout& Layout = House->GetLayout();
		// Eine Gruppe besetzt das Haus (Plaetze in allen Geschossen)
		TArray<FMilUnitId> Squad;
		Orgs->GetModel().CollectUnitsRecursive(Spawn(W, TEXT("DA_Org_Squad"), FVector(-4200.f, -5000.f, 0.f), false), Squad);
		Engineering->StartOccupy(Squad, Center, Blue);
		for (int32 k = 0; k < 2400 && (Engineering->CountOccupants(Building) < Squad.Num() || Engineering->NumIndoorWalkers() > 0); ++k) { Simulation->RunStepsImmediately(1); }
		const int32 Inside = Engineering->CountOccupants(Building);
		if (!TestTrue(FString::Printf(TEXT("Gruppe im Haus (%d von %d)"), Inside, Squad.Num()), Inside >= 5))
		{
			return true;
		}
		// Es faengt in einem Raum des Erdgeschosses an
		TestTrue(TEXT("Brand gelegt"), Engineering->Ignite(Building, 0.25f));
		TestEqual(TEXT("ein Raum brennt, nicht das Haus"), Engineering->NumBurningRooms(Building), 1);
		int32 FirstRoom = INDEX_NONE;
		for (int32 r = 0; r < Layout.Rooms.Num(); ++r)
		{
			if (Engineering->GetRoomFire(Building, r) > 0.f) { FirstRoom = r; }
		}
		TestTrue(TEXT("der brennende Raum liegt im Erdgeschoss"), Layout.Rooms.IsValidIndex(FirstRoom) && Layout.Rooms[FirstRoom].Floor == 0);
		// 60 s brennen lassen
		int32 MaxRooms = 0;
		bool bUpperFloor = false;
		bool bBlocked = false;
		for (int32 k = 0; k < 1200 && Engineering->IsBurning(Building); ++k)
		{
			Simulation->RunStepsImmediately(1);
			MaxRooms = FMath::Max(MaxRooms, Engineering->NumBurningRooms(Building));
			for (int32 r = 0; r < Layout.Rooms.Num(); ++r)
			{
				bUpperFloor |= Engineering->GetRoomFire(Building, r) > 0.f && Layout.Rooms[r].Floor > 0;
				bBlocked |= !Engineering->IsRoomUsable(Building, r);
			}
		}
		int32 StillInside = Engineering->CountOccupants(Building);
		int32 Burning = Engineering->NumBurningRooms(Building);
		AddInfo(FString::Printf(TEXT("Brand nach 60 s: %d brennende Raeume (hoechstens %d von %d), Brand des Hauses %.2f, noch %d von %d Soldaten im Haus"),
			Burning, MaxRooms, Layout.Rooms.Num(), Engineering->GetStructures()[Building].Fire, StillInside, Inside));
		TestTrue(FString::Printf(TEXT("Brand greift im Haus ueber (%d Raeume)"), MaxRooms), MaxRooms > 1);
		TestTrue(TEXT("Feuer steigt in die oberen Geschosse"), bUpperFloor);
		TestTrue(TEXT("brennende Raeume sind unbenutzbar"), bBlocked);
		TestTrue(FString::Printf(TEXT("die Besatzung raeumt die brennenden Raeume (%d von %d noch im Haus)"), StillInside, Inside), StillInside < Inside);
		// Loeschen: ein Pioniertrupp bekaempft den Brand. Zweites Haus 80 m weiter, damit das Feuer nicht
		// uebergreift (Ausbreitung zwischen Gebaeuden bis 20 m Abstand, H2-M6).
		const FVector SecondCenter(5000.f, -5000.f, 0.f);
		const FTransform SecondTransform(FRotator::ZeroRotator, SecondCenter + FVector(0.f, 0.f, House->GetTotalHeight() * 0.5f));
		AMilStructureActor* SecondActor = W->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), SecondTransform);
		SecondActor->Definition = House;
		SecondActor->FinishSpawning(SecondTransform);
		const int32 SecondBuilding = SecondActor->GetStructureIndex();
		TArray<FMilUnitId> Engineers;
		Orgs->GetModel().CollectUnitsRecursive(Spawn(W, TEXT("DA_Org_TeamPioneer"), FVector(1000.f, -5000.f, 0.f), false), Engineers);
		const bool bPioneers = Engineers.ContainsByPredicate([&](FMilUnitId U)
		{
			return W->GetSubsystem<UMilUnitSubsystem>()->HasAnyAbility(U, UMilEngineeringSubsystem::FireFightingAbilities());
		});
		if (!TestTrue(TEXT("Pioniere mit Loeschfaehigkeit vorhanden"), bPioneers))
		{
			return true;
		}
		// Frueher Brand: ein Raum brennt, die Pioniere kommen rechtzeitig
		TestTrue(TEXT("zweites Haus brennt"), Engineering->Ignite(SecondBuilding, 0.25f));
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Loeschen begonnen (%s)"), *Reason),
			Engineering->StartExtinguish(Engineers, SecondCenter, Blue, &Reason)))
		{
			return true;
		}
		const float SecondBefore = Engineering->GetStructures()[SecondBuilding].Fire;
		int32 Steps = 0;
		for (; Steps < 4800 && Engineering->IsExtinguishing(SecondBuilding); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Loeschen (frueher Brand): %.1f s, Brand %.2f -> %.2f, %d Raeume brennen noch"), Steps / 20.f,
			SecondBefore, Engineering->GetStructures()[SecondBuilding].Fire, Engineering->NumBurningRooms(SecondBuilding)));
		TestFalse(TEXT("frueher Brand geloescht"), Engineering->IsBurning(SecondBuilding));
		TestEqual(TEXT("kein Raum brennt mehr"), Engineering->NumBurningRooms(SecondBuilding), 0);
		TestFalse(TEXT("zweites Haus steht noch"), Engineering->GetStructures()[SecondBuilding].bDestroyed);
		// Das erste Haus ist unterdessen verloren: Es brennt weiter oder ist ausgebrannt. Gegen einen
		// entwickelten Brand kommt ein Pioniertrupp nicht an (Wachstum je brennendem Raum gegen
		// Loeschleistung je Pionier) - das ist beabsichtigt, nicht ein Fehler der Loeschrechnung.
		AddInfo(FString::Printf(TEXT("erstes Haus nach dem Loescheinsatz: %d brennende Raeume, ausgebrannt %s"),
			Engineering->NumBurningRooms(Building), Engineering->GetStructures()[Building].bDestroyed ? TEXT("ja") : TEXT("nein")));
		TestTrue(TEXT("das erste Haus ist verloren (brennt weiter oder ausgebrannt)"),
			Engineering->IsBurning(Building) || Engineering->GetStructures()[Building].bDestroyed);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// H2-M6: Brand - Scheune brennt (Besatzung raeumt sie), brennt aus (Truemmer), die Nachbarscheune im Wind faengt Feuer; Betonbau entzuendet sich nicht
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFireTest, "MilSim.Game.Integration.Fire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFireTest::RunTest(const FString& Parameters)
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
		const UMilStructureDefinition* Barn = LoadStructure(TEXT("DA_Building_Barn"));
		const UMilStructureDefinition* Highrise = LoadStructure(TEXT("DA_Building_Highrise"));
		if (!TestTrue(TEXT("Scheune entzuendlich, Hochhaus kaum"), Barn && Highrise && Barn->Flammability > 0.4f && Highrise->Flammability < 0.1f))
		{
			return true;
		}
		auto SpawnAt = [&](const UMilStructureDefinition& Definition, const FVector& At)
		{
			const FTransform Transform(FRotator::ZeroRotator, At + FVector(0.f, 0.f, Definition.GetTotalHeight() * 0.5f));
			AMilStructureActor* Actor = W->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
			Actor->Definition = &Definition;
			Actor->FinishSpawning(Transform);
			return Actor->GetStructureIndex();
		};
		// Wind (Standard 1 m/s nach +X): Scheune A, Nachbarscheune B windabwaerts 25 m
		const FVector AAt(-6000.f, 6000.f, 0.f);
		const int32 A = SpawnAt(*Barn, AAt);
		const int32 B = SpawnAt(*Barn, AAt + FVector(2500.f, 0.f, 0.f));
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
		// Trupp besetzt Scheune A
		TArray<FMilUnitId> Team;
		W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(Spawn(W, TEXT("DA_Org_Fireteam"), AAt - FVector(2000.f, 0.f, 0.f), false), Team);
		Engineering->StartOccupy(Team, AAt, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")));
		for (int32 k = 0; k < 1800 && (Engineering->CountOccupants(A) < Team.Num() || Engineering->NumIndoorWalkers() > 0); ++k) { Simulation->RunStepsImmediately(1); }
		TestEqual(TEXT("Trupp in der Scheune"), Engineering->CountOccupants(A), Team.Num());
		TestTrue(TEXT("Brand gelegt"), Engineering->Ignite(A, 0.2f));
		bool bEvacuated = false, bSpread = false;
		int32 Steps = 0;
		for (; Steps < 6000 && !(Engineering->GetStructures()[A].bDestroyed && bSpread); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
			bEvacuated |= Engineering->IsBurning(A) && Engineering->CountOccupants(A, false) == 0;
			bSpread |= Engineering->IsBurning(B) || Engineering->GetStructures()[B].bDestroyed;
		}
		AddInfo(FString::Printf(TEXT("Brand: %.0f s, A zerstoert %d, B brennt %d"), Steps / 20.f, Engineering->GetStructures()[A].bDestroyed, bSpread));
		TestTrue(TEXT("Besatzung hat die brennende Scheune verlassen"), bEvacuated);
		TestTrue(TEXT("Scheune ausgebrannt (Truemmer)"), Engineering->GetStructures()[A].bDestroyed);
		TestTrue(TEXT("Nachbarscheune im Wind faengt Feuer"), bSpread);
		int32 Alive = 0;
		for (const FMilUnitId U : Team) { Alive += Store.CanAct(U) ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Trupp ueberlebt den Brand (%d)"), Alive), Alive > 0);
		// Hochhaus (Beton): Sprengtreffer entzuenden es praktisch nie
		const int32 H = SpawnAt(*Highrise, FVector(6000.f, -6000.f, 0.f));
		int32 Ignited = 0;
		for (int32 k = 0; k < 20; ++k)
		{
			Engineering->ApplyExplosion(FVector(6000.f, -6000.f - Highrise->HalfExtent.Y - 50.f, 0.f), 300.f, 1.f, EMilStructureThreat::Indirect);
			Ignited += Engineering->IsBurning(H) ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("Betonbau brennt selten (%d)"), Ignited), Ignited <= 10);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// H2-M7: neue Typen - Katalog vollstaendig (Gebaeude aus dem Generator mit gueltigem Grundriss und Plaetzen, Gelaende/Infrastruktur)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStructures2CatalogTest, "MilSim.Core.Structures2.Catalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilStructures2CatalogTest::RunTest(const FString& Parameters)
{
	using namespace MilStruct2Test;
	const TCHAR* Buildings[] = { TEXT("DA_Building_School"), TEXT("DA_Building_Station"), TEXT("DA_Building_Plattenbau"), TEXT("DA_Building_ChurchTower"),
		TEXT("DA_Building_Shelter"), TEXT("DA_Building_Hangar"), TEXT("DA_Building_Silo"), TEXT("DA_Building_Greenhouse"), TEXT("DA_Building_Ruin") };
	for (const TCHAR* Name : Buildings)
	{
		const UMilStructureDefinition* Definition = LoadStructure(Name);
		if (!TestNotNull(Name, Definition))
		{
			continue;
		}
		FString Error;
		TestTrue(FString::Printf(TEXT("%s: Typ gesetzt"), Name), Definition->StructureType.IsValid());
		TestTrue(FString::Printf(TEXT("%s: Grundriss gueltig (%s)"), Name, *Error), MilSim::Building::Validate(Definition->GetLayout(), Definition->HalfExtent, &Error));
		TestTrue(FString::Printf(TEXT("%s: Plaetze aus dem Generator (%d)"), Name, Definition->Slots.Num()), Definition->Slots.Num() > 0
			&& Definition->CountSlots(EMilSlotKind::Door) == Definition->Entrances.Num());
	}
	const UMilStructureDefinition* Tower = LoadStructure(TEXT("DA_Building_ChurchTower"));
	const UMilStructureDefinition* Silo = LoadStructure(TEXT("DA_Building_Silo"));
	TestTrue(TEXT("Kirchturm und Silo: Beobachtung vom Dach"), Tower && Silo && Tower->CountSlots(EMilSlotKind::Roof) > 0 && Silo->CountSlots(EMilSlotKind::Roof) > 0
		&& Silo->GetTotalHeight() >= 2000.f);
	const UMilStructureDefinition* Plattenbau = LoadStructure(TEXT("DA_Building_Plattenbau"));
	TestTrue(TEXT("Plattenbau mit 5 bis 8 Geschossen"), Plattenbau && Plattenbau->Floors >= 5 && Plattenbau->Floors <= 8);
	const UMilStructureDefinition* Greenhouse = LoadStructure(TEXT("DA_Building_Greenhouse"));
	TestTrue(TEXT("Gewaechshaus ohne Deckung"), Greenhouse && Greenhouse->Protection.Rifle >= 0.99f);
	const UMilStructureDefinition* Shelter = LoadStructure(TEXT("DA_Building_Shelter"));
	TestTrue(TEXT("Schutzraum schuetzt stark"), Shelter && Shelter->Protection.Indirect <= 0.2f);
	const UMilStructureDefinition* Ruin = LoadStructure(TEXT("DA_Building_Ruin"));
	TestTrue(TEXT("Ruine vorbeschaedigt"), Ruin && Ruin->InitialHealthFraction < 0.5f);

	const TCHAR* Terrain[] = { TEXT("DA_Terrain_RailEmbankment"), TEXT("DA_Terrain_Ditch"), TEXT("DA_Terrain_Embankment"), TEXT("DA_Terrain_Pylon"),
		TEXT("DA_Terrain_PowerPole"), TEXT("DA_Terrain_Avenue"), TEXT("DA_Terrain_RockPile"), TEXT("DA_Terrain_WoodPile"), TEXT("DA_Terrain_Wreck"),
		TEXT("DA_Terrain_Checkpoint") };
	for (const TCHAR* Name : Terrain)
	{
		const UMilStructureDefinition* Definition = LoadStructure(Name);
		if (TestNotNull(Name, Definition))
		{
			TestTrue(FString::Printf(TEXT("%s: Typ gesetzt, keine Geschosse"), Name), Definition->StructureType.IsValid() && Definition->Floors == 0);
		}
	}
	const UMilStructureDefinition* Rail = LoadStructure(TEXT("DA_Terrain_RailEmbankment"));
	TestTrue(TEXT("Bahndamm sperrt Fahrzeuge, bietet Deckung"), Rail && Rail->ObstacleNav == EMilObstacleNav::VehicleBlocked && Rail->CountSlots(EMilSlotKind::Open) > 0);
	const UMilStructureDefinition* Ditch = LoadStructure(TEXT("DA_Terrain_Ditch"));
	TestTrue(TEXT("Graben bremst Fahrzeuge"), Ditch && Ditch->VehicleSpeedFactor < 0.5f);
	return true;
}

// H2-M8: Uebungskarte L_Structures2_Test (Rauchtest) - Strassennetz, Furt und Bruecke, Ortschaft aus Bausteinen 2.0, beide Seiten;
// Ortschaftsbaustein zur Laufzeit legt Strassen des Strassennetzes an
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStructures2MapTest, "MilSim.Game.Integration.Structures2Map",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilStructures2MapTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(true);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Structures2_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = MilStruct2Test::World();
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		UMilSurfaceSubsystem* Surfaces = W->GetSubsystem<UMilSurfaceSubsystem>();
		int32 Buildings = 0, Walkable = 0;
		for (const FMilStructureState& S : Engineering->GetStructures())
		{
			Buildings += S.Definition && S.Definition->Floors > 0 ? 1 : 0;
			Walkable += S.Definition && S.Definition->Floors > 0 && !S.Definition->GetLayout().Rooms.IsEmpty() ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("Ortschaft (%d Gebaeude)"), Buildings), Buildings >= 25);
		TestEqual(TEXT("alle Gebaeude begehbar"), Walkable, Buildings);
		TestTrue(FString::Printf(TEXT("Strassennetz (%d Strassen)"), Surfaces->NumRoads()), Surfaces->NumRoads() >= 8);
		TestTrue(TEXT("Strassenbruecke"), Engineering->BridgeLoadAt(FVector(-15000.f, 0.f, 0.f)) >= 30.f);
		TestTrue(TEXT("Furt"), Engineering->BridgeLoadAt(FVector(-15000.f, -15000.f, 0.f)) >= UMilEngineeringSubsystem::FordLoadTons);
		TestTrue(TEXT("Untergrund Strasse"), Surfaces->GetSurfaceAt(FVector(-40000.f, 0.f, 0.f)) == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road")));
		int32 Blue = 0, Red = 0;
		for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
		{
			(Identity.Faction == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")) ? Blue : Red)++;
		}
		TestTrue(FString::Printf(TEXT("Beide Seiten (%d/%d)"), Blue, Red), Blue > 20 && Red > 10);
		// Ortschaftsbaustein zur Laufzeit: Strassen des Strassennetzes
		const int32 RoadsBefore = Surfaces->NumRoads();
		const UMilSettlementBlock* Block = LoadObject<UMilSettlementBlock>(nullptr, TEXT("/Game/MilSim/Data/Settlements/DA_Settlement_Checkpoint.DA_Settlement_Checkpoint"));
		if (TestNotNull(TEXT("Baustein Ortseingang"), Block))
		{
			const TArray<int32> Placed = Engineering->SpawnSettlementBlock(*Block, FVector(-40000.f, -30000.f, 0.f), 0.f);
			TestEqual(TEXT("Bauwerke des Bausteins"), Placed.Num(), Block->Entries.Num());
			TestEqual(TEXT("Strassen des Bausteins im Strassennetz"), Surfaces->NumRoads() - RoadsBefore, Block->Roads.Num());
		}
		W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(400);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
