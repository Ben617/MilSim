#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilBenchmarkSubsystem.generated.h"

// Lastfaelle des Belastungstests (Phase 3, P3-M1)
UENUM()
enum class EMilBenchmarkScenario : uint8
{
	Idle,   // alle stehen, Kampf/KI an, kein Kontakt (Grundlast)
	Move,   // jeder Verband rueckt schnell 100 m vor, Kampf/KI aus (Bewegungskosten)
	Fight,  // wie Move, aber Kampf/KI an -> Gefecht (Gesamtlast)
	Order,  // je Fraktion ein einziger Befehl an alle Soldaten (Spitzenlast Befehlsverarbeitung), Kampf/KI aus
	Far,    // Fronten bei -/+650 m (kein Gegner naeher als 1,1 km): alle Verbaende aggregiert, ruecken 100 m vor, Kampf/KI an
	Assault, // Phase 4 (P4-M9): je Verband ein Angriffsauftrag 200 m nach vorn (Befehlsketten nach Doktrin), Kampf/KI/Moral/Deckung an
	Mech,    // Phase 5 (P5-M9): Zuege mit je einem Jeep pro Gruppe, aufgesessen (soweit Plaetze), schnell 100 m vor, Kampf/KI an
	Tactics, // Taktikkapitel (T-M9): Seite 0 greift je Verband 200 m nach vorn an (seit N-M8 Taktik Angriff mit Einbruch, gemischte Erfahrung), Seite 1 verteidigt, Kampf/KI an
	Combined, // Ausruestungskapitel (E-M10): gemischte Zuege (Spezialisten, MG-, Panzerabwehr-, Moersertrupp); Angriff nach Doktrin 200 m vor,
	          // jeder Verband fordert zu Beginn Moerserfeuer auf die gegnerische Front an; Kampf/KI an
	Supply,   // Phase 6 (P6-M7): wie Fight mit 35 % Munition; je Seite ein Depot hinter der Front und ein Logistiktrupp je vier Zuege,
	          // der zu Beginn einen Zug versorgt; Weitergeben im Verband und Logistik-KI laufen mit; Kampf/KI an
	Fortified, // Kapitel Pioniere (ENG-M7): Seite 1 in Graeben (ein Grabenabschnitt je Unterverband), Seite 0 greift nach Doktrin 200 m an; Kampf/KI an
	Armor,     // Kapitel Z (Z-M7): Zuege mit drei motorisierten Gruppen und einer Panzerbesatzung (aufgesessen), Nebelwaende zwischen den Fronten,
	           // schnell 100 m vor; Kampf/KI an
	Urban,     // Kapitel Strukturen (H-M7): Seite 1 besetzt je Zug ein Mehrfamilien- und ein Wohnhaus an ihrer Front, Seite 0 greift nach
	           // Doktrin 200 m an (Ortskampf-KI raeumt); Kampf/KI an
	Brigade,   // Kapitel Kommandostrukturen (D-M8): Bataillone je Seite; Seite 0 greift je Bataillon nach Doktrin an (Ketten bis zur Gruppe),
	           // Seite 1 fuehrt die Fuehrungs-KI (Verteidigen/Angriff mit Schwerpunkt, Reserve); Meldungen laufen mit; Kampf/KI an
	Mech2,     // Kapitel Land (A-M11): Panzergrenadierzuege (drei Gruppen mit Schuetzenpanzer, eine Panzerbesatzung), aufgesessen, Angriff nach
	           // Doktrin 200 m vor; Maschinenkanonen, Lenkflugkoerper, Absitzen; Kampf/KI an
	Urban2,    // Kapitel H2 (H2-M8): wie Urban mit begehbaren Gebaeuden (Laufwege), Seite 0 raeumt das gegenueberliegende Gebaeude Raum fuer
	           // Raum; Gebaeude aus BenchmarkUrban2Buildings (Plattenbau, Schule, Scheune - Brand moeglich); Kampf/KI an
	Urban3,    // Kapitel S (S-M8): wie Urban2, zusaetzlich mit dem Bauteilsatz im Gefecht - die Verteidiger
	           // verbarrikadieren je Gebaeude eine Oeffnung, die Angreifer sprengen einen Mauerbruch (Bauteile
	           // werden dabei zur Laufzeit neu gesetzt); Kampf/KI an
	UnitTactics, // Kapitel UT (UT-M12): die Einheitentaktik unter Last - jeder Verband mit einem anderen
	           // taktischen Profil, Seite 0 greift mit wechselnden Angriffsvarianten und Marscharten an,
	           // Seite 1 verteidigt mit wechselnden Verteidigungsvarianten und baut ihre Stellungen aus;
	           // dazu je vierter Verband Aufklaeren bzw. Reserve. Zeigt die Kosten der Pruefungen, die seit
	           // Kapitel UT alle 2 s ueber die laufenden Auftraege gehen (Wechselstellungen, Reserven,
	           // Flankenbedrohung, Verbindung, Zusammenhalt) und die der Meldungen; Kampf/KI an
	Naval,     // Kapitel B (B-M8): wie Fight, dazu der Seekrieg - je Seite Korvette und Fregatte auf See, Seite 0
	           // bringt Landungsboote mit Infanterie an die Kueste, zwei Seeminensperren liegen davor, mittlerer
	           // Seegang; zeigt die Kosten von Schiffen, Wassertiefe, Wassereinbruch und Sonar
	Strategy,  // Kapitel ST (ST-M9): wie Fight, aber beide Seiten handeln nach einem Strategieplan - Seite 0
	           // greift mit drei Streifen und Schwerpunkt in der Mitte an (Reserve zurueck), Seite 1 verteidigt
	           // in zwei Linien mit Sicherung; die Lagebeurteilung laeuft mit kurzem Takt, damit Wechsel und
	           // Phasenfortschritt in der Messzeit vorkommen; Kampf/KI an
	Air,       // Kapitel C (C-M9): wie Mech, dazu Luftkrieg - je Seite Kampfhubschrauber im Deckungsflug und Drohnen, Seite 0 fordert
	           // Luftnahunterstuetzung an (Erdkampfflugzeug), Seite 1 haelt Flugabwehr bereit; Kampf/KI an
	Recon,     // Kapitel AU (AU-M7): wie Fight, dazu zwei deutsche Aufklaerungskompanien hinter Seite 0 (Fennek, aufgesessen,
	           // je Spaehzug ein Drohnentrupp); jeder Spaehzug klaert gegen die Front auf (Spruenge, Meldungen, Drohnen); Kampf/KI an
	Conceal,   // Kapitel TA (TA-M7): wie Mech, aber Seite 1 steht getarnt (Tarnnetz) und bleibt am Ort, Seite 0 greift an;
	           // zeigt die Kosten der Signatur, der Stufen am Kontakt und (auf der grossen Karte) des Waldes; Kampf/KI an
	Night,     // Kapitel NA (NA-M7): wie Fight um 2 Uhr nachts, Fronten auf halbem Abstand (Nachtsicht ~240 m) - Nachtsichtgeraete, Feuer verraet, Feuerdisziplin,
	           // Leuchtkugeln, langsamere Bewegung; Kampf/KI an
};

