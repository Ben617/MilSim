#pragma once

#include "CoreMinimal.h"
#include "MilIds.h"
#include "MilPerception.generated.h"

// Wahrnehmung (P5-M1): begrenzte Sichtweite, Signatur des Ziels, Hoeren und Kontaktlisten je Fraktion.
// Sichtweite (wer wen erkennt) und Wirkweite (Waffenreichweite, MilWeaponDefinition) sind getrennt.

// Kapitel NA (NA-M1, docs/CONCEPT_NIGHT.md): Nachtsichtgeraet eines Beobachters. Drei Stufen (Entscheidung
// 2026-11-24); Generationen spaeter als Reichweitenfaktor in den Daten.
UENUM(BlueprintType)
enum class EMilNightDevice : uint8
{
	None,			// ohne Geraet: nachts etwa ein Drittel der Tagessicht
	Intensifier,	// Restlichtverstaerker: nachts gut die Haelfte, Nebel und Regen wie mit blossem Auge
	Thermal			// Waermebild: nachts fast wie am Tag, durch Nebel und Regen deutlich besser
};

// Wahrnehmungswerte eines Einheitentyps (Teil von FMilUnitStats; spaeter auch Fahrzeuge)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilPerceptionParams
{
	GENERATED_BODY()

	// Sichtweite gegen ein stehendes, ruhendes Ziel mit Sichtbarkeit 1 (Grundwert Soldat 400 m)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "0", Units = "Centimeters"))
	float SightRange = 40000.f;

	// Signatur dieser Einheit als Ziel: Faktor auf die Erkennungsreichweite, wenn sie sich bewegt bzw. gerade feuert
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "0"))
	float MovingSignatureFactor = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "0"))
	float FiringSignatureFactor = 1.5f;

	// Blickfeld (UT-M5): halber Oeffnungswinkel in Grad, innerhalb dessen voll gesehen wird. Ausserhalb wird
	// nicht gar nichts gesehen, sondern spaeter - sonst entstuenden tote Winkel, in denen man unbemerkt
	// heranlaufen kann (Entscheidung des Benutzers 2026-10-26).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "10", ClampMax = "180"))
	float FieldOfViewDegrees = 60.f;

	// Faktor auf die Erkennungsreichweite ausserhalb des Blickfelds (seitlich und hinten)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "0.05", ClampMax = "1"))
	float OutsideViewFactor = 0.35f;

	// Tarnung (E-M7): Faktor auf die Erkennungsreichweite dieser Einheit, z. B. Scharfschuetze 0,5
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "0"))
	float ConcealmentFactor = 1.f;

	// NA-M1: Nachtsichtgeraet. Vorgabe Restlichtverstaerker (alle Soldaten, Entscheidung 2026-11-24); Panzerabwehr und
	// Scharfschuetzen Waermebild ueber ihre Typvorlagen. Bei Fahrzeugen zaehlt zusaetzlich bThermalSight.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception")
	EMilNightDevice NightDevice = EMilNightDevice::Intensifier;

	// NA-Rest: Generation des Waermebildgeraets (1 alt, 2 Bezug, 3 neu) - Faktor auf die Sichtweite bei Dunkelheit,
	// nur wenn das Waermebild genutzt wird (ThermalGenerationFactor). PLATZHALTER-Werte.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "1", ClampMax = "3"))
	uint8 ThermalGeneration = 2;
};

// Ein bekannter Gegner einer Fraktion
struct FMilContact
{
	FMilUnitId Unit;
	FMilVehicleId Vehicle;					// Fahrzeugkontakt (P5-M4), dann Unit ungueltig
	FVector Location = FVector::ZeroVector;	// gesehen: genauer Ort; gehoert: ungefaehrer Ort
	float Accuracy = 0.f;					// Unschaerferadius (0 = gesehen)
	double LastSeenTime = -1.0;				// < 0: nie gesehen
	double LastHeardTime = -1.0;
	double LastUpdateTime = 0.0;
	// Kapitel TA (TA-M5): Stufe des Wissens - 0 entdeckt, 1 erkannt (Klasse), 2 identifiziert (Typ, Seite). Bleibt bis
	// zum Vergessen des Kontakts auf der hoechsten erreichten Stufe. WatchedSeconds: ununterbrochen beobachtet.
	uint8 Level = 2;
	float WatchedSeconds = 0.f;

