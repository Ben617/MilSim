#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilExperienceSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilMoraleSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTacticSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel Nahkampf und Erfahrung im PIE (N-M1 bis N-M7), Testkarte (blauer Zug um den Ursprung, rote Gruppe 30 m oestlich).
namespace MilCloseCombatTest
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
			for (const FMilOrgId Root : Model.GetRootOrgs())
			{
				if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; }
			}
			const FGameplayTag SquadEchelon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Squad"));
			for (const FMilOrgId Child : Model.FindOrg(Platoon)->Children)
			{
				if (Model.FindOrg(Child)->Echelon == SquadEchelon) { Squads.Add(Child); }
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
			Orgs->GetModel().CollectUnitsRecursive(Squads[Index], Result);
			Result.RemoveAll([this](FMilUnitId U) { return !Store->CanAct(U); });
			return Result;
		}

		FMilCommandResult Submit(const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FVector& Target = FVector::ZeroVector,
			const FGameplayTag& Param = FGameplayTag(), FMilUnitId TargetUnit = FMilUnitId())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			Request.TargetUnit = TargetUnit;
			const FMilCommandResult Result = Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
			return Result;
		}

		// Einheiten an einen Ort versetzen (aus der Formation geloest), nebeneinander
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
	};

	bool OpenMap(FAutomationTestBase& Test, bool bCombat)
	{
		MilTest::SetCombatEnabled(bCombat);
		MilTest::SetAIEnabled(false);
		return Test.TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test")));
	}

	void Finish()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	}
}

// N-M1/N-M2/N-M3: Startstufe Regulaer; Elite trifft deutlich besser als Rekruten; Gefecht ueberstanden -> Erfahrung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilExperienceIntegrationTest, "MilSim.Game.Integration.Experience",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilExperienceIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCloseCombatTest;
	if (!OpenMap(*this, false))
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
		TestEqual(TEXT("Startstufe Regulaer"), C.Units->GetExperienceName(C.PlatoonUnits[0]), FString(TEXT("Regulär")));
		// Zweite rote Gruppe erzeugen; Gruppe 0 (Elite) gegen Rot 1, Gruppe 1 (Rekruten) gegen Rot 2, je 150 m, 300 m auseinander
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		const FMilOrgId Red2 = C.Orgs->SpawnFromTemplate(*Template, C.Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(0.f, 9000.f, 0.f)), 250.f);
		C.Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Red2Units;
		C.Orgs->GetModel().CollectUnitsRecursive(Red2, Red2Units);
		TArray<FMilUnitId> Red1Units = C.RedUnits;
		TArray<FMilUnitId> Elite = C.SquadUnits(0), Recruits = C.SquadUnits(1);
		for (const FMilUnitId U : Elite) { C.Units->SetExperienceLevel(U, 4); }
		for (const FMilUnitId U : Recruits) { C.Units->SetExperienceLevel(U, 0); }
		TestEqual(TEXT("Elite gesetzt"), C.Units->GetExperienceName(Elite[0]), FString(TEXT("Elite")));
		TArray<FMilUnitId> Others = C.PlatoonUnits;
		Others.RemoveAll([&](FMilUnitId U) { return Elite.Contains(U) || Recruits.Contains(U); });
		C.Place(Others, FVector(-150000.f, 0.f, 0.f));
		C.Place(Elite, FVector(-3000.f, -9000.f, 0.f));
		C.Place(Recruits, FVector(-3000.f, 9000.f, 0.f));
		C.Place(Red1Units, FVector(12000.f, -9000.f, 0.f));
		C.Place(Red2Units, FVector(12000.f, 9000.f, 0.f));
		TArray<FMilUnitId> AllRed = Red1Units;
		AllRed.Append(Red2Units);
		for (const FMilUnitId U : AllRed)
		{
			C.Store->FindHealthMutable(U)->Health = 100000.f;
			C.Store->FindHealthMutable(U)->MaxHealth = 100000.f;
		}
		C.Submit(C.Red, MilSimTags::Command_SetROE, AllRed, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Submit(C.Blue, MilSimTags::Command_SetPosture, Elite, FVector::ZeroVector, MilSimTags::Posture_Kneeling);
		C.Submit(C.Blue, MilSimTags::Command_SetPosture, Recruits, FVector::ZeroVector, MilSimTags::Posture_Kneeling);
		const float Red1Before = C.TotalHealth(Red1Units), Red2Before = C.TotalHealth(Red2Units);
		MilTest::SetCombatEnabled(true);
		C.Simulation->RunStepsImmediately(600);
		const float EliteDamage = Red1Before - C.TotalHealth(Red1Units);
		const float RecruitDamage = Red2Before - C.TotalHealth(Red2Units);
		TestTrue(FString::Printf(TEXT("Elite wirkt deutlich staerker als Rekruten (%.0f : %.0f Schaden)"), EliteDamage, RecruitDamage),
			EliteDamage > 0.f && EliteDamage > RecruitDamage * 1.3f);

		// Gefecht ueberstanden: Rote entfernen, Kontakt endet -> Erfahrung fuer die Ueberlebenden
		const float PointsBefore = C.Store->FindExperience(Recruits[0])->Points;
		const UMilExperienceSubsystem* ExperienceSys = C.World->GetSubsystem<UMilExperienceSubsystem>();
		const int32 EngagementsBefore = ExperienceSys->NumEngagementsCompleted();
		C.Place(AllRed, FVector(-300000.f, 0.f, 0.f));
		C.Simulation->RunStepsImmediately(500);
		TestTrue(FString::Printf(TEXT("Gefecht ueberstanden (%d -> %d)"), EngagementsBefore, ExperienceSys->NumEngagementsCompleted()),
			ExperienceSys->NumEngagementsCompleted() > EngagementsBefore);
		const float PointsAfter = C.Store->FindExperience(Recruits[0])->Points;
		TestTrue(FString::Printf(TEXT("Erfahrung gewonnen (%.1f -> %.1f Punkte)"), PointsBefore, PointsAfter), PointsAfter >= PointsBefore + 8.f);
		// Aufstieg ab der Schwelle (Regulaer 10 Punkte)
		C.Units->AddExperience(Recruits[0], FMath::Max(0.f, 10.f - PointsAfter));
		TestTrue(FString::Printf(TEXT("Rekrut steigt ab 10 Punkten auf (%s)"), *C.Units->GetExperienceName(Recruits[0])), C.Store->FindExperience(Recruits[0])->Level >= 1);
		return true;
	}));
	Finish();
	return true;
}

