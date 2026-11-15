#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "MilRtsCameraPawn.generated.h"

class USpringArmComponent;
class UCameraComponent;

// RTS-Kamera: Fokuspunkt am Boden (Actor), Kamera am Federarm mit Neigung und Zoomabstand.
// Eingaben werden pro Frame gesammelt und im Tick angewendet (ein einzelner Actor, daher Tick vertretbar).
UCLASS()
class MILSIMGAME_API AMilRtsCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	AMilRtsCameraPawn();

	virtual void Tick(float DeltaSeconds) override;

	// Eingaben (vom PlayerController)
	// bFast: schnelles Schwenken (Shift + WASD/Pfeiltasten), Faktor FastPanMultiplier
	void AddPanInput(const FVector2D& Axis, bool bFast = false);
	void AddZoomInput(float Notches);
	void AddRotateInput(float Axis);
	void AddTiltInput(float Axis);
	// Mausbewegung bei gedrueckter mittlerer Maustaste; bRotate = drehen/neigen statt schwenken
	void AddDragInput(const FVector2D& MouseDelta, bool bRotate);
	void ResetView();
	void FocusOn(const FVector& WorldLocation);

	float GetCurrentArmLength() const;
	// Zoomabstand unmittelbar setzen (innerhalb der Grenzen) - fuer Tests und die Grafikmessung (GR-M4)
	void SetZoomDistance(float ArmLength);
	// Blickrichtung fest setzen (Fotostudio FM-0): Gierwinkel und Neigung in Grad, Neigung in den Grenzen der Kamera
	void SetViewAngles(float InYaw, float InPitch);
	// Bewegungsbereich um eine Flaeche erweitern (erzeugte Welt: die Karte steht erst nach dem Spielstart)
	void ExpandMovementBounds(const FBox2D& Area) { MovementBounds += Area.ExpandBy(LevelBoundsMargin); }
	float GetDefaultPitch() const { return DefaultPitch; }
	float GetMaxArmLength() const { return MaxArmLength; }

	// Begehbare Gebaeude (H2-M4): unter diesem Zoomabstand werden Gebaeude nahe dem Fokus aufgeschnitten (0 = aus)
	UPROPERTY(EditAnywhere, Category = "Camera|Zoom", meta = (Units = "Centimeters"))
	float CutawayArmLength = 4000.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Zoom", meta = (Units = "Centimeters"))
	float CutawayRadius = 3500.f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(EditAnywhere, Category = "Camera|Pan", meta = (Units = "CentimetersPerSecond"))
	float PanSpeedAtMinZoom = 2000.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Pan", meta = (Units = "CentimetersPerSecond"))
	float PanSpeedAtMaxZoom = 15000.f;

	// Faktor fuer schnelles Schwenken mit gehaltener Shift-Taste
	UPROPERTY(EditAnywhere, Category = "Camera|Pan", meta = (ClampMin = "1"))
	float FastPanMultiplier = 3.f;

	// Weltstrecke pro Mauspixel beim Ziehen, relativ zum Zoomabstand
	UPROPERTY(EditAnywhere, Category = "Camera|Pan")
	float DragPanFactor = 0.0015f;

	UPROPERTY(EditAnywhere, Category = "Camera|Pan")
	bool bEnableEdgeScroll = true;

	UPROPERTY(EditAnywhere, Category = "Camera|Pan", meta = (EditCondition = "bEnableEdgeScroll"))
	float EdgeScrollMarginPixels = 8.f;

	// Rueckfall-Bewegungsbereich, falls die Karte kein Navmesh-Volumen hat (siehe bFitBoundsToLevel)
	UPROPERTY(EditAnywhere, Category = "Camera|Pan")
	FBox2D MovementBounds = FBox2D(FVector2D(-20000.f, -20000.f), FVector2D(20000.f, 20000.f));

	// Bewegungsbereich beim Spielstart aus den NavMeshBoundsVolumes der Karte (+ Rand) bestimmen
	UPROPERTY(EditAnywhere, Category = "Camera|Pan")
	bool bFitBoundsToLevel = true;

	UPROPERTY(EditAnywhere, Category = "Camera|Pan", meta = (EditCondition = "bFitBoundsToLevel", Units = "Centimeters"))
	float LevelBoundsMargin = 10000.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Zoom", meta = (Units = "Centimeters"))
	float MinArmLength = 1000.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Zoom", meta = (Units = "Centimeters"))
	float MaxArmLength = 150000.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Zoom", meta = (Units = "Centimeters"))
	float DefaultArmLength = 6000.f;

	// Anteil des Abstands pro Mausrad-Raste
	UPROPERTY(EditAnywhere, Category = "Camera|Zoom", meta = (ClampMin = "0.01", ClampMax = "0.9"))
	float ZoomStepFraction = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Camera|Zoom")
	float ZoomInterpSpeed = 10.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Rotation", meta = (Units = "DegreesPerSecond"))
	float RotateSpeed = 90.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Rotation", meta = (Units = "DegreesPerSecond"))
	float TiltSpeed = 45.f;

	// Grad pro Mauspixel beim Drehen/Neigen per Ziehen
	UPROPERTY(EditAnywhere, Category = "Camera|Rotation")
	float DragRotateFactor = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Camera|Rotation")
	float MinPitch = -85.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Rotation")
	float MaxPitch = -20.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Rotation")
	float DefaultPitch = -55.f;

private:
	void SnapToGround();

	FVector2D PendingPan = FVector2D::ZeroVector;
	bool bPendingFastPan = false;
	FVector2D PendingDragPan = FVector2D::ZeroVector;
	float PendingRotate = 0.f;
	float PendingTilt = 0.f;
	float TargetArmLength = 0.f;
	float Yaw = 0.f;
	float Pitch = 0.f;
private:
	void UpdateCutaway(float DeltaSeconds);
	float CutawayTimer = 0.f;
	TArray<TWeakObjectPtr<class AMilStructureActor>> CutActors;
};
