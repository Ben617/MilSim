#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilForceSelect.h"
#include "MilScenarioSetup.h"

// Kapitel EA (EA-M3): Zustand und Logik der Einheitenauswahl einer Seite, ohne Oberflaeche. SMilForceSelect zeigt
// nur an und ruft diese Funktionen; die Tests fahren denselben Ablauf ohne Slate.
//
// Eintraege: Katalog-Gliederungen (allgemein ohne Staat, reale mit ihrem Staat) und eigene Zusammenstellungen aus dem
// Baukasten (benutzerdefiniert). Auswahl: Staat -> Teilstreitkraft -> Gattung -> Groesse -> Eintrag; die Suche geht
// ueber alle Eintraege des Staates.
class MILSIMGAME_API FMilForceSelectModel
{
public:
	struct FItem
	{
		MilSim::ForceSelect::FEntry Entry;
		FString Template;		// Pfad (FMilScenarioForce::Template)
		FString Custom;			// Name der eigenen Zusammenstellung (FMilScenarioForce::CustomForce)
		FString ShortName;
		FString Description;
		FString Search;			// klein geschrieben
		FMilForceStrength Strength;
	};

	// Eintraege neu lesen (Katalog, eigene Zusammenstellungen der Fraktion); Zustand bleibt, soweit gueltig
	void Rebuild(const FGameplayTag& Faction);
	const TArray<FItem>& GetItems() const { return Items; }

	// Staaten: leer (benutzerdefiniert) und die Nationen der Daten, Anzeigename
	static void Nations(TArray<TPair<FGameplayTag, FString>>& Out);
	// Bewusst ausgegraute Groessen (Division, Entscheidung des Benutzers 2026-11-15)
	static TArray<FGameplayTag> DisabledEchelons();

	// Auswahl. Ein Wechsel oben setzt die Stufen darunter auf die erste sinnvolle Wahl.
	void SetNation(const FGameplayTag& InNation);
	void SetService(const FGameplayTag& InService);
	void SetBranch(const FGameplayTag& InBranch);
	void SetEchelon(const FGameplayTag& InEchelon);
	void SetSearch(const FString& InSearch) { Search = InSearch.ToLower(); }
	const FGameplayTag& GetNation() const { return Nation; }
	const FGameplayTag& GetService() const { return Service; }
	const FGameplayTag& GetBranch() const { return Branch; }
	const FGameplayTag& GetEchelon() const { return Echelon; }
	const FString& GetSearch() const { return Search; }

	void GetServices(TArray<FGameplayTag>& Out) const;
	void GetBranches(TArray<const MilSim::ForceSelect::FBranchRow*>& Out) const;
	void GetEchelons(TArray<MilSim::ForceSelect::FEchelonChoice>& Out) const;
	// Sichtbare Eintraege (Indizes in GetItems): Suche ueber den Staat, sonst Gattung und Groesse
	void GetVisible(TArray<int32>& Out) const;

	// Gewaehlte Kraefte der Seite
	void Add(FMilScenarioSide& Side, int32 Item) const;
	const FItem* FindItem(const FMilScenarioForce& Force) const;
	// Fenster rechts (MilSim.Service.*) eines gewaehlten Eintrags; unbekannt = Land
	FGameplayTag WindowOf(const FMilScenarioForce& Force) const;
	float PointsOf(const FMilScenarioForce& Force) const;
	// EA-M3a: Punkte der Seite = Kraefte + Bau-Punkte fuer Befestigungen (UMilSimSettings::FortificationPointsPerForcePoint)
	float SidePoints(const FMilScenarioSide& Side) const;
	static float FortificationForcePoints(int32 FortificationPoints);

private:
	TArray<FItem> Items;
	FGameplayTag Nation;
	FGameplayTag Service;
	FGameplayTag Branch;
	FGameplayTag Echelon;
	FString Search;
	TArray<MilSim::ForceSelect::FEntry> EntriesCache;	// Items[k].Entry, fuer die Kernfunktionen
};

// Einheitenauswahl als Widget (fuer Bildlaeufe und Werkzeuge ausserhalb des Menues); Setup muss das Widget ueberleben
MILSIMGAME_API TSharedRef<class SWidget> MakeForceSelectWidget(FMilScenarioSetup* Setup, int32 Side);
