#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilDebrisSubsystem.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UStaticMeshComponent;

// Kapitel ZG (ZG-M1/M2, docs/CONCEPT_DESTRUCTION_TERRAIN.md): Einsturz mit Physik - **nur Bild**. Die Bauteile
// eines einstuerzenden Hauses bzw. die Felder einer Bruecke werden in handliche Stuecke zerlegt und fallen als
// Physikkoerper (Chaos), mit Anstoss vom Einschlag weg; nach dem Liegen frieren sie ein und bleiben als Truemmer.
//
// Die Stuecke beeinflussen das Gefecht nicht: Sie antworten auf keinen Abfragekanal (Sichtlinie, Boden, Auswahl,
// Navmesh) und kollidieren nur untereinander und mit einer unsichtbaren Bodenplatte je Einsturz (Objekttyp
// PhysicsBody). So bleiben Gefechte reproduzierbar, obwohl Physik nicht auf jedem Rechner gleich rechnet.
//
// Budget: hoechstens MaxActiveBodies gleichzeitig fallende Stuecke (darueber liegen neue Stuecke ohne Physik
// gleich am Boden), hoechstens MaxPieces Stuecke insgesamt (die aeltesten Einstuerze verschwinden zuerst).
UCLASS()
class MILSIMGAME_API UMilDebrisSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMilDebrisSubsystem, STATGROUP_Tickables); }
	virtual void Tick(float DeltaTime) override;
	virtual void Deinitialize() override;

	struct FPiece
	{
		UStaticMesh* Mesh = nullptr;			// Einheitswuerfel (1 m) wie die Bauteile
		UMaterialInterface* Material = nullptr;
		FTransform World;						// Lage und Groesse (Skalierung in m) des Bauteils
	};

	// Einsturz: Stuecke aus den Bauteilen, Anstoss weg von From, Bodenplatte auf GroundZ um Center (HalfExtent cm,
	// Drehung Yaw). Liefert die Zahl erzeugter Stuecke (davon OutPhysics mit Physik)
	int32 Collapse(TConstArrayView<FPiece> Parts, const FVector& Center, const FVector& From, float GroundZ, const FVector2D& HalfExtent,
		float Yaw, int32* OutPhysics = nullptr);

	// Bauteil in Stuecke zerlegen: laengste Seiten in Teile bis MaxChunkCm, hoechstens MaxChunksPerPart (rein)
	static void SplitPart(const FTransform& Part, TArray<FTransform>& OutChunks);

	int32 NumPieces() const;
	int32 NumActiveBodies() const;
	int32 NumCollapses() const { return Collapses.Num(); }

	static constexpr int32 MaxActiveBodies = 600;
	static constexpr int32 MaxPieces = 8000;
	static constexpr int32 MaxChunksPerCollapse = 260;
	static constexpr float MaxChunkCm = 160.f;
	static constexpr int32 MaxChunksPerPart = 6;
	static constexpr float FreezeSeconds = 8.f;

private:
	struct FCollapse
	{
		TWeakObjectPtr<AActor> Holder;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> Bodies;	// noch mit Physik
		int32 Pieces = 0;
		float Age = 0.f;
	};
	TArray<FCollapse> Collapses;
	void Freeze(FCollapse& Collapse);
	void Trim();
	uint32 Seed = 1;
	float NextFloat();
};
