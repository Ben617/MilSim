#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilBenchmarkSubsystem.h"
#include "MilGraphicsSettings.h"
#include "MilGraphicsSubsystem.h"
#include "MilRepresentationSubsystem.h"
#include "MilSimProfiling.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// GR-M11: Werte der Grafikeinstellung (rein)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGraphicsSettingsCoreTest, "MilSim.Core.Graphics.Settings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGraphicsSettingsCoreTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::GraphicsSettings;
	// 1) Bereinigen: alles in seine Grenzen
	FMilGraphicsLevel Wild;
	Wild.ShadowQuality = 9;
	Wild.TextureQuality = -4;
	Wild.ActorDistance = 1.0e6f;
	Wild.MaxActors = 100000;
	Wild.HiddenDistance = 10.f;
	Wild.FrameLimit = -5;
	Sanitize(Wild);
	TestEqual(TEXT("Schatten hoechstens 3"), Wild.ShadowQuality, 3);
	TestEqual(TEXT("Texturen mindestens 0"), Wild.TextureQuality, 0);
	TestEqual(TEXT("Nahdarstellung begrenzt"), Wild.ActorDistance, MaxActorDistance);
	TestEqual(TEXT("Hoechstzahl begrenzt"), Wild.MaxActors, MaxActorsLimit);
	TestTrue(TEXT("ausgeblendet wird nie naeher als die Nahdarstellung reicht"), Wild.HiddenDistance >= Wild.ActorDistance);
	TestEqual(TEXT("Bildgrenze nicht negativ"), Wild.FrameLimit, 0);

	// 2) Stufe erkennen: Bildgrenze und VSync gehoeren nicht zur Stufe
	FMilGraphicsLevel Low, Mid;
	Low.DisplayName = TEXT("Niedrig");
	Low.ShadowQuality = 0;
	Low.MaxActors = 64;
	Mid.DisplayName = TEXT("Mittel");
	const TArray<FMilGraphicsLevel> Presets = { Low, Mid };
	FMilGraphicsLevel Current = Mid;
	Current.DisplayName = TEXT("egal");
	Current.FrameLimit = 60;
	Current.bVSync = true;
	TestEqual(TEXT("Mittel erkannt trotz Bildgrenze und VSync"), FindMatchingPreset(Presets, Current), 1);
	TestFalse(TEXT("aber nicht dieselben Werte (Bildgrenze)"), SameValues(Mid, Current));
	Current.MaxActors = 100;
	TestEqual(TEXT("ein geaenderter Wert: benutzerdefiniert"), FindMatchingPreset(Presets, Current), static_cast<int32>(INDEX_NONE));

	// 3) Stufe uebernehmen: Bildgrenze und VSync bleiben
	const FMilGraphicsLevel Switched = WithPreset(Low, Current);
	TestEqual(TEXT("Werte der Stufe uebernommen"), Switched.MaxActors, 64);
	TestEqual(TEXT("Bildgrenze behalten"), Switched.FrameLimit, 60);
	TestTrue(TEXT("VSync behalten"), Switched.bVSync);
	TestEqual(TEXT("danach als Niedrig erkannt"), FindMatchingPreset(Presets, Switched), 0);
	return true;
}

