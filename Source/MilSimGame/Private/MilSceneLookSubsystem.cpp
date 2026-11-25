#include "MilSceneLookSubsystem.h"

#include "MilScenarioSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// Wie oft die Eingaben (Szenario-Optionen) geprueft werden. Sie aendern sich selten - im Menue oder per Konsole.
	constexpr float CheckInterval = 1.f;

	template <typename TActor>
	TActor* SpawnMovable(UWorld& World, const FVector& Location, const TCHAR* Label)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Params.bDeferConstruction = true;
		TActor* Actor = World.SpawnActor<TActor>(TActor::StaticClass(), FTransform(Location), Params);
		if (!Actor)
		{
			return nullptr;
		}
		if (USceneComponent* Root = Actor->GetRootComponent())
		{
			Root->SetMobility(EComponentMobility::Movable);
		}
		Actor->FinishSpawning(FTransform(Location));
#if WITH_EDITOR
		Actor->SetActorLabel(Label);
#endif
		return Actor;
	}
}

bool UMilSceneLookSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UMilSceneLookSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMilSceneLookSubsystem, STATGROUP_Tickables);
}

void UMilSceneLookSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!GetDefault<UMilSimSettings>()->bApplySceneLook)
	{
		return;
	}
	SetUp();
	Refresh();
}

void UMilSceneLookSubsystem::SetUp()
{
	UWorld* World = GetWorld();
	if (!World || bActive)
	{
		return;
	}
	// Hoehe des Bodens: die erste Startposition, sonst 0. Der Dunst nimmt nach oben ab und beginnt dort.
	float GroundZ = 0.f;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		GroundZ = It->GetActorLocation().Z;
		break;
	}

	// Lichter der Karte abschalten: Sie sind ortsfest (nicht drehbar) und je Karte verschieden eingestellt
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		It->GetLightComponent()->SetVisibility(false);
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		It->GetLightComponent()->SetVisibility(false);
	}

	Light = SpawnMovable<ADirectionalLight>(*World, FVector(0.f, 0.f, GroundZ + 100000.f), TEXT("MilSceneLook_Light"));
	if (Light)
	{
		UDirectionalLightComponent* Component = CastChecked<UDirectionalLightComponent>(Light->GetLightComponent());
		Component->SetAtmosphereSunLight(true);
		Component->SetCastShadows(true);
	}
	SkyLight = SpawnMovable<ASkyLight>(*World, FVector(0.f, 0.f, GroundZ + 2000.f), TEXT("MilSceneLook_SkyLight"));
	if (SkyLight)
	{
		USkyLightComponent* Component = SkyLight->GetLightComponent();
		Component->bRealTimeCapture = true;
		Component->MarkRenderStateDirty();
	}
	// Die Atmosphere der Karte genuegt (sie hat keine zustandsabhaengigen Werte); fehlt sie, kommt eine eigene
	for (TActorIterator<ASkyAtmosphere> It(World); It; ++It)
	{
		Atmosphere = *It;
		break;
	}
	if (!Atmosphere)
	{
		Atmosphere = SpawnMovable<ASkyAtmosphere>(*World, FVector::ZeroVector, TEXT("MilSceneLook_Atmosphere"));
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		HeightFog = *It;
		break;
	}
	if (!HeightFog)
	{
		HeightFog = SpawnMovable<AExponentialHeightFog>(*World, FVector(0.f, 0.f, GroundZ), TEXT("MilSceneLook_HeightFog"));
	}
	if (HeightFog)
	{
		UExponentialHeightFogComponent* Fog = HeightFog->GetComponent();
		// Farbe des Dunstes allein aus dem Himmel (SkyAtmosphere), damit sie zur festen Belichtung passt: ein fester
		// Farbwert waere bei EV 15 schwarz und bei Nacht zu hell.
		Fog->SetFogInscatteringColor(FLinearColor::Black);
		Fog->SetDirectionalInscatteringColor(FLinearColor::Black);
		Fog->SetVolumetricFog(true);
	}
	if (GetDefault<UMilSimSettings>()->SceneLook.bVolumetricClouds)
	{
		for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
		{
			Clouds = *It;
			break;
		}
		if (!Clouds)
		{
			Clouds = SpawnMovable<AVolumetricCloud>(*World, FVector::ZeroVector, TEXT("MilSceneLook_Clouds"));
		}
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	PostProcess = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity, Params);
	if (PostProcess)
	{
		PostProcess->bUnbound = true;
		// Ueber gewoehnlichen Volumen der Karte: die Belichtung soll ueberall die des Szenenbilds sein
		PostProcess->Priority = 100.f;
#if WITH_EDITOR
		PostProcess->SetActorLabel(TEXT("MilSceneLook_PostProcess"));
#endif
	}
	bActive = Light && SkyLight && HeightFog && PostProcess;
	UE_CLOG(!bActive, LogMilSim, Warning, TEXT("Szenenbild: nicht alle Engine-Objekte konnten erzeugt werden."));
}

