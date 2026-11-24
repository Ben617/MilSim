#pragma once

#include "CoreMinimal.h"
#include "MilSceneLook.generated.h"

// Szenenbild (Kapitel FM, FM-0, docs/CONCEPT_MODELS.md §5): Licht, Belichtung, Dunst und Farbbild aus Tageszeit
// und Wetter des Szenarios. Rein: Hier wird nur gerechnet; die Engine-Objekte (Sonne, Himmel, Nebel,
// Nachbearbeitung) setzt UMilSceneLookSubsystem.
//
// Grundsaetze:
// - **Physikalische Einheiten.** Die Sonne leuchtet mit ihrer echten Beleuchtungsstaerke (Lux), die Belichtung ist
//   fest (keine Automatik) und folgt einer Belichtungstabelle nach Sonnenhoehe, wie ein Fotograf sie benutzt
//   ("Sonne lacht, Blende 16" = EV 15). So stimmen die Verhaeltnisse von Sonne, Himmel und Schatten von selbst.
// - **Dunst als Sichtweite.** Der Nebel wird aus der meteorologischen Sichtweite gerechnet (Koschmieder:
//   Extinktion = 3,912 / Sichtweite), nicht aus einem Gefuehlswert. Dunst ist im RTS der wichtigste Tiefenhinweis.
// - **Nur Darstellung** (Regel aus docs/CONCEPT_CONTENT.md §5.9): Kein Wert hier erreicht die Simulation. Wie weit
//   eine Einheit sieht, rechnet weiter MilSim::Perception::DaylightFactor/WeatherFactor.

// Ein Stuetzpunkt der Belichtungstabelle: bei dieser Sonnenhoehe (Grad) dieser Belichtungswert (EV100)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilExposurePoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook")
	float SunElevation = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook")
	float EV100 = 0.f;
};

// Einstellwerte des Szenenbilds (Daten in den Projekteinstellungen, UMilSimSettings::SceneLook)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSceneLookParams
{
	GENERATED_BODY()

	FMilSceneLookParams();

	// --- Ort und Jahreszeit: bestimmen den Sonnenstand ---
	// Geographische Breite (Grad Nord). Mitteleuropa
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Sun", meta = (ClampMin = "-89", ClampMax = "89"))
	float Latitude = 51.f;

	// Tag im Jahr (1 = 1. Januar). Spaeter aus dem Szenario; bis dahin fest (Ende Juni)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Sun", meta = (ClampMin = "1", ClampMax = "365"))
	int32 DayOfYear = 180;

	// Himmelsrichtung von Norden der Karte: Drehung der Karte gegen die Achse +X (0 = +X zeigt nach Norden)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Sun")
	float MapNorthYaw = 0.f;

	// --- Licht ---
	// Beleuchtungsstaerke der Sonne ausserhalb der Atmosphaere (Lux); die Atmosphaere schwaecht und faerbt selbst
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Light", meta = (ClampMin = "0", Units = "Lux"))
	float SunLux = 120000.f;

	// Mondlicht (Lux). Vollmond ca. 0,25; etwas mehr, damit die Nacht spielbar bleibt (PLATZHALTER)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Light", meta = (ClampMin = "0", Units = "Lux"))
	float MoonLux = 0.5f;

	// NA-M6: Mondlauf - der Mond steht der Sonne gegenueber (Vollmond, PLATZHALTER) und steigt mit der Nacht bis zu
	// MoonElevation; nie unter MoonMinElevation, damit die Nacht spielbar bleibt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Light")
	float MoonElevation = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Light")
	float MoonMinElevation = 10.f;

	// Unter dieser Sonnenhoehe (Grad) uebernimmt der Mond das gerichtete Licht
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Light")
	float MoonBelowSunElevation = -6.f;

	// Bedeckter Himmel bei vollem Niederschlag: Anteil des Sonnenlichts, der noch ankommt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Light", meta = (ClampMin = "0", ClampMax = "1"))
	float OvercastSunFactor = 0.12f;

	// --- Belichtung ---
	// Belichtungstabelle nach Sonnenhoehe (EV100), dazwischen linear. Unterhalb des letzten Punkts gilt NightEV100.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Exposure")
	TArray<FMilExposurePoint> ExposureTable;

	// Belichtung in der Nacht (Mondlicht). Hoeher als fotografisch richtig, damit man noch etwas erkennt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Exposure")
	float NightEV100 = -1.f;

	// So viele Blenden dunkler ist ein voll bedeckter Regentag
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Exposure", meta = (ClampMin = "0"))
	float OvercastEVDrop = 3.f;

	// Nebel ist hell: nur so viele Blenden dunkler bei dichtem Nebel
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Exposure", meta = (ClampMin = "0"))
	float FogEVDrop = 0.7f;

	// Belichtungskorrektur fuer alle Lagen (Blenden; + = heller). Die Spielkamera darf etwas heller sein als ein Foto
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Exposure")
	float ExposureCompensation = 0.f;

	// --- Dunst ---
	// Sichtweite bei klarer Luft (km)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Haze", meta = (ClampMin = "0.05"))
	float ClearVisibilityKm = 25.f;

	// Sichtweite bei Nebel = 1 (km)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Haze", meta = (ClampMin = "0.02"))
	float FogVisibilityKm = 0.25f;

	// Regen nimmt bei vollem Niederschlag diesen Anteil der Sichtweite
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Haze", meta = (ClampMin = "0", ClampMax = "0.95"))
	float RainVisibilityLoss = 0.6f;

	// Hoehenabfall des Dunstes (Engine-Wert je 1000 cm; klein = hoeher reichender Dunst)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Haze", meta = (ClampMin = "0.001"))
	float HazeHeightFalloff = 0.05f;

	// Bodennebel ist flacher: Hoehenabfall bei Nebel = 1
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Haze", meta = (ClampMin = "0.001"))
	float FogHeightFalloff = 0.25f;

	// --- Wolken ---
	// Bedeckungsgrad bei trockenem Wetter und bei vollem Niederschlag (0..1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Clouds", meta = (ClampMin = "0", ClampMax = "1"))
	float ClearCloudCoverage = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Clouds", meta = (ClampMin = "0", ClampMax = "1"))
	float RainCloudCoverage = 1.f;

	// Volumetrische Wolken zeichnen (kostet Grafikkarte; Messung in docs/PERFORMANCE.md)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Clouds")
	bool bVolumetricClouds = true;

	// --- Farbbild ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Grade", meta = (ClampMin = "0", ClampMax = "2"))
	float DaySaturation = 0.95f;

	// Regen und Nebel nehmen Farbe: Saettigung bei vollem Niederschlag bzw. Nebel
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Grade", meta = (ClampMin = "0", ClampMax = "2"))
	float GreySaturation = 0.75f;

	// Nachts sieht das Auge kaum Farbe
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Grade", meta = (ClampMin = "0", ClampMax = "2"))
	float NightSaturation = 0.45f;

	// Weissabgleich (Kelvin) am Tag und in der Nacht; kleiner = blaeulicheres Bild
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Grade", meta = (ClampMin = "1500", ClampMax = "15000"))
	float DayWhiteBalance = 6500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SceneLook|Grade", meta = (ClampMin = "1500", ClampMax = "15000"))
	float NightWhiteBalance = 4600.f;
};

