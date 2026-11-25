#pragma once

#include "CoreMinimal.h"
#include "MilPerception.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilSceneLook.h"
#include "MilSceneLookSubsystem.generated.h"

class ADirectionalLight;
class ASkyLight;
class ASkyAtmosphere;
class AExponentialHeightFog;
class AVolumetricCloud;
class APostProcessVolume;

// Szenenbild (FM-0, docs/CONCEPT_MODELS.md §5): setzt in jeder Spielwelt Sonne bzw. Mond, Himmel, Dunst, Wolken
// und eine feste Belichtung aus Tageszeit und Wetter des Szenarios (FMilScenarioOptions). Gerechnet wird in
// MilSim::SceneLook::Evaluate (rein, getestet); hier werden nur die Engine-Objekte gestellt.
//
// Die Karte bringt ihre Lichter mit (Python-Skripte: Sonne, SkyAtmosphere, SkyLight). Damit jede Karte gleich
// aussieht und das Licht beweglich ist, schaltet das Subsystem diese ab und stellt einen eigenen Satz auf
// (alles beweglich, Himmelslicht in Echtzeit erfasst).
//
// Nur Darstellung: kein Wert erreicht die Simulation. Ausgeschaltet ueber UMilSimSettings::bApplySceneLook.
// Konsole: MilSim.Look.Time <Stunde>, MilSim.Look.Weather <Niederschlag> <Nebel>, MilSim.Look.Reset,
// MilSim.Look.Show.
UCLASS()
class MILSIMGAME_API UMilSceneLookSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// Tageszeit und Wetter fest vorgeben (Fotostudio, Konsole); sonst gelten die Optionen des Szenarios
	void SetOverride(float HourOfDay, float Precipitation, float Fog);
	void ClearOverride();
	bool HasOverride() const { return bOverride; }

	// Sofort neu rechnen und anwenden (sonst geschieht das, sobald sich die Eingaben aendern)
	void Refresh();

	// Zuletzt angewendeter Zustand und seine Eingaben
	const FMilSceneLookState& GetState() const { return State; }
	bool IsActive() const { return bActive; }
	float GetHourOfDay() const { return Inputs.X; }
	float GetPrecipitation() const { return Inputs.Y; }
	float GetFog() const { return Inputs.Z; }

	// NA-M6: Bildfilter Nachtsicht bzw. Waermebild (nur Darstellung, PLATZHALTER ohne eigenes Material: Restlicht =
	// gruen, aufgehellt, Koernung; Waermebild = grau, kontrastreich, aufgehellt - heisse Ziele hebt es noch nicht hervor).
	// None = normales Bild. Konsole MilSim.Look.Filter 0|1|2, im Spiel Taste L (nur mit Geraet in der Auswahl).
	void SetViewFilter(EMilNightDevice Filter);
	EMilNightDevice GetViewFilter() const { return ViewFilter; }
	// NA-Rest: echtes Waermebild - das Material M_PP_Thermal macht das Gelaende dunkel und alles mit Custom-Stencil hell.
	// Die Darstellung schreibt Soldaten (warm) und Fahrzeuge (nach ihrer Waermesignatur) in den Stencil, solange der
	// Filter an ist. Stencil 0 = aus.
	bool IsThermalView() const { return ViewFilter == EMilNightDevice::Thermal; }
	static constexpr int32 SoldierStencil = 200;
	static constexpr int32 DeadStencil = 30;
	static int32 VehicleStencil(float Heat, bool bDestroyed);
	static void ApplyThermalStencil(AActor* Actor, int32 Stencil);
	static void ApplyThermalStencil(class UPrimitiveComponent* Component, int32 Stencil);

	// Die eigenen Engine-Objekte (fuer Tests)
	ADirectionalLight* GetLight() const { return Light; }
	AExponentialHeightFog* GetHeightFog() const { return HeightFog; }
	APostProcessVolume* GetPostProcess() const { return PostProcess; }
	AVolumetricCloud* GetClouds() const { return Clouds; }

private:
	void SetUp();
	FVector ReadInputs() const;
	void Apply();

	UPROPERTY(Transient) TObjectPtr<ADirectionalLight> Light;
	UPROPERTY(Transient) TObjectPtr<ASkyLight> SkyLight;
	UPROPERTY(Transient) TObjectPtr<ASkyAtmosphere> Atmosphere;
	UPROPERTY(Transient) TObjectPtr<AExponentialHeightFog> HeightFog;
	UPROPERTY(Transient) TObjectPtr<AVolumetricCloud> Clouds;
	UPROPERTY(Transient) TObjectPtr<APostProcessVolume> PostProcess;

	FMilSceneLookState State;
	// Stunde, Niederschlag, Nebel der letzten Anwendung (X, Y, Z)
	FVector Inputs = FVector(-1.f);
	FVector OverrideInputs = FVector::ZeroVector;
	bool bOverride = false;
	bool bActive = false;
	EMilNightDevice ViewFilter = EMilNightDevice::None;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> ThermalMaterial;	// NA-Rest
	float SinceCheck = 0.f;
};
