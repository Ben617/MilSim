#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTacticSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilOrgAI.h"

#if WITH_DEV_AUTOMATION_TESTS

// Taktikkapitel im PIE (T-M2 bis T-M6), Testkarte (blauer Zug um den Ursprung, rote Gruppe 30 m oestlich), KI aus.
namespace MilTacticTest
{
	FGameplayTag Tactic(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(FString(TEXT("MilSim.Tactic.")) + Name)); }

	struct FContext
	{
		UWorld* World = nullptr;
		UMilSimulationSubsystem* Simulation = nullptr;
		UMilCommandSubsystem* Commands = nullptr;
		UMilTacticSubsystem* Tactics = nullptr;
		UMilFormationSubsystem* Formations = nullptr;
		const UMilCombatSubsystem* Combat = nullptr;
		const UMilOrderSubsystem* Orders = nullptr;
		FMilUnitStore* Store = nullptr;
		FGameplayTag Blue, Red;
		FMilOrgId Platoon, Squad;
		TArray<FMilUnitId> PlatoonUnits, SquadUnits, RedUnits;

		bool Init()
		{
			World = AutomationCommon::GetAnyGameWorld();
			UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
			if (!UnitSys || UnitSys->GetStore().Num() == 0)
			{
				return false;
			}
			Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
			Commands = World->GetSubsystem<UMilCommandSubsystem>();
			Tactics = World->GetSubsystem<UMilTacticSubsystem>();
			Formations = World->GetSubsystem<UMilFormationSubsystem>();
			Combat = World->GetSubsystem<UMilCombatSubsystem>();
			Orders = World->GetSubsystem<UMilOrderSubsystem>();
			Store = &UnitSys->GetStoreMutable();
			Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
			Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
			const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
			for (const FMilOrgId Root : Model.GetRootOrgs())
			{
				if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; }
			}
			const FGameplayTag SquadEchelon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Squad"));
			for (const FMilOrgId Child : Model.FindOrg(Platoon)->Children)
			{
				if (!Squad.IsValid() && Model.FindOrg(Child)->Echelon == SquadEchelon) { Squad = Child; }
			}
			Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
			Model.CollectUnitsRecursive(Squad, SquadUnits);
			for (const FMilUnitIdentity& Identity : Store->GetIdentities())
			{
				if (Identity.Faction == Red) { RedUnits.Add(Identity.Id); }
			}
			return true;
		}

		FMilCommandResult Submit(const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& Units, const FVector& Target = FVector::ZeroVector,
			const FGameplayTag& Param = FGameplayTag(), FMilUnitId TargetUnit = FMilUnitId())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			Request.TargetUnit = TargetUnit;
			const FMilCommandResult Result = Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
			return Result;
		}

		FVector Center(const TArray<FMilUnitId>& Units) const
		{
			TArray<FMilUnitId> Active = Units;
			Active.RemoveAll([this](FMilUnitId U) { return !Store->CanAct(U); });
			FVector C = FVector::ZeroVector;
			Store->ComputeCentroid(Active, C);
			return C;
		}

		const FMilTacticOperation* Op(FMilUnitId Unit) const { return Tactics->FindOperationOfUnit(Unit); }

		// Rote Soldaten halten viel aus (Tests pruefen Wirkung/Verhalten, nicht Verluste)
		void ToughenRed()
		{
			for (const FMilUnitId U : RedUnits)
			{
				C_SetHealth(U);
			}
		}
		void C_SetHealth(FMilUnitId U)
		{
			FMilUnitHealth* Health = Store->FindHealthMutable(U);
			Health->Health = 100000.f;
			Health->MaxHealth = 100000.f;
		}
		// Erster handlungsfaehiger roter Soldat
		int32 AliveRed() const
		{
			return RedUnits.IndexOfByPredicate([this](FMilUnitId U) { return Store->CanAct(U); });
		}

		// Rote Einheiten weit weg (ausser Sicht- und Hoerweite), optional eine an Location
		void PlaceRed(int32 KeepIndex = INDEX_NONE, const FVector& Location = FVector::ZeroVector)
		{
			Formations->SetDetached(RedUnits, true);
			for (int32 i = 0; i < RedUnits.Num(); ++i)
			{
				FMilUnitTransform* T = Store->FindTransformMutable(RedUnits[i]);
				const FVector Where = i == KeepIndex ? Location : FVector(-200000.f, 20000.f * i, 0.f);
				T->Location = FVector(Where.X, Where.Y, T->Location.Z);
				Store->FindPathMutable(RedUnits[i])->Reset();
				Store->FindMovementMutable(RedUnits[i])->Velocity = FVector::ZeroVector;
				Store->FindMovementMutable(RedUnits[i])->DesiredSpeed = 0.f;
			}
			Store->CapturePreviousTransforms();
		}

		// Ganze rote Gruppe an einen Ort (Aufklaerung richtet sich nach dem Verband)
		void PlaceRedGroup(const FVector& Location)
		{
			Formations->SetDetached(RedUnits, true);
			for (int32 i = 0; i < RedUnits.Num(); ++i)
			{
				FMilUnitTransform* T = Store->FindTransformMutable(RedUnits[i]);
				T->Location = FVector(Location.X + (i % 3) * 300.f, Location.Y + (i / 3) * 300.f, T->Location.Z);
				Store->FindPathMutable(RedUnits[i])->Reset();
				Store->FindMovementMutable(RedUnits[i])->Velocity = FVector::ZeroVector;
				Store->FindMovementMutable(RedUnits[i])->DesiredSpeed = 0.f;
			}
			Store->CapturePreviousTransforms();
		}

		int32 RunWhile(TFunction<bool()> Condition, int32 MaxSteps)
		{
			int32 Steps = 0;
			while (Condition() && Steps < MaxSteps) { Simulation->RunStepsImmediately(1); ++Steps; }
			return Steps;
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

// T-M2: Niederhalten auf einen Ort (ohne Ziel) unterdrueckt den Gegner; Unterdruecken = Feuerschlag, endet nach seiner Dauer
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticFireTest, "MilSim.Game.Integration.TacticsFire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTacticFireTest::RunTest(const FString& Parameters)
{
	using namespace MilTacticTest;
	if (!OpenMap(*this, true))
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
		C.ToughenRed();
		const int32 ShotsBefore = C.Combat->GetFactionStats(C.Blue).ShotsFired;

		// Niederhalten auf den Ort der roten Gruppe (Bodenziel)
		const FVector RedCenter = C.Center(C.RedUnits);
		TestTrue(TEXT("Niederhalten angenommen"), C.Submit(C.Blue, MilSimTags::Command_Suppress, C.SquadUnits, RedCenter).IsAccepted());
		float MaxSuppression = 0.f;
		for (int32 Step = 0; Step < 200; ++Step)
		{
			C.Simulation->RunStepsImmediately(1);
			for (const FMilUnitId U : C.RedUnits)
			{
				MaxSuppression = FMath::Max(MaxSuppression, C.Store->FindMorale(U)->Suppression);
			}
		}
		const int32 Shots = C.Combat->GetFactionStats(C.Blue).ShotsFired - ShotsBefore;
		TestTrue(FString::Printf(TEXT("Niederhalten: Gruppe schiesst trotz \"Feuer halten\" (%d Schuss)"), Shots), Shots >= 20);
		TestTrue(FString::Printf(TEXT("Niederhalten: Gegner unterdrueckt (max. %.2f)"), MaxSuppression), MaxSuppression >= 0.3f);
		TestTrue(TEXT("Niederhalten: Feuerart bleibt (dauerhaft)"), C.Store->FindCombat(C.SquadUnits[0])->FireMode == EMilFireMode::Suppress);

		// Unterdruecken auf einen roten Soldaten: Feuerschlag, endet nach NeutralizeSeconds
		FMilUnitId Target;
		for (const FMilUnitId U : C.RedUnits) { if (C.Store->CanAct(U)) { Target = U; break; } }
		if (!TestTrue(TEXT("Roter Soldat handlungsfaehig"), Target.IsValid()))
		{
			return true;
		}
		TestTrue(TEXT("Unterdruecken angenommen"), C.Submit(C.Blue, MilSimTags::Command_Neutralize, C.SquadUnits, FVector::ZeroVector, FGameplayTag(), Target).IsAccepted());
		C.Simulation->RunStepsImmediately(10);
		int32 Neutralizing = 0;
		for (const FMilUnitId U : C.SquadUnits) { Neutralizing += C.Store->FindCombat(U)->FireMode == EMilFireMode::Neutralize ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Unterdruecken: Feuerschlag laeuft (%d)"), Neutralizing), Neutralizing > 0);
		C.Simulation->RunStepsImmediately(static_cast<int32>(UMilCombatSubsystem::NeutralizeSeconds * 20.f) + 10);
		int32 StillNeutralizing = 0;
		for (const FMilUnitId U : C.SquadUnits) { StillNeutralizing += C.Store->FindCombat(U)->FireMode == EMilFireMode::Neutralize ? 1 : 0; }
		TestEqual(TEXT("Unterdruecken: nach der Dauer wieder normale Feuerdisziplin"), StillNeutralizing, 0);
		return true;
	}));
	Finish();
	return true;
}