FVector UMilSceneLookSubsystem::ReadInputs() const
{
	if (bOverride)
	{
		return OverrideInputs;
	}
	if (const UMilScenarioSubsystem* Scenario = GetWorld() ? GetWorld()->GetSubsystem<UMilScenarioSubsystem>() : nullptr)
	{
		const FMilScenarioOptions& Options = Scenario->GetSetup().Options;
		return FVector(Options.HourOfDay, Options.Precipitation, Options.Fog);
	}
	return FVector(12.f, 0.f, 0.f);
}

void UMilSceneLookSubsystem::Tick(float DeltaTime)
{
	if (!bActive)
	{
		return;
	}
	SinceCheck += DeltaTime;
	if (SinceCheck < CheckInterval)
	{
		return;
	}
	SinceCheck = 0.f;
	if (!ReadInputs().Equals(Inputs, 1e-3f))
	{
		Refresh();
	}
}

void UMilSceneLookSubsystem::SetOverride(float HourOfDay, float Precipitation, float Fog)
{
	OverrideInputs = FVector(HourOfDay, FMath::Clamp(Precipitation, 0.f, 1.f), FMath::Clamp(Fog, 0.f, 1.f));
	bOverride = true;
	Refresh();
}

void UMilSceneLookSubsystem::ClearOverride()
{
	bOverride = false;
	Refresh();
}

void UMilSceneLookSubsystem::Refresh()
{
	if (!bActive)
	{
		return;
	}
	Inputs = ReadInputs();
	State = MilSim::SceneLook::Evaluate(GetDefault<UMilSimSettings>()->SceneLook, Inputs.X, Inputs.Y, Inputs.Z);
	Apply();
	UE_LOG(LogMilSim, Log, TEXT("Szenenbild %.1f Uhr, Niederschlag %.2f, Nebel %.2f: %s"), Inputs.X, Inputs.Y, Inputs.Z,
		*MilSim::SceneLook::Describe(State));
}

void UMilSceneLookSubsystem::SetViewFilter(EMilNightDevice Filter)
{
	if (ViewFilter == Filter)
	{
		return;
	}
	ViewFilter = Filter;
	if (bActive)
	{
		Apply();
	}
	UE_LOG(LogMilSim, Log, TEXT("Bildfilter: %s"), Filter == EMilNightDevice::Thermal ? TEXT("Waermebild")
		: Filter == EMilNightDevice::Intensifier ? TEXT("Restlichtverstaerker") : TEXT("aus"));
}

int32 UMilSceneLookSubsystem::VehicleStencil(float Heat, bool bDestroyed)
{
	// Stufen statt jedes Zwischenwerts: der Stencil wird nur bei einer Aenderung neu gesetzt
	return bDestroyed ? DeadStencil : 60 + 15 * FMath::RoundToInt32(13.f * FMath::Clamp(Heat, 0.f, 1.f));
}

