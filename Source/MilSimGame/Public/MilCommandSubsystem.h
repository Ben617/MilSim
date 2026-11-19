#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilCommandTypes.h"
#include "MilOrder.h"
#include "MilTactics.h"
#include "MilCommandSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilMovementSubsystem;
class UMilOrganizationSubsystem;
class UMilFormationSubsystem;
class UMilCombatSubsystem;
class UMilOrderSubsystem;

// Einziger Eingang fuer Befehle: SubmitRequest -> Validierung -> Warteschlange -> Ausfuehrung im naechsten
// Simulationsschritt (ProcessPendingCommands, aufgerufen vom UMilSimulationSubsystem). Dadurch werden Befehle
// immer an einer definierten Stelle des festen Takts wirksam (reproduzierbar, spaeter Server-RPC-Punkt).
// Lokale Eingaben veraendern den Weltzustand nie direkt. Laufende Befehle (Bewegen) sind Auftraege im
// UMilOrderSubsystem (P4-M1: Status, Ergebnis, Abbruchbedingungen).
// Taktik-Befehl (T-M1): ausgefuehrt vom UMilTacticSubsystem (bindet sich an; keine Abhaengigkeit Befehle -> Taktik)
DECLARE_MULTICAST_DELEGATE_ThreeParams(FMilTacticCommandEvent, FMilCommandId /*CommandId*/, const FMilCommandRequest& /*Request*/, TConstArrayView<FMilUnitId> /*Units*/);

UCLASS()
class MILSIMGAME_API UMilCommandSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	FMilTacticCommandEvent OnTacticCommand;
	// Verbaende, fuer die eine Formation gilt (F-M1): oberste vollstaendig befohlene Verbaende; reine Fahrzeugauswahl -> gemeinsamer
	// Verband der fuehrenden Gruppen
	void CollectFormationOrgs(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles, TArray<FMilOrgId>& OutOrgs) const;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Prueft und reiht ein. Ergebnis (angenommen/abgelehnt, Befehls-ID) steht sofort fest.
	FMilCommandResult SubmitRequest(const FMilCommandRequest& Request);

	// Fuehrt alle eingereihten Befehle aus (erneute Pruefung gegen den aktuellen Zustand)
	void ProcessPendingCommands();

	// Aktive Auftraege und noch eingereihte Befehle
	int32 NumActiveCommands() const;

	// Typ eines aktiven Befehls (leerer Tag, wenn nicht aktiv)
	FGameplayTag GetActiveCommandType(FMilCommandId Command) const;
	// Verfuegbare Befehle (K-M4): Befehle, die mindestens eine Einheit der Auswahl tatsaechlich ausfuehren kann
	// (Auf-/Absitzen, Handgranate/Nahkampf nur Infanterie zu Fuss mit Bestand, Zusatzwaffe mit Bestand, Feueranforderung nur mit
	// erreichbarer Steilfeuerwaffe, Formation nur mit vollstaendig gewaehltem Verband). Taktiken: Taktiksystem
	// Wegfilter zur Marschart (UT-M10; nullptr, wo keiner noetig ist). Reine Zuordnung, auch fuer Tests.
	static TSubclassOf<class UNavigationQueryFilter> MarchFilter(EMilMarchType March);

	void GetAvailableCommands(const FGameplayTag& Faction, TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles,
		FGameplayTagContainer& OutCommands) const;

	// Einheiten anhalten und aus ihrem Auftrag loesen (z. B. gebrochene Moral, P4-M6)
	void HaltUnits(TConstArrayView<FMilUnitId> Units) { StopUnits(Units, EMilOrderExit::Stopped); }

