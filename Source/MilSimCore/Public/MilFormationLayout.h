#pragma once

#include "CoreMinimal.h"
#include "MilIds.h"
#include "MilFormationLayout.generated.h"

struct FMilOrganizationModel;

UENUM(BlueprintType)
enum class EMilFormationShape : uint8
{
	Line,	// nebeneinander (abwechselnd rechts/links vom Fuehrer)
	Column,	// hintereinander
	Wedge,	// Keil: Fuehrer vorne, Elemente schraeg nach hinten versetzt
	Block,	// Raster, Fuehrer vorne Mitte
	EchelonLeft,	// Staffel links: Elemente schraeg nach links hinten (P4-M3)
	EchelonRight,	// Staffel rechts: Elemente schraeg nach rechts hinten (P4-M3)
	DoubleColumn,	// Doppelkolonne: Fuehrer vorne, dahinter paarweise links/rechts (P4-M3)
	File,			// Schuetzenreihe: hintereinander im Zickzack, Fuehrer nach dem ersten Drittel (Formationskapitel F-M2)
	Cluster,		// Schuetzenrudel: zwei versetzte Reihen, Fuehrer in der Mitte (F-M2)
	Diamond,		// Diamant: vorne, rechts, links, hinten (weitere Elemente auf einem zweiten Ring) (F-M2)
	Perimeter,		// 360-Grad-Sicherung: Ring, Blick nach aussen; ab 5 Elementen Fuehrer in der Mitte (F-M2)
	FileBlock,		// Kolonne als Block (Zug 3 x n): Fuehrer vorne, dahinter Reihen zu Columns Elementen (F-M3)
	Dispersed,		// verteilte Aufstellung: Raster mit reproduzierbarem Versatz (Fahrzeuge, F-M4)
};

// Blickrichtung je Platz (F-M1)
UENUM(BlueprintType)
enum class EMilFormationFacing : uint8
{
	Front,		// alle wie der Anker
	Outward,	// vom Mittelpunkt weg (360 Grad, Diamant)
	Sectors,	// Schuetzenreihe: Erster vorn, Letzter hinten, dazwischen nach der Seite des Platzes
	Flanks,		// Schuetzenrudel: alle vorn, die Aeussersten seitlich
};

// Schwerpunkt der Formation (UT-M7): Stehen die Kraefte mittig um den Fuehrer oder zu einer Seite versetzt?
UENUM(BlueprintType)
enum class EMilFormationFocus : uint8
{
	Center,
	Left,
	Right,
};

// Einstellungen des Spielers zu einer Formation (UT-M7). Sie veraendern die Form nicht, sondern dehnen und
// verschieben sie: Breite, Tiefe, Abstand und Schwerpunkt. Je Verband, im Spielstand.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilFormationAdjust
{
	GENERATED_BODY()

	// Faktoren auf Gefechtsbreite, Tiefe und seitlichen Abstand (1 = wie die Formation es vorsieht)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Formation", meta = (ClampMin = "0.25", ClampMax = "4"))
	float WidthScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Formation", meta = (ClampMin = "0.25", ClampMax = "4"))
	float DepthScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Formation", meta = (ClampMin = "0.25", ClampMax = "4"))
	float SpacingScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Formation")
	EMilFormationFocus Focus = EMilFormationFocus::Center;

	// Formation halten (Standard) oder am Ziel aufloesen: Wer aufloest, sucht sich dort Deckung, statt den
	// Sollplatz zu halten.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Formation")
	bool bKeepFormation = true;

	// Sammelpunkt fuer den Fall einer Trennung (UT-M7); ungesetzt = der Schwerpunkt des Verbandes
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Formation")
	bool bHasRallyPoint = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Formation")
	FVector RallyPoint = FVector::ZeroVector;

	bool IsDefault() const
	{
		return WidthScale == 1.f && DepthScale == 1.f && SpacingScale == 1.f
			&& Focus == EMilFormationFocus::Center && bKeepFormation && !bHasRallyPoint;
	}
};

