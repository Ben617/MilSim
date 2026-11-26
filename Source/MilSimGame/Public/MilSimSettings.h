#pragma once

#include "CoreMinimal.h"
#include "MilBattery.h"
#include "MilCombatValue.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "MilCloseCombat.h"
#include "MilRoomFight.h"
#include "MilRoomFire.h"
#include "MilSmoke.h"
#include "MilAir.h"
#include "MilVegetation.h"
#include "MilSupply.h"
#include "MilFormationLayout.h"
#include "MilGraphicsSettings.h"
#include "MilSceneLook.h"
#include "MilVehicleLook.h"
#include "MilTownPlan.h"
#include "MilSound.h"
#include "MilAnim.h"
#include "MilSimSettings.generated.h"

class UMilEchelonDefinition;
class UMilFormationDefinition;
class UMilOrgAIDefinition;
class UMilOrgTemplate;
class UMilDoctrineDefinition;
class AMilUnitRepresentationActor;
class UMilVisualCatalog;

// Projektweite MilSim-Einstellungen (Projekteinstellungen > Game > MilSim, gespeichert in DefaultGame.ini).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MilSim"))
class MILSIMGAME_API UMilSimSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UMilSimSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Alle Hierarchieebenen; daraus werden die Regeln fuer erlaubte Unterebenen gebaut
	UPROPERTY(Config, EditAnywhere, Category = "Organization")
	TArray<TSoftObjectPtr<UMilEchelonDefinition>> EchelonDefinitions;

	// Befehlshaber-Nachfolge (P4-M2): Rollen in absteigender Prioritaet (MilSim.Role.*); andere Rollen danach
	UPROPERTY(Config, EditAnywhere, Category = "Organization", meta = (Categories = "MilSim.Role"))
	TArray<FGameplayTag> CommanderRolePriority;

	// Befehlsketten (P4-M5): Doktrinen fuer die Zerlegung von Verbandsauftraegen
	UPROPERTY(Config, EditAnywhere, Category = "Organization")
	TArray<TSoftObjectPtr<UMilDoctrineDefinition>> DoctrineDefinitions;

	// Kapitel Nahkampf und Erfahrung (N-M1): Erfahrungsstufen
	UPROPERTY(Config, EditAnywhere, Category = "Organization")
	TSoftObjectPtr<class UMilExperienceDefinition> ExperienceDefinition;

	// Kapitel AU: Ausbildungsstufen Handwerk und Koerper
	UPROPERTY(Config, EditAnywhere, Category = "Organization")
	TSoftObjectPtr<class UMilTrainingDefinition> TrainingDefinition;

	// Kampfwert der Fuehrungs-KI (Kapitel KA, KA-M6), PLATZHALTER-Werte: Bewaffnung, Panzerung, Munition,
	// Moral, Erfahrung, Erschoepfung, Deckung und Erhoehung. Ein Data Asset hat Vorrang, wenn eines gesetzt ist.
	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	FMilCombatValueWeights CombatValue;

	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	TSoftObjectPtr<class UMilCombatValueDefinition> CombatValueDefinition;

	// Handgranaten und Nahkampf (N-M4/N-M5), PLATZHALTER-Werte
	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	FMilGrenadeParams Grenade;

	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	FMilCloseCombatParams CloseCombat;

	// Feuerkampf im Raum und Sicherung geraeumter Raeume (Kapitel KA, KA-M9), PLATZHALTER-Werte
	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	FMilRoomFightParams RoomFight;

	// Brand im Gebaeude: Ausbreitung ueber den Raumgraph, Rauch, Loeschen (Kapitel KA, KA-M10), PLATZHALTER-Werte
	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	FMilRoomFireParams RoomFire;

	// Trefferzonen und Koerperschutz (E-M2)
	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	FMilHitZoneParams HitZones;

	// Rauch als Sichtsperre (Z-M2), PLATZHALTER-Werte
	UPROPERTY(Config, EditAnywhere, Category = "Combat")
	FMilSmokeParams Smoke;

	// Taktikkapitel (T-M1): Taktiken (Reihenfolge = Anzeige im Panel)
	UPROPERTY(Config, EditAnywhere, Category = "Organization")
	TArray<TSoftObjectPtr<class UMilTacticDefinition>> TacticDefinitions;

	// Logistik (P6-M1): Gueterarten (MilSim.Supply.*)
	UPROPERTY(Config, EditAnywhere, Category = "Logistics")
	TArray<TSoftObjectPtr<class UMilSupplyDefinition>> SupplyDefinitions;

	// Kapitel Pioniere (ENG-M2): baubare Bauwerke (Reihenfolge = Befehlsleiste)
	UPROPERTY(Config, EditAnywhere, Category = "Engineering")
	TArray<TSoftObjectPtr<class UMilStructureDefinition>> StructureDefinitions;

	// Kapitel KE (KE-M5): Baukasten der vorbereiteten Stellungen (Szenario-Einstellung je Seite)
	UPROPERTY(Config, EditAnywhere, Category = "Engineering")
	TSoftObjectPtr<class UMilStructureDefinition> PreparedTrench = TSoftObjectPtr<class UMilStructureDefinition>(FSoftObjectPath(TEXT("/Game/MilSim/Data/Structures/DA_Structure_TrenchShallow.DA_Structure_TrenchShallow")));
	UPROPERTY(Config, EditAnywhere, Category = "Engineering")
	TSoftObjectPtr<class UMilStructureDefinition> PreparedFightPosition = TSoftObjectPtr<class UMilStructureDefinition>(FSoftObjectPath(TEXT("/Game/MilSim/Data/Structures/DA_Structure_FightPosRifleWood.DA_Structure_FightPosRifleWood")));
	UPROPERTY(Config, EditAnywhere, Category = "Engineering")
	TSoftObjectPtr<class UMilStructureDefinition> PreparedDugout = TSoftObjectPtr<class UMilStructureDefinition>(FSoftObjectPath(TEXT("/Game/MilSim/Data/Structures/DA_Structure_Dugout.DA_Structure_Dugout")));
	// KE-M6: Bau-Punkte (Soldatenminuten) je Punkt der Kraefteauswahl
	UPROPERTY(Config, EditAnywhere, Category = "Engineering", meta = (ClampMin = "0.1"))
	float FortificationPointsPerForcePoint = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Engineering")
	TSoftObjectPtr<class UMilStructureDefinition> PreparedObstacle = TSoftObjectPtr<class UMilStructureDefinition>(FSoftObjectPath(TEXT("/Game/MilSim/Data/Structures/DA_Structure_Wire.DA_Structure_Wire")));

	// Fraktion des lokalen Spielers (Phase 1: fest; spaeter aus Sandbox-Konfiguration)
	UPROPERTY(Config, EditAnywhere, Category = "Player", meta = (Categories = "MilSim.Faction"))
	FGameplayTag DefaultPlayerFaction;

	// Einsatzregel neu erzeugter Einheiten (beide Seiten); im Spiel ueber das Panel fuer die eigene Seite umschaltbar
	UPROPERTY(Config, EditAnywhere, Category = "Combat", meta = (Categories = "MilSim.ROE"))
	FGameplayTag DefaultROE;

	// Verhalten der Verbands-KI (nicht vom Spieler gefuehrte Fraktionen)
	UPROPERTY(Config, EditAnywhere, Category = "AI")
	TSoftObjectPtr<UMilOrgAIDefinition> DefaultOrgAI;

	// Taktische Profile (UT-M1): Vorlagen, die im Spiel zur Wahl stehen, und das Standardprofil fuer Verbaende,
	// die keines gesetzt haben
	UPROPERTY(Config, EditAnywhere, Category = "Tactics")
	TArray<TSoftObjectPtr<class UMilTacticalProfile>> TacticalProfiles;

	UPROPERTY(Config, EditAnywhere, Category = "Tactics")
	TSoftObjectPtr<class UMilTacticalProfile> DefaultTacticalProfile;

	// Strategien (Kapitel ST, ST-M1): Vorlagen, die vor dem Gefecht zur Wahl stehen - Angriffs- und
	// Abwehrstrategien gemischt, die Rolle steht im Asset.
	UPROPERTY(Config, EditAnywhere, Category = "Strategy")
	TArray<TSoftObjectPtr<class UMilStrategyDefinition>> Strategies;

	// Navmesh beim Spielstart einmal synchron neu bauen. Schuetzt vor leeren Navigationsdaten, wenn der Editor
	// eine Karte wechselt und das PIE waehrend eines laufenden Editor-Neubaus kopiert. Fuer kleine Karten guenstig.
	UPROPERTY(Config, EditAnywhere, Category = "Simulation")
	bool bRebuildNavigationOnBeginPlay = true;

	// Fester Simulationstakt (Schritte pro Sekunde)
	UPROPERTY(Config, EditAnywhere, Category = "Simulation", meta = (ClampMin = "5", ClampMax = "120", Units = "Hertz"))
	float SimulationRate = 20.f;

	// Hoechstens so viele Simulationsschritte pro Frame (Schutz bei Lastspitzen; Rest verfaellt)
	UPROPERTY(Config, EditAnywhere, Category = "Simulation", meta = (ClampMin = "1", ClampMax = "20"))
	int32 MaxSimulationStepsPerFrame = 5;

	// Zellgroesse des Raumrasters fuer Nachbarschaftsabfragen
	UPROPERTY(Config, EditAnywhere, Category = "Simulation", meta = (ClampMin = "100", Units = "Centimeters"))
	float SpatialGridCellSize = 2000.f;

	// Verfuegbare Formationen; Reihenfolge = Schnelltasten Ziffernblock 1, 2, ...
	UPROPERTY(Config, EditAnywhere, Category = "Formations")
	TArray<TSoftObjectPtr<UMilFormationDefinition>> FormationDefinitions;

	// Formation, wenn weder Verband noch Hierarchieebene eine vorgeben
	UPROPERTY(Config, EditAnywhere, Category = "Formations", meta = (Categories = "MilSim.Formation"))
	FGameplayTag DefaultFormation;

	// Hierarchieebene neu gebildeter Trupps (Taste T)
	UPROPERTY(Config, EditAnywhere, Category = "Formations", meta = (Categories = "MilSim.Echelon"))
	FGameplayTag TeamEchelon;

	// Untergrund (P5-M4): ohne Untergrund-Volumen gilt das Physical Material des Bodens (Zuordnung), sonst der Standard
	UPROPERTY(Config, EditAnywhere, Category = "Surface", meta = (Categories = "MilSim.Surface"))
	FGameplayTag DefaultSurface;

	UPROPERTY(Config, EditAnywhere, Category = "Surface", meta = (Categories = "MilSim.Surface"))
	TMap<TSoftObjectPtr<class UPhysicalMaterial>, FGameplayTag> SurfaceByPhysicalMaterial;

	// Wasser sichtbar (F-M6): Material der Wasserflaeche (PLATZHALTER, halbtransparent, Parameter "Color"/"Opacity");
	// fehlt es, wird die Engine-Grundform-Farbe verwendet
	UPROPERTY(Config, EditAnywhere, Category = "Surface")
	TSoftObjectPtr<class UMaterialInterface> WaterMaterial;

	UPROPERTY(Config, EditAnywhere, Category = "Surface")
	FLinearColor WaterColor = FLinearColor(0.05f, 0.25f, 0.6f, 0.6f);

	UPROPERTY(Config, EditAnywhere, Category = "Surface")
	FLinearColor ShoreColor = FLinearColor(0.76f, 0.66f, 0.42f, 1.f);

	UPROPERTY(Config, EditAnywhere, Category = "Surface", meta = (Units = "Centimeters"))
	float ShoreWidth = 500.f;

	// Schnee (A-M2): Geschwindigkeitsfaktor der Infanterie und Farbe der Schneeflaeche
	UPROPERTY(Config, EditAnywhere, Category = "Surface", meta = (ClampMin = "0.05", ClampMax = "1"))
	float InfantrySnowSpeedFactor = 0.6f;

	// Gewaesser (H2-M2): Infanterie schwimmend bzw. in einer Furt (Faktor auf die Geschwindigkeit); Wegplanung waehlt Schwimmen nur, wenn
	// die Strecke durchs Wasser, mit 1/Faktor gewichtet, kuerzer ist als der Weg ueber Bruecke oder Furt
	UPROPERTY(Config, EditAnywhere, Category = "Surface", meta = (ClampMin = "0.05", ClampMax = "1"))
	float InfantrySwimSpeedFactor = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category = "Surface", meta = (ClampMin = "0.05", ClampMax = "1"))
	float InfantryFordSpeedFactor = 0.6f;

	// Schwimmen ist die Ausnahme, nicht der Regelweg (Spieltest 2026-10-27: "zu Fuss schwimmen sie durch").
	// Der Aufschlag macht den Umweg ueber Bruecke oder Furt lohnend: Mit dem blossen Tempoverhaeltnis war
	// Schwimmen fast immer billiger als jeder Umweg.
	UPROPERTY(Config, EditAnywhere, Category = "Movement", meta = (ClampMin = "1"))
	float InfantrySwimCostFactor = 8.f;

	// Weiter als das schwimmt die Infanterie gar nicht; ohne Querung endet der Weg dann am Ufer.
	UPROPERTY(Config, EditAnywhere, Category = "Movement", meta = (ClampMin = "0", Units = "Centimeters"))
	float InfantryMaxSwimDistance = 5000.f;

	// Batteriesalve (Kapitel KA, KA-M8): Eine Feueranforderung geht an alle Rohre desselben Verbandes - das
	// naechste schiesst sich ein, die uebrigen fallen danach mit Zeitversatz ein. PLATZHALTER-Werte.
	UPROPERTY(Config, EditAnywhere, Category = "Fire Support")
	FMilBatteryParams Battery;

	// Stellungswechsel der Fahrzeugartillerie nach einem Feuerauftrag (A-M6); 0 = aus
	UPROPERTY(Config, EditAnywhere, Category = "Fire Support", meta = (ClampMin = "0", Units = "Centimeters"))
	float ArtilleryRelocateDistance = 20000.f;

	// Sensoren (A-M7): Luftraumradar (Luftziele werden Kontakte, ohne Sichtlinie), Feuerleitbereich fuer Flugabwehr-Starter,
	// Artillerieortung (feuernde gegnerische Steilfeuerwaffen werden Kontakte)
	UPROPERTY(Config, EditAnywhere, Category = "Sensors", meta = (ClampMin = "0", Units = "Centimeters"))
	float AirRadarRange = 800000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Sensors", meta = (ClampMin = "0", Units = "Centimeters"))
	float FireControlRange = 300000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Sensors", meta = (ClampMin = "0", Units = "Centimeters"))
	float CounterBatteryRange = 1500000.f;

	// Fernmelde und ELOKA (A-M8, vor Kapitel G ueber den Befehlsverzug): Stoeren im Umkreis verlaengert den Verzug, eigener Mast
	// (im Umkreis) bzw. Satellit (ueberall) verkuerzt ihn; Peilen ortet gegnerische Gefechtsstaende und Stoersender ungefaehr
	UPROPERTY(Config, EditAnywhere, Category = "Electronic Warfare", meta = (ClampMin = "0", Units = "Centimeters"))
	float JamRange = 500000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Electronic Warfare", meta = (ClampMin = "1"))
	float JamDelayFactor = 2.f;

	UPROPERTY(Config, EditAnywhere, Category = "Electronic Warfare", meta = (ClampMin = "0.1", ClampMax = "1"))
	float CommsRelayFactor = 0.75f;

	UPROPERTY(Config, EditAnywhere, Category = "Electronic Warfare", meta = (ClampMin = "0", Units = "Centimeters"))
	float MastRelayRange = 1000000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Electronic Warfare", meta = (ClampMin = "0", Units = "Centimeters"))
	float DirectionFindingRange = 1000000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Electronic Warfare", meta = (ClampMin = "0", Units = "Centimeters"))
	float DirectionFindingAccuracy = 1500.f;

	// Sanitaet (A-M10, nur mit Szenario-Schalter Verwundung)
	UPROPERTY(Config, EditAnywhere, Category = "Medical", meta = (ClampMin = "0", ClampMax = "1"))
	float WoundSurvivalChance = 0.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Medical", meta = (ClampMin = "1", Units = "Seconds"))
	float BleedOutSeconds = 600.f;

	UPROPERTY(Config, EditAnywhere, Category = "Medical", meta = (ClampMin = "1", Units = "Seconds"))
	float FirstAidSeconds = 20.f;

	UPROPERTY(Config, EditAnywhere, Category = "Medical", meta = (ClampMin = "1", Units = "Seconds"))
	float WoundRecoverSeconds = 120.f;

	UPROPERTY(Config, EditAnywhere, Category = "Medical", meta = (ClampMin = "0", Units = "Centimeters"))
	float MedicRange = 3000.f;

	UPROPERTY(Config, EditAnywhere, Category = "Medical", meta = (ClampMin = "0", Units = "Centimeters"))
	float MedicalPickupRange = 1500.f;

	// Kraeftekatalog (I-M5): waehlbare Gliederungen fuer das Menue
	UPROPERTY(Config, EditAnywhere, Category = "Organizations")
	TSoftObjectPtr<class UMilForceCatalog> ForceCatalog;

	// Luftstreitkraefte (C-M1): Hoehen der Stufen ueber Grund
	UPROPERTY(Config, EditAnywhere, Category = "Air")
	FMilAirBands AirBands;

	// Menue (F1-M2): spielbare Karten (Karteninfos mit Aufstellungsraeumen) in der Reihenfolge der Kartenwahl
	UPROPERTY(Config, EditAnywhere, Category = "Menu")
	TArray<TSoftObjectPtr<class UMilMapInfo>> MenuMaps;

	// Weltgenerierung zur Laufzeit (W-M8): Karteninfo der leeren Grundkarte, in der die erzeugte Welt aufgebaut wird
	UPROPERTY(Config, EditAnywhere, Category = "World")
	TSoftObjectPtr<class UMilMapInfo> GeneratedMapInfo;

	// Inhalte, aus denen der Generator baut (W-M6/W-M7)
	UPROPERTY(Config, EditAnywhere, Category = "World")
	TArray<TSoftObjectPtr<class UMilSettlementBlock>> GeneratorSettlementBlocks;

	// Ortsgenerator (Kapitel OG): Gebaeude der Orte mit Zone, Gewicht und Rolle; leer = Bausteine wie bisher
	UPROPERTY(Config, EditAnywhere, Category = "World")
	TArray<FMilTownBuilding> GeneratorTownBuildings;

	UPROPERTY(Config, EditAnywhere, Category = "World")
	TSoftObjectPtr<class UMilStructureDefinition> GeneratorBridge;

	// Brueckenarten nach Spannweite (Kapitel BR)
	UPROPERTY(Config, EditAnywhere, Category = "World")
	TArray<TSoftObjectPtr<class UMilStructureDefinition>> GeneratorBridges;

	UPROPERTY(Config, EditAnywhere, Category = "World")
	TSoftObjectPtr<class UMilStructureDefinition> GeneratorFord;

	// Aufstellung in zwei Linien (Vorgabe des Benutzers 2026-11-09): je Ebene, wer vorn und wer dahinter steht.
	// Ebene ohne Regel = eine Linie wie bisher.
	UPROPERTY(Config, EditAnywhere, Category = "Formation")
	TArray<FMilSubunitLineRule> DeploymentLineRules;

	// Gattungen, die als Kampftruppen gelten (Regel bRearNonCombat)
	UPROPERTY(Config, EditAnywhere, Category = "Formation", meta = (Categories = "MilSim.Branch"))
	FGameplayTagContainer CombatBranches;

	// Navmesh um die Rufer (grosse und erzeugte Welten): Kantenlaenge einer Navmesh-Kachel. Klein, damit die
	// erste Kachel am Standort einer Einheit schnell steht (Befund 2026-11-10: bei 128 m kostete eine Kachel
	// rund 6 s Rechenzeit). 0 = Wert der Karte lassen.
	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (ClampMin = "0", Units = "Centimeters"))
	float InvokerNavTileSize = 3200.f;

	// Zellgroesse des Fahrzeug-Navmesh in solchen Welten. Fahrzeuge (Agent 150 cm) brauchen keine 19-cm-Zellen;
	// groebere Zellen bauen um ein Vielfaches schneller. 0 = Wert der Karte lassen.
	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (ClampMin = "0", Units = "Centimeters"))
	float InvokerNavVehicleCellSize = 50.f;

	// Karteneditor (W-M10): Startbestand eines Depots, das mit dem Depot-Werkzeug gesetzt wird.
	// Daten statt Code, damit keine Gueterart im Menue fest verdrahtet ist.
	UPROPERTY(Config, EditAnywhere, Category = "World")
	TArray<FMilInventoryItem> EditorDepotStock;

	UPROPERTY(Config, EditAnywhere, Category = "World")
	TSoftObjectPtr<class UMilStructureDefinition> GeneratorHedge;

	// Ab dieser Kantenlaenge streamt die erzeugte Welt (Gelaende und Navmesh folgen den Einheiten, W-M3)
	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (ClampMin = "1000"))
	float GeneratedStreamingSizeMeters = 5000.f;

	// Brueckenlegepanzer (A-M9): Bauwerk der gelegten Bruecke
	UPROPERTY(Config, EditAnywhere, Category = "Engineering")
	TSoftObjectPtr<class UMilStructureDefinition> BridgeLayerStructure;

	UPROPERTY(Config, EditAnywhere, Category = "Surface")
	FLinearColor SnowColor = FLinearColor(0.92f, 0.94f, 0.97f, 1.f);

	// Spieltempo-Stufen (Zeitskalierung der Simulation, aufsteigend; 0 = Pause), Tasten Num+/Num-/P und Debug-Panel
	UPROPERTY(Config, EditAnywhere, Category = "Simulation")
	TArray<float> TimeScalePresets = { 0.f, 0.5f, 1.f, 2.f, 6.f };

	// Abstand zwischen Formationsplaetzen bei Gruppenbewegung
	UPROPERTY(Config, EditAnywhere, Category = "Commands", meta = (ClampMin = "50", Units = "Centimeters"))
	float FormationSpacing = 250.f;

	// Darstellungskatalog (GR-M1): Zuordnung Schluessel (MilSim.Visual.*) -> Darstellungssatz.
	// Leer = ueberall Platzhalter, wie bisher. Das UMilVisualSubsystem laedt ihn je Welt.
	UPROPERTY(Config, EditAnywhere, Category = "Representation")
	TSoftObjectPtr<UMilVisualCatalog> VisualCatalog;

	// Darstellungsklasse fuer Einheiten (Phase 1: Platzhalter-Actor fuer jede Einheit)
	UPROPERTY(Config, EditAnywhere, Category = "Representation")
	TSoftClassPtr<AMilUnitRepresentationActor> UnitRepresentationClass;

	UPROPERTY(Config, EditAnywhere, Category = "Representation", meta = (Categories = "MilSim.Faction"))
	TMap<FGameplayTag, FLinearColor> FactionColors;

	UPROPERTY(Config, EditAnywhere, Category = "Representation")
	FLinearColor UnknownFactionColor = FLinearColor(0.6f, 0.6f, 0.6f);

	// Darstellungs-LOD (P3-M3): bis zu diesem Abstand zur Kamera eigener Actor, sonst Instanz (ISM)
	UPROPERTY(Config, EditAnywhere, Category = "Representation", meta = (ClampMin = "0", Units = "Centimeters"))
	float RepresentationActorDistance = 8000.f;

	// Hoechstzahl gleichzeitiger Darstellungs-Actors (die naechsten zur Kamera)
	UPROPERTY(Config, EditAnywhere, Category = "Representation", meta = (ClampMin = "0"))
	int32 MaxRepresentationActors = 256;

	// Ab diesem Abstand zur Kamera werden Einheiten nicht gezeichnet
	UPROPERTY(Config, EditAnywhere, Category = "Representation", meta = (ClampMin = "0", Units = "Centimeters"))
	float RepresentationHiddenDistance = 300000.f;

	// Grafikstufen (GR-M11): Niedrig / Mittel / Hoch als Daten. Die Stufe DefaultGraphicsPreset gilt, solange der
	// Spieler nichts gewaehlt hat; ihre Darstellungswerte sollen den drei Werten oben entsprechen.
	UPROPERTY(Config, EditAnywhere, Category = "Graphics")
	TArray<FMilGraphicsLevel> GraphicsPresets;

	UPROPERTY(Config, EditAnywhere, Category = "Graphics", meta = (ClampMin = "0"))
	int32 DefaultGraphicsPreset = 1;

	// Vegetation aus der Landnutzung (GR-M5): je Untergrund eine Darstellung und eine Dichte je Hektar bei voller
	// Vegetationsstufe. Nur Darstellung - die Simulation liest den Untergrund, nicht die Baeume.
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Vegetation")
	TArray<FMilVegetationRule> VegetationRules;

	// Budget: hoechstens so viele Pflanzen je Gelaendekachel (bei mehr wird abgeschnitten und gemeldet)
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Vegetation", meta = (ClampMin = "0"))
	int32 MaxVegetationPerTile = 20000;

	// Szenenbild (FM-0): Licht, feste Belichtung, Dunst und Farbbild aus Tageszeit und Wetter. Aus = jede Karte
	// behaelt ihre eigenen Lichter (Zustand vor FM-0).
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|SceneLook")
	bool bApplySceneLook = true;

	UPROPERTY(Config, EditAnywhere, Category = "Graphics|SceneLook")
	FMilSceneLookParams SceneLook;

	// Werte fuer alle Werkstoffe (Naesse, Sonnenhoehe): Material Parameter Collection, die das Szenenbild fuellt
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|SceneLook")
	TSoftObjectPtr<class UMaterialParameterCollection> SceneParameters = TSoftObjectPtr<class UMaterialParameterCollection>(
		FSoftObjectPath(TEXT("/Game/MilSim/Materials/MPC_MilScene.MPC_MilScene")));

	// Werkstoffsystem der Fahrzeuge (FM-1): Vorlagenmaterial mit Anstrich, Abrieb, Schmutz, Naesse und Brand.
	// Leer = die Fahrzeuge behalten das einfache Platzhaltermaterial (Zustand vor FM-1).
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Vehicles")
	TSoftObjectPtr<class UMaterialInterface> VehicleMaterial = TSoftObjectPtr<class UMaterialInterface>(
		FSoftObjectPath(TEXT("/Game/MilSim/Materials/M_MilVehicle.M_MilVehicle")));

	// Anstrich fuer Fahrzeuge ohne Nation (generische Typen) und fuer Nationen ohne eigenen Anstrich
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Vehicles")
	FMilCamouflage DefaultCamouflage;

	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Vehicles")
	FMilVehicleLookParams VehicleLook;

	// Echte Fahrzeugmodelle (FM-3): Zuordnung Definition -> Wanne und Stationen. Fehlt der Katalog oder ein Eintrag,
	// bleibt das Fahrzeug ein Platzhalter.
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Vehicles")
	TSoftObjectPtr<class UMilVehicleModelCatalog> VehicleModels = TSoftObjectPtr<class UMilVehicleModelCatalog>(
		FSoftObjectPath(TEXT("/Game/MilSim/Art/Vehicles/DA_VehicleModels.DA_VehicleModels")));

	// Feldbefestigungen und Gelaendeobjekte (Kapitel FM): Zuordnung Bauwerksdefinition -> Modell (Feld Hull), gleicher
	// Katalogtyp wie bei den Fahrzeugen. Fehlt ein Eintrag, bleibt die Darstellung aus Bauteilen.
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Structures")
	TSoftObjectPtr<class UMilVehicleModelCatalog> StructureModels = TSoftObjectPtr<class UMilVehicleModelCatalog>(
		FSoftObjectPath(TEXT("/Game/MilSim/Art/Structures/DA_StructureModels.DA_StructureModels")));

	// Kapitel FX: Effektkatalog (Emitter, Waffenklassen, Untergruende; Scripts/Python/create_fx_content.py). Fehlt er,
	// gibt es keine Effekte (die Simulation laeuft unveraendert).
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Effects")
	TSoftObjectPtr<class UMilFxCatalog> FxCatalog = TSoftObjectPtr<class UMilFxCatalog>(
		FSoftObjectPath(TEXT("/Game/MilSim/Art/Fx/DA_FxCatalog.DA_FxCatalog")));

	// Soldatenfiguren je Haltung (FM-6 Vorstufe) statt Zylinder/Teilekoerper; aus = Platzhalter (Vergleichsmessung)
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Soldiers")
	bool bUseSoldierFigures = true;

	// Aus = alle Fahrzeuge als Platzhalter (Vergleichsmessung, Rueckfall bei Problemen)
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Vehicles")
	bool bUseVehicleModels = true;

	// TA-Rest: Gegnerische Soldaten und Fahrzeuge erst ab "erkannt" als 3D-Modell zeigen (Nebel des Krieges in der
	// Darstellung). Aus = alle Modelle wie frueher (Vergleich, Fehlersuche). Nur Darstellung, keine Simulation.
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Units")
	bool bHideUnknownEnemyModels = true;

	FLinearColor GetFactionColor(const FGameplayTag& Faction) const;

	// Belastungstest (P3-M1): Verbandsvorlage, aus der die Szenarien aufgebaut werden
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark")
	TSoftObjectPtr<UMilOrgTemplate> BenchmarkOrgTemplate;

	// Lastfall Mech (P5-M9): Zug mit Fahrzeugen (je Gruppe ein Jeep)
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark")
	TSoftObjectPtr<UMilOrgTemplate> BenchmarkMechTemplate;

	// Lastfall Combined (E-M10): gemischter Zug mit Spezialisten, MG-, Panzerabwehr- und Moersertrupp
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark")
	TSoftObjectPtr<UMilOrgTemplate> BenchmarkCombinedTemplate;

	// Lastfall Supply (P6-M7): Logistiktrupp
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark")
	TSoftObjectPtr<UMilOrgTemplate> BenchmarkLogisticsTemplate;

	// Lastfall Armor (Z-M7): Zug mit drei motorisierten Gruppen und einer Panzerbesatzung
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark")
	TSoftObjectPtr<UMilOrgTemplate> BenchmarkArmorTemplate;

	// Lastfall Mech2 (A-M11): gemischter mechanisierter Zug (Schuetzenpanzer, Kampfpanzer)
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark")
	TSoftObjectPtr<UMilOrgTemplate> BenchmarkMech2Template;

	// Lastfall Brigade (D-M8): Bataillon
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark")
	TSoftObjectPtr<UMilOrgTemplate> BenchmarkBrigadeTemplate;

	// Lastfall Urban (H-M7): Gebaeude je Zug der Verteidiger (das erste wird besetzt)
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark")
	TArray<TSoftObjectPtr<class UMilStructureDefinition>> BenchmarkUrbanBuildings;

	// Lastfall Urban2 (H2-M8): Gebaeude je Zug der Verteidiger (das erste wird besetzt und von Seite 0 geraeumt)
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark")
	TArray<TSoftObjectPtr<class UMilStructureDefinition>> BenchmarkUrban2Buildings;

	// FU-M1: Luftunterstuetzung je Seite, solange Szenario bzw. Test keinen eigenen Vorrat setzen (PLATZHALTER: zwei
	// Erdkampfeinsaetze je Seite). Ohne Flugzeug oder Beladung bzw. mit 0 Einsaetzen gibt es keine Luftunterstuetzung.
	UPROPERTY(Config, EditAnywhere, Category = "AirSupport")
	TSoftObjectPtr<class UMilVehicleDefinition> DefaultAirSupportAircraft;

	UPROPERTY(Config, EditAnywhere, Category = "AirSupport")
	TSoftObjectPtr<class UMilAirLoadout> DefaultAirSupportLoadout;

	UPROPERTY(Config, EditAnywhere, Category = "AirSupport", meta = (ClampMin = "0"))
	int32 DefaultAirSupportMissions = 0;

	UPROPERTY(Config, EditAnywhere, Category = "AirSupport", meta = (ClampMin = "0", Units = "Seconds"))
	float DefaultAirSupportApproachSeconds = 60.f;

	// Block TO (Ton): Auswahl, Stimmenbudget je Klasse, Hoerweiten, Gefechtslaerm-Bett (PLATZHALTER-Werte)
	UPROPERTY(Config, EditAnywhere, Category = "Sound")
	FMilSoundParams Sound;

	// Tonkatalog (Austauschpunkt); leer = still, die Auswahl laeuft trotzdem
	UPROPERTY(Config, EditAnywhere, Category = "Sound")
	TSoftObjectPtr<class UMilSoundCatalog> SoundCatalog;

	// Kapitel AN (Soldaten-Animation): Schwellen, Strecke je Schleife, Dauer der Einmalbewegungen
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Soldiers")
	FMilAnimParams Anim;

	// Bewegungskatalog (Austauschpunkt): Figur mit Skelett, Bewegungen, Einzelbilder; leer = statische Figuren wie bisher
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Soldiers")
	TSoftObjectPtr<class UMilAnimCatalog> AnimCatalog;

	// mittlere Stufe: bis zu diesem Abstand zeigen Instanzen in Bewegung Einzelbilder der Schleife (0 = aus)
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Soldiers", meta = (ClampMin = "0", Units = "Centimeters"))
	float AnimFrameDistance = 30000.f;

	// AN-M6: Figuren mit Skelett nur bis zu diesem Abstand und hoechstens so viele (dynamische Skelette kosten den
	// Render-Thread je Figur); weitere nahe Figuren zeigen die gebackenen Einzelbilder
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Soldiers", meta = (ClampMin = "0", Units = "Centimeters"))
	float AnimSkeletonDistance = 4000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Graphics|Soldiers", meta = (ClampMin = "0"))
	int32 MaxAnimSkeletons = 64;

	// Belastungstest: genau zwei Fraktionen (Seite West, Seite Ost)
	UPROPERTY(Config, EditAnywhere, Category = "Benchmark", meta = (Categories = "MilSim.Faction"))
	TArray<FGameplayTag> BenchmarkFactions;
};
