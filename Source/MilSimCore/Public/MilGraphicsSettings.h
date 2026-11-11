#pragma once

#include "CoreMinimal.h"
#include "MilGraphicsSettings.generated.h"

// Grafikeinstellungen (Kapitel GR, GR-M11): ein Satz von Werten - als Stufe (Daten in den Projekteinstellungen)
// und als aktuelle Einstellung des Spielers. Rein: Hier stehen nur die Werte und ihre Grenzen; angewendet werden
// sie von UMilGraphicsSubsystem.
//
// Grundsatz (docs/CONCEPT_CONTENT.md 5.9): Diese Werte aendern **nur die Darstellung**. Wie weit eine Einheit
// sieht, was die Aufklaerung meldet und wie genau die Simulation rechnet, haengt an keinem von ihnen.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilGraphicsLevel
{
	GENERATED_BODY()

	// Anzeigename der Stufe ("Niedrig", "Mittel", "Hoch"); bei der aktuellen Einstellung ohne Bedeutung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics")
	FString DisplayName;

	// --- Gruppen der Engine, je 0 (niedrig) bis 3 (episch) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Engine", meta = (ClampMin = "0", ClampMax = "3"))
	int32 ShadowQuality = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Engine", meta = (ClampMin = "0", ClampMax = "3"))
	int32 TextureQuality = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Engine", meta = (ClampMin = "0", ClampMax = "3"))
	int32 EffectsQuality = 2;

	// Vegetationsdichte (wirkt erst, wenn es Vegetation gibt - GR-M5)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Engine", meta = (ClampMin = "0", ClampMax = "3"))
	int32 FoliageQuality = 2;

	// Sichtweite der **Darstellung** (Ausblendabstaende der Engine) - nicht die Sichtweite der Einheiten
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Engine", meta = (ClampMin = "0", ClampMax = "3"))
	int32 ViewDistanceQuality = 2;

	// Nachbearbeitung und Kantenglaettung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Engine", meta = (ClampMin = "0", ClampMax = "3"))
	int32 PostProcessQuality = 2;

	// Globale Beleuchtung und Spiegelungen ueber Lumen (aus = einfache Verfahren)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Engine")
	bool bLumen = true;

	// --- Eigene Schalter: die Darstellungsstufen der Einheiten (P3-M3) ---
	// Bis zu diesem Abstand zur Kamera bekommt eine Einheit einen eigenen Actor (spaeter: volle Animation)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Units", meta = (ClampMin = "0", Units = "Centimeters"))
	float ActorDistance = 8000.f;

	// Hoechstzahl solcher Einheiten gleichzeitig (die naechsten zur Kamera)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Units", meta = (ClampMin = "0"))
	int32 MaxActors = 256;

	// Ab diesem Abstand zur Kamera werden Einheiten nicht mehr gezeichnet
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Units", meta = (ClampMin = "0", Units = "Centimeters"))
	float HiddenDistance = 300000.f;

	// --- Bildausgabe ---
	// Bilder je Sekunde begrenzen (0 = unbegrenzt)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Output", meta = (ClampMin = "0"))
	int32 FrameLimit = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Graphics|Output")
	bool bVSync = false;
};

namespace MilSim::GraphicsSettings
{
	// Grenzen der eigenen Schalter (fuer Regler im Menue und zum Bereinigen)
	constexpr float MinActorDistance = 0.f;
	constexpr float MaxActorDistance = 30000.f;
	constexpr int32 MaxActorsLimit = 1024;
	constexpr float MinHiddenDistance = 20000.f;
	constexpr float MaxHiddenDistance = 600000.f;
	constexpr int32 MaxFrameLimit = 360;

	// Werte in ihre Grenzen bringen (z. B. nach dem Laden einer von Hand geaenderten Datei)
	MILSIMCORE_API void Sanitize(FMilGraphicsLevel& Level);

	// Gleiche Werte? Der Anzeigename zaehlt nicht mit.
	MILSIMCORE_API bool SameValues(const FMilGraphicsLevel& A, const FMilGraphicsLevel& B);

	// Index der Stufe mit genau diesen Werten, INDEX_NONE = "Benutzerdefiniert".
	// Bildbegrenzung und VSync gehoeren nicht zur Stufe: Sie sind eine Vorliebe des Spielers und bleiben beim
	// Wechsel der Stufe stehen.
	MILSIMCORE_API int32 FindMatchingPreset(TConstArrayView<FMilGraphicsLevel> Presets, const FMilGraphicsLevel& Current);

	// Stufe uebernehmen, Bildbegrenzung und VSync der bisherigen Einstellung behalten
	MILSIMCORE_API FMilGraphicsLevel WithPreset(const FMilGraphicsLevel& Preset, const FMilGraphicsLevel& Current);
}