USTRUCT()
struct FMilBenchmarkConfig
{
	GENERATED_BODY()

	UPROPERTY() EMilBenchmarkScenario Scenario = EMilBenchmarkScenario::Fight;
	// Soldaten gesamt (je Fraktion die Haelfte, aufgerundet auf ganze Verbaende)
	UPROPERTY() int32 Soldiers = 1000;
	// Schritte vor der Messung (Formationszuordnung, Raster)
	UPROPERTY() int32 WarmupSteps = 20;
	// Gemessene Schritte (600 = 30 s Simulationszeit bei 20 Hz)
	UPROPERTY() int32 MeasureSteps = 600;
};

USTRUCT()
struct FMilBenchmarkResult
{
	GENERATED_BODY()

	UPROPERTY() bool bValid = false;
	UPROPERTY() FMilBenchmarkConfig Config;
	UPROPERTY() int32 SpawnedSoldiers = 0;
	UPROPERTY() int32 SpawnedOrgs = 0;
	UPROPERTY() double SpawnMilliseconds = 0.0;
	UPROPERTY() double WallSeconds = 0.0;
	UPROPERTY() int64 StoreBytes = 0;
	UPROPERTY() int32 ActiveSoldiersAtEnd = 0;
	UPROPERTY() int32 ShotsFired = 0;
	UPROPERTY() int32 EnemyHits = 0;
	// Mittlere zurueckgelegte Strecke der Soldaten in m (Funktionsnachweis fuer Move/Fight/Order)
	UPROPERTY() double MeanDistanceMovedMeters = 0.0;
	UPROPERTY() int32 AggregatedSoldiersAtEnd = 0;
	// Phase 4: Auftraege (inkl. Teilauftraege der Ketten), Soldaten in Deckung bzw. unterdrueckt am Ende
	UPROPERTY() int32 OrdersCreated = 0;
	UPROPERTY() int32 SoldiersInCoverAtEnd = 0;
	UPROPERTY() int32 SuppressedSoldiersAtEnd = 0;
	// Phase 5: Fahrzeuge
	UPROPERTY() int32 SpawnedVehicles = 0;
	UPROPERTY() int32 MountedSoldiersAtStart = 0;
	UPROPERTY() int32 VehicleHits = 0;
	UPROPERTY() int32 VehiclesDestroyed = 0;
	UPROPERTY() double MeanVehicleDistanceMeters = 0.0;
	UPROPERTY() int32 SmokeCloudsAtStart = 0;
	UPROPERTY() int32 AircraftAtStart = 0;		// Lastfall Air (C-M9)
	UPROPERTY() int32 ReconRunsAtStart = 0;		// Lastfall Recon (AU-M7)
	UPROPERTY() int32 ReconDronesAtStart = 0;
	UPROPERTY() int32 ReconReports = 0;
	UPROPERTY() int32 ConcealedVehiclesAtStart = 0;	// Lastfall Conceal (TA-M7)
	UPROPERTY() int32 NightFlares = 0;				// Lastfall Night (NA-M7): Leuchtkugeln der KI
	UPROPERTY() int32 BuildingsAtStart = 0;
	UPROPERTY() int32 OccupiedAtStart = 0;
	// D-M8: Entscheidungen der Fuehrungs-KI und Meldungen waehrend der Messung
	UPROPERTY() int32 CommandAIDecisions = 0;
	UPROPERTY() int32 Reports = 0;
	UPROPERTY() FString ReportPath;
};

