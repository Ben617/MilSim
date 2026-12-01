#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilFormationLayout.h"
#include "MilAir.h"
#include "MilVehicleMovementSubsystem.generated.h"

class UMilVehicleSubsystem;
struct FMilStructureState;
class UMilCrewSubsystem;
class UMilSurfaceSubsystem;

// Bodenbewegung der Fahrzeuge (Phase 5, P5-M4). Je Schritt: fahrbereit (Fahrer, Kraftstoff, Antrieb), Untergrund,
// Kinematik (MilSim::VehicleMovement::Step), Bodenhoehe, Kraftstoff, Laerm. Pfade auf dem Fahrzeug-Navmesh
// (Agent "Vehicle"). Fahrbefehle kommen aus dem Befehlssystem (direkt an Fahrzeuge oder ueber die Gruppe).
UCLASS()
class MILSIMGAME_API UMilVehicleMovementSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void SimulateStep(float StepSeconds);

	// Fahrzeuge nebeneinander zum Ziel (Front zum Ziel); BackOffset: so weit hinter dem Ziel anhalten (Fahrzeug folgt
	// der abgesessenen Gruppe). Liefert die Zahl der Fahrzeuge mit Weg.
	// Facing: Front am Ziel vorgeben (Korrektur 2026-11-13) - Reihe quer dazu, Landfahrzeuge am Ziel darauf ausrichten
	int32 ExecuteMove(TConstArrayView<FMilVehicleId> Vehicles, const FVector& Target, bool bFast, float BackOffset = 0.f,
		const FVector* Facing = nullptr);
	// Fahrzeugformation (F-M4, nur Landfahrzeuge; Boote/Luftfahrzeuge wie ExecuteMove): Kolonne faehrt in der Spur des ersten
	// Fahrzeugs mit Abstand, andere Formen fahren ihre Plaetze an. Formen "nur im Stand" fahren in der Ersatzform und nehmen am
	// Ziel ihre Plaetze ein (Ausrichten am Platz). Facing: Formationsfront vorgeben (sonst Richtung zum Ziel).
	int32 ExecuteFormationMove(TConstArrayView<FMilVehicleId> Vehicles, const FVector& Target, bool bFast, const FMilVehicleFormationOrder& Formation,
		float BackOffset = 0.f, const FVector* Facing = nullptr);
	void Stop(TConstArrayView<FMilVehicleId> Vehicles);
	// Wartende Aufstellungen (Formen "nur im Stand"), fuer Tests/Anzeige
	int32 NumPendingPlacements() const { return PendingPlacements.Num(); }

	bool IsMoving(FMilVehicleId Vehicle) const;
	// Fahrbereit: Fahrer handlungsfaehig, Kraftstoff vorhanden, Antrieb nicht zerstoert, Fahrzeug nicht zerstoert
	bool CanDrive(FMilVehicleId Vehicle) const;
	// Je Fahrzeugindex (Stand des letzten Schritts)
	float GetNoiseRange(int32 VehicleIndex) const { return NoiseRanges.IsValidIndex(VehicleIndex) ? NoiseRanges[VehicleIndex] : 0.f; }
	FGameplayTag GetSurface(int32 VehicleIndex) const { return Surfaces.IsValidIndex(VehicleIndex) ? Surfaces[VehicleIndex] : FGameplayTag(); }

	// Wasser (P5-M6): Weg ueber Wasserzellen (Untergrund MilSim.Surface.Water); false, wenn kein Wasserweg
	bool FindWaterPath(const FVector& Start, const FVector& Goal, TArray<FVector>& OutWaypoints, float DraftCm = 0.f);

	// Fahrzeugdeck (B-M3): Fahrzeug auf ein Schiff laden bzw. ueber die Rampe absetzen. Das geladene Fahrzeug
	// faehrt nicht selbst und steht auf dem Traeger; beim Absetzen kommt es vor der Rampe an Land bzw. ins Wasser.
	bool LoadVehicle(FMilVehicleId Carrier, FMilVehicleId Cargo, FString* OutReason = nullptr);
	int32 UnloadVehicles(FMilVehicleId Carrier, const FVector& Target);
	int32 NumCarried(FMilVehicleId Carrier) const;

	// Anlanden (B-M2): Boote fahren so dicht wie moeglich an die Stelle an Land und setzen dort ab. Liefert die
	// Zahl der Boote, die losfahren. Beim Eintreffen steigen Mitfahrer und Besatzung (ausser dem Bootsfuehrer) aus.
	int32 OrderBeach(TConstArrayView<FMilVehicleId> Vehicles, const FVector& Target);
	// Boote, die gerade anlanden (Test und Fehlersuche)
	int32 NumBeaching() const;
	bool IsWater(const FVector& Location);
	// Naechster Wasserpunkt (Zellmitte) im Umkreis; false, wenn keiner
	bool FindNearestWater(const FVector& Location, float Radius, FVector& OutLocation);
	// Luft (P5-M7): Landeplatz am bzw. nahe dem Ziel (freie, ebene Flaeche); false, wenn keiner gefunden
	bool FindLandingZone(const FVector& Goal, float Radius, float MaxDeviation, FMilVehicleId Ignore, FVector& OutLocation) const;
	bool IsLandingZoneValid(const FVector& Location, float Radius, float MaxDeviation, FMilVehicleId Ignore, float& OutGroundZ) const;

	// Fernwegplanung (W-M3): ab dieser Entfernung zuerst grob ueber das Kostenraster, mit dieser zulaessigen Steigung
	static constexpr float CoarsePathDistance = 100000.f;
	static constexpr float CoarsePathMaxSlopeDegrees = 30.f;
	static constexpr float WaterCellSize = 500.f;
	// Anlanden (B-M2): So weit wird um die Stelle an Land nach Wasser gesucht
	static constexpr float BeachSearchRadius = 10000.f;
	// Tiefgang (B-M1): DraftCm > 0 sperrt zu flache Zellen

	// Agent fuer das Fahrzeug-Navmesh (DefaultEngine.ini, SupportedAgents "Vehicle")
	static constexpr float NavAgentRadius = 150.f;
	static constexpr float NavAgentHeight = 250.f;
	// Abstand, mit dem Fahrzeuge einer abgesessenen Gruppe folgen
	static constexpr float FollowBackOffset = 2000.f;

	// Wegplanung an Land (H2-M1: Strassenvorzug ueber UMilNavFilter_Vehicle; WeightTons: nur Bruecken mit ausreichender Traglast, 0 = alle)
	// bAmphibious: Ein Schwimmpanzer darf ins Wasser; jedes andere Landfahrzeug haelt am Ufer, wenn es keine
	// tragfaehige Querung gibt (Spieltest 2026-10-27).
	// bOutCoarse: der Weg stammt aus der Grobplanung bzw. ist nur eine Gerade - er wird unterwegs ueber das
	// Navmesh verfeinert (FMilVehicleMotion::RefinedUpTo).
	bool PlanLandPath(const FVector& From, const FVector& Goal, TArray<FVector>& OutWaypoints, const FGameplayTag& Faction = FGameplayTag(),
		float WeightTons = 0.f, bool bAmphibious = false, bool* bOutCoarse = nullptr) const;
	// Fernweg verfeinern: je Fahrzeug alle RefineInterval Schritte
	static constexpr int32 RefineInterval = 10;
	// So lange steht ein Fahrzeug auf einem Grobweg vor Wasser oder Hang, bevor es den Weg aufgibt
	static constexpr float BlockedGiveUpSeconds = 45.f;
	// Spieltest 2026-11-20: Brueckenquerungen ueber die Achse - so weit vor bzw. hinter der Bruecke liegen Anfahr- und Abfahrpunkt
	static constexpr float CrossingApproachCm = 600.f;
	static constexpr float CrossingCatchCm = 1500.f;	// Wasser so nah an einer Bruecke gilt als Querung
	static constexpr float CrossingExtendCm = 500.f;	// Anfahr-/Abfahrpunkt in diesen Schritten weiter hinaus, bis die Gerade trocken ist
	static constexpr int32 CrossingExtendSteps = 8;
	// Abstand zwischen Landfahrzeugen (Spieltest 2026-11-20): Suchraster, Luecke zum Vorausfahrzeug, laengste Wartezeit
	// und wie lange danach ohne Abstand weitergefahren wird
	static constexpr float SpacingCellCm = 1500.f;
	static constexpr float SpacingGapCm = 300.f;
	static constexpr float SpacingMaxWaitSeconds = 10.f;
	static constexpr float SpacingPassSeconds = 3.f;
	static constexpr float SpacingOverlapFactor = 0.9f;	// so nah (Anteil der halben Laengen) gilt als Ueberdecken
	static constexpr float SpacingMergeCm = 300.f;	// Einfaedeln: gleicher Wegpunkt (Abstand) und Naehe dazu
	// FK-4 Traglast: vor der Einfahrt (so weit vor dem Bug) warten, solange die Fahrzeuge auf der Bruecke samt diesem die
	// Traglast ueberschreiten - bei Traglast unter dem doppelten Gewicht quert eins nach dem anderen. Hoechstens so lange
	// (z. B. liegengebliebenes Fahrzeug auf der Bruecke), danach faehrt es trotzdem.
	static constexpr float BridgeEntryProbeCm = 600.f;
	static constexpr float BridgeMaxWaitSeconds = 90.f;
	TArray<int32> BridgeOfVehicle;	// je Fahrzeugindex die Bruecke, auf der es steht (INDEX_NONE = keine), je Schritt
