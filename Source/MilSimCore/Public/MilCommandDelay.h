#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

// Befehlsverzug und Gefechtsstaende (Kapitel D, D-M4). PLATZHALTER-Werte.
namespace MilSim::CommandDelay
{
	// Laufzeit eines Befehls ueber eine Ebene (Planung eingeschlossen): Zug 5 s, Kompanie 10 s, Bataillon 30 s, Brigade 60 s, Division 120 s
	MILSIMCORE_API float EchelonSeconds(const FGameplayTag& Echelon);
	// Ausfall des Gefechtsstands nach Verlust des Fuehrers, bis der Stellvertreter fuehrt: Kompanie 60 s, Bataillon 180 s, Brigade 300 s
	MILSIMCORE_API float OutageSeconds(const FGameplayTag& Echelon);
	// Verzug ueber den Befehlsweg (oberste Ebene zuerst): Summe der Ebenen
	MILSIMCORE_API float PathSeconds(TConstArrayView<FGameplayTag> EchelonsFromTop);
}
