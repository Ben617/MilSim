#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilCrew.h"
#include "MilCrewSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilPerception.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitDefinition.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilWeaponDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spezialisierungen (E-M7): Sitzregel nach Faehigkeit, Tarnung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSpecializationCoreTest, "MilSim.Core.Equipment.Specialization",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSpecializationCoreTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Crew;
	const FGameplayTag HeliPilot = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.HeliPilot"));
	UMilVehicleDefinition* Heli = NewObject<UMilVehicleDefinition>();
	auto Seat = [](const FGameplayTag& Role) { FMilVehicleSeatDef S; S.Role = Role; return S; };
	Heli->Seats = { Seat(MilSimTags::SeatRole_Driver), Seat(MilSimTags::SeatRole_Commander), Seat(MilSimTags::SeatRole_Passenger), Seat(MilSimTags::SeatRole_Passenger) };
	Heli->Seats[0].RequiredAbilities.AddTag(HeliPilot);
	// U3 ist Pilot; Reihenfolge U1 (Fuehrer), U2, U3, U4
	auto CanTake = [&](FMilUnitId Unit, const FMilVehicleSeatDef& S) { return S.RequiredAbilities.IsEmpty() || Unit == FMilUnitId(3); };
	TArray<FMilUnitId> Empty;
	Empty.Init(FMilUnitId(), 4);
	TArray<FSeatAssignment> Out;
	AssignSeats({ FVehicleSeats{ Heli, Empty } }, { FMilUnitId(1), FMilUnitId(2), FMilUnitId(3), FMilUnitId(4) }, FMilUnitId(1), Out, CanTake);
	auto SeatOf = [&Out](uint32 Unit) { const FSeatAssignment* A = Out.FindByPredicate([Unit](const FSeatAssignment& X) { return X.Unit == FMilUnitId(Unit); }); return A ? A->Seat : INDEX_NONE; };
	TestEqual(TEXT("Alle vier sitzen"), Out.Num(), 4);
	TestEqual(TEXT("Pilot auf dem Pilotensitz (obwohl nicht zuerst in der Liste)"), SeatOf(3), 0);
	TestEqual(TEXT("Fuehrer auf dem Kommandantensitz"), SeatOf(1), 1);
	TestTrue(TEXT("Schuetzen auf Mitfahrersitzen"), SeatOf(2) >= 2 && SeatOf(4) >= 2);
	AssignSeats({ FVehicleSeats{ Heli, Empty } }, { FMilUnitId(1), FMilUnitId(2) }, FMilUnitId(1), Out, CanTake);
	TestTrue(TEXT("Ohne Pilot bleibt der Pilotensitz frei"), SeatOf(2) >= 2);
	// Nachruecken: ausgefallener Pilot (U3); Mitfahrer U2 darf nicht, U5 (Pilot) uebernimmt
	const TArray<FMilUnitId> Occupants = { FMilUnitId(3), FMilUnitId(1), FMilUnitId(2), FMilUnitId(5) };
	TArray<TPair<int32, int32>> Moves;
	ComputeReplacements(*Heli, Occupants, [](FMilUnitId U) { return U != FMilUnitId(3); }, Moves,
		[](FMilUnitId U, const FMilVehicleSeatDef& S) { return S.RequiredAbilities.IsEmpty() || U == FMilUnitId(5); });
	TestTrue(TEXT("Nur der zweite Pilot rueckt auf den Pilotensitz"), Moves.Num() == 1 && Moves[0].Key == 3 && Moves[0].Value == 0);
	ComputeReplacements(*Heli, { FMilUnitId(3), FMilUnitId(1), FMilUnitId(2), FMilUnitId() }, [](FMilUnitId U) { return U != FMilUnitId(3); }, Moves,
		[](FMilUnitId U, const FMilVehicleSeatDef& S) { return S.RequiredAbilities.IsEmpty(); });
	TestEqual(TEXT("Kein Pilot an Bord: niemand rueckt nach"), Moves.Num(), 0);

	// Tarnung: halbe Erkennungsreichweite
	FMilPerceptionParams Normal, Concealed;
	Concealed.ConcealmentFactor = 0.5f;
	TestTrue(TEXT("Tarnung halbiert die Erkennungsreichweite"), FMath::IsNearlyEqual(MilSim::Perception::DetectionRange(40000.f, 1.f, false, false, Concealed),
		0.5f * MilSim::Perception::DetectionRange(40000.f, 1.f, false, false, Normal)));
	return true;
}

