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
	MILSIMCORE_API void LayoutElements(const FMilFormationParams& Params, TConstArrayView<FExtent> Elements, TArray<FVector2D>& OutOffsets);

	// Versatz (Formationsrahmen) -> Weltversatz bei gegebener Blickrichtung
	MILSIMCORE_API FVector RotateOffset(const FVector2D& Offset, float YawDegrees);

	using FParamsLookup = TFunctionRef<FMilFormationParams(FMilOrgId)>;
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
	};

	// Folge-Zuordnungen fuer die gesamte Hierarchie. Reihenfolge: Anker immer vor ihren Folgern
	// (Vorordnung ab den Wurzeln) - so kann ein Folgeschritt in einem Durchlauf rechnen.
	MILSIMCORE_API void BuildFollowAssignments(const FMilOrganizationModel& Model, FParamsLookup Params, FUnitFilter IsAvailable, TArray<FFollowAssignment>& OutAssignments);

	struct FOrgFormation
	{
		FMilUnitId Anchor;
		FExtent Extent;
		// Mittelpunkt aller Einheiten relativ zum Anker (zum Zentrieren auf ein Ziel)
		FVector2D Center = FVector2D::ZeroVector;
		// Sollversatz jeder verfuegbaren Einheit des Teilbaums relativ zum Anker (Anker selbst: 0,0)
		TArray<TPair<FMilUnitId, FVector2D>> UnitOffsets;
	};

	MILSIMCORE_API FOrgFormation ComputeOrgFormation(const FMilOrganizationModel& Model, FMilOrgId Org, FParamsLookup Params, FUnitFilter IsAvailable);
}
