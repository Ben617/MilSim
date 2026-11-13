#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilOrgAI.h"

#if WITH_DEV_AUTOMATION_TESTS

// Steilfeuer im PIE (E-M8), Testkarte (blauer Zug um den Ursprung, rote Gruppe oestlich), KI aus.
namespace MilFireSupportTest
{
	struct FContext
	{
		UWorld* World = nullptr;
		UMilSimulationSubsystem* Simulation = nullptr;
		UMilCommandSubsystem* Commands = nullptr;
		UMilUnitSubsystem* Units = nullptr;
		UMilFormationSubsystem* Formations = nullptr;
		UMilCombatSubsystem* Combat = nullptr;
		UMilOrganizationSubsystem* Orgs = nullptr;
		FMilUnitStore* Store = nullptr;
		FGameplayTag Blue, Red;
		TArray<FMilUnitId> BlueUnits, RedUnits;

		bool Init()
		{
			World = AutomationCommon::GetAnyGameWorld();
			Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
			if (!Units || Units->GetStore().Num() == 0)
			{
				return false;
			}
			Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
			Commands = World->GetSubsystem<UMilCommandSubsystem>();
			Formations = World->GetSubsystem<UMilFormationSubsystem>();
			Combat = World->GetSubsystem<UMilCombatSubsystem>();
			Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
			Store = &Units->GetStoreMutable();
			Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
			Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
			for (const FMilUnitIdentity& Identity : Store->GetIdentities())
			{
				(Identity.Faction == Red ? RedUnits : BlueUnits).Add(Identity.Id);
			}
			return true;
		}

		FMilCommandResult Submit(const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FVector& Target = FVector::ZeroVector,
			const FGameplayTag& Param = FGameplayTag())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			const FMilCommandResult Result = Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
			return Result;
		}

		void Place(const TArray<FMilUnitId>& InUnits, const FVector& Location, float Spacing = 300.f)
		{
			Formations->SetDetached(InUnits, true);
			for (int32 i = 0; i < InUnits.Num(); ++i)
			{
				FMilUnitTransform* T = Store->FindTransformMutable(InUnits[i]);
				T->Location = FVector(Location.X + (i / 3) * Spacing, Location.Y + (i % 3) * Spacing, T->Location.Z);
				Store->FindPathMutable(InUnits[i])->Reset();
				Store->FindMovementMutable(InUnits[i])->Velocity = FVector::ZeroVector;
				Store->FindMovementMutable(InUnits[i])->DesiredSpeed = 0.f;
			}
			Store->CapturePreviousTransforms();
		}

		float TotalHealth(const TArray<FMilUnitId>& InUnits) const
		{
			float Sum = 0.f;
			for (const FMilUnitId U : InUnits) { Sum += Store->FindHealth(U)->Health; }
			return Sum;
		}

		// Rote Gruppe liegt (Deckung), zaeh; alle halten das Feuer
		void PrepareRed(const FVector& Location)
		{
			Place(RedUnits, Location, 250.f);
			for (const FMilUnitId U : RedUnits)
			{
				Store->FindHealthMutable(U)->Health = 100000.f;
				Store->FindHealthMutable(U)->MaxHealth = 100000.f;
				FMilUnitPosture* Posture = Store->FindPostureMutable(U);
				Posture->Current = Posture->Target = MilSimTags::Posture_Prone;
			}
			Submit(Red, MilSimTags::Command_SetROE, RedUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
			Submit(Blue, MilSimTags::Command_SetROE, BlueUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		}

		TArray<FMilUnitId> SpawnTeam(const TCHAR* Name, const FVector& Location, TArray<FMilVehicleId>* OutVehicles = nullptr)
		{
			const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), Name, Name));
			TArray<FMilUnitId> Members;
			if (!Template)
			{
				return Members;
			}
			const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, Location), 250.f);
			Simulation->RunStepsImmediately(2);
			Orgs->GetModel().CollectUnitsRecursive(Team, Members);
			if (OutVehicles)
			{
				*OutVehicles = Orgs->GetModel().FindOrg(Team)->Vehicles;
			}
			Submit(Blue, MilSimTags::Command_SetROE, Members, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
			return Members;
		}
	};

	bool OpenMap(FAutomationTestBase& Test)
	{
		MilTest::SetCombatEnabled(false);
		MilTest::SetAIEnabled(false);
		return Test.TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test")));
	}

	void Finish()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	}
}

