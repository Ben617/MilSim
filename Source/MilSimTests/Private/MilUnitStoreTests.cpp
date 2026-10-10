#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "MilGameplayTags.h"
#include "MilOrgInstantiation.h"
#include "MilOrgTemplate.h"
#include "MilUnitStore.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilUnitStoreTest, "MilSim.Core.UnitStore.AddRemove",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilUnitStoreTest::RunTest(const FString& Parameters)
{
	FMilUnitStore Store;
	FMilUnitStats Stats;
	Stats.MoveSpeed = 123.f;

	TArray<FMilUnitId> Ids;
	for (int32 i = 0; i < 4; ++i)
	{
		FMilUnitSpawnParams Params;
		Params.Location = FVector(i * 100.f, 0.f, 0.f);
		Params.Org = FMilOrgId(7);
		Ids.Add(Store.Add(FPrimaryAssetId(TEXT("MilUnitDefinition"), TEXT("Test")), Stats, Params));
	}

	TestEqual(TEXT("Anzahl"), Store.Num(), 4);
	TestEqual(TEXT("Arrays gleich lang"), Store.GetTransforms().Num(), Store.GetIdentities().Num());
	TestEqual(TEXT("Startzustand Idle"), Store.GetOrderStates()[0].State, MilSimTags::UnitState_Idle.GetTag());
	TestEqual(TEXT("Stats kopiert"), Store.FindStats(Ids[2])->MoveSpeed, 123.f);
	TestEqual(TEXT("Org gesetzt"), Store.FindIdentity(Ids[1])->OrgId, FMilOrgId(7));

	// Entfernen in der Mitte: letzte Einheit rutscht nach, IDs bleiben gueltig
	TestTrue(TEXT("Entfernen"), Store.Remove(Ids[1]));
	TestFalse(TEXT("Doppelt entfernen"), Store.Remove(Ids[1]));
	TestEqual(TEXT("Anzahl nach Entfernen"), Store.Num(), 3);
	TestFalse(TEXT("Entfernte ID unbekannt"), Store.Contains(Ids[1]));
	TestNull(TEXT("Kein Zugriff auf Entfernte"), Store.FindTransform(Ids[1]));
	for (const int32 i : { 0, 2, 3 })
	{
		const FMilUnitTransform* T = Store.FindTransform(Ids[i]);
		if (TestNotNull(TEXT("Verbleibende Einheit auffindbar"), T))
		{
			TestEqual(TEXT("Daten folgen der ID nach Swap"), T->Location.X, i * 100.0);
		}
		TestEqual(TEXT("Identitaet passt zum Index"), Store.GetIdentities()[Store.IndexOf(Ids[i])].Id, Ids[i]);
	}

	FMilUnitSpawnParams Params;
	const FMilUnitId NewId = Store.Add(FPrimaryAssetId(), Stats, Params);
	TestTrue(TEXT("Keine Wiederverwendung von IDs"), NewId.Value > Ids[3].Value);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCountTemplateUnitsTest, "MilSim.Core.Organization.CountTemplateUnits",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCountTemplateUnitsTest::RunTest(const FString& Parameters)
{
	UMilUnitDefinition* Def = NewObject<UMilUnitDefinition>(GetTransientPackage());
	UMilOrgTemplate* Team = NewObject<UMilOrgTemplate>(GetTransientPackage());
	Team->Units.Add({ Def, FGameplayTag(), 4, false });
	UMilOrgTemplate* Squad = NewObject<UMilOrgTemplate>(GetTransientPackage());
	Squad->Units.Add({ Def, FGameplayTag(), 1, true });
	Squad->Units.Add({ nullptr, FGameplayTag(), 5, false }); // leerer Slot zaehlt nicht
	Squad->Children.Add({ Team, 2 });

	TestEqual(TEXT("Gruppe = 1 + 2*4"), MilSim::CountTemplateUnits(*Squad), 9);

	UMilOrgTemplate* Cyclic = NewObject<UMilOrgTemplate>(GetTransientPackage());
	Cyclic->Units.Add({ Def, FGameplayTag(), 1, false });
	Cyclic->Children.Add({ Cyclic, 1 });
	TestEqual(TEXT("Zyklus durch Tiefe begrenzt"), MilSim::CountTemplateUnits(*Cyclic, 3), 4);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