// T-M3: ueberschlagend angreifen - immer ein Teil steht (ueberwacht), Ziel erreicht, danach gesichert
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticBoundingTest, "MilSim.Game.Integration.TacticsBounding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTacticBoundingTest::RunTest(const FString& Parameters)
{
	using namespace MilTacticTest;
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
		C.PlaceRed();
		C.Simulation->RunStepsImmediately(5);
		const FVector Target = C.Center(C.SquadUnits) + FVector(0.f, -7000.f, 0.f);
		TestTrue(TEXT("Taktik angenommen"), C.Submit(C.Blue, MilSimTags::Command_Tactic, C.SquadUnits, Target, Tactic(TEXT("BoundingAttack"))).IsAccepted());
		const FMilTacticOperation* Started = C.Op(C.SquadUnits[0]);
		if (!TestNotNull(TEXT("Taktik laeuft"), Started))
		{
			return true;
		}
		TestEqual(TEXT("Zwei Teile (Trupps)"), Started->Parts.Num(), 2);
		int32 Samples = 0, BothMoving = 0, Legs = 0, LastMoving = -1;
		bool bSecured = false;
		const int32 Steps = C.RunWhile([&]()
		{
			const FMilTacticOperation* Op = C.Op(C.SquadUnits[0]);
			if (!Op)
			{
				return false;
			}
			bSecured |= Op->Phase == 1;
			if (Op->Phase == 0 && Op->Parts.Num() == 2 && Op->SecondsInPhase > 2.f)
			{
				int32 Moving = 0;
				for (const FMilTacticPart& Part : Op->Parts)
				{
					bool bPartMoving = false;
					for (const FMilUnitId U : Part.Units) { bPartMoving |= C.Store->GetMovements()[C.Store->IndexOf(U)].Velocity.Size2D() > 50.f; }
					Moving += bPartMoving ? 1 : 0;
				}
				++Samples;
				BothMoving += Moving == 2 ? 1 : 0;
				Legs += Op->MovingPart != LastMoving ? 1 : 0;
				LastMoving = Op->MovingPart;
			}
			return true;
		}, 4000);
		TestTrue(FString::Printf(TEXT("Taktik abgeschlossen (%d Schritte)"), Steps), C.Op(C.SquadUnits[0]) == nullptr);
		TestTrue(FString::Printf(TEXT("Mehrere Spruenge im Wechsel (%d)"), Legs), Legs >= 3);
		TestTrue(FString::Printf(TEXT("Meist nur ein Teil in Bewegung (%d von %d Proben beide)"), BothMoving, Samples), Samples > 0 && BothMoving <= Samples / 4);
		TestTrue(TEXT("Ziel gesichert (Phase 2)"), bSecured);
		const float Distance = static_cast<float>(FVector::Dist2D(C.Center(C.SquadUnits), Target));
		TestTrue(FString::Printf(TEXT("Am Ziel (%.0f cm)"), Distance), Distance < 2500.f);
		return true;
	}));
	Finish();
	return true;
}