	bool IsSeen(double Now, double SeenMemorySeconds) const { return LastSeenTime >= 0.0 && Now - LastSeenTime <= SeenMemorySeconds; }
};

// Kontaktliste einer Fraktion (Simulationszeit in Sekunden, reproduzierbar)
class MILSIMCORE_API FMilContactList
{
public:
	// Gesehen: genauer Ort
	// RangeRatio (TA-M5): Entfernung / Erkennungsreichweite des Beobachters (mit Optik); 0 = aus naechster Naehe (identifiziert)
	void ReportSeen(FMilUnitId Unit, const FVector& Location, double Now, float RangeRatio = 0.f);
	// Gehoert: ungefaehrer Ort; ueberschreibt keinen frisch gesehenen Kontakt (SeenMemorySeconds)
	void ReportHeard(FMilUnitId Unit, const FVector& ApproxLocation, float Accuracy, double Now, double SeenMemorySeconds);
	// Kontakte ohne Meldung seit ForgetSeconds entfernen; ausgefallene Einheiten ueber Remove
	void Prune(double Now, double ForgetSeconds);
	void Remove(FMilUnitId Unit) { Contacts.Remove(Unit); }

	const FMilContact* Find(FMilUnitId Unit) const { return Contacts.Find(Unit); }

	// Fahrzeugkontakte (P5-M4): gleiche Regeln, eigene Liste
	void ReportVehicleSeen(FMilVehicleId Vehicle, const FVector& Location, double Now, float RangeRatio = 0.f);
	void ReportVehicleHeard(FMilVehicleId Vehicle, const FVector& ApproxLocation, float Accuracy, double Now, double SeenMemorySeconds);
	void RemoveVehicle(FMilVehicleId Vehicle) { VehicleContacts.Remove(Vehicle); }
	const FMilContact* FindVehicle(FMilVehicleId Vehicle) const { return VehicleContacts.Find(Vehicle); }
	int32 NumVehicles() const { return VehicleContacts.Num(); }
	void GetSortedVehicles(TArray<const FMilContact*>& Out) const;
	bool IsSeen(FMilUnitId Unit, double Now, double SeenMemorySeconds) const;
	int32 Num() const { return Contacts.Num(); }
	int32 NumSeen(double Now, double SeenMemorySeconds) const;
	// Alle Kontakte nach Einheiten-ID sortiert (deterministische Auswertung)
	void GetSorted(TArray<const FMilContact*>& Out) const;
	// Ohne Sortieren (Taktikkapitel, Leistung): naechster bzw. Anzahl frischer Kontakte (Meldung seit FreshSeconds) im Umkreis,
	// Filter fuer handlungsfaehige Einheiten; Gleichstand nach Einheiten-ID (reproduzierbar)
	const FMilContact* FindNearest(const FVector& From, float MaxDistance, double Now, double FreshSeconds, TFunctionRef<bool(FMilUnitId)> Filter) const;
	int32 CountNear(const FVector& From, float Radius, double Now, double FreshSeconds, TFunctionRef<bool(FMilUnitId)> Filter) const;
	void Reset() { Contacts.Reset(); VehicleContacts.Reset(); }

private:
	TMap<FMilUnitId, FMilContact> Contacts;
	TMap<FMilVehicleId, FMilContact> VehicleContacts;
};

namespace MilSim::Perception
{
	// Erkennungsreichweite des Beobachters gegen ein Ziel: Sichtweite x Sichtbarkeit (Haltung) x Signatur (Bewegung/Feuer)
	MILSIMCORE_API float DetectionRange(float ObserverSightRange, float TargetVisibility, bool bTargetMoving, bool bTargetFiring,
		const FMilPerceptionParams& TargetParams);

	// Blickfeld (UT-M5): Faktor auf die Erkennungsreichweite nach dem Winkel zwischen Blickrichtung des
	// Beobachters und Richtung zum Ziel. Innerhalb des halben Oeffnungswinkels 1, danach bis OutsideViewFactor
	// abfallend - kein harter Schnitt, damit niemand im toten Winkel unbemerkt herankommt.
	MILSIMCORE_API float ViewConeFactor(float ObserverYawDegrees, const FVector& ToTarget, const FMilPerceptionParams& ObserverParams);

