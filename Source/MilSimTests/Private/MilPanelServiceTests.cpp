#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilForceSelect.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilTestHelpers.h"
#include "MilVehicleList.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest 2026-11-16 (Kampfoberflaeche): Teilstreitkraft aus der Gattung - Heeresflieger zum Heer, fliegende
// Verbaende zur Luftwaffe, Flotte zur Marine.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilServiceOfBranchTest, "MilSim.Core.ForceSelect.ServiceOfBranch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilServiceOfBranchTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::ForceSelect;
	auto T = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(Name, false); };
	TestEqual(TEXT("Panzertruppe -> Heer"), ServiceOfBranch(T(TEXT("MilSim.Branch.Armor"))), T(TEXT("MilSim.Service.Army")));
	TestEqual(TEXT("Heeresflieger -> Heer"), ServiceOfBranch(T(TEXT("MilSim.Branch.Aviation"))), T(TEXT("MilSim.Service.Army")));
	TestEqual(TEXT("Fliegende Verbaende -> Luftwaffe"), ServiceOfBranch(T(TEXT("MilSim.Branch.CombatAviation"))), T(TEXT("MilSim.Service.AirForce")));
	TestEqual(TEXT("Flotte -> Marine"), ServiceOfBranch(T(TEXT("MilSim.Branch.Naval"))), T(TEXT("MilSim.Service.Navy")));
	TestEqual(TEXT("Luftlandetruppen (nur Russland) -> Heer"), ServiceOfBranch(T(TEXT("MilSim.Branch.Airborne"))), T(TEXT("MilSim.Service.Army")));
	TestFalse(TEXT("ohne Gattung: unbekannt"), ServiceOfBranch(FGameplayTag()).IsValid());
	return true;
}

// Fahrzeugbaum in der Gliederung: eine Panzergrenadierkompanie steht im Reiter Heer mit allen Fahrzeugen, unter der
// Kompanie die Zuege und Gruppen; im Reiter Luftwaffe steht sie nicht.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleHierarchyTest, "MilSim.Game.Integration.VehicleHierarchy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleHierarchyTest::RunTest(const FString& Parameters)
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
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_PzGrenKp.DA_Org_DEU_PzGrenKp"));
		if (!Orgs || !TestNotNull(TEXT("Kompanie"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FMilOrgId Company = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FVector(-80000.f, -80000.f, 0.f)), 250.f);
		TestTrue(TEXT("Kompanie aufgestellt"), Company.IsValid());
		TestEqual(TEXT("Kompanie im Reiter Heer"), MilSim::VehicleList::ServiceIndexOf(Orgs->GetModel(), Company), 0);
		TArray<FMilVehicleListEntry> Entries;
		MilSim::VehicleList::Build(W, EMilVehicleListFilter::Own, Blue, Entries);
		TArray<FMilVehicleTreeNode> Army, AirForce;
		MilSim::VehicleList::BuildHierarchy(Orgs->GetModel(), Entries, 0, Army);
		MilSim::VehicleList::BuildHierarchy(Orgs->GetModel(), Entries, 1, AirForce);
		int32 InArmy = 0, Depth = 0;
		TFunction<void(const FMilVehicleTreeNode&, int32)> Walk = [&](const FMilVehicleTreeNode& Node, int32 Level)
		{
			if (Node.Entry != INDEX_NONE)
			{
				Depth = FMath::Max(Depth, Level);
			}
			for (const FMilVehicleTreeNode& Child : Node.Children)
			{
				Walk(Child, Level + 1);
			}
		};
		for (const FMilVehicleTreeNode& Root : Army)
		{
			InArmy += Root.CountVehicles();
			Walk(Root, 0);
		}
		AddInfo(FString::Printf(TEXT("%d Fahrzeuge, im Reiter Heer %d, tiefstes Fahrzeug auf Ebene %d"), Entries.Num(), InArmy, Depth));
		TestTrue(TEXT("Fahrzeuge vorhanden"), Entries.Num() > 0);
		TestEqual(TEXT("alle Fahrzeuge im Reiter Heer"), InArmy, Entries.Num());
		TestTrue(TEXT("in der Gliederung (Fraktion, Kompanie, Zug, Gruppe, Fahrzeug)"), Depth >= 3);
		TestTrue(TEXT("Reiter Luftwaffe leer"), AirForce.IsEmpty());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