// Moersertrupp: Feueranforderung aus Rufweite -> Aufbau, vier Schuss im Steilfeuer auf die liegende rote Gruppe, Einschiessen;
// ohne Funker ausser Rufweite keine Annahme; ohne zweiten Bedienenden kein Feuer
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMortarIntegrationTest, "MilSim.Game.Integration.Mortar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilMortarIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilFireSupportTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const TArray<FMilUnitId> Team = C.SpawnTeam(TEXT("DA_Org_TeamMortar"), FVector(-15000.f, -3000.f, 0.f));
		if (!TestEqual(TEXT("Moersertrupp mit 3 Soldaten"), Team.Num(), 3))
		{
			return true;
		}
		const FMilUnitId* Gunner = Team.FindByPredicate([&](FMilUnitId U) { const FMilUnitSecondary* S = C.Store->FindSecondary(U); return S && S->Weapon && S->Weapon->Secondary.bIndirect; });
		if (!TestNotNull(TEXT("Moerserschuetze mit Moerser"), Gunner))
		{
			return true;
		}
		C.PrepareRed(FVector(10000.f, -300.f, 0.f));
		FVector RedCenter = FVector::ZeroVector;
		C.Store->ComputeCentroid(C.RedUnits, RedCenter);
		MilTest::SetCombatEnabled(true);

		// Ausser Rufweite (blauer Soldat 1,5 km entfernt, kein Funker): keine Waffe erreichbar
		const FMilUnitId Far = C.BlueUnits[1];
		C.Place({ Far }, FVector(-160000.f, 0.f, 0.f));
		TestTrue(TEXT("Ausser Rufweite: nicht erreichbar"), C.Combat->RequestFireMission(C.Blue, { Far }, RedCenter).IsEmpty());

		// Anforderung aus Rufweite (Zug am Ursprung, 150 m vom Moerser)
		const int32 ShotsBefore = C.Combat->GetFactionStats(C.Blue).IndirectShots;
		const float RedBefore = C.TotalHealth(C.RedUnits);
		TArray<FVector> Impacts;
		const FDelegateHandle Handle = C.Combat->OnExplosion.AddLambda([&](const FVector& Location, float) { Impacts.Add(Location); });
		TestTrue(TEXT("Feueranforderung angenommen"), C.Submit(C.Blue, MilSimTags::Command_FireMission, { C.BlueUnits[2] }, RedCenter).IsAccepted());
		TestTrue(TEXT("Auftrag beim Moerserschuetzen"), C.Store->FindSecondary(*Gunner)->Mission.RoundsLeft == 4);
		int32 FirstShotStep = -1;
		int32 Steps = 0;
		while (Steps < 2000 && (Impacts.Num() < 4))
		{
			C.Simulation->RunStepsImmediately(1);
			++Steps;
			if (FirstShotStep < 0 && C.Combat->GetFactionStats(C.Blue).IndirectShots > ShotsBefore)
			{
				FirstShotStep = Steps;
			}
		}
		C.Combat->OnExplosion.Remove(Handle);
		TestTrue(FString::Printf(TEXT("Aufbau vor dem ersten Schuss (%d Schritte)"), FirstShotStep), FirstShotStep >= 250);
		TestEqual(TEXT("Vier Schuss"), C.Combat->GetFactionStats(C.Blue).IndirectShots - ShotsBefore, 4);
		TestEqual(TEXT("Vier Einschlaege"), Impacts.Num(), 4);
		if (Impacts.Num() == 4)
		{
			const float First = FVector::Dist2D(Impacts[0], RedCenter), Last = FVector::Dist2D(Impacts[3], RedCenter);
			AddInfo(FString::Printf(TEXT("Ablage erster/letzter Einschlag: %.0f / %.0f m"), First / 100.f, Last / 100.f));
			TestTrue(TEXT("Einschlaege im Zielgebiet (< 40 m)"), Last < 4000.f);
		}
		TestTrue(FString::Printf(TEXT("Wirkung gegen die liegende Gruppe (%.0f -> %.0f)"), RedBefore, C.TotalHealth(C.RedUnits)), C.TotalHealth(C.RedUnits) < RedBefore);
		TestTrue(TEXT("Eingeschossen (Streuungsfaktor gesunken)"), C.Store->FindSecondary(*Gunner)->Mission.AdjustFactor < 0.5f);

		// Ohne zweiten Bedienenden (Ladeschuetze faellt aus): Auftrag wartet, kein Schuss
		for (const FMilUnitId U : Team)
		{
			if (U != *Gunner && C.Units->FindDefinition(U) && C.Units->FindDefinition(U)->Abilities.HasTagExact(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Mortar"))))
			{
				C.Units->ApplyDamage(U, 1000.f);
			}
		}
		const int32 Before = C.Combat->GetFactionStats(C.Blue).IndirectShots;
		TestFalse(TEXT("Anforderung angenommen"), C.Combat->RequestFireMission(C.Blue, { C.BlueUnits[2] }, RedCenter).IsEmpty());
		C.Simulation->RunStepsImmediately(200);
		TestEqual(TEXT("Ohne Bedienung kein Schuss"), C.Combat->GetFactionStats(C.Blue).IndirectShots, Before);
		return true;
	}));
	Finish();
	return true;
}

