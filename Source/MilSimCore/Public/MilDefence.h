#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilDefence.generated.h"

// Verteidigung, Verzoegerung und Stellungsbau (Kapitel UT, UT-M8). Rein und ohne Welt testbar:
// Was eine Variante der Verteidigung aendert, wann eine Stellung aufgegeben wird, und wie eine
// Gruppenstellung aus Schuetzenloechern aussieht.

// Varianten der Verteidigung. Sie aendern nicht den Auftrag (Ort halten), sondern wie er gefuehrt wird.
UENUM(BlueprintType)
enum class EMilDefenceVariant : uint8
{
	Hold,			// Stellung halten, Feuer auf volle Waffenreichweite (wie bisher)
	Mobile,			// Wechselstellungen: unter Feuer in die Ausweichstellung wechseln
	Screen,			// Sichern: beobachten, spaet feuern, bei Druck zurueck - haelt den Raum, nicht den Punkt
	StrongPoint,	// Stuetzpunkt: ausbauen und nicht weichen, Rundumverteidigung
	Reverse,		// Hinterhangstellung: Feuer erst auf kurze Entfernung, dafuer gedeckt gegen Fernfeuer
};

// Haltebedingungen eines Verteidigungs- oder Verzoegerungsauftrags. Alles 0/false = halten bis zum Befehl.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilHoldConditions
{
	GENERATED_BODY()

	// Stellung aufgeben, sobald dieser Anteil der Soldaten ausgefallen ist (0 = keine Grenze)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0", ClampMax = "1"))
	float ReleaseLossFraction = 0.f;

	// Stellung so lange halten, dann aufgeben (0 = ohne Zeitgrenze)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0", Units = "Seconds"))
	float HoldSeconds = 0.f;

	// Aufgeben, wenn der Gegner mindestens so stark ueberlegen ist (2 = doppelt; 0 = egal)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0"))
	float ReleaseEnemyRatio = 0.f;

	// Darf der Verband einem weichenden Gegner nachstossen? Standard: nein - die Stellung ist der Auftrag.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	bool bAllowPursuit = false;

	bool IsDefault() const
	{
		return ReleaseLossFraction <= 0.f && HoldSeconds <= 0.f && ReleaseEnemyRatio <= 0.f && !bAllowPursuit;
	}
};

// Warum eine Stellung aufgegeben wird (fuer Meldung und Test)
UENUM(BlueprintType)
enum class EMilReleaseReason : uint8
{
	None,
	Losses,			// Verlustgrenze erreicht
	TimeElapsed,	// Haltezeit abgelaufen
	Overmatched,	// Gegner zu stark
};

// Ein geplantes Bauwerk der Gruppenstellung: Lage relativ zur Mitte der Stellung (X vorn, Y rechts),
// Drehung relativ zur Front und die Art des Bauwerks (MilSim.Structure.*).
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilPlannedWork
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MilSim")
	FVector2D Offset = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MilSim")
	float Yaw = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "MilSim")
	FGameplayTag StructureType;

	// Index des Soldaten in der uebergebenen Liste, fuer den dieses Bauwerk gedacht ist (INDEX_NONE = fuer alle,
	// etwa ein Verbindungsgraben)
	UPROPERTY(BlueprintReadOnly, Category = "MilSim")
	int32 ForMember = INDEX_NONE;
};

// Was ein Soldat in der Stellung bekommt. Haengt an seiner Aufgabe, nicht an seinem Namen.
UENUM(BlueprintType)
enum class EMilPositionRole : uint8
{
	Rifleman,		// Schuetzenloch
	MachineGunner,	// MG-Stellung (breiter, mit Schussfeld zur Seite)
	Leader,			// Unterstand hinter der Linie (beobachten, fuehren)
	AntiTank,		// Schuetzenloch an der Flanke, Schussfeld in die Panzerannaeherung
};

// Ausbaustufe: Je hoeher, desto mehr Arbeit und desto besser der Schutz.
UENUM(BlueprintType)
enum class EMilFortifyLevel : uint8
{
	Scrape,		// Deckungsloch: schnell, liegend
	Foxhole,	// Schuetzenloch: knieend, Deckungssektor
	Connected,	// ausgebaut: Loecher durch Graeben verbunden, Unterstand fuer den Fuehrer
};