	// Sicht nach Tageszeit und Wetter (UT-M5): Faktor auf die Erkennungsreichweite aller Beobachter.
	// StundeDesTages 0..24, Bewoelkung/Niederschlag/Nebel je 0..1.
	MILSIMCORE_API float DaylightFactor(float HourOfDay);
	MILSIMCORE_API float WeatherFactor(float Precipitation, float Fog);
	// AU-M3: Tageszeit und Wetter zusammen; mit Waermebild sieht der Beobachter nachts fast wie am Tag (mindestens
	// ThermalNightFactor) und durch Nebel bzw. Niederschlag deutlich besser (halber Verlust bzw. ein Drittel).
	// PLATZHALTER-Werte, ein Geraet fuer alle (kein Unterschied der Generationen).
	inline constexpr float ThermalNightFactor = 0.85f;
	MILSIMCORE_API float ConditionFactor(float HourOfDay, float Precipitation, float Fog, bool bThermal);

	// NA-M1: dasselbe je Geraetestufe (Thermal = ConditionFactor(..., true), None = ConditionFactor(..., false)).
	// Restlichtverstaerker: nachts mindestens IntensifierNightFactor, Wetter wie mit blossem Auge. PLATZHALTER-Werte.
	inline constexpr float IntensifierNightFactor = 0.6f;
	MILSIMCORE_API float DeviceConditionFactor(EMilNightDevice Device, float HourOfDay, float Precipitation, float Fog);
	// NA-M1: Bei Dunkelheit erkennt und identifiziert man mit Restlichtverstaerker spaeter (Faktor auf die Reichweite
	// der Stufen am Kontakt, TA-M5); Waermebild und Tag unveraendert. Ohne Geraet sieht man ohnehin kaum.
	inline constexpr float IntensifierIdentifyFactor = 0.7f;
	MILSIMCORE_API float NightOpticsFactor(EMilNightDevice Device, float HourOfDay);
	// NA-M3: Muendungsfeuer und Leuchtkugel heben die Dunkelheit auf, nicht aber Nebel und Regen. Fuer ein feuerndes
	// bzw. beleuchtetes Ziel gilt der bessere von Beobachterfaktor und reinem Wetterfaktor.
	inline float RevealedCondition(float ObserverCondition, float WeatherOnly) { return FMath::Max(ObserverCondition, WeatherOnly); }
	// NA-M4: Bewegung bei Dunkelheit. Ohne Geraet deutlich langsamer, mit Geraet etwas; Fahrzeuge mit Licht fahren wie
	// am Tag, sind dann aber weithin zu sehen (LightsSignatureFactor, Dunkelheit aufgehoben). PLATZHALTER-Werte.
	inline constexpr float NoDeviceNightSpeedFactor = 0.6f;
	inline constexpr float DeviceNightSpeedFactor = 0.85f;
	inline constexpr float LightsSignatureFactor = 1.5f;
	// 0 am Tag bis 1 in voller Nacht
	MILSIMCORE_API float Darkness(float HourOfDay);
	MILSIMCORE_API float NightSpeedFactor(EMilNightDevice Device, float HourOfDay);
	// NA-M5 KI bei Nacht (PLATZHALTER-Werte):
	//  - Feuerdisziplin: ab halber Dunkelheit eroeffnet ein Soldat, der nicht unter Feuer liegt, das Feuer nur bis
	//    NightHoldFireRange (befohlene Ziele, Verbandsziel und feuernde Gegner ausgenommen) - wer schiesst, verraet sich.
	//  - Leuchtkugel: Gegner gehoert, aber nicht gesehen, und ein eigener Traeger einer Leuchtpistole in Reichweite.
	//  - Angriff: bessere eigene Nachtsicht senkt die noetige Ueberlegenheit (NightAttackRatioFactor).
	inline constexpr float NightHoldFireRange = 15000.f;
	inline constexpr float NightHoldFireDarkness = 0.5f;
	inline constexpr float NightHoldFireSuppression = 0.05f;
	inline constexpr float NightFlareIntervalSeconds = 2.f;
	inline constexpr float NightFlareHeardSeconds = 5.f;
	// Faktor auf das noetige Staerkeverhaeltnis: eigene mittlere Nachtsicht / Restlichtverstaerker, begrenzt
	MILSIMCORE_API float NightAttackRatioFactor(float OwnMeanCondition, float StandardCondition, float HourOfDay);
	// Bessere der beiden Stufen (Soldat und Fahrzeug, in dem er sitzt)
	inline EMilNightDevice BetterDevice(EMilNightDevice A, EMilNightDevice B) { return static_cast<uint8>(A) >= static_cast<uint8>(B) ? A : B; }
	// NA-Rest (PLATZHALTER-Werte):
	//  - Generationen: Faktor auf die Sichtweite mit Waermebild bei voller Dunkelheit (Generation 2 = Bezug 1,0);
	//    am Tag 1, dazwischen nach der Dunkelheit.
	//  - Blendung: Ein Brand oder eine Leuchtkugel naeher als ThermalGlareRadius am Ziel ueberstrahlt das
	//    Waermebild - der Beobachter sieht dieses Ziel nur wie mit Restlichtverstaerker.
	//  - Formation: Bei Dunkelheit ruecken die Soldaten zusammen (Sichtverbindung), bis NightSpacingFactor.
	inline constexpr float ThermalGen1Factor = 0.8f;
	inline constexpr float ThermalGen3Factor = 1.15f;
	inline constexpr float ThermalGlareRadius = 3000.f;
	inline constexpr float NightSpacingFactor = 0.7f;
	MILSIMCORE_API float ThermalGenerationFactor(uint8 Generation);
	MILSIMCORE_API float NightGenerationFactor(EMilNightDevice Device, uint8 Generation, float HourOfDay);
	MILSIMCORE_API float NightFormationSpacingFactor(float HourOfDay);

