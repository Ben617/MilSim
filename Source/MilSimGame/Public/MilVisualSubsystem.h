#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilVisual.h"
#include "MilRepresentationLOD.h"
#include "MilVisualSubsystem.generated.h"

class UMilVisualSet;
class UMilVisualCatalog;
class UStaticMesh;
class UMaterialInterface;
class UStaticMeshComponent;

// Ergebnis einer Darstellungsabfrage
struct FMilVisualResult
{
	// Zu zeichnendes Mesh; nullptr nur, wenn bHidden oder wenn selbst der Platzhalter fehlt
	UStaticMesh* Mesh = nullptr;

	// Material; nullptr = die aufrufende Darstellung setzt ihr eigenes
	UMaterialInterface* Material = nullptr;

	// true = das ist ein Platzhalter, kein Inhalt. Darstellungen duerfen daran ihre
	// Platzhalterbehandlung haengen (z. B. Groesse selbst setzen), muessen aber nicht.
	bool bPlaceholder = true;

	// Stufe Hidden: nichts zeichnen
	bool bHidden = false;

	// Form des Platzhalters, falls bPlaceholder
	EMilPlaceholderShape Shape = EMilPlaceholderShape::None;

	// Groesse und Farbe des Platzhalters aus dem Satz
	FVector PlaceholderSize = FVector(100.f, 100.f, 100.f);
	FLinearColor PlaceholderColor = FLinearColor(0.5f, 0.5f, 0.5f);

	// Grenzen des Satzes (PLATZHALTERWERTE bis GR-M4)
	FMilVisualBudget Budget;

	// true, wenn ein Inhalt fehlte, der laut Satz vorhanden sein sollte
	bool bMissing = false;

	// Satz, der geantwortet hat; nullptr, wenn der Schluessel unbekannt ist
	const UMilVisualSet* Set = nullptr;
};

// Der Austauschpunkt der Darstellung (GR-M1).
//
// Alles Sichtbare fragt hier nach Mesh und Material, mit einem Schluessel (MilSim.Visual.*) und
// einer Darstellungsstufe. Fehlt ein Inhalt, kommt der Platzhalter zurueck und das Fehlen wird
// gemeldet - nie "nichts gezeichnet" (docs/CONCEPT_CONTENT.md Abschnitt 5.2).
//
// Seit GR-M2 ist die Platzhalterzuordnung in diesem Subsystem die EINZIGE Stelle im Spielcode,
// die /Engine/BasicShapes kennt (vorher 14 Stellen in 11 Dateien). GR-M3 tauscht dort die
// Geometrie gegen eigene Platzhalterkoerper aus, ohne dass eine Darstellung davon erfaehrt.
//
// Bewusst ein WorldSubsystem und kein GameInstanceSubsystem: der Katalog wird je Welt geladen,
// und Tests koennen ihn je Welt ersetzen, ohne globalen Zustand zu hinterlassen.
UCLASS()
class MILSIMGAME_API UMilVisualSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Darstellung zu einem Schluessel und einer Stufe. Nie ein leeres Ergebnis ausser bei Hidden.
	FMilVisualResult Resolve(const FGameplayTag& Key, EMilRepresentationLevel Level);

	// Setzt Mesh und - nur wenn der Satz eines nennt - Material an einer Komponente.
	// Damit bleibt jede der 14 umgestellten Stellen eine Zeile (GR-M2).
	// Gilt auch fuer UInstancedStaticMeshComponent, das davon abgeleitet ist.
	FMilVisualResult ApplyTo(UStaticMeshComponent* Component, const FGameplayTag& Key,
		EMilRepresentationLevel Level = EMilRepresentationLevel::Actor);

	// Wie ApplyTo, aber fuer eine Komponente, die erst noch erzeugt wird: liefert nur das Mesh.
	UStaticMesh* ResolveMesh(const FGameplayTag& Key,
		EMilRepresentationLevel Level = EMilRepresentationLevel::Actor);

	// Platzhalterkoerper direkt, ohne Katalog. Fuer Darstellungen, die (noch) keinen Satz haben -
	// und damit auch sie ueber diesen einen Weg laufen statt eigene Pfade zu laden.
	UStaticMesh* GetPlaceholderMesh(EMilPlaceholderShape Shape);

	// Standardmaterial der Engine-Grundkoerper (nimmt den Parameter "Color" an)
	UMaterialInterface* GetPlaceholderMaterial();

	// Satz zu einem Schluessel, oder nullptr
	const UMilVisualSet* FindSet(const FGameplayTag& Key) const;

	// Tests: Katalog setzen, ohne die Projekteinstellungen zu aendern
	void SetCatalogForTesting(UMilVisualCatalog* Catalog);

	struct FStats
	{
		// Abfragen insgesamt
		int32 Resolved = 0;
		// davon mit Platzhalter beantwortet
		int32 Placeholders = 0;
		// davon mit gemeldetem Fehlen
		int32 Missing = 0;
		// unbekannte Schluessel (kein Satz im Katalog)
		int32 UnknownKeys = 0;
		// Saetze im Katalog
		int32 Sets = 0;
	};
	const FStats& GetStats() const { return Stats; }

	// Setzt die Zaehler zurueck, aber NICHT die Zahl der Saetze: die beschreibt den Katalog,
	// nicht die Abfragen, und wird allein von RebuildIndex gefuehrt.
	void ResetStats()
	{
		const int32 KeepSets = Stats.Sets;
		Stats = FStats();
		Stats.Sets = KeepSets;
		ReportedMissing.Reset();
	}

	// Jeder bisher gemeldete Mangel, einmal je Schluessel und Stufe (fuer Tests und Berichte)
	const TSet<FString>& GetReportedMissing() const { return ReportedMissing; }

private:
	void RebuildIndex();
	// Meldet einen Mangel genau einmal je Schluessel und Stufe, damit ein Frame mit 5000
	// Soldaten nicht 5000 Zeilen schreibt.
	void ReportMissingOnce(const FGameplayTag& Key, EMilRepresentationLevel Level, const TCHAR* Reason);

	UPROPERTY(Transient)
	TObjectPtr<UMilVisualCatalog> LoadedCatalog;

	UPROPERTY(Transient)
	TMap<FGameplayTag, TObjectPtr<UMilVisualSet>> Index;

	UPROPERTY(Transient)
	TMap<EMilPlaceholderShape, TObjectPtr<UStaticMesh>> PlaceholderMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> PlaceholderMaterial;

	FStats Stats;
	TSet<FString> ReportedMissing;
};
