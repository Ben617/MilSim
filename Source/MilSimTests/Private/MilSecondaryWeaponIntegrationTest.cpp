#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilPerceptionSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilWeaponDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Zusatzwaffen im PIE (E-M6), Testkarte (blauer Zug um den Ursprung, rote Gruppe oestlich), KI aus.
namespace MilSecondaryTest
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
		FMilOrgId Platoon;
		TArray<FMilUnitId> PlatoonUnits, RedUnits;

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
			const FMilOrganizationModel& Model = Orgs->GetModel();
			for (const FMilOrgId Root : Model.GetRootOrgs())
			{
				if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; }
			}
			Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
			for (const FMilUnitIdentity& Identity : Store->GetIdentities())
			{
				if (Identity.Faction == Red) { RedUnits.Add(Identity.Id); }
			}
			return true;
		}

		FMilCommandResult Submit(const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FVector& Target = FVector::ZeroVector,
			const FGameplayTag& Param = FGameplayTag(), FMilVehicleId TargetVehicle = FMilVehicleId())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			Request.TargetVehicle = TargetVehicle;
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

		// Alle Blauen ausser Keep weit weg; alle halten das Feuer
		void Isolate(const TArray<FMilUnitId>& Keep, const FVector& Location)
		{
			Submit(Red, MilSimTags::Command_SetROE, RedUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
			Submit(Blue, MilSimTags::Command_SetROE, PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
			TArray<FMilUnitId> Others = PlatoonUnits;
			Others.RemoveAll([&](FMilUnitId U) { return Keep.Contains(U); });
			Place(Others, FVector(-150000.f, 0.f, 0.f));
			Place(Keep, Location);
		}

		// Rote motorisierte Gruppe: Soldaten weit weg (Feuer halten), die zwei leeren Jeeps an die angegebenen Orte
		TArray<FMilVehicleId> SpawnRedJeeps(const FVector& First, const FVector& Second)
		{
			const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
			if (!Template)
			{
				return {};
			}
			const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(150000.f, 0.f, 0.f)), 250.f);
			Simulation->RunStepsImmediately(2);
			TArray<FMilUnitId> Crew;
			Orgs->GetModel().CollectUnitsRecursive(Squad, Crew);
			Submit(Red, MilSimTags::Command_SetROE, Crew, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
			Place(Crew, FVector(150000.f, 30000.f, 0.f));
			const TArray<FMilVehicleId> Jeeps = Orgs->GetModel().FindOrg(Squad)->Vehicles;
			FMilVehicleStore& VStore = World->GetSubsystem<UMilVehicleSubsystem>()->GetStoreMutable();
			const FVector Locations[] = { First, Second };
			for (int32 k = 0; k < FMath::Min(2, Jeeps.Num()); ++k)
			{
				FMilVehicleTransform* T = VStore.FindTransformMutable(Jeeps[k]);
				T->Location = FVector(Locations[k].X, Locations[k].Y, T->Location.Z);
			}
			Place(RedUnits, FVector(150000.f, -30000.f, 0.f));
			return Jeeps;
		}
	};

	const UMilWeaponDefinition* LoadWeapon(const TCHAR* Name)
	{
		return LoadObject<UMilWeaponDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Weapons/%s.%s"), Name, Name));
	}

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

