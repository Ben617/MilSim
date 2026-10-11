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

// Kontext-Auftraege im PIE (P4-M4), direkte Schritte, Kampf/KI aus:
// Auftraege an eine Gruppe (nicht zerlegt). Verteidigen (Ankunft -> knien, Auftrag bleibt aktiv; Abloesung -> erfuellt), Beobachten (liegen, Feuer halten),
// Stellung halten (Bewegung endet sofort), Angreifen auf eine Einheit (befohlenes Ziel, Vorgehen), Rueckzug (weg vom Gegner).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilContextOrdersIntegrationTest, "MilSim.Game.Integration.ContextOrders",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilContextOrdersIntegrationTest::RunTest(const FString& Parameters)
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
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		FMilOrgId Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; }
		}
		// Gruppe statt Zug: Auftraege an Zuege werden ab P4-M5 in Befehlsketten zerlegt (eigener Test)
		const FMilOrgId Squad = Model.FindOrg(Platoon)->Children[0];
		TArray<FMilUnitId> Units, RedUnits;
		Model.CollectUnitsRecursive(Squad, Units);
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			if (Identity.Faction == Red) { RedUnits.Add(Identity.Id); }
		}
		auto Submit = [&](const FGameplayTag& Type, const FVector& Target, FMilUnitId TargetUnit = FMilUnitId())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.TargetLocation = Target;
			Request.TargetUnit = TargetUnit;
			const FMilCommandId Id = Commands->SubmitRequest(Request).CommandId;
			Simulation->RunStepsImmediately(1);
			return Id;
		};
		auto CountPosture = [&](const FGameplayTag& Posture)
		{
			int32 N = 0;
			for (const FMilUnitId U : Units) { N += Store.FindPosture(U)->Target == Posture ? 1 : 0; }
			return N;
		};
		auto History = [Orders](FMilCommandId Id) { return Orders->GetHistory().FindByPredicate([Id](const FMilOrder& O) { return O.Id == Id; }); };
		FVector Center;
		Store.ComputeCentroid(Units, Center);

		// Verteidigen
		const FMilCommandId Defend = Submit(MilSimTags::Command_Defend, Center + FVector(-2000.f, 0.f, 0.f));
		Simulation->RunStepsImmediately(800);
		const FMilOrder* DefendOrder = Orders->FindOrder(Defend);
		if (TestNotNull(TEXT("Verteidigen bleibt aktiv"), DefendOrder))
		{
			TestEqual(TEXT("Alle angekommen"), DefendOrder->Arrived, Units.Num());
		}
		TestEqual(TEXT("Verteidigen: alle knien"), CountPosture(MilSimTags::Posture_Kneeling), Units.Num());

		// Beobachten loest Verteidigen ab
		const FMilCommandId Observe = Submit(MilSimTags::Command_Observe, FVector::ZeroVector);
		const FMilOrder* DefendDone = History(Defend);
		TestTrue(TEXT("Abgeloestes Verteidigen gilt als erfuellt"), DefendDone && DefendDone->Status == EMilOrderStatus::Succeeded);
		TestNotNull(TEXT("Beobachten aktiv"), Orders->FindOrder(Observe));
		TestEqual(TEXT("Beobachten: alle legen sich hin"), CountPosture(MilSimTags::Posture_Prone), Units.Num());
		int32 HoldFire = 0;
		for (const FMilUnitId U : Units) { HoldFire += Store.FindCombat(U)->ROE == MilSimTags::ROE_HoldFire ? 1 : 0; }
		TestEqual(TEXT("Beobachten: Feuer halten"), HoldFire, Units.Num());

		// Stellung halten: laufender Marsch endet sofort
		Submit(MilSimTags::Command_Move, Center + FVector(3000.f, 0.f, 0.f));
		Simulation->RunStepsImmediately(20);
		const FMilCommandId Hold = Submit(MilSimTags::Command_Hold, FVector::ZeroVector);
		int32 WithPath = 0;
		for (const FMilUnitId U : Units) { WithPath += Store.FindPath(U)->HasRemainingWaypoints() && !Store.FindPath(U)->bFormationRoute ? 1 : 0; }
		TestEqual(TEXT("Halten: kein Marschpfad mehr"), WithPath, 0);
		TestNotNull(TEXT("Halten aktiv"), Orders->FindOrder(Hold));

		// Angreifen auf eine rote Einheit
		if (TestTrue(TEXT("Rote Einheit vorhanden"), !RedUnits.IsEmpty()))
		{
			const FMilUnitId Target = RedUnits[0];
			// Gemessen am Formationsanker: bei Richtungswechsel laufen Folger zuerst auf die andere Seite des Ankers
			const FMilUnitId Anchor = Model.FindOrg(Squad)->Commander;
			auto AnchorDistance = [&]() { return FVector::Dist2D(Store.FindTransform(Anchor)->Location, Store.FindTransform(Target)->Location); };
			const double Before = AnchorDistance();
			const FMilCommandId Assault = Submit(MilSimTags::Command_Assault, FVector::ZeroVector, Target);
			int32 Focused = 0;
			for (const FMilUnitId U : Units) { Focused += Store.FindCombat(U)->OrderedTarget == Target ? 1 : 0; }
			TestEqual(TEXT("Angreifen: Ziel befohlen"), Focused, Units.Num());
			int32 FireAtWill = 0;
			for (const FMilUnitId U : Units) { FireAtWill += Store.FindCombat(U)->ROE == MilSimTags::ROE_FireAtWill ? 1 : 0; }
			TestEqual(TEXT("Angreifen: Feuer frei"), FireAtWill, Units.Num());
			Simulation->RunStepsImmediately(200);
			TestTrue(FString::Printf(TEXT("Angreifen: geht auf das Ziel vor (%.0f -> %.0f cm)"), Before, AnchorDistance()), AnchorDistance() < Before - 1000.0);
			TestNotNull(TEXT("Angriff aktiv"), Orders->FindOrder(Assault));

			// Rueckzug: weg vom Gegner
			const double BeforeWithdraw = AnchorDistance();
			Submit(MilSimTags::Command_Withdraw, FVector::ZeroVector);
			Simulation->RunStepsImmediately(200);
			TestTrue(FString::Printf(TEXT("Rueckzug: Abstand zum Gegner waechst (%.0f -> %.0f cm)"), BeforeWithdraw, AnchorDistance()),
				AnchorDistance() > BeforeWithdraw + 2000.0);
		}
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
