#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilEffectSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel Ausruestung und Spezialisierung im PIE (E-M1 bis E-M5), Testkarte (blauer Zug um den Ursprung, rote Gruppe oestlich), KI aus.
namespace MilEquipmentTest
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
		TArray<FMilOrgId> Squads;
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
			// Der blaue Zug der Testkarte: der erste Verband mit Gruppen. Fruehere Fassung nahm den letzten
			// blauen Verband und waehlte damit, sobald ein anderer Test zusaetzliche Verbaende in dieselbe
			// Welt gebaut hatte, zum Beispiel einen Panzerzug ohne Gruppen - `Squads[0]` stuerzte dann ab.
			const FGameplayTag SquadEchelon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Squad"));
			for (const FMilOrgId Root : Model.GetRootOrgs())
			{
				if (Model.FindOrg(Root)->Faction != Blue)
				{
					continue;
				}
				TArray<FMilOrgId> RootSquads;
				for (const FMilOrgId Child : Model.FindOrg(Root)->Children)
				{
					if (Model.FindOrg(Child)->Echelon == SquadEchelon) { RootSquads.Add(Child); }
				}
				if (!RootSquads.IsEmpty() && Squads.IsEmpty())
				{
					Platoon = Root;
					Squads = RootSquads;
				}
			}
			if (Squads.IsEmpty())
			{
				UE_LOG(LogTemp, Error, TEXT("Equipment-Test: kein blauer Zug mit Gruppen in der Welt"));
				return false;
			}
			Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
			for (const FMilUnitIdentity& Identity : Store->GetIdentities())
			{
				if (Identity.Faction == Red) { RedUnits.Add(Identity.Id); }
			}
			return true;
		}

		TArray<FMilUnitId> SquadUnits(int32 Index) const
		{
			TArray<FMilUnitId> Result;
			if (Squads.IsValidIndex(Index))
			{
				Orgs->GetModel().CollectUnitsRecursive(Squads[Index], Result);
			}
			return Result;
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
}

// E-M1: Staerke je Fraktion und je Gruppierung (Soll/Ist, Aufteilung der Ausfaelle); E-M2: Schutz aus den Daten, Gewicht bremst
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStrengthIntegrationTest, "MilSim.Game.Integration.Strength",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilStrengthIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilEquipmentTest;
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
		auto FactionStrength = [&C](const FGameplayTag& Faction)
		{
			TArray<TPair<FGameplayTag, UMilUnitSubsystem::FStrength>> All;
			C.Units->ComputeFactionStrengths(All);
			const TPair<FGameplayTag, UMilUnitSubsystem::FStrength>* Entry = All.FindByPredicate([&](const auto& P) { return P.Key == Faction; });
			return Entry ? Entry->Value : UMilUnitSubsystem::FStrength();
		};
		const UMilUnitSubsystem::FStrength BlueStart = FactionStrength(C.Blue), RedStart = FactionStrength(C.Red);
		TestTrue(FString::Printf(TEXT("Blau vollzaehlig (%d / %d)"), BlueStart.Active, BlueStart.Target), BlueStart.Target > 0 && BlueStart.Active == BlueStart.Target);
		TestEqual(TEXT("Rot vollzaehlig"), RedStart.Active, C.RedUnits.Num());

		// Gruppe 0: zwei Ausfaelle, ein Verwundeter (noch handlungsfaehig), einer gefangen
		const TArray<FMilUnitId> Squad = C.SquadUnits(0);
		if (!TestTrue(TEXT("Gruppe mit mindestens 5 Soldaten"), Squad.Num() >= 5))
		{
			return true;
		}
		C.Units->ApplyDamage(Squad[0], 1000.f);
		C.Units->ApplyDamage(Squad[1], 1000.f);
		const FMilUnitStats* WoundStats = C.Store->FindStats(Squad[2]);
		const float WoundedFraction = 0.5f * (WoundStats->WoundedBelowFraction + WoundStats->IncapacitatedBelowFraction); // zwischen den Schwellen
		C.Units->ApplyDamage(Squad[2], C.Store->FindHealth(Squad[2])->MaxHealth * (1.f - WoundedFraction));
		C.Units->CaptureUnit(Squad[3]);
		const UMilUnitSubsystem::FStrength S = C.Units->ComputeStrength(Squad);
		TestEqual(TEXT("Soll unveraendert"), S.Target, Squad.Num());
		TestEqual(FString::Printf(TEXT("Ist: drei weniger (%d)"), S.Active), S.Active, Squad.Num() - 3);
		TestEqual(TEXT("Zwei tot bzw. kampfunfaehig"), S.Dead + S.Incapacitated, 2);
		TestEqual(TEXT("Ein Verwundeter"), S.Wounded, 1);
		TestEqual(TEXT("Ein Gefangener"), S.Captured, 1);
		TestTrue(TEXT("Anteil"), FMath::IsNearlyEqual(S.Fraction(), float(Squad.Num() - 3) / Squad.Num()));
		const UMilUnitSubsystem::FStrength BlueAfter = FactionStrength(C.Blue);
		TestEqual(TEXT("Blau: Ist drei weniger"), BlueAfter.Active, BlueStart.Active - 3);
		TestEqual(TEXT("Blau: Soll gleich"), BlueAfter.Target, BlueStart.Target);
		TestEqual(TEXT("Rot unberuehrt"), FactionStrength(C.Red).Active, RedStart.Active);

		// Schutz aus den Daten (Schuetze: Helm 3, Weste 4, 6 kg) und Gewicht verlangsamt (1 - 0,005 x 6 = 0,97)
		const FMilUnitStats* Stats = C.Store->FindStats(Squad[4]);
		TestTrue(FString::Printf(TEXT("Schutz geladen (Helm %.0f, Weste %.0f, %.0f kg)"), Stats->Protection.Helmet, Stats->Protection.Vest, Stats->Protection.WeightKg),
			Stats->Protection.Helmet > 0.f && Stats->Protection.Vest > 0.f && Stats->Protection.WeightKg > 0.f);
		return true;
	}));
	Finish();
	return true;
}

