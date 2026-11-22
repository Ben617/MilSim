#include "Misc/AutomationTest.h"
#include "MilAirSupportSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilForceCatalog.h"
#include "MilForceSelect.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilRealData.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel EA (EA-M4): Gliederungen je Staat bis zur Brigade (durch Ersetzung, Data/Real/organizations.csv).
// Jede reale Katalog-Gliederung (1) passt zur Gattungstabelle, (2) fuehrt keine allgemeinen Kampfpanzer bzw.
// Schuetzenpanzer mehr (alle ersetzt) und (3) laesst sich aufstellen (Soldaten entstehen).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilForceSelectNationTest, "MilSim.Game.Integration.ForceSelectNations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace MilForceSelectNationTest
{
	// Fahrzeuge der Gliederung rekursiv: allgemeine Kampffahrzeuge (Kampfpanzer, Schuetzenpanzer ohne Staat) und
	// Fahrzeuge des eigenen Staates
	void Count(const UMilOrgTemplate& Template, const FGameplayTag& Nation, int32 Factor, int32& OutGenericCombat, int32& OutOwn, int32 Depth = 0)
	{
		static const FGameplayTag MBT = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleRole.MBT"), false);
		static const FGameplayTag IFV = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleRole.IFV"), false);
		for (const FMilOrgTemplateVehicleSlot& Slot : Template.Vehicles)
		{
			if (!Slot.Vehicle)
			{
				continue;
			}
			const bool bCombat = Slot.Vehicle->VehicleRole.MatchesTagExact(MBT) || Slot.Vehicle->VehicleRole.MatchesTagExact(IFV);
			OutGenericCombat += bCombat && !Slot.Vehicle->Real.Nation.IsValid() ? Slot.Count * Factor : 0;
			OutOwn += Slot.Vehicle->Real.Nation == Nation ? Slot.Count * Factor : 0;
		}
		if (Depth > 10)
		{
			return;
		}
		for (const FMilOrgTemplateChild& Child : Template.Children)
		{
			if (Child.Template)
			{
				Count(*Child.Template, Nation, Factor * FMath::Max(1, Child.Count), OutGenericCombat, OutOwn, Depth + 1);
			}
		}
	}
}

bool FMilForceSelectNationTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::ForceSelect;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	const UMilForceCatalog* Catalog = LoadObject<UMilForceCatalog>(nullptr, TEXT("/Game/MilSim/Data/DA_ForceCatalog.DA_ForceCatalog"));
	if (!TestNotNull(TEXT("Katalog"), Catalog))
	{
		return false;
	}
	// Abdeckung je Staat: Kompanie, Bataillon, Brigade der Hauptgattungen
	TMap<FString, int32> Coverage;
	for (const UMilOrgTemplate* Template : Catalog->RealEntries)
	{
		if (!Template)
		{
			continue;
		}
		Coverage.FindOrAdd(Template->Real.Nation.ToString() + TEXT(" ") + EchelonName(Template->Echelon))++;
		int32 Generic = 0, Own = 0;
		MilForceSelectNationTest::Count(*Template, Template->Real.Nation, 1, Generic, Own);
		TestEqual(*FString::Printf(TEXT("%s: keine allgemeinen Kampf- bzw. Schuetzenpanzer"), *Template->DisplayName.ToString()), Generic, 0);
		const FBranchTable& Table = GetBranchTable();
		TestTrue(*FString::Printf(TEXT("%s: Gattung und Groesse in der Tabelle"), *Template->DisplayName.ToString()),
			Table.Allows(Template->Real.Nation, Template->Branch, Template->Echelon));
	}
	for (const TCHAR* Nation : { TEXT("MilSim.Nation.Germany"), TEXT("MilSim.Nation.USA"), TEXT("MilSim.Nation.Russia") })
	{
		for (const TCHAR* Echelon : { TEXT("Kompanie"), TEXT("Bataillon"), TEXT("Brigade") })
		{
			const FString Key = FString(Nation) + TEXT(" ") + Echelon;
			const int32 N = Coverage.FindRef(Key);
			AddInfo(FString::Printf(TEXT("EA-M4: %s - %d Gliederungen"), *Key, N));
			TestTrue(*FString::Printf(TEXT("%s vorhanden"), *Key), N > 0);
		}
	}

	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Catalog]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		if (!Orgs)
		{
			return false;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		int32 Index = 0, Total = 0;
		for (const UMilOrgTemplate* Template : Catalog->RealEntries)
		{
			if (!Template)
			{
				continue;
			}
			// ND-M7: Kampfflugzeuge werden nicht aufgestellt, sondern fuellen den Luftvorrat
			if (Template->IsAirSupport())
			{
				FMilAirSupportStock Stock;
				TestTrue(*FString::Printf(TEXT("%s ergibt einen Luftvorrat"), *Template->DisplayName.ToString()),
					UMilAirSupportSubsystem::MakeStockFromTemplate(*Template, Blue, Stock) && Stock.Missions > 0 && !Stock.Loadout.IsNull());
				continue;
			}
			const FVector At((Index % 8) * 30000.f - 100000.f, (Index / 8) * 30000.f - 100000.f, 0.f);
			++Index;
			const FMilOrgId Org = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(At), 250.f);
			TArray<FMilUnitId> Units;
			if (Org.IsValid())
			{
				Orgs->GetModel().CollectUnitsRecursive(Org, Units);
			}
			Total += Units.Num();
			TestTrue(*FString::Printf(TEXT("%s laesst sich aufstellen (%d Soldaten)"), *Template->DisplayName.ToString(), Units.Num()), Org.IsValid() && !Units.IsEmpty());
		}
		AddInfo(FString::Printf(TEXT("EA-M4: %d reale Gliederungen aufgestellt, %d Soldaten"), Index, Total));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
