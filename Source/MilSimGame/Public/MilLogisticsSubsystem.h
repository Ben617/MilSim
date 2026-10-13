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

private:
	// Auffuellen aus einem Bestand (Depot oder Laderaum) im Umkreis; ExcludeVehicle = der Versorger selbst
	void ResupplyArea(FMilInventory& Stock, const FGameplayTag& Faction, const FVector& Location, float Radius, int32 ExcludeVehicle);
	void UpdateLoading();
	void UpdateCapture(int32 DepotIndex);

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCrewSubsystem> CrewSubsystem;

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
	float Accumulator = 0.f;
};