	// Kapitel TA (TA-M1, docs/CONCEPT_CAMOUFLAGE.md): Sichtbarkeit eines Fahrzeugs als Ziel. Vorher fest 1,0 - ein
	// Gelaendewagen war so weit zu sehen wie ein Kampfpanzer.
	// Silhouette: Wurzel aus (Breite x Hoehe) im Verhaeltnis zu einem mittleren Fahrzeug (2,5 x 2,5 m), begrenzt.
	// Bezug Kampfpanzer war zu streng: ein offener Gelaendewagen waere bei 400 m Sichtweite erst ab 244 m zu sehen.
	inline constexpr float ReferenceSilhouetteCm2 = 250.f * 250.f;
	inline constexpr float MinSilhouetteFactor = 0.5f;
	inline constexpr float MaxSilhouetteFactor = 1.4f;
	MILSIMCORE_API float VehicleSilhouetteFactor(const FVector& DimensionsCm);
	// Staub: schnelle Fahrt auf unbefestigtem Boden bei trockenem Wetter (PLATZHALTER-Werte)
	inline constexpr float DustSignatureFactor = 1.5f;
	inline constexpr float DustMinSpeedCm = 500.f;		// ab 18 km/h
	inline constexpr float DustMaxPrecipitation = 0.3f;	// bei mehr Regen kein Staub
	MILSIMCORE_API float DustFactor(float SpeedCmPerSecond, bool bPavedOrWet, float Precipitation);

	// TA-M2: Tarnen eines Fahrzeugs (nur auf Befehl, Entscheidung 2026-11-24). Die Tarnung waechst im Stand: nach
	// MakeshiftCamoSeconds behelfsmaessig (Zweige), nach NetCamoSeconds mit Tarnnetz. Beim Fahren faellt das Netz
	// sofort weg, die Zweige bleiben (schwaecher). PLATZHALTER-Werte.
	enum class EMilCamoLevel : uint8 { None, Makeshift, Net };
	inline constexpr float MakeshiftCamoSeconds = 120.f;
	inline constexpr float NetCamoSeconds = 300.f;
	inline constexpr float MakeshiftCamoFactor = 0.6f;
	inline constexpr float MakeshiftMovingFactor = 0.8f;
	inline constexpr float NetCamoFactor = 0.4f;
	MILSIMCORE_API EMilCamoLevel CamoLevel(float CamoSeconds);
	MILSIMCORE_API float CamoFactor(EMilCamoLevel Level, bool bMoving);

