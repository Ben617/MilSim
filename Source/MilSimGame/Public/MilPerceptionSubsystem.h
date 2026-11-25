#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilPerception.h"
#include "MilPerceptionSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilOrganizationSubsystem;
class UMilSimLODSubsystem;
class FMilSpatialGrid;

// Wahrnehmung (P5-M1): Kontaktlisten je Fraktion. Gesehene Kontakte meldet die Zielsuche des Kampfsystems (Sichtlinie,
// innerhalb der Wirkweite) und die Aufklaerung: je oberstem Verband einmal je Sekunde (gestaffelt) blickt ein Beobachter
// (reihum) bis zur vollen Erkennungsreichweite und prueft wenige noch nicht frisch gesehene Gegner per Sichtlinie.
// Bestehende Ziele gelten als weiter gesehen. Gehoerte Kontakte: Schuesse sind
// im Umkreis ShotNoiseRange der Waffe hoerbar - geprueft auf Verbandsebene (Schwerpunkt/Radius der obersten Verbaende
// aus dem Simulations-LOD), 1 Hz, ohne Traces. Gehoerte Kontakte haben einen ungefaehren Ort und erlauben kein
// direktes Feuer; sie speisen die Gefahrenkarte. Die Gruppe/Fraktion teilt Kontakte sofort (Funk folgt in Phase 7).
UCLASS()
class MILSIMGAME_API UMilPerceptionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Im festen Takt nach dem Kampf (Raster und Gruppen wie im Kampf)
	void SimulateStep(float StepSeconds, const FMilSpatialGrid& Grid, TConstArrayView<uint8> GridGroups);
	int32 GetSpotTracesLastStep() const { return SpotTracesLastStep; }
	void DrawDebug() const;

	// Meldungen des Kampfsystems
	void ReportSeen(const FGameplayTag& ObserverFaction, FMilUnitId Target, const FVector& Location, float RangeRatio = 0.f);
	// TA-M5/M6: Stufe eines gesehenen Ziels fuer eine Fraktion (-1 = nicht gesehen)
	int32 GetSeenLevel(const FGameplayTag& Faction, FMilUnitId Unit) const;
	int32 GetVehicleSeenLevel(const FGameplayTag& Faction, FMilVehicleId Vehicle) const;
	// TA-Rest: Seite, fuer die die Darstellung Gegner verbirgt - die des Spielers. Leer (alles zeigen), wenn die
	// Einstellung aus ist oder es keinen Spieler gibt (Tests, Lastfaelle ohne Spieler).
	FGameplayTag GetViewerFaction() const;
	// NA-M1: Faktor auf die Sichtweite je Geraetestufe (Index = EMilNightDevice) nach Tageszeit und Wetter des
	// Szenarios, dazu der Abschlag der Stufen am Kontakt (OutOptics) und der Niederschlag. Ohne Szenario alles 1.
	// OutRevealed (NA-M3): Faktor fuer feuernde bzw. beleuchtete Ziele - nur Wetter, keine Dunkelheit.
	void ComputeConditions(float OutCondition[3], float OutOptics[3] = nullptr, float* OutPrecipitation = nullptr, float* OutRevealed = nullptr) const;
	// NA-M3: Liegt der Ort im Licht einer Leuchtkugel (beider Seiten)?
	bool IsIlluminated(const FVector& Location) const;
	// NA-Rest: Blendung im Waermebild - Brand oder Leuchtkugel naeher als ThermalGlareRadius. Die Quellen werden je
	// Durchlauf von UpdateSpotting gesammelt (der Kampf nutzt die des letzten Durchlaufs).
	bool IsThermalGlare(const FVector& Location) const;
	bool HasGlareSources() const { return !GlareSources.IsEmpty(); }
	void RefreshGlareSources();
	// NA-M5: Leuchtkugel auf gehoerte, nicht gesehene Gegner (alle NightFlareIntervalSeconds, je Seite eine)
	void UpdateNightFlares();
	int32 GetNightFlaresFired() const { return NightFlaresFired; }
	// TA-Rest: Modell fuer den Betrachter zeigen? Eigene Seite und leerer Betrachter immer; Gegner ab "erkannt".
	bool ShowUnitModel(const FGameplayTag& Viewer, const FGameplayTag& Target, FMilUnitId Unit) const;
	bool ShowVehicleModel(const FGameplayTag& Viewer, const FGameplayTag& Target, FMilVehicleId Vehicle) const;
	// TA-M6: Sichtbarkeit eines Fahrzeugs als Ziel (Silhouette, Staub, Wald, Tarnung) - auch fuer die Zielwahl im Kampf
	float GetVehicleVisibility(int32 VehicleIndex) const { return VehicleVisibility.IsValidIndex(VehicleIndex) ? VehicleVisibility[VehicleIndex] : 1.f; }
	// NA-M2: dasselbe fuer einen Beobachter mit Geraet - im Waermebild zaehlt die Waermesignatur
	float GetVehicleVisibility(int32 VehicleIndex, EMilNightDevice Device) const
	{
		return Device == EMilNightDevice::Thermal
			? (VehicleThermalVisibility.IsValidIndex(VehicleIndex) ? VehicleThermalVisibility[VehicleIndex] : 1.f)
			: GetVehicleVisibility(VehicleIndex);
	}
	// TA-M6: Wald verdeckt die Sicht zwischen zwei Punkten (Bodenkarte der Weltbeschreibung)
	bool IsBlockedByForest(const FVector& From, const FVector& To) const;
	// Sensoren (A-M7): Fahrzeug als gesehen melden (Radar, Artillerieortung)
	void ReportVehicleSeen(const FGameplayTag& ObserverFaction, FMilVehicleId Target, const FVector& Location, float RangeRatio = 0.f) { Contacts.FindOrAdd(ObserverFaction).ReportVehicleSeen(Target, Location, Now, RangeRatio); }
	// Peilung (A-M8): ungefaehrer Ort mit Unschaerfe
	void ReportUnitHeard(const FGameplayTag& ObserverFaction, FMilUnitId Target, const FVector& ApproxLocation, float Accuracy)
	{
		Contacts.FindOrAdd(ObserverFaction).ReportHeard(Target, ApproxLocation, Accuracy, Now, SeenMemorySeconds);
	}
	void ReportVehicleHeard(const FGameplayTag& ObserverFaction, FMilVehicleId Target, const FVector& ApproxLocation, float Accuracy)
	{
		Contacts.FindOrAdd(ObserverFaction).ReportVehicleHeard(Target, ApproxLocation, Accuracy, Now, SeenMemorySeconds);
	}
	void NotifyShot(int32 ShooterIndex);

	// Signatur: hat die Einheit (Index) innerhalb der letzten FiringSignatureSeconds gefeuert?
	bool HasFiredRecently(int32 UnitIndex) const;
	// Gilt der Gegner fuer die Fraktion als gesehen (innerhalb SeenMemorySeconds)?
	bool IsSeenBy(const FGameplayTag& Faction, FMilUnitId Unit) const;
	const FMilContactList* FindContacts(const FGameplayTag& Faction) const { return Contacts.Find(Faction); }
	double GetTime() const { return Now; }

	static constexpr double SeenMemorySeconds = 5.0;	// so lange gilt ein gesehener Kontakt als aktuell (Zielzuweisung)
	static constexpr double ForgetSeconds = 30.0;		// danach wird ein Kontakt ohne neue Meldung vergessen
	static constexpr float FiringSignatureSeconds = 2.f;