namespace MilSpecializationTest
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

		void Submit(const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FGameplayTag& Param = FGameplayTag())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.ParameterTag = Param;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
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

		// Waffe eines Soldaten tauschen (wie die Einheitendefinition der Spezialisierung)
		void Arm(FMilUnitId Unit, const UMilWeaponDefinition& Weapon)
		{
			*Store->FindWeaponStatsMutable(Unit) = Weapon.Stats;
			*Store->FindWeaponStateMutable(Unit) = MilSim::Weapons::MakeInitialState(Weapon.Stats, 4);
		}

		void Toughen(const TArray<FMilUnitId>& InUnits)
		{
			for (const FMilUnitId U : InUnits)
			{
				Store->FindHealthMutable(U)->Health = 100000.f;
				Store->FindHealthMutable(U)->MaxHealth = 100000.f;
			}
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

	template <typename T>
	const T* Load(const TCHAR* Folder, const TCHAR* Name)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/%s/%s.%s"), Folder, Name, Name));
	}
}

// E-M7: Spezialisierungen aus den Daten; MG-Schuetze unterdrueckt staerker als ein Infanterist; Scharfschuetze trifft auf
// 600 m (Gewehr nicht) und waehlt den Fuehrer; Pilotensitz des Hubschraubers nur fuer den Hubschrauberpiloten
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSpecializationIntegrationTest, "MilSim.Game.Integration.Specialization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSpecializationIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilSpecializationTest;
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
		// Daten: Spezialisierungen mit Waffen und Faehigkeiten
		const UMilUnitDefinition* MgUnit = Load<UMilUnitDefinition>(TEXT("Units"), TEXT("DA_Unit_MachineGunner"));
		const UMilUnitDefinition* SniperUnit = Load<UMilUnitDefinition>(TEXT("Units"), TEXT("DA_Unit_Sniper"));
		const UMilUnitDefinition* PilotUnit = Load<UMilUnitDefinition>(TEXT("Units"), TEXT("DA_Unit_HeliPilot"));
		const UMilUnitDefinition* AtUnit = Load<UMilUnitDefinition>(TEXT("Units"), TEXT("DA_Unit_AntiTank"));
		if (!TestTrue(TEXT("Spezialisierungen vorhanden"), MgUnit && SniperUnit && PilotUnit && AtUnit && MgUnit->PrimaryWeapon && SniperUnit->PrimaryWeapon))
		{
			return true;
		}
		TestTrue(TEXT("MG-Schuetze: MG mit Unterdrueckung x2"), MgUnit->PrimaryWeapon->Stats.SuppressionFactor >= 2.f);
		TestTrue(TEXT("Panzerabwehrschuetze: Panzerfaust"), AtUnit->SecondaryWeapon && AtUnit->SecondaryWeapon->Secondary.Effect == EMilSecondaryEffect::ShapedCharge && AtUnit->SecondaryAmmo > 0);
		TestTrue(TEXT("Hubschrauberpilot: Faehigkeit"), PilotUnit->Abilities.HasTagExact(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.HeliPilot"))));
		TestTrue(TEXT("Scharfschuetze: getarnt, weite Sicht"), SniperUnit->Stats.Perception.ConcealmentFactor < 1.f && SniperUnit->Stats.Perception.SightRange > 60000.f);

		// MG gegen Gewehr: je ein Blauer 150 m vor einer (zaehen, liegenden) roten Gruppe, Rote halten das Feuer
		const UMilOrgTemplate* SquadTemplate = Load<UMilOrgTemplate>(TEXT("Organizations"), TEXT("DA_Org_Squad"));
		const FMilOrgId Red2 = C.Orgs->SpawnFromTemplate(*SquadTemplate, C.Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(0.f, 9000.f, 0.f)), 250.f);
		C.Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> RedA = C.RedUnits, RedB;
		C.Orgs->GetModel().CollectUnitsRecursive(Red2, RedB);
		TArray<FMilUnitId> AllRed = RedA;
		AllRed.Append(RedB);
		C.Toughen(AllRed);
		C.Submit(C.Red, MilSimTags::Command_SetROE, AllRed, MilSimTags::ROE_HoldFire);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.BlueUnits, MilSimTags::ROE_HoldFire);
		const FMilUnitId Gunner = C.BlueUnits[1], Rifleman = C.BlueUnits[2];
		TArray<FMilUnitId> Others = C.BlueUnits;
		Others.Remove(Gunner);
		Others.Remove(Rifleman);
		C.Place(Others, FVector(-150000.f, 0.f, 0.f));
		C.Place({ Gunner }, FVector(0.f, -9000.f, 0.f));
		C.Place({ Rifleman }, FVector(0.f, 9000.f, 0.f));
		C.Place(RedA, FVector(15000.f, -9000.f, 0.f), 250.f);
		C.Place(RedB, FVector(15000.f, 9000.f, 0.f), 250.f);
		C.Arm(Gunner, *MgUnit->PrimaryWeapon);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, { Gunner, Rifleman }, MilSimTags::ROE_FireAtWill);
		MilTest::SetCombatEnabled(true);
		double SuppressionA = 0.0, SuppressionB = 0.0;
		for (int32 Step = 0; Step < 400; ++Step)
		{
			C.Simulation->RunStepsImmediately(1);
			for (const FMilUnitId U : RedA) { SuppressionA += C.Store->FindMorale(U)->Suppression; }
			for (const FMilUnitId U : RedB) { SuppressionB += C.Store->FindMorale(U)->Suppression; }
		}
		SuppressionA /= 400.0 * RedA.Num();
		SuppressionB /= 400.0 * RedB.Num();
		TestTrue(FString::Printf(TEXT("MG unterdrueckt staerker (mittlere Unterdrueckung %.2f : %.2f)"), SuppressionA, SuppressionB),
			SuppressionA > 0.05 && SuppressionA > SuppressionB * 1.5);

		// Scharfschuetze gegen Gewehr auf 600 m (rote Gruppe B), Fuehrer bevorzugt
		MilTest::SetCombatEnabled(false);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, { Gunner, Rifleman }, MilSimTags::ROE_HoldFire);
		C.Place({ Gunner }, FVector(-150000.f, 9000.f, 0.f));
		for (const FMilUnitId U : AllRed) { C.Store->FindMoraleMutable(U)->Suppression = 0.f; }
		const FMilUnitId Sniper = C.BlueUnits[3];
		C.Place({ Sniper }, FVector(-45000.f, -9000.f, 0.f));
		C.Place({ Rifleman }, FVector(-45000.f, 9000.f, 0.f));
		C.Arm(Sniper, *SniperUnit->PrimaryWeapon);
		*C.Store->FindStatsMutable(Sniper) = SniperUnit->Stats;
		for (const FMilUnitId U : AllRed)
		{
			FMilUnitPosture* Posture = C.Store->FindPostureMutable(U);
			Posture->Current = Posture->Target = MilSimTags::Posture_Standing;
		}
		const FMilOrgId RedSquadA = C.Orgs->GetModel().GetOrgOfUnit(RedA[0]);
		const FMilUnitId RedLeader = C.Orgs->GetModel().FindOrg(RedSquadA) ? C.Orgs->GetModel().FindOrg(RedSquadA)->Commander : FMilUnitId();
		const float RedABefore = [&]() { float S = 0.f; for (const FMilUnitId U : RedA) { S += C.Store->FindHealth(U)->Health; } return S; }();
		const float RedBBefore = [&]() { float S = 0.f; for (const FMilUnitId U : RedB) { S += C.Store->FindHealth(U)->Health; } return S; }();
		C.Submit(C.Blue, MilSimTags::Command_SetROE, { Sniper, Rifleman }, MilSimTags::ROE_FireAtWill);
		MilTest::SetCombatEnabled(true);
		FMilUnitId FirstTarget;
		for (int32 Step = 0; Step < 600; ++Step)
		{
			C.Simulation->RunStepsImmediately(1);
			if (!FirstTarget.IsValid()) { FirstTarget = C.Store->FindCombat(Sniper)->Target; }
		}
		const float SniperDamage = RedABefore - [&]() { float S = 0.f; for (const FMilUnitId U : RedA) { S += C.Store->FindHealth(U)->Health; } return S; }();
		const float RifleDamage = RedBBefore - [&]() { float S = 0.f; for (const FMilUnitId U : RedB) { S += C.Store->FindHealth(U)->Health; } return S; }();
		TestTrue(FString::Printf(TEXT("Scharfschuetze trifft auf 600 m (%.0f Schaden), Gewehr nicht (%.0f)"), SniperDamage, RifleDamage),
			SniperDamage > 0.f && RifleDamage == 0.f);
		const FMilUnitIdentity* FirstIdentity = C.Store->FindIdentity(FirstTarget);
		TestTrue(FString::Printf(TEXT("Erstes Ziel des Scharfschuetzen ist der Fuehrer (%s)"), FirstIdentity ? *FirstIdentity->Role.ToString() : TEXT("keins")),
			FirstTarget.IsValid() && (FirstTarget == RedLeader || (FirstIdentity && FirstIdentity->Role == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Role.Leader")))));
		return true;
	}));
	Finish();
	return true;
}

