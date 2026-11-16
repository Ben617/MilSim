#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilSupply.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	const UMilStructureDefinition* LoadStructure(const FString& Name)
	{
		return LoadObject<UMilStructureDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Structures/%s.%s"), *Name, *Name));
	}
}

// FW-M3: Bunker und Kampfstaende je Holz und Beton - Beton schuetzt besser, haelt laenger, kostet mehr Arbeit und das Gut
// Beton; Kampfstaende sind 0,8 m eingegraben, ihre Plaetze liegen in der Grube.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFightPositionContentTest, "MilSim.Core.Fieldworks.FightPositions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFightPositionContentTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Concrete = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Concrete"), false);
	const FGameplayTag Material = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"), false);
	if (!TestTrue(TEXT("Gut Beton als Tag"), Concrete.IsValid()))
	{
		return false;
	}
	const UMilSupplyDefinition* ConcreteDef = LoadObject<UMilSupplyDefinition>(nullptr, TEXT("/Game/MilSim/Data/Supply/DA_Supply_Concrete.DA_Supply_Concrete"));
	if (TestNotNull(TEXT("Gueterart Beton"), ConcreteDef))
	{
		TestTrue(TEXT("Gueterart Beton traegt den Tag"), ConcreteDef->Supply == Concrete);
		TestTrue(TEXT("Beton hat ein Gewicht"), ConcreteDef->WeightKg > 0.f);
	}
	const UMilVehicleDefinition* Truck = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_EngineerTruck.DA_Vehicle_EngineerTruck"));
	if (TestNotNull(TEXT("Pionier-Lkw"), Truck))
	{
		TestTrue(TEXT("Pionier-Lkw darf Beton laden"), Truck->Cargo.AllowedSupplies.HasTagExact(Concrete));
	}

	const TCHAR* Kinds[] = { TEXT("Rifle"), TEXT("MG"), TEXT("AT") };
	for (const TCHAR* Kind : Kinds)
	{
		const UMilStructureDefinition* Wood = LoadStructure(FString::Printf(TEXT("DA_Structure_FightPos%sWood"), Kind));
		const UMilStructureDefinition* Beton = LoadStructure(FString::Printf(TEXT("DA_Structure_FightPos%sConcrete"), Kind));
		if (!TestTrue(FString::Printf(TEXT("Kampfstand %s Holz und Beton"), Kind), Wood && Beton))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s Holz: Baumaterial"), Kind), Wood->GetBuildSupply() == Material && Wood->BuildMaterial > 0.f);
		TestTrue(FString::Printf(TEXT("%s Beton: Gut Beton"), Kind), Beton->GetBuildSupply() == Concrete && Beton->BuildMaterial > 0.f);
		TestTrue(FString::Printf(TEXT("%s Beton schuetzt besser"), Kind), Beton->Protection.Indirect < Wood->Protection.Indirect
			&& Beton->Protection.AntiTank < Wood->Protection.AntiTank);
		TestTrue(FString::Printf(TEXT("%s Beton haelt laenger und dauert laenger"), Kind), Beton->MaxHealth > Wood->MaxHealth
			&& Beton->BuildWork > Wood->BuildWork);
		for (const UMilStructureDefinition* Def : { Wood, Beton })
		{
			TestEqual(FString::Printf(TEXT("%s eingegraben 0,8 m"), *Def->GetName()), Def->DigDepth, 80.f);
			const FVector2D Pit = Def->GetDigHalfExtent();
			TestTrue(FString::Printf(TEXT("%s Grube im Grundriss"), *Def->GetName()), Pit.X < Def->HalfExtent.X && Pit.Y < Def->HalfExtent.Y);
			TestTrue(FString::Printf(TEXT("%s mit Plaetzen"), *Def->GetName()), Def->Slots.Num() >= 2);
			for (const FMilStructureSlot& Slot : Def->Slots)
			{
				TestTrue(FString::Printf(TEXT("%s Platz in der Grube"), *Def->GetName()),
					FMath::Abs(Slot.Offset.X) <= Pit.X && FMath::Abs(Slot.Offset.Y) <= Pit.Y);
			}
			TestTrue(FString::Printf(TEXT("%s deckt (Sektor)"), *Def->GetName()), Def->CoverSector > 90.f);
		}
	}
	const UMilStructureDefinition* BunkerWood = LoadStructure(TEXT("DA_Structure_Bunker"));
	const UMilStructureDefinition* BunkerConcrete = LoadStructure(TEXT("DA_Structure_BunkerConcrete"));
	if (TestTrue(TEXT("Bunker Holz und Beton"), BunkerWood && BunkerConcrete))
	{
		TestTrue(TEXT("Bunker Holz: Baumaterial"), BunkerWood->GetBuildSupply() == Material);
		TestTrue(TEXT("Bunker Beton: Gut Beton"), BunkerConcrete->GetBuildSupply() == Concrete);
		TestTrue(TEXT("Bunker Beton schuetzt besser"), BunkerConcrete->Protection.Indirect < BunkerWood->Protection.Indirect);
		TestTrue(TEXT("Sprengladung schadet Beton weniger"), BunkerConcrete->StructureDamage.AntiTank < BunkerWood->StructureDamage.AntiTank);
	}
	return true;
}

