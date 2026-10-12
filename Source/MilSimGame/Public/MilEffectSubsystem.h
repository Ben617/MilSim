#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilEffectSubsystem.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

// Explosionseffekt (E-M4, PLATZHALTER): kurzer Ring aus kleinen Wuerfeln, der sich bis zum Wirkungsradius ausdehnt und vergeht.
// Reine Darstellung (keine Simulation); echte Partikel/Geraeusche spaeter mit Assets.
UCLASS(NotPlaceable, Transient)
class MILSIMGAME_API AMilExplosionRingActor : public AActor
{
	GENERATED_BODY()

public:
	AMilExplosionRingActor();
	// Farbe von From nach To ueber InDuration (Explosion: gelb -> dunkelrot, 0,6 s; Signal E-M6: gruen, laenger)
	void Start(float InRadius, const FLinearColor& From = FLinearColor(1.f, 0.85f, 0.2f), const FLinearColor& To = FLinearColor(0.35f, 0.05f, 0.f),
		float InDuration = 0.6f);
	virtual void Tick(float DeltaSeconds) override;

	static constexpr int32 Segments = 24;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Ring;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Material;
	float Radius = 500.f;
	float Elapsed = 0.f;
	float Duration = 0.6f;
	FLinearColor ColorFrom, ColorTo;
	void UpdateRing(float Alpha);
};

// Leuchtkugel (E-M6, PLATZHALTER): helle Kugel mit Punktlicht, sinkt langsam und erlischt nach der Brenndauer
UCLASS(NotPlaceable, Transient)
class MILSIMGAME_API AMilFlareActor : public AActor
{
	GENERATED_BODY()

public:
	AMilFlareActor();
	void Start(float InRadius, float InSeconds);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ball;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Light;
	float Seconds = 20.f;
	float Elapsed = 0.f;
};

// Bindet sich an das Explosionsereignis des Kampfsystems und erzeugt die Effekte
UCLASS()
class MILSIMGAME_API UMilEffectSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	int32 NumEffectsSpawned() const { return EffectsSpawned; }

private:
	void HandleExplosion(const FVector& Location, float Radius);
	void HandleFlare(const FVector& Location, float Radius, float Seconds);
	void HandleSignal(const FVector& Location, float Seconds);
	// Debug (CVar MilSim.Debug.ShowImpacts): gruener Zylinder um die Einschlagstelle, gelber am Abschussort
	void HandleShellLaunched(const FVector& Muzzle, const FVector& Aim);
	void DrawImpactMarker(const FVector& Location, float Radius) const;
	FDelegateHandle ExplosionHandle, FlareHandle, SignalHandle, LaunchHandle;
	int32 EffectsSpawned = 0;
};