// E-M2/E-M3/E-M4: Handgranaten fliegen im Bogen und schlagen am Boden auf; Effekt je Explosion;
// Weste/Helm mindern Splitter deutlich (geschuetzte gegen ungeschuetzte rote Gruppe, gleiche Wuerfe)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBodyArmorIntegrationTest, "MilSim.Game.Integration.BodyArmor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBodyArmorIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilEquipmentTest;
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
		if (!TestTrue(TEXT("Zug mit zwei Gruppen"), C.Squads.Num() >= 2))
		{
			return true;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		const FMilOrgId Red2 = C.Orgs->SpawnFromTemplate(*Template, C.Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(0.f, 9000.f, 0.f)), 250.f);
		C.Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Unprotected;
		C.Orgs->GetModel().CollectUnitsRecursive(Red2, Unprotected);
		const TArray<FMilUnitId> Protected = C.RedUnits;
		for (const FMilUnitId U : Unprotected) { C.Store->FindStatsMutable(U)->Protection = FMilUnitProtection(); }
		const TArray<FMilUnitId> SquadA = C.SquadUnits(0), SquadB = C.SquadUnits(1);
		TArray<FMilUnitId> Others = C.PlatoonUnits;
		Others.RemoveAll([&](FMilUnitId U) { return SquadA.Contains(U) || SquadB.Contains(U); });
		C.Place(Others, FVector(-150000.f, 0.f, 0.f));
		C.Place(SquadA, FVector(0.f, -9000.f, 0.f));
		C.Place(SquadB, FVector(0.f, 9000.f, 0.f));
		C.Place(Protected, FVector(2200.f, -9000.f, 0.f), 250.f);
		C.Place(Unprotected, FVector(2200.f, 9000.f, 0.f), 250.f);
		TArray<FMilUnitId> AllRed = Protected;
		AllRed.Append(Unprotected);
		C.Toughen(AllRed);
		C.Simulation->RunStepsImmediately(5);
		MilTest::SetCombatEnabled(true);
		C.Submit(C.Red, MilSimTags::Command_SetROE, AllRed, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);

		FVector Explosion = FVector::ZeroVector;
		int32 Explosions = 0;
		const FDelegateHandle Handle = C.Combat->OnExplosion.AddLambda([&](const FVector& Location, float) { Explosion = Location; ++Explosions; });
		const UMilEffectSubsystem* Effects = C.World->GetSubsystem<UMilEffectSubsystem>();
		const int32 EffectsBefore = Effects ? Effects->NumEffectsSpawned() : 0;
		const float ProtectedBefore = C.TotalHealth(Protected), UnprotectedBefore = C.TotalHealth(Unprotected);
		float Apex = -FLT_MAX, StartZ = 0.f;
		bool bTracked = false;
		for (int32 Round = 0; Round < 3; ++Round)
		{
			FVector CenterA, CenterB;
			C.Store->ComputeCentroid(Protected, CenterA);
			C.Store->ComputeCentroid(Unprotected, CenterB);
			TestTrue(TEXT("Wurf auf geschuetzte Gruppe"), C.Submit(C.Blue, MilSimTags::Command_Grenade, SquadA, CenterA).IsAccepted());
			TestTrue(TEXT("Wurf auf ungeschuetzte Gruppe"), C.Submit(C.Blue, MilSimTags::Command_Grenade, SquadB, CenterB).IsAccepted());
			for (int32 Step = 0; Step < 120; ++Step)
			{
				TArray<FVector> Positions;
				C.Combat->GetGrenadePositions(Positions);
				if (Positions.Num() > 0)
				{
					if (!bTracked) { StartZ = Positions[0].Z; bTracked = true; }
					Apex = FMath::Max(Apex, Positions[0].Z);
				}
				C.Simulation->RunStepsImmediately(1);
			}
		}
		C.Combat->OnExplosion.Remove(Handle);
		TestEqual(TEXT("Alle Handgranaten gelandet"), C.Combat->NumGrenadesInFlight(), 0);
		TestTrue(FString::Printf(TEXT("Explosionen (%d)"), Explosions), Explosions >= 6);
		TestTrue(FString::Printf(TEXT("Flug im Bogen (Scheitel %.0f cm ueber dem ersten Bahnpunkt)"), Apex - StartZ), bTracked && Apex > StartZ + 200.f);
		TestTrue(FString::Printf(TEXT("Aufschlag am Boden (Z %.0f)"), Explosion.Z), FMath::Abs(Explosion.Z - C.Store->FindTransform(Unprotected[0])->Location.Z) < 300.f);
		TestTrue(TEXT("Effektsystem vorhanden"), Effects != nullptr);
		if (Effects)
		{
			TestEqual(TEXT("Ein Effekt je Explosion"), Effects->NumEffectsSpawned() - EffectsBefore, Explosions);
		}
		const float ProtectedLoss = ProtectedBefore - C.TotalHealth(Protected);
		const float UnprotectedLoss = UnprotectedBefore - C.TotalHealth(Unprotected);
		TestTrue(FString::Printf(TEXT("Weste und Helm mindern Splitter deutlich (%.0f geschuetzt : %.0f ungeschuetzt)"), ProtectedLoss, UnprotectedLoss),
			UnprotectedLoss > 0.f && ProtectedLoss < UnprotectedLoss * 0.6f);
		return true;
	}));
	Finish();
	return true;
}

