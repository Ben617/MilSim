#pragma once

#include "CoreMinimal.h"

// Lizenz- und Quellenregister (GR-M12, docs/CONCEPT_CONTENT.md §5.6/§5.9): jeder fremde Inhalt steht mit Quelle,
// Lizenz und Urheber in `Content/MilSim/Credits/CREDITS.md`, **bevor** er im Projekt landet. Das Menue zeigt das
// Register an (Startmenue -> "Lizenzen und Quellen"); die Datei wird beim Verpacken mitgeliefert
// (DirectoriesToAlwaysStageAsUFS in DefaultGame.ini).
//
// Format: eine Markdown-Tabelle, deren Kopfzeile mit "| Inhalt |" beginnt, Spalten in dieser Reihenfolge:
// | Inhalt | Pfad | Quelle | Lizenz | Urheber | Nennung |

struct FMilCreditEntry
{
	FString Content;		// was es ist (z. B. "Schrift Roboto")
	FString Path;			// wo es im Projekt bzw. in der Engine liegt
	FString Source;			// woher (Seite, Bibliothek, "mitgeliefert")
	FString License;		// z. B. "CC0 1.0", "Apache License 2.0"
	FString Author;			// Urheber
	FString Attribution;	// Nennungspflicht ("ja"/"nein")
};

namespace MilSim::Credits
{
	// Liest alle Zeilen der Registertabelle. Zeilen mit falscher Spaltenzahl oder leerem Inhalt/Lizenz/Urheber
	// landen in Problems statt in Out. Gibt die Zahl der gelesenen Eintraege zurueck.
	MILSIMCORE_API int32 Parse(const FString& Markdown, TArray<FMilCreditEntry>& Out, TArray<FString>* Problems = nullptr);

	// Pfad der Registerdatei (Content/MilSim/Credits/CREDITS.md)
	MILSIMCORE_API FString RegisterPath();

	// Register laden und lesen; false, wenn die Datei fehlt
	MILSIMCORE_API bool LoadRegister(TArray<FMilCreditEntry>& Out, TArray<FString>* Problems = nullptr);

	// Anzeigezeilen fuer das Menue, eine je Eintrag: "Inhalt - Urheber - Lizenz (Quelle)"
	MILSIMCORE_API TArray<FString> FormatLines(TConstArrayView<FMilCreditEntry> Entries);
}