// Ergebnis: was die Engine-Objekte bekommen
struct MILSIMCORE_API FMilSceneLookState
{
	// Sonnenstand (Grad): Hoehe ueber dem Horizont, Richtung von Norden im Uhrzeigersinn
	float SunElevation = 0.f;
	float SunAzimuth = 0.f;

	// Gerichtetes Licht: Drehung des Lichts in der Karte (es scheint in Blickrichtung des Rotators)
	FRotator LightRotation = FRotator::ZeroRotator;
	float LightLux = 0.f;
	bool bMoon = false;

	// Feste Belichtung (EV100) und der Wert fuer die Nachbearbeitung (Manual: Bias = -EV100)
	float EV100 = 0.f;
	float ExposureBias = 0.f;

	// Dunst
	float VisibilityKm = 0.f;
	float FogDensity = 0.f;			// Engine-Wert (Extinktion je 1000 cm)
	float FogHeightFalloff = 0.f;

	float CloudCoverage = 0.f;
	float Wetness = 0.f;			// 0..1, fuer den Werkstoff (FM-1)

	float Saturation = 1.f;
	float WhiteBalance = 6500.f;
};

namespace MilSim::SceneLook
{
	// Sonnenstand aus Stunde (0..24, Ortszeit = Sonnenzeit), Breite und Tag im Jahr. Gibt Hoehe und Richtung (Grad)
	// zurueck; Richtung von Norden im Uhrzeigersinn (90 = Osten).
	MILSIMCORE_API void SunPosition(float HourOfDay, float LatitudeDeg, int32 DayOfYear, float& OutElevation, float& OutAzimuth);

	// Drehung des gerichteten Lichts fuer einen Stand am Himmel: Karte +X = Norden (plus MapNorthYaw), +Y = Osten
	MILSIMCORE_API FRotator LightRotationFor(float Elevation, float Azimuth, float MapNorthYaw);

	// Belichtung aus der Tabelle (linear zwischen den Stuetzpunkten, beliebig sortiert; oberhalb der Tabelle der
	// letzte Wert, unterhalb der niedrigsten Stuetzstelle NightEV100)
	MILSIMCORE_API float ExposureForElevation(TConstArrayView<FMilExposurePoint> Table, float Elevation, float NightEV100);

	// Koschmieder: Nebeldichte (Engine-Wert) fuer eine Sichtweite in km
	MILSIMCORE_API float FogDensityForVisibility(float VisibilityKm);

	// Sichtweite fuer Nebel- und Niederschlagsgrad (je 0..1); geometrisch zwischen klar und Nebel
	MILSIMCORE_API float VisibilityKm(const FMilSceneLookParams& Params, float Precipitation, float Fog);

	// Alles zusammen
	MILSIMCORE_API FMilSceneLookState Evaluate(const FMilSceneLookParams& Params, float HourOfDay, float Precipitation, float Fog);

	// Lesbare Zeile fuer Log und Bericht
	MILSIMCORE_API FString Describe(const FMilSceneLookState& State);
}