private:
	void ExecuteMove(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units);
	// Auftrag nach Typ-Eigenschaften (MilSim::Orders::GetTraits) ausfuehren (P4-M4)
	void ExecuteOrder(FMilCommandId CommandId, FMilCommandRequest Request, TConstArrayView<FMilUnitId> Units);
	FVector ComputeWithdrawTarget(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Faction) const;
	// Befehlskette (P4-M5): passende Doktrin fuer Auftrag und Verband (nullptr = keine Zerlegung)
	const class UMilDoctrineDefinition* FindDoctrine(const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units, FMilOrgId& OutOrg) const;
	void ExecuteChain(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units, FMilOrgId Org, const class UMilDoctrineDefinition& Doctrine);
	void Replan(const FMilOrder& FailedChild);
	// Neuplanung (D-M3): laufende Befehlsketten alle 2 s - vorderer Teil unter 50 % Staerke -> Reserve uebernimmt seinen Auftrag;
	// Verzoegern: Teil mit 25 % Verlust weicht hinter die naechste Linie aus
	struct FChainChild { FMilOrgId Org; EMilTaskRole Role = EMilTaskRole::Maneuver; FVector Target = FVector::ZeroVector; int32 Initial = 0; bool bDone = false; };
	struct FChainInfo { FMilCommandId Parent; FMilOrgId Org; FMilCommandRequest Template; FVector Forward = FVector::ForwardVector; float ReserveDistance = 15000.f; TArray<FChainChild> Children; };
	TArray<FChainInfo> Chains;
	int32 ChainStepCounter = 0;
	void UpdateChains();
	// Ausweichen (UT-M9): gestaffeltes Loesen der Reihe. Liefert false, wenn der Verband zusammen zurueckgeht -
	// dann laeuft der Rueckzug wie bisher als ein Marschauftrag.
	bool ExecuteWithdraw(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units);
	// Befehl mit eigener Faelligkeit einreihen (ohne Befehlsweg - er kommt aus einem laufenden Auftrag)
	FMilCommandId QueueDelayed(const FMilCommandRequest& Request, float DelaySeconds);
	// Einheiten, die fuer das Ausweichen aus der Formation geloest sind und nach ihrem Teilauftrag wieder
	// eingegliedert werden. Der Auftrag des Verbandes endet sofort, sobald die Teilauftraege ihn uebernehmen -
	// daran kann das Eingliedern also nicht haengen (sonst zieht die Formation alle sofort zurueck).
	TSet<FMilUnitId> WithdrawRejoin;
	// Aufklaeren (UT-M11): in Spruengen vorgehen, zwischen den Spruengen beobachten
	void ExecuteRecon(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units);
	// Kapitel AU (AU-M4): laufende Aufklaerungen - Feuer halten, gesichtete Gegner melden, nach Entdeckung zum
	// letzten Beobachtungshalt ausweichen. Der Lauf endet mit einem anderen Befehl an den Trupp oder dem Ausweichen.
	struct FReconRun
	{
		FMilCommandId Id;
		TArray<FMilUnitId> Units;
		FGameplayTag Faction;
		FVector2D Start = FVector2D::ZeroVector;
		TArray<FVector2D> Legs;
		TArray<FMilCommandId> Jumps;
		TSet<FMilUnitId> ReportedUnits;
		TSet<FMilVehicleId> ReportedVehicles;
		// AU-M5: Kleindrohnen des Verbands - starten beim Trupp, kreisen vor ihm Richtung Ziel, landen am Ende
		TArray<FMilVehicleId> Drones;
		FVector2D Target = FVector2D::ZeroVector;
	};
	void LaunchReconDrones(FReconRun& Run, TConstArrayView<FMilOrgId> TopOrgs);
	void GuideReconDrones(const FReconRun& Run);
	void RecallReconDrones(const FReconRun& Run);
	TArray<FReconRun> ReconRuns;
	int32 ReconEvasions = 0;
	int32 ReconContactReports = 0;
	TMap<FGameplayTag, int32> ReconReportsByFaction;
	void UpdateRecon();
	// Sichern (UT-M12, offener Rest aus UT-M11): Posten auf einem Ring um den Raum, jeder mit eigenem
	// Teilauftrag. false = kein Ring moeglich (ein einzelner Posten), dann laeuft der Auftrag wie bisher.
	bool ExecuteSecure(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units);
	// Reserven (UT-M11): laufende Reserveauftraege pruefen und bei Ausloeser einsetzen
	void UpdateReserves();
	static constexpr float ReserveEnemyRange = 60000.f;	// 600 m um den Warteraum
	// Wechselstellungen (UT-M8): Verteidigungsauftraege, deren Variante die Stellung wechselt, weichen unter
	// anhaltendem Feuer in eine Ausweichstellung aus
	void UpdateDefencePositions();
	TMap<FMilCommandId, double> LastPositionSwitch;
	static constexpr float SwitchSuppression = 0.5f;		// mittlere Unterdrueckung, ab der gewechselt wird
	static constexpr double SwitchCooldownSeconds = 30.0;	// nicht oefter als alle 30 s
	static constexpr float SwitchBackCm = 12000.f;			// 120 m zurueck
	// Feuereroeffnungsentfernung dieser Einheit fuer diesen Auftrag (UT-M6 Vorgabe, sonst Variante UT-M8)
	float FireAtRangeFor(const FMilCommandRequest& Request, FMilUnitId Unit) const;
	// --- Rueckmeldung an den Spieler (UT-M12) ---
	// "Befehl nicht ausfuehrbar": abgelehnt bei der Abgabe, bei der Ausfuehrung verworfen oder im Gelaende
	// nicht moeglich. Ort = Ziel des Befehls, damit der Klick auf die Meldung dorthin springt.
	void ReportImpossible(const FMilCommandRequest& Request, const TCHAR* Reason) const;
	// Flankenbedrohung (taktisches Profil FlankReaction) und Verhalten ohne Verbindung (NoContactBehavior),
	// beides alle 2 s mit den uebrigen Auftragspruefungen
	void UpdateFlankThreats();
	void UpdateLinkLoss();
	// Zusammenhalt (taktisches Profil Cohesion): Nachzuegler auf dem Marsch
	void UpdateCohesion();
	// Einheiten, die wegen Nachzueglern langsamer gehen, mit ihrer befohlenen Geschwindigkeit
	TMap<FMilUnitId, float> CohesionSlowed;
	// Verbaende, deren Flankenreaktion bereits gelaufen ist (einmal je Bedrohung, nicht in jedem Takt)
	TSet<FMilOrgId> FlankReacted;
	// Verbaende, die wegen fehlender Verbindung schon gehandelt haben
	TSet<FMilOrgId> LinkLossHandled;
	// Fernwegplanung (S4-2): ab dieser Entfernung erst grob ueber das Kostenraster der Weltbeschreibung,
	// weil weiter draussen noch kein Navmesh liegt. Gleiche Werte wie bei den Fahrzeugen (W-M3).
	static constexpr float CoarsePathDistance = 100000.f;		// 1 km
	static constexpr float CoarsePathMaxSlopeDegrees = 35.f;	// Infanterie nimmt steilere Haenge als Fahrzeuge
	static constexpr float FlankThreatRange = 50000.f;		// 500 m um den Verband
	static constexpr double FlankFreshSeconds = 20.0;		// nur frische Kontaktmeldungen
	static constexpr float CohesionGapCm = 6000.f;			// 60 m Rueckstand gelten als Nachzuegler
	static constexpr float CohesionSlowFactor = 0.45f;		// so langsam geht die Spitze, bis er wieder dran ist
	void CommitReserve(FMilCommandId ParentId, const FVector& ChildTarget);
	int32 CountActive(FMilOrgId Org) const;
