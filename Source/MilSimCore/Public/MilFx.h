#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataAsset.h"
#include "MilFx.generated.h"

class UStaticMesh;
class UMaterialInterface;

// Kapitel FX (docs/CONCEPT_EFFECTS.md): Effekte als Daten. Ein Effekt besteht aus Emittern; jeder Emitter setzt
// beim Ausloesen eine Zahl von Teilchen frei, die danach nur noch fliegen, wachsen und verblassen. Reine Darstellung.

// Instanzensatz, in dem ein Teilchen gezeichnet wird
UENUM(BlueprintType)
enum class EMilFxLayer : uint8
{
	Additive,		// leuchtet: Muendungsfeuer, Feuerball, Flammen, Leuchtspur, Funken
	Translucent,	// deckt: Rauch, Staub, Spritzwasser
	Debris,			// undurchsichtige Truemmerstuecke
};

// Form der Flaeche
UENUM(BlueprintType)
enum class EMilFxShape : uint8
{
	Soft,		// weiche, runde Flaeche zur Kamera
	Streak,		// Streifen entlang der Flugrichtung (Leuchtspur, Funken)
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilFxEmitter
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") EMilFxLayer Layer = EMilFxLayer::Additive;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") EMilFxShape Shape = EMilFxShape::Soft;
	// Zahl der Teilchen (gleichverteilt); waechst mit der Wurzel der Effektgroesse, wenn bCountScales
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") int32 CountMin = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") int32 CountMax = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") bool bCountScales = false;
	// Lebensdauer in s
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float LifeMin = 0.1f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float LifeMax = 0.1f;
	// Verzoegerung nach dem Ausloesen in s (Rauch nach dem Feuerball)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float Delay = 0.f;
	// Startgeschwindigkeit in cm/s (mal Effektgroesse, wenn bSpeedScales) im Kegel um die Richtung
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float SpeedMin = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float SpeedMax = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") bool bSpeedScales = true;
	// halber Oeffnungswinkel in Grad (180 = in alle Richtungen)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float ConeDegrees = 0.f;
	// Startpunkte in einer Kugel mit diesem Radius in cm (mal Effektgroesse)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float SpawnRadius = 0.f;
	// Start auf dieser Hoehe ueber dem Ausloeseort in cm (mal Effektgroesse)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float SpawnHeight = 0.f;
	// Groesse (Kantenlaenge der Flaeche bzw. Breite des Streifens) in cm am Anfang und am Ende (mal Effektgroesse)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float SizeStart = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float SizeEnd = 10.f;
	// Groessenstreuung je Teilchen (0..1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float SizeJitter = 0.f;
	// Farbe am Anfang und am Ende; A = Deckkraft bzw. Leuchtstaerke. Werte ueber 1 leuchten heller.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") FLinearColor ColorStart = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") FLinearColor ColorEnd = FLinearColor(1.f, 1.f, 1.f, 0.f);
	// Anteil der Lebenszeit, ueber den das Teilchen einblendet (weiches Erscheinen von Rauch)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float FadeIn = 0.f;
	// Schwerkraft als Anteil von 9,81 m/s^2 (negativ = Auftrieb)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float Gravity = 0.f;
	// Luftwiderstand je s (Anteil der Geschwindigkeit)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float Drag = 0.f;
	// Anteil des Windes, der das Teilchen mitnimmt
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float Wind = 0.f;
	// Streifen: Laenge = Geschwindigkeit x Stretch (s), mindestens die Groesse
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float Stretch = 0.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilFxEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") FName Key;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") TArray<FMilFxEmitter> Emitters;
	// Wahrscheinlichkeit, dass der Effekt ueberhaupt entsteht (Leuchtspur: jeder fuenfte Schuss)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float Chance = 1.f;
	// Ab dieser Entfernung zur Kamera entsteht der Effekt nicht (cm, mal Effektgroesse); 0 = immer
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float MaxDistance = 0.f;
	// Licht (FX-M6): Staerke (0 = keins), Radius in cm (mal Effektgroesse), Dauer in s, Farbe
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float LightIntensity = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float LightRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float LightSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") FLinearColor LightColor = FLinearColor(1.f, 0.6f, 0.25f);
};

// Waffenklasse -> Muendungsfeuer, Leuchtspur, Einschlag (Effektschluessel; leer = keiner)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilFxWeapon
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx", meta = (Categories = "MilSim.WeaponClass")) FGameplayTag WeaponClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") FName Muzzle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") FName Tracer;
	// Groesse des Muendungsfeuers (1 = wie in den Daten des Effekts)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float MuzzleScale = 1.f;
	// Groesse des Einschlags (1 = Gewehrkugel)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") float ImpactScale = 1.f;
};

