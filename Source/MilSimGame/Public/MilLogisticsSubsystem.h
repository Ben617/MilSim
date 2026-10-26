#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilSupply.h"
#include "MilLogisticsSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilVehicleSubsystem;
class UMilCrewSubsystem;
class AMilDepotActor;
class UMilOrganizationSubsystem;

// Versorgungslage eines Verbandes (P6-M4, Anzeige und Bedarf)
struct FMilOrgSupplyStatus
{
	float AmmoFraction = 1.f;		// Patronen der Soldaten im Verhaeltnis zum Soll
	float FuelFraction = 1.f;		// Kraftstoff der Fahrzeuge im Verhaeltnis zur Tankgroesse
	int32 DamagedVehicles = 0;
	bool bNeedsAmmo = false;		// < AmmoNeedFraction
	bool bNeedsFuel = false;		// < FuelNeedFraction
};

// Ablauf "Versorgen" (P6-M4)
enum class EMilResupplyPhase : uint8
{
	None,
	Mount,		// Trupp sitzt auf
	ToDepot,	// faehrt zum Depot (Ladung unter der Haelfte des Solls)
	Loading,
	ToTarget,	// faehrt zum Verband
	Issuing,	// gibt aus (Ausgabebereich vergroessert)
	Return,		// zurueck zum Ausgangsort
};
MILSIMGAME_API const TCHAR* LexToString(EMilResupplyPhase Phase);

// Versorgungsdepot (P6-M2): Simulationsdaten; der Actor ist nur Anker und Darstellung
struct FMilDepotState
{
	FString Name;
	FGameplayTag Faction;
	FVector Location = FVector::ZeroVector;
	float Radius = 3000.f;			// Ladebereich
	float CapacityKg = 0.f;			// 0 = unbegrenzt
	FMilInventory Stock;
	TWeakObjectPtr<AMilDepotActor> Actor;
};

// Laufender Auftrag "Versorgen" (P6-M4)
struct FResupplyTask
{
	FMilOrgId Team;
	FMilOrgId Target;
	FGameplayTag Faction;
	TArray<FMilUnitId> Units;			// Trupp
	TArray<FMilVehicleId> Vehicles;		// Fahrzeuge des Trupps
	TArray<FMilVehicleId> SupplyVehicles;
	EMilResupplyPhase Phase = EMilResupplyPhase::None;
	FVector Home = FVector::ZeroVector;
	FVector Destination = FVector::ZeroVector;
	float PhaseSeconds = 0.f;
	float SinceMove = 0.f;
	int32 Depot = INDEX_NONE;
};