public:
	int32 NumReplans() const { return Replans; }
private:
	int32 Replans = 0;
	TArray<TObjectPtr<const class UMilDoctrineDefinition>> Doctrines;
	void ExecuteStop(TConstArrayView<FMilUnitId> Units);
	void ExecuteSetAltitude(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles, const FGameplayTag& Altitude);
	void ExecuteSetFormation(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> Vehicles, const FGameplayTag& Formation);
	void ExecuteFormTeam(TConstArrayView<FMilUnitId> Units);
	void ExecuteReload(TConstArrayView<FMilUnitId> Units);
	void ExecuteSetPosture(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Posture);
	void ExecuteAttack(TConstArrayView<FMilUnitId> Units, FMilUnitId Target, FMilVehicleId TargetVehicle = FMilVehicleId());
	void ExecuteSetROE(TConstArrayView<FMilUnitId> Units, const FGameplayTag& ROE);
	// Befehl Einsatzregel (K-M3): vollstaendig gewaehlte Verbaende erhalten die Regel als eigene, einzeln gewaehlte Soldaten eine
	// eigene Einstellung; MilSim.ROE.Inherit loescht sie. Danach wirksame Regel der betroffenen Soldaten neu bestimmen
	void ExecuteROECommand(TConstArrayView<FMilUnitId> Units, const FGameplayTag& ROE);
