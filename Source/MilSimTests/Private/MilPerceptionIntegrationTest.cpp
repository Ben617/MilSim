#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilPerceptionSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Wahrnehmung im PIE (P5-M1), Testkarte, direkte Schritte, KI aus, beide Seiten halten das Feuer:
// (1) roter Soldat 350 m vor Blau (stehend): gesehen (Sichtweite 400 m), aber kein Ziel (Wirkweite 300 m);
// (2) 470 m: nach Ablauf der Erinnerung nicht mehr gesehen;
// (3) liegend und feuernd auf 450 m: nicht gesehen (Erkennung ~210 m), aber gehoert (Schuss 500 m) -> ungefaehrer
//     Kontakt mit Unschaerfe, Eintrag in der Gefahrenkarte nahe dem Schuetzen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPerceptionIntegrationTest, "MilSim.Game.Integration.PerceptionP5",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPerceptionIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false); // erst nach "Feuer halten" einschalten (sonst Ausfaelle beim Start)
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
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilPerceptionSubsystem* Perception = World->GetSubsystem<UMilPerceptionSubsystem>();
		const UMilCoverSubsystem* Cover = World->GetSubsystem<UMilCoverSubsystem>();
		UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		FMilUnitStore& Store = UnitSys->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		TArray<FMilUnitId> BlueUnits, RedUnits;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			(Identity.Faction == Blue ? BlueUnits : RedUnits).Add(Identity.Id);
		}
		for (const auto& [Faction, Units] : { TPair<FGameplayTag, TArray<FMilUnitId>>(Blue, BlueUnits), TPair<FGameplayTag, TArray<FMilUnitId>>(Red, RedUnits) })
		{
			FMilCommandRequest Hold;
			Hold.IssuerFaction = Faction;
			Hold.CommandType = MilSimTags::Command_SetROE;
			Hold.ParameterTag = MilSimTags::ROE_HoldFire;
			Hold.Units = Units;
			Commands->SubmitRequest(Hold);
		}
		Simulation->RunStepsImmediately(1);
		MilTest::SetCombatEnabled(true);

		// Alle roten bis auf R weit weg (ausser Hoer- und Sichtweite), R vor die blaue Gruppe
		FVector BlueCenter;
		Store.ComputeCentroid(BlueUnits, BlueCenter);
		Formations->SetDetached(RedUnits, true);
		auto Place = [&](FMilUnitId Unit, const FVector& Location)
		{
			FMilUnitTransform* Transform = Store.FindTransformMutable(Unit);
			Transform->Location = FVector(Location.X, Location.Y, Transform->Location.Z);
			Store.FindPathMutable(Unit)->Reset();
			Store.FindMovementMutable(Unit)->Velocity = FVector::ZeroVector;
			Store.FindMovementMutable(Unit)->DesiredSpeed = 0.f;
		};
		RedUnits.Sort([&Store](FMilUnitId A, FMilUnitId B) { return Store.CanAct(A) > Store.CanAct(B); });
		const FMilUnitId R = RedUnits[0];
		if (!TestTrue(TEXT("Roter Soldat handlungsfaehig"), Store.CanAct(R)))
		{
			return true;
		}
		for (int32 i = 1; i < RedUnits.Num(); ++i)
		{
			Place(RedUnits[i], BlueCenter + FVector(-200000.f, 20000.f * i, 0.f));
		}
		// Abstand vom vordersten blauen Soldaten in +X (Formationskapitel: Gruppen in Schuetzenreihe sind tief gegliedert)
		float FrontX = -TNumericLimits<float>::Max();
		for (const FMilUnitId U : BlueUnits)
		{
			FrontX = FMath::Max(FrontX, static_cast<float>(Store.FindTransform(U)->Location.X));
		}
		auto Distance = [&](float FromEdge) { return FVector(FrontX + FromEdge, BlueCenter.Y, BlueCenter.Z); };

		// (1) 350 m vom naechsten blauen Soldaten: gesehen, kein Ziel
		Place(R, Distance(35000.f));
		Simulation->RunStepsImmediately(200); // Aufklaerung je Verband 1 Hz, Gegner reihum
		TestTrue(TEXT("350 m: von Blau gesehen"), Perception->IsSeenBy(Blue, R));
		int32 Targets = 0;
		for (const FMilUnitId U : BlueUnits) { Targets += Store.FindCombat(U)->Target == R ? 1 : 0; }
		TestEqual(TEXT("350 m: kein Ziel (Wirkweite 300 m)"), Targets, 0);

		// (2) 470 m: nicht mehr gesehen, sobald die Erinnerung (5 s) abgelaufen ist
		Place(R, Distance(47000.f));
		Simulation->RunStepsImmediately(140);
		TestFalse(TEXT("470 m: nicht mehr gesehen"), Perception->IsSeenBy(Blue, R));

		// (3) liegend, feuernd, 450 m: gehoert, nicht gesehen
		FMilUnitPosture* Posture = Store.FindPostureMutable(R);
		Posture->Current = MilSimTags::Posture_Prone;
		Posture->Target = MilSimTags::Posture_Prone;
		Place(R, Distance(45000.f));
		const int32 RIndex = Store.IndexOf(R);
		for (int32 Step = 0; Step < 50; ++Step)
		{
			Perception->NotifyShot(RIndex); // Schuss des liegenden Schuetzen (Signatur und Geraeusch)
			Simulation->RunStepsImmediately(1);
		}
		TestFalse(TEXT("Liegend feuernd 450 m: nicht gesehen (Erkennung ~210 m)"), Perception->IsSeenBy(Blue, R));
		const FMilContactList* List = Perception->FindContacts(Blue);
		const FMilContact* Contact = List ? List->Find(R) : nullptr;
		if (TestNotNull(TEXT("Gehoerter Kontakt"), Contact))
		{
			TestTrue(FString::Printf(TEXT("Unschaerfe (%.0f cm)"), Contact->Accuracy), Contact->Accuracy >= 1000.f);
			TestTrue(TEXT("Ungefaehrer Ort innerhalb der Unschaerfe"),
				FVector::Dist2D(Contact->Location, Store.FindTransform(R)->Location) <= Contact->Accuracy + 1.f);
			TestTrue(TEXT("Frisch gehoert"), Perception->GetTime() - Contact->LastHeardTime <= 1.01);
		}
		FVector Threat;
		const FMilThreatMap* Map = Cover->FindThreatMap(Blue);
		TestTrue(TEXT("Gefahrenkarte: Bedrohung aus Gehoertem"), Map && Map->ThreatCenter(BlueCenter, UMilCoverSubsystem::ThreatRadius, Threat)
			&& FVector::Dist2D(Threat, Store.FindTransform(R)->Location) < 15000.f);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
