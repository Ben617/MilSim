#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilSimSettings.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

#if WITH_DEV_AUTOMATION_TESTS

// Feuergefecht im PIE: Zielsuche/Sofortstrahl/Schaden, "Feuer halten", Angriffsbefehl mit Geschossflug.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFirefightIntegrationTest, "MilSim.Game.Integration.Firefight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFirefightIntegrationTest::RunTest(const FString& Parameters)
{
	static constexpr double TimeoutSeconds = 60.0;

	struct FState
	{
		double PhaseStart = -1.0;
		bool bFailed = false;
		int32 InitialBlueRounds = 0;
		int32 BlueShotsAtHold = 0;
		int32 RedShotsAtHold = 0;
		FMilUnitId AttackTarget;
		int32 MaxProjectiles = 0;
		double WaitUntil = 0.0;
	};
	TSharedRef<FState> State = MakeShared<FState>();

	auto World = []() { return AutomationCommon::GetAnyGameWorld(); };
	auto Blue = []() { return FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")); };
	auto Red = []() { return FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red")); };
	auto UnitsOf = [World](const FGameplayTag& Faction, bool bOnlyActive)
	{
		TArray<FMilUnitId> Units;
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			if (Identity.Faction == Faction && (!bOnlyActive || Store.CanAct(Identity.Id)))
			{
				Units.Add(Identity.Id);
			}
		}
		return Units;
	};
	auto Submit = [World](const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& Units, const FGameplayTag& Param, FMilUnitId Target)
	{
		FMilCommandRequest Request;
		Request.IssuerFaction = Faction;
		Request.CommandType = Type;
		Request.Units = Units;
		Request.ParameterTag = Param;
		Request.TargetUnit = Target;
		return World()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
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

	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(false); // der Test fuehrt beide Seiten selbst
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}

	// 1) Beide Seiten vorhanden; Munitionsbestand merken
	Wait(TEXT("Einheiten erzeugt"), [World, State, UnitsOf, Blue, Red]()
	{
		UWorld* W = World();
		if (!W || !W->GetSubsystem<UMilUnitSubsystem>() || UnitsOf(Blue(), false).IsEmpty() || UnitsOf(Red(), false).IsEmpty())
		{
			return false;
		}
		// Volle Ausstattung als Ausgangsbestand (das Gefecht beginnt bereits beim Erzeugen auf Sichtweite)
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		for (const FMilUnitId Unit : UnitsOf(Blue(), false))
		{
			State->InitialBlueRounds += Store.FindWeaponState(Unit)->Magazines.Num() * Store.FindWeaponStats(Unit)->MagazineCapacity;
		}
		return true;
	});

	// 2) Feuer frei bei Sicht: beide Seiten treffen
	Wait(TEXT("Erste Treffer"), [World, Blue, Red]()
	{
		const UMilCombatSubsystem* Combat = World()->GetSubsystem<UMilCombatSubsystem>();
		return Combat->GetFactionStats(Blue()).EnemyHits >= 1 && Combat->GetFactionStats(Red()).ShotsFired >= 1;
	});

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, UnitsOf, Submit, Blue, Red]()
	{
		if (State->bFailed) { return true; }
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		int32 BlueRounds = 0;
		for (const FMilUnitId Unit : UnitsOf(Blue(), false))
		{
			BlueRounds += MilSim::Weapons::TotalRounds(*Store.FindWeaponState(Unit));
		}
		TestTrue(TEXT("Blau hat Munition verbraucht"), BlueRounds < State->InitialBlueRounds);
		bool bRedDamaged = false;
		for (const FMilUnitId Unit : UnitsOf(Red(), false))
		{
			bRedDamaged |= Store.FindHealth(Unit)->Health < Store.FindHealth(Unit)->MaxHealth;
		}
		TestTrue(TEXT("Rot hat Schaden genommen"), bRedDamaged);

		// 3) Beide Seiten: Feuer halten
		Submit(Blue(), MilSimTags::Command_SetROE, UnitsOf(Blue(), true), MilSimTags::ROE_HoldFire, FMilUnitId());
		Submit(Red(), MilSimTags::Command_SetROE, UnitsOf(Red(), true), MilSimTags::ROE_HoldFire, FMilUnitId());
		State->WaitUntil = FPlatformTime::Seconds() + 0.5; // Befehl wird im naechsten Schritt wirksam
		return true;
	}));

	Wait(TEXT("Feuer halten wirksam"), [State]() { return FPlatformTime::Seconds() >= State->WaitUntil; });
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([World, State, Blue, Red]()
	{
		const UMilCombatSubsystem* Combat = World()->GetSubsystem<UMilCombatSubsystem>();
		State->BlueShotsAtHold = Combat->GetFactionStats(Blue()).ShotsFired;
		State->RedShotsAtHold = Combat->GetFactionStats(Red()).ShotsFired;
		State->WaitUntil = FPlatformTime::Seconds() + 3.0;
		return true;
	}));
	Wait(TEXT("3 s Feuerpause"), [State]() { return FPlatformTime::Seconds() >= State->WaitUntil; });

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, UnitsOf, Submit, Blue, Red]()
	{
		if (State->bFailed) { return true; }
		const UMilCombatSubsystem* Combat = World()->GetSubsystem<UMilCombatSubsystem>();
		TestEqual(TEXT("Blau schiesst bei 'Feuer halten' nicht"), Combat->GetFactionStats(Blue()).ShotsFired, State->BlueShotsAtHold);
		TestEqual(TEXT("Rot schiesst bei 'Feuer halten' nicht"), Combat->GetFactionStats(Red()).ShotsFired, State->RedShotsAtHold);

		// 4) Angriffsbefehl auf einen roten Soldaten; Geschossflug erzwingen (Grenzentfernung 0)
		const TArray<FMilUnitId> RedActive = UnitsOf(Red(), true);
		if (!TestTrue(TEXT("Noch ein roter Soldat handlungsfaehig"), !RedActive.IsEmpty())) { State->bFailed = true; return true; }
		State->AttackTarget = RedActive[0];
		FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
		const TArray<FMilUnitId> BlueActive = UnitsOf(Blue(), true);
		for (const FMilUnitId Unit : BlueActive)
		{
			Store.FindWeaponStatsMutable(Unit)->ProjectileThresholdDistance = 0.f;
		}
		const FMilCommandResult Result = Submit(Blue(), MilSimTags::Command_Attack, BlueActive, FGameplayTag(), State->AttackTarget);
		TestTrue(TEXT("Angriffsbefehl angenommen"), Result.IsAccepted());
		return true;
	}));

	Wait(TEXT("Angriffsziel ausgeschaltet"), [World, State]()
	{
		const UMilCombatSubsystem* Combat = World()->GetSubsystem<UMilCombatSubsystem>();
		State->MaxProjectiles = FMath::Max(State->MaxProjectiles, Combat->NumProjectilesInFlight());
		return !World()->GetSubsystem<UMilUnitSubsystem>()->GetStore().CanAct(State->AttackTarget);
	});

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, Red]()
	{
		if (State->bFailed) { return true; }
		TestTrue(FString::Printf(TEXT("Geschosse mit Flugzeit simuliert (max. %d gleichzeitig)"), State->MaxProjectiles), State->MaxProjectiles > 0);
		TestEqual(TEXT("Rot schiesst weiterhin nicht"), World()->GetSubsystem<UMilCombatSubsystem>()->GetFactionStats(Red()).ShotsFired, State->RedShotsAtHold);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
