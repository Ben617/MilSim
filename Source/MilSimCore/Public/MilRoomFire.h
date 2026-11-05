#pragma once

#include "CoreMinimal.h"
#include "MilRoomFire.generated.h"

struct FMilBuildingLayout;

// Brand im Gebaeude (Kapitel KA, KA-M10 / C6). Den Brand selbst gibt es seit H2-M6: ein Bauwerk hat eine
// Entzuendlichkeit, brennt mit einer Intensitaet 0..1, nimmt Schaden, die Besatzung verlaesst es und das Feuer
// greift mit dem Wind auf **Nachbargebaeude** ueber. Was fehlte, war der Brand **im** Gebaeude: Ein Haus brannte
// als Ganzes, ein einzelner brennender Raum gab es nicht, und loeschen konnte niemand.
//
// Hier steht die Ausbreitung ueber den Raumgraph (Tueren und Treppen aus `FMilBuildingLayout`): Feuer waechst im
// Raum, greift auf Nachbarraeume ueber (mit dem Wind staerker, nach oben staerker als nach unten), Rauch steigt
// im Treppenhaus auf, und ein Raum mit Feuer oder dichtem Rauch ist unbenutzbar. Reine Rechnung, deterministisch
// aus einem Zufallsstrom, ohne Welt testbar.

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilRoomFireParams
{
	GENERATED_BODY()

	// Wachstum des Feuers im Raum je Sekunde (bei Entzuendlichkeit 1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0"))
	float GrowthPerSecond = 0.06f;

	// Chance je Sekunde, dass ein Vollbrand auf einen Nachbarraum uebergreift (bei Entzuendlichkeit 1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0"))
	float SpreadChancePerSecond = 0.25f;

	// Feuer steigt: Treppe nach oben ist der schnellste Weg, nach unten der langsamste
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0"))
	float StairUpFactor = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0"))
	float StairDownFactor = 0.3f;

	// Zuschlag auf die Ausbreitung in Windrichtung (bei vollem Wind)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0"))
	float WindFactor = 1.5f;

	// Rauch, den ein Vollbrand im eigenen Raum je Sekunde erzeugt, und wie schnell er ohne Feuer abzieht
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0"))
	float SmokePerSecond = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0"))
	float SmokeFadePerSecond = 0.15f;

	// Rauch steigt im Treppenhaus auf: Anteil des Unterschieds je Sekunde
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0", ClampMax = "1"))
	float StairSmokeRise = 0.8f;

	// Ab diesem Feuer bzw. Rauch ist der Raum unbenutzbar (keine Plaetze, kein Besetzen, Raeumen ueberspringt ihn)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0", ClampMax = "1"))
	float BlockedFire = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0", ClampMax = "1"))
	float BlockedSmoke = 0.6f;

	// Loeschen: so viel Feuer nimmt ein Pionier je Sekunde aus dem Raum
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RoomFire", meta = (ClampMin = "0"))
	float ExtinguishPerSecond = 0.06f;
};

namespace MilSim::RoomFire
{
	// Ein Schritt: Wachstum, Ausbreitung ueber Tueren und Treppen, Rauch. `Fire` und `Smoke` haben je Raum
	// einen Wert 0..1 und werden auf die Raumzahl des Grundrisses gebracht, wenn sie nicht passen.
	// `WindDirection` ist die Windrichtung **im Gebaeuderahmen** (Einheitsvektor, darf null sein),
	// `WindStrength` 0..1. `Flammability` ist die Entzuendlichkeit des Bauwerks.
	MILSIMCORE_API void Step(const FMilBuildingLayout& Layout, const FMilRoomFireParams& Params, float Flammability,
		const FVector2D& WindDirection, float WindStrength, float StepSeconds, FRandomStream& Random,
		TArray<float>& Fire, TArray<float>& Smoke);

	// Raum benutzbar? (kein Feuer, kein dichter Rauch; unbekannte Raeume gelten als benutzbar)
	MILSIMCORE_API bool IsRoomUsable(const FMilRoomFireParams& Params, TConstArrayView<float> Fire,
		TConstArrayView<float> Smoke, int32 Room);

	// Brand des ganzen Gebaeudes: Mittel ueber alle Raeume (ein brennender Raum von zehn ist kein Vollbrand)
	MILSIMCORE_API float Intensity(TConstArrayView<float> Fire);

	// Zahl der brennenden Raeume und der heisseste Raum (INDEX_NONE = keiner brennt)
	MILSIMCORE_API int32 BurningRooms(TConstArrayView<float> Fire);
	MILSIMCORE_API int32 HottestRoom(TConstArrayView<float> Fire);
}
