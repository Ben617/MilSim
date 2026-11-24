#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class UMilOrgTemplate;

// Kapitel EA (Einheitenauswahl, docs/CONCEPT_FORCESELECT.md): gefuehrte Auswahl nach dem Aufbau echter Streitkraefte -
// Staat -> Teilstreitkraft -> Truppengattung -> Groesse -> Einheit. Rein (keine Welt, kein Menue): die Oberflaeche
// (SMilForceSelect) und die Tests rufen dieselben Funktionen.
//
// Zwei Begriffe:
// - Teilstreitkraft der **Gattung** (Zeile der Gattungstabelle): ordnet die Knoepfe links (Heer, Luftwaffe, Marine,
//   Weltraum). Russische Heeresflieger stehen so bei den Luft- und Weltraumkraeften, deutsche beim Heer.
// - **Fenster** einer Gliederung (rechts: Land, See, Luft, Weltraum): aus den Fahrzeugen abgeleitet (ServiceOf), ein
//   ausdruecklicher Wert am Template geht vor. Ein Kampfhubschrauber steht im Fenster Luft, gleich welche Gattung.
namespace MilSim::ForceSelect
{
	// Groessen in aufsteigender Folge (Trupp ... Armee, Regiment zwischen Bataillon und Brigade); 0 = unbekannt
	MILSIMCORE_API int32 EchelonOrder(const FGameplayTag& Echelon);
	MILSIMCORE_API FString EchelonName(const FGameplayTag& Echelon);
	MILSIMCORE_API FString ServiceName(const FGameplayTag& Service);
	// ND-M1: Rolle aus der Tabelle (ASCII, z. B. "Kampfunterstuetzer") -> Anzeige ("Kampfunterstützer")
	MILSIMCORE_API FString RoleName(const FString& Role);
	// MilSim.Service.Army/AirForce/Navy/MarineCorps/Space in fester Reihenfolge (Reiter der Kraefteauswahl; Weltraum
	// immer zuletzt). NU-M1: Marine Corps als eigene Teilstreitkraft der USA.
	MILSIMCORE_API TArray<FGameplayTag> AllServices();
	// Fenster der Auswahl (0 Land, 1 Luft, 2 See, 3 Weltraum) einer Teilstreitkraft. Das Marine Corps kaempft an Land.
	inline constexpr int32 NumWindows = 4;
	MILSIMCORE_API int32 WindowOfService(const FGameplayTag& Service);

	// Fenster einer Gliederung: Template.Service, sonst aus den Fahrzeugen (rekursiv): Luftfahrzeug (ausser kleinen
	// Drohnen der Truppe) -> AirForce, Wasserfahrzeug (ausser Sturmbooten) -> Navy, sonst Army
	MILSIMCORE_API FGameplayTag ServiceOf(const UMilOrgTemplate& Template);
	// Teilstreitkraft einer Gattung (Spalte service der Gattungstabelle; allgemeine Zeile, sonst die erste eines Staates).
	// Heeresflieger gehoeren zum Heer, fliegende Verbaende zur Luftwaffe. Leer = Gattung unbekannt.
	MILSIMCORE_API FGameplayTag ServiceOfBranch(const FGameplayTag& Branch);

	// Zeile der Gattungstabelle (Data/Real/branches.csv). Nation leer = "benutzerdefiniert" (allgemeine Gliederungen).
	struct MILSIMCORE_API FBranchRow
	{
		FGameplayTag Nation;
		FGameplayTag Service;
		FGameplayTag Branch;
		FString Name;
		FString Native;
		TArray<FGameplayTag> Echelons;	// zulaessige Groessen, aufsteigend
		int32 Order = 0;
		// Kapitel ND (ND-M1): Rolle innerhalb der Teilstreitkraft ("Kampftruppen", "Kampfunterstuetzer", ...); die
		// Auswahl zeigt die Gattungen unter ihrer Rolle. Leer = ohne Rolle (aeltere Tabellen ohne Spalte role).
		FString Role;
		FString Source;
	};

