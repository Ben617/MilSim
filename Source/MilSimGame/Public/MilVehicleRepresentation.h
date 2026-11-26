#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilVehicleLook.h"
#include "MilVehicleRepresentation.generated.h"

class UMaterialInterface;

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMilVehicleDefinition;
class UMilVehicleSubsystem;
class UMilPlaceholderBodyComponent;
class UMilVisualSubsystem;
class UMilVehicleModelCatalog;
struct FMilVehicleModel;

// PLATZHALTER-Darstellung eines Fahrzeugs (P5-M2, erweitert in GR-M3): Rumpf und Aufbau als
// zusammengesetzter Platzhalter aus dem Darstellungssatz MilSim.Visual.Vehicle, je Waffenstation ein
// TURM mit Rohr - vorher schwebte das Rohr frei auf Lafettenhoehe. Der Turm dreht mit der Station
// (SetStationYaw aus der Simulation), damit sichtbar ist, wohin das Fahrzeug zielt.
// Keine Physik, nur Sichtbarkeit; die Simulation liegt im Fahrzeugspeicher.
UCLASS(NotPlaceable)
class MILSIMGAME_API AMilVehicleRepresentationActor : public AActor
{
	GENERATED_BODY()

public:
	AMilVehicleRepresentationActor();

	int32 AppliedThermalStencil = 0;	// NA-Rest: zuletzt gesetzter Waermebild-Stencil (0 aus)

	void InitializeRepresentation(FMilVehicleId InVehicle, const UMilVehicleDefinition& Definition, const FLinearColor& Color);
	void SetStationYaw(int32 Station, float RelativeYaw);
	// Rohrerhoehung in Grad (nur Modelle mit Hoehenrichtteil)
	void SetStationPitch(int32 Station, float Pitch);
	void SetDestroyed(bool bDestroyed);
	FMilVehicleId GetVehicleId() const { return VehicleId; }

	// Werkstoffsystem (FM-1): Verschmutzung 0..1 (nur Darstellung). Ohne Vorlagenmaterial wirkungslos. Das Material
	// bekommt den Wert erst, wenn er sich seit dem letzten Mal um ApplyThreshold geaendert hat.
	void SetDirt(float Dirt, float ApplyThreshold = 0.f);
	float GetDirt() const { return CurrentDirt; }
	// Wert, den das Material zuletzt bekommen hat
	float GetAppliedDirt() const { return AppliedDirt; }
	float GetBurn() const { return CurrentBurn; }
	// true, wenn das Vorlagenmaterial M_MilVehicle traegt (sonst einfacher Platzhalter wie vor FM-1)
	bool UsesLookMaterial() const { return bLookMaterial; }
	UMilPlaceholderBodyComponent* GetPlaceholderBody() const { return PlaceholderBody; }
	// FM-3: true, wenn ein echtes Modell (Wanne und Stationen) statt des Platzhalters gezeichnet wird
	bool UsesModel() const { return ModelHull != nullptr; }
	UStaticMeshComponent* GetModelHull() const { return ModelHull; }
	UStaticMeshComponent* GetStationComponent(int32 Station) const { return Turrets.IsValidIndex(Station) ? Turrets[Station].Get() : nullptr; }
	UStaticMeshComponent* GetRotorComponent() const { return ModelRotor; }
	// Rotor weiterdrehen (nur Darstellung; steht still, wenn das Fahrzeug zerstoert ist)
	void UpdateRotor(float DeltaSeconds);

private:
	// Zusammengesetzter Platzhalter mit Zylinderturm und Rohr je Station (GR-M3)
	void BuildPlaceholder(UMilVisualSubsystem* Visual, const UMilVehicleDefinition& Definition, const FVector& Size,
		const FLinearColor& Color, UMaterialInterface* LookMaterial);
	// Echtes Modell (FM-3): Wanne, je Station ein drehbares Teil im Socket "Turret"/"Turret_<i>"
	void BuildModel(const FMilVehicleModel& Entry, UStaticMesh* HullMesh, const UMilVehicleDefinition& Definition,
		UMilVisualSubsystem* Visual);
	UStaticMeshComponent* AddModelPart(UStaticMesh* Mesh, const TCHAR* Name);
	void SetLookScalar(FName Name, float Value);
	void SetLookVector(FName Name, const FLinearColor& Value);

