#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilStructureSlot.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest-Befund S3-6 (Benutzer, 2026-11-02): "Beim Gebaeude besetzen bleibt der Soldat ausserhalb des
// Gebaeudes stehen." Im Protokoll der Sitzung wurde der Befehl **angenommen** ("Bauernhaus (34): 1 Soldaten
// besetzen, 19 Plaetze frei gewesen") - der Platz war also vergeben, nur hineingekommen ist niemand.
// Der vorhandene Test MilSim.Game.Integration.Occupy laeuft auf einer gebauten Karte; dieser hier nimmt die
// Lage des Spielers: eine **erzeugte** Welt mit ihren Gebaeuden.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOccupyGeneratedTest, "MilSim.Game.Integration.OccupyGenerated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOccupyGeneratedTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	const TSharedRef<int32> Building = MakeShared<int32>(INDEX_NONE);
	const TSharedRef<TArray<FMilUnitId>> Squad = MakeShared<TArray<FMilUnitId>>();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Building, Squad]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* Worlds = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Worlds || !Engineering || !Orgs || !Commands || !Simulation)
		{
			return false;
		}
		FMilWorldGenSetup Setup;
		FMilWorldGenReport Report;
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt erzeugt (%s)"), *Reason),
			Worlds->GenerateAndBuild(MilSim::Scenario::MakeGenParams(Setup), &Report, &Reason)))
		{
			return true;
		}
		// Ein Gebaeude mit Plaetzen aus der erzeugten Welt
		int32 Best = INDEX_NONE;
		int32 BestSlots = 0;
		for (int32 s = 0; s < Engineering->GetStructures().Num(); ++s)
		{
			const FMilStructureState& Structure = Engineering->GetStructures()[s];
			const int32 Slots = Structure.Definition ? Structure.Definition->GetSlots().Num() : 0;
			if (Slots > BestSlots)
			{
				BestSlots = Slots;
				Best = s;
			}
		}
		if (!TestTrue(FString::Printf(TEXT("ein Gebaeude mit Plaetzen gefunden (%d Bauwerke)"),
			Engineering->GetStructures().Num()), Best != INDEX_NONE))
		{
			return true;
		}
		*Building = Best;
		const FMilStructureState& Target = Engineering->GetStructures()[Best];
		AddInfo(FString::Printf(TEXT("Gebaeude %s mit %d Plaetzen bei %s"),
			*Target.Definition->DisplayName.ToString(), BestSlots, *Target.Location.ToCompactString()));

		// Gruppe 50 m daneben aufstellen
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector At = Target.Location + FVector(5000.f, 0.f, 0.f);
		const FMilOrgId Org = Orgs->SpawnFromTemplate(*Template, Blue,
			FTransform(FRotator::ZeroRotator, FVector(At.X, At.Y, Worlds->GetHeightAt(At))), 250.f);
		Orgs->GetModel().CollectUnitsRecursive(Org, *Squad);
		Simulation->RunStepsImmediately(40);
		return TestTrue(TEXT("die Gruppe steht"), Squad->Num() > 4);
	}));

	// Dem Navmesh Zeit geben (es entsteht um die Gruppe herum; echte Ticks noetig)
	{
		const TSharedRef<double> Started = MakeShared<double>(0.0);
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Started]()
		{
			if (*Started <= 0.0)
			{
				*Started = FPlatformTime::Seconds();
			}
			return FPlatformTime::Seconds() - *Started > 25.0;
		}));
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Building, Squad]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Engineering || !Commands || !Simulation || *Building == INDEX_NONE || Squad->IsEmpty())
		{
			return true;
		}
		const FMilStructureState& Target = Engineering->GetStructures()[*Building];
		FMilCommandRequest Occupy;
		Occupy.IssuerFaction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		Occupy.CommandType = MilSimTags::Command_Occupy;
		Occupy.Units = *Squad;
		Occupy.TargetLocation = Target.Location;
		Occupy.bImmediate = true;
		if (!TestTrue(TEXT("Befehl angenommen"), Commands->SubmitRequest(Occupy).IsAccepted()))
		{
			return true;
		}
		// Bis zu zwei Minuten: hingehen, eintreten, zum Platz laufen
		int32 Inside = 0;
		for (int32 Second = 0; Second < 120 && Inside < Squad->Num(); ++Second)
		{
			Simulation->RunStepsImmediately(20);
			Inside = Engineering->CountOccupants(*Building, true);
			if (Second == 9 || Second == 29 || Second == 59)
			{
				AddInfo(FString::Printf(TEXT("nach %d s: %d von %d im Gebaeude"), Second + 1, Inside, Squad->Num()));
			}
		}
		AddInfo(FString::Printf(TEXT("am Ende: %d von %d Soldaten im Gebaeude"), Inside, Squad->Num()));
		// Der Befund des Spielers: Der Befehl wird angenommen, aber niemand kommt hinein.
		TestTrue(FString::Printf(TEXT("die Gruppe kommt ins Gebaeude (%d von %d)"), Inside, Squad->Num()),
			Inside >= Squad->Num() / 2);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
