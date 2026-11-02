#pragma once

#include "CoreMinimal.h"
#include "MilTacticalProfile.h"
#include "MilReports.generated.h"

// Rückmeldung an den Spieler (Kapitel UT, UT-M12). Rein und ohne Welt testbar: **ob** eine Meldung kommt,
// **wie dringend** sie ist und **wie lange** sie steht. Der Text und der Ort kommen aus dem Spielmodul.
//
// Der Grund für eine eigene Einheit: Ein Sandbox-RTS führt viele Verbände, und jeder von ihnen hat dauernd
// etwas zu melden. Ohne Wiederholsperre und Einstufung ersäuft die wichtige Meldung ("Auftrag nicht
// ausführbar") in der laufenden ("Feindkontakt"). Beides sind Zahlen, keine Oberfläche - also hierhin.

// Art der Meldung. Sie entscheidet über Dringlichkeit und Wiederholsperre.
UENUM(BlueprintType)
enum class EMilReportKind : uint8
{
	Info,				// alles ohne eigene Art (Phasenlinie erreicht, Auftrag erfüllt)
	Contact,			// Feindkontakt
	FlankThreat,		// Gegner in der Flanke oder im Rücken
	HeavyFire,			// unter starkem Feuer
	StrongResistance,	// starker Widerstand: der Angriff kommt nicht durch
	Losses,				// Verluststufe erreicht
	OrderImpossible,	// Befehl nicht ausführbar (abgelehnt oder bei der Ausführung gescheitert)
	OrderFailed,		// laufender Auftrag abgebrochen oder gescheitert
	PositionChange,		// Stellungswechsel, Stellung aufgegeben
	Reserve,			// Reserve greift ein
	LinkLost,			// ohne Verbindung zum Gefechtsstand
	Straggler,			// wartet auf Nachzuegler (Zusammenhalt)
};

// Wie dringend die Meldung ist. Bestimmt Reihenfolge, Farbe und Standzeit in der Anzeige.
UENUM(BlueprintType)
enum class EMilReportUrgency : uint8
{
	Routine,	// läuft mit
	Important,	// der Spieler sollte hinsehen
	Urgent,		// der Spieler muss etwas tun
};

namespace MilSim::Reports
{
	MILSIMCORE_API EMilReportUrgency UrgencyOf(EMilReportKind Kind);

	// Kürzester Abstand zweier Meldungen derselben Art für denselben Verband. Eine Meldung, die jede Sekunde
	// kommt, ist keine Meldung mehr.
	MILSIMCORE_API float MinRepeatSeconds(EMilReportKind Kind);

	// Darf die Meldung jetzt kommen? LastTime < 0 = diese Art wurde für den Verband noch nie gemeldet.
	MILSIMCORE_API bool ShouldReport(EMilReportKind Kind, double Now, double LastTime);

	// Standzeit in der Anzeige nach Dringlichkeit: Was der Spieler tun muss, bleibt länger stehen.
	MILSIMCORE_API float DisplaySeconds(EMilReportUrgency Urgency);

	MILSIMCORE_API const TCHAR* KindName(EMilReportKind Kind);

	// --- Flankenbedrohung (taktisches Profil: FlankReaction) ---

	// Winkel in Grad zwischen der Blickrichtung (Facing) und der Richtung zum Gegner: 0 = genau vorn,
	// 180 = genau hinten. Immer 0..180, die Seite spielt für die Bewertung keine Rolle.
	MILSIMCORE_API float ThreatBearing(float FacingDegrees, const FVector2D& Own, const FVector2D& Enemy);

	// Steht der Gegner in der Flanke oder im Rücken? Vorn ist er die Lage, nicht die Bedrohung - dorthin
	// blickt der Verband ohnehin. Gleicher Ort (Abstand 0) gilt nicht als Flanke: Die Richtung ist dann nicht
	// bestimmbar, und eine Meldung ohne Richtung hilft niemandem.
	MILSIMCORE_API bool IsFlankThreat(float FacingDegrees, const FVector2D& Own, const FVector2D& Enemy);

	// --- Starker Widerstand ---

	// Kommt der Angriff nicht durch? EnemyRatio = gemeldete Feindstärke / eigene (< 0 = unbekannt),
	// LossFraction = Anteil der eigenen Ausfälle 0..1. Entweder steht dort klar mehr Gegner als erwartet,
	// oder der Verband blutet, obwohl der Gegner nicht überlegen ist - beides heißt: Der Spieler muss
	// entscheiden, nicht der Verband.
	MILSIMCORE_API bool IsStrongResistance(float EnemyRatio, float LossFraction);

	// --- Zusammenhalt (taktisches Profil: Cohesion) ---

	// Wartet der Verband auf seine Nachzügler? Lagging = Soldaten mit mehr als dem erlaubten Rückstand,
	// Able = handlungsfähige Soldaten im Auftrag. „Einzelne warten" wartet auf jeden, „Gruppe wartet" erst,
	// wenn ein Drittel zurückbleibt (ein einzelner Erschöpfter hält dort nicht den ganzen Verband auf),
	// „Auftrag fortsetzen" nie.
	MILSIMCORE_API bool WaitsForStragglers(EMilCohesion Cohesion, int32 Lagging, int32 Able);

	// Ab diesem Winkel gilt ein Gegner als Flanke. 60 Grad, nicht 90: Die Front eines Verbandes deckt einen
	// Bereich, nicht eine Linie - was deutlich daneben steht, deckt niemand.
	constexpr float FlankFromDegrees = 60.f;
	// Überlegenheit, ab der der Widerstand als stark gilt
	constexpr float StrongResistanceRatio = 1.5f;
	// Eigene Ausfälle, ab denen auch ein nicht überlegener Gegner als starker Widerstand gilt
	constexpr float StrongResistanceLoss = 0.25f;
}
