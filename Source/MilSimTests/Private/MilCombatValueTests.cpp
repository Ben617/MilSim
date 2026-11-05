#include "Misc/AutomationTest.h"
#include "MilCombatValue.h"
#include "MilOrgAI.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel KA, KA-M6: Kampfwert statt Kopfzahl. Vorher waren ein Panzerzug und ein Moersertrupp gleich stark,
// solange sie gleich viele Koepfe hatten (FMilCommandAIPerception::ActiveUnits gegen Enemies[].Count).
namespace MilCombatValueTest
{
	// Standardgewehr (Normierung: Wert 1,0)
	FMilCombatValueSoldier Rifleman()
	{
		FMilCombatValueSoldier S;
		S.DamagePerMinute = 35.f * 600.f;
		S.EffectiveRange = 30000.f;
		S.Penetration = 5.f;
		return S;
	}

	FMilCombatValueSoldier MortarCrew()
	{
		FMilCombatValueSoldier S = Rifleman();
		S.DamagePerMinute = 200.f * 12.f;	// wenige, schwere Schuesse
		S.EffectiveRange = 350000.f;		// 3,5 km
		S.Penetration = 20.f;
		return S;
	}

	FMilCombatValueSoldier AntiTankGunner()
	{
		FMilCombatValueSoldier S = Rifleman();
		S.DamagePerMinute = 400.f * 4.f;
		S.EffectiveRange = 60000.f;
		S.Penetration = 600.f;
		return S;
	}

	FMilCombatValueVehicle Tank()
	{
		FMilCombatValueVehicle V;
		V.DamagePerMinute = 900.f * 6.f;
		V.EffectiveRange = 300000.f;
		V.Penetration = 650.f;
		V.ArmorMm = 420.f;
		return V;
	}

