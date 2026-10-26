#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"

// Zustand der Auswahl fuer das Einheitenpanel (Kapitel UP, docs/CONCEPT_UNITPANEL.md).
//
// Die Werte werden im Spielmodul gesammelt (AMilPlayerController::GetSelectionStats), nicht im Widget: So ist
// der Inhalt des Panels ohne Oberflaeche pruefbar, und die Darstellung bleibt frei von Spiellogik.
//
// Anteile (Moral, Unterdrueckung, Munition) sind Mittel **ueber die handlungsfaehigen Soldaten** - sonst zoege
// ein Gefallener den Schnitt. Summen (Staerke, Verluste, Handgranaten) sind Summen ueber die ganze Auswahl.

// Ein Verband in der Auswahl (Mehrfachauswahl: eine Zeile je Verband)
struct MILSIMGAME_API FMilSelectionOrgRow
{
	FMilOrgId Org;
	FString Name;
	int32 Active = 0;
	int32 Target = 0;
	// Schlechtester Anteil dieses Verbandes und wofuer er steht - damit sichtbar bleibt, wer in Not ist
	float WorstValue = 1.f;
	FString WorstLabel;		// "Moral", "Munition", "Staerke"
};

struct MILSIMGAME_API FMilSelectionStats
{
	// --- Kopf ---
	bool bValid = false;			// false = nichts ausgewaehlt
	FString Name;					// Verbandsname, "3 Verbaende" bzw. "12 Soldaten"
	FGameplayTag Echelon;			// nur bei genau einem vollstaendig gewaehlten Verband
	FGameplayTag Branch;
	FGameplayTag Faction;
	FString ExperienceLevel;		// Name der Erfahrungsstufe (leer = keine)

	// --- Staerke und Verluste ---
	int32 Target = 0;				// Soll
	int32 Active = 0;				// handlungsfaehig
	int32 Wounded = 0;
	int32 Incapacitated = 0;
	int32 Dead = 0;
	int32 Captured = 0;
	int32 Vehicles = 0;
	int32 VehiclesReady = 0;

	// --- Zustand (Mittel ueber die Handlungsfaehigen) ---
	float Morale = 1.f;
	float Suppression = 0.f;
	int32 Broken = 0;				// Soldaten unter der Bruchschwelle
	int32 InCover = 0;
	// Haeufigste Haltung der Auswahl
	FGameplayTag Posture;
	// Erschoepfung: kommt mit UT-M4 (docs/CONCEPT_UNITTACTICS.md). bHasFatigue bleibt bis dahin false, und das
	// Panel laesst die Zeile weg, statt eine Null anzuzeigen, die nichts bedeutet.
	bool bHasFatigue = false;
	float Fatigue = 0.f;

	// --- Munition und Versorgung ---
	float AmmoFraction = 1.f;		// Patronen im Verhaeltnis zum Soll
	int32 FullMagazines = 0;
	int32 Grenades = 0;
	int32 SecondaryAmmo = 0;		// Zusatzwaffe (Panzerfaust o. Ae.)
	FString SecondaryName;
	bool bHasFuel = false;
	float FuelFraction = 1.f;
	bool bSupplyLow = false;

	// --- Auftrag ---
	// Taktisches Profil (UT-M1): Name des wirksamen Profils; bei gemischter Auswahl leer und bMixedProfile wahr
	FString ProfileName;
	bool bMixedProfile = false;

	FString OrderText;				// "Angreifen -> Hoehe 212 (2:14)"
	FString TacticText;				// Beschreibung der laufenden Taktik
	FString ROEText;

	// --- Mehrfachauswahl ---
	TArray<FMilSelectionOrgRow> Orgs;

	float StrengthFraction() const { return Target > 0 ? static_cast<float>(Active) / Target : 0.f; }
	int32 Losses() const { return Incapacitated + Dead + Captured; }
};