// E-M7: Luft-Gruppe steigt ein - der Hubschrauberpilot sitzt auf dem Pilotensitz; ein Infanterist darf nicht dorthin wechseln
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeatRuleIntegrationTest, "MilSim.Game.Integration.SeatRule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSeatRuleIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilSpecializationTest;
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
		const UMilOrgTemplate* Template = Load<UMilOrgTemplate>(TEXT("Organizations"), TEXT("DA_Org_SquadAir"));
		if (!TestNotNull(TEXT("Luft-Gruppe"), Template))
		{
			return true;
		}
		const FMilOrgId Squad = C.Orgs->SpawnFromTemplate(*Template, C.Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, -6000.f, 0.f)), 250.f);
		C.Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> SquadUnits;
		C.Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		const TArray<FMilVehicleId> Helis = C.Orgs->GetModel().FindOrg(Squad)->Vehicles;
		if (!TestTrue(TEXT("9 Soldaten, ein Hubschrauber"), SquadUnits.Num() == 9 && Helis.Num() == 1))
		{
			return true;
		}
		const FGameplayTag PilotAbility = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.HeliPilot"));
		const FMilUnitId* Pilot = SquadUnits.FindByPredicate([&](FMilUnitId U) { const UMilUnitDefinition* D = C.Units->FindDefinition(U); return D && D->Abilities.HasTagExact(PilotAbility); });
		if (!TestNotNull(TEXT("Hubschrauberpilot in der Gruppe"), Pilot))
		{
			return true;
		}
		const UMilCrewSubsystem* Crew = C.World->GetSubsystem<UMilCrewSubsystem>();
		C.Submit(C.Blue, MilSimTags::Command_Mount, SquadUnits);
		int32 Steps = 0;
		auto CountMounted = [&]() { int32 N = 0; for (const FMilUnitId U : SquadUnits) { N += Crew->IsMounted(U) ? 1 : 0; } return N; };
		while (CountMounted() < 9 && Steps < 1200) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestEqual(TEXT("Alle eingestiegen"), CountMounted(), 9);
		const FMilVehicleStore& VStore = C.World->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const UMilVehicleDefinition* Def = VStore.FindDefinition(Helis[0]);
		const int32 DriverSeat = Def->FindSeat(MilSimTags::SeatRole_Driver);
		TestEqual(TEXT("Pilot auf dem Pilotensitz"), VStore.FindRuntime(Helis[0])->Seats[DriverSeat], *Pilot);
		// Pilot steigt aus; ein Infanterist versucht, auf den Pilotensitz zu wechseln
		C.Submit(C.Blue, MilSimTags::Command_Dismount, { *Pilot });
		Steps = 0;
		while (Crew->IsMounted(*Pilot) && Steps < 200) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		const FMilUnitId Other = *SquadUnits.FindByPredicate([&](FMilUnitId U) { return U != *Pilot && Crew->IsMounted(U); });
		C.Submit(C.Blue, MilSimTags::Command_SwitchSeat, { Other }, MilSimTags::SeatRole_Driver);
		C.Simulation->RunStepsImmediately(40);
		TestFalse(TEXT("Infanterist darf nicht auf den Pilotensitz"), VStore.FindRuntime(Helis[0])->Seats[DriverSeat].IsValid());
		return true;
	}));
	Finish();
	return true;
}

#endif