// FW-M3: Ein Betonkampfstand verbraucht Beton, nicht Baumaterial. Der Pionier-Lkw fuehrt 15 Einheiten: Der Schuetzen-
// kampfstand (10) wird fertig, der Panzerabwehrkampfstand (14) bleibt danach am Beton haengen ("Beton fehlt").
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilConcreteBuildTest, "MilSim.Game.Integration.ConcreteBuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilConcreteBuildTest::RunTest(const FString& Parameters)
{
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
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Material = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"));
		const FGameplayTag Concrete = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Concrete"));
		const UMilStructureDefinition* Rifle = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.FightPosRifleConcrete")));
		const UMilStructureDefinition* AT = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.FightPosATConcrete")));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_PiGrp.DA_Org_PiGrp"));
		if (!TestNotNull(TEXT("Kampfstand Schuetzen Beton"), Rifle) || !TestNotNull(TEXT("Kampfstand Panzerabwehr Beton"), AT)
			|| !TestNotNull(TEXT("Pioniergruppe"), Template))
		{
			return true;
		}
		const int32 VehiclesBefore = Vehicles->GetStore().Num();
		const FMilOrgId Group = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, 5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Pioneers;
		Orgs->GetModel().CollectUnitsRecursive(Group, Pioneers);
		if (!TestEqual(TEXT("Pionier-Lkw da"), Vehicles->GetStore().Num(), VehiclesBefore + 1))
		{
			return true;
		}
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		const int32 TruckIndex = VehiclesBefore;
		const float ConcreteBefore = VStore.GetRuntimes()[TruckIndex].Cargo.Get(Concrete);
		const float MaterialBefore = VStore.GetRuntimes()[TruckIndex].Cargo.Get(Material);
		TestEqual(TEXT("Pionier-Lkw fuehrt 15 Einheiten Beton"), ConcreteBefore, 15.f, 0.01f);

		auto Build = [&](const UMilStructureDefinition& Def, const FVector& Site, int32 MaxSteps, bool& bShortConcrete) -> int32
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_Build;
			Request.ParameterTag = Def.StructureType;
			Request.Units = Pioneers;
			Request.TargetLocation = Site;
			const int32 Before = Engineering->GetStructures().Num();
			TestTrue(FString::Printf(TEXT("Bauen %s angenommen"), *Def.GetName()), Commands->SubmitRequest(Request).IsAccepted());
			Simulation->RunStepsImmediately(1);
			// Spieltest 2026-11-16: frei gebaut kommt der Eingangsgraben dazu (Kampfstand zuerst, dann die Grabenstuecke)
			if (Engineering->GetStructures().Num() < Before + 1 || Engineering->GetStructures()[Before].Definition != &Def)
			{
				AddError(TEXT("keine Baustelle"));
				return INDEX_NONE;
			}
			TArray<FMilBuildSite> Sites;
			bShortConcrete = false;
			const int32 After = Engineering->GetStructures().Num();
			auto Busy = [&]()
			{
				for (int32 s = Before; s < After; ++s)
				{
					if (Engineering->IsUnderConstruction(s))
					{
						return true;
					}
				}
				return false;
			};
			for (int32 Steps = 0; Steps < MaxSteps && Busy(); ++Steps)
			{
				Simulation->RunStepsImmediately(1);
				if (Steps % 20 == 0)
				{
					Engineering->GetBuildSites(Sites, Blue);
					for (const FMilBuildSite& S : Sites)
					{
						bShortConcrete |= S.Structure == Before && S.bMaterialShort && S.MaterialSupply == Concrete;
					}
				}
			}
			return Before;
		};

		const FVector Truck = VStore.GetTransforms()[TruckIndex].Location;
		bool bShort = false;
		const int32 First = Build(*Rifle, Truck + FVector(0.f, 1000.f, 0.f), 8000, bShort);
		if (First == INDEX_NONE)
		{
			return true;
		}
		TestEqual(TEXT("Schuetzenkampfstand Beton fertig"), Engineering->GetStructures()[First].BuildProgress, 1.f, 0.001f);
		TestFalse(TEXT("dabei nie 'Beton fehlt'"), bShort);
		TestEqual(TEXT("Beton aus dem Lkw"), VStore.GetRuntimes()[TruckIndex].Cargo.Get(Concrete), ConcreteBefore - Rifle->BuildMaterial, 0.01f);
		TestEqual(TEXT("Baumaterial unberuehrt"), VStore.GetRuntimes()[TruckIndex].Cargo.Get(Material), MaterialBefore, 0.01f);

		const int32 Second = Build(*AT, Truck + FVector(0.f, -1000.f, 0.f), 3000, bShort);
		if (Second == INDEX_NONE)
		{
			return true;
		}
		const float Left = ConcreteBefore - Rifle->BuildMaterial;
		TestTrue(TEXT("Panzerabwehrkampfstand haengt am Beton"), Engineering->IsUnderConstruction(Second));
		TestEqual(TEXT("Fortschritt = bezahlter Anteil"), Engineering->GetStructures()[Second].BuildProgress, Left / AT->BuildMaterial, 0.02f);
		TestTrue(TEXT("Baustelle meldet 'Beton fehlt'"), bShort);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