private:
	// TA-M1: Sichtbarkeit je Fahrzeug als Ziel (Silhouette x Staub), je Durchlauf von UpdateSpotting gefuellt
	TArray<float> VehicleVisibility;
	TArray<float> VehicleThermalVisibility;	// NA-M2
	TArray<FVector> GlareSources;	// NA-Rest: Braende und Leuchtkugeln
	double NextNightFlareTime = 0.0;	// NA-M5
	UPROPERTY(Transient) mutable TObjectPtr<const class UMilCombatSubsystem> FlareSource;	// NA-M3: Leuchtkugeln
	int32 NightFlaresFired = 0;
	void UpdateHearing();
	void UpdateVehicleHearing();
	void UpdateSpotting(const FMilSpatialGrid& Grid, TConstArrayView<uint8> GridGroups);
	TMap<FMilOrgId, int32> SpotRound;
	TArray<int32> SpotQueryScratch;
	int32 SpotTracesLastStep = 0;
	static constexpr int32 SpotInterval = 20;		// je Verband einmal je Sekunde
	static constexpr int32 MaxSpotTraces = 4;		// Sichtlinien je Verband und Durchgang
	static constexpr float MaxSignatureFactor = 1.8f; // Suchradius = Sichtweite x groesste Signatur (bewegt und feuernd)
	void HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After);

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilSimLODSubsystem> SimLODSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilSmokeSubsystem> SmokeSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilVehicleMovementSubsystem> VehicleMovementSubsystem;

	TMap<FGameplayTag, FMilContactList> Contacts;
	double Now = 0.0;
	int64 Step = 0;
	// Je Einheitenindex: Simulationszeit des letzten Schusses (< 0 = nie)
	TArray<double> LastShotTime;
	// Schuetzen seit der letzten Hoerpruefung (Einheitenindizes, eindeutig)
	TArray<int32> RecentShooters;
	TBitArray<> RecentShooterMask;
	static constexpr int32 HearingInterval = 20; // 1 Hz bei 20 Hz
};