public:
	// N-1 Traglast (2026-12-01): erste intakte Bruecke auf dem Weg (Deckhoehe), die WeightTons nicht traegt; nullptr =
	// keine. OutEntry: letzter Punkt des Weges vor dem Deck.
	const FMilStructureState* FindOverloadedBridgeOnPath(const FVector& Start, TConstArrayView<FVector> Path, float WeightTons,
		FVector* OutEntry = nullptr) const;
	static constexpr float DeckHeightToleranceCm = 400.f;
	static constexpr float WeakBridgeStopCm = 1500.f;	// ohne Umweg endet der Weg so weit vor dem Deck
	// Meldungen "Bruecke traegt nicht" (gesammelt in der Planung, gemeldet im naechsten Schritt), fuer Tests zaehlbar
	int32 NumWeakBridgeStops() const { return WeakBridgeStops; }
	int32 NumWeakBridgeDetours() const { return WeakBridgeDetours; }
private:
	struct FWeakBridgeNote { FGameplayTag Faction; int32 Bridge = INDEX_NONE; FVector Location = FVector::ZeroVector; float LoadTons = 0.f; float WeightTons = 0.f; };
	mutable TArray<FWeakBridgeNote> PendingWeakBridgeNotes;
	mutable int32 WeakBridgeStops = 0;
	mutable int32 WeakBridgeDetours = 0;
	TMap<TPair<FGameplayTag, int32>, double> LastWeakBridgeReport;
	double WeakBridgeClock = 0.0;
