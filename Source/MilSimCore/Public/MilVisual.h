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
}
