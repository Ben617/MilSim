#pragma once

#include "CoreMinimal.h"
#include "MilRepresentationLOD.h"
#include "MilVisual.generated.h"

// Darstellungsauswahl (GR-M1). Reine Entscheidungslogik, ohne Welt und ohne Assets:
// welcher Eintrag eines Darstellungssatzes gilt fuer eine Darstellungsstufe, und wann
// greift der Platzhalter. Das Laden der Assets macht das UMilVisualSubsystem im Spielmodul.
//
// Grundsatz des Blocks GR: ein Fehlen fuehrt NIE zu "nichts gezeichnet", sondern immer zum
// Platzhalter - und wird gemeldet. Siehe docs/CONCEPT_CONTENT.md Abschnitt 5.

// Form des Platzhalterkoerpers. Steht im Datenasset, damit GR-M3 (Platzhalter 2.0) nur die
// Form austauscht und nicht den Code. Die Zuordnung Form -> Engine-Grundkoerper ist die
// EINZIGE Stelle, die nach GR-M2 noch /Engine/BasicShapes kennt.
UENUM(BlueprintType)
enum class EMilPlaceholderShape : uint8
{
	None		UMETA(DisplayName = "keiner"),
	Cube		UMETA(DisplayName = "Quader"),
	Cylinder	UMETA(DisplayName = "Zylinder"),
	Sphere		UMETA(DisplayName = "Kugel"),
	Plane		UMETA(DisplayName = "Flaeche"),
	Cone		UMETA(DisplayName = "Kegel"),
};

// Ein Teil eines zusammengesetzten Platzhalters (GR-M3).
//
// Statt eines einzigen Grundkoerpers besteht ein Platzhalter aus mehreren - ein Soldat aus Beinen,
// Rumpf, Kopf und Waffe, ein Fahrzeug aus Rumpf, Aufbau, Turm und Rohr. Lage und Groesse stehen im
// EINHEITSRAHMEN, also als Anteil der Gesamtgroesse des Objekts: so gilt derselbe Satz fuer einen
// 1,60 m und einen 1,90 m grossen Soldaten und fuer jede Haltung.
//
// Rahmen: x vorwaerts, y rechts, z nach oben; z = 0 am Boden, z = 1 an der Oberkante.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilPlaceholderPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	EMilPlaceholderShape Shape = EMilPlaceholderShape::Cube;

	// Mittelpunkt im Einheitsrahmen (Anteil der Gesamtgroesse)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FVector Center = FVector(0.f, 0.f, 0.5f);

	// Kantenlaenge im Einheitsrahmen (Anteil der Gesamtgroesse)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FVector Size = FVector(1.f, 1.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FRotator Rotation = FRotator::ZeroRotator;

	// Farbgruppe: 0 = Grundfarbe des Objekts (Fraktion/Zustand), 1 und hoeher = eigene Gruppen
	// (z. B. Ausruestung dunkel). Die Zahl der Gruppen kostet Zeichenaufrufe - siehe DrawGroups.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part", meta = (ClampMin = "0", ClampMax = "7"))
	int32 ColorGroup = 0;

	// Helligkeitsfaktor auf die Farbe der Gruppe (1 = unveraendert)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part", meta = (ClampMin = "0", ClampMax = "4"))
	float Brightness = 1.f;

	// Eigene Farbe statt der Grundfarbe des Objekts. Ohne das traegt ein Soldat die Fraktionsfarbe am
	// ganzen Koerper - er ist dann einfach "blau". Mit eigener Farbe bleibt der Koerper olivgruen und
	// die Fraktion erscheint nur an den Teilen OHNE eigene Farbe (Abzeichen).
	//
	// Gilt je FARBGRUPPE, nicht je Teil: alle Teile einer Gruppe teilen zwangslaeufig ein Material -
	// genau das macht die Gruppe billig. Gelesen wird das erste Teil der Gruppe, wie bei Brightness.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	bool bUseOwnColor = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part", meta = (EditCondition = "bUseOwnColor"))
	FLinearColor OwnColor = FLinearColor(0.5f, 0.5f, 0.5f);

	// Nur zur Lesbarkeit im Editor und in Meldungen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FName PartName;
};

// Grenzen je Darstellungssatz. PLATZHALTERWERTE: die wirklichen Grenzen fallen bei GR-M4 aus
// der Messung je Grafikstufe (docs/CONCEPT_CONTENT.md Abschnitt 10.12). Nanite setzt die
// Dreiecksgrenzen fuer nanitefaehige Modelle ausser Kraft - deshalb sind sie hier nur Vorgabe
// fuer von Hand erstellte Modelle und fuer Rueckfallmodelle.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVisualBudget
{
	GENERATED_BODY()

	// Obergrenze Dreiecke in der Actor-Stufe (nah)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Budget", meta = (ClampMin = "0"))
	int32 MaxTrianglesNear = 8000;

	// Obergrenze Dreiecke in der Instanzstufe (mittel/fern)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Budget", meta = (ClampMin = "0"))
	int32 MaxTrianglesFar = 300;

	// Hoechstzahl gleichzeitiger Instanzen dieses Satzes; 0 = unbegrenzt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Budget", meta = (ClampMin = "0"))
	int32 MaxInstances = 0;
};