// N-M4: Handgranaten - Wurf auf eine Gruppe wirkt, Bestand sinkt; kein Wurf mit Eigenen im Splitterradius
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGrenadeIntegrationTest, "MilSim.Game.Integration.Grenades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGrenadeIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCloseCombatTest;
	if (!OpenMap(*this, false))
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
		TArray<FMilUnitId> Squad = C.SquadUnits(0);
		TArray<FMilUnitId> Others = C.PlatoonUnits;
		Others.RemoveAll([&](FMilUnitId U) { return Squad.Contains(U); });
		C.Place(Others, FVector(-150000.f, 0.f, 0.f));
		C.Place(Squad, FVector(0.f, 0.f, 0.f));
		C.Place(C.RedUnits, FVector(2200.f, 0.f, 0.f), 250.f);
		C.Simulation->RunStepsImmediately(5);
		MilTest::SetCombatEnabled(true);
		C.Submit(C.Red, MilSimTags::Command_SetROE, C.RedUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		const float RedBefore = C.TotalHealth(C.RedUnits), BlueBefore = C.TotalHealth(Squad);
		FVector RedCenter = FVector::ZeroVector;
		C.Store->ComputeCentroid(C.RedUnits, RedCenter);
		const int32 ThrownBefore = C.Combat->GetFactionStats(C.Blue).GrenadesThrown;
		TestTrue(TEXT("Handgranate angenommen"), C.Submit(C.Blue, MilSimTags::Command_Grenade, Squad, RedCenter).IsAccepted());
		C.Simulation->RunStepsImmediately(60);
		TestEqual(TEXT("Zwei Wuerfe"), C.Combat->GetFactionStats(C.Blue).GrenadesThrown - ThrownBefore, 2);
		int32 Grenades = 0;
		for (const FMilUnitId U : Squad) { Grenades += C.Store->FindCombat(U)->Grenades; }
		TestEqual(TEXT("Bestand gesunken (2 je Soldat, 2 geworfen)"), Grenades, Squad.Num() * 2 - 2);
		TestTrue(FString::Printf(TEXT("Wirkung beim Gegner (%.0f -> %.0f)"), RedBefore, C.TotalHealth(C.RedUnits)), C.TotalHealth(C.RedUnits) < RedBefore);
		TestEqual(TEXT("Eigene unverletzt"), C.TotalHealth(Squad), BlueBefore);
		// Ziel mitten in der eigenen Gruppe: kein Wurf
		FVector OwnCenter = FVector::ZeroVector;
		C.Store->ComputeCentroid(Squad, OwnCenter);
		const int32 Before = C.Combat->GetFactionStats(C.Blue).GrenadesThrown;
		C.Simulation->RunStepsImmediately(100); // Wurfpause ablaufen lassen
		C.Submit(C.Blue, MilSimTags::Command_Grenade, Squad, OwnCenter + FVector(400.f, 0.f, 0.f));
		C.Simulation->RunStepsImmediately(5);
		TestEqual(TEXT("Kein Wurf mit Eigenen im Splitterradius"), C.Combat->GetFactionStats(C.Blue).GrenadesThrown, Before);
		return true;
	}));
	Finish();
	return true;
}

