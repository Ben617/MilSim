#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilBenchmarkSubsystem.h"
#include "MilGraphicsProbeSubsystem.h"
#include "MilGraphicsStats.h"
#include "MilGraphicsSubsystem.h"
#include "Engine/GameInstance.h"
#include "MilRtsCameraPawn.h"
#include "MilSimulationSubsystem.h"
#include "MilTerrainActor.h"
#include "MilVegetationComponent.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// GR-M4: Auswertung der Messreihe (rein)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGraphicsStatsTest, "MilSim.Core.Graphics.Stats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGraphicsStatsTest::RunTest(const FString& Parameters)
{
	// 1) Reihe 1..100: Perzentile nach "naechster Rang"
	TArray<double> Values;
	for (int32 k = 100; k >= 1; --k)	// absichtlich unsortiert
	{
		Values.Add(k);
	}
	const FMilSeriesStats Stats = MilSim::Graphics::Summarize(Values);
	TestEqual(TEXT("Mittel"), Stats.Mean, 50.5, 1e-9);
	TestEqual(TEXT("Median"), Stats.P50, 50.0, 1e-9);
	TestEqual(TEXT("p95"), Stats.P95, 95.0, 1e-9);
	TestEqual(TEXT("p99"), Stats.P99, 99.0, 1e-9);
	TestEqual(TEXT("Max"), Stats.Max, 100.0, 1e-9);
	// 2) Leere und einelementige Reihe
	TestEqual(TEXT("leer: Mittel 0"), MilSim::Graphics::Summarize(TArray<double>()).Mean, 0.0, 1e-9);
	TestEqual(TEXT("ein Wert: p99 ist der Wert"), MilSim::Graphics::Summarize(TArray<double>{ 7.0 }).P99, 7.0, 1e-9);

	// 3) Messreihe: 95 Bilder mit 10 ms, 5 Ruckler mit 50 ms
	TArray<FMilFrameSample> Samples;
	for (int32 k = 0; k < 100; ++k)
	{
		FMilFrameSample Sample;
		Sample.FrameMs = k < 95 ? 10.f : 50.f;
		Sample.GameMs = 4.f;
		Sample.RenderMs = 3.f;
		Sample.GpuMs = 6.f;
		Sample.DrawCalls = 1000 + k;
		Sample.Triangles = 500000;
		Samples.Add(Sample);
	}
	const FMilGraphicsSummary Summary = MilSim::Graphics::Summarize(Samples);
	TestEqual(TEXT("Bilder"), Summary.Frames, 100);
	TestEqual(TEXT("mittlere Bildzeit"), Summary.Frame.Mean, 12.0, 1e-4);
	TestEqual(TEXT("p95 liegt noch auf den guten Bildern"), Summary.Frame.P95, 10.0, 1e-4);
	TestEqual(TEXT("p99 zeigt die Ruckler"), Summary.Frame.P99, 50.0, 1e-4);
	TestEqual(TEXT("Bilder je Sekunde im Mittel"), Summary.FpsMean, 1000.0 / 12.0, 1e-3);
	TestEqual(TEXT("Bilder je Sekunde am p99"), Summary.FpsP99, 20.0, 1e-3);
	TestEqual(TEXT("Zeichenaufrufe Max"), Summary.DrawCalls.Max, 1099.0, 1e-9);
	TestEqual(TEXT("Dreiecke Mittel"), Summary.Triangles.Mean, 500000.0, 1e-6);
	// 4) Budget am p95: 10 ms halten 60 Bilder/s, aber keine 120
	TestTrue(TEXT("60 Bilder/s eingehalten"), MilSim::Graphics::MeetsFrameBudget(Summary, 60.0));
	TestFalse(TEXT("120 Bilder/s nicht eingehalten"), MilSim::Graphics::MeetsFrameBudget(Summary, 120.0));
	TestFalse(TEXT("leere Messung haelt kein Budget"), MilSim::Graphics::MeetsFrameBudget(FMilGraphicsSummary(), 60.0));
	return true;
}