void UMilSceneLookSubsystem::ApplyThermalStencil(UPrimitiveComponent* Component, int32 Stencil)
{
	if (!Component)
	{
		return;
	}
	const bool bOn = Stencil > 0;
	if (Component->bRenderCustomDepth != bOn)
	{
		Component->SetRenderCustomDepth(bOn);
	}
	if (bOn && Component->CustomDepthStencilValue != Stencil)
	{
		Component->SetCustomDepthStencilValue(Stencil);
	}
}

void UMilSceneLookSubsystem::ApplyThermalStencil(AActor* Actor, int32 Stencil)
{
	if (Actor)
	{
		Actor->ForEachComponent<UPrimitiveComponent>(true, [Stencil](UPrimitiveComponent* Component)
		{
			ApplyThermalStencil(Component, Stencil);
		});
	}
}

void UMilSceneLookSubsystem::Apply()
{
	if (Light)
	{
		Light->SetActorRotation(State.LightRotation);
		Light->GetLightComponent()->SetIntensity(State.LightLux);
	}
	if (SkyLight)
	{
		// Echtzeit-Erfassung: das Himmelslicht folgt dem Himmel von selbst
		SkyLight->GetLightComponent()->RecaptureSky();
	}
	if (HeightFog)
	{
		UExponentialHeightFogComponent* Fog = HeightFog->GetComponent();
		Fog->SetFogDensity(State.FogDensity);
		Fog->SetFogHeightFalloff(State.FogHeightFalloff);
	}
	if (PostProcess)
	{
		FPostProcessSettings& S = PostProcess->Settings;
		S.bOverride_AutoExposureMethod = true;
		S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
		S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		S.AutoExposureApplyPhysicalCameraExposure = false;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = State.ExposureBias;
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(1.f, 1.f, 1.f, State.Saturation);
		S.bOverride_WhiteTemp = true;
		S.WhiteTemp = State.WhiteBalance;
		// NA-M6: Bildfilter Nachtsicht/Waermebild ueber das Szenenbild
		const bool bFilter = ViewFilter != EMilNightDevice::None;
		S.bOverride_ColorGain = bFilter;
		S.bOverride_ColorContrast = bFilter;
		S.bOverride_FilmGrainIntensity = bFilter;
		S.bOverride_VignetteIntensity = bFilter;
		if (ViewFilter == EMilNightDevice::Intensifier)
		{
			S.AutoExposureBias = State.ExposureBias + 3.f;	// Restlicht verstaerkt
			S.ColorSaturation = FVector4(1.f, 1.f, 1.f, 0.f);
			S.ColorGain = FVector4(0.35f, 1.15f, 0.4f, 1.f);
			S.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.1f);
			S.FilmGrainIntensity = 0.45f;
			S.VignetteIntensity = 0.9f;
		}
		// NA-Rest: Waermebild-Material als Blendable (nur solange der Filter an ist)
		if (!ThermalMaterial)
		{
			ThermalMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MilSim/Materials/M_PP_Thermal.M_PP_Thermal"));
		}
		if (ThermalMaterial)
		{
			S.WeightedBlendables.Array.RemoveAll([this](const FWeightedBlendable& B) { return B.Object == ThermalMaterial; });
			if (ViewFilter == EMilNightDevice::Thermal)
			{
				S.WeightedBlendables.Array.Add(FWeightedBlendable(1.f, ThermalMaterial));
			}
		}
		if (ViewFilter == EMilNightDevice::Thermal)
		{
			S.AutoExposureBias = State.ExposureBias + 4.f;
			S.ColorSaturation = FVector4(1.f, 1.f, 1.f, 0.f);
			S.ColorGain = FVector4(1.f, 1.f, 1.f, 1.f);
			S.ColorContrast = FVector4(1.f, 1.f, 1.f, 1.6f);
			S.FilmGrainIntensity = 0.2f;
			S.VignetteIntensity = 0.5f;
		}
	}
	// Werte fuer die Werkstoffe (FM-1): eine Sammlung fuer alle Materialien, kein Wert je Objekt
	if (UMaterialParameterCollection* Collection = GetDefault<UMilSimSettings>()->SceneParameters.LoadSynchronous())
	{
		if (UMaterialParameterCollectionInstance* Instance = GetWorld()->GetParameterCollectionInstance(Collection))
		{
			Instance->SetScalarParameterValue(TEXT("Wetness"), State.Wetness);
			Instance->SetScalarParameterValue(TEXT("Night"), State.bMoon ? 1.f : 0.f);
		}
	}
}

