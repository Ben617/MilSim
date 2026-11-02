#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

// Kontextbefehle (P4-M4): was ein Rechtsklick bedeutet, abhaengig vom Ziel unter dem Mauszeiger und den Modifikatoren.
// Rein (keine Welt), damit Eingabe und HUD-Vorschau dieselbe Regel nutzen.
enum class EMilContextTarget : uint8
{
	None,      // nichts Gueltiges (z. B. Himmel)
	Ground,
	Enemy,     // gegnerische, handlungsfaehige Einheit
	EnemyVehicle, // gegnerisches Fahrzeug (wie ein gegnerischer Soldat: Feuer, Angreifen, Niederhalten)
	Friendly,  // eigene/verbuendete Einheit
	OwnVehicle, // eigenes Fahrzeug (P5-M3)
	// Gebaeude unter dem Mauszeiger (Spieltest 2026-11-02: "Ortschaft immer noch nicht erkannt"). Vorher war
	// ein Haus nur "Boden": Der Klick schickte die Soldaten an die Hauswand, statt sie hineinzuschicken.
	Building,
};

struct FMilContextInput
{
	EMilContextTarget Target = EMilContextTarget::None;
	bool bShift = false;
	bool bCtrl = false;
	bool bAlt = false;
};

struct FMilContextResult
{
	bool bValid = false;
	FGameplayTag CommandType;  // MilSim.Command.*
	bool bUsesTargetUnit = false; // Einheit unter dem Mauszeiger ist Ziel (sonst Ort)
	bool bUsesTargetVehicle = false; // Fahrzeug unter dem Mauszeiger ist Ziel (P5-M3)
	const TCHAR* DisplayName = TEXT("");
};

namespace MilSim::Context
{
	// Regeln:
	//   Gegner:        Rechtsklick = Feuer auf Ziel (Attack), Strg = Angreifen (Assault, Vorgehen auf das Ziel)
	//   gegn. Fahrzeug: wie Gegner, nur ist das Ziel das Fahrzeug
	//   Boden/Freund:  Rechtsklick = Bewegen, Shift = schnell bewegen, Strg = Angreifen (auf den Ort), Alt = Verteidigen
	//   eigenes Fahrzeug: Rechtsklick = Einsteigen (P5-M3)
	//   sonst:         ungueltig
	MILSIMCORE_API FMilContextResult Resolve(const FMilContextInput& Input);

	// Anzeigename eines Befehlstyps (Deutsch, fuer HUD/Panel)
	MILSIMCORE_API const TCHAR* DisplayName(const FGameplayTag& CommandType);
}