	struct MILSIMCORE_API FBranchTable
	{
		TArray<FBranchRow> Rows;
		const FBranchRow* Find(const FGameplayTag& Nation, const FGameplayTag& Branch) const;
		// Gibt es diese Groesse in dieser Gattung dieses Staates?
		bool Allows(const FGameplayTag& Nation, const FGameplayTag& Branch, const FGameplayTag& Echelon) const;
	};

	// CSV lesen und pruefen (unbekannte Tags, doppelte Zeilen, leere Groessen). Liefert false bei Fehlern; gelesene
	// gueltige Zeilen stehen trotzdem in Out.
	MILSIMCORE_API bool ParseBranchTable(const FString& Csv, FBranchTable& Out, TArray<FString>& OutErrors);
	// Data/Real/branches.csv aus dem Projektordner (einmal gelesen, danach aus dem Zwischenspeicher)
	MILSIMCORE_API const FBranchTable& GetBranchTable(TArray<FString>* OutErrors = nullptr);

	// ---------------------------------------------------------------- EA-M2: Auswahl
	// Eintrag der Auswahl: Katalog-Gliederung (Key = Pfad) bzw. eigene Zusammenstellung (bCustom, Key = Name)
	struct MILSIMCORE_API FEntry
	{
		FString Key;
		FString Label;
		FGameplayTag Nation;	// leer = allgemein bzw. eigene
		FGameplayTag Branch;
		FGameplayTag Echelon;
		FGameplayTag Service;	// Fenster rechts (ServiceOf)
		bool bCustom = false;
	};

	enum class EEchelonState : uint8
	{
		Available,		// Gliederungen vorhanden
		NoOrganization,	// gibt es in der Gattung, aber noch keine Gliederung (ausgegraut)
		Disabled,		// bewusst ausgegraut (Division, Entscheidung des Benutzers 2026-11-15)
	};

	struct MILSIMCORE_API FEchelonChoice
	{
		FGameplayTag Echelon;
		EEchelonState State = EEchelonState::NoOrganization;
		int32 Count = 0;
	};

	// Eintraege zum Staat: Nation gesetzt = nur dessen Gliederungen; leer = allgemeine und eigene
	MILSIMCORE_API bool MatchesNation(const FEntry& Entry, const FGameplayTag& Nation);
	// Teilstreitkraefte mit mindestens einer Gattung des Staates (Reihenfolge AllServices); Weltraum immer dabei
	MILSIMCORE_API void Services(const FBranchTable& Table, const FGameplayTag& Nation, TArray<FGameplayTag>& Out);
	// Gattungen des Staates in der Teilstreitkraft, nach Order
	MILSIMCORE_API void Branches(const FBranchTable& Table, const FGameplayTag& Nation, const FGameplayTag& Service, TArray<const FBranchRow*>& Out);
	// Groessen der Gattung mit Zustand; nur zulaessige Groessen erscheinen
	MILSIMCORE_API void Echelons(const FBranchTable& Table, const FGameplayTag& Nation, const FGameplayTag& Branch, TConstArrayView<FEntry> Entries,
		TConstArrayView<FGameplayTag> Disabled, TArray<FEchelonChoice>& Out);
	// Eintraege zu Gattung und Groesse (Indizes in Entries), nach Label
	MILSIMCORE_API void EntriesFor(const FGameplayTag& Nation, const FGameplayTag& Branch, const FGameplayTag& Echelon, TConstArrayView<FEntry> Entries,
		TArray<int32>& Out);
	// Pruefung: Katalog-Eintraege eines Staates, deren Gattung bzw. Groesse die Tabelle nicht kennt
	MILSIMCORE_API void CheckEntries(const FBranchTable& Table, TConstArrayView<FEntry> Entries, TArray<FString>& OutProblems);
}
