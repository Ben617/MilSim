#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilDefence.h"
#include "MilWithdraw.h"
#include "MilMarch.h"
#include "MilMissions.h"
#include "MilStructureSlot.h"
#include "MilCommandTypes.generated.h"

struct FMilUnitStore;

UENUM(BlueprintType)
enum class EMilCommandRejectReason : uint8
{
	None,
	NoUnits,		// keine (eigenen, existierenden) Einheiten
	UnknownType,	// Befehlstyp nicht unterstuetzt
	InvalidTarget,	// Ziel fehlt oder ungueltig
	NotOwnGroup,	// Fahrzeug gehoert nicht zur eigenen Gruppe (P5-M3)
	NoSeat,			// kein freier Sitz bzw. nicht im Fahrzeug (P5-M3)
	FormationNotAllowed,	// Formation fuer die Ebene des Verbandes nicht erlaubt (F-M1)
};

MILSIMCORE_API const TCHAR* LexToString(EMilCommandRejectReason Reason);

// Grund der Ablehnung in der Sprache des Spielers (UT-M12). LexToString liefert den Namen fuer das
// Protokoll; hier steht, was in der Meldung "Befehl nicht ausfuehrbar" nach dem Doppelpunkt erscheint.
MILSIMCORE_API const TCHAR* RejectReasonText(EMilCommandRejectReason Reason);

// Haltung beim Bewegen (P4-M1)
UENUM(BlueprintType)
enum class EMilPosturePolicy : uint8
{
	Auto,   // zum Bewegen aufstehen (spaeter: unter Unterdrueckung kriechen, P4-M6)
	Keep,   // Haltung beibehalten (langsam im Liegen/Knien)
};

// Abbruchbedingungen eines Auftrags (P4-M1); Standard: keine
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilOrderAbortConditions
{
	GENERATED_BODY()

	// Abbruch, wenn dieser Anteil der Einheiten ausgefallen ist (1 = nie)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0", ClampMax = "1"))
	float MaxLossFraction = 1.f;

	// Abbruch nach dieser Zeit in Sekunden Simulationszeit (0 = nie)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0"))
	float TimeLimitSeconds = 0.f;

	// Abbruch, wenn die Munition unter diesen Anteil des Ausgangsbestands faellt (0 = nie)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0", ClampMax = "1"))
	float MinAmmoFraction = 0.f;

	// Abbruch, wenn die mittlere Moral der handlungsfaehigen Einheiten unter diesen Wert faellt (0 = nie, P4-M6)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0", ClampMax = "1"))
	float MinMorale = 0.f;
};

// Variante eines Angriffs (Kapitel UT, UT-M3). Keine eigenen Befehle, sondern eine Spielart desselben:
// Derselbe Angriffsbefehl wird vorsichtig, breit oder mit Schwerpunkt ausgefuehrt. Die Variante schlaegt das
// taktische Profil - ein vorsichtiger Angriff bleibt auch fuer einen draufgaengerischen Verband vorsichtig.
UENUM(BlueprintType)
enum class EMilAttackVariant : uint8
{
	Direct,		// schnellster Weg zum Ziel (wie bisher)
	Cautious,	// langsamer, mit haeufiger Deckungssuche
	Wide,		// grosse Frontbreite, geringe Tiefe
	Focused,	// Kraefte auf einer Seite konzentriert, schmale Front
	ToLine,		// bis zu einer Ziellinie, dort anhalten und halten
	AndHold,	// nach Erreichen des Ziels in die Verteidigung uebergehen
};

// Ausfuehrungsoptionen eines Auftrags (P4-M1); werden mit der Anforderung uebertragen
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilOrderOptions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	int32 Priority = 0;

	// FW-M4: Bauen am Graben (Bauvorschau); None = frei bauen
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	EMilTrenchAttach TrenchAttach = EMilTrenchAttach::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	EMilPosturePolicy PosturePolicy = EMilPosturePolicy::Auto;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	FMilOrderAbortConditions Abort;

	// Erlaubtes Verhalten (MilSim.Behavior.*, ab P4-M4/M7 ausgewertet)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	FGameplayTagContainer AllowedBehaviors;

	// Feuereroeffnungsentfernung (UT-M6): Erst feuern, wenn der Gegner naeher ist als dieser Wert in cm.
	// 0 = keine Vorgabe (es gilt die Waffenreichweite). So laesst sich ein Hinterhalt legen, ohne auf
	// grosse Entfernung zu verraten, wo man steht.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0", Units = "Centimeters"))
	float FireAtRangeCm = 0.f;

	// Variante eines Angriffs (UT-M3); gilt fuer MilSim.Command.{Assault,Move,MoveFast}. In den Optionen und
	// nicht in der Anforderung, weil der Auftrag sie weitertragen muss: Die Formation liest sie noch, waehrend
	// der Verband marschiert.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	EMilAttackVariant AttackVariant = EMilAttackVariant::Direct;

	// Variante der Verteidigung (UT-M8); gilt fuer MilSim.Command.{Defend,Hold,Delay,Secure,Fortify}.
	// Wie die Angriffsvariante in den Optionen, damit der Auftrag sie weitertraegt.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	EMilDefenceVariant DefenceVariant = EMilDefenceVariant::Hold;

	// Haltebedingungen (UT-M8): bis wann bzw. bis zu welchen Verlusten die Stellung gehalten wird
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	FMilHoldConditions Hold;

	// Variante des Ausweichens (UT-M9); gilt fuer MilSim.Command.Withdraw
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	EMilWithdrawVariant WithdrawVariant = EMilWithdrawVariant::Fast;

	// Marschart (UT-M10); gilt fuer MilSim.Command.{Move,MoveFast,MoveSlow}
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	EMilMarchType MarchType = EMilMarchType::Normal;

	// Ausloeser einer Reserve (UT-M11); gilt fuer MilSim.Command.Reserve
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	FMilReserveTrigger ReserveTrigger;

	// Teilauftrag einer Befehlskette (D-M3): Die Abbruchbedingungen gelten fuer den Verbandsauftrag, nicht fuer
	// diesen Teilauftrag - auch nicht die Verlustgrenze aus dem taktischen Profil (UT-M1). Sonst braechen die
	// Teilauftraege ab, bevor die Kette neu planen kann.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	bool bAbortHandledByParent = false;
};

