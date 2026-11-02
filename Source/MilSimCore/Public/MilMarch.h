#pragma once

#include "CoreMinimal.h"
#include "MilMarch.generated.h"

// Marscharten (Kapitel UT, UT-M10). Rein und ohne Welt testbar: Tempo, Abstände, Vorausgruppe und
// Verhalten bei Feindkontakt je Marschart.

UENUM(BlueprintType)
enum class EMilMarchType : uint8
{
	// Keine gewaehlte Marschart: Der Verband marschiert wie bisher. Das ist der Standard und muss es bleiben -
	// eine Marschart aendert Tempo, Wegwahl und Abstaende, und das darf nur geschehen, wo sie befohlen wurde.
	Normal,
	Road,		// Strassenmarsch: auf Strassen, zuegig, dichte Marschordnung
	Cross,		// Gelaendemarsch: abseits der Strassen, mittleres Tempo
	Covered,	// verdeckter Marsch: Deckung und Gelaendedeckung nutzen, langsam
	Forced,		// Eilmarsch: hoechstes Tempo, kostet Kraft
	Combat,		// Gefechtsmarsch: jederzeit feuerbereit, weite Abstaende, Vorausgruppe
};

namespace MilSim::March
{
	// Faktor auf die Marschgeschwindigkeit
	MILSIMCORE_API float SpeedFactor(EMilMarchType March);

	// Faktor auf die Wegkosten der Strasse: Unter 1 zieht der Weg Strassen noch staerker an als sonst
	MILSIMCORE_API float RoadCostFactor(EMilMarchType March);

	// Faktor auf die Abstaende in der Marschordnung: Im Gefechtsmarsch weiter (ein Feuerschlag trifft
	// weniger), im Strassenmarsch dichter
	MILSIMCORE_API float SpacingFactor(EMilMarchType March);

	// Einen eigenen Faktor fuer die Erschoepfung braucht es nicht: Sie haengt am tatsaechlichen Tempo
	// (MilSim::Fatigue::Delta rechnet mit dem Anteil der Hoechstgeschwindigkeit). Der Eilmarsch zehrt
	// deshalb von sich aus mehr, der verdeckte Marsch schont.

	// Marschiert eine Vorausgruppe vor dem Verband? Wenn ja, in diesem Abstand (cm)
	MILSIMCORE_API bool HasVanguard(EMilMarchType March);
	MILSIMCORE_API float VanguardDistanceCm(EMilMarchType March);

	// Deckung auf dem Weg nutzen (langsamer, dafuer schlechter zu sehen)
	MILSIMCORE_API bool UsesCover(EMilMarchType March);

	// Das Verhalten bei Feindkontakt je Marschart steht bei MilSim::Tactical (MilTacticalProfile.h): Dort
	// wohnt EMilContactBehavior, und dieser Header muss frei von Abhaengigkeiten bleiben - die Auftragsoptionen
	// brauchen ihn, und MilTacticalProfile braucht die Auftragsoptionen.

	MILSIMCORE_API const TCHAR* MarchName(EMilMarchType March);

	// Abstand der Vorausgruppe im Gefechtsmarsch
	constexpr float CombatVanguardCm = 20000.f;	// 200 m
	// im Gelaendemarsch kuerzer
	constexpr float CrossVanguardCm = 10000.f;	// 100 m
}
