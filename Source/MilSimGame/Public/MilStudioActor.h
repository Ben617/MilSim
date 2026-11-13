#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilStudioActor.generated.h"

class AMilVehicleRepresentationActor;
class UMilVehicleDefinition;
class UMilStructureDefinition;
class AMilStructureActor;
class UStaticMesh;
class UStaticMeshComponent;

// Ein fester Blick der Abnahmekamera (Spielabstand)
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilStudioView
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	FString Name;

	// Abstand der Kamera zum Mittelpunkt der Fahrzeugreihe
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio", meta = (Units = "Centimeters"))
	float Distance = 15000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	float Pitch = -35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	float Yaw = 35.f;

	// Nahblick auf ein Modell der zweiten Reihe (Index in Models); -1 = Mitte der Fahrzeugreihe
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	int32 Model = -1;

	// Nahblick auf ein Fahrzeug der ersten Reihe (Spieldarstellung, Index in Vehicles); hat Vorrang vor Model
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	int32 Vehicle = -1;

	// Blick auf ein Bauwerk der dritten Reihe (Index in Structures); hat Vorrang vor Vehicle und Model
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	int32 Structure = -1;
};

// Eine Lichtlage: Tageszeit und Wetter fuer das Szenenbild
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilStudioLight
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio", meta = (ClampMin = "0", ClampMax = "24"))
	float HourOfDay = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio", meta = (ClampMin = "0", ClampMax = "1"))
	float Precipitation = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio", meta = (ClampMin = "0", ClampMax = "1"))
	float Fog = 0.f;
};

// Abnahmekarte "Fotostudio" (FM-0, docs/CONCEPT_MODELS.md §8): stellt beim Spielstart eine Reihe von Fahrzeugen
// (Darstellung ohne Simulation) und eine Graukarte auf und bietet feste Blicke im Spielabstand und feste Lichtlagen.
// So wird jedes Modell und jede Aenderung am Bildaufbau unter gleichen Bedingungen beurteilt - neben einer
// Fotovorlage (Abnahme: "besteht in der Stufe Gefecht neben einem Foto").
//
// Graukarte: drei waagerechte Felder mit Albedo 90 % (weiss), 18 % (Mittelgrau) und 4 % (schwarz). Bei richtiger
// Belichtung liegt Mittelgrau in der Sonne im mittleren Helligkeitsbereich des Bildes - daran wird die feste
// Belichtung geprueft (MilSimPerf.Studio misst es im Bild).
//
// Konsole: MilSim.Studio.View <n>, MilSim.Studio.Light <n>. Alle Blicke x Lichtlagen als Bilder nach Saved/Studio
// schreibt der Lastfall MilSimPerf.Studio (mit Rendering, Scripts/run_gfx.sh).
UCLASS()
class MILSIMGAME_API AMilStudioActor : public AActor
{
	GENERATED_BODY()

public:
	AMilStudioActor();

	// Fahrzeuge der Reihe, von links nach rechts
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	TArray<TSoftObjectPtr<UMilVehicleDefinition>> Vehicles;

	// Abstand der Fahrzeuge in der Reihe
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio", meta = (Units = "Centimeters"))
	float Spacing = 1600.f;

	// Zweite Reihe dahinter (FM-2): Modelle als reine Static Meshes - Grundkoerper und spaeter Handmodelle -,
	// mit dem Vorlagenmaterial (M_MilVehicle) und dem allgemeinen Anstrich
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	TArray<TSoftObjectPtr<UStaticMesh>> Models;

	// Abstand der zweiten Reihe hinter der ersten
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio", meta = (Units = "Centimeters"))
	float ModelRowOffset = 2500.f;

	// Dritte Reihe: Feldbefestigungen und Gelaendeobjekte als echte Bauwerks-Actor (Spieldarstellung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	TArray<TSoftObjectPtr<UMilStructureDefinition>> Structures;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio", meta = (Units = "Centimeters"))
	float StructureRowOffset = 5500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio", meta = (Units = "Centimeters"))
	float StructureSpacing = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	TArray<FMilStudioView> Views;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Studio")
	TArray<FMilStudioLight> Lights;

	// Aufbauen (geschieht in BeginPlay; mehrfach aufrufbar, baut nur einmal)
	void Build();
	bool IsBuilt() const { return bBuilt; }
	int32 NumVehicles() const { return Spawned.Num(); }
	int32 NumModels() const { return ModelComponents.Num(); }
	const TArray<TObjectPtr<AMilVehicleRepresentationActor>>& GetVehicles() const { return Spawned; }

	// Mittelpunkt der Reihe (Blickziel)
	FVector GetFocus() const;
	// Ausdehnung aller Reihen (Fahrzeuge, Modelle, Bauwerke) in der Ebene; baut das Studio bei Bedarf auf.
	// Die Kamera nimmt sie in ihren Bewegungsbereich (Spieltest 2026-11-13: Modellschauen ohne Navmesh).
	FBox2D GetContentBounds();

	// Blick bzw. Lichtlage anwenden; false bei ungueltigem Index oder ohne Kamera/Szenenbild
	bool ApplyView(int32 Index);
	bool ApplyLight(int32 Index);

	// Ort der Graukarte (Mitte des Mittelgrau-Felds) in der Welt
	FVector GetGreyCardLocation() const;

	// Erster Studio-Actor der Welt
	static AMilStudioActor* Find(UWorld* World);

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<AMilVehicleRepresentationActor>> Spawned;
	UPROPERTY(Transient) TArray<TObjectPtr<AMilStructureActor>> SpawnedStructures;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> CardFields;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> ModelComponents;
	bool bBuilt = false;
};