// Befehlsanforderung: was ein Spieler (oder spaeter eine KI) moechte. Enthaelt nur IDs und Werte,
// damit sie spaeter unveraendert als Server-RPC uebertragen werden kann.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCommandRequest
{
	GENERATED_BODY()

	// Fraktion des Anfragenden; nur Einheiten dieser Fraktion werden befehligt
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim", meta = (Categories = "MilSim.Faction"))
	FGameplayTag IssuerFaction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim", meta = (Categories = "MilSim.Command"))
	FGameplayTag CommandType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	TArray<FMilUnitId> Units;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FVector TargetLocation = FVector::ZeroVector;

	// Zusatzparameter als Tag (z. B. Formation bei SetFormation)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FGameplayTag ParameterTag;

	// Ziel-Einheit (z. B. bei Attack)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FMilUnitId TargetUnit;

	// Fahrzeuge (P5-M3): Zielfahrzeug (Einsteigen) bzw. befehligte Fahrzeuge
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FMilVehicleId TargetVehicle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	TArray<FMilVehicleId> Vehicles;

	// Ausfuehrungsoptionen fuer Auftraege (Prioritaet, Haltung, Abbruchbedingungen)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FMilOrderOptions Options;

	// Einsatzregel nur voruebergehend (K-M3, Taktik/KI): setzt die wirksame Regel ohne eigene Einstellung von Verband oder Soldat
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	bool bTemporaryROE = false;

	// Ausrichtung des Ziels (Z-M1, z. B. Bauwerk aus der Bauvorschau); sonst bestimmt der Befehl sie selbst
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	bool bHasTargetYaw = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	float TargetYaw = 0.f;

	// Streifen des Auftrags (D-M2): Achse und Breite; Breite 0 = keiner (dann gilt ein Streifen der Fraktion, in dem das Ziel liegt)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FVector2D LaneStart = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FVector2D LaneEnd = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	float LaneWidth = 0.f;

	// D-M4: ohne Befehlsverzug (interne Befehle der Systeme, z. B. Anmarsch zum Gebaeude)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	bool bImmediate = false;

	// Bauen entlang einer gezeichneten Linie (Korrektur 2026-11-13, z. B. Graben): Punkte der Linie in Zeichenreihenfolge.
	// Mit mindestens zwei Punkten legt der Baubefehl Abschnitt fuer Abschnitt entlang der Linie an; TargetYaw = 180 dreht
	// dann die Front aller Abschnitte um (sonst zeigt sie vom Schwerpunkt der Bauenden weg).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	TArray<FVector> PathPoints;

	// FU-M1: Schuss je Rohr (Steilfeuer aus dem Panel); 0 = Vorgabe der Waffe
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	int32 FireRounds = 0;

	// FU-M1: laufender Luftunterstuetzungseinsatz, der ein neues Ziel bekommt; INDEX_NONE = neuer Einsatz
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	int32 SupportMissionId = INDEX_NONE;

};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCommandResult
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MilSim")
	FMilCommandId CommandId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MilSim")
	EMilCommandRejectReason RejectReason = EMilCommandRejectReason::None;

	// Tatsaechlich befehligte Einheiten (nach Filterung)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MilSim")
	int32 NumUnits = 0;

	bool IsAccepted() const { return RejectReason == EMilCommandRejectReason::None; }
};

namespace MilSim::Commands
{
	// Verteidigungsartiger Auftrag (UT-M8): Fuer diese gelten Variante und Haltebedingungen der Verteidigung
	MILSIMCORE_API bool IsDefensiveType(const FGameplayTag& CommandType);
	MILSIMCORE_API bool IsSupportedType(const FGameplayTag& CommandType);
	// FU-M1: Befehle aus dem Panel Feuerunterstuetzung (Steilfeuer, Feuer einstellen, Luftunterstuetzung) - ohne Einheiten gueltig
	MILSIMCORE_API bool IsPanelType(const FGameplayTag& CommandType);
	MILSIMCORE_API bool RequiresTarget(const FGameplayTag& CommandType);
	MILSIMCORE_API bool RequiresParameterTag(const FGameplayTag& CommandType);

	// Prueft eine Anforderung gegen den aktuellen Zustand. OutUnits enthaelt die gueltigen Einheiten
	// (existierend, eigene Fraktion, handlungsfaehig, eindeutig, in Anforderungsreihenfolge).
	MILSIMCORE_API EMilCommandRejectReason Validate(const FMilCommandRequest& Request, const FMilUnitStore& Store, TArray<FMilUnitId>& OutUnits);
}