// Panzerabwehrschuetze zerstoert einen Jeep selbststaendig (Hohlladung, Totalverlust) und einen zweiten auf Befehl
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAntiTankIntegrationTest, "MilSim.Game.Integration.AntiTank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAntiTankIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilSecondaryTest;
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
		const UMilWeaponDefinition* Panzerfaust = LoadWeapon(TEXT("DA_Weapon_Panzerfaust"));
		if (!TestNotNull(TEXT("Panzerfaust"), Panzerfaust))
		{
			return true;
		}
		const TArray<FMilVehicleId> Jeeps = C.SpawnRedJeeps(FVector(15000.f, -1500.f, 0.f), FVector(15000.f, 6000.f, 0.f));
		if (!TestEqual(TEXT("Zwei rote Jeeps"), Jeeps.Num(), 2))
		{
			return true;
		}
		const FMilVehicleStore& VStore = C.World->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const FMilUnitId Gunner = C.PlatoonUnits[1];
		C.Isolate({ Gunner }, FVector::ZeroVector);
		TestTrue(TEXT("Panzerfaust zugewiesen"), C.Units->SetSecondaryWeapon(Gunner, Panzerfaust, 2));
		C.Submit(C.Blue, MilSimTags::Command_SetROE, { Gunner }, FVector::ZeroVector, MilSimTags::ROE_FireAtWill);
		MilTest::SetCombatEnabled(true);
		const UMilCombatSubsystem::FFactionStats Before = C.Combat->GetFactionStats(C.Blue);
		int32 Steps = 0;
		while (!VStore.FindState(Jeeps[0])->bDestroyed && Steps < 400) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		const UMilCombatSubsystem::FFactionStats After = C.Combat->GetFactionStats(C.Blue);
		TestTrue(FString::Printf(TEXT("Selbststaendig: Jeep in 150 m zerstoert (nach %d Schritten, %d Schuss)"), Steps, After.SecondaryShots - Before.SecondaryShots),
			VStore.FindState(Jeeps[0])->bDestroyed && After.SecondaryShots - Before.SecondaryShots >= 1);
		TestEqual(TEXT("Zerstoerung gezaehlt"), After.VehiclesDestroyed - Before.VehiclesDestroyed, 1);
		// Feuer halten: kein selbststaendiger Schuss; dann Befehl mit dem zweiten Jeep als Ziel
		C.Submit(C.Blue, MilSimTags::Command_SetROE, { Gunner }, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Simulation->RunStepsImmediately(140);
		TestFalse(TEXT("Feuer halten: zweiter Jeep unversehrt"), VStore.FindState(Jeeps[1])->bDestroyed);
		TestTrue(TEXT("Befehl Zusatzwaffe angenommen"),
			C.Submit(C.Blue, MilSimTags::Command_Secondary, { Gunner }, VStore.FindTransform(Jeeps[1])->Location, FGameplayTag(), Jeeps[1]).IsAccepted());
		Steps = 0;
		while (!VStore.FindState(Jeeps[1])->bDestroyed && Steps < 300) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("Auf Befehl: zweiter Jeep zerstoert (nach %d Schritten)"), Steps), VStore.FindState(Jeeps[1])->bDestroyed);
		TestEqual(TEXT("Bestand verbraucht"), C.Store->FindSecondary(Gunner)->Ammo, 0);
		return true;
	}));
	Finish();
	return true;
}

