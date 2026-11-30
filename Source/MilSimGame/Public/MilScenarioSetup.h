#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilStrategy.h"
#include "MilWorldGenerator.h"
#include "MilScenarioSetup.generated.h"

class UMilOrgTemplate;
class UWorld;
struct FMilOrganizationModel;

// Seegang (Kapitel B, B-M1; Entscheidung CONCEPT_SEA.md Paragraph 9 Nr. 2): drei Stufen je Szenario.
// Wirkung: Geschwindigkeit der Wasserfahrzeuge, spaeter Streuung der Bordwaffen (B-M4) und Anlanden (B-M3).
// Kleine Boote trifft es staerker als grosse Schiffe.
UENUM(BlueprintType)
enum class EMilSeaState : uint8
{
	Calm,		// ruhig
	Moderate,	// mittel
	Rough		// rau
};

// Gefechtsaufstellung (Kapitel F1, docs/CONCEPT_MENU.md): Szenariobeschreibung als Daten - Karte, zwei Seiten mit Kraeften und KI-Auftrag,
// Optionen, Siegbedingung. Wird vom Menue erzeugt, als JSON gespeichert (Saved/MilSim/Setups) und beim Laden der Karte vom
// UMilScenarioSubsystem aufgebaut. Spaeter auch vom Szenario-Editor bzw. der Weltgenerierung (Kapitel W) erzeugt.

// Aufstellungsraum einer Karte (Rechteck, Blickrichtung = Front)
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilDeploymentZone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FString Name;

	// 0 = Seite Blau (Spieler), 1 = Seite Rot
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", ClampMax = "1"))
	int32 Side = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FVector2D Center = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FVector2D HalfExtent = FVector2D(10000.f, 10000.f);

	// Blickrichtung der Front (Grad wie Yaw); Raum: X = Tiefe (vorn = Front), Y = Breite
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	float FacingYaw = 0.f;
};

// Spielbare Karte fuer das Menue (je Karte ein Data Asset)
UCLASS(BlueprintType)
class MILSIMGAME_API UMilMapInfo : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Paket der Karte, z. B. /Game/MilSim/Maps/L_Land_Test
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	FString MapPackage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map", meta = (MultiLine = "true"))
	FText Description;

	// Groesse in Metern (Anzeige)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	FVector2D SizeMeters = FVector2D(1000.f, 1000.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	TArray<FMilDeploymentZone> Zones;

	// Spawner der Karte beim Aufbau aus einer Aufstellung auslassen (Standard: ja - die Aufstellung bestimmt die Kraefte)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	bool bSuppressMapSpawners = true;

	const FMilDeploymentZone* FindZone(int32 Side) const { return Zones.FindByPredicate([Side](const FMilDeploymentZone& Z) { return Z.Side == Side; }); }
};

// KI-Auftrag einer Seite
UENUM(BlueprintType)
enum class EMilScenarioAIOrder : uint8
{
	None,		// keine KI (Spieler bzw. ruhend)
	Defend,		// verteidigen im eigenen Raum
	Attack,		// angreifen auf den Raum des Gegners
};

// Siegbedingung (F1-M5)
UENUM(BlueprintType)
enum class EMilVictoryCondition : uint8
{
	None,			// reines Sandbox-Gefecht
	Annihilate,		// Gegner zerschlagen: Seite unter VictoryStrengthFraction ihrer Anfangsstaerke
	TimeLimit,		// Zeitlimit: danach gewinnt, wer weniger Verluste (Anteil) hat
};

// Kraefteeintrag: Katalogeintrag (Template) bzw. eigene Gliederung aus dem Baukasten (CustomForce), Anzahl, aufgesessen
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilScenarioForce
{
	GENERATED_BODY()

	// Pfad des Templates, z. B. /Game/MilSim/Data/Organizations/DA_Org_PzBtl.DA_Org_PzBtl
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FString Template;

	// Name einer eigenen Gliederung (Baukasten, F1-M4); gesetzt = Vorrang vor Template
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FString CustomForce;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "1"))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	bool bMounted = true;

	// Aufstellungsformation (F1-M6); leer = Standard der Ebene (MilSim::Scenario::DeploymentFormation)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (Categories = "MilSim.Formation"))
	FGameplayTag Formation;

	// Kapitel GS: Herkunft auf der Weltkarte (FormationId der Gefechtsanfrage) - landet als OriginId am Verband;
	// nur mit Count = 1 sinnvoll
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FName OriginId;

	// Kapitel AU im Menue (2026-11-26): Ausbildungsstufen fuer alle Soldaten dieser Kraft (Index in
	// UMilTrainingDefinition::CraftLevels bzw. PhysicalLevels); -1 = Vorgabe der Einheitendefinition
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "-1"))
	int32 CraftLevel = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "-1"))
	int32 PhysicalLevel = -1;
};