// T-M4: Angriff des Zuges auf die rote Gruppe - Kontakt -> Feuer und Bewegung -> Einbruch -> Ziel sichern
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticAttackTest, "MilSim.Game.Integration.TacticsAttack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTacticAttackTest::RunTest(const FString& Parameters)
{
	using namespace MilTacticTest;
	if (!OpenMap(*this, true))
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
		C.Simulation->RunStepsImmediately(200); // Aufklaerung: rote Gruppe als Kontakt
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_FireAtWill);
		const FVector Target = C.Center(C.RedUnits);
		TestTrue(TEXT("Angriff angenommen"), C.Submit(C.Blue, MilSimTags::Command_Tactic, C.PlatoonUnits, Target, Tactic(TEXT("Attack"))).IsAccepted());
		TSet<int32> Phases;
		const int32 Steps = C.RunWhile([&]()
		{
			const FMilTacticOperation* Op = C.Op(C.PlatoonUnits[0]);
			if (Op)
			{
				Phases.Add(Op->Phase);
			}
			return Op != nullptr;
		}, 6000);
		TestTrue(FString::Printf(TEXT("Angriff abgeschlossen (%d Schritte)"), Steps), C.Op(C.PlatoonUnits[0]) == nullptr);
		TestTrue(TEXT("Feuer und Bewegung (Kontakt in 300 m)"), Phases.Contains(1));
		TestTrue(TEXT("Einbruch"), Phases.Contains(2));
		TestTrue(TEXT("Ziel sichern"), Phases.Contains(3));
		const float Distance = static_cast<float>(FVector::Dist2D(C.Center(C.PlatoonUnits), Target));
		TestTrue(FString::Printf(TEXT("Zug am Ziel (%.0f cm)"), Distance), Distance < 4000.f);
		int32 RedActive = 0;
		for (const FMilUnitId U : C.RedUnits) { RedActive += C.Store->CanAct(U) ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Gegner niedergekaempft (%d von %d handlungsfaehig)"), RedActive, C.RedUnits.Num()), RedActive < C.RedUnits.Num());
		return true;
	}));
	Finish();
	return true;
}

