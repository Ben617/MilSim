#pragma once

#include "CoreMinimal.h"
#include "MilIds.h"

struct FMilOrganizationModel;
#include "MilSelection.generated.h"

UENUM(BlueprintType)
enum class EMilSelectionMode : uint8
{
	Replace,	// neue Auswahl
	Add,		// ergaenzen (Shift)
	Remove,		// entfernen (Strg)
};

// Lokale Auswahl eines Spielers. Reihenfolge stabil (Auswahlreihenfolge), Eintraege eindeutig.
// Auswahl ist reiner Client-Zustand; Befehle uebertragen spaeter nur die IDs.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSelectionSet
{
	GENERATED_BODY()

	// Liefert true, wenn sich die Auswahl geaendert hat
	bool Apply(TConstArrayView<FMilUnitId> Units, EMilSelectionMode Mode);
	bool Remove(FMilUnitId Unit);
	bool Clear();

	bool Contains(FMilUnitId Unit) const { return Units.Contains(Unit); }
	int32 Num() const { return Units.Num(); }
	bool IsEmpty() const { return Units.IsEmpty(); }
	const TArray<FMilUnitId>& GetUnits() const { return Units; }

private:
	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TArray<FMilUnitId> Units;
};

// Einheit mit projizierter Bildschirmposition (Pixel im Viewport)
struct FMilScreenCandidate
{
	FMilUnitId Id;
	FVector2D ScreenPosition = FVector2D::ZeroVector;
	bool bOnScreen = false;
};

namespace MilSim::Selection
{
	// Rechteck aus zwei beliebigen Eckpunkten
	MILSIMCORE_API FBox2D MakeRect(const FVector2D& A, const FVector2D& B);

	// Ab welcher Mausstrecke ein Klick als Auswahlrahmen gilt
	MILSIMCORE_API bool IsDragSelection(const FVector2D& Start, const FVector2D& End, float ThresholdPixels);

	// Alle sichtbaren Kandidaten innerhalb des Rechtecks, in Kandidatenreihenfolge
	MILSIMCORE_API void CollectInRect(TConstArrayView<FMilScreenCandidate> Candidates, const FBox2D& Rect, TArray<FMilUnitId>& OutUnits);

	// Naechster sichtbarer Kandidat innerhalb MaxDistancePixels, sonst ungueltige ID
	MILSIMCORE_API FMilUnitId FindNearest(TConstArrayView<FMilScreenCandidate> Candidates, const FVector2D& Point, float MaxDistancePixels);

	// Vergleichbare Einheiten (Doppelklick, P4-M2): alle sichtbaren Kandidaten, fuer die IsComparable gilt, in
	// Kandidatenreihenfolge
	MILSIMCORE_API void CollectComparable(TConstArrayView<FMilScreenCandidate> Candidates, TFunctionRef<bool(FMilUnitId)> IsComparable, TArray<FMilUnitId>& OutUnits);

	// Ebenenwechsel nach oben (P4-M2): oberste vollstaendig ausgewaehlte Verbaende -> ihre Vorgesetzten, einzelne
	// Einheiten -> ihr Verband. OutUnits = alle Einheiten der neuen Verbaende (Vorordnung); unveraendert, wenn bereits
	// oberste Ebene.
	MILSIMCORE_API void ExpandToParentLevel(const FMilOrganizationModel& Model, TConstArrayView<FMilUnitId> Selected, TArray<FMilUnitId>& OutUnits);

	// Ebenenwechsel nach unten (P4-M2): vom obersten vollstaendig ausgewaehlten Verband der Fokuseinheit (erste der
	// Auswahl) zu dessen Unterverband mit der Fokuseinheit; ist die Fokuseinheit direktes Mitglied (z. B. Fuehrer), zum
	// ersten Unterverband; ohne Unterverband bzw. ohne vollstaendigen Verband -> nur die Fokuseinheit.
	MILSIMCORE_API void NarrowToChildLevel(const FMilOrganizationModel& Model, TConstArrayView<FMilUnitId> Selected, TArray<FMilUnitId>& OutUnits);
}