// Kapitel KE (KE-M5): vorbereitete Stellungen im eigenen Aufstellungsraum (MilSim::Prepared::Generate)
UENUM(BlueprintType)
enum class EMilPreparedPositions : uint8
{
	None,
	Light,		// Graben 40 m, 2 Kampfstaende
	Medium,		// Graben 70 m, 4 Kampfstaende, 1 Unterstand
	Strong,		// Graben 100 m, 6 Kampfstaende, 2 Unterstaende, Drahtsperre davor
};

USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilScenarioSide
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	EMilScenarioAIOrder AIOrder = EMilScenarioAIOrder::None;

	// Nation dieser Seite (Block E Realdaten, E-M6): bestimmt nur die Auswahl im Kraeftekatalog (ihre realen
	// Gliederungen zuerst); leer = generisch wie bisher. Die Gliederungen selbst tragen ihre Typen.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (Categories = "MilSim.Nation"))
	FGameplayTag Nation;

	// Strategie dieser Seite (Kapitel ST, ST-M3): Pfad eines UMilStrategyDefinition. Leer = die KI waehlt
	// nach ihrer Lage (gewichtet, reproduzierbar aus dem Startwert der Aufstellung).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FString Strategy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	TArray<FMilScenarioForce> Forces;

	// KE-M5: vorbereitete Stellungen beim Aufbau, fertig gebaut
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	EMilPreparedPositions PreparedPositions = EMilPreparedPositions::None;

	// KE-M6: Bau-Punkte fuer Befestigungen in der Aufstellungsphase (1 Punkt = eine Soldatenminute Bauarbeit,
	// UMilScenarioSubsystem::FortCost); in der Kraefteauswahl aus den Punkten der Seite gekauft
	// (UMilSimSettings::FortificationPointsPerForcePoint). Die KI-Seite baut damit nach dem Muster der vorbereiteten
	// Stellungen.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0"))
	int32 FortificationPoints = 0;
};

USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilScenarioOptions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	bool bCommandDelay = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	bool bWounding = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	bool bAntiPersonnelMines = false;

	// Seegang (B-M1): wirkt auf Wasserfahrzeuge
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	EMilSeaState SeaState = EMilSeaState::Calm;

	// Tageszeit und Wetter (UT-M5): Sie wirken auf die Erkennungsreichweite aller Beobachter. Nachts und im
	// Nebel sieht man weniger weit - das aendert, wie nah man herankommt, bevor man bemerkt wird.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", ClampMax = "24"))
	float HourOfDay = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", ClampMax = "1"))
	float Precipitation = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", ClampMax = "1"))
	float Fog = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	float WindDirectionYaw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	float WindSpeed = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	EMilVictoryCondition Victory = EMilVictoryCondition::Annihilate;

	// Zeitlimit in Minuten (Siegbedingung TimeLimit)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "1"))
	float TimeLimitMinutes = 30.f;

	// Gegner zerschlagen: unter diesem Anteil der Anfangsstaerke (kampffaehige Soldaten)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", ClampMax = "1"))
	float VictoryStrengthFraction = 0.2f;

	// Platzierungsphase vor dem Start (F1-M6): Simulation haelt an, der Spieler versetzt seine Verbaende im eigenen Raum
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	bool bPlacementPhase = true;
};

// Weltgenerierung im Menue (W-M8): die wenigen Werte, die der Spieler waehlt. Inhalte (Ortschaftsbausteine,
// Bruecke, Furt, Hecke) kommen aus den Projekteinstellungen, nicht aus der Aufstellung.
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilWorldGenSetup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "500"))
	float SizeMetersX = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "500"))
	float SizeMetersY = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	EMilTerrainKind TerrainKind = EMilTerrainKind::Hills;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", ClampMax = "2"))
	float SettlementsPerSqKm = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", ClampMax = "1"))
	float ForestFraction = 0.25f;

	// Kueste (B-M1): Anteil der Karte, der Meer wird (0 = Binnenland). Das Meer liegt im Westen, dazwischen Strand.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", ClampMax = "0.8"))
	float SeaFraction = 0.f;
};

USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilScenarioSetup
{
	GENERATED_BODY()

	// Pfad des UMilMapInfo, z. B. /Game/MilSim/Data/Maps/DA_Map_Land.DA_Map_Land
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FString MapInfo;

	// Karte zur Laufzeit erzeugen (W-M8): leere Grundkarte, Welt aus Startwert und Parametern; MapInfo zeigt dann
	// auf die Grundkarte (Projekteinstellung GeneratedMapInfo), die Aufstellungsraeume kommen aus dem Generator.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	bool bGenerateWorld = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FMilWorldGenSetup World;

	// genau zwei Seiten: 0 = Spieler (Blau), 1 = Gegner (Rot, KI)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	TArray<FMilScenarioSide> Sides;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FMilScenarioOptions Options;

	bool IsValid() const { return !MapInfo.IsEmpty() && Sides.Num() == 2; }
	// Standardaufstellung: Blau Spieler, Rot KI greift an, keine Kraefte
	static FMilScenarioSetup MakeDefault(const FString& MapInfoPath);
};