// Artillerietrupp besetzt das Feldgeschuetz (Richtschuetze nur Artillerist) und schiesst auf Anforderung auf 500 m
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilArtilleryIntegrationTest, "MilSim.Game.Integration.Artillery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilArtilleryIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilFireSupportTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		TArray<FMilVehicleId> Guns;
		const TArray<FMilUnitId> Team = C.SpawnTeam(TEXT("DA_Org_TeamArtillery"), FVector(-40000.f, -3000.f, 0.f), &Guns);
		if (!TestTrue(TEXT("Artillerietrupp mit Geschuetz"), Team.Num() == 3 && Guns.Num() == 1))
		{
			return true;
		}
		const UMilCrewSubsystem* Crew = C.World->GetSubsystem<UMilCrewSubsystem>();
		const FMilVehicleStore& VStore = C.World->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		C.Submit(C.Blue, MilSimTags::Command_Mount, Team);
		int32 Steps = 0;
		auto Gunner = [&]() { return VStore.FindRuntime(Guns[0])->Seats[VStore.FindDefinition(Guns[0])->FindSeat(MilSimTags::SeatRole_Gunner)]; };
		while (!Gunner().IsValid() && Steps < 900) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		const UMilUnitDefinition* GunnerDef = C.Units->FindDefinition(Gunner());
		TestTrue(TEXT("Richtschuetze ist Artillerist"), GunnerDef && GunnerDef->Abilities.HasTagExact(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Artillery"))));
		C.PrepareRed(FVector(10000.f, -300.f, 0.f));
		FVector RedCenter = FVector::ZeroVector;
		C.Store->ComputeCentroid(C.RedUnits, RedCenter);
		MilTest::SetCombatEnabled(true);
		const float RedBefore = C.TotalHealth(C.RedUnits);
		const int32 ShotsBefore = C.Combat->GetFactionStats(C.Blue).IndirectShots;
		const FString Shooter = C.Combat->RequestFireMission(C.Blue, Team, RedCenter);
		TestFalse(FString::Printf(TEXT("Anforderung an das Geschuetz (%s)"), *Shooter), Shooter.IsEmpty());
		// Spieltest 2026-11-13: Lage der Feueraufträge im Detailfenster, Geschuetz richtet Seite und Hoehe
		TArray<UMilCombatSubsystem::FFireSupportStatus> Status;
		C.Combat->GetFireSupportStatus(Team, {}, Status);
		TestTrue(FString::Printf(TEXT("Lage: ein Geschuetz im Auftrag (%d Zeilen)"), Status.Num()),
			Status.Num() == 1 && Status[0].bActive && Status[0].RoundsTotal > 0 && Status[0].RoundsFired == 0);
		bool bAimed = false;
		for (int32 k = 0; k < 400 && !bAimed; ++k)
		{
			C.Simulation->RunStepsImmediately(1);
			bAimed = C.Combat->GetFactionStats(C.Blue).IndirectShots > ShotsBefore;
			if (bAimed)
			{
				const FMilWeaponStationState& Station = VStore.FindRuntime(Guns[0])->Stations[0];
				const FMilVehicleTransform* GunTransform = VStore.FindTransform(Guns[0]);
				const float WantYaw = FRotator::NormalizeAxis((RedCenter - GunTransform->Location).Rotation().Yaw - GunTransform->Yaw);
				TestTrue(FString::Printf(TEXT("Erster Schuss erst ausgerichtet (Seite %.1f / %.1f, Hoehe %.1f Grad)"), Station.Yaw, WantYaw, Station.Pitch),
					FMath::Abs(FMath::FindDeltaAngleDegrees(Station.Yaw, WantYaw)) < 3.f && Station.Pitch > 0.3f); // flacher Bogen auf 500 m: unter 1 Grad
			}
		}
		TestTrue(TEXT("Geschuetz feuert nach dem Ausrichten"), bAimed);
		C.Simulation->RunStepsImmediately(800);
		TestEqual(TEXT("Vier Schuss aus dem Geschuetz"), C.Combat->GetFactionStats(C.Blue).IndirectShots - ShotsBefore, 4);
		TestEqual(TEXT("Munition verbraucht"), VStore.FindRuntime(Guns[0])->Stations[0].Rounds[0], 36);
		TestTrue(FString::Printf(TEXT("Wirkung (%.0f -> %.0f)"), RedBefore, C.TotalHealth(C.RedUnits)), C.TotalHealth(C.RedUnits) < RedBefore);
		return true;
	}));
	Finish();
	return true;
}