// Logistik (Phase 6): Gueterkatalog, Depots, Auffuellen im Ladebereich, Einnehmen. Spaeter (P6-M3 ff.) Laden/Ausgeben ueber
// Fahrzeuge und Nachschubauftraege. Gebuendelt alle 0,5 s (kein Takt je Objekt).
UCLASS()
class MILSIMGAME_API UMilLogisticsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void SimulateStep(float StepSeconds);

	const FMilSupplyCatalog& GetCatalog() const;

	// Depots (Index = Kennung fuer diese Sitzung)
	int32 RegisterDepot(const FMilDepotState& Depot);

	// Speichern und Laden (SL-M3): Depots mit ihrem Bestand. Laufende Lade-, Versorgungs- und Reparaturauftraege
	// gehen verloren (Zwischenschritte; die Fahrzeuge stehen danach ohne Auftrag am Ort).
	void CaptureState(TArray<struct FMilSavedDepot>& Out) const;
	void RestoreState(const TArray<struct FMilSavedDepot>& In);
	TConstArrayView<FMilDepotState> GetDepots() const { return Depots; }
	FMilDepotState* GetDepotMutable(int32 Index) { return Depots.IsValidIndex(Index) ? &Depots[Index] : nullptr; }
	// Naechstes Depot der Fraktion, in dessen Ladebereich Location liegt (INDEX_NONE = keins)
	int32 FindDepotAt(const FVector& Location, const FGameplayTag& Faction) const;

	// Laden/Entladen (P6-M3): Fahrzeug muss im Ladebereich eines eigenen Depots stehen; Laden fuellt bis zur Sollbeladung
	// (Startladung der Definition), soweit Depotbestand und Laderaum reichen. false, wenn nicht moeglich
	bool StartLoading(FMilVehicleId Vehicle, bool bUnload);
	bool IsLoading(FMilVehicleId Vehicle) const;
	// Kann das Fahrzeug hier laden (Laderaum, eigenes Depot in Reichweite)?
	bool CanLoadAt(FMilVehicleId Vehicle) const;

	// Versorgen (P6-M4): Trupp der Einheiten (bzw. der Fahrzeuge) versorgt den obersten Verband der Zieleinheit
	bool StartResupply(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles, FMilUnitId TargetUnit, const FGameplayTag& Faction);
	EMilResupplyPhase GetResupplyPhase(FMilOrgId Team) const;
	// Verband (Units/Fahrzeuge) mit Nachschubfahrzeugen? (Verfuegbarkeit des Befehls)
	bool HasSupplyVehicles(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles) const;

	// Instandsetzung (P6-M5): Soldaten setzen ein eigenes Fahrzeug instand. Besatzung/Soldaten ohne Faehigkeit Repair nur
	// behelfsmaessig bis RepairBehelfFraction je Bereich; Instandsetzer bis 100 % (mit Ersatzteilen aus Werkstattwagen bzw. Depot),
	// Werkstattwagen in der Naehe oder Depot: RepairWorkshopFactor. Wrack nicht reparierbar. false, wenn nicht moeglich
	bool StartRepair(TConstArrayView<FMilUnitId> Units, FMilVehicleId Vehicle, const FGameplayTag& Faction);
	bool IsRepairing(FMilVehicleId Vehicle) const;
	// Liegt ein Fahrzeug mit Schaden vor, das (noch) repariert werden kann?
	bool IsRepairable(FMilVehicleId Vehicle) const;
	static constexpr float RepairBehelfFraction = 0.25f;
	static constexpr float RepairHPPerSecondBehelf = 1.f;		// je Soldat
	static constexpr float RepairHPPerSecond = 1.5f;				// je Instandsetzer
	static constexpr float RepairWorkshopFactor = 3.f;
	static constexpr float RepairRange = 800.f;					// Abstand zum Fahrzeug
	static constexpr float WorkshopRange = 2000.f;
	static constexpr float HPPerSparePart = 50.f;

	// Versorgungslage eines Verbandes (inkl. Unterverbaende)
	FMilOrgSupplyStatus GetOrgSupplyStatus(FMilOrgId Org) const;
	static constexpr float AmmoNeedFraction = 0.4f;
	static constexpr float FuelNeedFraction = 0.3f;

	DECLARE_MULTICAST_DELEGATE_ThreeParams(FMilDepotCaptured, int32 /*Depot*/, const FGameplayTag& /*OldFaction*/, const FGameplayTag& /*NewFaction*/);
	FMilDepotCaptured OnDepotCaptured;

	// Auffuellen im Depot: je Durchgang (0,5 s) und Soldat hoechstens ein Anteil (Magazine, 1 Handgranate, 1 Zusatzmunition),
	// Fahrzeuge Kraftstoff mit FuelLitersPerSecond und Stationsmunition
	static constexpr float UpdateSeconds = 0.5f;
	static constexpr int32 RoundsPerUpdate = 60;
	static constexpr float FuelLitersPerSecond = 20.f;
	static constexpr int32 StationRoundsPerUpdate = 50;
	// Ausgabe im Feld (P6-M3): stehendes Nachschubfahrzeug mit Ladung versorgt Eigene im Umkreis
	static constexpr float FieldIssueRadius = 1500.f;
	// Laden/Entladen: kg je Sekunde (5 t in 50 s)
	static constexpr float LoadKgPerSecond = 100.f;
	// Ausgabe waehrend "Versorgen": groesserer Bereich (Verband ist verteilt)
	static constexpr float TaskIssueRadius = 4000.f;
	static constexpr float IssueTimeoutSeconds = 90.f;
	// Weitergeben im Verband (Entscheidung §9): Soldat unter ShareLowFraction erhaelt ein Magazin von einem Kameraden ueber
	// ShareDonorFraction in ShareRange, alle ShareSeconds
	static constexpr float ShareSeconds = 2.f;
	static constexpr float ShareRange = 400.f;
	static constexpr float ShareLowFraction = 0.25f;
	static constexpr float ShareDonorFraction = 0.6f;

private:
	// Auffuellen aus einem Bestand (Depot oder Laderaum) im Umkreis; ExcludeVehicle = der Versorger selbst
	void ResupplyArea(FMilInventory& Stock, const FGameplayTag& Faction, const FVector& Location, float Radius, int32 ExcludeVehicle);
	void UpdateLoading();
	void UpdateResupplyTasks();
	void ShareAmmoInOrgs();
	void UpdateRepairs();
	void UpdateAILogistics();
	void SubmitMove(const struct FResupplyTask& Task, const FVector& Destination);
	void UpdateCapture(int32 DepotIndex);

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;

	// Gueterarten aus den Einstellungen (beim ersten Zugriff geladen)
	mutable FMilSupplyCatalog Catalog;
	mutable bool bCatalogLoaded = false;
	UPROPERTY(Transient) mutable TArray<TObjectPtr<const UMilSupplyDefinition>> LoadedDefinitions;

	TArray<FMilDepotState> Depots;
	struct FLoadTask
	{
		FMilVehicleId Vehicle;
		int32 Depot = INDEX_NONE;
		bool bUnload = false;
	};
	TArray<FLoadTask> LoadTasks;
	TArray<struct FResupplyTask> ResupplyTasks;
	TSet<FMilVehicleId> IssuingVehicles;	// Ausgabebereich vergroessert (Versorgen)
	float ShareAccumulator = 0.f;
	struct FRepairTask
	{
		FMilVehicleId Vehicle;
		FGameplayTag Faction;
		TArray<FMilUnitId> Workers;
		float PartsCredit = 0.f;	// bereits bezahlte HP (Ersatzteile)
		float IdleSeconds = 0.f;
	};
	TArray<FRepairTask> RepairTasks;
	float AIAccumulator = 0.f;
public:
	static constexpr float AILogisticsSeconds = 5.f;
	// Anzeige (Minimap): laufende Versorgungsauftraege (Trupp-Fahrzeuge und Ziel)
	TConstArrayView<FResupplyTask> GetResupplyTasks() const { return ResupplyTasks; }
private:
	float Accumulator = 0.f;
};