	FMilCombatValueVehicle Truck()
	{
		FMilCombatValueVehicle V;
		V.ArmorMm = 5.f;
		V.bArmed = false;
		return V;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCombatValueTest, "MilSim.Core.CombatValue.Basics",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCombatValueTest::RunTest(const FString& Parameters)
{
	using namespace MilCombatValueTest;
	const FMilCombatValueWeights W;	// Vorgabewerte der Einstellungen

	// --- Normierung: ein Schuetze ist genau 1,0 wert ---
	const float Rifle = MilSim::Combat::Value(Rifleman(), W);
	AddInfo(FString::Printf(TEXT("Kampfwert: Schuetze %.2f, Moerserbedienung %.2f, Panzerabwehrschuetze %.2f, Panzer %.2f, Lastwagen %.2f"),
		Rifle, MilSim::Combat::Value(MortarCrew(), W), MilSim::Combat::Value(AntiTankGunner(), W),
		MilSim::Combat::Value(Tank(), W), MilSim::Combat::Value(Truck(), W)));
	TestTrue(FString::Printf(TEXT("Standardschuetze = 1,0 (%.3f)"), Rifle), FMath::IsNearlyEqual(Rifle, 1.f, 0.01f));

	// --- Ungleiche Verbaende: gleiche Kopfzahl, verschiedener Wert ---
	TArray<FMilCombatValueSoldier> TankCrews;
	TArray<FMilCombatValueVehicle> Tanks;
	TArray<FMilCombatValueSoldier> MortarTeam;
	const TArray<FMilCombatValueVehicle> NoVehicles;
	for (int32 i = 0; i < 12; ++i)
	{
		TankCrews.Add(Rifleman());	// vier Panzer mit je drei Mann
		MortarTeam.Add(MortarCrew());
	}
	for (int32 i = 0; i < 4; ++i)
	{
		Tanks.Add(Tank());
	}
	const float PlatoonValue = MilSim::Combat::GroupValue(TankCrews, Tanks, W);
	const float MortarValue = MilSim::Combat::GroupValue(MortarTeam, NoVehicles, W);
	AddInfo(FString::Printf(TEXT("Zwoelf Koepfe: Panzerzug (4 Panzer) %.1f, Moersertrupp %.1f"), PlatoonValue, MortarValue));
	TestTrue(FString::Printf(TEXT("Panzerzug staerker als Moersertrupp gleicher Kopfzahl (%.1f > %.1f)"), PlatoonValue, MortarValue),
		PlatoonValue > MortarValue);
	TestTrue(TEXT("Moersertrupp staerker als derselbe Trupp mit Gewehren"),
		MortarValue > 12.f * Rifle);

	// --- Zustand senkt den Wert ---
	FMilCombatValueSoldier Worn = Rifleman();
	Worn.AmmoFraction = 0.1f;
	Worn.Suppression = 0.8f;
	Worn.Fatigue = 1.f;
	const float WornValue = MilSim::Combat::Value(Worn, W);
	FMilCombatValueSoldier BrokenMan = Rifleman();
	BrokenMan.bBroken = true;
	AddInfo(FString::Printf(TEXT("Zustand: ausgelaugt und niedergehalten %.2f, Moral gebrochen %.2f"),
		WornValue, MilSim::Combat::Value(BrokenMan, W)));
	TestTrue(TEXT("Munitionsmangel, Unterdrueckung und Erschoepfung senken den Wert"), WornValue < 0.5f * Rifle && WornValue > 0.f);
	TestTrue(TEXT("Gebrochene Moral senkt ihn stark"), MilSim::Combat::Value(BrokenMan, W) <= 0.25f * Rifle);

	FMilCombatValueSoldier Veteran = Rifleman();
	Veteran.ExperienceFactor = 1.4f;
	TestTrue(TEXT("Erfahrung hebt den Wert"), MilSim::Combat::Value(Veteran, W) > Rifle);

	// --- Fahrzeugschaden ---
	FMilCombatValueVehicle Immobile = Tank();
	Immobile.bMobile = false;
	FMilCombatValueVehicle Disarmed = Tank();
	Disarmed.bArmed = false;
	TestTrue(TEXT("Panzer ohne Antrieb ist weniger wert"), MilSim::Combat::Value(Immobile, W) < MilSim::Combat::Value(Tank(), W));
	TestTrue(TEXT("Panzer ohne Waffe ist deutlich weniger wert"), MilSim::Combat::Value(Disarmed, W) < MilSim::Combat::Value(Immobile, W));
	TestTrue(TEXT("Lastwagen zaehlt kaum"), MilSim::Combat::Value(Truck(), W) < Rifle);

	// --- Lage: Deckung und Erhoehung (KA-A) ---
	const float Open = MilSim::Combat::GroupValue(MortarTeam, NoVehicles, W, 0.f, 0.f);
	const float Covered = MilSim::Combat::GroupValue(MortarTeam, NoVehicles, W, 1.f, 0.f);
	const float Elevated = MilSim::Combat::GroupValue(MortarTeam, NoVehicles, W, 1.f, 1.f);
	TestTrue(TEXT("Gedeckt ist der Verband mehr wert"), Covered > Open);
	TestTrue(TEXT("Gedeckt und erhoeht noch mehr"), Elevated > Covered);

	// --- Schaetzung der Gegenseite ---
	TestTrue(TEXT("Zehn erkannte Soldaten = zehn Schuetzen"),
		FMath::IsNearlyEqual(MilSim::Combat::EstimateValue(10, 0, W), 10.f * W.EnemySoldierEstimate, 0.01f));
	TestTrue(TEXT("Ein erkanntes Fahrzeug zaehlt mehr als ein Soldat"),
		MilSim::Combat::EstimateValue(0, 1, W) > MilSim::Combat::EstimateValue(1, 0, W));
	return true;
}

// KA-M6: die Entscheidungen der KI rechnen mit dem Kampfwert
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCombatValueAITest, "MilSim.Core.CombatValue.Decisions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCombatValueAITest::RunTest(const FString& Parameters)
{
	FMilOrgAIParams Params;
	Params.bCanAttack = true;
	Params.AttackStrengthRatio = 2.f;

	// Zehn Schuetzen gegen vier erkannte Gegner: ohne Kampfwert (wie bisher) greifen sie an
	FMilOrgAIPerception Perception;
	Perception.InitialUnits = 10;
	Perception.ActiveUnits = 10;
	Perception.bContact = true;
	Perception.KnownEnemies = 4;
	FMilOrgAIMemory Memory;
	MilSim::OrgAI::Decide(Memory, Perception, Params, 1.f);
	TestTrue(TEXT("Ohne Kampfwert: Angriff bei doppelter Kopfzahl (wie vor KA-M6)"), Memory.State == EMilOrgAIState::Attack);

	// Dieselbe Kopfzahl, aber der Gegner hat Panzer: kein Angriff
	FMilOrgAIMemory Memory2;
	FMilOrgAIPerception WithValue = Perception;
	WithValue.OwnValue = 10.f;		// zehn Schuetzen
	WithValue.EnemyValue = 24.f;	// vier Gegner, davon Panzer
	MilSim::OrgAI::Decide(Memory2, WithValue, Params, 1.f);
	TestTrue(TEXT("Mit Kampfwert: gegen Panzer kein Angriff, sondern Gefecht"), Memory2.State == EMilOrgAIState::Engage);

	// Eigener Panzerzug gegen dieselben vier Gegner: Angriff
	FMilOrgAIMemory Memory3;
	FMilOrgAIPerception Strong = WithValue;
	Strong.OwnValue = 60.f;
	MilSim::OrgAI::Decide(Memory3, Strong, Params, 1.f);
	TestTrue(TEXT("Eigene Panzer: Angriff"), Memory3.State == EMilOrgAIState::Attack);

	// Fuehrungs-KI (D-M7): Kampfwert der Feindgruppen statt Kopfzahl
	FMilCommandAIPerception Command;
	Command.ActiveUnits = 120;
	Command.InitialUnits = 120;
	Command.OwnCentroid = FVector::ZeroVector;
	FMilEnemyGroup Group;
	Group.Location = FVector(20000.f, 0.f, 0.f);
	Group.Count = 40;
	Command.Enemies.Add(Group);
	TestTrue(TEXT("Fuehrungs-KI ohne Werte: Angriff bei dreifacher Kopfzahl"),
		MilSim::OrgAI::DecideCommand(Command, Params).Mode == EMilCommandAIMode::Attack);

	FMilCommandAIPerception Armored = Command;
	Armored.OwnValue = 120.f;
	Armored.Enemies[0].Value = 300.f;	// Panzerbataillon
	TestTrue(TEXT("Fuehrungs-KI mit Werten: gegen Panzer verteidigen statt angreifen"),
		MilSim::OrgAI::DecideCommand(Armored, Params).Mode == EMilCommandAIMode::Defend);

	// Schwerpunkt: die schwaechere von zwei Gruppen, nach Kampfwert statt Kopfzahl
	FMilCommandAIPerception Choice;
	Choice.ActiveUnits = 400;
	Choice.InitialUnits = 400;
	Choice.OwnValue = 400.f;
	FMilEnemyGroup Many;		// viele Koepfe, geringer Wert
	Many.Location = FVector(10000.f, 0.f, 0.f);
	Many.Count = 60;
	Many.Value = 60.f;
	FMilEnemyGroup Few;			// wenige Koepfe, hoher Wert (Panzer)
	Few.Location = FVector(10000.f, 10000.f, 0.f);
	Few.Count = 12;
	Few.Value = 120.f;
	Choice.Enemies = { Many, Few };
	const FMilCommandAIDecision Decision = MilSim::OrgAI::DecideCommand(Choice, Params);
	TestTrue(TEXT("Schwerpunkt auf die Gruppe mit dem geringeren Kampfwert, nicht mit weniger Koepfen"),
		Decision.Mode == EMilCommandAIMode::Attack && Decision.Target.Equals(Many.Location, 1.f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