// GR-M4: das Messwerkzeug im laufenden Spiel. Ohne Rendering (-NullRHI, so laeuft der normale Testsatz) lehnt es
// ab und sagt das; mit Rendering misst es eine kurze Reihe und schreibt den Bericht.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGraphicsProbeTest, "MilSim.Game.Integration.GraphicsProbe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGraphicsProbeTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}
	const TSharedRef<int32> Phase = MakeShared<int32>(0);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Phase]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilGraphicsProbeSubsystem* Probe = World ? World->GetSubsystem<UMilGraphicsProbeSubsystem>() : nullptr;
		if (!Probe)
		{
			return false;
		}
		if (*Phase == 0)
		{
			if (!UMilGraphicsProbeSubsystem::CanMeasure())
			{
				AddExpectedMessage(TEXT("Grafikmessung: ohne Rendering"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
				TestFalse(TEXT("ohne Rendering lehnt die Messung ab"), Probe->Start(20, TEXT("Test")));
				TestFalse(TEXT("ohne Rendering laeuft keine Messung"), Probe->IsMeasuring());
				AddInfo(TEXT("ohne Rendering (-NullRHI): nur die Ablehnung geprueft"));
				return true;
			}
			TestTrue(TEXT("Messung gestartet"), Probe->Start(20, TEXT("Test"), 5));
			TestFalse(TEXT("keine zweite Messung gleichzeitig"), Probe->Start(20, TEXT("Zweite")));
			*Phase = 1;
			return false;
		}
		if (Probe->IsMeasuring())
		{
			return false;
		}
		TestTrue(TEXT("Ergebnis liegt vor"), Probe->HasResult());
		TestEqual(TEXT("20 Bilder gemessen"), Probe->GetSummary().Frames, 20);
		TestTrue(TEXT("Bildzeit gemessen"), Probe->GetSummary().Frame.Mean > 0.0);
		TestTrue(TEXT("Zeichenaufrufe gezaehlt"), Probe->GetSummary().DrawCalls.Max > 0.0);
		TestTrue(TEXT("Bericht geschrieben"), FPaths::FileExists(Probe->GetReportPath()));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// GR-M4: Grafik-Lastfall. Laeuft NICHT mit -NullRHI (dann wird er uebersprungen) - Aufruf ueber
// Scripts/run_gfx.sh. Je Lauf: Verbaende wie im Lastfall Fight, Gefecht in Echtzeit, Kamera nah (mitten in
// einer Front, Einheiten als eigene Actor) oder weit (Uebersicht, Einheiten als Instanzen), eine
// Grafikstufe des Spiels (GR-M11: P0 Niedrig, P1 Mittel, P2 Hoch aus den Projekteinstellungen).
// Gemessen werden 300 Bilder nach dem Einschwingen.
// Das Budget (60 Bilder/s bei "mittel" auf dem Mindestziel) wird hier NICHT geprueft: Es gilt fuer eine
// Rechnerklasse, nicht fuer den Rechner, auf dem der Test gerade laeuft. Die Zahlen stehen im Bericht.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilGraphicsLoadTest, "MilSimPerf.Graphics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilGraphicsLoadTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const int32 Soldiers : { 1000, 5000 })
	{
		for (const TCHAR* View : { TEXT("Near"), TEXT("Wide") })
		{
			for (const int32 Quality : { 0, 1, 2 })
			{
				OutBeautifiedNames.Add(FString::Printf(TEXT("Fight_%d_%s_P%d"), Soldiers, View, Quality));
				OutTestCommands.Add(FString::Printf(TEXT("%d %s %d"), Soldiers, View, Quality));
			}
		}
	}
}

bool FMilGraphicsLoadTest::RunTest(const FString& Parameters)
{
	TArray<FString> Args;
	Parameters.ParseIntoArrayWS(Args);
	if (!TestTrue(TEXT("Parameter gueltig"), Args.Num() == 3))
	{
		return false;
	}
	const int32 Soldiers = FCString::Atoi(*Args[0]);
	const bool bWide = Args[1] == TEXT("Wide");
	const int32 Quality = FCString::Atoi(*Args[2]);
	if (!UMilGraphicsProbeSubsystem::CanMeasure())
	{
		AddInfo(TEXT("uebersprungen: ohne Rendering (-NullRHI) gibt es nichts zu messen - Aufruf ueber Scripts/run_gfx.sh"));
		return true;
	}
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}
	struct FState
	{
		int32 Phase = 0;
		double Since = 0.0;
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	const FString Label = FString::Printf(TEXT("Fight_%d_%s_P%d"), Soldiers, *Args[1], Quality);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Soldiers, bWide, Quality, Label]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		UMilGraphicsProbeSubsystem* Probe = World ? World->GetSubsystem<UMilGraphicsProbeSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMilRtsCameraPawn* Camera = Controller ? Cast<AMilRtsCameraPawn>(Controller->GetPawn()) : nullptr;
		UMilGraphicsSubsystem* Graphics = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UMilGraphicsSubsystem>() : nullptr;
		if (!Bench || !Probe || !Simulation || !Camera || !Graphics)
		{
			return false;
		}
		const double Now = FPlatformTime::Seconds();
		switch (State->Phase)
		{
		case 0:
		{
			// Keine Bildbegrenzung: gemessen wird, was der Rechner leistet
			// (die Stufen der Projekteinstellungen haben keine Bildbegrenzung und kein VSync)
			GEngine->Exec(World, TEXT("t.IdleWhenNotForeground 0"));
			if (!TestTrue(FString::Printf(TEXT("Grafikstufe %d vorhanden"), Quality), Graphics->ApplyPreset(Quality)))
			{
				return true;
			}
			const int32 Spawned = Bench->SpawnForces(Soldiers);
			TestTrue(FString::Printf(TEXT("mindestens %d Soldaten erzeugt (%d)"), Soldiers, Spawned), Spawned >= Soldiers);
			Simulation->RunStepsImmediately(20);
			Bench->IssueScenarioOrders(EMilBenchmarkScenario::Fight);
			// Nah: mitten in der Front der Seite 0 im gewohnten Spielabstand. Weit: Uebersicht ueber beide Fronten.
			Camera->FocusOn(bWide ? FVector::ZeroVector : FVector(-UMilBenchmarkSubsystem::FrontDistance, 0.f, 0.f));
			Camera->SetZoomDistance(bWide ? 80000.f : 6000.f);
			State->Since = Now;
			State->Phase = 1;
			return false;
		}
		case 1:
			// Einschwingen in Echtzeit: Darstellung aufbauen, Shader, erste Gefechtsberuehrung
			if (Now - State->Since < 6.0)
			{
				return false;
			}
			if (!TestTrue(TEXT("Messung gestartet"), Probe->Start(300, Label, 30)))
			{
				Graphics->ResetToDefault();
				return true;
			}
			State->Phase = 2;
			return false;
		default:
			break;
		}
		if (Probe->IsMeasuring())
		{
			return false;
		}
		const FMilGraphicsSummary& S = Probe->GetSummary();
		const FMilGraphicsContext& C = Probe->GetContext();
		AddInfo(FString::Printf(TEXT("%s auf %s, %dx%d: %.1f Bilder/s (p99 %.1f); Bild %.2f ms (p95 %.2f), Spiel %.2f, Render %.2f, Grafikkarte %.2f ms; %.0f Zeichenaufrufe, %.0f Dreiecke; %d Soldaten als %d Actor und %d Instanzen; RAM %.0f MB, Texturen %.0f MB"),
			*Label, *C.Adapter, C.Resolution.X, C.Resolution.Y, S.FpsMean, S.FpsP99, S.Frame.Mean, S.Frame.P95, S.Game.Mean, S.Render.Mean,
			S.Gpu.Mean, S.DrawCalls.Mean, S.Triangles.Mean, C.Soldiers, C.RepresentationActors, C.Instances,
			C.UsedPhysicalBytes / 1048576.0, C.TextureBytes / 1048576.0));
		AddInfo(FString::Printf(TEXT("  Spiel-Thread je Bild: Simulation %.2f ms (%.2f Schritte zu %.2f ms), Darstellung %.2f, HUD %.2f, Rest %.2f; Schritt: %s"),
			C.SimMsPerFrame, C.StepsPerFrame, C.StepMs, C.RepresentationMs, C.HudMs,
			S.Game.Mean - C.SimMsPerFrame - C.RepresentationMs - C.HudMs, *C.TopSegments));
		TestEqual(TEXT("300 Bilder gemessen"), S.Frames, 300);
		TestTrue(TEXT("Zeichenaufrufe gezaehlt"), S.DrawCalls.Mean > 0.0);
		TestTrue(TEXT("Bericht geschrieben"), FPaths::FileExists(Probe->GetReportPath()));
		Graphics->ResetToDefault();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// GR-M5: Kosten der Vegetation mit Rendering - Talkarte 2,4 km (L_World_Valley; L_World_Generated meldet beim Oeffnen
// "Navmesh bounds are too large", unabhaengig von der Vegetation),
// ohne Einheiten. Faelle: Vegetation aus (Off) und die drei Grafikstufen, je nah ueber einem Waldstueck und in der
// Uebersicht. Wie MilSimPerf.Graphics: nur Zahlen im Bericht, kein Budget-Urteil.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilGraphicsForestTest, "MilSimPerf.GraphicsForest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilGraphicsForestTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const TCHAR* View : { TEXT("Near"), TEXT("Wide") })
	{
		for (const TCHAR* Quality : { TEXT("Off"), TEXT("P0"), TEXT("P1"), TEXT("P2") })
		{
			OutBeautifiedNames.Add(FString::Printf(TEXT("Forest_%s_%s"), View, Quality));
			OutTestCommands.Add(FString::Printf(TEXT("%s %s"), View, Quality));
		}
	}
}