// Pionier geht an einen Jeep, legt die Sprengladung und zieht sich zurueck; die Ladung zerstoert den Jeep, der Pionier bleibt unverletzt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDemolitionIntegrationTest, "MilSim.Game.Integration.Demolition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDemolitionIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilSecondaryTest;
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
		const UMilWeaponDefinition* Charge = LoadWeapon(TEXT("DA_Weapon_DemolitionCharge"));
		if (!TestNotNull(TEXT("Sprengladung"), Charge))
		{
			return true;
		}
		const TArray<FMilVehicleId> Jeeps = C.SpawnRedJeeps(FVector(4000.f, 0.f, 0.f), FVector(60000.f, 60000.f, 0.f));
		if (!TestEqual(TEXT("Zwei rote Jeeps"), Jeeps.Num(), 2))
		{
			return true;
		}
		const FMilVehicleStore& VStore = C.World->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const FMilUnitId Pioneer = C.PlatoonUnits[2];
		C.Isolate({ Pioneer }, FVector::ZeroVector);
		C.Units->SetSecondaryWeapon(Pioneer, Charge, 2);
		MilTest::SetCombatEnabled(true);
		TestTrue(TEXT("Befehl Sprengladung angenommen"),
			C.Submit(C.Blue, MilSimTags::Command_Secondary, { Pioneer }, VStore.FindTransform(Jeeps[0])->Location, FGameplayTag(), Jeeps[0]).IsAccepted());
		bool bApproached = false, bWithdrew = false;
		float Closest = TNumericLimits<float>::Max();
		int32 Steps = 0;
		while (!VStore.FindState(Jeeps[0])->bDestroyed && Steps < 800)
		{
			C.Simulation->RunStepsImmediately(1);
			++Steps;
			const EMilSecondaryPhase Phase = C.Store->FindSecondary(Pioneer)->Phase;
			bApproached |= Phase == EMilSecondaryPhase::Approach;
			bWithdrew |= Phase == EMilSecondaryPhase::Withdraw;
			Closest = FMath::Min(Closest, static_cast<float>(FVector::Dist2D(C.Store->FindTransform(Pioneer)->Location, VStore.FindTransform(Jeeps[0])->Location)));
		}
		TestTrue(FString::Printf(TEXT("Pionier ging heran (naechster Abstand %.0f cm)"), Closest), bApproached && Closest < 400.f);
		TestTrue(TEXT("Ladung gelegt, Pionier zieht sich zurueck"), bWithdrew && C.Combat->GetFactionStats(C.Blue).ChargesPlaced == 1);
		TestTrue(FString::Printf(TEXT("Jeep gesprengt (nach %d Schritten)"), Steps), VStore.FindState(Jeeps[0])->bDestroyed);
		const float Distance = static_cast<float>(FVector::Dist2D(C.Store->FindTransform(Pioneer)->Location, VStore.FindTransform(Jeeps[0])->Location));
		TestTrue(FString::Printf(TEXT("Pionier ausserhalb der Wirkung (%.0f m)"), Distance / 100.f), Distance > Charge->Secondary.BlastRadius);
		TestEqual(TEXT("Pionier unverletzt"), C.Store->FindHealth(Pioneer)->Health, C.Store->FindHealth(Pioneer)->MaxHealth);
		TestEqual(TEXT("Eine Ladung uebrig"), C.Store->FindSecondary(Pioneer)->Ammo, 1);
		return true;
	}));
	Finish();
	return true;
}

