#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilFx.h"
#include "MilCombatSubsystem.h"
#include "MilVehicleStore.h"
#include "MilFxSubsystem.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

// Kapitel FX (FX-M1): Zeichnet die Teilchen des Effektsystems - je Instanzensatz (additiv, durchscheinend, Truemmer)
// ein Zeichenaufruf. Flaechen werden auf der CPU zur Kamera gedreht. Keine Kollision, kein Schatten.
UCLASS(NotPlaceable, Transient)
class MILSIMGAME_API AMilFxActor : public AActor
{
	GENERATED_BODY()

public:
	AMilFxActor();
	void Setup(const UMilFxCatalog& Catalog);
	// Teilchen zeichnen; CameraLocation fuer die Ausrichtung der Flaechen
	void Render(TConstArrayView<MilSim::Fx::FParticle> Particles, const FVector& CameraLocation);
	// Lichter (FX-M6): Ort, Farbe x Staerke, Radius; ueberzaehlige werden ausgeschaltet
	struct FLightSlot { FVector Location; FLinearColor Color; float Intensity; float Radius; };
	void RenderLights(TConstArrayView<FLightSlot> Lights);
	int32 NumInstances(EMilFxLayer Layer) const;
	static constexpr int32 NumCustomData = 6;	// R, G, B, A, Seed, Form
	static constexpr int32 MaxLights = 8;

private:
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Sets;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UPointLightComponent>> Lights;
	// Arbeitsfelder je Satz (wiederverwendet)
	TArray<FTransform> Transforms[3];
	TArray<float> Data[3];
	int32 Used[3] = { 0, 0, 0 };
};

// Kapitel FX: Effektsystem. Laeuft im Bildtakt (Darstellung, nicht Simulation) und haelt den Teilchenpool.
// Effekte entstehen ueber Play (Schluessel aus dem Katalog) - aus Ereignissen der Simulation (FX-M2 ff.) oder
// ueber die Konsole (MilSim.Fx.Play <Schluessel> [Groesse]).
UCLASS()
class MILSIMGAME_API UMilFxSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// Effekt ausloesen. Liefert die Zahl der Teilchen (0 = kein Katalog, unbekannter Schluessel, zu weit weg,
	// Zufall der Chance oder Budget erschoepft).
	int32 Play(FName Key, const FVector& At, const FVector& Direction = FVector::UpVector, float Scale = 1.f,
		const FVector& InheritVelocity = FVector::ZeroVector, float Opacity = 1.f);
	// FX-M5: laufende Quellen (Gebaeudebrand, Fahrzeugwracks, Nebelwolken) - alle EmitInterval s nachgeloest
	static constexpr float EmitInterval = 0.2f;
	static constexpr float WreckFireSeconds = 150.f;
	static constexpr float WreckSmokeSeconds = 600.f;
	int32 NumTrackedWrecks() const { return WreckAge.Num(); }
	// Laufende Quellen ein Stueck weiter (Bildtakt; Tests rufen es direkt)
	void EmitContinuous(float Seconds);
	// Leuchtspur bzw. Geschoss mit fester Bahn: Teilchen des Effekts Key fliegen von From mit Velocity fuer Seconds
	int32 PlayTracer(FName Key, const FVector& From, const FVector& Velocity, float Seconds);

	const UMilFxCatalog* GetCatalog() const { return Catalog; }
	// Katalog vorhanden (laedt ihn beim ersten Aufruf) und Effekte eingeschaltet
	bool IsActive();
	// Ereignisse der Simulation (FX-M2 bis FX-M4)
	void HandleShots(TConstArrayView<UMilCombatSubsystem::FFxShot> Shots);
	void HandleExplosion(const FVector& Location, float Radius);
	void HandleShellLaunched(const FVector& Muzzle, const FVector& Aim);
	const MilSim::Fx::FPool& GetPool() const { return Pool; }
	// Effekte, die seit dem Start ausgeloest wurden (Tests, Messung)
	int32 NumPlayed() const { return Played; }
	// Kamera fuer Ausduennung und Ausrichtung; ohne Spieler (Tests) gilt "keine Kamera" = nichts ausduennen
	bool GetCameraLocation(FVector& OutLocation) const;
	// Teilchen ein Bild weiter rechnen und zeichnen (Tests rufen das ohne Bildtakt)
	void Advance(float DeltaSeconds);

private:
	UPROPERTY(Transient) TObjectPtr<const UMilFxCatalog> Catalog;
	UPROPERTY(Transient) TObjectPtr<AMilFxActor> Actor;
	MilSim::Fx::FPool Pool;
	FRandomStream Random = FRandomStream(1234);
	int32 Played = 0;
	bool bCatalogTried = false;
	bool EnsureCatalog();
	FDelegateHandle ShotsHandle, ExplosionHandle, LaunchHandle;
	bool EnsureActor();
	float EmitAccumulator = 0.f;
	TMap<FMilVehicleId, float> WreckAge;
	bool bWrecksScanned = false;
	// Lichter (FX-M6)
	struct FLight { FVector Location; FLinearColor Color; float Intensity; float Radius; float Age; float Seconds; };
	TArray<FLight> ActiveLights;
};