// Belastungstest: erzeugt grosse Verbaende in der aktuellen Karte, erteilt szenariogemaesse Befehle ueber das
// normale Befehlssystem und fuehrt eine feste Zahl von Simulationsschritten sofort aus (entkoppelt von der
// Echtzeit, headless faehig). Ergebnis aus der Messstatistik des Simulations-Subsystems, Bericht als JSON unter
// Saved/Benchmarks. Konsole: MilSim.Bench.Run <Idle|Move|Fight|Order|Far|Assault|Mech|Tactics|Combined|Supply|Fortified|Armor|Urban|Brigade|Mech2> <Soldaten> [Schritte], MilSim.Bench.Spawn,
// MilSim.Bench.Orders, MilSim.Bench.Report.
UCLASS()
class MILSIMGAME_API UMilBenchmarkSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// Erzeugt Verbaende (Template aus den Projekteinstellungen) fuer insgesamt Soldiers Soldaten in Reihen hinter der
	// jeweiligen Front (x = -/+ FrontDistance). Liefert die Zahl erzeugter Soldaten.
	int32 SpawnForces(int32 Soldiers, float InFrontDistance = FrontDistance, const class UMilOrgTemplate* TemplateOverride = nullptr, float SpacingScale = 1.f);
	bool HasSpawnedForces() const { return SpawnedOrgs[0].Num() + SpawnedOrgs[1].Num() > 0; }

	// Befehle des Lastfalls an die erzeugten Verbaende (ueber UMilCommandSubsystem, wirksam im naechsten Schritt)
	void IssueScenarioOrders(EMilBenchmarkScenario Scenario);

	// Vollstaendiger Lauf (blockierend): ggf. erzeugen, Aufwaermen, Befehle, Messung, Bericht
	FMilBenchmarkResult Run(const FMilBenchmarkConfig& Config);

	// Schreibt den Bericht (Ergebnis + Statistik je Abschnitt/Zaehler) als JSON; liefert den Pfad
	FString WriteReport(const FMilBenchmarkResult& Result) const;
	// Statistik der laufenden Simulation ins Log (auch ohne Benchmark, z. B. im Spiel)
	void LogProfilerSummary() const;

	static bool ParseScenario(const FString& Text, EMilBenchmarkScenario& OutScenario);
	static const TCHAR* ScenarioName(EMilBenchmarkScenario Scenario);

	// Abstand der Fronten zur Kartenmitte: Luecke 2 x 180 m > wirksame Reichweite -> im Leerlauf kein Kontakt
	static constexpr float FrontDistance = 18000.f;
	static constexpr float FarFrontDistance = 65000.f;
	static constexpr float NightFrontDistance = 9000.f;	// NA-M7: Fronten 180 m auseinander (Nachtsicht mit Restlichtverstaerker)
	static constexpr float AdvanceDistance = 10000.f;
	static constexpr float ColumnSpacing = 5500.f;
	static constexpr float RowSpacing = 5000.f;
	static constexpr int32 MaxColumns = 12;
	// Lastfall Brigade: Bataillone brauchen mehr Raum (Spalten-/Reihenabstand x3, 6 Spalten)
	static constexpr float BrigadeSpacingScale = 3.f;

