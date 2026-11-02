#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilCommandTypes.h"
#include "MilMarch.h"
#include "MilTacticalProfile.generated.h"

// Taktisches Profil (Kapitel UT, docs/CONCEPT_UNITTACTICS.md): **wie** ein Verband seine Auftraege ausfuehrt.
// Aus wenigen Grundbefehlen entstehen damit unterschiedliche Spielweisen - dieselbe Gruppe greift vorsichtig
// oder draufgaengerisch an, ohne dass es zwei Befehle braucht.
//
// Entscheidungen des Benutzers (2026-10-26):
//  - **Der Befehl schlaegt das Profil.** Das Profil fuellt nur, was der Befehl offenlaesst: Ein "vorsichtiger
//    Angriff" bleibt auch fuer eine aggressive Einheit vorsichtig; sie geht innerhalb dessen zuegiger vor.
//  - **Das Profil haengt am Verband**, wird nach unten vererbt und kann je Unterverband ueberschrieben werden.
//    Kein Profil je einzelnem Soldaten.
//  - **Es gibt das Profil nur als Vorlage** (dieses Data Asset), nicht als elf Regler je Verband. Wer eine
//    andere Mischung braucht, legt eine neue Vorlage an - eine Datei, kein Code.

// Wie zuegig und wie risikobereit der Verband vorgeht
UENUM(BlueprintType)
enum class EMilAggression : uint8
{
	Cautious,	// vorsichtig: langsamer, haeufiger Deckung, frueher anhalten
	Balanced,
	Aggressive,	// aggressiv: zuegiger, nimmt mehr Risiko
};

// Wie streng der Verband am Befehl klebt bzw. selbst entscheidet (ab UT-M2 wirksam)
UENUM(BlueprintType)
enum class EMilAutonomy : uint8
{
	Strict,		// streng befehlsgebunden
	Normal,
	Independent,
};

UENUM(BlueprintType)
enum class EMilFormationDiscipline : uint8
{
	Loose,
	Normal,
	Strict,
};

UENUM(BlueprintType)
enum class EMilCoverPriority : uint8
{
	Low,
	Normal,
	High,
	VeryHigh,
};

// Wie frei gefeuert wird; fuellt die Einsatzregel des Verbandes, wenn er keine eigene hat
UENUM(BlueprintType)
enum class EMilFireDiscipline : uint8
{
	HoldFire,	// Feuer halten
	Aimed,		// gezielt (nur sichere Ziele) - bis UT-M6 wie "Feuer frei" behandelt
	FireAtWill,
};

// Ab welchem Anteil Verluste der Verband seinen Auftrag abbricht (fuellt FMilOrderAbortConditions)
UENUM(BlueprintType)
enum class EMilLossTolerance : uint8
{
	Low,		// bricht frueh ab
	Normal,
	High,		// haelt lange durch
};

UENUM(BlueprintType)
enum class EMilContactBehavior : uint8
{
	Avoid,		// meiden
	Observe,	// beobachten
	Fix,		// binden
	Attack,		// angreifen
};

UENUM(BlueprintType)
enum class EMilCohesion : uint8
{
	WaitForEach,	// Einzelne warten
	WaitForGroup,	// Gruppe wartet
	Continue,		// Auftrag fortsetzen
};

UENUM(BlueprintType)
enum class EMilAmmoDiscipline : uint8
{
	Sparing,
	Normal,
	Heavy,
};

UENUM(BlueprintType)
enum class EMilFlankReaction : uint8
{
	Report,		// melden
	Turn,		// Formation drehen
	Withdraw,	// ausweichen
};

// Wonach ein Schuetze unter mehreren sichtbaren Gegnern waehlt (UT-M6)
UENUM(BlueprintType)
enum class EMilTargetPriority : uint8
{
	Nearest,	// der naechste - wie bisher
	Dangerous,	// der gefaehrlichste: wer gerade feuert bzw. schwer bewaffnet ist
};

UENUM(BlueprintType)
enum class EMilNoContactBehavior : uint8
{
	Continue,	// Auftrag fortsetzen
	Hold,		// halten
	Rally,		// sammeln
};