// Eigene Gliederung (Baukasten, F1-M4): Name, Kurzname, Gattung, Ebene, Unterverbaende aus dem Katalog mit Anzahl und Rolle
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilCustomForceChild
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FString Template;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "1"))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (Categories = "MilSim.OrgRole"))
	FGameplayTag Role;
};

USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilCustomForce
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	FString ShortName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (Categories = "MilSim.Branch"))
	FGameplayTag Branch;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (Categories = "MilSim.Echelon"))
	FGameplayTag Echelon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	TArray<FMilCustomForceChild> Children;
};

// Staerke eines Verbandes (Vorschau im Menue): Soldaten, Fahrzeuge je Rolle, Punktwert
struct MILSIMGAME_API FMilForceStrength
{
	int32 Soldiers = 0;
	int32 Vehicles = 0;
	TMap<FGameplayTag, int32> VehiclesByRole;
	float Points = 0.f;
};

namespace MilSim::Scenario
{
	// Generatorparameter aus den Menueeinstellungen und den Projekteinstellungen (W-M8)
	MILSIMGAME_API FMilWorldGenParams MakeGenParams(const FMilWorldGenSetup& Setup);

	// Kapitel KG (KG-M5): Grenzen der erzeugten Karte im Menue und aus der Gefechtsschnittstelle. Je Seite 1 bis 40 km,
	// Flaeche hoechstens 20 x 40 km = 800 km2 (Zielgroesse, CONCEPT_MAPSIZE §6).
	inline constexpr float MinWorldSideMeters = 1000.f;
	inline constexpr float MaxWorldSideMeters = 40000.f;
	inline constexpr float MaxWorldAreaSqKm = 800.f;
	// Seiten in die Grenzen bringen; ist die Flaeche zu gross, wird die Seite gekuerzt, die nicht eben eingestellt
	// wurde (bKeepX = X bleibt). Liefert true, wenn sich etwas geaendert hat.
	MILSIMGAME_API bool ClampWorldArea(FMilWorldGenSetup& Setup, bool bKeepX);
	// Erwartung fuer die Anzeige im Menue (KG-M5, §6.4), geschaetzt aus der Messung KG-M1
	struct FWorldEstimate
	{
		float AreaSqKm = 0.f;
		int32 Settlements = 0;
		int32 Buildings = 0;
		float BuildSeconds = 0.f;
	};
	MILSIMGAME_API FWorldEstimate EstimateWorld(const FMilWorldGenSetup& Setup);
	// Kennwerte der Schaetzung (Messung MilSimPerf.MapSize; nach Aenderungen am Aufbau nachfuehren)
	inline constexpr float BuildSecondsPerSqKm = 0.092f;
	inline constexpr float BuildSecondsPerBuilding = 0.0038f;

	// Rolle einer Seite fuer die Strategiewahl (Kapitel ST, ST-M3): Angreifer ist, wer den Auftrag Angriff
	// hat - und der Spieler ohne KI-Auftrag, wenn die Gegenseite verteidigt. Eine Stelle fuer Menue und
	// Strategie-Subsystem, damit sie nicht auseinanderlaufen.
	MILSIMGAME_API EMilStrategyRole StrategyRole(const FMilScenarioSetup& Setup, int32 Side);

	// Ausbildungsstufe einer Kraft im Menue (Kapitel AU): naechste Wahl im Umlauf Vorgabe -> 0 .. NumLevels-1 -> Vorgabe
	MILSIMGAME_API int32 NextTrainingLevel(int32 Level, int32 NumLevels);
	// Beschriftung der Schaltflaeche, z. B. "Hw: Vorgabe" oder "Hw: Elite"; bCraft = Handwerk, sonst Koerper
	MILSIMGAME_API FString TrainingLabel(int32 Level, bool bCraft);
	// Anzahl der Stufen der Ausbildungsdefinition aus den Projekteinstellungen (0 = keine Definition)
	MILSIMGAME_API int32 NumTrainingLevels(bool bCraft);

	// JSON (FJsonObjectConverter): Aufstellung bzw. eigene Gliederung speichern/laden
	MILSIMGAME_API bool ToJson(const FMilScenarioSetup& Setup, FString& OutJson);
	MILSIMGAME_API bool FromJson(const FString& Json, FMilScenarioSetup& OutSetup);
	MILSIMGAME_API bool SaveSetup(const FMilScenarioSetup& Setup, const FString& Name);
	MILSIMGAME_API bool LoadSetup(const FString& Name, FMilScenarioSetup& OutSetup);
	MILSIMGAME_API TArray<FString> ListSetups();
	MILSIMGAME_API FString SetupDirectory();

