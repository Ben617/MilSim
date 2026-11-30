#include "Misc/AutomationTest.h"
#include "MilScenarioSetup.h"
#include "NavigationSystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilBenchmarkSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTerrainActor.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Belastungstests (P3-M1) auf der Stress-Karte: je Lastfall und Soldatenzahl ein Lauf mit 600 Schritten (30 s
// Simulationszeit). Eigenes Praefix "MilSimPerf." -> laufen nicht mit "RunTests MilSim." (Dauer mehrere Minuten).
// Pruefen die Funktion (Bewegung, Gefecht, kein Kontakt im Leerlauf); die Messwerte stehen im Bericht
// (Saved/Benchmarks), Budgets werden in docs/PERFORMANCE.md bewertet.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilStressTest, "MilSimPerf.Stress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilStressTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const TCHAR* Scenario : { TEXT("Idle"), TEXT("Move"), TEXT("Fight"), TEXT("Order"), TEXT("Far"), TEXT("Assault"), TEXT("Mech"), TEXT("Tactics"), TEXT("Combined"), TEXT("Supply"), TEXT("Fortified"), TEXT("Armor"), TEXT("Urban"), TEXT("Brigade"), TEXT("Mech2"), TEXT("Urban2"), TEXT("Urban3"), TEXT("Naval"), TEXT("Air"), TEXT("UnitTactics"), TEXT("Strategy"), TEXT("Recon"), TEXT("Conceal"), TEXT("Night") })
	{
		for (const int32 Soldiers : { 500, 1000, 2500, 5000 })
		{
			OutBeautifiedNames.Add(FString::Printf(TEXT("%s_%d"), Scenario, Soldiers));
			OutTestCommands.Add(FString::Printf(TEXT("%s %d"), Scenario, Soldiers));
		}
	}
}

