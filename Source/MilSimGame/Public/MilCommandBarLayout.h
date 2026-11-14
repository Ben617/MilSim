#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

// Aufteilung der Befehlsleisten (Vorgabe des Benutzers 2026-11-11):
//  - **Allgemein** (rechts, unter dem Einheiten-/Fahrzeugbaum): Befehle, die fuer alle oder viele Einheitentypen
//    gleich gelten - Bewegen, Haltung, Bereitschaft, Einsatzregel, Gliederung.
//  - **Speziell** (unten in der Mitte): Befehle, die vom Typ und den Faehigkeiten der Auswahl abhaengen - Kampf,
//    Gebaeude, Fahrzeuge, Pioniere, Logistik; dazu Formationen, Taktiken, Zusatzwaffen und Bauwerke, die der PlayerController
//    je Auswahl liefert. Feuerunterstuetzung steht seit FU-M1 in einem eigenen Panel (Taste J).
//
// Die Zuordnung steht **einmal** hier, als Tabelle. Beide Leisten zeichnen daraus, gefiltert nach den Befehlen, die
// die Auswahl ausfuehren kann (UMilCommandSubsystem::GetAvailableCommands). So kann kein Befehl in beiden Leisten
// oder in keiner stehen. Welche Befehle es fuer eine Auswahl gibt, entscheidet weiterhin das Befehlssystem - die
// Tabelle legt nur fest, **wo** sie stehen.
enum class EMilBarSection : uint8
{
	General,	// rechts
	Specific,	// unten
};

enum class EMilBarGroup : uint8
{
	// Allgemein
	Movement,		// Bewegen, schnell, langsam, angreifen, verteidigen
	Posture,		// Stehen, Knien, Liegen
	Readiness,		// Halt, Halten, Beobachten, Rueckzug, Nachladen, Sammeln, Reserve, Sichern, Bereitstellen
	Roe,			// Einsatzregel
	Organization,	// Trupp bilden, Kampfgruppe, Rueckfuehren, Unterstellen
	// Speziell
	Combat,			// Niederhalten, Unterdruecken, Handgranate, Nebel, Nahkampf, Verzoegern, Aufklaeren
	Buildings,		// Besetzen, Raeumen
	Vehicles,		// Aufsitzen, Absitzen, Sitz wechseln, Anhaengen, Abkoppeln, Stellungswechsel
	Engineering,	// Stellung ausbauen, Gasse, Entschaerfen, Loeschen, Bruecke, Minen, Sprengfallen
	Logistics,		// Laden, Entladen, Versorgen, Instandsetzen
	Count
};

enum class EMilBarAction : uint8
{
	Submit,	// sofort (AMilPlayerController::SubmitBarCommand)
	Arm,	// scharf schalten, Ziel per Rechtsklick (AMilPlayerController::ArmCommand)
};

struct FMilBarEntry
{
	FGameplayTag Command;
	FGameplayTag Parameter;		// z. B. Haltung, Einsatzregel, Minenart, Ausloeser
	const TCHAR* Label = TEXT("");
	EMilBarGroup Group = EMilBarGroup::Readiness;
	EMilBarAction Action = EMilBarAction::Submit;
	// Nur zeigen, wenn das Szenario Schuetzenminen erlaubt (Z-M5)
	bool bNeedsAntiPersonnelMines = false;
};

namespace MilSim::CommandBar
{
	// Bereich einer Gruppe
	MILSIMGAME_API EMilBarSection SectionOf(EMilBarGroup Group);
	// Ueberschrift einer Gruppe in der Leiste
	MILSIMGAME_API const TCHAR* GroupLabel(EMilBarGroup Group);

	// Die ganze Tabelle, in Anzeigereihenfolge
	MILSIMGAME_API const TArray<FMilBarEntry>& GetEntries();

	// Eintraege eines Bereichs, die die Auswahl ausfuehren kann, nach Gruppe geordnet
	MILSIMGAME_API void CollectEntries(EMilBarSection Section, const FGameplayTagContainer& Available, bool bAntiPersonnelMinesAllowed,
		TArray<const FMilBarEntry*>& OutEntries);

	// Steht ein Befehl in der Tabelle? (fuer den Test: jeder Befehl der alten Leiste hat einen Platz)
	MILSIMGAME_API bool HasEntry(const FGameplayTag& Command);
}
