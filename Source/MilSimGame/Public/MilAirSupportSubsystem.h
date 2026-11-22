#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilAir.h"
#include "MilAirSupportSubsystem.generated.h"

class UMilAirLoadout;
class UMilOrgTemplate;
class UMilVehicleDefinition;

// Luftunterstuetzung (Kapitel C, C-M4): Einsaetze werden angefordert, nicht gesteuert. Das Luftfahrzeug kommt vom Kartenrand,
// wirkt im Zielgebiet und fliegt ab. Das Erdkampfflugzeug bleibt dazwischen ueber dem Gefechtsfeld und nimmt weitere Ziele an
// (Entscheidung des Benutzers 2026-10-20: "Erdkampf: Anforderung, danach direkt").

// Art des Einsatzes (C-M8): Angriff, Aufklaerung, Luftraumueberwachung, Fuehrung in der Luft, Tanker
UENUM(BlueprintType)
enum class EMilAirMissionKind : uint8
{
	Strike,			// Waffeneinsatz gegen ein Ziel (C-M4/M6)
	Recon,			// Aufklaerungsstreifen: meldet, was das Flugzeug sieht
	EarlyWarning,	// Radarflugzeug: Luftlage (ueber die Radarfaehigkeit des Flugzeugs)
	Command,		// Fuehrungsflugzeug: senkt den Befehlsverzug im Umkreis (Funkrelais)
	Tanker,			// verlaengert die Verweildauer spaeterer Einsaetze
	AirPatrol,		// Jagdschutz (C-M9): bekaempft gegnerische Luftfahrzeuge im Raum
};

UENUM(BlueprintType)
enum class EMilAirMissionState : uint8
{
	Approaching,	// im Anflug vom Kartenrand
	OnStation,		// ueber dem Gefechtsfeld: wirkt bzw. nimmt weitere Ziele an
	Departing,		// auf dem Rueckflug zum Kartenrand
	Finished,		// abgeflogen bzw. abgeschossen
};

// Vorrat einer Seite: was wie oft angefordert werden kann (Szenario, Menue F1)
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilAirSupportStock
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport")
	TSoftObjectPtr<UMilVehicleDefinition> Aircraft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport")
	TSoftObjectPtr<UMilAirLoadout> Loadout;

	// Verfuegbare Einsaetze; 0 = keine mehr
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport", meta = (ClampMin = "0"))
	int32 Missions = 3;

	// Zeit vom Abruf bis ueber dem Ziel
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport", meta = (ClampMin = "0", Units = "Seconds"))
	float ApproachSeconds = 60.f;

	// Verweildauer ueber dem Gefechtsfeld (Erdkampf); 0 = einmal wirken und abfliegen (Bomber)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport", meta = (ClampMin = "0", Units = "Seconds"))
	float StationSeconds = 120.f;

	// Art des Einsatzes (C-M8)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport")
	EMilAirMissionKind Kind = EMilAirMissionKind::Strike;
};

// Laufender Einsatz
struct FMilAirMission
{
	int32 Id = INDEX_NONE;
	FGameplayTag Faction;
	const UMilAirLoadout* Loadout = nullptr;
	FMilVehicleId Aircraft;
	FVector Target = FVector::ZeroVector;
	FMilVehicleId TargetVehicle;
	EMilAirMissionState State = EMilAirMissionState::Approaching;
	float StateSeconds = 0.f;		// Restzeit der Phase
	float StationLeft = 0.f;
	EMilAirMissionKind Kind = EMilAirMissionKind::Strike;
	float ScanSeconds = 0.f;		// Aufklaerung: bis zur naechsten Meldung
	int32 ScanCursor = 0;			// Leistung: je Durchgang nur ein Ausschnitt der Einheiten
	int32 RoundsLeft = 0;			// Waffen an Bord
	int32 NextEntry = 0;			// naechster Eintrag der Beladung
	bool bAttackPending = false;	// Ziel zugewiesen, wartet auf den Anflug
	float LastDistance = 0.f;		// Entfernung zum Ziel im letzten Schritt (Loesen am naechsten Punkt)
	float ReattackLeft = 0.f;		// Pause bis zum naechsten Anflug (Kurve)
	FVector Entry = FVector::ZeroVector;	// Eintrittspunkt am Kartenrand
};

// Laser-Markierung eines Ziels (Fliegerleittrupp, Aufklaerer, Drohne)
struct FMilAirMark
{
	FGameplayTag Faction;
	FVector Location = FVector::ZeroVector;
	FMilVehicleId Vehicle;
	FMilUnitId Marker;
	float SecondsLeft = 0.f;
};