public:
	// Wirksame Regel der Soldaten neu bestimmen (eigene Einstellung, sonst Verband aufwaerts, sonst Standard), z. B. nach einer Taktik
	void RefreshROE(TConstArrayView<FMilUnitId> Units);
	// Anzeige (K-M3/K-M4): wirksame Regel und Herkunft einer Einheit ("eigene", "Verband", "uebernommen")
	FString DescribeROE(FMilUnitId Unit) const;
	// FilterClass (UT-M10): Wegkosten je Marschart; nullptr = Standardfilter.
	// Oeffentlich, damit Tests den geplanten Weg messen koennen (Spieltest-Befund S4-2, Gewaesser).
	// bOutCoarse: der Weg stammt aus der Grobplanung bzw. ist nur eine Gerade - er wird unterwegs ueber das
	// Navmesh verfeinert (FMilUnitPath::RefinedUpTo).
	void BuildPath(const FVector& Start, const FVector& Goal, TArray<FVector>& OutWaypoints,
		TSubclassOf<class UNavigationQueryFilter> FilterClass = nullptr, bool* bOutCoarse = nullptr);
private:
	void HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After);
	void DetachUnitFromCurrentCommand(FMilUnitId Unit, EMilOrderExit Exit);
	void HandleOrderFinished(const FMilOrder& Order);
	void StopUnits(TConstArrayView<FMilUnitId> Units, EMilOrderExit Exit);
	// Vorausgruppe (UT-M10): Der erste Unterverband marschiert voraus, die uebrigen folgen mit Abstand.
	// Liefert false, wenn der Verband keine Unterverbaende hat oder die Marschart keine Vorausgruppe kennt -
	// dann marschiert er als Ganzes.
	bool ExecuteMarchWithVanguard(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units);
	// So lange darf die Hauptgruppe hoechstens auf ihren Abstand warten
	static constexpr float MaxVanguardWaitSeconds = 20.f;
	// Strecke (2D) im Wasser zwischen A und B (H2-M2), 0 = keine
	double WaterDistance(const FVector& A, const FVector& B) const;
	static constexpr float InfantryAgentRadius = 34.f;
	static constexpr float InfantryAgentHeight = 144.f;
	void HandleUnitMovementFinished(FMilUnitId Unit);
	void HandleUnitRemoved(FMilUnitId Unit);

public:
	// FU-M1: Rueckmeldung des letzten Befehls aus dem Panel Feuerunterstuetzung (Anzeige im Panel)
	struct FMilPanelReport { FGameplayTag Faction; FString Text; double Time = -1.0; bool bAccepted = false; };
	const FMilPanelReport& GetLastPanelReport() const { return LastPanelReport; }
