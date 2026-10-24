#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

// Gefechtsbreiten je Ebene und Auftragsart (Vorgabe des Benutzers 2026-10-24, docs/CONCEPT_WORLD.md Paragraph 10).
// Im Angriff wird zusammengefasst, in der Verteidigung breiter gestaffelt. Die Tabelle gibt Spannen an; hier steht
// je Ebene ein Wert aus dem unteren Drittel der Spanne - die obere Grenze gilt fuer weite, uebersichtliche Raeume,
// die wir auf einer Gefechtskarte selten haben.
//
//  Einheit                      Angriff        Verteidigung
//  Gruppe (8-12)                50-150 m       100-300 m
//  Zug (30-50)                  200-500 m      300-800 m
//  Kompanie (100-200)           0,5-1,5 km     1-3 km
//  Bataillon (500-1000)         2-5 km         3-10 km
//  Brigade (3000-5000)          5-15 km        10-30 km
//  Division                     20-50 km       30-100 km
namespace MilSim::Formation
{
	enum class EMilFrontageTask : uint8
	{
		Attack,		// Angriff, Vorruecken, Marsch: enger
		Defend		// Verteidigen, Halten, Sichern, Verzoegern: breiter
	};

	// Gefechtsbreite in Zentimetern; 0, wenn die Ebene unbekannt ist (dann gilt der Abstand aus der Formation)
	MILSIMCORE_API float FrontageCm(const FGameplayTag& Echelon, EMilFrontageTask Task);

	// Auftragsart aus dem laufenden Befehl eines Verbandes (unbekannt/kein Befehl = Angriff, also eng)
	MILSIMCORE_API EMilFrontageTask FrontageTaskFor(const FGameplayTag& CommandType);
}
