#include "Misc/AutomationTest.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"
#include "MilGraphicsProbeSubsystem.h"
#include "MilSceneLook.h"
#include "MilSceneLookSubsystem.h"
#include "MilSimSettings.h"
#include "MilStudioActor.h"
#include "MilVehicleRepresentation.h"

#if WITH_DEV_AUTOMATION_TESTS

// FM-0: Rechnung des Szenenbilds (rein)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSceneLookMathTest, "MilSim.Core.SceneLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSceneLookMathTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::SceneLook;
	// 1) Sonnenstand: 51 Grad Nord, Ende Juni. Mittag im Sueden, Hoehe 90 - 51 + 23,2 = 62 Grad
	float Elevation = 0.f, Azimuth = 0.f;
	SunPosition(12.f, 51.f, 180, Elevation, Azimuth);
	TestEqual(TEXT("Mittagshoehe Ende Juni"), Elevation, 62.2f, 1.f);
	TestEqual(TEXT("Mittag im Sueden"), Azimuth, 180.f, 0.5f);
	SunPosition(7.f, 51.f, 180, Elevation, Azimuth);
	TestTrue(TEXT("7 Uhr: Sonne ueber dem Horizont"), Elevation > 10.f && Elevation < 30.f);
	TestTrue(TEXT("7 Uhr: Sonne im Osten"), Azimuth > 60.f && Azimuth < 110.f);
	SunPosition(17.f, 51.f, 180, Elevation, Azimuth);
	TestTrue(TEXT("17 Uhr: Sonne im Westen"), Azimuth > 250.f && Azimuth < 300.f);
	SunPosition(0.f, 51.f, 180, Elevation, Azimuth);
	TestTrue(TEXT("Mitternacht: unter dem Horizont"), Elevation < -10.f);
	TestEqual(TEXT("Mitternacht: im Norden"), static_cast<float>(FMath::Abs(FMath::FindDeltaAngleDegrees(Azimuth, 0.f))), 0.f, 0.5f);
	SunPosition(12.f, 51.f, 355, Elevation, Azimuth);
	TestEqual(TEXT("Mittagshoehe im Dezember"), Elevation, 15.6f, 1.f);

	// 2) Lichtrichtung: Sonne im Sueden auf 30 Grad -> das Licht faellt nach unten und nach Norden (+X)
	const FRotator Rotation = LightRotationFor(30.f, 180.f, 0.f);
	TestEqual(TEXT("Licht faellt um die Sonnenhoehe nach unten"), Rotation.Pitch, -30.0, 1e-3);
	TestTrue(TEXT("Licht scheint nach Norden"), Rotation.Vector().X > 0.8f);
	TestTrue(TEXT("Licht scheint nach unten"), Rotation.Vector().Z < -0.4f);
	TestTrue(TEXT("Morgensonne im Osten -> Licht nach Westen (-Y)"), LightRotationFor(10.f, 90.f, 0.f).Vector().Y < -0.9f);

	// 3) Belichtungstabelle
	const FMilSceneLookParams Params;
	TestEqual(TEXT("Tabelle: Stuetzpunkt 30 Grad"), ExposureForElevation(Params.ExposureTable, 30.f, -1.f), 14.5f, 1e-3f);
	TestEqual(TEXT("Tabelle: dazwischen linear"), ExposureForElevation(Params.ExposureTable, 10.f, -1.f), (12.f + 13.6f) * 0.5f, 1e-3f);
	TestEqual(TEXT("Tabelle: ueber dem letzten Punkt der Randwert"), ExposureForElevation(Params.ExposureTable, 80.f, -1.f), 15.3f, 1e-3f);
	TestEqual(TEXT("Tabelle: unter dem ersten Punkt Nacht"), ExposureForElevation(Params.ExposureTable, -20.f, -1.f), -1.f, 1e-3f);
	TestEqual(TEXT("leere Tabelle: Nacht"), ExposureForElevation({}, 30.f, -1.f), -1.f, 1e-3f);

	// 4) Koschmieder: 39,12 km Sicht -> Extinktion 1e-6 je cm -> Engine-Wert 0,001
	TestEqual(TEXT("Nebeldichte aus der Sichtweite"), FogDensityForVisibility(39.12f), 0.001f, 1e-6f);
	TestEqual(TEXT("doppelte Sicht, halbe Dichte"), FogDensityForVisibility(10.f), 2.f * FogDensityForVisibility(20.f), 1e-6f);
	TestEqual(TEXT("klare Sicht"), VisibilityKm(Params, 0.f, 0.f), Params.ClearVisibilityKm, 1e-3f);
	TestEqual(TEXT("Nebel 1"), VisibilityKm(Params, 0.f, 1.f), Params.FogVisibilityKm, 1e-3f);
	TestEqual(TEXT("Nebel 0,5 geometrisch in der Mitte"), VisibilityKm(Params, 0.f, 0.5f),
		FMath::Sqrt(Params.ClearVisibilityKm * Params.FogVisibilityKm), 1e-2f);
	TestTrue(TEXT("Regen nimmt Sicht"), VisibilityKm(Params, 1.f, 0.f) < VisibilityKm(Params, 0.f, 0.f) * 0.5f);

	// 5) Gesamt: Mittag, Regen, Nebel, Nacht
	const FMilSceneLookState Noon = Evaluate(Params, 12.f, 0.f, 0.f);
	TestFalse(TEXT("Mittag: Sonne"), Noon.bMoon);
	TestEqual(TEXT("Mittag: Sonnenlicht"), Noon.LightLux, Params.SunLux, 1.f);
	TestTrue(TEXT("Mittag: helle Belichtung"), Noon.EV100 > 14.5f && Noon.EV100 < 15.5f);
	TestEqual(TEXT("Bias = -EV100 (feste Belichtung)"), Noon.ExposureBias, -Noon.EV100, 1e-4f);
	TestEqual(TEXT("Mittag: trocken"), Noon.Wetness, 0.f, 1e-6f);
	const FMilSceneLookState Rain = Evaluate(Params, 12.f, 1.f, 0.f);
	TestEqual(TEXT("Regen: Belichtung um den Bedeckungswert offener"), Rain.EV100, Noon.EV100 - Params.OvercastEVDrop, 1e-3f);
	TestEqual(TEXT("Regen: weniger gerichtetes Licht"), Rain.LightLux, Params.SunLux * Params.OvercastSunFactor, 1.f);
	TestEqual(TEXT("Regen: nass"), Rain.Wetness, 1.f, 1e-6f);
	TestTrue(TEXT("Regen: Farbe nimmt ab"), Rain.Saturation < Noon.Saturation);
	TestTrue(TEXT("Regen: Wolken dicht"), Rain.CloudCoverage > Noon.CloudCoverage);
	const FMilSceneLookState Fog = Evaluate(Params, 12.f, 0.f, 1.f);
	TestTrue(TEXT("Nebel: viel dichter als klar"), Fog.FogDensity > Noon.FogDensity * 50.f);
	TestTrue(TEXT("Nebel: flacher"), Fog.FogHeightFalloff > Noon.FogHeightFalloff);
	const FMilSceneLookState Night = Evaluate(Params, 1.f, 0.f, 0.f);
	TestTrue(TEXT("Nacht: Mond"), Night.bMoon);
	TestEqual(TEXT("Nacht: Mondlicht"), Night.LightLux, Params.MoonLux, 1e-4f);
	// NA-M6: Mondlauf - kurz nach der Daemmerung tief, um Mitternacht hoeher (begrenzt)
	{
		const FMilSceneLookState Early = MilSim::SceneLook::Evaluate(Params, 21.f, 0.f, 0.f);
		const FMilSceneLookState Midnight = MilSim::SceneLook::Evaluate(Params, 0.f, 0.f, 0.f);
		if (Early.bMoon && Midnight.bMoon)
		{
			TestTrue(TEXT("Mond steigt zur Mitternacht"), -Midnight.LightRotation.Pitch >= -Early.LightRotation.Pitch);
			TestTrue(TEXT("Mond nicht ueber der Grenze"), -Midnight.LightRotation.Pitch <= Params.MoonElevation + 0.1f);
			TestTrue(TEXT("Mond nicht unter der Mindesthoehe"), -Early.LightRotation.Pitch >= Params.MoonMinElevation - 0.1f);
		}
	}
	TestEqual(TEXT("Nacht: Nachtbelichtung"), Night.EV100, Params.NightEV100, 1e-4f);
	TestTrue(TEXT("Nacht: Mond scheint von oben"), Night.LightRotation.Vector().Z < -0.4f);
	TestTrue(TEXT("Nacht: blaeulicher Weissabgleich"), Night.WhiteBalance < Noon.WhiteBalance);

	// 6) Ueber den Tag in 5-Minuten-Schritten: kein harter Sprung der Belichtung, auch nicht beim Wechsel auf den Mond
	// (in der Daemmerung aendert sich das Licht schnell - aber in fuenf Minuten nicht um mehr als anderthalb Blenden)
	float Previous = Evaluate(Params, 0.f, 0.f, 0.f).EV100;
	float MaxJump = 0.f;
	for (int32 Minute = 5; Minute <= 24 * 60; Minute += 5)
	{
		const float EV = Evaluate(Params, Minute / 60.f, 0.f, 0.f).EV100;
		MaxJump = FMath::Max(MaxJump, FMath::Abs(EV - Previous));
		Previous = EV;
	}
	TestTrue(FString::Printf(TEXT("keine harten Spruenge der Belichtung (groesster %.2f Blenden)"), MaxJump), MaxJump < 1.5f);
	return true;
}