private:
	struct FPendingCommand
	{
		FMilCommandId Id;
		FMilCommandRequest Request;
		int32 ExecuteAtStep = 0;	// D-M4: Befehlsverzug (Schrittzaehler des Befehlssystems)
	};
	int32 CommandStep = 0;
	// Gefechtsstaende (D-M4): letzter Fuehrer je Verband, Ausfall bis Schritt
	TMap<FMilOrgId, FMilUnitId> LastCommanders;
	TMap<FMilOrgId, int32> OutageUntil;
	void UpdateCommandPosts();
	float ComputeDelaySeconds(const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units) const;
	bool IsOrgInOutage(FMilOrgId Org) const;
public:
	// Restverzug eines wartenden Befehls an Einheiten des Verbandes in Sekunden (0 = keiner); Ausfall des Gefechtsstands
	float GetPendingDelaySeconds(FMilOrgId Org) const;
	TSet<FMilVehicleId> LostCommandPosts;	// A-M8: bereits gemeldete zerstoerte Kommandofahrzeuge
	bool IsCommandPostOut(FMilOrgId Org) const { return IsOrgInOutage(Org); }
private:

	TArray<FPendingCommand> PendingCommands;
	// P5-M0: Befehlsspitzen verteilen - je Schritt hoechstens so viele befehligte Einheiten (mindestens ein Befehl),
	// der Rest folgt im naechsten Schritt (Reihenfolge bleibt; zaehlbasiert, damit reproduzierbar)
	static constexpr int32 MaxCommandUnitsPerStep = 1500;
	// Gewicht eines Soldaten im Befehl "Stellung ausbauen" (UT-M12, gemessen: ein Bauplatz kostet so viel
	// wie etwa 50 Soldaten in einem Marschbefehl - ein Navmesh-Test je Platz)
	static constexpr int32 FortifyCommandWeight = 50;
public:
	int32 GetNumPendingCommands() const { return PendingCommands.Num(); }
	// AU-M4 (Tests, Anzeige): laufende Aufklaerungen, ausgewichene Trupps, Kontaktmeldungen der Aufklaerer
	int32 GetNumReconRuns() const { return ReconRuns.Num(); }
	int32 GetReconEvasions() const { return ReconEvasions; }
	int32 GetReconContactReports() const { return ReconContactReports; }
	// AU-M6: Feindmeldungen der Aufklaerung einer Fraktion (die Fuehrung wartet auf die erste)
	int32 GetReconContactReports(const FGameplayTag& Faction) const { const int32* N = ReconReportsByFaction.Find(Faction); return N ? *N : 0; }
	// Nach dem Laden eines Spielstands (SL-M3): Befehlskennungen bis einschliesslich Highest sind vergeben, neue
	// Befehle muessen darueber beginnen - sonst bekaeme ein neuer Befehl die Kennung eines geladenen Auftrags.
	void ReserveCommandIds(uint32 Highest) { CommandIdAllocator.ReserveUpTo(Highest); }

private:
	FMilIdAllocator CommandIdAllocator;
	bool bWarnedNoNavigation = false;

	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<class UMilCrewSubsystem> CrewSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<class UMilVehicleMovementSubsystem> VehicleMovementSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<class UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient)
	TObjectPtr<class UMilLogisticsSubsystem> LogisticsSubsystem;

	// Fahrbefehle (P5-M4): Fahrzeuge der Anforderung, der eingestiegenen Soldaten und der befohlenen Verbaende
	void ExecuteVehicleOrders(const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units);
	// FU-M1: Steilfeuer, Feuer einstellen und Luftunterstuetzung aus dem Panel Feuerunterstuetzung
	void ExecutePanelCommand(const FPendingCommand& Pending);
	FMilPanelReport LastPanelReport;

	UPROPERTY(Transient)
	TObjectPtr<UMilMovementSubsystem> MovementSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMilFormationSubsystem> FormationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCombatSubsystem> CombatSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMilOrderSubsystem> OrderSubsystem;
};