// T-M5: ueberschlagend ausweichen und Ausweichen - Ausweichstellung erreicht und bezogen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticWithdrawTest, "MilSim.Game.Integration.TacticsWithdraw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTacticWithdrawTest::RunTest(const FString& Parameters)
{
	using namespace MilTacticTest;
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
		C.Simulation->RunStepsImmediately(40); // rote Gruppe als Kontakt (Ueberwachen haelt nieder; Kampf aus)
		const FVector Target = C.Center(C.SquadUnits) + FVector(-6000.f, 0.f, 0.f);
		TestTrue(TEXT("Ueberschlagend ausweichen angenommen"), C.Submit(C.Blue, MilSimTags::Command_Tactic, C.SquadUnits, Target, Tactic(TEXT("BoundingWithdraw"))).IsAccepted());
		bool bSuppressing = false;
		C.RunWhile([&]()
		{
			const FMilTacticOperation* Op = C.Op(C.SquadUnits[0]);
			if (Op && Op->Phase == 0)
			{
				bSuppressing |= Op->Role.Contains(TEXT("nieder"));
			}
			return Op != nullptr;
		}, 4000);
		TestTrue(TEXT("Ueberschlagend ausweichen abgeschlossen"), C.Op(C.SquadUnits[0]) == nullptr);
		TestTrue(TEXT("Ueberwachender Teil haelt den bekannten Gegner nieder"), bSuppressing);
		float Distance = static_cast<float>(FVector::Dist2D(C.Center(C.SquadUnits), Target));
		TestTrue(FString::Printf(TEXT("Ausweichstellung erreicht (%.0f cm)"), Distance), Distance < 2500.f);
		int32 Defending = 0;
		for (const FMilUnitId U : C.SquadUnits) { Defending += C.Store->FindOrderState(U)->CommandType == MilSimTags::Command_Defend ? 1 : 0; }
		TestTrue(TEXT("Ausweichstellung bezogen (Verteidigen)"), Defending == C.SquadUnits.Num());

		// Einfaches Ausweichen des ganzen Zuges
		const FVector Target2 = C.Center(C.PlatoonUnits) + FVector(-3000.f, 4000.f, 0.f);
		TestTrue(TEXT("Ausweichen angenommen"), C.Submit(C.Blue, MilSimTags::Command_Tactic, C.PlatoonUnits, Target2, Tactic(TEXT("Withdraw"))).IsAccepted());
		C.RunWhile([&]() { return C.Op(C.PlatoonUnits[0]) != nullptr; }, 4000);
		Distance = static_cast<float>(FVector::Dist2D(C.Center(C.PlatoonUnits), Target2));
		TestTrue(FString::Printf(TEXT("Ausweichen: Zug in der Ausweichstellung (%.0f cm)"), Distance), C.Op(C.PlatoonUnits[0]) == nullptr && Distance < 4000.f);
		return true;
	}));
	Finish();
	return true;
}

