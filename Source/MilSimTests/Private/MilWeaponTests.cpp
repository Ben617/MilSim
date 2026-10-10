#include "Misc/AutomationTest.h"
#include "MilCommandTypes.h"
#include "MilGameplayTags.h"
#include "MilUnitStore.h"
#include "MilWeaponCycle.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilWeaponTest
{
	static FMilWeaponStats Rifle()
	{
		FMilWeaponStats S;
		S.RoundsPerMinute = 600.f;	// 0,1 s je Schuss
		S.BurstLength = 3;
		S.BurstPauseSeconds = 0.5f;
		S.MagazineCapacity = 5;
		S.ReloadSeconds = 2.f;
		return S;
	}

	// Waffe so lange feuern lassen, bis ein Ergebnis != Cooldown kommt (mit Zeitfortschritt)
	static EMilFireResult FireWhenReady(FMilUnitWeaponState& W, const FMilWeaponStats& S, float Step = 0.05f)
	{
		for (int32 i = 0; i < 1000; ++i)
		{
			const EMilFireResult R = MilSim::Weapons::TryFire(W, S);
			if (R != EMilFireResult::Cooldown) { return R; }
			MilSim::Weapons::Tick(W, S, Step);
		}
		return EMilFireResult::Cooldown;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWeaponCycleTest, "MilSim.Core.Weapons.FireAndReload",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilWeaponCycleTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Weapons;
	using namespace MilWeaponTest;
	const FMilWeaponStats S = Rifle();

	FMilUnitWeaponState W = MakeInitialState(S, 3);
	TestEqual(TEXT("3 volle Magazine"), TotalRounds(W), 15);
	TestEqual(TEXT("Ein Magazin eingesetzt"), W.RoundsLoaded(), 5);
	TestEqual(TEXT("2 Ersatzmagazine"), SpareMagazines(W), 2);

	// Feuerrate: nach einem Schuss Abklingzeit
	TestEqual(TEXT("Erster Schuss"), (int32)TryFire(W, S), (int32)EMilFireResult::Fired);
	TestEqual(TEXT("Sofort danach Abklingzeit"), (int32)TryFire(W, S), (int32)EMilFireResult::Cooldown);
	Tick(W, S, 0.1f);
	TestEqual(TEXT("Nach 0,1 s wieder bereit"), (int32)TryFire(W, S), (int32)EMilFireResult::Fired);
	Tick(W, S, 0.1f);
	TestEqual(TEXT("Dritter Schuss beendet den Stoss"), (int32)TryFire(W, S), (int32)EMilFireResult::Fired);
	TestTrue(TEXT("Stosspause = Intervall + Pause"), FMath::IsNearlyEqual(W.CooldownRemaining, 0.6f, 0.001f));
	Tick(W, S, 0.5f);
	TestEqual(TEXT("Waehrend der Stosspause kein Schuss"), (int32)TryFire(W, S), (int32)EMilFireResult::Cooldown);

	// Magazin leerschiessen -> automatisches Nachladen
	TestEqual(TEXT("4. Schuss"), (int32)FireWhenReady(W, S), (int32)EMilFireResult::Fired);
	TestEqual(TEXT("5. Schuss (Magazin leer)"), (int32)FireWhenReady(W, S), (int32)EMilFireResult::Fired);
	TestTrue(TEXT("Nachladen startet automatisch"), W.IsReloading());
	TestEqual(TEXT("Waehrend Nachladen"), (int32)TryFire(W, S), (int32)EMilFireResult::Reloading);
	Tick(W, S, 1.0f);
	TestTrue(TEXT("Nachladen dauert 2 s"), W.IsReloading());
	Tick(W, S, 1.0f);
	TestFalse(TEXT("Nachladen abgeschlossen"), W.IsReloading());
	TestEqual(TEXT("Volles Magazin eingesetzt"), W.RoundsLoaded(), 5);
	TestEqual(TEXT("Leeres Magazin bleibt im Bestand"), W.Magazines.Num(), 3);
	TestEqual(TEXT("Gesamtbestand"), TotalRounds(W), 10);

	// Manuelles Nachladen mit Teilmagazin: das teilweise geleerte Magazin bleibt erhalten
	FireWhenReady(W, S);
	FireWhenReady(W, S); // 3 im Magazin
	TestTrue(TEXT("Nachladen mit besserem Magazin moeglich"), StartReload(W, S));
	Tick(W, S, 2.f);
	TestEqual(TEXT("Volles Magazin eingesetzt"), W.RoundsLoaded(), 5);
	TestTrue(TEXT("Teilmagazin (3) erhalten"), W.Magazines.Contains(3));
	TestFalse(TEXT("Kein besseres Magazin -> kein Nachladen"), StartReload(W, S));

	// Munition komplett verbrauchen
	int32 Fired = 0;
	for (int32 i = 0; i < 200; ++i)
	{
		const EMilFireResult R = TryFire(W, S);
		if (R == EMilFireResult::Fired) { ++Fired; }
		if (R == EMilFireResult::OutOfAmmo) { break; }
		Tick(W, S, 0.1f);
	}
	TestEqual(TEXT("Alle 8 restlichen Patronen verschossen"), Fired, 8);
	TestEqual(TEXT("Danach keine Munition"), (int32)TryFire(W, S), (int32)EMilFireResult::OutOfAmmo);
	TestEqual(TEXT("Bestand 0"), TotalRounds(W), 0);

	FMilUnitWeaponState None;
	TestEqual(TEXT("Ohne Waffe"), (int32)TryFire(None, S), (int32)EMilFireResult::NoWeapon);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilHealthTest, "MilSim.Core.Weapons.Health",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilHealthTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Health;
	FMilUnitStats Stats;
	Stats.MaxHealth = 100.f;
	Stats.WoundedBelowFraction = 0.6f;
	Stats.IncapacitatedBelowFraction = 0.15f;

	FMilUnitHealth H = MakeInitialHealth(Stats);
	TestEqual(TEXT("Start gesund"), H.Condition, MilSimTags::Condition_Healthy.GetTag());
	TestTrue(TEXT("Handlungsfaehig"), CanAct(H));

	TestFalse(TEXT("30 Schaden: noch gesund"), ApplyDamage(H, 30.f, Stats));
	TestTrue(TEXT("weitere 20: verwundet"), ApplyDamage(H, 20.f, Stats));
	TestEqual(TEXT("Verwundet"), H.Condition, MilSimTags::Condition_Wounded.GetTag());
	TestTrue(TEXT("Verwundet handlungsfaehig"), CanAct(H));
	TestTrue(TEXT("weitere 40: kampfunfaehig"), ApplyDamage(H, 40.f, Stats));
	TestFalse(TEXT("Kampfunfaehig nicht handlungsfaehig"), CanAct(H));
	TestTrue(TEXT("Rest: gefallen"), ApplyDamage(H, 50.f, Stats));
	TestEqual(TEXT("Gefallen"), H.Condition, MilSimTags::Condition_Dead.GetTag());
	TestEqual(TEXT("Nicht unter 0"), H.Health, 0.f);
	TestFalse(TEXT("Tote nehmen keinen Schaden"), ApplyDamage(H, 10.f, Stats));
	TestFalse(TEXT("Kein negativer Schaden"), ApplyDamage(H, -10.f, Stats));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStoreCombatInitTest, "MilSim.Core.Weapons.StoreAndCommands",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilStoreCombatInitTest::RunTest(const FString& Parameters)
{
	FMilUnitStore Store;
	FMilUnitStats Stats;
	FMilUnitSpawnParams Params;
	Params.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
	const FMilWeaponStats Weapon = MilWeaponTest::Rifle();
	const FMilUnitId Armed = Store.Add(FPrimaryAssetId(), Stats, Params, &Weapon, 4);
	const FMilUnitId Unarmed = Store.Add(FPrimaryAssetId(), Stats, Params);

	TestTrue(TEXT("Bewaffnet"), Store.FindWeaponState(Armed)->bHasWeapon);
	TestEqual(TEXT("4 Magazine"), Store.FindWeaponState(Armed)->Magazines.Num(), 4);
	TestEqual(TEXT("Waffenwerte kopiert"), Store.FindWeaponStats(Armed)->MagazineCapacity, 5);
	TestFalse(TEXT("Unbewaffnet"), Store.FindWeaponState(Unarmed)->bHasWeapon);
	TestTrue(TEXT("Gesund und handlungsfaehig"), Store.CanAct(Armed));

	// Ausgefallene Einheiten werden von Befehlen herausgefiltert
	FMilUnitHealth* Health = Store.FindHealthMutable(Unarmed);
	MilSim::Health::ApplyDamage(*Health, 95.f, Stats);
	TestFalse(TEXT("Kampfunfaehig"), Store.CanAct(Unarmed));

	FMilCommandRequest Request;
	Request.IssuerFaction = Params.Faction;
	Request.CommandType = MilSimTags::Command_Reload;
	Request.Units = { Armed, Unarmed };
	TArray<FMilUnitId> Units;
	TestEqual(TEXT("Nachladebefehl gueltig"), MilSim::Commands::Validate(Request, Store, Units), EMilCommandRejectReason::None);
	TestEqual(TEXT("Nur handlungsfaehige Einheit"), Units, TArray<FMilUnitId>({ Armed }));

	// Entfernen haelt alle Arrays konsistent
	Store.Remove(Armed);
	TestEqual(TEXT("Verbleibende Einheit"), Store.Num(), 1);
	TestFalse(TEXT("Zustand folgt der ID nach Swap"), Store.CanAct(Unarmed));
	TestEqual(TEXT("Waffenzustand folgt der ID"), Store.FindWeaponState(Unarmed)->bHasWeapon, false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