// Geometrische Parameter einer Formation (aus UMilFormationDefinition)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilFormationParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation")
	EMilFormationShape Shape = EMilFormationShape::Block;

	// Seitlicher Abstand zwischen Elementen (bei Untereinheiten: zwischen deren Raendern)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (ClampMin = "50", Units = "Centimeters"))
	float Spacing = 300.f;

	// Abstand nach hinten
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (ClampMin = "50", Units = "Centimeters"))
	float DepthSpacing = 300.f;

	// Blickrichtung je Platz (F-M1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation")
	EMilFormationFacing Facing = EMilFormationFacing::Front;

	// Untereinheiten aufloesen (F-M1): alle Einheiten des Teilbaums werden direkt als Elemente geordnet (z. B. Schuetzenreihe der
	// ganzen Gruppe statt Trupps als Bloecke); der Fuehrer der letzten Untereinheit gilt als Stellvertreter (Schuetzenreihe: hinten)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation")
	bool bFlattenSubunits = false;

	// Gefechtsbreite (Benutzer 2026-10-24, docs/CONCEPT_WORLD.md Paragraph 10): angestrebte Gesamtbreite der Reihe
	// in cm, aus Ebene und Auftragsart (MilSim::Formation::FrontageCm). 0 = nur Spacing wie bisher. Wird zur Laufzeit
	// gesetzt (nicht im Asset), weil sie vom Auftrag abhaengt.
	UPROPERTY(Transient)
	float TargetWidth = 0.f;

	// Unterverbaende in ihrer Reihenfolge nebeneinander statt abwechselnd rechts/links um den Fuehrer.
	// Wird zur Laufzeit gesetzt (Aufstellung); im laufenden Gefecht bleibt es bei der bisherigen Anordnung.
	UPROPERTY(Transient)
	bool bOrderedSubunits = false;

	// Schwerpunkt (UT-M7): seitlicher Versatz der ganzen Reihe als Anteil ihrer Breite
	// (0 = mittig, +0,5 = eine halbe Breite nach rechts). Zur Laufzeit gesetzt.
	UPROPERTY(Transient)
	float FocusOffset = 0.f;

	// Elemente je Reihe (FileBlock; 0 = 3)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (ClampMin = "0"))
	int32 Columns = 0;

	// Seitlicher Versatz im Zickzack (File) bzw. groesster zufaelliger Versatz (Dispersed)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (ClampMin = "0", Units = "Centimeters"))
	float Jitter = 0.f;

	// Zur Laufzeit: Startwert fuer reproduzierbaren Versatz (Dispersed; z. B. aus der Verbands-ID)
	uint32 Seed = 0;
};

// Fahrzeugformation fuer einen Fahrbefehl (F-M4): Form am Ziel und Form waehrend der Fahrt (bei "nur im Stand" die Ersatzform)
struct FMilVehicleFormationOrder
{
	FMilFormationParams Params;
	FMilFormationParams MovingParams;
	bool bStationaryOnly = false;
};

// Formationsrahmen: X = vorne, Y = rechts, Ursprung = Anker (Fuehrer).
namespace MilSim::Formation
{
	// Ausdehnung eines Elements relativ zu seinem Anker
	struct MILSIMCORE_API FExtent
	{
		float MinX = 0.f, MaxX = 0.f, MinY = 0.f, MaxY = 0.f;

		void Include(const FVector2D& Point);
		void Include(const FExtent& Other, const FVector2D& Offset);
		float MaxAbsY() const { return FMath::Max(FMath::Abs(MinY), FMath::Abs(MaxY)); }
		float MaxAbsX() const { return FMath::Max(FMath::Abs(MinX), FMath::Abs(MaxX)); }
	};

	// Ordnet Elemente an. Elements[0] ist das Fuehrungselement und liegt am Ursprung.
	// Liefert je Element den Versatz seines Ankers.
	// OutFacings (optional): Blickrichtung je Element relativ zur Formationsfront in Grad (F-M1)
	// FirstSubunit (S/Spieltest 2026-10-25): Ab diesem Index stehen Unterverbaende statt einzelner Soldaten. Bei
	// "Verbaende nebeneinander" werden sie dann **in ihrer Reihenfolge** von links nach rechts gesetzt und die
	// Fuehrung bleibt dahinter - sonst verteilt die Linie sie abwechselnd rechts und links um den Fuehrer, und ein
	// Zug steht an zwei Stellen. INDEX_NONE = wie bisher (Soldaten in einer Gruppe).
	MILSIMCORE_API void LayoutElements(const FMilFormationParams& Params, TConstArrayView<FExtent> Elements, TArray<FVector2D>& OutOffsets,
		TArray<float>* OutFacings = nullptr, int32 FirstSubunit = INDEX_NONE);

