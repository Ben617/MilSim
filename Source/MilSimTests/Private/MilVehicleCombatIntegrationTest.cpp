#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Fahrzeugkampf im PIE (P5-M5), Testkarte (rote Gruppe ~60 m oestlich), KI aus:
// (1) Jeep-MG feuert nur mit Bediener; (2) mit Bediener: schwenkt zum Ziel, schiesst, trifft;
// (3) rote Infanterie nimmt die Jeeps ins Ziel (keine sichtbaren Soldaten), Treffer mit Wirkung, Jeep zerstoert,
//     Insassen steigen verwundet aus, Wrack nicht fahrbereit; (4) Antrieb zerstoert -> bewegungsunfaehig.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleCombatIntegrationTest, "MilSim.Game.Integration.VehicleCombatP5",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleCombatIntegrationTest::RunTest(const FString& Parameters)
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
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		const UMilVehicleMovementSubsystem* VehicleMovement = World->GetSubsystem<UMilVehicleMovementSubsystem>();
		const UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
		const UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		FMilUnitStore& Store = UnitSys->GetStoreMutable();
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Template"), Template))
		{
			return true;
		}
		TArray<FMilUnitId> RedUnits, MapBlue;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			(Identity.Faction == Red ? RedUnits : MapBlue).Add(Identity.Id);
		}
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, -2500.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		const TArray<FMilVehicleId> Jeeps = Orgs->GetModel().FindOrg(Squad)->Vehicles;
		if (!TestEqual(TEXT("Zwei Jeeps"), Jeeps.Num(), 2))
		{
			return true;
		}
		auto Submit = [&](const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& Units, const FGameplayTag& Param = FGameplayTag(),
			FMilVehicleId TargetVehicle = FMilVehicleId())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.ParameterTag = Param;
			Request.TargetVehicle = TargetVehicle;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
		};
		auto RunUntil = [&](TFunction<bool()> Condition, int32 MaxSteps)
		{
			int32 Steps = 0;
			while (!Condition() && Steps < MaxSteps) { Simulation->RunStepsImmediately(1); ++Steps; }
			return Steps;
		};
		auto CountMounted = [&]() { int32 N = 0; for (const FMilUnitId U : SquadUnits) { N += Crew->IsMounted(U) ? 1 : 0; } return N; };
		const UMilVehicleDefinition* Def = VStore.FindDefinition(Jeeps[0]);
		const int32 GunnerSeat = Def->FindSeat(MilSimTags::SeatRole_Gunner);
		auto Gunner = [&](int32 J) { return VStore.FindRuntime(Jeeps[J])->Seats[GunnerSeat]; };
		auto StationRounds = [&](int32 J) { return VStore.FindRuntime(Jeeps[J])->Stations[0].Rounds[0]; };

		// Alle halten zunaechst das Feuer; die Karten-Blauen sind nicht beteiligt; Rot ohne Schaden
		Submit(Blue, MilSimTags::Command_SetROE, SquadUnits, MilSimTags::ROE_HoldFire);
		Submit(Blue, MilSimTags::Command_SetROE, MapBlue, MilSimTags::ROE_HoldFire);
		Submit(Red, MilSimTags::Command_SetROE, RedUnits, MilSimTags::ROE_HoldFire);
		TMap<FMilUnitId, float> RedDamage;
		for (const FMilUnitId U : RedUnits) { RedDamage.Add(U, Store.FindWeaponStats(U)->Damage); Store.FindWeaponStatsMutable(U)->Damage = 0.f; }
		Submit(Blue, MilSimTags::Command_Mount, SquadUnits);
		RunUntil([&]() { return CountMounted() == 9; }, 900);
		TestEqual(TEXT("Aufgesessen"), CountMounted(), 9);
		MilTest::SetCombatEnabled(true);

		// (1) Ohne Bediener: Schuetzen steigen aus -> Stationen schweigen, auch bei Feuer frei
		const TArray<FMilUnitId> Gunners = { Gunner(0), Gunner(1) };
		Submit(Blue, MilSimTags::Command_Dismount, Gunners);
		RunUntil([&]() { return !Crew->IsMounted(Gunners[0]) && !Crew->IsMounted(Gunners[1]); }, 200);
		TestFalse(TEXT("Kein Bediener"), Gunner(0).IsValid() || Gunner(1).IsValid());
		TArray<FMilUnitId> Inside = SquadUnits;
		Inside.RemoveAll([&](FMilUnitId U) { return Gunners.Contains(U); });
		Submit(Blue, MilSimTags::Command_SetROE, Inside, MilSimTags::ROE_FireAtWill);
		const int32 RoundsBefore = StationRounds(0) + StationRounds(1);
		Simulation->RunStepsImmediately(100);
		TestEqual(TEXT("Ohne Bediener kein Schuss"), StationRounds(0) + StationRounds(1), RoundsBefore);

		// (2) Bediener steigen wieder ein (Schuetzensitz frei), Feuer frei -> MG schwenkt, schiesst, trifft
		Submit(Blue, MilSimTags::Command_Mount, { Gunners[0] }, FGameplayTag(), Jeeps[0]);
		Submit(Blue, MilSimTags::Command_Mount, { Gunners[1] }, FGameplayTag(), Jeeps[1]);
		RunUntil([&]() { return Crew->IsMounted(Gunners[0]) && Crew->IsMounted(Gunners[1]); }, 400);
		TestTrue(TEXT("Bediener wieder auf dem Schuetzensitz"), Gunner(0) == Gunners[0] && Gunner(1) == Gunners[1]);
		Submit(Blue, MilSimTags::Command_SetROE, Gunners, MilSimTags::ROE_FireAtWill);
		const UMilCombatSubsystem::FFactionStats BlueBefore = Combat->GetFactionStats(Blue);
		RunUntil([&]() { return Combat->GetFactionStats(Blue).StationShots - BlueBefore.StationShots >= 30; }, 600);
		const UMilCombatSubsystem::FFactionStats BlueAfter = Combat->GetFactionStats(Blue);
		TestTrue(FString::Printf(TEXT("MG feuert (%d Schuss)"), BlueAfter.StationShots - BlueBefore.StationShots), BlueAfter.StationShots - BlueBefore.StationShots >= 30);
		TestTrue(TEXT("Munition verbraucht"), StationRounds(0) + StationRounds(1) < RoundsBefore);
		TestTrue(FString::Printf(TEXT("Treffer auf Rot (%d)"), BlueAfter.EnemyHits - BlueBefore.EnemyHits), BlueAfter.EnemyHits > BlueBefore.EnemyHits);
		const FMilWeaponStationState& Station = VStore.FindRuntime(Jeeps[0])->Stations[0];
		TestTrue(TEXT("Station hat ein Ziel"), Station.TargetUnit.IsValid() || Station.TargetVehicle.IsValid());
		if (const FMilUnitTransform* T = Store.FindTransform(Station.TargetUnit))
		{
			const float Wanted = (T->Location - VStore.FindTransform(Jeeps[0])->Location).GetSafeNormal2D().Rotation().Yaw;
			TestTrue(TEXT("MG auf das Ziel geschwenkt"), FMath::Abs(FMath::FindDeltaAngleDegrees(VStore.FindTransform(Jeeps[0])->Yaw + Station.Yaw, Wanted)) < 10.f);
		}

		// (3) Rot gegen die Jeeps: Schuetzen steigen aus und fallen aus (keine sichtbaren Soldaten mehr), Blau haelt das Feuer,
		//     Rumpf vorgeschaedigt -> Infanterie zielt auf die Fahrzeuge und zerstoert sie
		Submit(Blue, MilSimTags::Command_SetROE, SquadUnits, MilSimTags::ROE_HoldFire);
		Submit(Blue, MilSimTags::Command_Dismount, Gunners);
		RunUntil([&]() { return !Crew->IsMounted(Gunners[0]) && !Crew->IsMounted(Gunners[1]); }, 200);
		for (const FMilUnitId G : Gunners) { UnitSys->ApplyDamage(G, 1000.f); }
		for (const FMilUnitId U : RedUnits) { Store.FindWeaponStatsMutable(U)->Damage = RedDamage[U]; }
		const int32 Hull = Def->FindZone(MilSimTags::VehicleZone_Hull);
		VStore.FindRuntimeMutable(Jeeps[0])->ZoneHealth[Hull] = 30.f;
		TArray<FMilUnitId> Occupants;
		for (const FMilUnitId U : VStore.FindRuntime(Jeeps[0])->Seats) { if (U.IsValid()) { Occupants.Add(U); } }
		// Rot wird vor diesem Abschnitt wieder gesundgemacht. Im Abschnitt davor hat das MG auf Rot gefeuert;
		// wie viele dabei ausfallen, haengt davon ab, **wer** gerade auf dem Schuetzensitz sitzt. Seit die
		// Sitzvergabe die Truppe zusammenhaelt (S4-1), war das ein anderer Soldat und Rot war vollstaendig
		// ausgefallen - dann kann niemand mehr auf die Jeeps schiessen, und dieser Abschnitt misst nichts.
		for (const FMilUnitId U : RedUnits)
		{
			FMilUnitHealth* Health = Store.FindHealthMutable(U);
			Health->Health = Health->MaxHealth;
			Health->Condition = MilSim::Health::ConditionFor(Health->Health, *Store.FindStats(U));
		}
		Submit(Red, MilSimTags::Command_SetROE, RedUnits, MilSimTags::ROE_FireAtWill);
		bool bRedTargetedVehicle = false;
		const UMilCombatSubsystem::FFactionStats RedBefore = Combat->GetFactionStats(Red);
		const int32 Steps = RunUntil([&]()
		{
			for (const FMilUnitId U : RedUnits) { bRedTargetedVehicle |= Store.FindCombat(U) && Jeeps.Contains(Store.FindCombat(U)->TargetVehicle); }
			return VStore.FindState(Jeeps[0])->bDestroyed;
		}, 2400);
		const UMilCombatSubsystem::FFactionStats RedAfter = Combat->GetFactionStats(Red);
		TestTrue(TEXT("Rote Infanterie zielt auf die Jeeps"), bRedTargetedVehicle);
		TestTrue(FString::Printf(TEXT("Treffer mit Wirkung (%d)"), RedAfter.VehicleHits - RedBefore.VehicleHits), RedAfter.VehicleHits > RedBefore.VehicleHits);
		TestTrue(FString::Printf(TEXT("Jeep zerstoert (nach %d Schritten)"), Steps), VStore.FindState(Jeeps[0])->bDestroyed);
		TestEqual(TEXT("Zerstoerung gezaehlt"), RedAfter.VehiclesDestroyed - RedBefore.VehiclesDestroyed, 1);
		TestEqual(TEXT("Wrack leer"), VStore.CountOccupants(Jeeps[0]), 0);
		int32 Wounded = 0;
		for (const FMilUnitId U : Occupants) { Wounded += Store.FindHealth(U)->Health < Store.FindHealth(U)->MaxHealth ? 1 : 0; }
		TestEqual(TEXT("Insassen verwundet ausgestiegen"), Wounded, Occupants.Num());
		TestFalse(TEXT("Wrack nicht fahrbereit"), VehicleMovement->CanDrive(Jeeps[0]));

		// (4) Antrieb zerstoert -> bewegungsunfaehig (Jeep 2 hat noch einen Fahrer)
		MilTest::SetCombatEnabled(false);
		if (!VStore.FindState(Jeeps[1])->bDestroyed && VehicleMovement->CanDrive(Jeeps[1]))
		{
			VStore.FindRuntimeMutable(Jeeps[1])->ZoneHealth[Def->FindZone(MilSimTags::VehicleZone_Mobility)] = 0.f;
			TestFalse(TEXT("Antrieb zerstoert: nicht fahrbereit"), VehicleMovement->CanDrive(Jeeps[1]));
		}
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
