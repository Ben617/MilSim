#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MilGraphicsSettings.h"
#include "MilGraphicsSubsystem.generated.h"

// Die Grafikeinstellung des Spielers, gespeichert in seiner eigenen Datei (GameUserSettings.ini), nicht im Projekt.
UCLASS(Config = GameUserSettings)
class MILSIMGAME_API UMilGraphicsUserSettings : public UObject
{
	GENERATED_BODY()

public:
	// false = der Spieler hat noch nichts eingestellt; dann gilt die Standardstufe der Projekteinstellungen
	UPROPERTY(Config)
	bool bHasChoice = false;

	UPROPERTY(Config)
	FMilGraphicsLevel Current;
};

// Grafikeinstellungen (Kapitel GR, GR-M11): haelt die aktuelle Einstellung, wendet sie an und speichert sie.
//
// Angewendet wird dreierlei: die Qualitaetsgruppen der Engine (Schatten, Texturen, Effekte, Vegetation,
// Sichtweite der Darstellung, Nachbearbeitung), Lumen an/aus, und die eigenen Schalter - die Darstellungsstufen
// der Einheiten (UMilRepresentationSubsystem: Abstand und Zahl der Nahdarstellung, Ausblendabstand).
// Die Stufen (Niedrig/Mittel/Hoch) sind Daten: UMilSimSettings::GraphicsPresets.
//
// Nur Darstellung: Kein Wert hier erreicht Wahrnehmung, Kampf oder Simulations-LOD.
//
// Im unbeaufsichtigten Lauf (Tests, Lastfaelle) wird die Datei des Spielers weder gelesen noch geschrieben -
// sonst hinge das Ergebnis eines Tests davon ab, was jemand zuletzt im Menue eingestellt hat.
// Konsole: MilSim.Gfx.Preset <Index>, MilSim.Gfx.Show.
UCLASS()
class MILSIMGAME_API UMilGraphicsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const FMilGraphicsLevel& GetCurrent() const { return Current; }
	// Stufen aus den Projekteinstellungen (bereinigt)
	const TArray<FMilGraphicsLevel>& GetPresets() const { return Presets; }
	// Index der Stufe, der die aktuelle Einstellung entspricht; INDEX_NONE = benutzerdefiniert
	int32 GetPresetIndex() const;
	// Hat der Spieler (oder ein Test) eine Einstellung gesetzt? Sonst gelten die Projektwerte der Darstellung.
	bool HasChoice() const { return bHasChoice; }

	// Einstellung setzen: bereinigen, anwenden, speichern
	void SetCurrent(const FMilGraphicsLevel& Level);
	// Stufe uebernehmen (Bildbegrenzung und VSync bleiben); false bei ungueltigem Index
	bool ApplyPreset(int32 PresetIndex);
	// Zurueck auf "nichts gewaehlt": Standardstufe, nichts gespeichert (fuer Tests)
	void ResetToDefault();

	// Aktuelle Einstellung auf Engine und Darstellung anwenden (z. B. nach dem Laden einer Welt)
	void Apply() const;
	// Die Werte der Darstellungsstufen an eine Welt geben
	void ApplyToWorld(UWorld* World) const;

private:
	bool UsesUserFile() const;
	void Save() const;

	FMilGraphicsLevel Current;
	TArray<FMilGraphicsLevel> Presets;
	bool bHasChoice = false;
};