// T-M6: Verteidigen (Abschnitte, Feuer erst ab Feuereroeffnungsentfernung) und Verzoegern (Stellungswechsel bei Annaeherung)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticDefendDelayTest, "MilSim.Game.Integration.TacticsDefendDelay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTacticDefendDelayTest::RunTest(const FString& Parameters)
{
	using namespace MilTacticTest;
	if (!OpenMap(*this, true))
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
		C.ToughenRed();
		C.PlaceRed();
		C.Simulation->RunStepsImmediately(220); // Erinnerung an die Ausgangslage (rote Gruppe 30 m) laeuft ab
		const FVector Start = C.Center(C.PlatoonUnits);

		// Verteidigen: drei Abschnitte nebeneinander, Feuer halten, bis der Gegner nah ist
		const FVector Position = Start + FVector(1500.f, 0.f, 0.f);
		TestTrue(TEXT("Verteidigen angenommen"), C.Submit(C.Blue, MilSimTags::Command_Tactic, C.PlatoonUnits, Position, Tactic(TEXT("Defend"))).IsAccepted());
		C.Simulation->RunStepsImmediately(500);
		const FMilTacticOperation* Op = C.Op(C.PlatoonUnits[0]);
		if (!TestNotNull(TEXT("Verteidigen laeuft (dauerhaft)"), Op))
		{
			return true;
		}
		TestEqual(TEXT("Drei Abschnitte (Gruppen)"), Op->Parts.Num(), 3);
		float MinGap = TNumericLimits<float>::Max();
		for (int32 a = 0; a < Op->Parts.Num(); ++a)
		{
			for (int32 b = a + 1; b < Op->Parts.Num(); ++b)
			{
				MinGap = FMath::Min(MinGap, static_cast<float>(FVector::Dist2D(C.Center(Op->Parts[a].Units), C.Center(Op->Parts[b].Units))));
			}
		}
		TestTrue(FString::Printf(TEXT("Abschnitte getrennt (min. %.0f cm)"), MinGap), MinGap > 1500.f);
		auto CountROE = [&C](const FGameplayTag& ROE, int32& OutActive)
		{
			int32 Count = 0;
			OutActive = 0;
			for (const FMilUnitId U : C.PlatoonUnits)
			{
				if (C.Store->CanAct(U))
				{
					++OutActive;
					Count += C.Store->FindCombat(U)->ROE == ROE ? 1 : 0;
				}
			}
			return Count;
		};
		int32 Active = 0;
		const int32 Holding = CountROE(MilSimTags::ROE_HoldFire, Active);
		TestEqual(TEXT("Ohne Gegner in Reichweite: Feuer halten"), Holding, Active);
		TestTrue(TEXT("Feuer noch nicht eroeffnet"), !Op->bFireOpened);
		// Gegner 200 m vor der Stellung (sichtbar, stehend)
		C.PlaceRedGroup(Position + FVector(20000.f, 0.f, 0.f));
		const int32 OpenSteps = C.RunWhile([&]() { const FMilTacticOperation* D = C.Op(C.PlatoonUnits[0]); return D && !D->bFireOpened; }, 400);
		C.Simulation->RunStepsImmediately(5);
		const int32 Firing = CountROE(MilSimTags::ROE_FireAtWill, Active);
		TestTrue(FString::Printf(TEXT("Gegner in 200 m: Feuer frei (%d von %d nach %d Schritten)"), Firing, Active, OpenSteps), Firing == Active && OpenSteps < 400);

		// Verzoegern (Gruppe): Stellung halten, bei Annaeherung auf die naechste Stellung ausweichen
		C.PlaceRed();
		C.Simulation->RunStepsImmediately(220); // Erinnerung an den Kontakt laeuft ab
		const FVector SquadStart = C.Center(C.SquadUnits);
		const FVector Final = SquadStart + FVector(-9000.f, 0.f, 0.f);
		TestTrue(TEXT("Verzoegern angenommen"), C.Submit(C.Blue, MilSimTags::Command_Tactic, C.SquadUnits, Final, Tactic(TEXT("Delay"))).IsAccepted());
		C.Simulation->RunStepsImmediately(200);
		const FMilTacticOperation* Delay = C.Op(C.SquadUnits[0]);
		if (!TestNotNull(TEXT("Verzoegern laeuft"), Delay))
		{
			return true;
		}
		TestTrue(FString::Printf(TEXT("Haelt die erste Stellung (%d von %d)"), Delay->DelayIndex + 1, Delay->DelayPositions.Num()),
			Delay->DelayIndex == 0 && !Delay->bDelayMoving && Delay->DelayPositions.Num() >= 2);
		C.PlaceRedGroup(SquadStart + FVector(15000.f, 0.f, 0.f)); // Gegner 150 m vor der Gruppe
		const int32 Steps = C.RunWhile([&]()
		{
			const FMilTacticOperation* D = C.Op(C.SquadUnits[0]);
			return D && D->DelayIndex == 0;
		}, 300);
		TestTrue(FString::Printf(TEXT("Gegner naeher als 200 m -> Ausweichen auf die naechste Stellung (%d Schritte)"), Steps), Steps < 300);
		C.PlaceRed(); // Gegner bleibt zurueck
		C.RunWhile([&]() { return C.Op(C.SquadUnits[0]) != nullptr; }, 3000);
		const float Distance = static_cast<float>(FVector::Dist2D(C.Center(C.SquadUnits), Final));
		if (C.Op(C.SquadUnits[0]) != nullptr)
		{
			for (const FMilUnitId U : C.SquadUnits)
			{
				const FMilUnitFormationSlot* Slot = C.Store->FindFormationSlot(U);
				AddInfo(FString::Printf(TEXT("Diagnose %s@%s state=%s anker=%s vel=%.0f"), *U.ToString(), *C.Store->FindTransform(U)->Location.ToCompactString(),
					*C.Store->FindOrderState(U)->State.ToString(), Slot ? *Slot->Anchor.ToString() : TEXT("-"), C.Store->FindMovementMutable(U)->Velocity.Size2D()));
			}
		}
		TestTrue(FString::Printf(TEXT("Letzte Stellung bezogen, Verzoegern beendet (%.0f cm)"), Distance), C.Op(C.SquadUnits[0]) == nullptr && Distance < 2500.f);
		return true;
	}));
	Finish();
	return true;
}

