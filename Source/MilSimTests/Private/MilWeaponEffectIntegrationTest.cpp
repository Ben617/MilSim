#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilWeaponEffectTest
{
	const UMilOrgTemplate* LoadOrg(const TCHAR* Name)
	{
		return LoadObject<UMilOrgTemplate>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), Name, Name));
	}
}

// KA-M8 (C3): Zielvorrang der Flugabwehr beim Soldaten. Vorher nahm ein Schuetze mit tragbarem
// Flugabwehr-Flugkoerper die naechste Infanterie ins Visier und liess den Hubschrauber fliegen - den Vorrang
// gab es nur fuer Waffenstationen von Fahrzeugen (A-M7).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirTargetPriorityTest, "MilSim.Game.Integration.AirTargetPriority",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirTargetPriorityTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilVehicleSubsystem* Vehicles = W ? W->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilFormationSubsystem* Formations = W ? W->GetSubsystem<UMilFormationSubsystem>() : nullptr;
		if (!Units || !Orgs || !Vehicles || !Simulation || !Formations || Units->GetStore().Num() == 0)
		{
			return false;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilOrgTemplate* AirDefence = MilWeaponEffectTest::LoadOrg(TEXT("DA_Org_TeamCounterUAV"));
		const UMilOrgTemplate* RedSquad = MilWeaponEffectTest::LoadOrg(TEXT("DA_Org_Squad"));
		const UMilOrgTemplate* RedHeli = MilWeaponEffectTest::LoadOrg(TEXT("DA_Org_SquadAir"));
		if (!TestTrue(TEXT("Vorlagen geladen"), AirDefence && RedSquad && RedHeli))
		{
			return true;
		}
		// Blauer Drohnenabwehrtrupp; 200 m davor eine rote Gruppe, 300 m davor ein roter Hubschrauber.
		// Die Entfernungen sind knapp gewaehlt: Das Gewehr wirkt 300 m, erkannt wird nach Sichtweite x
		// Sichtbarkeit, und der tragbare Flugkoerper hat 200 m Mindestschussweite - beide Ziele muessen
		// gleichzeitig greifbar sein, sonst prueft der Test nichts.
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*AirDefence, Blue, FTransform(FVector(0.f, 40000.f, 0.f)), 250.f);
		const FMilOrgId Enemy = Orgs->SpawnFromTemplate(*RedSquad, Red, FTransform(FVector(20000.f, 40000.f, 0.f)), 250.f);
		const FMilOrgId Heli = Orgs->SpawnFromTemplate(*RedHeli, Red, FTransform(FVector(30000.f, 40000.f, 0.f)), 250.f);
		W->GetSubsystem<UMilCrewSubsystem>()->MountImmediately(Heli);
		Simulation->RunStepsImmediately(4);
		TArray<FMilVehicleId> HeliVehicles;
		Orgs->GetModel().CollectVehiclesRecursive(Heli, HeliVehicles);
		if (!TestFalse(TEXT("Hubschrauber vorhanden"), HeliVehicles.IsEmpty()))
		{
			return true;
		}
		// In die Luft (Tiefflug), damit er ein Luftziel ist
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const int32 HeliIndex = VStore.IndexOf(HeliVehicles[0]);
		VStore.GetMotionsMutable()[HeliIndex].bAirborne = true;
		VStore.GetMotionsMutable()[HeliIndex].Altitude = 5000.f;	// 50 m, im Tiefflug
		VStore.GetTransformsMutable()[HeliIndex].Location.Z = 5000.f;

		// Der Flugabwehrschuetze: Hauptwaffe mit Luftreichweite und Vorrang (DA_Weapon_Manpads)
		FMilUnitStore& Store = Units->GetStoreMutable();
		TArray<FMilUnitId> Members;
		Orgs->GetModel().CollectUnitsRecursive(Team, Members);
		int32 Gunner = INDEX_NONE;
		for (const FMilUnitId Member : Members)
		{
			const int32 Index = Store.IndexOf(Member);
			if (Index != INDEX_NONE && Store.GetWeaponStats()[Index].bAirTargetsOnly)
			{
				Gunner = Index;
			}
		}
		if (!TestTrue(TEXT("Schuetze mit Waffe nur fuer Luftziele (set_air_target_flags.py gelaufen?)"), Gunner != INDEX_NONE))
		{
			return true;
		}
		const FMilWeaponStats& Weapon = Store.GetWeaponStats()[Gunner];
		AddInfo(FString::Printf(TEXT("Waffe: Wirkweite %.0f m, Luftreichweite %d, nur Luftziele %d, Luftziele zuerst %d"),
			Weapon.EffectiveRange / 100.f, static_cast<int32>(Weapon.AirReach),
			Weapon.bAirTargetsOnly ? 1 : 0, Weapon.bPreferAirTargets ? 1 : 0));

		Simulation->RunStepsImmediately(60);
		const FMilUnitCombat& Combat = Store.GetCombat()[Gunner];
		AddInfo(FString::Printf(TEXT("Ziel des Flugabwehrschuetzen: Soldat %s, Fahrzeug %s"),
			*Combat.Target.ToString(), *Combat.TargetVehicle.ToString()));
		TestFalse(TEXT("Keine Infanterie als Ziel"), Combat.Target.IsValid());
		TestTrue(TEXT("Der Hubschrauber ist das Ziel"), Combat.TargetVehicle == HeliVehicles[0]);

		// Gegenprobe: Die uebrigen Schuetzen des Trupps nehmen weiter die Infanterie
		int32 GroundTargets = 0;
		for (const FMilUnitId Member : Members)
		{
			const int32 Index = Store.IndexOf(Member);
			GroundTargets += (Index != INDEX_NONE && Index != Gunner && Store.GetCombat()[Index].Target.IsValid()) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("%d weitere Schuetzen des Trupps haben ein Bodenziel"), GroundTargets));
		TestTrue(TEXT("Der Rest des Trupps bekaempft weiter die Infanterie"), GroundTargets > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); MilTest::SetCombatEnabled(true); return true; }));
	return true;
}

