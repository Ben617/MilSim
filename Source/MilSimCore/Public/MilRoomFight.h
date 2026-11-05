#pragma once

#include "CoreMinimal.h"
#include "MilRoomFight.generated.h"

// Feuerkampf im Raum (Kapitel KA, KA-M9 / C5). Das Raeumen Raum fuer Raum gibt es seit H2-M5: Reihenfolge der
// Raeume per Breitensuche, Aufstellung an der Tuer, Handgranate vor dem Eintritt, dann Nahkampfrunden mit
// Engstellenfaktor (Tuer bzw. Treppe). Was fehlte, war der **Schusswechsel beim Eintritt**: Wer in einen
// besetzten Raum geht, wird beschossen, bevor es zum Nahkampf kommt - der Verteidiger ist auf die Tuer
// eingerichtet, der Eintretende sieht den Raum erst.
//
// Hier steht die Rechnung dafuer: Wer trifft wen. Deterministisch aus einem Zufallsstrom, ohne Welt testbar.
// Der Schaden selbst bleibt Sache des Spielmoduls (Waffenschaden, Schutz, Unterdrueckung).

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilRoomFightParams
{
	GENERATED_BODY()

	// Trefferchance eines Verteidigers, der auf die Tuer eingerichtet ist (je Feuerwechsel)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFight", meta = (ClampMin = "0", ClampMax = "1"))
	float DefenderHitChance = 0.45f;

	// Trefferchance eines Angreifers, der gerade eintritt (er sieht den Raum erst)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFight", meta = (ClampMin = "0", ClampMax = "1"))
	float AttackerHitChance = 0.25f;

	// Treppenhaus: Der Verteidiger oben sieht den Aufgang, der Angreifer steigt blind hoch
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFight", meta = (ClampMin = "1"))
	float StairDefenderFactor = 1.4f;

	// Unterdrueckung, die ein Beinahetreffer beim Beschossenen hinterlaesst
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFight", meta = (ClampMin = "0", ClampMax = "1"))
	float Suppression = 0.6f;

	// Sicherung (KA-M9): So viele Angreifer muessen fuer den naechsten Raum uebrig bleiben; darueber hinaus
	// bleibt je geraeumtem Raum einer zurueck. Mit 0 sichert niemand (altes Verhalten).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFight", meta = (ClampMin = "0"))
	int32 MinAssaultStrength = 3;
};

namespace MilSim::RoomFight
{
	// Ein Schuss, der getroffen hat: Indizes in die uebergebenen Listen (Angreifer bzw. Verteidiger)
	struct FHit
	{
		int32 Shooter = 0;
		int32 Victim = 0;
	};

	// Ein Feuerwechsel beim Eintritt in einen besetzten Raum. Der Verteidiger schiesst **zuerst** (er ist
	// eingerichtet), danach erwidern die Angreifer, die noch handlungsfaehig sind - `AttackersDown` sagt,
	// wie viele der Eintretenden die erste Lage ausgeschaltet hat; wer getroffen wurde, schiesst nicht mehr.
	// `Entering` ist die Zahl der Angreifer, die gleichzeitig durch die Engstelle kommen (Tuer bzw. Treppe),
	// `Accuracy` je Seite ein Faktor aus Erfahrung und Zustand (1 = unveraendert).
	MILSIMCORE_API void Exchange(int32 Entering, int32 Defenders, const FMilRoomFightParams& Params, bool bStairs,
		float AttackerAccuracy, float DefenderAccuracy, FRandomStream& Random,
		TArray<FHit>& OutDefenderHits, TArray<FHit>& OutAttackerHits);
}
