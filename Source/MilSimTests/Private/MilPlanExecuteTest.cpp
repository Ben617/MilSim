#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilControlMeasure.h"
#include "MilGameplayTags.h"
#include "MilControlMeasureSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel ST, ST-M8: aus der gezeichneten Grafik wird ein Auftrag - aber nur ueber das bestehende
// Befehlssystem und nur, wenn die Grafik bei der Auswahl liegt. Gezeichnet ist zunaechst nur Grafik
// (Gedaechtnisstuetze); erst "ausfuehren" macht daraus einen Befehl.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPlanExecuteTest, "MilSim.Game.Integration.PlanExecute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPlanExecuteTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		AMilPlayerController* PC = W ? Cast<AMilPlayerController>(W->GetFirstPlayerController()) : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilControlMeasureSubsystem* Measures = W ? W->GetSubsystem<UMilControlMeasureSubsystem>() : nullptr;
		const UMilOrderSubsystem* Orders = W ? W->GetSubsystem<UMilOrderSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		// Befehle liegen erst im Befehlsweg (Verzug, D-M4); der Befehlstakt holt sie ab. Im Test treiben wir
		// ihn selbst, statt auf Sekunden zu warten.
		auto RunCommandSteps = [&Commands]()
		{
			for (int32 Step = 0; Step < 400 && Commands; ++Step)
			{
				Commands->ProcessPendingCommands();
			}
		};
		// Den jeweils neuesten Auftrag holen
		auto Newest = [&Orders]() -> const FMilOrder*
		{
			const FMilOrder* Best = nullptr;
			for (const TPair<FMilCommandId, FMilOrder>& Pair : Orders->GetActiveOrders())
			{
				if (!Best || Pair.Key.Value > Best->Id.Value)
				{
					Best = &Pair.Value;
				}
			}
			return Best;
		};
		if (!PC || !Units || !Measures || !Orders || !Commands || !PC->GetSelectionComponent()
			|| Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSelectionComponent* Selection = PC->GetSelectionComponent();
		const FGameplayTag Faction = Selection->GetPlayerFaction();

		// --- Ohne Auswahl gibt es keinen Auftrag ---
		Selection->ClearSelection();
		TestFalse(TEXT("Ohne Auswahl wird nichts ausgefuehrt"), PC->ExecuteSituationPlan());

		// Eigene handlungsfaehige Einheiten auswaehlen
		const FMilUnitStore& Store = Units->GetStore();
		TArray<FMilUnitId> Own;
		for (int32 i = 0; i < Store.Num(); ++i)
		{
			if (Store.GetIdentities()[i].Faction == Faction && Store.CanAct(Store.GetIdentities()[i].Id))
			{
				Own.Add(Store.GetIdentities()[i].Id);
			}
		}
		if (!TestTrue(TEXT("Eigene Einheiten vorhanden"), Own.Num() > 0))
		{
			return true;
		}
		Selection->SetSelection(Own, EMilSelectionMode::Replace);
		FVector Centroid;
		if (!TestTrue(TEXT("Schwerpunkt der Auswahl"), Selection->GetSelectionCentroid(Centroid)))
		{
			return true;
		}

		// --- Eine Grafik weit weg gilt nicht als Auftrag der Auswahl ---
		const FVector2D Here(Centroid);
		const FVector2D FarAway = Here + FVector2D(500000.f, 0.f);	// 5 km entfernt
		const int32 FarId = Measures->Add(EMilControlMeasureType::AttackArrow, Faction,
			{ FarAway, FarAway + FVector2D(50000.f, 0.f) });
		TestTrue(TEXT("Pfeil in der Ferne angelegt"), FarId != 0);
		TestFalse(TEXT("Eine Grafik weit weg wird nicht ausgefuehrt"), PC->ExecuteSituationPlan());
		Measures->Remove(FarId);

		// --- Angriffspfeil beim Verband: Angriff entlang der Achse ---
		const FVector2D Tip = Here + FVector2D(80000.f, 0.f);
		const int32 ArrowId = Measures->Add(EMilControlMeasureType::AttackArrow, Faction, { Here, Tip });
		const int32 OrdersBefore = Orders->NumActiveOrders();
		if (!TestTrue(TEXT("Angriffspfeil wird ausgefuehrt"), PC->ExecuteSituationPlan()))
		{
			return true;
		}
		TestTrue(TEXT("Die Grafik bleibt nach dem Ausfuehren stehen"), Measures->Find(ArrowId) != nullptr);
		RunCommandSteps();
		const FMilOrder* Arrow = Newest();
		if (!TestTrue(TEXT("Ein Auftrag ist entstanden"), Arrow != nullptr && Orders->NumActiveOrders() > OrdersBefore))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Pfeil -> Auftrag %s, Ziel %s, Variante %d"),
			*Arrow->Type.ToString(), *Arrow->TargetLocation.ToCompactString(),
			static_cast<int32>(Arrow->Options.AttackVariant)));
		// Angriff auf eine Achse = Marschbefehl mit Angriffsart (MilSim.Command.Attack braucht eine Zieleinheit)
		TestTrue(TEXT("Es ist ein Marschauftrag mit Angriffsart"), Arrow->Type == MilSimTags::Command_Move);
		TestTrue(TEXT("Ziel ist die Spitze des Pfeils"), FVector2D(Arrow->TargetLocation).Equals(Tip, 100.f));
		TestTrue(TEXT("Einfacher Pfeil: Angriff auf dem schnellsten Weg"),
			Arrow->Options.AttackVariant == EMilAttackVariant::Direct);
		Measures->Remove(ArrowId);

		// --- Breiter Pfeil: Angriff mit Schwerpunkt (Kraefte zusammengefasst, UT-M3) ---
		const int32 MainId = Measures->Add(EMilControlMeasureType::MainAttack, Faction, { Here, Tip });
		TestTrue(TEXT("Hauptstoss wird ausgefuehrt"), PC->ExecuteSituationPlan());
		RunCommandSteps();
		const FMilOrder* Main = Newest();
		if (TestTrue(TEXT("Auftrag aus dem Hauptstoss"), Main != nullptr))
		{
			TestTrue(TEXT("Hauptstoss: Angriff mit zusammengefassten Kraeften"),
				Main->Type == MilSimTags::Command_Move && Main->Options.AttackVariant == EMilAttackVariant::Focused);
		}
		Measures->Remove(MainId);

		// --- Stellung: Verteidigen auf der Linie ---
		const FVector2D A = Here + FVector2D(0.f, -20000.f), B = Here + FVector2D(0.f, 20000.f);
		const int32 LineId = Measures->Add(EMilControlMeasureType::DefenceLine, Faction, { A, B });
		TestTrue(TEXT("Stellung wird ausgefuehrt"), PC->ExecuteSituationPlan());
		RunCommandSteps();
		const FMilOrder* Defend = Newest();
		if (TestTrue(TEXT("Auftrag aus der Stellung"), Defend != nullptr))
		{
			AddInfo(FString::Printf(TEXT("Stellung -> Auftrag %s, Ziel %s"),
				*Defend->Type.ToString(), *Defend->TargetLocation.ToCompactString()));
			// Das Befehlssystem setzt "Verteidigen" mit der Variante "Halten" als MilSim.Command.Hold um
			TestTrue(TEXT("Stellung: Verteidigungsauftrag"),
				Defend->Type == MilSimTags::Command_Defend || Defend->Type == MilSimTags::Command_Hold);
			TestTrue(TEXT("Ziel ist die Mitte der Linie"),
				FVector2D(Defend->TargetLocation).Equals((A + B) * 0.5f, 100.f));
			TestTrue(TEXT("Stellung wird gehalten"), Defend->Options.DefenceVariant == EMilDefenceVariant::Hold);
		}
		Measures->Remove(LineId);

		// --- Streifen und Phasenlinien sind Planung der Fuehrung, kein Auftrag ---
		const int32 BoundaryId = Measures->Add(EMilControlMeasureType::Boundary, Faction, { Here, Tip });
		TestFalse(TEXT("Ein Streifen wird nicht zum Auftrag"), PC->ExecuteSituationPlan());
		Measures->Remove(BoundaryId);
		Selection->ClearSelection();
		return true;
	}));
	// PIE beenden: der Test baut mit `BuildScenario` zusaetzliche Verbaende in die Welt. Ohne dieses Ende
	// laedt `AutomationOpenMap` die bereits offene Karte nicht neu, und der naechste Test findet eine
	// fremde Lage vor (so stuerzte MilSim.Game.Integration.Strength ab).
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); MilTest::SetCombatEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
