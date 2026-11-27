#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilGroundMarksSubsystem.generated.h"

class UInstancedStaticMeshComponent;

// Kapitel ZG (ZG-M3/M4, docs/CONCEPT_DESTRUCTION_TERRAIN.md): Spuren am Boden.
//
// - Krater (ZG-M3): Einschlaege mit Wirkungsradius >= LargeBlastRadius (ab Feldgeschuetz/105 mm, Bomben) hinterlassen
//   eine Mulde. Sie gibt Deckung (vier Deckungspunkte am Rand, geschuetzt nach aussen) und bremst Landfahrzeuge
//   (CraterSpeedFactor). Das Hoehenfeld bleibt unveraendert, Sichtlinien also auch. Kleinere Einschlaege hinterlassen
//   nur einen Brandfleck (Bild).
// - Fahrzeugspuren (ZG-M4): Landfahrzeuge hinterlassen je TrackStepCm Fahrt ein Spurstueck (Kette bzw. Reifen),
//   nicht auf Strasse und Wasser (nur Bild).
// Alles bleibt das ganze Gefecht; je Art eine Obergrenze, darueber ersetzt das neueste das aelteste. Im Spielstand.
UENUM()
enum class EMilGroundMarkKind : uint8
{
	Crater,
	Scorch,
	Track,
	Tire,
	Num UMETA(Hidden)
};

USTRUCT()
struct FMilGroundMark
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) EMilGroundMarkKind Kind = EMilGroundMarkKind::Scorch;
	UPROPERTY(SaveGame) FVector Location = FVector::ZeroVector;	// am Boden
	UPROPERTY(SaveGame) float Yaw = 0.f;
	UPROPERTY(SaveGame) FVector2D Size = FVector2D(100.f, 100.f);	// Krater/Fleck: Radius (X=Y); Spur: Laenge, Breite (cm)
};

USTRUCT()
struct FMilSavedGroundMarks
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) TArray<FMilGroundMark> Marks;
};

UCLASS()
class MILSIMGAME_API UMilGroundMarksSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMilGroundMarksSubsystem, STATGROUP_Tickables); }
	virtual void Tick(float DeltaTime) override;

	// Einschlag (vom Kampfsystem): Krater oder Brandfleck. Liefert die Art (Num = keine Spur, z. B. im Wasser)
	EMilGroundMarkKind HandleExplosion(const FVector& Location, float BlastRadius);
	// Groesse aus dem Wirkungsradius (rein)
	static float CraterRadius(float BlastRadius) { return FMath::Clamp(BlastRadius * 0.06f, 120.f, 600.f); }
	static float ScorchRadius(float BlastRadius) { return FMath::Clamp(BlastRadius * 0.1f, 40.f, 160.f); }

	// Landfahrzeug im Krater: Geschwindigkeitsfaktor (1 = kein Krater)
	float CraterSpeedFactor(const FVector& Location, bool bTracked) const;
	bool IsInCrater(const FVector& Location) const;

	// Fahrzeugspuren: Lage pruefen und ggf. ein Stueck setzen (aus Tick; Tests direkt)
	void UpdateTracks();

	int32 Num(EMilGroundMarkKind Kind) const { return Marks[static_cast<int32>(Kind)].Num(); }
	int32 NumCraters() const { return Craters.Num(); }
	const TArray<FMilGroundMark>& GetMarks(EMilGroundMarkKind Kind) const { return Marks[static_cast<int32>(Kind)]; }
	int32 NumInstances(EMilGroundMarkKind Kind) const;

	void CaptureState(FMilSavedGroundMarks& Out) const;
	void RestoreState(const FMilSavedGroundMarks& In);

	static constexpr float LargeBlastRadius = 2000.f;
	static constexpr float TrackStepCm = 200.f;
	static constexpr int32 MaxMarks[4] = { 2000, 6000, 20000, 20000 };

private:
	TArray<FMilGroundMark> Marks[4];	// je Art; ab der Obergrenze Ringpuffer (Next)
	int32 Next[4] = { 0, 0, 0, 0 };
	// Krater fuer die Simulation (alle, auch ueber der Bild-Obergrenze): Mitte und Radius
	TArray<FVector4f> Craters;
	TMultiMap<FIntPoint, int32> CraterGrid;	// Zelle 20 m -> Index in Craters
	static constexpr float GridCell = 2000.f;
	void AddCrater(const FVector& Location, float Radius, bool bAddCover);
	TMap<FMilVehicleId, FVector> LastTrack;	// letzter Spurpunkt je Fahrzeug
	float TrackTimer = 0.f;
	bool bBound = false;

	// Darstellung
	UPROPERTY(Transient) TObjectPtr<AActor> Holder;
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Instances;
	bool EnsureVisuals();
	bool bVisualsTried = false;
	int32 AddMark(const FMilGroundMark& Mark);
	FTransform MarkTransform(const FMilGroundMark& Mark) const;
	float GroundHeight(const FVector& At) const;
};
