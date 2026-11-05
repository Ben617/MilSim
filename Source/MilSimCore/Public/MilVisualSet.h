#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilVisual.h"
#include "MilVisualSet.generated.h"

class UStaticMesh;
class USkeletalMesh;
class UMaterialInterface;

// Darstellungssatz eines Objekts (GR-M1). Steht NEBEN den Simulationswerten, niemals darin:
// kein Spielwert haengt an einem Mesh. Faellt ein Inhalt weg, spielt das Spiel mit dem
// Platzhalter weiter (docs/CONCEPT_CONTENT.md Abschnitt 3, Grundsatz 1 und 3).
//
// Alle Inhalte sind TSoftObjectPtr: ein fehlender Inhalt laedt nicht und fuehrt zum
// Platzhalter, statt den Start zu verhindern.
UCLASS(BlueprintType)
class MILSIMCORE_API UMilVisualSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	// Schluessel, unter dem dieser Satz gefunden wird, z. B. MilSim.Visual.Soldier.
	// Bewusst ein Tag und nicht eine Definition: von den Austauschpunkten haben die meisten
	// (Strasse, Nebel, Einschlag, Gelaende, Gebaeudebauteil) ueberhaupt keine Definition.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual", meta = (Categories = "MilSim.Visual"))
	FGameplayTag Key;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	FText DisplayName;

	// Je Darstellungsstufe ein Mesh: Index 0 = Actor (nah), Index 1 = Instanz (mittel/fern).
	// Leer = reiner Platzhaltersatz, wie heute ueberall. Dann wird NICHT gemeldet.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<TSoftObjectPtr<UStaticMesh>> Meshes;

	// Nur fuer die Actor-Stufe (Soldaten, bewegte Tuerme). Erst ab GR-M7 benutzt.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	// Fraktions- und Nationsvarianten. Die Fraktionsfarbe ist ein Materialparameter, keine
	// eigene Textur (Anforderungsblatt, docs/CONCEPT_CONTENT.md Abschnitt 5.3).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<TSoftObjectPtr<UMaterialInterface>> FactionMaterials;

	// Schadensstufen (Gebaeude vier Stufen wie H-M4, Fahrzeuge intakt/beschaedigt/ausgebrannt).
	// Erst ab GR-M6/GR-M8 benutzt.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<TSoftObjectPtr<UStaticMesh>> DamageStates;

	// Erwartete Sockets nach Namensliste (Turret, Gun, Muzzle, Hatch, Exhaust, Weapon_R, Head).
	// In GR-M1 nur gefuehrt, damit die Einlese-Pruefung sie ab GR-M2 vergleichen kann.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<FName> ExpectedSockets;

	// Platzhalterform, solange kein Inhalt vorliegt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeholder")
	EMilPlaceholderShape PlaceholderShape = EMilPlaceholderShape::Cube;

	// Groesse des Platzhalterkoerpers in cm (x = Breite, y = Tiefe, z = Hoehe)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeholder")
	FVector PlaceholderSize = FVector(100.f, 100.f, 100.f);

	// Farbe des Platzhalters, wenn die Darstellung keine eigene setzt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeholder")
	FLinearColor PlaceholderColor = FLinearColor(0.5f, 0.5f, 0.5f);

	// Material des Platzhalters. Leer = das Material des Meshes bleibt unberuehrt. So aendert
	// GR-M2 das Bild nicht: wo heute kein Material gesetzt wird, wird auch keines gesetzt.
	// Gefuellt nur dort, wo der Code heute ausdruecklich ein Material setzt (z. B. das
	// halbtransparente M_WaterPlaceholder fuer Nebel und Bauvorschau).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TSoftObjectPtr<UMaterialInterface> PlaceholderMaterial;

	// Zusammengesetzter Platzhalter (GR-M3): mehrere Grundkoerper statt eines einzigen.
	// LEER = der einfache Platzhalter aus PlaceholderShape, wie in GR-M1/GR-M2. Damit bleibt jede
	// Darstellung unveraendert, fuer die kein Satz von Teilen eingetragen ist.
	// Budget: nicht die Zahl der Teile zaehlt, sondern die Zahl der Paare (Form, Farbgruppe) -
	// MilSim::Visual::CountDrawGroups. Jedes Paar kostet einen Zeichenaufruf je Objekt.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeholder")
	TArray<FMilPlaceholderPart> PlaceholderParts;

	// Gesamtgroesse in cm, auf die sich die Einheitsrahmen der Teile beziehen, wenn die Darstellung
	// keine eigene Groesse kennt. Fuer Soldaten und Fahrzeuge kommt sie aus der Simulation.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeholder")
	FVector PlaceholderPartsSize = FVector(100.f, 100.f, 100.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Budget")
	FMilVisualBudget Budget;

	// true, wenn dieser Satz Inhalte fuehren SOLL. Steuert, ob ein Fehlen gemeldet wird:
	// ein bewusst leerer Platzhaltersatz meldet nicht, ein Satz mit Anspruch schon.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	bool bContentExpected = false;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(PrimaryAssetType, GetFName());
	}
};

// Zuordnung Schluessel -> Darstellungssatz (GR-M1). Ein Katalog je Projekt, in den
// MilSim-Einstellungen eingetragen. Spaeter aus Data/Visuals/visuals.csv erzeugt, damit ein
// neuer Inhalt eine Datenzeile und keine Codeaenderung ist.
UCLASS(BlueprintType)
class MILSIMCORE_API UMilVisualCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	// Harte Verweise: ein Darstellungssatz ist nur Beschreibung (wenige hundert Byte). Weich sind
	// die Inhalte IM Satz - Meshes, Materialien, Skelette. So kostet der Katalog nichts und ein
	// fehlender Inhalt bleibt trotzdem folgenlos.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<TObjectPtr<UMilVisualSet>> Sets;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(PrimaryAssetType, GetFName());
	}
};