public:
	void AlignCrossings(const FVector& From, TArray<FVector>& InOutWaypoints) const;
	// Flussquerung (H2-M1): Weg ueber die guenstigste tragfaehige Bruecke; false, wenn keine passt
	bool PlanViaBridge(const FVector& From, const FVector& Goal, float WeightTons, TArray<FVector>& OutWaypoints) const;

	// Gewaesser umfahren (Spieltest 2026-10-27): Ein Weg um das Wasser herum ueber ein Raster, in dem Wasser
	// gesperrt ist und tragfaehige Querungen frei sind. Das Navmesh plant zwischen diesen Punkten fein weiter.
	// Liefert false, wenn es keinen Weg an Land gibt (dann bleibt nur das Ufer).
	bool PlanAroundWater(const FVector& From, const FVector& Goal, float WeightTons, TArray<FVector>& OutWaypoints) const;
	// Kantenlaenge des Umfahrungsrasters: fein genug fuer einen Bach, grob genug fuer grosse Karten
	static constexpr float DetourCellSize = 1000.f;
	static constexpr int32 DetourMaxNodes = 40000;
	// Hoehenstufe der Luftfahrzeuge (C-M1); liefert die Zahl der umgestellten Luftfahrzeuge
	int32 SetAltitudeBand(TConstArrayView<FMilVehicleId> Vehicles, EMilAltitudeBand Band);
	// Hoehe ueber Grund der befohlenen Stufe (0 = am Boden)
	float GetBandAltitude(EMilAltitudeBand Band) const;
	// Kampfhubschrauber (C-M3): im Tiefflug hinter Deckung, zum Schuss kurz steigen und wieder absinken
	void UpdatePopUp(float StepSeconds);
	int32 NumPoppedUp() const { return PoppedUp; }
	// Wegfilter der Landfahrzeuge: Strassenvorzug (UMilNavFilter_Vehicle), sobald die Karte Strassen hat (H2-M1)
	TSubclassOf<class UNavigationQueryFilter> GetPathFilter() const;

	// Kapitel BR: Landfahrzeuge, deren restlicher Weg ueber die (zerstoerte) Bruecke fuehrt, planen neu. Liefert die
	// Zahl der Fahrzeuge, deren Weg danach noch ueber die Bruecke fuehrt (Navmesh noch nicht nachgezogen).
	int32 ReplanAroundBridge(int32 Structure);
	// So lange wird nach einer Sprengung nachgeplant, bis das Navmesh die Luecke kennt
	static constexpr float BridgeReplanSeconds = 10.f;