// ------------------------------------------------------------------------------------------------ Konsolenbefehle

namespace
{
	UMilSceneLookSubsystem* FindLook(UWorld* World)
	{
		UMilSceneLookSubsystem* Look = World ? World->GetSubsystem<UMilSceneLookSubsystem>() : nullptr;
		if (!Look || !Look->IsActive())
		{
			UE_LOG(LogMilSim, Warning, TEXT("Szenenbild: nur im laufenden Spiel (und mit bApplySceneLook)."));
			return nullptr;
		}
		return Look;
	}
}

static FAutoConsoleCommandWithWorldAndArgs GMilLookTimeCommand(
	TEXT("MilSim.Look.Time"),
	TEXT("Tageszeit des Szenenbilds vorgeben (nur Darstellung): MilSim.Look.Time <Stunde 0..24>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UMilSceneLookSubsystem* Look = FindLook(World); Look && Args.Num() >= 1)
		{
			Look->SetOverride(FCString::Atof(*Args[0]), Look->GetPrecipitation(), Look->GetFog());
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GMilLookWeatherCommand(
	TEXT("MilSim.Look.Weather"),
	TEXT("Wetter des Szenenbilds vorgeben (nur Darstellung): MilSim.Look.Weather <Niederschlag 0..1> <Nebel 0..1>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UMilSceneLookSubsystem* Look = FindLook(World); Look && Args.Num() >= 2)
		{
			Look->SetOverride(Look->GetHourOfDay(), FCString::Atof(*Args[0]), FCString::Atof(*Args[1]));
		}
	}));

static FAutoConsoleCommandWithWorld GMilLookResetCommand(
	TEXT("MilSim.Look.Reset"),
	TEXT("Szenenbild wieder aus Tageszeit und Wetter des Szenarios."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (UMilSceneLookSubsystem* Look = FindLook(World))
		{
			Look->ClearOverride();
		}
	}));

static FAutoConsoleCommandWithWorld GMilLookShowCommand(
	TEXT("MilSim.Look.Show"),
	TEXT("Aktuelles Szenenbild ins Log schreiben."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (const UMilSceneLookSubsystem* Look = FindLook(World))
		{
			UE_LOG(LogMilSim, Log, TEXT("Szenenbild%s %.1f Uhr, Niederschlag %.2f, Nebel %.2f: %s"), Look->HasOverride() ? TEXT(" (vorgegeben)") : TEXT(""),
				Look->GetHourOfDay(), Look->GetPrecipitation(), Look->GetFog(), *MilSim::SceneLook::Describe(Look->GetState()));
		}
	}));

// NA-M6: Bildfilter von der Konsole (0 aus, 1 Restlichtverstaerker, 2 Waermebild)
static FAutoConsoleCommandWithWorldAndArgs GMilLookFilterCommand(
	TEXT("MilSim.Look.Filter"),
	TEXT("Bildfilter: 0 aus, 1 Restlichtverstaerker, 2 Waermebild (nur Darstellung, NA-M6)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UMilSceneLookSubsystem* Look = World ? World->GetSubsystem<UMilSceneLookSubsystem>() : nullptr)
		{
			Look->SetViewFilter(static_cast<EMilNightDevice>(FMath::Clamp(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0, 0, 2)));
		}
	}));
