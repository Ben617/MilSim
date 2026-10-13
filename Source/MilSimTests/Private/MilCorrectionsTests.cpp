#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilFormationTrail.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel Korrekturen K-M1: Spur des Ankers und Plaetze in Spur-Koordinaten (Nachfolgerprinzip)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationTrailTest, "MilSim.Core.Corrections.FormationTrail",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationTrailTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	// Vorbelegung: gerade Spur hinter dem Anker (Blick +X) -> Platz 5 m dahinter, 2 m rechts
	FTrail Trail;
	Trail.Reset(FVector::ZeroVector, 0.f);
	FVector Slot = TrailSlot(Trail, FVector::ZeroVector, FVector2D(-500.f, 200.f));
	TestTrue(FString::Printf(TEXT("Gerade: 5 m hinten, 2 m rechts (%s)"), *Slot.ToCompactString()), Slot.Equals(FVector(-500.f, 200.f, 0.f), 1.f));
	// Elemente vor dem Anker: geradlinig in Laufrichtung
	Slot = TrailSlot(Trail, FVector::ZeroVector, FVector2D(300.f, -100.f));
	TestTrue(TEXT("Vor dem Anker: in Laufrichtung"), Slot.Equals(FVector(300.f, -100.f, 0.f), 1.f));

	// L-Kurve: 20 m nach +X, dann 10 m nach +Y (Rechtskurve); Anker bei (2000, 1000)
	for (int32 k = 1; k <= 20; ++k) { Trail.Record(FVector(k * 100.f, 0.f, 0.f)); }
	for (int32 k = 1; k <= 10; ++k) { Trail.Record(FVector(2000.f, k * 100.f, 0.f)); }
	const FVector Anchor(2000.f, 1000.f, 0.f);
	Slot = TrailSlot(Trail, Anchor, FVector2D(-500.f, 0.f));
	TestTrue(FString::Printf(TEXT("5 m hinten: auf dem zweiten Schenkel (%s)"), *Slot.ToCompactString()), Slot.Equals(FVector(2000.f, 500.f, 0.f), 5.f));
	Slot = TrailSlot(Trail, Anchor, FVector2D(-1500.f, 0.f));
	TestTrue(FString::Printf(TEXT("15 m hinten: auf dem ersten Schenkel, vor der Kurve (%s)"), *Slot.ToCompactString()), Slot.Equals(FVector(1500.f, 0.f, 0.f), 5.f));
	Slot = TrailSlot(Trail, Anchor, FVector2D(-1500.f, -300.f));
	TestTrue(FString::Printf(TEXT("15 m hinten, 3 m links: quer zur dortigen Richtung (%s)"), *Slot.ToCompactString()), Slot.Equals(FVector(1500.f, -300.f, 0.f), 5.f));
	// Innenseite der Kurve (rechts = +Y bei Fahrt +X): Querversatz auf den Kurvenradius begrenzt
	const FVector Inner = TrailSlot(Trail, Anchor, FVector2D(-1000.f, 2000.f));
	const FVector Outer = TrailSlot(Trail, Anchor, FVector2D(-1000.f, -2000.f));
	const float InnerOffset = static_cast<float>(FVector::Dist2D(Inner, TrailSlot(Trail, Anchor, FVector2D(-1000.f, 0.f))));
	const float OuterOffset = static_cast<float>(FVector::Dist2D(Outer, TrailSlot(Trail, Anchor, FVector2D(-1000.f, 0.f))));
	TestTrue(FString::Printf(TEXT("Innen begrenzt (%.0f cm), aussen voll (%.0f cm)"), InnerOffset, OuterOffset), InnerOffset < 1900.f && FMath::IsNearlyEqual(OuterOffset, 2000.f, 5.f));
	// Hinter dem Spurende geradlinig verlaengert
	FVector Location, Direction;
	Trail.Sample(Anchor, 100000.f, Location, Direction);
	TestTrue(TEXT("Hinter dem Spurende: Richtung bleibt +X"), Direction.Equals(FVector(1.f, 0.f, 0.f), 0.01f));
	// Spur begrenzt
	FTrail Long;
	for (int32 k = 0; k < 1000; ++k) { Long.Record(FVector(k * 100.f, 0.f, 0.f)); }
	TestTrue(TEXT("Spurlaenge begrenzt"), Long.Points.Num() <= FTrail::MaxPoints);
	return true;
}