// E-M10: KI-Regel fuer die Feueranforderung (Kontakt, Anzahl, Entfernung, Pause)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAIFireSupportCoreTest, "MilSim.Core.Equipment.AIFireSupport",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilAIFireSupportCoreTest::RunTest(const FString& Parameters)
{
	FMilOrgAIParams Params;
	FMilOrgAIMemory Memory;
	FMilOrgAIPerception Perception;
	Perception.bContact = true;
	Perception.KnownEnemies = 5;
	Perception.OwnCentroid = FVector::ZeroVector;
	Perception.EnemyCentroid = FVector(20000.f, 0.f, 0.f);
	FVector Target;
	TestTrue(TEXT("Kontakt mit 5 Gegnern auf 200 m: anfordern"), MilSim::OrgAI::ShouldRequestFireSupport(Memory, Perception, Params, 1.f, Target)
		&& Target.Equals(Perception.EnemyCentroid));
	TestFalse(TEXT("Pause: nicht sofort erneut"), MilSim::OrgAI::ShouldRequestFireSupport(Memory, Perception, Params, 1.f, Target));
	TestTrue(TEXT("Nach der Pause wieder"), MilSim::OrgAI::ShouldRequestFireSupport(Memory, Perception, Params, Params.FireSupportInterval, Target));
	FMilOrgAIMemory Fresh;
	Perception.EnemyCentroid = FVector(5000.f, 0.f, 0.f);
	TestFalse(TEXT("Zu nah (50 m): kein Steilfeuer"), MilSim::OrgAI::ShouldRequestFireSupport(Fresh, Perception, Params, 1.f, Target));
	Perception.EnemyCentroid = FVector(20000.f, 0.f, 0.f);
	Perception.KnownEnemies = 2;
	TestFalse(TEXT("Zu wenige Gegner"), MilSim::OrgAI::ShouldRequestFireSupport(Fresh, Perception, Params, 1.f, Target));
	Perception.KnownEnemies = 5;
	Params.bRequestFireSupport = false;
	TestFalse(TEXT("Abgeschaltet"), MilSim::OrgAI::ShouldRequestFireSupport(Fresh, Perception, Params, 1.f, Target));
	return true;
}

// E-M10: Rote KI-Gruppe erkennt den blauen Zug auf Distanz und fordert Feuer an; der rote Moersertrupp schiesst
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAIFireSupportIntegrationTest, "MilSim.Game.Integration.AIFireSupport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAIFireSupportIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilFireSupportTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamMortar.DA_Org_TeamMortar"));
		if (!TestNotNull(TEXT("Moersertrupp"), Template))
		{
			return true;
		}
		// Roter Moersertrupp 100 m hinter der roten Gruppe; blauer Zug 200 m vor der roten Gruppe, haelt das Feuer
		const FMilOrgId RedMortar = C.Orgs->SpawnFromTemplate(*Template, C.Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(20000.f, 0.f, 0.f)), 250.f);
		C.Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> MortarUnits;
		C.Orgs->GetModel().CollectUnitsRecursive(RedMortar, MortarUnits);
		C.Place(C.RedUnits, FVector(10000.f, -300.f, 0.f), 250.f);
		C.Place(C.BlueUnits, FVector(-10000.f, -1500.f, 0.f), 300.f);
		for (const FMilUnitId U : C.BlueUnits)
		{
			C.Store->FindHealthMutable(U)->Health = 100000.f;
			C.Store->FindHealthMutable(U)->MaxHealth = 100000.f;
		}
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.BlueUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		MilTest::SetCombatEnabled(true);
		MilTest::SetAIEnabled(true);
		const int32 RequestsBefore = C.Combat->GetFactionStats(C.Red).FireMissions;
		const int32 ShotsBefore = C.Combat->GetFactionStats(C.Red).IndirectShots;
		const float BlueBefore = C.TotalHealth(C.BlueUnits);
		int32 Steps = 0;
		while (C.Combat->GetFactionStats(C.Red).IndirectShots - ShotsBefore < 2 && Steps < 1600) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		C.Simulation->RunStepsImmediately(700); // Flugzeit
		TestTrue(FString::Printf(TEXT("KI fordert Feuer an (%d)"), C.Combat->GetFactionStats(C.Red).FireMissions - RequestsBefore),
			C.Combat->GetFactionStats(C.Red).FireMissions > RequestsBefore);
		TestTrue(FString::Printf(TEXT("Roter Moerser schiesst (%d Schuss nach %d Schritten)"), C.Combat->GetFactionStats(C.Red).IndirectShots - ShotsBefore, Steps),
			C.Combat->GetFactionStats(C.Red).IndirectShots - ShotsBefore >= 2);
		TestTrue(FString::Printf(TEXT("Wirkung beim blauen Zug (%.0f -> %.0f)"), BlueBefore, C.TotalHealth(C.BlueUnits)), C.TotalHealth(C.BlueUnits) < BlueBefore);
		return true;
	}));
	Finish();
	return true;
}

#endif