	// Versatz (Formationsrahmen) -> Weltversatz bei gegebener Blickrichtung
	MILSIMCORE_API FVector RotateOffset(const FVector2D& Offset, float YawDegrees);

	using FParamsLookup = TFunctionRef<FMilFormationParams(FMilOrgId)>;
	// Aktuelle Lage einer Einheit (Welt-XY, Blickrichtung); false = unbekannt
	using FPoseLookup = TFunctionRef<bool(FMilUnitId, FVector2D& /*OutLocation*/, float& /*OutYaw*/)>;
	// true = Einheit nimmt an der Formation teil (existiert, ist handlungsfaehig, nicht abgekoppelt)
	using FUnitFilter = TFunctionRef<bool(FMilUnitId)>;

	// Anker einer Organisation: Befehlshaber (wenn direkt zugeordnet und verfuegbar), sonst erste verfuegbare
	// direkte Einheit, sonst Anker der ersten Untereinheit mit verfuegbaren Einheiten.
	MILSIMCORE_API FMilUnitId FindAnchorUnit(const FMilOrganizationModel& Model, FMilOrgId Org, FUnitFilter IsAvailable);

	struct FFollowAssignment
	{
		FMilUnitId Unit;
		FMilUnitId Anchor;		// ungueltig = Wurzelanker (folgt niemandem)
		FVector2D Offset = FVector2D::ZeroVector;
		float FacingOffset = 0.f;	// Blickrichtung relativ zum Anker im Stand (F-M1)
	};

	// Folge-Zuordnungen fuer die gesamte Hierarchie. Reihenfolge: Anker immer vor ihren Folgern
	// (Vorordnung ab den Wurzeln) - so kann ein Folgeschritt in einem Durchlauf rechnen.
	MILSIMCORE_API void BuildFollowAssignments(const FMilOrganizationModel& Model, FParamsLookup Params, FUnitFilter IsAvailable, TArray<FFollowAssignment>& OutAssignments);

	// Wie oben, aber mit Platzzuordnung nach aktueller Lage (P4-M3): innerhalb jeder Formation erhalten gleich grosse
	// Elemente (gleiche Ausdehnung) die ihnen naechstgelegenen Plaetze (gierig nach Abstand, Gleichstand nach Index) -
	// beim Formationswechsel oder nach Ausfaellen laufen Einheiten nicht quer durch die Formation.
	MILSIMCORE_API void BuildFollowAssignments(const FMilOrganizationModel& Model, FParamsLookup Params, FUnitFilter IsAvailable, FPoseLookup Poses, TArray<FFollowAssignment>& OutAssignments);

	// Wie oben, aber nur fuer die Teilbaeume der angegebenen obersten Verbaende (P5-M0: Teil-Neuberechnung nach Ausfaellen).
	// Ergebnis fuer diese Wurzeln identisch zum Gesamtaufbau; Reihenfolge der Wurzeln wie im Modell.
	MILSIMCORE_API void BuildFollowAssignmentsForRoots(const FMilOrganizationModel& Model, FParamsLookup Params, FUnitFilter IsAvailable, FPoseLookup Poses,
		TConstArrayView<FMilOrgId> TopRoots, TArray<FFollowAssignment>& OutAssignments);

	// Gierige Zuordnung Elemente -> Plaetze nach kleinstem Abstand (Gleichstand: kleinerer Element-, dann Platzindex).
	// OutSlotOfElement[i] = Index in Slots. Rein, fuer Tests oeffentlich.
	MILSIMCORE_API void AssignNearestSlots(TConstArrayView<FVector2D> ElementPositions, TConstArrayView<FVector2D> Slots, TArray<int32>& OutSlotOfElement);

	struct FOrgFormation
	{
		FMilUnitId Anchor;
		FExtent Extent;
		// Mittelpunkt aller Einheiten relativ zum Anker (zum Zentrieren auf ein Ziel)
		FVector2D Center = FVector2D::ZeroVector;
		// Sollversatz jeder verfuegbaren Einheit des Teilbaums relativ zum Anker (Anker selbst: 0,0)
		TArray<TPair<FMilUnitId, FVector2D>> UnitOffsets;
		// Blickrichtung je Eintrag in UnitOffsets relativ zur Front (F-M1)
		TArray<float> UnitFacings;
	};

	MILSIMCORE_API FOrgFormation ComputeOrgFormation(const FMilOrganizationModel& Model, FMilOrgId Org, FParamsLookup Params, FUnitFilter IsAvailable);
}