bool FMilGraphicsForestTest::RunTest(const FString& Parameters)
{
	TArray<FString> Args;
	Parameters.ParseIntoArrayWS(Args);
	if (!TestTrue(TEXT("Parameter gueltig"), Args.Num() == 2))
	{
		return false;
	}
	const bool bWide = Args[0] == TEXT("Wide");
	const bool bOff = Args[1] == TEXT("Off");
	// "Off" misst mit der mittleren Stufe, nur ohne Pflanzen
	const int32 Quality = bOff ? 1 : FCString::Atoi(*Args[1].RightChop(1));
	if (!UMilGraphicsProbeSubsystem::CanMeasure())
	{
		AddInfo(TEXT("uebersprungen: ohne Rendering (-NullRHI) gibt es nichts zu messen - Aufruf ueber Scripts/run_gfx.sh"));
		return true;
	}
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	struct FState
	{
		int32 Phase = 0;
		double Since = 0.0;
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	const FString Label = FString::Printf(TEXT("Forest_%s_%s"), *Args[0], *Args[1]);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, bWide, bOff, Quality, Label]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilGraphicsProbeSubsystem* Probe = World ? World->GetSubsystem<UMilGraphicsProbeSubsystem>() : nullptr;
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMilRtsCameraPawn* Camera = Controller ? Cast<AMilRtsCameraPawn>(Controller->GetPawn()) : nullptr;
		UMilGraphicsSubsystem* Graphics = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UMilGraphicsSubsystem>() : nullptr;
		AMilTerrainActor* Terrain = WorldSubsystem ? WorldSubsystem->GetTerrain() : nullptr;
		if (!Probe || !Camera || !Graphics || !Terrain || !WorldSubsystem->GetDescription() || !Terrain->Vegetation)
		{
			return false;	// warten, bis der Weltbauer gelaufen ist
		}
		const double Now = FPlatformTime::Seconds();
		switch (State->Phase)
		{
		case 0:
		{
			GEngine->Exec(World, TEXT("t.IdleWhenNotForeground 0"));
			if (!TestTrue(FString::Printf(TEXT("Grafikstufe %d vorhanden"), Quality), Graphics->ApplyPreset(Quality)))
			{
				return true;
			}
			if (bOff)
			{
				Terrain->Vegetation->SetRules({});
			}
			// Nah: ueber dem Waldpunkt, der der Kartenmitte am naechsten liegt; weit: Uebersicht ueber die Mitte
			const UMilWorldDescription* Description = WorldSubsystem->GetDescription();
			const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"));
			const FVector2D Center = Description->Center;
			FVector Focus(Center.X, Center.Y, 0.f);
			bool bFound = false;
			for (float Radius = 0.f; Radius < 200000.f && !bFound; Radius += 5000.f)
			{
				for (int32 a = 0; a < 16 && !bFound; ++a)
				{
					const FVector P(Center.X + Radius * FMath::Cos(a * UE_PI / 8.f), Center.Y + Radius * FMath::Sin(a * UE_PI / 8.f), 0.f);
					if (Description->SurfaceAt(P) == Forest)
					{
						Focus = P;
						bFound = true;
					}
				}
			}
			TestTrue(TEXT("Waldstueck gefunden"), bFound);
			Camera->FocusOn(bWide ? FVector(Center.X, Center.Y, 0.f) : Focus);
			Camera->SetZoomDistance(bWide ? 80000.f : 6000.f);
			State->Since = Now;
			State->Phase = 1;
			return false;
		}
		case 1:
			if (Now - State->Since < 6.0)
			{
				return false;
			}
			if (!TestTrue(TEXT("Messung gestartet"), Probe->Start(300, Label, 30)))
			{
				Graphics->ResetToDefault();
				return true;
			}
			State->Phase = 2;
			return false;
		default:
			break;
		}
		if (Probe->IsMeasuring())
		{
			return false;
		}
		const FMilGraphicsSummary& S = Probe->GetSummary();
		const FMilGraphicsContext& C = Probe->GetContext();
		AddInfo(FString::Printf(TEXT("%s, %dx%d: %.1f Bilder/s (p99 %.1f); Bild %.2f ms (p95 %.2f), Spiel %.2f, Grafikkarte %.2f ms; %.0f Zeichenaufrufe, %.0f Dreiecke; %d Pflanzen in %d Kacheln, %d Instanzkomponenten"),
			*Label, C.Resolution.X, C.Resolution.Y, S.FpsMean, S.FpsP99, S.Frame.Mean, S.Frame.P95, S.Game.Mean, S.Gpu.Mean,
			S.DrawCalls.Mean, S.Triangles.Mean, Terrain->Vegetation->NumPlants(), Terrain->Vegetation->NumTiles(), Terrain->Vegetation->NumComponents()));
		TestEqual(TEXT("300 Bilder gemessen"), S.Frames, 300);
		TestTrue(TEXT("Bericht geschrieben"), FPaths::FileExists(Probe->GetReportPath()));
		Graphics->ResetToDefault();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
