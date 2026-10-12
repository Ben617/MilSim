#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilEffectSubsystem.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

// Explosionseffekt (E-M4, PLATZHALTER): kurzer Ring aus kleinen Wuerfeln, der sich bis zum Wirkungsradius ausdehnt und vergeht.
// Reine Darstellung (keine Simulation); echte Partikel/Geraeusche spaeter mit Assets.
UCLASS(NotPlaceable, Transient)
class MILSIMGAME_API AMilExplosionRingActor : public AActor
{
	GENERATED_BODY()

public:
	AMilExplosionRingActor();
	void Start(float InRadius);
	virtual void Tick(float DeltaSeconds) override;

	static constexpr float Duration = 0.6f;
	static constexpr int32 Segments = 24;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Ring;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Material;
	float Radius = 500.f;
	float Elapsed = 0.f;
	void UpdateRing(float Alpha);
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
	FDelegateHandle ExplosionHandle;
	int32 EffectsSpawned = 0;
};