// N-M5/N-M6: Nahkampf - Veteranen gegen unterdrueckte Rekruten gewinnen ueberwiegend; gebrochene Gegner ergeben sich;
// ein gebrochener Soldat ohne Ausweg ergibt sich
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCloseCombatIntegrationTest, "MilSim.Game.Integration.CloseCombat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCloseCombatIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCloseCombatTest;
	if (!OpenMap(*this, false))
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
		C.Submit(C.Red, MilSimTags::Command_SetROE, C.RedUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		// 6 Paare: blauer Veteran 10 m vor einem roten Rekruten (niedergehalten, liegend); 3 rote davon gebrochen
		const int32 Pairs = FMath::Min(6, C.RedUnits.Num());
		TArray<FMilUnitId> Attackers;
		for (int32 k = 0; k < Pairs; ++k)
		{
			const FMilUnitId B = C.PlatoonUnits[k], R = C.RedUnits[k];
			Attackers.Add(B);
			C.Place({ B }, FVector(-1000.f, k * 2000.f, 0.f));
			C.Place({ R }, FVector(0.f, k * 2000.f, 0.f));
			C.Units->SetExperienceLevel(B, 3);
			C.Units->SetExperienceLevel(R, 0);
			FMilUnitMorale* Morale = C.Store->FindMoraleMutable(R);
			Morale->Suppression = 0.8f;
			Morale->bBroken = k < 3;
			Morale->Morale = k < 3 ? 0.1f : 0.8f;
			FMilUnitPosture* Posture = C.Store->FindPostureMutable(R);
			Posture->Current = Posture->Target = MilSimTags::Posture_Prone;
		}
		TArray<FMilUnitId> Rest = C.PlatoonUnits;
		Rest.RemoveAll([&](FMilUnitId U) { return Attackers.Contains(U); });
		C.Place(Rest, FVector(-150000.f, 0.f, 0.f));
		TArray<FMilUnitId> RestRed = C.RedUnits;
		RestRed.RemoveAt(0, Pairs);
		C.Place(RestRed, FVector(150000.f, 0.f, 0.f));
		C.Simulation->RunStepsImmediately(2);
		MilTest::SetCombatEnabled(true);
		const int32 CombatsBefore = C.Combat->GetFactionStats(C.Blue).CloseCombats;
		for (int32 k = 0; k < Pairs; ++k)
		{
			C.Submit(C.Blue, MilSimTags::Command_CloseCombat, { Attackers[k] }, FVector::ZeroVector, FGameplayTag(), C.RedUnits[k]);
		}
		C.Simulation->RunStepsImmediately(100);
		const UMilCombatSubsystem::FFactionStats Stats = C.Combat->GetFactionStats(C.Blue);
		TestEqual(TEXT("Alle Nahkaempfe aufgeloest"), Stats.CloseCombats - CombatsBefore, Pairs);
		TestTrue(FString::Printf(TEXT("Veteranen gewinnen ueberwiegend (%d von %d)"), Stats.CloseCombatWins, Pairs), Stats.CloseCombatWins >= Pairs - 2);
		int32 Captured = 0;
		for (int32 k = 0; k < 3; ++k) { Captured += C.Store->FindHealth(C.RedUnits[k])->Condition == MilSimTags::Condition_Captured ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Gebrochene ergeben sich (%d)"), Captured), Captured >= 1 && Stats.Surrenders >= Captured);
		for (int32 k = 0; k < 3; ++k)
		{
			if (C.Store->FindHealth(C.RedUnits[k])->Condition == MilSimTags::Condition_Captured)
			{
				TestFalse(TEXT("Gefangener ist nicht handlungsfaehig"), C.Store->CanAct(C.RedUnits[k]));
				break;
			}
		}

		// Ohne Ausweg: gebrochener roter Soldat, zwei Blaue in 10 m, keine Kameraden -> ergibt sich
		if (RestRed.Num() >= 1 && Rest.Num() >= 2)
		{
			const FMilUnitId Lonely = RestRed[0];
			C.Place({ Lonely }, FVector(30000.f, 30000.f, 0.f));
			C.Place({ Rest[0], Rest[1] }, FVector(29000.f, 30000.f, 0.f));
			RestRed.RemoveAt(0);
			C.Place(RestRed, FVector(150000.f, 50000.f, 0.f));
			FMilUnitMorale* Morale = C.Store->FindMoraleMutable(Lonely);
			Morale->bBroken = true;
			Morale->Morale = 0.05f;
			C.Simulation->RunStepsImmediately(60);
			TestTrue(TEXT("Gebrochen ohne Ausweg: ergibt sich"), C.Store->FindHealth(Lonely)->Condition == MilSimTags::Condition_Captured);
		}
		return true;
	}));
	Finish();
	return true;
}

