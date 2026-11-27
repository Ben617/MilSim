#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilVegetation.generated.h"

// Vegetation aus der Landnutzung (Kapitel GR, GR-M5; docs/CONCEPT_CONTENT.md 5.4).
//
// Grundsatz: Vegetation ist **Darstellung**. Sie wird aus der Flaechenkarte der Weltbeschreibung (Wald, offenes
// Gelaende, Sumpf ...) gestreut und aendert nichts an der Simulation - Tarnung und Geschwindigkeit im Wald haengen
// weiter am Untergrund, nicht an einzelnen Baeumen. Sonst haengt das Gefecht an der Grafikstufe.
//
// Hier steht nur die reine Rechnung (ohne Welt und Assets): wo stehen die Pflanzen in einem Rechteck. Gezeichnet
// wird im Spielmodul (UMilVegetationComponent).

// Eine Regel: auf diesem Untergrund so viele Pflanzen dieser Darstellung je Hektar (bei voller Dichte)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVegetationRule
{
	GENERATED_BODY()

	// Untergrund aus der Flaechenkarte (MilSim.Surface.*)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (Categories = "MilSim.Surface"))
	FGameplayTag Surface;

	// Darstellungsschluessel (MilSim.Visual.*), aufgeloest ueber UMilVisualSubsystem
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (Categories = "MilSim.Visual"))
	FGameplayTag Visual;

	// Pflanzen je Hektar bei voller Dichte (Grafikstufe "Hoch"); kleinere Stufen nehmen einen Anteil davon
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (ClampMin = "0", ClampMax = "2000"))
	float PerHectare = 0.f;

	// Groessenstreuung (Faktor auf die Groesse des Darstellungssatzes)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (ClampMin = "0.1", ClampMax = "5"))
	float MinScale = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (ClampMin = "0.1", ClampMax = "5"))
	float MaxScale = 1.2f;

	// Eigene Sichtweite (cm, Kapitel LA): kleine Pflanzen wie Gras nur nah zeichnen. 0 = die der Grafikstufe;
	// sonst gilt die kleinere von beiden.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (ClampMin = "0", Units = "Centimeters"))
	float CullDistance = 0.f;

	// ZG-M6: nur auf Schlaegen dieser Fruchtart (MilSim::TerrainLook::FieldParcelAt: 0 gepfluegt, 1 Getreide,
	// 2 gruene Saat, 3 Raps, 4 Stoppel, 5 = Mais als Teil der gruenen Saat, 6 = Grasstreifen am Schlagrand);
	// -1 = jeder Untergrund der Regel. Die Fruechte 0..5 lassen den Grasstreifen (FieldEdgeCm) frei.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vegetation", meta = (ClampMin = "-1", ClampMax = "6"))
	int32 FieldCrop = -1;
};

namespace MilSim::Vegetation
{
	// Eine gestreute Pflanze (Weltkoordinaten in cm, Hoehe setzt der Aufrufer aus dem Hoehenfeld)
	struct FInstance
	{
		FVector2D Location = FVector2D::ZeroVector;
		float Yaw = 0.f;		// Grad
		float Scale = 1.f;
		int32 Rule = INDEX_NONE;	// Index in der Regelliste
	};

	// ZG-M6: Liegt der Punkt auf einem Schlag dieser Fruchtart (ausserhalb des Grasstreifens am Rand)?
	inline constexpr float FieldEdgeCm = 300.f;
	MILSIMCORE_API bool MatchesFieldCrop(const FVector2D& Point, int32 Crop);

	// Anteil der vollen Dichte je Vegetationsstufe der Grafikeinstellungen (FoliageQuality 0..3)
	MILSIMCORE_API float DensityFactor(int32 FoliageQuality);

	// Ab diesem Abstand zur Kamera wird Vegetation nicht mehr gezeichnet (cm), je Sichtweitenstufe 0..3
	MILSIMCORE_API float CullDistance(int32 ViewDistanceQuality);

	// Abstand der Gitterpunkte (cm) fuer eine Dichte: im Mittel eine Pflanze je Gitterzelle.
	// 0, wenn die Regel bei dieser Dichte nichts streut.
	MILSIMCORE_API float Spacing(float PerHectare, float Density);

	// Pflanzen im Rechteck [Min, Max) streuen.
	//
	// Reproduzierbar und **unabhaengig von der Kachelung**: Jede Regel legt ein Gitter ueber die ganze Welt; jede
	// Gitterzelle traegt hoechstens eine Pflanze, deren Versatz, Drehung und Groesse aus einem Hash von (Seed, Regel,
	// Zelle) kommen. Eine Pflanze gehoert dem Rechteck, in dem ihr Punkt liegt (halboffen) - zwei angrenzende
	// Kacheln ergeben zusammen genau dasselbe wie ein Rechteck ueber beide.
	// SurfaceAt liefert den Untergrund an einem Weltpunkt; die Pflanze bleibt nur, wenn er zur Regel passt.
	// MaxInstances > 0 begrenzt die Zahl (Budget); dann liefert die Funktion true, wenn abgeschnitten wurde.
	MILSIMCORE_API bool Scatter(const FVector2D& Min, const FVector2D& Max, uint32 Seed,
		TConstArrayView<FMilVegetationRule> Rules, float Density,
		TFunctionRef<FGameplayTag(const FVector2D&)> SurfaceAt, TArray<FInstance>& OutInstances, int32 MaxInstances = 0);

	// Gleichverteilter Wert in [0, 1) aus einem Hash (fuer Tests sichtbar)
	MILSIMCORE_API float Hash01(uint32 Seed, int32 Rule, int32 CellX, int32 CellY, uint32 Channel);
}
