#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilIds.h"
#include "GameplayTagContainer.h"
#include "MilUnitRepresentationActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMilPlaceholderBodyComponent;
class UMilVisualSubsystem;
class UStaticMesh;
struct FMilUnitStats;
enum class EMilRepresentationLevel : uint8;

// Reine Darstellung einer Einheit. PLATZHALTER: Zylinder in Fraktionsfarbe - seit GR-M2 aus dem
// Darstellungssatz MilSim.Visual.Soldier ueber UMilVisualSubsystem, nicht mehr fest geladen.
// Kein Tick, keine Spiellogik; Transform wird gebuendelt vom UMilRepresentationSubsystem gesetzt.
UCLASS()
class MILSIMGAME_API AMilUnitRepresentationActor : public AActor
{
	GENERATED_BODY()

public:
	AMilUnitRepresentationActor();

	void InitializeRepresentation(FMilUnitId InUnitId, const FMilUnitStats& Stats, const FLinearColor& Color);

	// PLATZHALTER: kampfunfaehig = liegend und abgedunkelt, gefallen = liegend und grau
	void SetCondition(const FGameplayTag& Condition);

	// PLATZHALTER: Koerperhoehe nach Haltung; liegend (bLying) = gekippter Zylinder in Fraktionsfarbe
	void SetPosture(const FGameplayTag& Posture, float Height, bool bLying);
	const FGameplayTag& GetShownPosture() const { return ShownPosture; }

	FMilUnitId GetUnitId() const { return UnitId; }

	// Kapitel FM (FM-6 Vorstufe): Soldatenfiguren je Haltung (0 stehend, 1 kniend, 2 liegend) aus den Darstellungs-
	// saetzen MilSim.Visual.Soldier / .SoldierKneel / .SoldierProne. true nur, wenn alle drei echte Modelle sind und
	// die Einstellung bUseSoldierFigures an ist. Gemeinsam fuer Actor und Instanzen.
	static bool ResolveFigures(UMilVisualSubsystem* Visual, EMilRepresentationLevel Level, UStaticMesh* OutMeshes[3]);
	// Haltungsklasse der Figur: liegend (auch kampfunfaehig/gefallen) 2, kniend 1, sonst 0
	static uint8 FigureClass(const FGameplayTag& Posture, bool bDown);
	bool UsesFigure() const { return bFigures; }
	UStaticMeshComponent* GetFigure() const { return Figure; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TObjectPtr<UStaticMeshComponent> Body;

	// Hoehe des Platzhalterkoerpers in cm
	UPROPERTY(EditDefaultsOnly, Category = "MilSim")
	float BodyHeight = 180.f;

	UPROPERTY(VisibleInstanceOnly, Category = "MilSim")
	FMilUnitId UnitId;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	// GR-M3: zusammengesetzter Platzhalter (Beine, Rumpf, Kopf, Waffe) aus dem Darstellungssatz.
	// Fuehrt der Satz keine Teile, bleibt der einfache Zylinder in Body sichtbar.
	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TObjectPtr<UMilPlaceholderBodyComponent> PlaceholderBody;

	// FM-6: Figur statt Platzhalter (Body bleibt unsichtbarer Klickkoerper)
	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TObjectPtr<UStaticMeshComponent> Figure;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FigureMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> FigureMeshes[3];
	bool bFigures = false;
	FLinearColor ConditionColor(const FGameplayTag& Condition) const;

	FLinearColor BaseColor = FLinearColor::White;
	FGameplayTag ShownPosture;
	FGameplayTag ShownCondition;
	float StandingRadius = 40.f;
	void UpdateBodyShape(float Height, bool bLying);
};