// Untergrund -> Einschlag (Effektschluessel)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilFxSurface
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx", meta = (Categories = "MilSim.Surface")) FGameplayTag Surface;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fx") FName Impact;
};

// Effektkatalog (angelegt von Scripts/Python/create_fx_content.py)
UCLASS(BlueprintType)
class MILSIMCORE_API UMilFxCatalog : public UDataAsset
{
	GENERATED_BODY()

public:
	// Flaeche (1 m, in der YZ-Ebene, Vorderseite +X) und Truemmerstueck
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") TSoftObjectPtr<UStaticMesh> QuadMesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") TSoftObjectPtr<UStaticMesh> DebrisMesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") TSoftObjectPtr<UMaterialInterface> AdditiveMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") TSoftObjectPtr<UMaterialInterface> TranslucentMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") TSoftObjectPtr<UMaterialInterface> DebrisMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") TArray<FMilFxEffect> Effects;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") TArray<FMilFxWeapon> Weapons;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") TArray<FMilFxSurface> Surfaces;
	// Rueckfall fuer Waffenklassen bzw. Untergruende ohne Eintrag
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") FMilFxWeapon DefaultWeapon;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") FName DefaultImpact;
	// Budget je Instanzensatz (Grafikstufe Hoch; Mittel und Niedrig skalieren es)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx") int32 MaxParticles = 6000;

	const FMilFxEffect* FindEffect(FName Key) const;
	const FMilFxWeapon& FindWeapon(const FGameplayTag& WeaponClass) const;
	FName FindImpact(const FGameplayTag& Surface) const;
};

namespace MilSim::Fx
{
	// Ein lebendes Teilchen. Kompakt gehalten: Tausende je Bild.
	struct FParticle
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Age = 0.f;			// < 0: noch verzoegert
		float Life = 1.f;
		float SizeStart = 10.f;
		float SizeEnd = 10.f;
		FLinearColor ColorStart = FLinearColor::White;
		FLinearColor ColorEnd = FLinearColor::White;
		float FadeIn = 0.f;
		float Gravity = 0.f;
		float Drag = 0.f;
		float Wind = 0.f;
		float Stretch = 0.f;
		float Seed = 0.f;			// 0..1, fuer die Rauschtextur
		EMilFxLayer Layer = EMilFxLayer::Additive;
		EMilFxShape Shape = EMilFxShape::Soft;
	};

	// Darstellungswerte eines Teilchens zum jetzigen Alter
	struct FLook
	{
		float Size = 0.f;		// Breite in cm
		float Length = 0.f;		// Streifen: Laenge in cm (sonst = Size)
		FLinearColor Color = FLinearColor::White;	// A = Deckkraft bzw. Leuchtstaerke
		bool bVisible = false;
	};

	MILSIMCORE_API FLook Evaluate(const FParticle& Particle);

	// Teilchenpool mit Budget je Instanzensatz
	class MILSIMCORE_API FPool
	{
	public:
		// Budget je Satz (Additive, Translucent, Debris)
		int32 MaxPerLayer = 6000;
		// Teilchen eines Effekts freisetzen. Scale: Groesse (1 = wie in den Daten), Direction: Hauptrichtung
		// (Muendung, Normale des Einschlags; Null = nach oben). Liefert die Zahl der freigesetzten Teilchen.
		// Opacity: Faktor auf Deckkraft bzw. Leuchtstaerke (Nebel nach Dichte, Brand nach Staerke)
		int32 Spawn(const FMilFxEffect& Effect, const FVector& At, const FVector& Direction, float Scale, FRandomStream& Random,
			const FVector& InheritVelocity = FVector::ZeroVector, float Opacity = 1.f);
		// Ein Teilchen direkt freisetzen (Leuchtspur mit fester Bahn); false bei vollem Satz
		bool Add(const FParticle& Particle);
		// Alter, Bewegung, Ablauf. Wind in cm/s.
		void Step(float DeltaSeconds, const FVector& Wind);
		void Reset() { Particles.Reset(); Dropped = 0; FMemory::Memzero(Counts, sizeof(Counts)); }

		TConstArrayView<FParticle> GetParticles() const { return Particles; }
		int32 Num() const { return Particles.Num(); }
		int32 NumIn(EMilFxLayer Layer) const { return Counts[static_cast<int32>(Layer)]; }
		// Teilchen, die wegen des Budgets nicht entstanden sind (seit Reset)
		int32 NumDropped() const { return Dropped; }

	private:
		TArray<FParticle> Particles;
		int32 Counts[3] = { 0, 0, 0 };
		int32 Dropped = 0;
	};
}
