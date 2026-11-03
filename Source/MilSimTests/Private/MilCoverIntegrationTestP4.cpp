#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Deckung und Feuerdisziplin im PIE (P4-M7), Sandbox-Karte, direkte Schritte, KI aus:
// (1) Deckungspunkte an den Hindernissen (niedrig und hoch);
// (2) Feuerdisziplin: Eigener in der Schussbahn -> kein Schuss (gezaehlt), Bahn frei -> Schuss;
// (3) Zug an den niedrigen Mauern, unterdrueckt und mit Feindkontakt -> Soldaten beziehen verschiedene schuetzende
//     Deckungspunkte und knien; neuer Marschbefehl -> Deckung verlassen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCoverP4IntegrationTest, "MilSim.Game.Integration.CoverP4",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCoverP4IntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Sandbox geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase2_Sandbox"))))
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
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilCoverSubsystem* Cover = World->GetSubsystem<UMilCoverSubsystem>();
		const UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
		UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		FMilUnitStore& Store = UnitSys->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		TArray<FMilUnitId> BlueUnits, RedUnits;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			(Identity.Faction == Blue ? BlueUnits : RedUnits).Add(Identity.Id);
		}
		auto Submit = [&](const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& Units, const FGameplayTag& Param,
			const FVector& Target = FVector::ZeroVector, FMilUnitId TargetUnit = FMilUnitId())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.ParameterTag = Param;
			Request.TargetLocation = Target;
			Request.TargetUnit = TargetUnit;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
		};

		// (1) Deckungspunkte
		Simulation->RunStepsImmediately(2);
		int32 Low = 0, High = 0;
		for (const FMilCoverPoint& Point : Cover->GetCoverPoints())
		{
			(Point.Height == EMilCoverHeight::Low ? Low : High)++;
		}
		TestTrue(FString::Printf(TEXT("Deckungspunkte niedrig (%d) und hoch (%d)"), Low, High), Low > 10 && High > 10);

		// (2) Feuerdisziplin: alle halten das Feuer; A beschiesst R auf Befehl, B steht dazwischen
		Submit(Blue, MilSimTags::Command_SetROE, BlueUnits, MilSimTags::ROE_HoldFire);
		Submit(Red, MilSimTags::Command_SetROE, RedUnits, MilSimTags::ROE_HoldFire);
		const FMilUnitId A = BlueUnits[1], B = BlueUnits[2], R = RedUnits[0];
		Formations->SetDetached({ A, B }, true);
		Formations->SetDetached({ R }, true);
		auto Place = [&](FMilUnitId Unit, const FVector& Location)
		{
			Store.FindTransformMutable(Unit)->Location = FVector(Location.X, Location.Y, Store.FindTransform(Unit)->Location.Z);
			Store.FindPathMutable(Unit)->Reset();
		};
		Place(A, FVector(-3000.f, -5000.f, 0.f));
		Place(B, FVector(0.f, -5000.f, 0.f));
		Place(R, FVector(3000.f, -5000.f, 0.f));
		Simulation->RunStepsImmediately(1);
		const UMilCombatSubsystem::FFactionStats Before = Combat->GetFactionStats(Blue);
		Submit(Blue, MilSimTags::Command_Attack, { A }, FGameplayTag(), FVector::ZeroVector, R);
		Simulation->RunStepsImmediately(40);
		const UMilCombatSubsystem::FFactionStats Blocked = Combat->GetFactionStats(Blue);
		TestTrue(FString::Printf(TEXT("Schuss wegen Eigenem unterlassen (%d)"), Blocked.FriendlyBlocked - Before.FriendlyBlocked), Blocked.FriendlyBlocked > Before.FriendlyBlocked);
		TestEqual(TEXT("Kein Schuss abgegeben"), Blocked.ShotsFired, Before.ShotsFired);
		TestEqual(TEXT("Kein Eigentreffer"), Blocked.FriendlyHits, Before.FriendlyHits);
		Place(B, FVector(0.f, -7000.f, 0.f));
		Simulation->RunStepsImmediately(40);
		TestTrue(TEXT("Bahn frei -> Schuss"), Combat->GetFactionStats(Blue).ShotsFired > Blocked.ShotsFired);
		Formations->SetDetached({ A, B }, false);
		Formations->SetDetached({ R }, false);

		// (3) Deckung: Kampf aus (Ziele bleiben), Zug an die niedrigen Mauern (x = -15 m)
		MilTest::SetCombatEnabled(false);
		Submit(Blue, MilSimTags::Command_SetROE, BlueUnits, MilSimTags::ROE_FireAtWill);
		for (const FMilUnitId U : BlueUnits) { Store.FindCombatMutable(U)->Target = FMilUnitId(); }
		Submit(Blue, MilSimTags::Command_Move, BlueUnits, FGameplayTag(), FVector(-2200.f, 0.f, 0.f));
		Simulation->RunStepsImmediately(900);
		for (const FMilUnitId U : BlueUnits)
		{
			if (Store.CanAct(U))
			{
				Store.FindMoraleMutable(U)->Suppression = 0.5f;
				Store.FindMoraleMutable(U)->TimeSinceSuppressed = 0.f;
				Store.FindCombatMutable(U)->Target = R; // Feindkontakt, Bedrohung von Osten
			}
		}
		// 8 s statt 4 s: Seit die Verbaende am Ziel in die befohlene Blickrichtung einschwenken (S4-4),
		// stehen die Soldaten etwas anders und brauchen laenger bis in ihre Deckung.
		Simulation->RunStepsImmediately(160);
		int32 Using = 0, InCover = 0, Kneeling = 0, Protected = 0;
		TSet<int32> UsedPoints;
		for (const FMilUnitId U : BlueUnits)
		{
			const int32 Point = Cover->GetCoverPointOf(U);
			if (Point == INDEX_NONE) { continue; }
			++Using;
			UsedPoints.Add(Point);
			const FMilCoverPoint& CoverPoint = Cover->GetCoverPoints()[Point];
			// Gleiche Bedrohung wie bei der Wahl: Schwerpunkt der Gefahrenkarte (sonst das Ziel)
			FVector Threat = Store.FindTransform(R)->Location;
			if (const FMilThreatMap* Map = Cover->FindThreatMap(Blue))
			{
				Map->ThreatCenter(Store.FindTransform(U)->Location, UMilCoverSubsystem::ThreatRadius, Threat);
			}
			Protected += MilSim::Cover::Protects(CoverPoint, Threat) ? 1 : 0;
			if (Cover->IsInCover(U))
			{
				++InCover;
				Kneeling += CoverPoint.Height == EMilCoverHeight::High || Store.FindPosture(U)->Target != MilSimTags::Posture_Standing ? 1 : 0;
				TestTrue(TEXT("Steht am Deckungspunkt"), FVector::Dist2D(Store.FindTransform(U)->Location, CoverPoint.Location) < 100.0);
			}
		}
		TestTrue(FString::Printf(TEXT("Soldaten suchen Deckung (%d)"), Using), Using >= 3);
		TestEqual(TEXT("Jeder Punkt nur einmal belegt"), UsedPoints.Num(), Using);
		TestEqual(TEXT("Alle Deckungen schuetzen gegen die Bedrohung"), Protected, Using);
		TestTrue(FString::Printf(TEXT("Deckung bezogen (%d)"), InCover), InCover >= 3);
		TestEqual(TEXT("Hinter niedriger Deckung nicht stehend"), Kneeling, InCover);

		// Neuer Marschbefehl -> Deckung verlassen
		Submit(Blue, MilSimTags::Command_Move, BlueUnits, FGameplayTag(), FVector(-6000.f, 0.f, 0.f));
		Simulation->RunStepsImmediately(3);
		int32 StillUsing = 0;
		for (const FMilUnitId U : BlueUnits) { StillUsing += Cover->IsUsingCover(U) ? 1 : 0; }
		TestEqual(TEXT("Marschbefehl: Deckung verlassen"), StillUsing, 0);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