// K-M1: Zug (Gruppen nebeneinander) laeuft eine 90-Grad-Kurve - die Elemente folgen der Spur, kaum Rueckwaertslaufen, alle kommen an
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationCurveIntegrationTest, "MilSim.Game.Integration.FormationCurve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFormationCurveIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		FMilOrgId Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs()) { if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; } }
		TArray<FMilUnitId> PlatoonUnits;
		Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
		auto Submit = [&](const FGameplayTag& Type, const FVector& Target, const FGameplayTag& Param)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = PlatoonUnits;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
		};
		// Verbaende nebeneinander (breit), einnehmen lassen; dann 40 m geradeaus und waehrend der Fahrt Ziel 40 m zur Seite (Kurve)
		Submit(MilSimTags::Command_SetFormation, FVector::ZeroVector, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.LineOfUnits")));
		Simulation->RunStepsImmediately(300);
		FVector Start;
		Store.ComputeCentroid(PlatoonUnits, Start);
		Submit(MilSimTags::Command_Move, Start + FVector(4000.f, 0.f, 0.f), FGameplayTag());
		Simulation->RunStepsImmediately(160);
		Submit(MilSimTags::Command_Move, Start + FVector(4000.f, 4000.f, 0.f), FGameplayTag());
		const FMilUnitId Leader = Model.FindOrg(Platoon)->Commander;
		int32 Samples = 0, Backward = 0;
		for (int32 Step = 0; Step < 400; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			const int32 LeaderIndex = Store.IndexOf(Leader);
			const FVector AnchorVelocity = LeaderIndex != INDEX_NONE ? Store.GetMovements()[LeaderIndex].Velocity : FVector::ZeroVector;
			if (AnchorVelocity.SizeSquared2D() < FMath::Square(50.f))
			{
				continue;
			}
			for (const FMilUnitId U : PlatoonUnits)
			{
				const FVector V = Store.GetMovements()[Store.IndexOf(U)].Velocity;
				if (U == Leader || V.SizeSquared2D() < FMath::Square(50.f))
				{
					continue;
				}
				++Samples;
				Backward += FVector::DotProduct(V.GetSafeNormal2D(), AnchorVelocity.GetSafeNormal2D()) < -0.3f ? 1 : 0;
			}
		}
		const float Fraction = Samples > 0 ? static_cast<float>(Backward) / Samples : 0.f;
		TestTrue(FString::Printf(TEXT("Kaum Rueckwaertslaufen in der Kurve (%.1f %% von %d)"), Fraction * 100.f, Samples), Samples > 100 && Fraction < 0.05f);
		Simulation->RunStepsImmediately(600);
		FVector End;
		Store.ComputeCentroid(PlatoonUnits, End);
		TestTrue(FString::Printf(TEXT("Zug angekommen (%.0f m vom Ziel)"), FVector::Dist2D(End, Start + FVector(4000.f, 4000.f, 0.f)) / 100.f),
			FVector::Dist2D(End, Start + FVector(4000.f, 4000.f, 0.f)) < 2000.f);
		int32 Moving = 0;
		for (const FMilUnitId U : PlatoonUnits) { Moving += Store.FindOrderState(U)->State == MilSimTags::UnitState_Moving ? 1 : 0; }
		AddInfo(FString::Printf(TEXT("Nach 30 s laufen noch %d"), Moving));
		Simulation->RunStepsImmediately(1200);
		Moving = 0;
		for (const FMilUnitId U : PlatoonUnits)
		{
			if (Store.FindOrderState(U)->State == MilSimTags::UnitState_Moving)
			{
				++Moving;
				AddInfo(FString::Printf(TEXT("laeuft noch: %s bei %s, Pfad %d"), *U.ToString(), *Store.FindTransform(U)->Location.ToCompactString(),
					Store.FindPath(U) ? Store.FindPath(U)->HasRemainingWaypoints() : -1));
			}
		}
		TestTrue(FString::Printf(TEXT("Alle eingenommen (%d laufen noch)"), Moving), Moving <= 2);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// K-M2: Formationswechsel ohne Gewusel - nebeneinander -> hintereinander -> Block: kurze Wege, kaum Richtungsumkehr, alle schnell eingenommen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationChangeIntegrationTest, "MilSim.Game.Integration.FormationChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFormationChangeIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		FMilOrgId Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs()) { if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; } }
		TArray<FMilUnitId> PlatoonUnits;
		Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
		// Platz fuer tiefe Formationen (hintereinander ~150 m): Zug nach Osten verlegen (Navmesh der Testkarte +-100 m)
		{
			FMilCommandRequest Move;
			Move.IssuerFaction = Blue;
			Move.CommandType = MilSimTags::Command_Move;
			Move.Units = PlatoonUnits;
			Move.TargetLocation = FVector(7000.f, 0.f, 0.f);
			Commands->SubmitRequest(Move);
		}
		Simulation->RunStepsImmediately(1200);
		for (const TCHAR* Formation : { TEXT("MilSim.Formation.LineOfUnits"), TEXT("MilSim.Formation.ColumnOfUnits"), TEXT("MilSim.Formation.FileBlock") })
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_SetFormation;
			Request.Units = PlatoonUnits;
			Request.ParameterTag = FGameplayTag::RequestGameplayTag(Formation);
			Commands->SubmitRequest(Request);
			TArray<FVector> Start, Previous, LastVelocity;
			TArray<float> Walked;
			TArray<int32> Reversals;
			for (const FMilUnitId U : PlatoonUnits)
			{
				Start.Add(Store.FindTransform(U)->Location);
				Previous.Add(Start.Last());
				LastVelocity.Add(FVector::ZeroVector);
				Walked.Add(0.f);
				Reversals.Add(0);
			}
			int32 SettledAt = -1;
			for (int32 Step = 0; Step < 2400; ++Step)
			{
				Simulation->RunStepsImmediately(1);
				int32 Moving = 0;
				for (int32 k = 0; k < PlatoonUnits.Num(); ++k)
				{
					const FVector Now = Store.FindTransform(PlatoonUnits[k])->Location;
					const FVector Velocity = (Now - Previous[k]) * FVector(1.f, 1.f, 0.f);
					Walked[k] += static_cast<float>(Velocity.Size());
					if (Velocity.SizeSquared() > FMath::Square(2.f) && LastVelocity[k].SizeSquared() > FMath::Square(2.f)
						&& FVector::DotProduct(Velocity.GetSafeNormal(), LastVelocity[k].GetSafeNormal()) < -0.5f)
					{
						++Reversals[k];
					}
					if (Velocity.SizeSquared() > FMath::Square(2.f)) { LastVelocity[k] = Velocity; }
					Previous[k] = Now;
					Moving += Store.FindOrderState(PlatoonUnits[k])->State == MilSimTags::UnitState_Moving ? 1 : 0;
				}
				if (Moving == 0 && Step > 5) { SettledAt = Step; break; }
			}
			float WorstRatio = 0.f, SumRatio = 0.f;
			int32 MaxReversals = 0, TotalReversals = 0;
			for (int32 k = 0; k < PlatoonUnits.Num(); ++k)
			{
				const float Direct = static_cast<float>(FVector::Dist2D(Start[k], Store.FindTransform(PlatoonUnits[k])->Location));
				WorstRatio = FMath::Max(WorstRatio, Walked[k] / (Direct + 300.f));
				SumRatio += Walked[k] / (Direct + 300.f);
				MaxReversals = FMath::Max(MaxReversals, Reversals[k]);
				TotalReversals += Reversals[k];
			}
			float TotalWalked = 0.f;
			for (const float W : Walked) { TotalWalked += W; }
			AddInfo(FString::Printf(TEXT("%s: eingenommen nach %d Schritten, Weg gesamt %.0f m, Verhaeltnis %.2f, Umkehr %d (max %d)"), Formation, SettledAt,
				TotalWalked / 100.f, WorstRatio, TotalReversals, MaxReversals));
			for (int32 k = 0; k < PlatoonUnits.Num(); ++k)
			{
				if (Reversals[k] >= 5)
				{
					const FMilUnitId U = PlatoonUnits[k];
					const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(U);
					const FMilUnitTransform* A = Slot && Slot->Anchor.IsValid() ? Store.FindTransform(Slot->Anchor) : nullptr;
					const FMilUnitPath* Path = Store.FindPath(U);
					AddInfo(FString::Printf(TEXT("  Umkehr %d: %s@%s Anker %s@%s Versatz %s wp=%d/%d route=%d state=%s"), Reversals[k], *U.ToString(),
						*Store.FindTransform(U)->Location.ToCompactString(), Slot ? *Slot->Anchor.ToString() : TEXT("-"), A ? *A->Location.ToCompactString() : TEXT("-"),
						Slot ? *Slot->Offset.ToString() : TEXT("-"), Path->NextWaypoint, Path->Waypoints.Num(), Path->bFormationRoute ? 1 : 0,
						*Store.FindOrderState(U)->State.ToString()));
				}
			}
			TestTrue(FString::Printf(TEXT("%s: Formation wurde gewechselt (Weg %.0f m)"), Formation, TotalWalked / 100.f), TotalWalked > 2000.f || FCString::Strcmp(Formation, TEXT("MilSim.Formation.LineOfUnits")) == 0);
			TestTrue(FString::Printf(TEXT("%s: alle eingenommen nach %d Schritten"), Formation, SettledAt), SettledAt >= 0 && SettledAt < 2400);
			const float MeanRatio = SumRatio / FMath::Max(1, PlatoonUnits.Num());
			TestTrue(FString::Printf(TEXT("%s: Wege kurz (Mittel %.2f, schlechtestes %.2f x Luftlinie)"), Formation, MeanRatio, WorstRatio), MeanRatio < 1.3f && WorstRatio < 3.f);
			TestTrue(FString::Printf(TEXT("%s: kaum Richtungsumkehr (gesamt %d, hoechstens %d je Soldat)"), Formation, TotalReversals, MaxReversals), MaxReversals <= 3);
			Simulation->RunStepsImmediately(40);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