// FM-0: das Szenenbild in einer Spielwelt (ohne Rendering pruefbar: es werden nur Engine-Objekte gestellt)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSceneLookWorldTest, "MilSim.Game.Integration.SceneLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSceneLookWorldTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilSceneLookSubsystem* Look = World ? World->GetSubsystem<UMilSceneLookSubsystem>() : nullptr;
		if (!Look || !World->HasBegunPlay())
		{
			return false;
		}
		if (!TestTrue(TEXT("Szenenbild aktiv"), Look->IsActive()))
		{
			return true;
		}
		// Eigenes, bewegliches Licht; das Licht der Karte ist aus
		ADirectionalLight* Light = Look->GetLight();
		TestTrue(TEXT("eigenes Licht beweglich"), Light && Light->GetLightComponent()->Mobility == EComponentMobility::Movable);
		int32 MapLightsOn = 0;
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			if (*It != Light && It->GetLightComponent()->IsVisible())
			{
				++MapLightsOn;
			}
		}
		TestEqual(TEXT("Lichter der Karte abgeschaltet"), MapLightsOn, 0);

		// Werte des Szenarios (Standard: Mittag, trocken)
		const FMilSceneLookParams& Params = GetDefault<UMilSimSettings>()->SceneLook;
		const FMilSceneLookState Expected = MilSim::SceneLook::Evaluate(Params, Look->GetHourOfDay(), Look->GetPrecipitation(), Look->GetFog());
		TestEqual(TEXT("Lichtrichtung wie gerechnet"), Light->GetActorRotation().Pitch, Expected.LightRotation.Pitch, 0.1);
		TestEqual(TEXT("Lichtstaerke wie gerechnet"), Light->GetLightComponent()->Intensity, Expected.LightLux, 1.f);
		const FPostProcessSettings& Post = Look->GetPostProcess()->Settings;
		TestTrue(TEXT("feste Belichtung"), Post.bOverride_AutoExposureMethod && Post.AutoExposureMethod == EAutoExposureMethod::AEM_Manual);
		TestEqual(TEXT("Belichtung wie gerechnet"), Post.AutoExposureBias, Expected.ExposureBias, 1e-3f);
		TestTrue(TEXT("Nachbearbeitung gilt ueberall"), Look->GetPostProcess()->bUnbound);

		// Vorgabe: Nebel am Abend
		Look->SetOverride(19.f, 0.f, 1.f);
		const FMilSceneLookState Foggy = MilSim::SceneLook::Evaluate(Params, 19.f, 0.f, 1.f);
		TestEqual(TEXT("Nebeldichte gesetzt"), Look->GetHeightFog()->GetComponent()->FogDensity, Foggy.FogDensity, 1e-5f);
		TestEqual(TEXT("Belichtung folgt"), Look->GetPostProcess()->Settings.AutoExposureBias, Foggy.ExposureBias, 1e-3f);
		TestEqual(TEXT("Lichtrichtung folgt"), Look->GetLight()->GetActorRotation().Yaw, Foggy.LightRotation.Yaw, 0.1);
		Look->ClearOverride();
		TestEqual(TEXT("zurueck auf das Szenario"), Look->GetPostProcess()->Settings.AutoExposureBias, Expected.ExposureBias, 1e-3f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

namespace
{
	// Mittlere Helligkeit (0..255, sRGB) eines Quadrats um einen Bildpunkt
	float SampleLevel(const TArray<FColor>& Bitmap, int32 Width, int32 Height, const FVector2D& At, int32 Radius)
	{
		double Sum = 0.0;
		int32 Count = 0;
		for (int32 y = FMath::RoundToInt(At.Y) - Radius; y <= FMath::RoundToInt(At.Y) + Radius; ++y)
		{
			for (int32 x = FMath::RoundToInt(At.X) - Radius; x <= FMath::RoundToInt(At.X) + Radius; ++x)
			{
				if (x >= 0 && y >= 0 && x < Width && y < Height)
				{
					const FColor& C = Bitmap[y * Width + x];
					Sum += (C.R + C.G + C.B) / 3.0;
					++Count;
				}
			}
		}
		return Count > 0 ? static_cast<float>(Sum / Count) : -1.f;
	}
}

// FM-0: Abnahmekarte Fotostudio MIT Rendering (Aufruf ueber Scripts/run_gfx.sh "MilSimPerf.Studio"). Je Lichtlage
// und Blick ein Bild nach Saved/Studio/<Lichtlage>_<Blick>.png, dazu Saved/Studio/studio.md mit Belichtung, Sicht und
// der gemessenen Helligkeit der Graukarte. Ohne Rendering uebersprungen.
//
// Pruefung: am Mittag liegt das 18-%-Feld der Graukarte im mittleren Helligkeitsbereich (sRGB 70..170) und die drei
// Felder sind der Reihe nach heller -> die feste Belichtung stimmt, nichts ist ausgebrannt oder abgesoffen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStudioShotsTest, "MilSimPerf.Studio",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

bool FMilStudioShotsTest::RunTest(const FString& Parameters)
{
	if (!UMilGraphicsProbeSubsystem::CanMeasure())
	{
		AddInfo(TEXT("uebersprungen: ohne Rendering (-NullRHI) gibt es keine Bilder - Aufruf ueber Scripts/run_gfx.sh"));
		return true;
	}
	if (!TestTrue(TEXT("Fotostudio geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_FM_Studio"))))
	{
		return false;
	}
	struct FState
	{
		int32 Light = 0;
		int32 View = 0;
		int32 Phase = 0;
		double Since = 0.0;
		bool bCaptured = false;
		TArray<FColor> Bitmap;
		int32 Width = 0;
		int32 Height = 0;
		FDelegateHandle Handle;
		FString Report;
		float NoonGrey = -1.f;
		float NoonWhite = -1.f;
		float NoonBlack = -1.f;
	};
	const TSharedRef<FState> State = MakeShared<FState>();
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Studio");
	IFileManager::Get().MakeDirectory(*Folder, true);
	State->Report = TEXT("# Fotostudio (FM-0)\n\n| Lichtlage | Blick | EV100 | Sicht km | Licht lx | weiss | grau 18 % | schwarz | Bild |\n|---|---|---|---|---|---|---|---|---|\n");
	State->Handle = UGameViewportClient::OnScreenshotCaptured().AddLambda([State](int32 InWidth, int32 InHeight, const TArray<FColor>& Colors)
	{
		State->Bitmap = Colors;
		State->Width = InWidth;
		State->Height = InHeight;
		State->bCaptured = true;
	});

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Folder]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		AMilStudioActor* Studio = AMilStudioActor::Find(World);
		UMilSceneLookSubsystem* Look = World ? World->GetSubsystem<UMilSceneLookSubsystem>() : nullptr;
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		if (!Studio || !Look || !Controller || !Studio->IsBuilt())
		{
			return false;
		}
		const double Now = FPlatformTime::Seconds();
		const bool bDone = State->Light >= Studio->Lights.Num();
		if (bDone)
		{
			UGameViewportClient::OnScreenshotCaptured().Remove(State->Handle);
			FFileHelper::SaveStringToFile(State->Report, *(Folder / TEXT("studio.md")), FFileHelper::EEncodingOptions::ForceUTF8);
			AddInfo(FString::Printf(TEXT("Bilder und Bericht: %s"), *Folder));
			TestTrue(TEXT("Fahrzeuge aufgestellt"), Studio->NumVehicles() > 0);
			TestTrue(FString::Printf(TEXT("Mittag: Mittelgrau im mittleren Bereich (%.0f)"), State->NoonGrey), State->NoonGrey >= 70.f && State->NoonGrey <= 170.f);
			TestTrue(FString::Printf(TEXT("Mittag: weiss > grau > schwarz (%.0f / %.0f / %.0f)"), State->NoonWhite, State->NoonGrey, State->NoonBlack),
				State->NoonWhite > State->NoonGrey && State->NoonGrey > State->NoonBlack);
			TestTrue(FString::Printf(TEXT("Mittag: weiss nicht ausgebrannt (%.0f)"), State->NoonWhite), State->NoonWhite < 252.f);
			Look->ClearOverride();
			return true;
		}
		switch (State->Phase)
		{
		case 0:
			GEngine->Exec(World, TEXT("t.IdleWhenNotForeground 0"));
			// Bedienoberflaeche aus, damit nur die Szene im Bild ist
			if (AHUD* Hud = Controller->GetHUD())
			{
				Hud->bShowHUD = false;
			}
			Studio->ApplyLight(State->Light);
			Studio->ApplyView(State->View);
			State->Since = Now;
			State->Phase = 1;
			return false;
		case 1:
			// Einschwingen: Himmelslicht, Lumen, Schatten, Wolken
			// (das erste Bild wartet laenger: Shader werden beim ersten Zeichnen uebersetzt)
			if (Now - State->Since < (State->Light == 0 && State->View == 0 ? 20.0 : State->View == 0 ? 6.0 : 3.0))
			{
				return false;
			}
			State->bCaptured = false;
			FScreenshotRequest::RequestScreenshot(false);
			State->Since = Now;
			State->Phase = 2;
			return false;
		default:
			break;
		}
		if (!State->bCaptured)
		{
			if (Now - State->Since > 20.0)
			{
				AddError(TEXT("Kein Bild erhalten"));
				UGameViewportClient::OnScreenshotCaptured().Remove(State->Handle);
				return true;
			}
			return false;
		}
		// Bild speichern und die Graukarte messen
		const FMilStudioLight& Light = Studio->Lights[State->Light];
		const FMilStudioView& View = Studio->Views[State->View];
		const FString Name = FString::Printf(TEXT("%d%d_%s_%s.png"), State->Light, State->View, *Light.Name, *View.Name.Replace(TEXT(" "), TEXT("")));
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(State->Width, State->Height, TArrayView64<const FColor>(State->Bitmap.GetData(), State->Bitmap.Num()), Png);
		FFileHelper::SaveArrayToFile(Png, *(Folder / Name));
		float Levels[3] = { -1.f, -1.f, -1.f };
		const FVector Card = Studio->GetGreyCardLocation();
		for (int32 k = 0; k < 3; ++k)
		{
			FVector2D Screen;
			const FVector Field = Card + Studio->GetActorRotation().RotateVector(FVector(0.f, (k - 1) * 300.f, 0.f));
			if (Controller->ProjectWorldLocationToScreen(Field, Screen, false))
			{
				// Bildschirm- und Bildgroesse koennen sich unterscheiden (Offscreen); auf die Bildgroesse umrechnen
				int32 ViewX = 0, ViewY = 0;
				Controller->GetViewportSize(ViewX, ViewY);
				const FVector2D Scale(ViewX > 0 ? double(State->Width) / ViewX : 1.0, ViewY > 0 ? double(State->Height) / ViewY : 1.0);
				Levels[k] = SampleLevel(State->Bitmap, State->Width, State->Height, Screen * Scale, View.Distance <= 6000.f ? 6 : 1);
			}
		}
		const FMilSceneLookState& Look2 = Look->GetState();
		State->Report += FString::Printf(TEXT("| %s | %s | %.2f | %.2f | %.3g | %.0f | %.0f | %.0f | %s |\n"), *Light.Name, *View.Name, Look2.EV100,
			Look2.VisibilityKm, Look2.LightLux, Levels[0], Levels[1], Levels[2], *Name);
		if (State->Light == 0 && State->View == 0)
		{
			State->NoonWhite = Levels[0];
			State->NoonGrey = Levels[1];
			State->NoonBlack = Levels[2];
		}
		// Naechster Blick, nach dem letzten Blick die naechste Lichtlage
		State->Phase = 0;
		if (++State->View >= Studio->Views.Num())
		{
			State->View = 0;
			++State->Light;
		}
		return false;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