	MILSIMGAME_API bool SaveCustomForce(const FMilCustomForce& Force);
	MILSIMGAME_API bool LoadCustomForce(const FString& Name, FMilCustomForce& OutForce);
	MILSIMGAME_API TArray<FString> ListCustomForces();
	MILSIMGAME_API FString CustomForceDirectory();

	// Staerke eines Templates (rekursiv): Soldaten, Fahrzeuge je Rolle, Punkte (Soldat 1, Fahrzeug 5 + Gewicht in t)
	MILSIMGAME_API FMilForceStrength ComputeStrength(const UMilOrgTemplate& Template);
	// Reihenfolge beim Aufstellen (F1-M6, klein = weiter vorn): Kampftruppen, Pioniere, Steilfeuer/Flugabwehr, Fuehrung, Versorgung
	MILSIMGAME_API int32 DeploymentOrder(const UMilOrgTemplate& Template);
	// Standardformation beim Aufstellen je Ebene (F1-M6): Trupp und Gruppe Keil, ab dem Zug Unterverbaende nebeneinander
	MILSIMGAME_API FGameplayTag DeploymentFormation(const FGameplayTag& Echelon);

	// Aufstellungsformation fuer den ganzen Teilbaum setzen: jede Ebene mit Unterverbaenden stellt diese
	// nebeneinander auf, damit kein Verband (z. B. ein Zug) ueber die Front verteilt wird.
	MILSIMGAME_API void ApplyDeploymentFormations(FMilOrganizationModel& Model, FMilOrgId Org);
	// Platzbedarf eines Verbandes (Tiefe X, Breite Y in cm): etwa 25 m^2 je Soldat, 200 m^2 je Fahrzeug, mindestens 20 m
	MILSIMGAME_API FVector2D Footprint(const FMilForceStrength& Strength);
	// Platzbedarf eines Verbandes aus seiner Gliederung: Unterverbaende nebeneinander (Breite summiert sich),
	// eigene Einheiten dahinter; genauer als die reine Flaechenschaetzung, seit kein Verband mehr aufgeloest wird.
	MILSIMGAME_API FVector2D Footprint(const UMilOrgTemplate& Template);
	// Zusammenhaengend aufstellen (F1-M1): Verbaende nebeneinander quer zur Front, Reihe fuer Reihe nach hinten, verankert am hinteren
	// Rand des Raums (Abstand zum Gegner); liefert je Verband die Mitte (Welt, Z = 0). Verbaende, die nicht mehr in den Raum passen,
	// werden hinter dem Raum weiter gereiht. RowGroups (F1-M6, optional): bei Wechsel des Wertes beginnt eine neue Reihe
	// (Kampftruppen vorn, Fuehrung und Versorgung dahinter).
	MILSIMGAME_API void LayoutContiguous(const FMilDeploymentZone& Zone, TConstArrayView<FVector2D> Footprints, TArray<FVector>& OutCenters,
		TConstArrayView<int32> RowGroups = {});
	// Liegeplatz eines Wasserfahrzeugs beim Aufstellen (ND-M6): naechster Punkt, an dem die Mitte und vier Punkte im
	// Abstand Clearance (halbe Schiffslaenge) mindestens den Tiefgang Wasser haben; gesucht in Ringen alle 10 m, ab
	// 200 m Abstand im Raster von 5 % des Radius, bis MaxRadius. DepthAt liefert die Wassertiefe in cm (0 = Land). false = kein Platz, OutLocation unveraendert.
	MILSIMGAME_API bool FindShipBerth(TFunctionRef<float(const FVector&)> DepthAt, const FVector& From, float DraftCm, float ClearanceCm,
		float MaxRadiusCm, FVector& OutLocation);
	// Template einer Aufstellung bzw. eigenen Gliederung (eigene: transientes Template unter Outer, F1-M4); nullptr = fehlt
	MILSIMGAME_API const UMilOrgTemplate* ResolveTemplate(const FMilScenarioForce& Force, UObject* Outer, FString* OutError = nullptr);
	MILSIMGAME_API UMilOrgTemplate* BuildCustomTemplate(const FMilCustomForce& Force, UObject* Outer, FString* OutError = nullptr);
	// Pruefung einer eigenen Gliederung gegen die Ebenenregeln (Unterebenen erlaubt), Name/Kurzname, mindestens ein Unterverband
	MILSIMGAME_API bool ValidateCustomForce(const FMilCustomForce& Force, FString* OutError = nullptr);
}