// T-M7: Beobachten - meldet Gegner, ohne zu schiessen; wird der Beobachter beschossen, erwidert er das Feuer
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticObserveTest, "MilSim.Game.Integration.TacticsObserve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTacticObserveTest::RunTest(const FString& Parameters)
{
	using namespace MilTacticTest;
	if (!OpenMap(*this, true))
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
		C.ToughenRed();
		C.PlaceRed();
		C.Simulation->RunStepsImmediately(220);
		const FVector Post = C.Center(C.SquadUnits) + FVector(-1500.f, 0.f, 0.f);
		TestTrue(TEXT("Beobachten angenommen"), C.Submit(C.Blue, MilSimTags::Command_Tactic, C.SquadUnits, Post, Tactic(TEXT("Observe"))).IsAccepted());
		C.RunWhile([&]() { const FMilTacticOperation* Op = C.Op(C.SquadUnits[0]); return Op && Op->Phase == 0; }, 1500);
		C.Simulation->RunStepsImmediately(60);
		C.SquadUnits.RemoveAll([&C](FMilUnitId U) { return !C.Store->CanAct(U); });
		int32 Prone = 0;
		for (const FMilUnitId U : C.SquadUnits) { Prone += C.Store->FindPosture(U)->Target == MilSimTags::Posture_Prone ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Beobachter liegen (%d von %d)"), Prone, C.SquadUnits.Num()), Prone == C.SquadUnits.Num());
		// Gegnergruppe 300 m vor der Beobachtungsstelle (Sichtweite 400 m)
		C.PlaceRedGroup(Post + FVector(30000.f, 0.f, 0.f));
		const int32 ShotsBefore = C.Combat->GetFactionStats(C.Blue).ShotsFired;
		C.Simulation->RunStepsImmediately(300);
		const FMilTacticOperation* Op = C.Op(C.SquadUnits[0]);
		if (!TestNotNull(TEXT("Beobachten laeuft (dauerhaft)"), Op))
		{
			return true;
		}
		TestTrue(FString::Printf(TEXT("Kontakte gemeldet (%d)"), Op->Reported.Num()), Op->Reported.Num() > 0);
		TestFalse(TEXT("Nicht entdeckt: Feuer halten"), Op->bFireOpened);
		int32 Holding = 0;
		for (const FMilUnitId U : C.SquadUnits) { Holding += C.Store->FindCombat(U)->ROE == MilSimTags::ROE_HoldFire ? 1 : 0; }
		TestEqual(TEXT("Feuer halten"), Holding, C.SquadUnits.Num());
		// Beschuss (Unterdrueckung eines Beobachters) -> Feuer erwidern
		C.Store->FindMoraleMutable(C.SquadUnits[0])->Suppression = 0.5f;
		C.Simulation->RunStepsImmediately(20);
		Op = C.Op(C.SquadUnits[0]);
		TestTrue(TEXT("Entdeckt: Feuer erwidert"), Op && Op->bFireOpened);
		int32 Firing = 0;
		for (const FMilUnitId U : C.SquadUnits) { Firing += C.Store->FindCombat(U)->ROE == MilSimTags::ROE_FireAtWill ? 1 : 0; }
		TestEqual(TEXT("Feuer frei"), Firing, C.SquadUnits.Num());
		TestEqual(TEXT("Vor der Entdeckung kein Schuss der Beobachter"), C.Combat->GetFactionStats(C.Blue).ShotsFired >= ShotsBefore ? 0 : 1, 0);
		return true;
	}));
	Finish();
	return true;
}