// Eine Profilvorlage ("Vorsichtig", "Standard", "Draufgaenger" ...)
UCLASS(BlueprintType)
class MILSIMCORE_API UMilTacticalProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil", meta = (MultiLine = "true"))
	FText Description;

	// --- Ab UT-M1 wirksam ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Wirksam")
	EMilAggression Aggression = EMilAggression::Balanced;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Wirksam")
	EMilCoverPriority CoverPriority = EMilCoverPriority::Normal;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Wirksam")
	EMilFireDiscipline FireDiscipline = EMilFireDiscipline::FireAtWill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Wirksam")
	EMilLossTolerance LossTolerance = EMilLossTolerance::Normal;

	// --- Ab UT-M2 wirksam (hier schon beschrieben, damit die Vorlagen vollstaendig sind) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Spaeter")
	EMilAutonomy Autonomy = EMilAutonomy::Normal;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Spaeter")
	EMilFormationDiscipline FormationDiscipline = EMilFormationDiscipline::Normal;

	// Angreifen als Grundwert: Ein Verband ohne eigene Wahl soll sich verhalten wie vor Kapitel UT.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Spaeter")
	EMilContactBehavior ContactBehavior = EMilContactBehavior::Attack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Spaeter")
	EMilCohesion Cohesion = EMilCohesion::WaitForGroup;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Spaeter")
	EMilAmmoDiscipline AmmoDiscipline = EMilAmmoDiscipline::Normal;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Spaeter")
	EMilFlankReaction FlankReaction = EMilFlankReaction::Report;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Spaeter")
	EMilNoContactBehavior NoContactBehavior = EMilNoContactBehavior::Continue;

	// Zielwahl (UT-M6)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Profil|Wirksam")
	EMilTargetPriority TargetPriority = EMilTargetPriority::Nearest;
};

struct FMilOrgAIParams;

namespace MilSim::Tactical
{
	// Wirkung der vier Parameter aus UT-M1. Reine Funktionen von den Stufen auf Zahlen - damit stehen die Werte
	// an einer Stelle und sind ohne Welt pruefbar.

	// Faktor auf die Marschgeschwindigkeit bei Angriff und Vorgehen (vorsichtig langsamer, aggressiv zuegiger)
	MILSIMCORE_API float SpeedFactor(EMilAggression Aggression);

	// Unterdrueckung, ab der ein Soldat Deckung sucht (hohe Prioritaet = frueher)
	MILSIMCORE_API float CoverSuppressionThreshold(EMilCoverPriority Priority);

	// Sucht der Verband auch ohne Feindkontakt Deckung, sobald Gefahr in der Naehe ist?
	MILSIMCORE_API bool SeeksCoverWithoutContact(EMilCoverPriority Priority);

	// Anteil Verluste, ab dem ein Auftrag abgebrochen wird (1 = nie)
	MILSIMCORE_API float AbortLossFraction(EMilLossTolerance Tolerance);

	// Einsatzregel (MilSim.ROE.*) zur Feuerdisziplin; ungueltiges Tag = keine Vorgabe
	MILSIMCORE_API FGameplayTag ROEFor(EMilFireDiscipline Discipline);

	// --- UT-M2 ---

	// Die Entscheidungen der Verbands-KI (UMilOrgAISubsystem) nach dem Profil verschieben: Aggressivitaet,
	// Verlusttoleranz, Munitionserhalt, Kontaktverhalten und Eigenstaendigkeit. Reine Funktion auf den
	// Parametern - damit ist ohne Welt pruefbar, dass ein vorsichtiges Profil anders entscheidet als ein
	// draufgaengerisches.
	MILSIMCORE_API void ApplyToOrgAI(const UMilTacticalProfile& Profile, FMilOrgAIParams& Params);

	// Toleranz am Sollplatz der Formation in cm (UT-M7): locker laesst mehr Spiel, strikt haelt den Platz genau
	MILSIMCORE_API float FormationTolerance(EMilFormationDiscipline Discipline);

	// Verhalten bei Feindkontakt je Marschart (UT-M10), wenn der Spieler nichts anderes vorgibt: Der
	// Gefechtsmarsch nimmt den Kampf an, verdeckter und Eilmarsch weichen aus, die uebrigen melden.
	MILSIMCORE_API EMilContactBehavior ContactBehaviorForMarch(EMilMarchType March);

	// --- UT-M3: Varianten des Angriffs ---

	// Faktor auf die Marschgeschwindigkeit. Die Variante schlaegt das Profil: Wo sie etwas sagt (vorsichtig),
	// gilt ihr Wert; wo sie nichts sagt, bleibt es beim Profil.
	MILSIMCORE_API float VariantSpeedFactor(EMilAttackVariant Variant, bool& bOutOverridesProfile);

	// Faktor auf die Gefechtsbreite des Verbandes (breit macht Front, Schwerpunkt macht schmal)
	MILSIMCORE_API float VariantFrontageFactor(EMilAttackVariant Variant);

	// Was der Verband tut, wenn er am Ziel ist: ungueltiges Tag = nichts weiter, sonst dieser Folgebefehl
	MILSIMCORE_API FGameplayTag VariantFollowUpCommand(EMilAttackVariant Variant);
}