namespace MilSim::Visual
{
	// Index im Mesh-Feld eines Darstellungssatzes je Darstellungsstufe.
	// Actor = 0 (nah, hoechste Qualitaet), Instanced = 1 (mittel/fern).
	MILSIMCORE_API int32 SlotForLevel(EMilRepresentationLevel Level);

	// Zahl der Plaetze im Mesh-Feld (Actor, Instanced)
	inline constexpr int32 NumSlots = 2;

	// Ergebnis der Auswahl
	struct FChoice
	{
		// Index im Mesh-Feld, oder INDEX_NONE wenn kein Mesh in Frage kommt
		int32 MeshIndex = INDEX_NONE;
		// true, wenn statt eines Inhalts der Platzhalter zu zeichnen ist
		bool bPlaceholder = false;
		// true, wenn gar nichts zu zeichnen ist (Stufe Hidden)
		bool bHidden = false;
		// true, wenn ein Inhalt FEHLT, der laut Satz vorhanden sein sollte -> melden.
		// Ein Satz ohne jeden Inhalt (heutiger Normalfall) ist kein Fehlen, sondern Absicht.
		bool bMissing = false;
		// Index, der angefordert war (fuer die Meldung), auch wenn ausgewichen wurde
		int32 RequestedIndex = INDEX_NONE;
	};

	// Auswahl aus den vorhandenen Meshes eines Satzes.
	//
	// MeshPresent: je Platz, ob dort ein Inhalt eingetragen UND ladbar ist (Laenge <= NumSlots).
	// bAnyContentExpected: ob der Satz ueberhaupt Inhalte fuehrt. false (leerer Satz) = reiner
	//   Platzhaltersatz, wie heute ueberall -> Platzhalter ohne Meldung.
	//
	// Regeln:
	//  - Hidden -> nichts.
	//  - Platz der Stufe vorhanden -> dieser.
	//  - sonst auf den anderen Platz ausweichen (ein grobes Modell nah ist besser als ein
	//    Platzhalter, und ein feines Modell fern ist besser als nichts) und das Fehlen melden.
	//  - sonst Platzhalter; Meldung nur, wenn der Satz Inhalte fuehrt.
	MILSIMCORE_API FChoice Choose(TConstArrayView<bool> MeshPresent, EMilRepresentationLevel Level,
		bool bAnyContentExpected);

	// --- Zusammengesetzte Platzhalter (GR-M3) ---------------------------------------------------

	// Alle Engine-Grundkoerper sind 100 cm gross; daraus ergibt sich die Skalierung.
	inline constexpr float BaseShapeSize = 100.f;

	// Lage, Drehung und Skalierung eines Teils, wenn das ganze Objekt OverallSize (in cm) gross ist.
	// Reine Rechnung, ohne Welt - damit die Masse der Platzhalter ohne Editor pruefbar ist.
	MILSIMCORE_API FTransform PartTransform(const FMilPlaceholderPart& Part, const FVector& OverallSize);

	// Eine Zeichengruppe je Paar (Form, Farbgruppe): so viele Komponenten bekommt ein Actor, und so
	// viele Zeichenaufrufe kostet er. DAS ist die Budgetgroesse eines zusammengesetzten Platzhalters,
	// nicht die Zahl der Teile - fuenf Teile in zwei Gruppen kosten zwei Aufrufe, nicht fuenf.
	MILSIMCORE_API int32 CountDrawGroups(TConstArrayView<FMilPlaceholderPart> Parts);

	// Schluessel einer Zeichengruppe (Form und Farbgruppe), in stabiler Reihenfolge
	struct FDrawGroup
	{
		EMilPlaceholderShape Shape = EMilPlaceholderShape::None;
		int32 ColorGroup = 0;
		// Indizes der Teile, die in dieser Gruppe liegen
		TArray<int32> Parts;
	};

	// Teile zu Zeichengruppen bundeln. Reihenfolge ist deterministisch (erstes Auftreten im Feld),
	// damit Aufbau und spaetere Aktualisierung dieselben Indizes benutzen.
	MILSIMCORE_API void BuildDrawGroups(TConstArrayView<FMilPlaceholderPart> Parts, TArray<FDrawGroup>& OutGroups);
}