private:
	float ComputeMobilityFactor(int32 VehicleIndex) const;
	float TraceGround(const FVector& Location, float Fallback) const;
	bool CanDriveIndex(int32 VehicleIndex) const;

	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilSurfaceSubsystem> SurfaceSubsystem;

	TArray<float> NoiseRanges;
	// Kapitel BR: zerstoerte Bruecken, um die noch nachgeplant wird (Bauwerk, Restzeit)
	TArray<TPair<int32, float>> PendingBridgeReplans;
	bool bBridgeEventsBound = false;
	void OnStructureDestroyed(int32 Structure);
	int64 RefineStep = 0;
	// Ort der letzten Bodenhoehen-Messung je Fahrzeugindex (P5-M9: Spur nur nach 2 m Fahrt)
	TArray<FVector> LastGroundTrace;
	TArray<FGameplayTag> Surfaces;

	// Fahrzeugformationen (F-M4)
	void DriveColumn(TConstArrayView<int32> Indices, const FVector& Goal, const FVector& Direction, float Distance, bool bFast);
	void DriveToSlots(TConstArrayView<int32> Indices, const FVector& Center, const FVector& Direction, const FMilFormationParams& Params, bool bFast, bool bAlign);
	void UpdatePendingPlacements();
	struct FPendingPlacement
	{
		TArray<FMilVehicleId> Vehicles;
		FVector Center = FVector::ZeroVector;
		FVector Direction = FVector::ForwardVector;
		FMilFormationParams Params;
	};
	TArray<FPendingPlacement> PendingPlacements;
	void CancelPlacements(TConstArrayView<FMilVehicleId> Vehicles);
	static constexpr float AlignYawRate = 30.f;

private:
	int32 PoppedUp = 0;	// Kampfhubschrauber im Pop-up (C-M3)
	float PopUpAccumulator = 0.f;
};
