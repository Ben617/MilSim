#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgAISubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Gegner-KI im PIE: rote Gruppe erkennt Blau (Kontakt) -> Gefecht in Gefechtshaltung; nach 50 % Verlusten
// weicht sie vom Gegner weg aus. Blau haelt das Feuer; Verluste werden vom Test zugefuegt (reproduzierbar).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilEnemyAIIntegrationTest, "MilSim.Game.Integration.EnemyAI",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilEnemyAIIntegrationTest::RunTest(const FString& Parameters)
{
	static constexpr double TimeoutSeconds = 60.0;

	struct FState
	{
		double PhaseStart = -1.0;
		bool bFailed = false;
		FMilOrgId RedRoot;
		float DistanceAtWithdraw = 0.f;
		double WaitUntil = 0.0;
	};
	TSharedRef<FState> State = MakeShared<FState>();

	auto World = []() { return AutomationCommon::GetAnyGameWorld(); };
	auto Blue = []() { return FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")); };
	auto Units = [World](FMilOrgId Org, bool bOnlyActive)
	{
		TArray<FMilUnitId> All, Result;
		World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(Org, All);
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		for (const FMilUnitId Unit : All)
		{
			if (!bOnlyActive || Store.CanAct(Unit)) { Result.Add(Unit); }
		}
		return Result;
	};
	auto Centroid = [World](const TArray<FMilUnitId>& InUnits)
	{
		FVector Sum = FVector::ZeroVector;
		World()->GetSubsystem<UMilUnitSubsystem>()->GetStore().ComputeCentroid(InUnits, Sum);
		return Sum;
	};
	auto AIState = [World, State]()
	{
		EMilOrgAIState S = EMilOrgAIState::Hold;
		World()->GetSubsystem<UMilOrgAISubsystem>()->GetOrgState(State->RedRoot, S);
		return S;
	};
	auto BlueUnits = [World, Blue]()
	{
		TArray<FMilUnitId> Result;
		for (const FMilUnitIdentity& Identity : World()->GetSubsystem<UMilUnitSubsystem>()->GetStore().GetIdentities())
		{
			if (Identity.Faction == Blue()) { Result.Add(Identity.Id); }
		}
		return Result;
	};
	auto Wait = [this, State](const TCHAR* What, TFunction<bool()> Condition)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, What, Condition]()
		{
			if (State->bFailed) { return true; }
			const double Now = FPlatformTime::Seconds();
			if (State->PhaseStart < 0.0) { State->PhaseStart = Now; }
			if (Now - State->PhaseStart > TimeoutSeconds)
			{
				AddError(FString::Printf(TEXT("Zeitueberschreitung: %s"), What));
				State->bFailed = true;
				return true;
			}
			if (!Condition()) { return false; }
			State->PhaseStart = -1.0;
			return true;
		}));
	};

	MilTest::SetCombatEnabled(false); // erst einschalten, wenn Blau "Feuer halten" hat
	MilTest::SetAIEnabled(true);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}

	// 1) Blau haelt das Feuer (sobald moeglich), roter Verband wird gefunden
	Wait(TEXT("Verbaende erzeugt"), [World, State, Blue, BlueUnits]()
	{
		UWorld* W = World();
		const UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		if (!Orgs || Orgs->GetModel().GetRootOrgs().Num() < 2) { return false; }
		// Phase-2-Verhalten (Gefecht aus der Stellung, Ausweichen); Angriff/Unterstuetzung prueft MilSim.Game.Integration.EnemyAIP4
		FMilOrgAIParams& AIParams = W->GetSubsystem<UMilOrgAISubsystem>()->GetParamsMutable();
		AIParams.bCanAttack = false;
		AIParams.bCanSupport = false;
		AIParams.bUseTactics = false; // KI mit Taktiken: MilSim.Game.Integration.TacticsAI
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs())
		{
			if (Orgs->GetModel().FindOrg(Root)->Faction != Blue()) { State->RedRoot = Root; }
		}
		FMilCommandRequest Hold;
		Hold.IssuerFaction = Blue();
		Hold.CommandType = MilSimTags::Command_SetROE;
		Hold.ParameterTag = MilSimTags::ROE_HoldFire;
		Hold.Units = BlueUnits();
		W->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Hold);
		State->WaitUntil = FPlatformTime::Seconds() + 0.3;
		return State->RedRoot.IsValid();
	});
	Wait(TEXT("Feuer halten wirksam"), [State]() { return FPlatformTime::Seconds() >= State->WaitUntil; });
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); return true; }));

	// 2) Kontakt -> Gefecht, Gefechtshaltung (Knien)
	Wait(TEXT("KI im Gefecht"), [AIState]() { return AIState() == EMilOrgAIState::Engage; });
	Wait(TEXT("Gefechtshaltung eingenommen"), [World, State, Units]()
	{
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		for (const FMilUnitId Unit : Units(State->RedRoot, true))
		{
			if (Store.FindPosture(Unit)->Current != MilSimTags::Posture_Kneeling) { return false; }
		}
		return true;
	});

	// 3) Rot haelt ab jetzt das Feuer (sonst Eigenbeschuss im Pulk -> nicht reproduzierbar); Kontakt bleibt bestehen,
	//    die KI-Entscheidung haengt nur vom Kontakt ab. Dann Verluste zufuegen (5 von 9) -> Ausweichen
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, Units, Centroid, BlueUnits]()
	{
		if (State->bFailed) { return true; }
		FMilCommandRequest HoldRed;
		HoldRed.IssuerFaction = World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().FindOrg(State->RedRoot)->Faction;
		HoldRed.CommandType = MilSimTags::Command_SetROE;
		HoldRed.ParameterTag = MilSimTags::ROE_HoldFire;
		HoldRed.Units = Units(State->RedRoot, true);
		World()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(HoldRed);

		TArray<FMilUnitId> Red = Units(State->RedRoot, true);
		TestTrue(TEXT("Mindestens 5 rote Soldaten aktiv"), Red.Num() >= 5);
		for (int32 i = Red.Num() - 1; i >= 0 && Units(State->RedRoot, true).Num() > 4; --i)
		{
			World()->GetSubsystem<UMilUnitSubsystem>()->ApplyDamage(Red[i], 1000.f);
		}
		State->DistanceAtWithdraw = FVector::Dist2D(Centroid(Units(State->RedRoot, true)), Centroid(BlueUnits()));
		return true;
	}));
	Wait(TEXT("KI weicht aus"), [AIState]() { return AIState() == EMilOrgAIState::Withdraw; });

	// 4) Nach dem Absetzen: weiter vom Gegner entfernt, danach wieder Halten
	Wait(TEXT("Absetzen abgeschlossen"), [AIState]() { return AIState() == EMilOrgAIState::Hold; });
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Units, Centroid, BlueUnits]()
	{
		if (State->bFailed) { return true; }
		if (!TestTrue(TEXT("Rote Einheiten nach dem Ausweichen vorhanden"), !Units(State->RedRoot, true).IsEmpty())) { return true; }
		const float Distance = FVector::Dist2D(Centroid(Units(State->RedRoot, true)), Centroid(BlueUnits()));
		TestTrue(FString::Printf(TEXT("Abstand zum Gegner vergroessert (%.0f -> %.0f cm)"), State->DistanceAtWithdraw, Distance),
			Distance > State->DistanceAtWithdraw + 2500.f);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
