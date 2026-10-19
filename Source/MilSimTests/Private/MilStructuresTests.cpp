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
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilNavigationUtils.h"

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

// H-M2: Gebaeude besetzen - Fenster zur Feindseite zuerst, Soldaten auf Geschosshoehe, Feuer aus den Fenstern, Verlassen beim Bewegen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOccupyIntegrationTest, "MilSim.Game.Integration.Occupy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOccupyIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilStructuresTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0 || !NavigationReady(World))
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilStructureDefinition* House = LoadBuilding(TEXT("DA_Building_House"));
		const UMilOrgTemplate* SquadTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Wohnhaus"), House) || !TestNotNull(TEXT("Gruppe"), SquadTemplate))
		{
			return true;
		}
		const FVector Center(-3000.f, -5000.f, 0.f);
		const int32 Building = SpawnBuilding(World, *House, Center, 0.f, FGameplayTag());
		const FMilOrgId BlueSquad = Orgs->SpawnFromTemplate(*SquadTemplate, Blue, FTransform(FRotator::ZeroRotator, FVector(-6000.f, -5000.f, 0.f)), 250.f);
		const FMilOrgId RedSquad = Orgs->SpawnFromTemplate(*SquadTemplate, Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(5000.f, -5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> BlueUnits, RedUnits;
		Orgs->GetModel().CollectUnitsRecursive(BlueSquad, BlueUnits);
		Orgs->GetModel().CollectUnitsRecursive(RedSquad, RedUnits);
		auto Submit = [&](const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FVector& Target, const FGameplayTag& Param = FGameplayTag())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			const bool bAccepted = Commands->SubmitRequest(Request).IsAccepted();
			Simulation->RunStepsImmediately(1);
			return bAccepted;
		};
		// Feuer halten beim Anmarsch (Gefecht erst aus dem Haus)
		TArray<FMilUnitId> AllBlue, AllRed;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { (Identity.Faction == Blue ? AllBlue : AllRed).Add(Identity.Id); }
		Submit(Blue, MilSimTags::Command_SetROE, AllBlue, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		Submit(Red, MilSimTags::Command_SetROE, AllRed, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		TestTrue(TEXT("Besetzen angenommen"), Submit(Blue, MilSimTags::Command_Occupy, BlueUnits, Center));
		int32 Steps = 0;
		for (; Steps < 1200 && Engineering->CountOccupants(Building) < BlueUnits.Num(); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("%d von %d im Haus nach %.1f s"), Engineering->CountOccupants(Building), BlueUnits.Num(), Steps / 20.f));
		if (!TestEqual(TEXT("Gruppe im Haus"), Engineering->CountOccupants(Building), BlueUnits.Num()))
		{
			return true;
		}
		int32 Upstairs = 0, WestSide = 0, Hidden = 0;
		for (const FMilUnitId U : BlueUnits)
		{
			const FVector L = Store.FindTransform(U)->Location;
			Upstairs += L.Z > 200.f ? 1 : 0;
			WestSide += L.X < Center.X - House->HalfExtent.X ? 1 : 0;
			Hidden += Engineering->GetBuildingMask().IsValidIndex(Store.IndexOf(U)) && Engineering->GetBuildingMask()[Store.IndexOf(U)] == 2 ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("Soldaten oben bzw. auf dem Dach (%d)"), Upstairs), Upstairs > 0);
		TestEqual(TEXT("Keiner an der Rueckseite (Westen)"), WestSide, 0);
		AddInfo(FString::Printf(TEXT("Innenplaetze belegt: %d"), Hidden));
		// Feuer frei aus den Fenstern
		MilTest::SetCombatEnabled(true);
		for (const FMilUnitId U : RedUnits)
		{
			Units->GetStoreMutable().FindHealthMutable(U)->Health = 100000.f;
			Units->GetStoreMutable().FindHealthMutable(U)->MaxHealth = 100000.f;
		}
		const int32 HitsBefore = Combat->GetFactionStats(Blue).EnemyHits;
		Submit(Blue, MilSimTags::Command_SetROE, BlueUnits, FVector::ZeroVector, MilSimTags::ROE_FireAtWill);
		Simulation->RunStepsImmediately(400);
		TestTrue(FString::Printf(TEXT("Treffer aus den Fenstern (%d)"), Combat->GetFactionStats(Blue).EnemyHits - HitsBefore),
			Combat->GetFactionStats(Blue).EnemyHits > HitsBefore);
		TestEqual(TEXT("Beim Feuern im Haus geblieben"), Engineering->CountOccupants(Building), BlueUnits.Num());
		// Bewegungsbefehl: am Eingang heraus
		MilTest::SetCombatEnabled(false);
		Submit(Blue, MilSimTags::Command_Move, BlueUnits, FVector(-7000.f, -5000.f, 0.f));
		TestEqual(TEXT("Alle draussen"), Engineering->CountOccupants(Building, false), 0);
		bool bGround = true;
		for (const FMilUnitId U : BlueUnits) { bGround &= Store.FindTransform(U)->Location.Z < 100.f; }
		TestTrue(TEXT("Auf dem Boden"), bGround);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// H-M3: Gebaeude raeumen (Handgranaten, Nahkampf geschossweise, danach besetzen) und Durchbruch durch Sprengung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilClearBuildingIntegrationTest, "MilSim.Game.Integration.ClearBuilding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilClearBuildingIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilStructuresTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0 || !NavigationReady(World))
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilStructureDefinition* House = LoadBuilding(TEXT("DA_Building_House"));
		const UMilOrgTemplate* SquadTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		const UMilOrgTemplate* TeamTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Fireteam.DA_Org_Fireteam"));
		if (!TestNotNull(TEXT("Wohnhaus"), House) || !TestNotNull(TEXT("Gruppe"), SquadTemplate) || !TestNotNull(TEXT("Trupp"), TeamTemplate))
		{
			return true;
		}
		const FVector Center(-3000.f, -5000.f, 0.f);
		const int32 Building = SpawnBuilding(World, *House, Center, 0.f, FGameplayTag());
		// Rot (Trupp) besetzt das Haus
		const FMilOrgId RedTeam = Orgs->SpawnFromTemplate(*TeamTemplate, Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(-1500.f, -5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> RedUnits;
		Orgs->GetModel().CollectUnitsRecursive(RedTeam, RedUnits);
		TestTrue(TEXT("Rot besetzt"), Engineering->StartOccupy(RedUnits, Center, Red) == RedUnits.Num());
		int32 Steps = 0;
		for (; Steps < 1200 && Engineering->CountOccupants(Building) < RedUnits.Num(); ++Steps) { Simulation->RunStepsImmediately(1); }
		if (!TestEqual(TEXT("Rot im Haus"), Engineering->CountOccupants(Building), RedUnits.Num()))
		{
			return true;
		}
		// Durchbruch: Sprengladung an die Westwand
		Engineering->ApplyExplosion(Center + FVector(-House->HalfExtent.X - 50.f, 0.f, 0.f), 300.f, 150.f, EMilStructureThreat::AntiTank);
		TestEqual(TEXT("Durchbruch als neuer Eingang"), Engineering->GetStructures()[Building].Breaches.Num(), 1);
		// Blau (Gruppe) raeumt
		const FMilOrgId BlueSquad = Orgs->SpawnFromTemplate(*SquadTemplate, Blue, FTransform(FRotator::ZeroRotator, FVector(-6500.f, -5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> BlueUnits;
		Orgs->GetModel().CollectUnitsRecursive(BlueSquad, BlueUnits);
		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_ClearBuilding;
		Request.Units = BlueUnits;
		Request.TargetLocation = Center;
		TestTrue(TEXT("Raeumen angenommen"), Commands->SubmitRequest(Request).IsAccepted());
		Simulation->RunStepsImmediately(1);
		TestTrue(TEXT("Raeumen laeuft"), Engineering->IsClearing(Building));
		for (Steps = 0; Steps < 2400 && Engineering->IsClearing(Building); ++Steps) { Simulation->RunStepsImmediately(1); }
		int32 RedAlive = 0;
		for (const FMilUnitId U : RedUnits) { RedAlive += Store.CanAct(U) ? 1 : 0; }
		int32 BlueAlive = 0;
		for (const FMilUnitId U : BlueUnits) { BlueAlive += Store.CanAct(U) ? 1 : 0; }
		AddInfo(FString::Printf(TEXT("Raeumen nach %.1f s beendet: Rot %d von %d handlungsfaehig, Blau %d von %d"), Steps / 20.f, RedAlive, RedUnits.Num(), BlueAlive, BlueUnits.Num()));
		TestEqual(TEXT("Keine Verteidiger mehr"), Engineering->CountEnemyOccupants(Building, Blue), 0);
		Simulation->RunStepsImmediately(400);
		TestTrue(FString::Printf(TEXT("Blau besetzt das Haus (%d)"), Engineering->CountOccupants(Building)), Engineering->CountOccupants(Building) > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// H-M4: Schadensstufen - beschaedigt, teilweise eingestuerzt (obere Besatzung muss hinaus), Truemmer (Sicht frei, Fahrzeuge gesperrt,
// Infanterie passiert, Deckung); Tankstelle explodiert
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBuildingDamageIntegrationTest, "MilSim.Game.Integration.BuildingDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBuildingDamageIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilStructuresTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	TSharedRef<int32> Building = MakeShared<int32>(INDEX_NONE);
	TSharedRef<int32> Frames = MakeShared<int32>(0);
	const FVector Center(-3000.f, -5000.f, 0.f);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Building, Center]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0 || !NavigationReady(World))
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilStructureDefinition* House = LoadBuilding(TEXT("DA_Building_House"));
		const UMilOrgTemplate* SquadTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Wohnhaus"), House) || !TestNotNull(TEXT("Gruppe"), SquadTemplate))
		{
			return true;
		}
		*Building = SpawnBuilding(World, *House, Center, 0.f, FGameplayTag());
		const FMilOrgId RedSquad = Orgs->SpawnFromTemplate(*SquadTemplate, Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(-1000.f, -5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> RedUnits;
		Orgs->GetModel().CollectUnitsRecursive(RedSquad, RedUnits);
		Engineering->StartOccupy(RedUnits, Center, Red);
		for (int32 Steps = 0; Steps < 1200 && Engineering->CountOccupants(*Building) < RedUnits.Num(); ++Steps) { Simulation->RunStepsImmediately(1); }
		const int32 Inside = Engineering->CountOccupants(*Building);
		int32 Upstairs = 0;
		for (const FMilUnitId U : RedUnits) { Upstairs += Store.FindTransform(U)->Location.Z > 200.f ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Besetzt, oben %d"), Upstairs), Inside == RedUnits.Num() && Upstairs > 0);
		const FMilStructureState& State = Engineering->GetStructures()[*Building];
		// Steilfeuer auf das Haus: beschaedigt, dann teilweise eingestuerzt
		int32 Hits = 0;
		for (; Hits < 20 && State.DamageStage < 1; ++Hits) { Engineering->ApplyExplosion(Center, 600.f, 150.f, EMilStructureThreat::Indirect); }
		TestEqual(TEXT("Beschaedigt"), static_cast<int32>(State.DamageStage), 1);
		for (; Hits < 40 && State.DamageStage < 2; ++Hits) { Engineering->ApplyExplosion(Center, 600.f, 150.f, EMilStructureThreat::Indirect); }
		TestEqual(TEXT("Teilweise eingestuerzt"), static_cast<int32>(State.DamageStage), 2);
		TestEqual(TEXT("Ein Geschoss steht noch"), State.GetStandingFloors(), 1);
		Simulation->RunStepsImmediately(2);
		int32 StillUp = 0;
		for (const FMilUnitId U : RedUnits) { StillUp += Store.CanAct(U) && Store.FindTransform(U)->Location.Z > 200.f ? 1 : 0; }
		TestEqual(TEXT("Niemand mehr oben"), StillUp, 0);
		TestTrue(FString::Printf(TEXT("Obere Besatzung musste hinaus (%d -> %d)"), Inside, Engineering->CountOccupants(*Building)), Engineering->CountOccupants(*Building) < Inside);
		// Zerstoerung: Truemmer
		for (; Hits < 80 && !State.bDestroyed; ++Hits) { Engineering->ApplyExplosion(Center, 600.f, 150.f, EMilStructureThreat::Indirect); }
		TestTrue(TEXT("Truemmer"), State.IsRubble());
		FHitResult Hit;
		TestFalse(TEXT("Sicht ueber die Truemmer frei"), World->LineTraceSingleByChannel(Hit, Center + FVector(-2000.f, 0.f, 150.f), Center + FVector(2000.f, 0.f, 150.f), ECC_WorldStatic));
		TestTrue(TEXT("Truemmer bieten Deckung"), UMilEngineeringSubsystem::RubbleProtection().Rifle < 1.f);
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
		TestTrue(TEXT("Infanterie passiert die Truemmer"), Navigation->ProjectPointToNavigation(Center, Projected, FVector(50.f, 50.f, 300.f)));
		FVector VehiclePoint;
		const bool bVehicle = MilSim::Navigation::ProjectForAgent(World, Center, 150.f, 250.f, VehiclePoint);
		TestTrue(TEXT("Fahrzeuge nicht auf den Truemmern"), !bVehicle || FVector::Dist2D(VehiclePoint, Center) > 400.f);
		// Tankstelle explodiert
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		const UMilStructureDefinition* Fuel = LoadBuilding(TEXT("DA_Building_FuelStation"));
		if (!TestNotNull(TEXT("Tankstelle"), Fuel) || !TestTrue(TEXT("Explosion vorgesehen"), Fuel->ExplosionRadius > 0.f))
		{
			return true;
		}
		const FVector FuelAt(4000.f, -6000.f, 0.f);
		const int32 Station = SpawnBuilding(World, *Fuel, FuelAt, 0.f, FGameplayTag());
		int32 Charges = 0;
		for (; Charges < 40 && !Engineering->GetStructures()[Station].bDestroyed; ++Charges) { Engineering->ApplyExplosion(FuelAt, 300.f, 150.f, EMilStructureThreat::AntiTank); }
		TestTrue(FString::Printf(TEXT("Tankstelle zerstoert (%d Ladungen)"), Charges), Engineering->GetStructures()[Station].bDestroyed);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