namespace MilSim::Defence
{
	// --- Varianten ---

	// Faktor auf die Feuereroeffnungsentfernung. Sichern und Hinterhang feuern spaet, um nicht zu verraten,
	// wo die Stellung liegt; Stuetzpunkt feuert auf volle Entfernung.
	MILSIMCORE_API float VariantEngageRangeFactor(EMilDefenceVariant Variant);

	// Wechselt der Verband unter Feuer die Stellung?
	MILSIMCORE_API bool VariantSwitchesPositions(EMilDefenceVariant Variant);

	// Wie weit wird ausgebaut, wenn Zeit bleibt
	MILSIMCORE_API EMilFortifyLevel VariantFortifyLevel(EMilDefenceVariant Variant);

	// Haelt die Variante den Punkt (Stuetzpunkt, Halten) oder den Raum (Sichern)?
	MILSIMCORE_API bool VariantHoldsGround(EMilDefenceVariant Variant);

	// Anteil der Soldaten, der bei dieser Variante Posten steht, waehrend die uebrigen bauen oder ruhen
	MILSIMCORE_API float VariantSentryFraction(EMilDefenceVariant Variant);

	MILSIMCORE_API const TCHAR* VariantName(EMilDefenceVariant Variant);

	// --- Haltebedingungen ---

	// Soll die Stellung aufgegeben werden? LossFraction 0..1, HeldSeconds seit Einnahme, EnemyRatio = Stärke
	// des Gegners geteilt durch die eigene (0 = unbekannt). Die Variante kann strenger sein als die Bedingung:
	// Ein Stuetzpunkt weicht nicht wegen Ueberlegenheit, ein Sicherungsauftrag weicht früher.
	MILSIMCORE_API EMilReleaseReason ShouldReleasePosition(const FMilHoldConditions& Conditions, EMilDefenceVariant Variant,
		float LossFraction, float HeldSeconds, float EnemyRatio);

	// Darf nachgestossen werden? Nur wenn es der Auftrag erlaubt und die Variante nicht den Punkt haelt.
	MILSIMCORE_API bool MayPursue(const FMilHoldConditions& Conditions, EMilDefenceVariant Variant);

	MILSIMCORE_API const TCHAR* ReleaseReasonName(EMilReleaseReason Reason);

	// --- Verzoegerung ---

	// Naechste Linie, hinter die ausgewichen wird: die erste Linie hinter der aktuellen Lage in Richtung
	// -Forward. Lines sind die Mitten der gezogenen Phasenlinien in Marschrichtung geordnet oder nicht -
	// entscheidend ist der Abstand entlang Forward. Liefert false, wenn keine Linie dahinter liegt.
	MILSIMCORE_API bool NextDelayLine(TConstArrayView<FVector2D> Lines, const FVector2D& At, const FVector2D& Forward,
		FVector2D& OutNext);

	// --- Gruppenstellung (Vorgabe des Benutzers 2026-11-02) ---

	// Plant die Stellung einer Gruppe: je Soldat ein Bauwerk an seinem Platz in der Linie, MG an die Flanke
	// mit Schussfeld nach aussen, Fuehrer dahinter. Members gibt die Aufgaben in der Reihenfolge der Soldaten.
	// Frontage ist die Breite der Stellung in cm (0 = Standardabstand je Soldat).
	MILSIMCORE_API void PlanGroupPosition(TConstArrayView<EMilPositionRole> Members, EMilFortifyLevel Level,
		float FrontageCm, TArray<FMilPlannedWork>& OutWorks);

	// Arbeit in Soldaten-Sekunden fuer diesen Plan (Summe der BuildWork; hier nur die Stufe, die Werte
	// stehen in den Bauwerken selbst)
	MILSIMCORE_API float LevelWorkFactor(EMilFortifyLevel Level);

	// Abstand zweier Schuetzenloecher in der Linie: weit genug, dass eine Granate nicht zwei trifft
	constexpr float HoleSpacingCm = 1000.f;
	// Der Fuehrer liegt so weit hinter der Linie
	constexpr float LeaderDepthCm = 1500.f;
}