// GR-M11: Die Grafikeinstellung im laufenden Spiel - sie aendert die Darstellung und **nur** die Darstellung.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGraphicsSettingsTest, "MilSim.Game.Integration.GraphicsSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGraphicsSettingsTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}
	struct FState
	{
		int32 Phase = 0;
		int32 Frames = 0;
		int32 ActorsDefault = 0;
		int32 ActorsLow = 0;
		int64 LodHigh = 0, LodMedium = 0, LodLow = 0;
		TArray<FVector> Locations;
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		UMilRepresentationSubsystem* Representation = World ? World->GetSubsystem<UMilRepresentationSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilGraphicsSubsystem* Graphics = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UMilGraphicsSubsystem>() : nullptr;
		if (!Bench || !Representation || !Simulation)
		{
			return false;
		}
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		const FMilSimProfiler* Profiler = MilSim::Profiling::Get(World);
		auto SimLod = [Profiler](EMilSimCounter Counter) { return static_cast<int64>(Profiler->GetCounterSeries(Counter).Last()); };
		auto Positions = [World]()
		{
			TArray<FVector> Out;
			for (const FMilUnitTransform& Transform : World->GetSubsystem<UMilUnitSubsystem>()->GetStore().GetTransforms())
			{
				Out.Add(Transform.Location);
			}
			return Out;
		};
		// je Phase ein paar Bilder warten: die Darstellung wird je Bild fortgeschrieben
		if (State->Phase > 0 && ++State->Frames < 6)
		{
			return false;
		}
		State->Frames = 0;
		switch (State->Phase)
		{
		case 0:
		{
			if (!TestNotNull(TEXT("Grafik-Subsystem vorhanden"), Graphics))
			{
				return true;
			}
			// Daten: mindestens drei Stufen, und im Testlauf hat niemand etwas gewaehlt
			TestTrue(TEXT("mindestens drei Stufen"), Graphics->GetPresets().Num() >= 3);
			TestFalse(TEXT("im Testlauf gilt keine Einstellung des Spielers"), Graphics->HasChoice());
			// Die Standardstufe entspricht den Projektwerten der Darstellung - sonst saehe das Spiel nach dem
			// ersten Klick auf dieselbe Stufe anders aus als vorher
			const FMilGraphicsLevel& Default = Graphics->GetCurrent();
			TestEqual(TEXT("Standardstufe: Nahdarstellung wie Projektwert"), Default.ActorDistance, Settings->RepresentationActorDistance);
			TestEqual(TEXT("Standardstufe: Hoechstzahl wie Projektwert"), Default.MaxActors, Settings->MaxRepresentationActors);
			TestEqual(TEXT("Standardstufe: Ausblenden wie Projektwert"), Default.HiddenDistance, Settings->RepresentationHiddenDistance);
			TestEqual(TEXT("Darstellung startet mit den Projektwerten"), Representation->GetLODParams().MaxActors, Settings->MaxRepresentationActors);
			// Verbaende, Betrachter mitten in der Front der Seite 0
			Bench->SpawnForces(400);
			Simulation->RunStepsImmediately(20);
			Representation->SetViewerOverride({ FVector(-UMilBenchmarkSubsystem::FrontDistance, 0.f, 500.f) });
			State->Phase = 1;
			return false;
		}
		case 1:
			State->ActorsDefault = Representation->GetStats().Actors;
			State->LodHigh = SimLod(EMilSimCounter::SimLODHigh);
			State->LodMedium = SimLod(EMilSimCounter::SimLODMedium);
			State->LodLow = SimLod(EMilSimCounter::SimLODLow);
			State->Locations = Positions();
			TestTrue(FString::Printf(TEXT("mit der Standardstufe gibt es Nahdarstellung (%d)"), State->ActorsDefault), State->ActorsDefault > 64);
			// Niedrig: weniger und naeher
			TestTrue(TEXT("Stufe 0 gesetzt"), Graphics->ApplyPreset(0));
			TestTrue(TEXT("jetzt gilt eine Einstellung"), Graphics->HasChoice());
			TestEqual(TEXT("als Stufe 0 erkannt"), Graphics->GetPresetIndex(), 0);
			State->Phase = 2;
			return false;
		case 2:
		{
			State->ActorsLow = Representation->GetStats().Actors;
			const FMilGraphicsLevel& Low = Graphics->GetPresets()[0];
			TestTrue(FString::Printf(TEXT("Niedrig: hoechstens %d Einheiten einzeln (%d)"), Low.MaxActors, State->ActorsLow),
				State->ActorsLow <= Low.MaxActors);
			TestTrue(FString::Printf(TEXT("Niedrig: weniger als vorher (%d statt %d)"), State->ActorsLow, State->ActorsDefault),
				State->ActorsLow < State->ActorsDefault);
			TestEqual(TEXT("niemand verschwindet: Actor + Instanzen + ausgeblendet = alle"),
				Representation->GetStats().Actors + Representation->GetStats().Instances + Representation->GetStats().Hidden,
				World->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num());
			// Die Simulation merkt davon nichts: nach denselben Schritten dieselben Orte und dieselben Simulationsstufen
			Simulation->RunStepsImmediately(20);
			TestEqual(TEXT("Simulations-LOD hoch unveraendert"), SimLod(EMilSimCounter::SimLODHigh), State->LodHigh);
			TestEqual(TEXT("Simulations-LOD mittel unveraendert"), SimLod(EMilSimCounter::SimLODMedium), State->LodMedium);
			TestEqual(TEXT("Simulations-LOD niedrig unveraendert"), SimLod(EMilSimCounter::SimLODLow), State->LodLow);
			const TArray<FVector> Now = Positions();
			bool bSame = Now.Num() == State->Locations.Num();
			for (int32 k = 0; bSame && k < Now.Num(); ++k)
			{
				bSame = Now[k].Equals(State->Locations[k], 0.1);
			}
			TestTrue(TEXT("Einheiten stehen, wo sie standen"), bSame);
			// Hoch: mehr als Niedrig
			TestTrue(TEXT("hoechste Stufe gesetzt"), Graphics->ApplyPreset(Graphics->GetPresets().Num() - 1));
			State->Phase = 3;
			return false;
		}
		default:
			break;
		}
		TestTrue(FString::Printf(TEXT("Hoch: mehr Einheiten einzeln als bei Niedrig (%d statt %d)"), Representation->GetStats().Actors, State->ActorsLow),
			Representation->GetStats().Actors > State->ActorsLow);
		TestFalse(TEXT("ungueltige Stufe wird abgelehnt"), Graphics->ApplyPreset(99));
		// Aufraeumen: der naechste Test soll wieder die Projektwerte vorfinden
		Graphics->ResetToDefault();
		TestFalse(TEXT("nach dem Zuruecksetzen gilt keine Einstellung mehr"), Graphics->HasChoice());
		TestEqual(TEXT("Darstellung wieder mit Projektwert"), Representation->GetLODParams().MaxActors, Settings->MaxRepresentationActors);
		Representation->ClearViewerOverride();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