// KA-M8 (C4): Die Fallkurve darf das Direktfeuer nicht verderben. Seit KA-M8 fliegt auch die Kugel eine Bahn
// (Erhoehung beim Abschuss, Schwerkraft im Schritt) - wenn die Erhoehung falsch waere, gingen alle Schuesse
// ueber die Projektilschwelle hinaus in den Boden. Der Test schiesst auf 600 m und zaehlt die Treffer.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBulletDropFireTest, "MilSim.Game.Integration.BulletDrop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBulletDropFireTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilCombatSubsystem* Combat = W ? W->GetSubsystem<UMilCombatSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilFormationSubsystem* Formations = W ? W->GetSubsystem<UMilFormationSubsystem>() : nullptr;
		if (!Units || !Orgs || !Combat || !Simulation || !Formations || Units->GetStore().Num() == 0)
		{
			return false;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilOrgTemplate* Squad = MilWeaponEffectTest::LoadOrg(TEXT("DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gruppenvorlage geladen"), Squad))
		{
			return true;
		}
		// Zwei Gruppen in 600 m Abstand, abseits der Kartenbelegung; frei stehend, damit nur die Bahn zaehlt
		const FMilOrgId Shooters = Orgs->SpawnFromTemplate(*Squad, Blue, FTransform(FVector(0.f, -80000.f, 0.f)), 300.f);
		const FMilOrgId Targets = Orgs->SpawnFromTemplate(*Squad, Red, FTransform(FVector(60000.f, -80000.f, 0.f)), 300.f);
		Simulation->RunStepsImmediately(4);
		FMilUnitStore& Store = Units->GetStoreMutable();
		TArray<FMilUnitId> ShooterUnits, TargetUnits;
		Orgs->GetModel().CollectUnitsRecursive(Shooters, ShooterUnits);
		Orgs->GetModel().CollectUnitsRecursive(Targets, TargetUnits);
		// Stehend und unbeweglich, mit Einsatzregel "Feuer frei" - 600 m liegt jenseits der Wirkweite des
		// Gewehrs (300 m), deshalb bekommen die Schuetzen ein befohlenes Ziel.
		for (const FMilUnitId Unit : ShooterUnits)
		{
			const int32 Index = Store.IndexOf(Unit);
			Store.GetCombatMutable()[Index].ROE = MilSimTags::ROE_FireAtWill;
			Store.GetCombatMutable()[Index].OrderedTarget = TargetUnits[0];
			// Schuetzen sollen nicht fallen, damit die Messung nicht abbricht
			Store.FindHealthMutable(Unit)->Health = 100000.f;
			Store.FindHealthMutable(Unit)->MaxHealth = 100000.f;
		}
		for (const FMilUnitId Unit : TargetUnits)
		{
			const int32 Index = Store.IndexOf(Unit);
			Store.FindHealthMutable(Unit)->Health = 100000.f;
			Store.FindHealthMutable(Unit)->MaxHealth = 100000.f;
			Store.GetCombatMutable()[Index].ROE = MilSimTags::ROE_HoldFire;
		}
		const int32 Distance = static_cast<int32>(FVector::Dist2D(
			Store.GetTransforms()[Store.IndexOf(ShooterUnits[0])].Location,
			Store.GetTransforms()[Store.IndexOf(TargetUnits[0])].Location));
		const UMilCombatSubsystem::FFactionStats Before = Combat->GetFactionStats(Blue);
		Simulation->RunStepsImmediately(600);	// 30 s
		const UMilCombatSubsystem::FFactionStats After = Combat->GetFactionStats(Blue);
		const int32 Shots = After.ShotsFired - Before.ShotsFired;
		const int32 Hits = After.EnemyHits - Before.EnemyHits;
		AddInfo(FString::Printf(TEXT("%d m: %d Schuss, %d Treffer (%.1f %%)"), Distance / 100, Shots, Hits,
			Shots > 0 ? 100.f * Hits / Shots : 0.f));
		if (TestTrue(TEXT("Es wurde geschossen"), Shots > 0))
		{
			// Der Nachweis: Mit falscher Erhoehung ginge jeder Schuss in den Boden (0 Treffer).
			TestTrue(FString::Printf(TEXT("Die ballistische Bahn trifft auf %d m (%d Treffer)"), Distance / 100, Hits), Hits > 0);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); MilTest::SetCombatEnabled(true); return true; }));
	return true;
}

#endif