// Leuchtkugel (Gegner im Umkreis gelten als gesehen), Signal (Marke), Granatpistole auf einen Ort; Feuerdisziplin
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSignalWeaponsIntegrationTest, "MilSim.Game.Integration.SignalWeapons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSignalWeaponsIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilSecondaryTest;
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
		const UMilWeaponDefinition* Flare = LoadWeapon(TEXT("DA_Weapon_FlarePistol"));
		const UMilWeaponDefinition* Signal = LoadWeapon(TEXT("DA_Weapon_SignalPistol"));
		const UMilWeaponDefinition* Launcher = LoadWeapon(TEXT("DA_Weapon_GrenadePistol"));
		if (!TestTrue(TEXT("Waffen geladen"), Flare && Signal && Launcher))
		{
			return true;
		}
		const TArray<FMilUnitId> Team = { C.PlatoonUnits[1], C.PlatoonUnits[2], C.PlatoonUnits[3] };
		C.Isolate(Team, FVector(0.f, -6000.f, 0.f));
		C.Place(C.RedUnits, FVector(15000.f, -6000.f, 0.f), 250.f);
		for (const FMilUnitId U : C.RedUnits)
		{
			C.Store->FindHealthMutable(U)->Health = 100000.f;
			C.Store->FindHealthMutable(U)->MaxHealth = 100000.f;
		}
		C.Units->SetSecondaryWeapon(Team[0], Flare, 2);
		C.Units->SetSecondaryWeapon(Team[1], Signal, 2);
		C.Units->SetSecondaryWeapon(Team[2], Launcher, 6);
		MilTest::SetCombatEnabled(true);
		FVector RedCenter = FVector::ZeroVector;
		C.Store->ComputeCentroid(C.RedUnits, RedCenter);
		const FGameplayTag FlareClass = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Flare"));
		const FGameplayTag SignalClass = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Signal"));
		const FGameplayTag LauncherClass = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.GrenadeLauncher"));
		const UMilPerceptionSubsystem* Perception = C.World->GetSubsystem<UMilPerceptionSubsystem>();
		int32 SeenBefore = 0;
		for (const FMilUnitId U : C.RedUnits) { SeenBefore += Perception->IsSeenBy(C.Blue, U) ? 1 : 0; }

		// Leuchtkugel ueber den Roten: brennt in der Hoehe ueber dem Ziel, alle Roten im Umkreis gelten als gesehen
		TestTrue(TEXT("Leuchtkugel angenommen"), C.Submit(C.Blue, MilSimTags::Command_Secondary, Team, RedCenter, FlareClass).IsAccepted());
		int32 Steps = 0;
		while (C.Combat->GetFlares().Num() == 0 && Steps < 300) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		if (TestEqual(TEXT("Leuchtkugel brennt"), C.Combat->GetFlares().Num(), 1))
		{
			const FVector FlareLocation = C.Combat->GetFlares()[0].Location;
			TestTrue(FString::Printf(TEXT("Ueber dem Ziel (%.0f m daneben, %.0f m hoch)"), FVector::Dist2D(FlareLocation, RedCenter) / 100.f, (FlareLocation.Z - RedCenter.Z) / 100.f),
				FVector::Dist2D(FlareLocation, RedCenter) < 2500.f && FlareLocation.Z > RedCenter.Z + 2000.f);
		}
		C.Simulation->RunStepsImmediately(15);
		int32 SeenAfter = 0;
		for (const FMilUnitId U : C.RedUnits) { SeenAfter += Perception->IsSeenBy(C.Blue, U) ? 1 : 0; }
		TestEqual(FString::Printf(TEXT("Alle Roten gesehen (vorher %d)"), SeenBefore), SeenAfter, C.RedUnits.Num());
		TestEqual(TEXT("Nur der Leuchtpistolen-Schuetze hat gefeuert"), C.Store->FindSecondary(Team[0])->Ammo, 1);

		// Signal: Marke am Ziel
		TestTrue(TEXT("Signal angenommen"), C.Submit(C.Blue, MilSimTags::Command_Secondary, Team, RedCenter + FVector(0.f, 3000.f, 0.f), SignalClass).IsAccepted());
		Steps = 0;
		while (C.Combat->GetSignalMarkers().Num() == 0 && Steps < 600) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestEqual(TEXT("Signalmarke gesetzt"), C.Combat->GetSignalMarkers().Num(), 1);

		// Granatpistole auf die Roten: Wirkung
		const float RedBefore = C.TotalHealth(C.RedUnits);
		TestTrue(TEXT("Granatpistole angenommen"), C.Submit(C.Blue, MilSimTags::Command_Secondary, Team, RedCenter, LauncherClass).IsAccepted());
		C.Simulation->RunStepsImmediately(150);
		TestTrue(FString::Printf(TEXT("Granatpistole wirkt (%.0f -> %.0f)"), RedBefore, C.TotalHealth(C.RedUnits)), C.TotalHealth(C.RedUnits) < RedBefore);
		// Feuerdisziplin: kein Schuss mit Eigenen im Wirkungsradius
		FVector OwnCenter = FVector::ZeroVector;
		C.Store->ComputeCentroid(Team, OwnCenter);
		const int32 AmmoBefore = C.Store->FindSecondary(Team[2])->Ammo;
		C.Submit(C.Blue, MilSimTags::Command_Secondary, Team, OwnCenter + FVector(300.f, 0.f, 0.f), LauncherClass);
		C.Simulation->RunStepsImmediately(80);
		TestEqual(TEXT("Kein Schuss auf die eigene Gruppe"), C.Store->FindSecondary(Team[2])->Ammo, AmmoBefore);
		return true;
	}));
	Finish();
	return true;
}

#endif
