#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Befehlsketten im PIE (P4-M5), direkte Schritte, Kampf/KI aus:
// (1) Zug-Angriff auf einen Ort -> Kettenauftrag mit Teilauftraegen (1 Gruppe Feuerunterstuetzung = Verteidigen an
//     eigener Position, 2 Gruppen Angreifen, Fuehrung Halten); vorgehende Gruppen erreichen ihre seitlich gestaffelten
//     Ziele, Kettenauftrag erfuellt, Unterstuetzung kniet, keine Einheit traegt danach noch einen Teilauftrag;
// (2) Neuplanung: alle vorgehenden Gruppen fallen aus -> Unterstuetzung geht selbst vor, Kettenauftrag laeuft weiter
//     und wird erfuellt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilChainIntegrationTest, "MilSim.Game.Integration.CommandChain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilChainIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!UnitSys || UnitSys->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = UnitSys->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));

		FMilOrgId Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; }
		}
		TArray<FMilUnitId> Units;
		Model.CollectUnitsRecursive(Platoon, Units);
		auto Assault = [&](const FVector& Target)
		{
			TArray<FMilUnitId> Active = Units;
			Active.RemoveAll([&Store](FMilUnitId U) { return !Store.CanAct(U); });
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_Assault;
			Request.Units = Active;
			Request.TargetLocation = Target;
			const FMilCommandId Id = Commands->SubmitRequest(Request).CommandId;
			Simulation->RunStepsImmediately(1);
			return Id;
		};
		auto Find = [Orders](FMilCommandId Id) -> const FMilOrder*
		{
			if (const FMilOrder* Active = Orders->FindOrder(Id)) { return Active; }
			return Orders->GetHistory().FindByPredicate([Id](const FMilOrder& O) { return O.Id == Id; });
		};
		auto RunUntilDone = [&](FMilCommandId Id, int32 MaxSteps)
		{
			for (int32 i = 0; i < MaxSteps && Orders->FindOrder(Id); ++i)
			{
				Simulation->RunStepsImmediately(1);
			}
		};
		FVector Center;
		Store.ComputeCentroid(Units, Center);

		// (1) Zerlegung
		const FMilCommandId Chain = Assault(Center + FVector(-4000.f, 0.f, 0.f));
		const FMilOrder* ChainOrder = Orders->FindOrder(Chain);
		if (!TestNotNull(TEXT("Kettenauftrag aktiv"), ChainOrder) || !TestTrue(TEXT("Ist Kette"), ChainOrder->bIsChain))
		{
			return true;
		}
		int32 Supports = 0, Maneuvers = 0, Holds = 0;
		TArray<FMilCommandId> ManeuverIds;
		FMilCommandId SupportId;
		for (const FMilCommandId Child : ChainOrder->Children)
		{
			const FMilOrder* C = Orders->FindOrder(Child);
			if (!C) { continue; }
			if (C->Type == MilSimTags::Command_Defend) { ++Supports; SupportId = Child; TestFalse(TEXT("Unterstuetzung nicht erforderlich"), C->bRequiredForParent); }
			if (C->Type == MilSimTags::Command_Assault) { ++Maneuvers; ManeuverIds.Add(Child); TestTrue(TEXT("Vorgehen erforderlich"), C->bRequiredForParent); }
			if (C->Type == MilSimTags::Command_Hold) { ++Holds; }
		}
		TestEqual(TEXT("1 Gruppe Feuerunterstuetzung"), Supports, 1);
		TestEqual(TEXT("2 Gruppen gehen vor"), Maneuvers, 2);
		TestEqual(TEXT("Fuehrung haelt"), Holds, 1);
		if (ManeuverIds.Num() == 2)
		{
			const double Spread = FVector::Dist2D(Find(ManeuverIds[0])->TargetLocation, Find(ManeuverIds[1])->TargetLocation);
			TestTrue(FString::Printf(TEXT("Ziele seitlich gestaffelt (%.0f cm)"), Spread), FMath::IsNearlyEqual(Spread, 2500.0, 10.0));
		}
		const TArray<FMilUnitId> SupportUnits = Find(SupportId) ? Find(SupportId)->Units : TArray<FMilUnitId>();
		RunUntilDone(Chain, 2500);
		const FMilOrder* ChainDone = Find(Chain);
		TestTrue(FString::Printf(TEXT("Kettenauftrag erfuellt (%s)"), ChainDone ? LexToString(ChainDone->Status) : TEXT("-")),
			ChainDone && ChainDone->Status == EMilOrderStatus::Succeeded);
		int32 Kneeling = 0;
		for (const FMilUnitId U : SupportUnits) { Kneeling += Store.FindPosture(U)->Target == MilSimTags::Posture_Kneeling ? 1 : 0; }
		TestEqual(TEXT("Unterstuetzung kniet"), Kneeling, SupportUnits.Num());
		int32 StillAssigned = 0;
		for (const FMilUnitId U : Units) { StillAssigned += Store.FindOrderState(U)->CurrentCommand.IsValid() ? 1 : 0; }
		TestEqual(TEXT("Keine Einheit traegt noch einen Teilauftrag"), StillAssigned, 0);

		// (2) Neuplanung
		Store.ComputeCentroid(Units, Center);
		const FMilCommandId Chain2 = Assault(Center + FVector(5000.f, 0.f, 0.f));
		const FMilOrder* Chain2Order = Orders->FindOrder(Chain2);
		if (!TestNotNull(TEXT("Zweite Kette aktiv"), Chain2Order))
		{
			return true;
		}
		FMilCommandId Support2;
		TArray<FMilUnitId> ToKill;
		for (const FMilCommandId Child : Chain2Order->Children)
		{
			const FMilOrder* C = Orders->FindOrder(Child);
			if (C && C->Type == MilSimTags::Command_Assault) { ToKill.Append(C->Units); }
			if (C && C->Type == MilSimTags::Command_Defend) { Support2 = Child; }
		}
		const TArray<FMilUnitId> Support2Units = Find(Support2)->Units;
		for (const FMilUnitId U : ToKill) { UnitSys->ApplyDamage(U, 10000.f); }
		Simulation->RunStepsImmediately(2);
		TestNotNull(TEXT("Kette laeuft nach Ausfall der Vorgehenden weiter"), Orders->FindOrder(Chain2));
		const FMilOrder* Replanned = Orders->FindOrder(Store.FindOrderState(Support2Units[0])->CurrentCommand);
		TestTrue(TEXT("Unterstuetzung hat jetzt einen Angriffsauftrag"), Replanned && Replanned->Type == MilSimTags::Command_Assault && Replanned->Parent == Chain2);
		RunUntilDone(Chain2, 2500);
		const FMilOrder* Chain2Done = Find(Chain2);
		TestTrue(TEXT("Neu geplante Kette erfuellt"), Chain2Done && Chain2Done->Status == EMilOrderStatus::Succeeded);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