bool FMilStressTest::RunTest(const FString& Parameters)
{
	TArray<FString> Args;
	Parameters.ParseIntoArrayWS(Args);
	FMilBenchmarkConfig Config;
	if (!TestTrue(TEXT("Parameter gueltig"), Args.Num() == 2 && UMilBenchmarkSubsystem::ParseScenario(Args[0], Config.Scenario)))
	{
		return false;
	}
	Config.Soldiers = FCString::Atoi(*Args[1]);

	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Config]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		if (!Bench || !World->GetSubsystem<UMilSimulationSubsystem>())
		{
			return false; // Welt noch nicht bereit
		}

		const FMilBenchmarkResult Result = Bench->Run(Config);
		if (!TestTrue(TEXT("Lauf gueltig"), Result.bValid))
		{
			return true;
		}
		TestTrue(FString::Printf(TEXT("Mindestens %d Soldaten erzeugt (%d)"), Config.Soldiers, Result.SpawnedSoldiers), Result.SpawnedSoldiers >= Config.Soldiers);
		TestFalse(TEXT("Bericht geschrieben"), Result.ReportPath.IsEmpty());

		switch (Config.Scenario)
		{
		case EMilBenchmarkScenario::Idle:
			TestEqual(TEXT("Leerlauf: kein Kontakt, keine Schuesse"), Result.ShotsFired, 0);
			TestTrue(FString::Printf(TEXT("Leerlauf: Einheiten stehen (%.1f m)"), Result.MeanDistanceMovedMeters), Result.MeanDistanceMovedMeters < 2.0);
			break;
		case EMilBenchmarkScenario::Far:
			TestEqual(TEXT("Fern: kein Kontakt"), Result.ShotsFired, 0);
			TestTrue(FString::Printf(TEXT("Fern: fast alle Soldaten aggregiert (%d)"), Result.AggregatedSoldiersAtEnd),
				Result.AggregatedSoldiersAtEnd >= Result.SpawnedSoldiers * 9 / 10);
			TestTrue(FString::Printf(TEXT("Fern: Verbaende bewegen sich (%.1f m)"), Result.MeanDistanceMovedMeters), Result.MeanDistanceMovedMeters > 10.0);
			break;
		case EMilBenchmarkScenario::Night:
			// NA-M7: auch nachts kommt es zum Gefecht (die Fronten laufen aufeinander zu)
			AddInfo(FString::Printf(TEXT("Night: %d Schuesse, %d Treffer, %d Leuchtkugeln"), Result.ShotsFired, Result.EnemyHits, Result.NightFlares));
			TestTrue(FString::Printf(TEXT("Night: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			break;
		case EMilBenchmarkScenario::Conceal:
			// TA-M7: Verteidiger unter Tarnnetz, trotzdem Gefecht (die Angreifer kommen nah genug heran)
			TestTrue(FString::Printf(TEXT("Conceal: Fahrzeuge getarnt (%d)"), Result.ConcealedVehiclesAtStart), Result.ConcealedVehiclesAtStart > 0);
			TestTrue(FString::Printf(TEXT("Conceal: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			break;
		case EMilBenchmarkScenario::Recon:
			// AU-M7: Spaehzuege klaeren auf (mit Drohnen) und melden; daneben das Gefecht wie Fight
			TestTrue(FString::Printf(TEXT("Recon: Spaehzuege (%d)"), Result.ReconRunsAtStart), Result.ReconRunsAtStart >= 4);
			TestTrue(FString::Printf(TEXT("Recon: Drohnen gestartet (%d)"), Result.ReconDronesAtStart), Result.ReconDronesAtStart >= 4);
			TestTrue(FString::Printf(TEXT("Recon: Feindmeldungen (%d)"), Result.ReconReports), Result.ReconReports > 0);
			TestTrue(FString::Printf(TEXT("Recon: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			break;
		case EMilBenchmarkScenario::Fortified:
			// ENG-M7: Angriff auf Graeben - Gefecht findet statt
			TestTrue(FString::Printf(TEXT("Fortified: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			break;
		case EMilBenchmarkScenario::Supply:
			// P6-M7: Gefecht und Logistik (Versorger fahren), Depots und Logistiktrupps erzeugt
			TestTrue(FString::Printf(TEXT("Supply: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			TestTrue(FString::Printf(TEXT("Supply: Nachschubfahrzeuge (%d)"), Result.SpawnedVehicles), Result.SpawnedVehicles >= 4);
			TestTrue(FString::Printf(TEXT("Supply: Versorger fahren (%.1f m)"), Result.MeanVehicleDistanceMeters), Result.MeanVehicleDistanceMeters > 5.0);
			break;
		case EMilBenchmarkScenario::Mech:
			// Je Gruppe ein Jeep (3 je Zug), aufgesessen soweit Plaetze, Fahrzeuge fahren
			TestTrue(FString::Printf(TEXT("Mech: Fahrzeuge (%d)"), Result.SpawnedVehicles), Result.SpawnedVehicles >= Result.SpawnedOrgs * 3);
			TestTrue(FString::Printf(TEXT("Mech: aufgesessen (%d)"), Result.MountedSoldiersAtStart), Result.MountedSoldiersAtStart >= Result.SpawnedVehicles * 4);
			TestTrue(FString::Printf(TEXT("Mech: Fahrzeuge bewegen sich (%.1f m)"), Result.MeanVehicleDistanceMeters), Result.MeanVehicleDistanceMeters > 10.0);
			TestTrue(FString::Printf(TEXT("Mech: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			break;
		case EMilBenchmarkScenario::Urban:
			// H-M7: Gebaeude je Verteidigerzug, besetzt; Angriff nach Doktrin, Gefecht
			TestTrue(FString::Printf(TEXT("Urban: Gebaeude (%d)"), Result.BuildingsAtStart), Result.BuildingsAtStart >= Result.SpawnedOrgs / 2);
			TestTrue(FString::Printf(TEXT("Urban: besetzt (%d)"), Result.OccupiedAtStart), Result.OccupiedAtStart >= Result.SpawnedSoldiers / 4);
			TestTrue(FString::Printf(TEXT("Urban: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			break;
		case EMilBenchmarkScenario::Mech2:
			// A-M11: vier Fahrzeuge je Zug (drei SPz, ein Kampfpanzer), aufgesessen, Fahrzeuge bewegen sich, Gefecht
			TestTrue(FString::Printf(TEXT("Mech2: Fahrzeuge (%d)"), Result.SpawnedVehicles), Result.SpawnedVehicles >= Result.SpawnedOrgs * 4);
			TestTrue(FString::Printf(TEXT("Mech2: aufgesessen (%d)"), Result.MountedSoldiersAtStart), Result.MountedSoldiersAtStart >= Result.SpawnedSoldiers * 3 / 4);
			TestTrue(FString::Printf(TEXT("Mech2: Fahrzeuge bewegen sich (%.1f m)"), Result.MeanVehicleDistanceMeters), Result.MeanVehicleDistanceMeters > 5.0);
			TestTrue(FString::Printf(TEXT("Mech2: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			break;
		case EMilBenchmarkScenario::Brigade:
			// D-M8: Ketten ueber mehrere Ebenen (Bataillon -> Kompanie -> Zug -> Gruppe), Fuehrungs-KI entscheidet, Gefecht
			TestTrue(FString::Printf(TEXT("Brigade: Befehlsketten (%d Auftraege, %d Verbaende)"), Result.OrdersCreated, Result.SpawnedOrgs),
				Result.OrdersCreated > Result.SpawnedOrgs * 10);
			TestTrue(FString::Printf(TEXT("Brigade: Fuehrungs-KI (%d Entscheidungen)"), Result.CommandAIDecisions), Result.CommandAIDecisions > 0);
			TestTrue(FString::Printf(TEXT("Brigade: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			TestTrue(FString::Printf(TEXT("Brigade: Einheiten bewegen sich (%.1f m)"), Result.MeanDistanceMovedMeters), Result.MeanDistanceMovedMeters > 5.0);
			break;
		case EMilBenchmarkScenario::Armor:
			// Z-M7: drei Jeeps und ein Panzer je Zug, aufgesessen, Nebelwaende, Gefecht
			TestTrue(FString::Printf(TEXT("Armor: Fahrzeuge (%d)"), Result.SpawnedVehicles), Result.SpawnedVehicles >= Result.SpawnedOrgs * 4);
			TestTrue(FString::Printf(TEXT("Armor: aufgesessen (%d)"), Result.MountedSoldiersAtStart), Result.MountedSoldiersAtStart >= Result.SpawnedVehicles * 3);
			TestTrue(FString::Printf(TEXT("Armor: Nebelwaende (%d)"), Result.SmokeCloudsAtStart), Result.SmokeCloudsAtStart >= Result.SpawnedOrgs / 2);
			TestTrue(FString::Printf(TEXT("Armor: Fahrzeuge bewegen sich (%.1f m)"), Result.MeanVehicleDistanceMeters), Result.MeanVehicleDistanceMeters > 10.0);
			TestTrue(FString::Printf(TEXT("Armor: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			break;
		case EMilBenchmarkScenario::UnitTactics:
			// UT-M12: Jeder Verband mit eigenem Profil und eigener Variante; Angriff, Verteidigung mit
			// Stellungsbau, Aufklaerung und Reserven laufen zugleich. Geprueft wird, dass der Lastfall
			// wirklich alles anstoesst - Teilauftraege (Aufklaerungsspruenge, Stellungsbau), Gefecht,
			// Bewegung und Meldungen. Die Messwerte stehen im Bericht.
			TestTrue(FString::Printf(TEXT("Einheitentaktik: Teilauftraege (%d Auftraege, %d Verbaende)"), Result.OrdersCreated, Result.SpawnedOrgs),
				Result.OrdersCreated > Result.SpawnedOrgs);
			TestTrue(FString::Printf(TEXT("Einheitentaktik: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			TestTrue(FString::Printf(TEXT("Einheitentaktik: Einheiten bewegen sich (%.1f m)"), Result.MeanDistanceMovedMeters), Result.MeanDistanceMovedMeters > 5.0);
			// Die Rueckmeldung ist der Inhalt dieses Meilensteins: Ohne Meldungen waere der Lastfall stumm.
			TestTrue(FString::Printf(TEXT("Einheitentaktik: Meldungen (%d)"), Result.Reports), Result.Reports > 0);
			break;
		case EMilBenchmarkScenario::Tactics:
			// Taktiken: ueberschlagender Angriff gegen Verteidigung (Teilauftraege der Taktiken)
			TestTrue(FString::Printf(TEXT("Taktiken: Teilauftraege (%d Auftraege, %d Verbaende)"), Result.OrdersCreated, Result.SpawnedOrgs),
				Result.OrdersCreated > Result.SpawnedOrgs);
			TestTrue(FString::Printf(TEXT("Taktiken: Gefecht (%d Schuesse)"), Result.ShotsFired), Result.ShotsFired > 0);
			TestTrue(FString::Printf(TEXT("Taktiken: Einheiten bewegen sich (%.1f m)"), Result.MeanDistanceMovedMeters), Result.MeanDistanceMovedMeters > 5.0);
			break;
		case EMilBenchmarkScenario::Assault:
			// Je Verband ein Angriffsauftrag, zerlegt nach Doktrin (Zug -> Gruppen) -> mehr Auftraege als Verbaende
			TestTrue(FString::Printf(TEXT("Angriff: Befehlsketten (%d Auftraege, %d Verbaende)"), Result.OrdersCreated, Result.SpawnedOrgs),
				Result.OrdersCreated > Result.SpawnedOrgs);
			TestTrue(FString::Printf(TEXT("Angriff: Unterdrueckte Soldaten (%d)"), Result.SuppressedSoldiersAtEnd), Result.SuppressedSoldiersAtEnd > 0);
			[[fallthrough]];
		case EMilBenchmarkScenario::Fight:
			TestTrue(FString::Printf(TEXT("Gefecht: Schuesse (%d) und Treffer (%d)"), Result.ShotsFired, Result.EnemyHits), Result.ShotsFired > 0 && Result.EnemyHits > 0);
			[[fallthrough]]; // Bewegung ebenfalls pruefen
		case EMilBenchmarkScenario::Move:
		case EMilBenchmarkScenario::Order:
			TestTrue(FString::Printf(TEXT("Einheiten bewegen sich (%.1f m)"), Result.MeanDistanceMovedMeters), Result.MeanDistanceMovedMeters > 10.0);
			break;
		}
		AddInfo(FString::Printf(TEXT("%s %d: Bericht %s"), UMilBenchmarkSubsystem::ScenarioName(Config.Scenario), Result.SpawnedSoldiers, *Result.ReportPath));
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

#if WITH_DEV_AUTOMATION_TESTS

// Frame-Last (P3-M1): Verbaende erzeugen, Gefechtsbefehle, dann in Echtzeit laufen lassen und Frame-/Darstellungs-
// zeiten messen. Headless (NullRHI) ohne GPU-Kosten: misst nur den Spielthread (Darstellungs-Actors, HUD).
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilFrameStressTest, "MilSimPerf.Frame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilFrameStressTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const int32 Soldiers : { 1000, 5000 })
	{
		OutBeautifiedNames.Add(FString::Printf(TEXT("Fight_%d"), Soldiers));
		OutTestCommands.Add(FString::FromInt(Soldiers));
	}
}

bool FMilFrameStressTest::RunTest(const FString& Parameters)
{
	const int32 Soldiers = FCString::Atoi(*Parameters);
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}
	TSharedRef<double> EndTime = MakeShared<double>(0.0);

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Soldiers, EndTime]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Bench || !Simulation)
		{
			return false;
		}
		TestTrue(TEXT("Verbaende erzeugt"), Bench->SpawnForces(Soldiers) >= Soldiers);
		Bench->IssueScenarioOrders(EMilBenchmarkScenario::Fight);
		Simulation->GetProfiler().Reset();
		*EndTime = FPlatformTime::Seconds() + 10.0;
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Soldiers, EndTime]()
	{
		if (FPlatformTime::Seconds() < *EndTime)
		{
			return false;
		}
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		const FMilSimProfiler& Profiler = World->GetSubsystem<UMilSimulationSubsystem>()->GetProfiler();
		const FMilSampleSeries& Frame = Profiler.GetSeries(EMilSimSegment::Frame);
		const FMilSampleSeries& Representation = Profiler.GetSeries(EMilSimSegment::Representation);
		const FMilSampleSeries& Step = Profiler.GetSeries(EMilSimSegment::Step);
		TestTrue(TEXT("Frames gemessen"), Frame.Num() > 10);
		AddInfo(FString::Printf(TEXT("Frame %d Soldaten: Frame Mittel %.2f ms (p95 %.2f), Darstellung Mittel %.2f ms (p95 %.2f, max %.2f), Sim-Schritt Mittel %.2f ms, %d Frames, %lld Schritte"),
			Soldiers, Frame.Mean(), Frame.Percentile(95.0), Representation.Mean(), Representation.Percentile(95.0), Representation.Max(),
			Step.Mean(), Frame.Num(), Profiler.GetStepCount()));
		World->GetSubsystem<UMilBenchmarkSubsystem>()->LogProfilerSummary();
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}


// Lastfall auf der grossen Karte (Kapitel W, W-M9): dieselben Lastfaelle wie auf der Stress-Karte, aber auf
// L_World_Brigade (20 x 40 km, Gelaende-Streaming, Navmesh um die Rufer, Fernwegplanung) - zeigt, was Relief und
// Streaming kosten.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilWorldStressTest, "MilSimPerf.World",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilWorldStressTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const TCHAR* Scenario : { TEXT("Mech"), TEXT("Fight"), TEXT("Conceal"), TEXT("Night") })
	{
		for (const int32 Soldiers : { 2500, 5000 })
		{
			OutBeautifiedNames.Add(FString::Printf(TEXT("%s_%d"), Scenario, Soldiers));
			OutTestCommands.Add(FString::Printf(TEXT("%s %d"), Scenario, Soldiers));
		}
	}
}

bool FMilWorldStressTest::RunTest(const FString& Parameters)
{
	TArray<FString> Args;
	Parameters.ParseIntoArrayWS(Args);
	FMilBenchmarkConfig Config;
	if (!TestTrue(TEXT("Parameter gueltig"), Args.Num() == 2 && UMilBenchmarkSubsystem::ParseScenario(Args[0], Config.Scenario)))
	{
		return false;
	}
	Config.Soldiers = FCString::Atoi(*Args[1]);
	if (!TestTrue(TEXT("Brigade-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Brigade"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Config]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!Bench || !WorldSubsystem || !WorldSubsystem->HasRelief() || !World->GetSubsystem<UMilSimulationSubsystem>())
		{
			return false; // Welt noch nicht gebaut
		}
		const FMilBenchmarkResult Result = Bench->Run(Config);
		if (!TestTrue(TEXT("Lauf gueltig"), Result.bValid))
		{
			return true;
		}
		const AMilTerrainActor* Terrain = WorldSubsystem->GetTerrain();
		AddInfo(FString::Printf(TEXT("Grosse Karte: %d Soldaten, Gelaende %d von %d Kacheln aufgebaut, %d Rufer, Bericht %s"),
			Result.SpawnedSoldiers, Terrain ? Terrain->NumSections : 0, Terrain ? Terrain->NumTiles : 0,
			WorldSubsystem->NumInvokers(), *Result.ReportPath));
		TestTrue(TEXT("Streaming laeuft (nicht alles aufgebaut)"), Terrain && Terrain->NumSections < Terrain->NumTiles);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}


// KG-M6: dieselben Lastfaelle auf einer zur Laufzeit **erzeugten** Karte von 20 x 40 km (Startwert 1, Vorgabe 0,15 Orte
// je km2, Gelaende-Streaming ab 64 km2) - die Zielgroesse von Kapitel KG im Menue und aus der Gefechtsschnittstelle.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilWorldGeneratedStressTest, "MilSimPerf.WorldGenerated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilWorldGeneratedStressTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const TCHAR* Scenario : { TEXT("Mech"), TEXT("Fight") })
	{
		OutBeautifiedNames.Add(FString::Printf(TEXT("%s_5000"), Scenario));
		OutTestCommands.Add(FString::Printf(TEXT("%s 5000"), Scenario));
	}
	// Hinweis: Fight hat auf den grossen Karten keinen Feuerkampf (auch L_World_Brigade: 0 Schuesse) - er misst dort
	// die Grundlast der Infanterie; massgeblich fuer das Gefecht ist Mech. Dritter Parameter: Startwert der Karte.
}

bool FMilWorldGeneratedStressTest::RunTest(const FString& Parameters)
{
	TArray<FString> Args;
	Parameters.ParseIntoArrayWS(Args);
	FMilBenchmarkConfig Config;
	if (!TestTrue(TEXT("Parameter gueltig"), Args.Num() >= 2 && UMilBenchmarkSubsystem::ParseScenario(Args[0], Config.Scenario)))
	{
		return false;
	}
	Config.Soldiers = FCString::Atoi(*Args[1]);
	const int32 Seed = Args.IsValidIndex(2) ? FCString::Atoi(*Args[2]) : 1;	// Startwert der Karte (dritter Parameter)
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	TSharedRef<double> BuildSecondsShared = MakeShared<double>(0.0);
	TSharedRef<FMilWorldGenReport> ReportShared = MakeShared<FMilWorldGenReport>();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Config, Seed, BuildSecondsShared, ReportShared]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!Bench || !WorldSubsystem || !World->GetSubsystem<UMilSimulationSubsystem>())
		{
			return false;
		}
		FMilWorldGenSetup Gen;
		Gen.Seed = Seed;
		Gen.SizeMetersX = 20000.f;
		Gen.SizeMetersY = 40000.f;
		Gen.SettlementsPerSqKm = 0.15f;
		FMilWorldGenReport Report;
		FString Reason;
		const double Start = FPlatformTime::Seconds();
		if (!TestTrue(TEXT("Welt erzeugt"), WorldSubsystem->GenerateAndBuild(MilSim::Scenario::MakeGenParams(Gen), &Report, &Reason)))
		{
			AddError(Reason);
			return true;
		}
		*BuildSecondsShared = FPlatformTime::Seconds() - Start;
		*ReportShared = Report;
		return true;
	}));
	// Navmesh um die Rufer entsteht ueber mehrere Bilder - erst danach messen (wie auf der Brigade-Karte)
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([WaitStart = TSharedRef<double>(MakeShared<double>(0.0))]()
	{
		if (*WaitStart == 0.0)
		{
			*WaitStart = FPlatformTime::Seconds();
		}
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		return FPlatformTime::Seconds() - *WaitStart > 120.0 || (FPlatformTime::Seconds() - *WaitStart > 2.0 && (!Nav || !Nav->IsNavigationBuildInProgress()));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Config, BuildSecondsShared, ReportShared, Seed]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!Bench || !WorldSubsystem)
		{
			return true;
		}
		const double BuildSeconds = *BuildSecondsShared;
		const FMilWorldGenReport& Report = *ReportShared;
		FMilWorldGenSetup Gen;
		Gen.Seed = Seed;
		const FMilBenchmarkResult Result = Bench->Run(Config);
		if (!TestTrue(TEXT("Lauf gueltig"), Result.bValid))
		{
			return true;
		}
		const AMilTerrainActor* Terrain = WorldSubsystem->GetTerrain();
		AddInfo(FString::Printf(TEXT("Erzeugte Karte 20 x 40 km (Startwert %d): Aufbau %.1f s, %d Orte, %d Gebaeude; %d Soldaten, Gelaende %d von %d Kacheln, %d Rufer, Bericht %s"),
			Gen.Seed, BuildSeconds, Report.Settlements, Report.Buildings, Result.SpawnedSoldiers, Terrain ? Terrain->NumSections : 0, Terrain ? Terrain->NumTiles : 0,
			WorldSubsystem->NumInvokers(), *Result.ReportPath));
		TestTrue(TEXT("Streaming laeuft (nicht alles aufgebaut)"), Terrain && Terrain->NumSections < Terrain->NumTiles);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