	// Kapitel NA (NA-M2, ehemals TA-M4): Waermesignatur der Landfahrzeuge, 0 kalt bis 1 heiss. In Fahrt steigt sie
	// rasch (HeatRiseSeconds), im Stand faellt sie langsam (HeatCoolSeconds) auf den Rest der laufenden Anlagen
	// (StandingHeat, Motor an) bzw. auf 0. Wirkt nur gegen Beobachter mit Waermebild: ein kaltes Fahrzeug erscheint
	// dort halb so weit, ein heisses weiter als am Tag. Das gewoehnliche Tarnnetz hilft im Waermebild kaum, ein
	// Mehrspektral-Netz (UMilVehicleDefinition::bMultispectralCamo) halbiert die Signatur. PLATZHALTER-Werte.
	inline constexpr float HeatRiseSeconds = 60.f;
	inline constexpr float HeatCoolSeconds = 240.f;
	inline constexpr float StandingHeat = 0.25f;
	inline constexpr float ColdThermalFactor = 0.5f;
	inline constexpr float HotThermalFactor = 1.3f;
	inline constexpr float ThermalBranchesFactor = 0.85f;
	inline constexpr float MultispectralNetFactor = 0.5f;
	MILSIMCORE_API float StepHeat(float Heat, bool bEngineOn, bool bMoving, float StepSeconds);
	MILSIMCORE_API float ThermalSignatureFactor(float Heat);
	MILSIMCORE_API float ThermalCamoFactor(EMilCamoLevel Level, bool bMoving, bool bMultispectral);

	// TA-M5: Entdeckt, erkannt, identifiziert. Massgeblich ist das Verhaeltnis Entfernung / Erkennungsreichweite (mit
	// Optikfaktor des Beobachters); ununterbrochenes Beobachten ab WatchBonusSeconds verlaengert die Stufen. PLATZHALTER.
	enum class EMilContactLevel : uint8 { Detected = 0, Recognized = 1, Identified = 2 };
	// TA-Rest (Entscheidung 2026-11-24): Das 3D-Modell eines Gegners zeigt der Spieler erst ab "erkannt" und nur,
	// solange der Kontakt frisch gesehen ist (ModelHoldSeconds, etwas laenger als die Zielzuweisung, damit Modelle
	// bei kurz unterbrochener Sicht nicht flackern). Ohne Kontakt oder nur entdeckt: kein Modell, nur das "?".
	inline constexpr double ModelHoldSeconds = 10.0;
	inline bool ShowEnemyModel(const FMilContact* Contact, double Now)
	{
		return Contact && Contact->Level >= static_cast<uint8>(EMilContactLevel::Recognized) && Contact->IsSeen(Now, ModelHoldSeconds);
	}
	inline constexpr float RecognizeShare = 0.5f;
	inline constexpr float IdentifyShare = 0.25f;
	inline constexpr float WatchBonusSeconds = 15.f;
	inline constexpr float WatchBonusFactor = 1.5f;
	inline constexpr float VehicleOpticsFactor = 1.5f;	// Beobachter mit Fahrzeugoptik, Waermebild bzw. Mast
	inline constexpr float DroneOpticsFactor = 2.f;
	MILSIMCORE_API EMilContactLevel ContactLevelFor(float RangeRatio, float WatchedSeconds);

	// TA-M3: Wald verdeckt. Ein Ziel im Wald ist schlechter zu sehen; liegt zwischen Beobachter und Ziel mehr als
	// ForestBlockCm Wald, ist die Sicht verdeckt. Abgetastet wird die Bodenkarte der Weltbeschreibung entlang der
	// Sichtlinie (keine zusaetzlichen Strahlabfragen). PLATZHALTER-Werte.
	inline constexpr float ForestTargetFactor = 0.35f;
	inline constexpr float ForestBlockCm = 4000.f;
	inline constexpr float ForestSampleCm = 500.f;
	// Laenge des Waldes zwischen From und To (ohne die letzten ForestSampleCm am Ziel - der Wald am Ziel zaehlt
	// ueber ForestTargetFactor)
	MILSIMCORE_API float ForestBetweenCm(TFunctionRef<bool(const FVector&)> IsForest, const FVector& From, const FVector& To);

	// Ungefaehrer Ort eines gehoerten Gerauschs: Quelle + deterministischer Versatz bis Accuracy (Seed z. B. aus IDs/Schritt)
	MILSIMCORE_API FVector HeardLocation(const FVector& Source, float Accuracy, uint32 Seed);

	// Unschaerfe eines gehoerten Gerauschs aus der Entfernung zum Hoerer (15 %, mindestens 10 m)
	inline float HearingAccuracy(float Distance) { return FMath::Max(1000.f, 0.15f * Distance); }
}