// T-M8: KI mit Taktiken - ueberlegen greift Rot ueberschlagend an und weicht nach 50 % Verlusten ueberschlagend aus;
// gegen den ganzen blauen Zug (unterlegen) verteidigt Rot
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticAIIntegrationTest, "MilSim.Game.Integration.TacticsAI",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTacticAIIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilTacticTest;
	// Kampf aus: Kontakt der roten Soldaten direkt setzen (Ziel = naechster blauer Soldat in der Naehe)
	auto SeenRedTactic = [](FContext& C, const TCHAR* Name, int32 MaxSteps)
	{
		bool bSeen = false;
		C.RunWhile([&]()
		{
			for (const FMilUnitId R : C.RedUnits)
			{
				if (!C.Store->CanAct(R)) { continue; }
				FMilUnitId Best;
				double BestDist = 1e12;
				for (const FMilUnitId B : C.PlatoonUnits)
				{
					const double D = FVector::DistSquared2D(C.Store->FindTransform(B)->Location, C.Store->FindTransform(R)->Location);
					if (C.Store->CanAct(B) && D < BestDist && D < FMath::Square(30000.0)) { BestDist = D; Best = B; }
				}
				C.Store->FindCombatMutable(R)->Target = Best;
			}
			for (const FMilUnitId U : C.RedUnits)
			{
				const FMilTacticOperation* Op = C.Op(U);
				bSeen |= Op && Op->Definition->TacticTag == Tactic(Name);
			}
			return !bSeen;
		}, MaxSteps);
		return bSeen;
	};
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, SeenRedTactic]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		// (1) Ueberlegen: nur 3 blaue Soldaten in der Naehe (Feuer halten) -> Rot greift ueberschlagend an
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Formations->SetDetached(C.PlatoonUnits, true);
		for (int32 i = 3; i < C.PlatoonUnits.Num(); ++i)
		{
			FMilUnitTransform* T = C.Store->FindTransformMutable(C.PlatoonUnits[i]);
			T->Location = FVector(-200000.f, 20000.f * i, T->Location.Z);
			C.Store->FindPathMutable(C.PlatoonUnits[i])->Reset();
		}
		C.Store->CapturePreviousTransforms();
		C.Simulation->RunStepsImmediately(220); // Aufklaerung (Kontakte), alte Kontakte veralten
		MilTest::SetAIEnabled(true);
		TestTrue(TEXT("Rot (ueberlegen) greift ueberschlagend an"), SeenRedTactic(C, TEXT("BoundingAttack"), 1200));
		// (2) 5 von 9 roten Soldaten fallen aus -> ueberschlagend ausweichen
		int32 Killed = 0;
		UMilUnitSubsystem* Units = C.World->GetSubsystem<UMilUnitSubsystem>();
		for (const FMilUnitId U : C.RedUnits)
		{
			if (Killed < 5 && C.Store->CanAct(U))
			{
				Units->ApplyDamage(U, 100000.f);
				++Killed;
			}
		}
		TestTrue(TEXT("Rot weicht nach Verlusten ueberschlagend aus"), SeenRedTactic(C, TEXT("BoundingWithdraw"), 1200));
		return true;
	}));
	Finish();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticAIDefendTest, "MilSim.Game.Integration.TacticsAIDefend",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTacticAIDefendTest::RunTest(const FString& Parameters)
{
	using namespace MilTacticTest;
	auto SeenRedTactic = [](FContext& C, const TCHAR* Name, int32 MaxSteps)
	{
		bool bSeen = false;
		C.RunWhile([&]()
		{
			for (const FMilUnitId R : C.RedUnits)
			{
				if (!C.Store->CanAct(R)) { continue; }
				FMilUnitId Best;
				double BestDist = 1e12;
				for (const FMilUnitId B : C.PlatoonUnits)
				{
					const double D = FVector::DistSquared2D(C.Store->FindTransform(B)->Location, C.Store->FindTransform(R)->Location);
					if (C.Store->CanAct(B) && D < BestDist && D < FMath::Square(30000.0)) { BestDist = D; Best = B; }
				}
				C.Store->FindCombatMutable(R)->Target = Best;
			}
			for (const FMilUnitId U : C.RedUnits)
			{
				const FMilTacticOperation* Op = C.Op(U);
				bSeen |= Op && Op->Definition->TacticTag == Tactic(Name);
			}
			return !bSeen;
		}, MaxSteps);
		return bSeen;
	};
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, SeenRedTactic]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		// (3) Unterlegen: Rot sieht den ganzen blauen Zug (28, Feuer halten) -> verzoegern (KA-M7, seit 2026-11-15 mit
		// DelayTactic in DA_OrgAI_Default: ueberlegener Gegner und Raum im Ruecken) bzw. verteidigen
		C.Submit(C.Blue, MilSimTags::Command_SetROE, C.PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		C.Simulation->RunStepsImmediately(220); // Aufklaerung: Rot meldet den ganzen Zug
		MilTest::SetAIEnabled(true);
		TestTrue(TEXT("Rot (unterlegen) verzoegert bzw. verteidigt"), SeenRedTactic(C, TEXT("Delay"), 1200) || SeenRedTactic(C, TEXT("Defend"), 600));
		return true;
	}));
	Finish();
	return true;
}

#endif