UCLASS()
class MILSIMGAME_API UMilAirSupportSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	void SimulateStep(float StepSeconds);

	// Vorrat setzen (Szenario bzw. Test): ersetzt alle Vorraete der Seite durch diesen einen
	void SetStock(const FMilAirSupportStock& Stock);
	// ND-M7: weiterer Vorrat der Seite (z. B. Eurofighter und Tornado nebeneinander); gleiches Flugzeug mit gleicher
	// Beladung und Art zaehlt zusammen
	void AddStock(const FMilAirSupportStock& Stock);
	void ClearStocks(const FGameplayTag& Faction);
	// ND-M7: Vorrat aus einer Gliederung mit Luftunterstuetzung (UMilOrgTemplate::IsAirSupport): Flugzeug = erstes
	// Fahrzeug, Einsaetze = Flugzeuge x Einsaetze je Flugzeug; false = keine Luftunterstuetzung oder kein Flugzeug
	static bool MakeStockFromTemplate(const UMilOrgTemplate& Template, const FGameplayTag& Faction, FMilAirSupportStock& Out);
	// Summe ueber alle Vorraete der Seite
	int32 GetMissionsLeft(const FGameplayTag& Faction) const;
	// Vorrat fuer die naechste Anforderung: der erste eigene mit Einsaetzen, sonst der erste eigene; ohne eigenen gilt
	// der Vorgabevorrat aus den Einstellungen (FU-M1); nullptr = keine Luftunterstuetzung
	const FMilAirSupportStock* FindStock(const FGameplayTag& Faction) const;
	// Alle eigenen Vorraete der Seite (Panel)
	TArray<const FMilAirSupportStock*> GetStocks(const FGameplayTag& Faction) const;
	// FU-M1: Vorgabevorrat aus UMilSimSettings (DefaultAirSupport*); false = keiner eingestellt
	static bool MakeDefaultStock(const FGameplayTag& Faction, FMilAirSupportStock& Out);

	// Einsatz anfordern: Ziel als Ort bzw. Fahrzeug; false = kein Vorrat, keine Beladung oder kein Flugzeug
	int32 RequestStrike(const FGameplayTag& Faction, const FVector& Target, FMilVehicleId TargetVehicle = FMilVehicleId(), FString* OutReason = nullptr);
	// Weiteres Ziel fuer ein Flugzeug ueber dem Gefechtsfeld (Erdkampf, "danach direkt")
	bool AssignTarget(int32 MissionId, const FVector& Target, FMilVehicleId TargetVehicle = FMilVehicleId());
	const FMilAirMission* FindMission(int32 MissionId) const;
	TConstArrayView<FMilAirMission> GetMissions() const { return Missions; }
	int32 NumActiveMissions() const;
	// Tankflugzeug (C-M8): verlaengert die Verweildauer der Einsaetze dieser Seite
	bool HasTanker(const FGameplayTag& Faction) const;
	// Jagdschutz (C-M9): eigene Kampfflugzeuge im Raum
	bool HasAirPatrol(const FGameplayTag& Faction) const;
	// Lufthoheit (C-M9): 1 = eigene Seite beherrscht den Luftraum, -1 = der Gegner, 0 = umstritten bzw. niemand oben.
	// Sie entscheidet, ob Einsaetze der Gegenseite abgefangen werden.
	int32 GetAirSuperiority(const FGameplayTag& Faction) const;
	int32 NumInterceptions() const { return Interceptions; }
	// Abfangen: Wahrscheinlichkeit je Sekunde, dass ein Jagdschutz einen gegnerischen Einsatz abfaengt
	static constexpr float InterceptChancePerSecond = 0.25f;
	int32 NumReconContacts() const { return ReconContacts; }
	static constexpr float TankerStationBonus = 1.5f;
	static constexpr int32 ScanTraceBudget = 24;	// Sichtlinien je Durchgang (Leistung, C-M9)

	// Ziel mit Laser markieren (Fliegerleittrupp, Faehigkeit MilSim.Ability.ForwardAirControl); Dauer in Sekunden
	bool MarkTarget(FMilUnitId Marker, const FVector& Location, FMilVehicleId Vehicle, float Seconds, FString* OutReason = nullptr);
	bool IsMarked(const FGameplayTag& Faction, const FVector& Location, FMilVehicleId Vehicle) const;
	TConstArrayView<FMilAirMark> GetMarks() const { return Marks; }
	static constexpr float MarkRadius = 3000.f;	// Markierung gilt in diesem Umkreis
	static constexpr float ReleaseRange = 30000.f;	// ab dieser Entfernung zum Ziel wird geloest (300 m)
	static constexpr float AttackRunRange = 150000.f;	// ab hier geht das Flugzeug in den Tiefangriff (1,5 km)
	static constexpr float ReattackSeconds = 25.f;	// Kurve fuer den naechsten Anflug

private:
	TArray<FMilAirSupportStock> Stocks;
	TArray<FMilAirMission> Missions;
	TArray<FMilAirMark> Marks;
	int32 NextMissionId = 1;
	int32 ReconContacts = 0;
	int32 Interceptions = 0;
	void UpdateInterception(FMilAirMission& Mission, float StepSeconds);
	FRandomStream InterceptRandom = FRandomStream(20261020);
	void ScanFromAircraft(FMilAirMission& Mission);
	void UpdateMission(FMilAirMission& Mission, float StepSeconds);
	void ReleaseOnTarget(FMilAirMission& Mission);
	FVector MapEdgePoint(const FVector& Target) const;
};