// N-M7: Einbruch - der Zug greift die rote Gruppe an; im Einbruch Handgranaten bzw. Nahkampf
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCloseAssaultIntegrationTest, "MilSim.Game.Integration.CloseAssault",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCloseAssaultIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilCloseCombatTest;
	if (!OpenMap(*this, false))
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
		// Rot liegt 60 m vor dem Zug in Stellung (zaeh, Feuer halten); Blau kennt den Gegner
		C.Place(C.RedUnits, FVector(6000.f, -300.f, 0.f), 250.f);
		for (const FMilUnitId U : C.RedUnits)
		{
			C.Store->FindHealthMutable(U)->Health = 100000.f; // Test zaehlt Wuerfe/Nahkaempfe, nicht Verluste durch Feuer
			C.Store->FindHealthMutable(U)->MaxHealth = 100000.f;
			FMilUnitPosture* Posture = C.Store->FindPostureMutable(U);
			Posture->Current = Posture->Target = MilSimTags::Posture_Prone;
		}
		C.Submit(C.Red, MilSimTags::Command_SetROE, C.RedUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		MilTest::SetCombatEnabled(true);
		C.Simulation->RunStepsImmediately(220);
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_FireAtWill);
		FVector Target = FVector::ZeroVector;
		C.Store->ComputeCentroid(C.RedUnits, Target);
		const UMilCombatSubsystem::FFactionStats Before = C.Combat->GetFactionStats(C.Blue);
		const FGameplayTag Attack = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Tactic.Attack"));
		TestTrue(TEXT("Angriff angenommen"), C.Submit(C.Blue, MilSimTags::Command_Tactic, C.PlatoonUnits, Target, Attack).IsAccepted());
		const UMilTacticSubsystem* Tactics = C.World->GetSubsystem<UMilTacticSubsystem>();
		bool bEntry = false;
		int32 Steps = 0;
		while (Steps < 3000)
		{
			const FMilTacticOperation* Op = Tactics->FindOperationOfUnit(C.PlatoonUnits[0]);
			if (!Op)
			{
				break;
			}
			bEntry |= Op->Phase == 2;
			C.Simulation->RunStepsImmediately(1);
			++Steps;
		}
		const UMilCombatSubsystem::FFactionStats After = C.Combat->GetFactionStats(C.Blue);
		TestTrue(TEXT("Einbruch erreicht"), bEntry);
		const int32 Grenades = After.GrenadesThrown - Before.GrenadesThrown;
		const int32 CloseCombats = After.CloseCombats - Before.CloseCombats;
		TestTrue(FString::Printf(TEXT("Einbruch mit Handgranaten bzw. Nahkampf (%d Wuerfe, %d Nahkaempfe)"), Grenades, CloseCombats), Grenades + CloseCombats > 0);
		// Abschluss des Angriffs prueft MilSim.Game.Integration.TacticsAttack (hier sind die Roten fast unverwundbar)
		AddInfo(FString::Printf(TEXT("Angriff nach %d Schritten %s"), Steps, Tactics->FindOperationOfUnit(C.PlatoonUnits[0]) ? TEXT("noch aktiv") : TEXT("abgeschlossen")));
		return true;
	}));
	Finish();
	return true;
}

#endif
