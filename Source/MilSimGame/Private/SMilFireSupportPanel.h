#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "MilIds.h"

class AMilPlayerController;
class SVerticalBox;

// Panel Feuerunterstuetzung (Kapitel FU, FU-M1; Wunsch des Benutzers 2026-11-14: "saemtliche Feuerunterstuetzung in ein
// eigenes Panel"). Zeigt alle Steilfeuerwaffen der eigenen Seite (Moerser, Geschuetze, Raketenwerfer) unabhaengig von
// der Auswahl, die Luftunterstuetzung und die letzte Rueckmeldung. Der Spieler waehlt Waffe, Munition und Schuss je Rohr
// und gibt das Ziel per Rechtsklick (PlayerController). Liest nur Zustand; Befehle gehen ueber den PlayerController an
// das Befehlssystem. PLATZHALTER-Optik wie die uebrigen Slate-Fenster.
class SMilFireSupportPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilFireSupportPanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMilPlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	// Hoechstens so viele Waffen in der Liste (die uebrigen als Zahl)
	static constexpr int32 MaxWeaponRows = 16;

private:
	struct FWeaponRow
	{
		FMilUnitId Unit;
		FMilVehicleId Vehicle;
		FString Name;		// Waffe und Verband
		FString State;		// Zustand, Bestand, Auftrag
		bool bChosen = false;
		bool bActive = false;
		bool bReady = false;
	};
	struct FAirRow
	{
		int32 MissionId = INDEX_NONE;
		FString Text;
		bool bCanRetarget = false;
	};
	// Zustand aus den Subsystemen lesen; Neuaufbau nur, wenn sich das Gelesene aendert (wie die Befehlsleiste)
	void Gather();
	FString BuildSignature() const;
	void Rebuild();
	void AddControlRows();
	void AddWeaponRows();
	void AddAirRows();

	TWeakObjectPtr<AMilPlayerController> PlayerController;
	TSharedPtr<SVerticalBox> Content;
	FString Signature;
	double NextCheck = 0.0;

	TArray<FWeaponRow> Weapons;
	int32 HiddenWeapons = 0;
	FString AirHeader;			// Vorrat der Luftunterstuetzung
	bool bAirAvailable = false;
	TArray<FAirRow> AirMissions;
	FString Report;				// letzte Rueckmeldung (Feuer bzw. Luft)
};
