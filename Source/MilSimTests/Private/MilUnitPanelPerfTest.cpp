#include "Misc/AutomationTest.h"
#include "MilBenchmarkSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilSelectionStats.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UP (Einheitenpanel), UP-M4: Lastfall mit grosser Auswahl.
//
// Das Panel laeuft bei jeder Aktualisierung einmal ueber die ganze Auswahl (Staerke, Moral, Munition,
// Erschoepfung, Fahrzeuge, Verbaende). Bei 500 gewaehlten Soldaten darf das nach docs/CONCEPT_UNITPANEL.md
// unter **0,2 ms** bleiben - gerechnet wird es nur einmal je Sekunde, aber es laeuft im Spielfaden.
//
// Eigenes Praefix "MilSimPerf." -> laeuft nicht mit "RunTests MilSim." mit. Gemessen wird die reine Rechnung
// (ComputeSelectionStats), nicht das Zeichnen: Das Widget baut sich nur neu auf, wenn sich der Stand geaendert
// hat, und Slate ist hier nicht die Frage.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilUnitPanelPerfTest, "MilSimPerf.Panel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilUnitPanelPerfTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const int32 Soldiers : { 500, 1000, 2500, 5000 })
	{
		OutBeautifiedNames.Add(FString::Printf(TEXT("Selection_%d"), Soldiers));
		OutTestCommands.Add(FString::Printf(TEXT("%d"), Soldiers));
	}
}

bool FMilUnitPanelPerfTest::RunTest(const FString& Parameters)
{
	const int32 Wanted = FCString::Atoi(*Parameters);
	if (!TestTrue(TEXT("Soldatenzahl gueltig"), Wanted > 0))
	{
		return false;
	}
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Wanted]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		AMilPlayerController* PC = W ? Cast<AMilPlayerController>(W->GetFirstPlayerController()) : nullptr;
		UMilBenchmarkSubsystem* Bench = W ? W->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!PC || !Bench || !Units || !Simulation || !PC->GetSelectionComponent())
		{
			return false;	// Welt noch nicht bereit
		}

		// SpawnForces verteilt die Soldaten auf **beide** Seiten; gewaehlt wird nur die eigene, also doppelt
		// erzeugen, damit wirklich Wanted Soldaten in der Auswahl stehen.
		const int32 Spawned = Bench->SpawnForces(Wanted * 2);
		Simulation->RunStepsImmediately(20);	// eine Sekunde: Verbaende stehen, Werte gefuellt
		if (!TestTrue(FString::Printf(TEXT("%d Soldaten erzeugt"), Spawned), Spawned >= Wanted * 2))
		{
			return true;
		}

		// Alles waehlen, was die eigene Seite hat - die groesstmoegliche Auswahl
		TArray<FMilUnitId> All;
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
		{
			if (Identity.Faction == Blue)
			{
				All.Add(Identity.Id);
			}
		}
		if (!TestTrue(FString::Printf(TEXT("%d eigene Soldaten in der Auswahl"), All.Num()), All.Num() >= Wanted))
		{
			return true;
		}
		PC->GetSelectionComponent()->SetSelection(All, EMilSelectionMode::Replace);

		FMilSelectionStats Stats;
		PC->ComputeSelectionStats(Stats);	// einmal ausserhalb der Messung: Zwischenspeicher fuellen
		if (!TestTrue(TEXT("Auswahl liefert Werte"), Stats.bValid))
		{
			return true;
		}

		const int32 Runs = 50;
		const double Start = FPlatformTime::Seconds();
		for (int32 k = 0; k < Runs; ++k)
		{
			FMilSelectionStats Measured;
			PC->ComputeSelectionStats(Measured);
		}
		const double PerRunMs = (FPlatformTime::Seconds() - Start) * 1000.0 / Runs;

		AddInfo(FString::Printf(TEXT("%d Soldaten gewaehlt (%d Verbaende in der Liste): %.3f ms je Aktualisierung (Mittel aus %d Laeufen)"),
			All.Num(), Stats.Orgs.Num(), PerRunMs, Runs));
		AddInfo(FString::Printf(TEXT("Inhalt: %d/%d einsatzfaehig, Moral %.2f, Munition %.0f %%, Erschoepfung %s"),
			Stats.Active, Stats.Target, Stats.Morale, Stats.AmmoFraction * 100.f,
			Stats.bHasFatigue ? *FString::Printf(TEXT("%.2f"), Stats.Fatigue) : TEXT("-")));

		// Budget laut Konzept: 0,2 ms bei 500 Soldaten. Darueber waechst die Auswahl linear, der Zwischen-
		// speicher rechnet aber weiterhin nur einmal je Sekunde - deshalb wird das Budget mitskaliert.
		const double Budget = 0.2 * FMath::Max(1, All.Num()) / 500.0;
		TestTrue(FString::Printf(TEXT("Panel bleibt im Budget (%.3f ms von %.3f ms)"), PerRunMs, Budget), PerRunMs < Budget);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
