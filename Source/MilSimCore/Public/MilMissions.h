#pragma once

#include "CoreMinimal.h"
#include "MilMissions.generated.h"

// Neue Aufträge (Kapitel UT, UT-M11): Aufklärung, Sichern, Sammeln, Reserve. Rein und ohne Welt testbar:
// Wo die Posten eines Sicherungsauftrags stehen, wann eine Reserve eingreift, wie weit ein Spähtrupp vorgeht.

// Auslöser, die eine Reserve von selbst eingreifen lassen. Alles 0 = nur auf Befehl.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilReserveTrigger
{
	GENERATED_BODY()

	// Eingreifen, wenn der zu stützende Verband unter diesen Anteil seiner Ausgangsstärke fällt (0 = nie)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0", ClampMax = "1"))
	float NeighbourStrengthBelow = 0.f;

	// Eingreifen, wenn ein gemeldeter Gegner näher an den eigenen Raum kommt als dieser Abstand (0 = nie)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0", Units = "Centimeters"))
	float EnemyWithinCm = 0.f;

	// Spätestens nach dieser Zeit eingreifen (0 = ohne Zeitgrenze)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0", Units = "Seconds"))
	float AfterSeconds = 0.f;

	bool IsDefault() const
	{
		return NeighbourStrengthBelow <= 0.f && EnemyWithinCm <= 0.f && AfterSeconds <= 0.f;
	}
};

// Warum die Reserve eingreift (für Meldung und Test)
UENUM(BlueprintType)
enum class EMilCommitReason : uint8
{
	None,
	NeighbourWeak,	// der gestützte Verband ist zu schwach geworden
	EnemyClose,		// der Gegner ist zu nahe
	TimeElapsed,	// die Wartezeit ist abgelaufen
};

namespace MilSim::Missions
{
	// --- Reserve ---

	// Soll die Reserve eingreifen? NeighbourStrength 0..1 (Anteil der Ausgangsstärke, < 0 = unbekannt),
	// EnemyDistanceCm = Abstand des nächsten gemeldeten Gegners (< 0 = keiner gemeldet), WaitedSeconds seit
	// Beginn des Auftrags.
	MILSIMCORE_API EMilCommitReason ShouldCommitReserve(const FMilReserveTrigger& Trigger, float NeighbourStrength,
		float EnemyDistanceCm, float WaitedSeconds);

	MILSIMCORE_API const TCHAR* CommitReasonName(EMilCommitReason Reason);

	// --- Sichern ---

	// Posten eines Sicherungsauftrags: gleichmäßig auf einem Ring um die Mitte, der erste in Richtung Facing
	// (Grad). Ein einzelner Posten steht in der Mitte - ein Ring aus einem Mann ist keine Sicherung, sondern
	// ein Posten mit Umweg.
	MILSIMCORE_API void SecurePosts(const FVector2D& Centre, float RadiusCm, int32 Count, float FacingDegrees,
		TArray<FVector2D>& OutPosts);

	// Radius eines Sicherungsrings für diese Zahl von Posten: so weit, dass sie sich sehen, aber Abstand
	// halten (MinPostSpacingCm zwischen zwei Posten).
	MILSIMCORE_API float SecureRadiusFor(int32 Count, float WishedRadiusCm);

	// --- Aufklärung ---

	// Sprungziele eines Spähtrupps von From nach To: Er geht nicht in einem Zug, sondern in Sprüngen, und
	// hält zwischen den Sprüngen, um zu beobachten. Liefert die Haltepunkte einschließlich des Ziels.
	MILSIMCORE_API void ReconLegs(const FVector2D& From, const FVector2D& To, float LegLengthCm,
		TArray<FVector2D>& OutLegs);

	// Abstand zweier Posten eines Sicherungsrings
	constexpr float MinPostSpacingCm = 1500.f;
	// Länge eines Sprungs bei der Aufklärung. 100 m, nicht 150: Ein Spähtrupp braucht bei seinem Tempo
	// (verdeckter Marsch, 0,6) für 150 m fast drei Minuten – das Springen wäre im Spiel nicht zu erkennen.
	constexpr float ReconLegCm = 10000.f;		// 100 m
	// Beobachtungshalt zwischen zwei Sprüngen
	constexpr float ReconObserveSeconds = 20.f;
	// AU-M4 (2026-11-16): aufgesessene Aufklärer (Spähwagen) springen weiter - von Halt zu Halt, beobachtet wird mit
	// dem Mast im Stand. 400 m: bei verdecktem Marsch im Fahrzeugtempo rund eine Minute je Sprung.
	constexpr float ReconLegMountedCm = 40000.f;
	// Wie lange ein gesehener Kontakt als frisch für die Meldung gilt
	constexpr double ReconReportFreshSeconds = 4.0;
}