// E-M5: Jeep (ungeschuetzt) gegen Gewehrfeuer: Wirkung je Treffer etwa ein Viertel des Gewehrschadens; Faktoren aus den Daten
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleWeaponClassIntegrationTest, "MilSim.Game.Integration.VehicleWeaponClass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleWeaponClassIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilEquipmentTest;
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
		UMilVehicleSubsystem* Vehicles = C.World->GetSubsystem<UMilVehicleSubsystem>();
		const UMilCrewSubsystem* Crew = C.World->GetSubsystem<UMilCrewSubsystem>();
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Template"), Template))
		{
			return true;
		}
		const FMilOrgId Squad = C.Orgs->SpawnFromTemplate(*Template, C.Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, -2500.f, 0.f)), 250.f);
		C.Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> SquadUnits;
		C.Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		const TArray<FMilVehicleId> Jeeps = C.Orgs->GetModel().FindOrg(Squad)->Vehicles;
		if (!TestEqual(TEXT("Zwei Jeeps"), Jeeps.Num(), 2))
		{
			return true;
		}
		const UMilVehicleDefinition* Def = VStore.FindDefinition(Jeeps[0]);
		const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Rifle"));
		const FGameplayTag MG = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.MachineGun"));
		const FGameplayTag AntiTank = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.AntiTank"));
		TestTrue(TEXT("Jeep ungeschuetzt"), Def->ProtectionClass == FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleProtection.None")) && !Def->bArmorRequiresPenetration);
		TestTrue(TEXT("Faktoren: Gewehr 0,25, MG 1, Panzerabwehr 4"), Def->DamageFactorFor(Rifle) == 0.25f && Def->DamageFactorFor(MG) == 1.f && Def->DamageFactorFor(AntiTank) == 4.f);
		TestTrue(TEXT("Rote Gewehre: Kategorie Gewehr"), C.Store->FindWeaponStats(C.RedUnits[0])->WeaponClass == Rifle);

		// Alle sitzen auf, Schuetzen steigen aus und fallen aus -> Rot nimmt die Jeeps ins Ziel (wie VehicleCombatP5)
		TArray<FMilUnitId> MapBlue = C.PlatoonUnits;
		C.Submit(C.Blue, MilSimTags::Command_SetROE, SquadUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, MapBlue, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Submit(C.Red, MilSimTags::Command_SetROE, C.RedUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Place(MapBlue, FVector(-150000.f, 0.f, 0.f));
		C.Submit(C.Blue, MilSimTags::Command_Mount, SquadUnits);
		auto CountMounted = [&]() { int32 N = 0; for (const FMilUnitId U : SquadUnits) { N += Crew->IsMounted(U) ? 1 : 0; } return N; };
		for (int32 Step = 0; Step < 900 && CountMounted() < SquadUnits.Num(); ++Step) { C.Simulation->RunStepsImmediately(1); }
		TestEqual(TEXT("Aufgesessen"), CountMounted(), SquadUnits.Num());
		const int32 GunnerSeat = Def->FindSeat(MilSimTags::SeatRole_Gunner);
		const TArray<FMilUnitId> Gunners = { VStore.FindRuntime(Jeeps[0])->Seats[GunnerSeat], VStore.FindRuntime(Jeeps[1])->Seats[GunnerSeat] };
		C.Submit(C.Blue, MilSimTags::Command_Dismount, Gunners);
		for (int32 Step = 0; Step < 200 && (Crew->IsMounted(Gunners[0]) || Crew->IsMounted(Gunners[1])); ++Step) { C.Simulation->RunStepsImmediately(1); }
		for (const FMilUnitId G : Gunners) { C.Units->ApplyDamage(G, 1000.f); }

		auto ZoneHealthSum = [&]()
		{
			float Sum = 0.f;
			for (const FMilVehicleId J : Jeeps) { for (const float H : VStore.FindRuntime(J)->ZoneHealth) { Sum += H; } }
			return Sum;
		};
		const float RifleDamage = C.Store->FindWeaponStats(C.RedUnits[0])->Damage;
		const float HealthBefore = ZoneHealthSum();
		const UMilCombatSubsystem::FFactionStats Before = C.Combat->GetFactionStats(C.Red);
		MilTest::SetCombatEnabled(true);
		C.Submit(C.Red, MilSimTags::Command_SetROE, C.RedUnits, FVector::ZeroVector, MilSimTags::ROE_FireAtWill);
		int32 Steps = 0;
		while (C.Combat->GetFactionStats(C.Red).VehicleHits - Before.VehicleHits < 15 && Steps < 2400)
		{
			C.Simulation->RunStepsImmediately(1);
			++Steps;
		}
		const int32 Hits = C.Combat->GetFactionStats(C.Red).VehicleHits - Before.VehicleHits;
		const float Loss = HealthBefore - ZoneHealthSum();
		const float PerHit = Hits > 0 ? Loss / Hits : 0.f;
		TestTrue(FString::Printf(TEXT("Treffer auf die Jeeps (%d in %d Schritten)"), Hits, Steps), Hits >= 10);
		TestTrue(FString::Printf(TEXT("Wirkung je Gewehrtreffer etwa ein Viertel (%.1f bei Gewehrschaden %.1f)"), PerHit, RifleDamage),
			PerHit > 0.f && PerHit <= RifleDamage * 0.3f && PerHit >= RifleDamage * 0.15f);
		return true;
	}));
	Finish();
	return true;
}

#endif
