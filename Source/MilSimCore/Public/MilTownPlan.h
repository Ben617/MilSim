#pragma once

#include "CoreMinimal.h"
#include "MilTownPlan.generated.h"

class UMilStructureDefinition;

// Kapitel OG (Ortsgenerator, docs/CONCEPT_TOWNS.md): Orte wachsen aus einem Strassenplan - Hauptstrasse,
// Nebenstrassen, Platz -, die Gebaeude stehen mit dem Eingang zur Strasse, dicht in der Mitte, locker am Rand.

// Rolle eines Gebaeudes im Ort (bestimmt, wo es steht)
UENUM(BlueprintType)
enum class EMilTownRole : uint8
{
	House,			// Wohnhaus, Reihenhaus, Wohnblock - entlang aller Strassen
	Church,			// am Platz
	School,			// einmal je Kleinstadt bzw. Dorf, in der Mitte
	Fuel,			// an der Hauptstrasse am Ortsausgang
	Industry,		// Gewerbe an der Hauptstrasse am Ortsrand (Kleinstadt)
	Farm,			// Hof am Rand (Bauernhaus, Scheune, Silo)
};

// Zonen als Bitmaske (FMilTownBuilding::Zones)
namespace MilTownZone
{
	constexpr int32 Core = 1;		// Kern: dicht, Reihenhaeuser und Bloecke
	constexpr int32 Middle = 2;		// Mitte: Haeuser mit Garten
	constexpr int32 Outer = 4;		// Rand: Hoefe, Gewerbe
}

// Ein Ortsgebaeude in den Daten: Definition, erlaubte Zonen, Gewicht und Rolle
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilTownBuilding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town")
	TSoftObjectPtr<UMilStructureDefinition> Definition;

	// Bitmaske MilTownZone (1 Kern, 2 Mitte, 4 Rand)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (ClampMin = "1", ClampMax = "7"))
	int32 Zones = 7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town", meta = (ClampMin = "0"))
	float Weight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Town")
	EMilTownRole Role = EMilTownRole::House;
};

namespace MilSim::Town
{
	// Aufgeloestes Gebaeude fuer die Rechnung
	struct FKind
	{
		const UMilStructureDefinition* Definition = nullptr;
		FVector2D Half = FVector2D(500.f, 500.f);	// halbe Ausdehnung (X, Y) im Bauwerk
		float FrontYaw = 0.f;		// Richtung der Eingangsseite im Bauwerk (Grad, 0 = +X)
		int32 Zones = 7;
		float Weight = 1.f;
		EMilTownRole Role = EMilTownRole::House;
	};

	struct FStreet
	{
		TArray<FVector2D> Points;
		float Width = 600.f;
		bool bMain = false;
	};

	struct FLot
	{
		int32 Kind = INDEX_NONE;
		FVector2D Location = FVector2D::ZeroVector;
		float Yaw = 0.f;
		int32 Zone = MilTownZone::Middle;
	};

	struct FPlan
	{
		TArray<FStreet> Streets;
		TArray<FLot> Lots;
		FVector2D Square = FVector2D::ZeroVector;
		float SquareRadius = 0.f;		// 0 = kein Platz
		TArray<FVector2D> Exits;		// Enden der Hauptstrasse (Anschluss der Verbindungsstrassen)
		float Radius = 0.f;				// ungefaehrer Ortsradius
	};

	struct FParams
	{
		FVector2D Center = FVector2D::ZeroVector;
		float MainYaw = 0.f;		// Richtung der Hauptstrasse (Grad)
		int32 Size = 2;				// 1 Weiler, 2 Dorf, 3 Kleinstadt
		uint32 Seed = 1;
	};

	// Richtung der Eingangsseite aus den Eingaengen der Definition (Mittel der Eingangspunkte); ohne Eingaenge +X
	MILSIMCORE_API float FrontYawOf(const UMilStructureDefinition& Definition);

	// Zone eines Punkts (Abstand zur Mitte relativ zum Radius)
	MILSIMCORE_API int32 ZoneAt(const FVector2D& At, const FVector2D& Center, float Radius);

	// Zwei gedrehte Rechtecke ueberlappen (Trennachsen), mit Abstand Gap (cm)
	MILSIMCORE_API bool BoxesOverlap(const FVector2D& A, const FVector2D& HalfA, float YawA, const FVector2D& B, const FVector2D& HalfB, float YawB, float Gap = 0.f);

	// Abstand eines Punkts zu einer Linie aus Punkten (2D)
	MILSIMCORE_API float DistanceToPolyline(const FVector2D& P, TConstArrayView<FVector2D> Line);

	// Ortsplan rechnen. CanBuild prueft einen Bauplatz in der Welt (Gelaende, Wasser, vorhandene Bauwerke);
	// Ueberlappung mit Strassen und Gebaeuden des Plans prueft die Rechnung selbst.
	MILSIMCORE_API void Plan(const FParams& Params, TConstArrayView<FKind> Kinds,
		TFunctionRef<bool(const FVector2D& At, const FVector2D& Half, float Yaw)> CanBuild, FPlan& Out);
}