private:
	void CollectUnits(int32 Side, TArray<FMilUnitId>& OutUnits) const;

	// Lastfall Supply: Depots und Logistiktrupps je Seite
	void SpawnLogistics();
	// Lastfall Fortified: Graeben fuer Seite 1
	void SpawnFortifications();
	// Lastfall Armor: je zwei Verbaende eine Nebelwolke vor der eigenen Front
	void SpawnSmokeScreens();
	// Lastfall Strategy (ST-M9): je Seite einen Strategieplan anlegen - Angriff mit Schwerpunkt gegen
	// Verteidigung in der Tiefe. Der Raum kommt aus den Standorten der eigenen Verbaende, das Ziel aus dem
	// Schwerpunkt der Gegenseite; die Verbandsstaerke aus der Zahl ihrer handlungsfaehigen Soldaten.
	void SetupStrategyPlans();
	// Lastfall Air (C-M9): Hubschrauber, Drohnen und Luftunterstuetzung je Seite
	void SpawnAirWar(struct FMilBenchmarkResult& Result);
	void SpawnRecon(struct FMilBenchmarkResult& Result);
	// Lastfall Naval (B-M8): Schiffe, Landungsboote und Seeminensperren
	void SpawnNaval(struct FMilBenchmarkResult& Result);
	// Lastfall Urban: Gebaeude je Zug der Seite 1, Besetzen
	void SpawnUrban(struct FMilBenchmarkResult& Result, bool bUrban2 = false, bool bUrban3 = false);
	TArray<FVector> UrbanTargets; // Urban2: besetzte Gebaeude der Seite 1 (Ziele des Raeumens)
	TArray<FMilOrgId> LogisticsTeams[2];

	TArray<FMilOrgId> SpawnedOrgs[2];
	TArray<FGameplayTag> SideFactions;
};