	UPROPERTY(Transient) TObjectPtr<class UDecalComponent> FactionDecal;	// Erkennungszeichen (Spieltest 2026-11-14)
	// Materialien von Turm und Rohr (die Wanne fuehrt ihre Gruppen im Platzhalterkoerper)
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> PartMaterials;
	bool bLookMaterial = false;
	float CurrentDirt = 0.f;
	float AppliedDirt = -1.f;
	float CurrentBurn = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "MilSim") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Barrels;
	// GR-M3: je Waffenstation ein Turmkoerper, der das Rohr traegt und mit ihm dreht
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Turrets;
	// Hoehenrichtteile je Station (am Stationsteil)
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Elevations;
	// GR-M3: Rumpf und Aufbau als zusammengesetzter Platzhalter; leer, wenn der Satz keine Teile fuehrt
	UPROPERTY(VisibleAnywhere, Category = "MilSim") TObjectPtr<UMilPlaceholderBodyComponent> PlaceholderBody;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
	// FM-3: Wanne des echten Modells (die Stationsteile stehen in Turrets, Barrels bleibt leer)
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ModelHull;
	// FM-3: PLATZHALTER-Erkennungszeichen in Fraktionsfarbe auf dem Dach (das Modell selbst traegt keine Fraktion)
	// FM-5: Rotor (Hubschrauber), dreht um die Hochachse
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ModelRotor;
	// Kapitel NR: zweiter Rotor (Tandem) im Socket Rotor_1, dreht gegenlaeufig
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ModelRotor2;
	float RotorAngle = 0.f;
	// Eigener Anstrich des Modells (kein Tarnmuster) - der Anstrich der Nation wird dann nicht gesetzt
	bool bOwnPaint = false;
	// Farbe der Wanne aus dem Darstellungssatz; der Turm traegt sie, damit er zum Rumpf gehoert und
	// nicht zur Fraktion (sonst ist das ganze Fahrzeug blau).
	FLinearColor TurretColor = FLinearColor(0.3f, 0.32f, 0.22f);
	FMilVehicleId VehicleId;
	FLinearColor BaseColor = FLinearColor::White;
};

// Verwaltet die Platzhalter-Actors der Fahrzeuge (wenige Objekte -> immer Actors, kein ISM).
// Aktualisierung je Frame aus dem Simulations-Subsystem (Interpolation zwischen den Schritten).
UCLASS()
class MILSIMGAME_API UMilVehicleRepresentationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void UpdateRepresentations(float Alpha);
	AMilVehicleRepresentationActor* FindActor(FMilVehicleId Vehicle) const;

	// Werkstoffsystem (FM-1): Verschmutzung aller Fahrzeuge um DeltaSeconds fortschreiben (Untergrund aus der
	// Fahrzeugbewegung, Naesse aus dem Szenenbild). Liest den Fahrzeugspeicher nur; schreibt nur in die Darstellung.
	void UpdateLook(float DeltaSeconds);

	// Material und Anstrich fuer ein Fahrzeug: Vorlagenmaterial aus den Einstellungen, Anstrich der Nation des
	// realen Modells, sonst der allgemeine. false = kein Vorlagenmaterial (einfacher Platzhalter).
	bool ResolveLook(const UMilVehicleDefinition& Definition, UMaterialInterface*& OutMaterial, FMilCamouflage& OutCamouflage);

	// Echtes Modell zur Definition (FM-3) aus dem Katalog der Einstellungen; nullptr = Platzhalter
	const FMilVehicleModel* ResolveModel(const UMilVehicleDefinition& Definition);

private:
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> LookMaterial;
	bool bLookResolved = false;
	TMap<FGameplayTag, FMilCamouflage> NationCamouflage;
	bool bNationsLoaded = false;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleModelCatalog> ModelCatalog;
	bool bModelsResolved = false;

	void HandleVehicleCreated(FMilVehicleId Vehicle);
	void HandleVehicleRemoved(FMilVehicleId Vehicle);

	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TMap<FMilVehicleId, TObjectPtr<AMilVehicleRepresentationActor>> Actors;
};
