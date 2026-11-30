#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilCommandTypes.h"
#include "MilIds.h"
#include "MilScenarioSetup.h"
#include "MilDebrisSubsystem.h"
#include "MilGroundMarksSubsystem.h"
#include "MilSeaSubsystem.h"
#include "MilSupply.h"
#include "MilVehicleStore.h"
#include "MilSaveGame.generated.h"

class UMilUnitSubsystem;
class UMilVehicleSubsystem;
class UMilOrganizationSubsystem;
class UMilScenarioSubsystem;
class UMilSimulationSubsystem;
class UMilWorldSubsystem;
class UMilWorldDescription;
class UMilEngineeringSubsystem;
class UMilLogisticsSubsystem;
class UMilSeaSubsystem;
class UMilOrderSubsystem;

// Speichern und Laden (Kapitel SL, SL-M1): Ein Spielstand haelt den Zustand der Simulation, nicht die Darstellung.
// Einheiten und Gliederung sind reflektierte Datentypen mit SaveGame-Feldern und werden als Archiv abgelegt; der
// Fahrzeugspeicher ist kein reflektierter Typ, seine Felder stehen einzeln in FMilSavedVehicle.
//
// Grundsaetze (docs/CONCEPT_SAVELOAD.md): dauerhafte IDs bleiben erhalten, nach dem Laden werden ID-Tabellen und
// ID-Allokatoren nachgezogen, und das Format nennt seine Version.

// Stand des Szenarios (SL-M2): was der Szenarioaufbau nach dem Aufbau fuehrt - Zeit, Siegstand, Anfangsstaerken,
// die obersten Verbaende je Seite und die Aufstellungsraeume. Die Aufstellung selbst (Karte, Kraefte, Optionen,
// Weltparameter) steht als JSON daneben, weil FMilScenarioSetup schon einen JSON-Weg hat.
USTRUCT()
struct FMilSavedScenario
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) bool bBuilt = false;
	UPROPERTY(SaveGame) float Elapsed = 0.f;
	UPROPERTY(SaveGame) bool bDecided = false;
	UPROPERTY(SaveGame) int32 Winner = INDEX_NONE;
	UPROPERTY(SaveGame) int32 InitialStrengthBlue = 0;
	UPROPERTY(SaveGame) int32 InitialStrengthRed = 0;
	UPROPERTY(SaveGame) TArray<FMilOrgId> OrgsBlue;
	UPROPERTY(SaveGame) TArray<FMilOrgId> OrgsRed;
	UPROPERTY(SaveGame) TArray<FMilDeploymentZone> Zones;
};

// --- SL-M3: Zustand der Subsysteme ---
// Die Subsysteme fuehren ihren Zustand in einfachen Strukturen ohne Reflexion (Actor-Zeiger, verschachtelte
// Hilfsstrukturen). Fuer den Spielstand gibt es deshalb je Art eine reflektierte Entsprechung; jedes Subsystem
// schreibt sie in CaptureState und baut daraus in RestoreState seinen Zustand samt Darstellung wieder auf.

// Kapitel GK: Grabenplatz eines Soldaten bzw. laufender Grabenkampf (Linie = gespeicherter Index der Grabenlinie)
USTRUCT()
struct FMilSavedTrenchPost
{
	GENERATED_BODY()
	UPROPERTY(SaveGame) FMilUnitId Unit;
	UPROPERTY(SaveGame) int32 Line = -1;
	UPROPERTY(SaveGame) float S = 0.f;
	UPROPERTY(SaveGame) uint8 Kind = 0;
	UPROPERTY(SaveGame) bool bCover = false;
	UPROPERTY(SaveGame) bool bRear = false;
	UPROPERTY(SaveGame) bool bArrived = false;
};

USTRUCT()
struct FMilSavedTrenchAssault
{
	GENERATED_BODY()
	UPROPERTY(SaveGame) int32 Line = -1;
	UPROPERTY(SaveGame) TArray<FMilUnitId> Attackers;
	UPROPERTY(SaveGame) FGameplayTag Faction;
	UPROPERTY(SaveGame) int32 Section = 0;
	UPROPERTY(SaveGame) int32 Dir = 0;
	UPROPERTY(SaveGame) bool bEntered = false;
	UPROPERTY(SaveGame) int32 Cleared = 0;
	UPROPERTY(SaveGame) FVector Entry = FVector::ZeroVector;
};

// Bauwerk und Feldbefestigung (Pioniere)
USTRUCT()
struct FMilSavedStructure
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FSoftObjectPath Definition;
	UPROPERTY(SaveGame) FVector Location = FVector::ZeroVector;
	UPROPERTY(SaveGame) float Yaw = 0.f;
	UPROPERTY(SaveGame) FGameplayTag Faction;
	UPROPERTY(SaveGame) float Health = 0.f;
	UPROPERTY(SaveGame) float BuildProgress = 1.f;
	UPROPERTY(SaveGame) bool bDestroyed = false;
	UPROPERTY(SaveGame) TArray<FVector> Breaches;
	UPROPERTY(SaveGame) uint8 DamageStage = 0;
	UPROPERTY(SaveGame) int32 StandingFloors = -1;
	UPROPERTY(SaveGame) uint8 TrenchVariant = 0;	// FW-M4: ueberbaut / Abzweig
	UPROPERTY(SaveGame) int32 Tunnel = -1;		// FW-M6: Tunnel des Abschnitts (Gruppe)
	UPROPERTY(SaveGame) int32 TrenchLine = -1;	// K7-4: Grabenlinie (Gruppe)
	UPROPERTY(SaveGame) TArray<FVector> TrenchLinePoints;	// K7-4: Zeichnung der Linie (nur beim ersten Stueck)
	UPROPERTY(SaveGame) TArray<FGameplayTag> TrenchSectionOwners;	// GK-M3: Besitzer je Abschnitt (nur beim ersten Stueck)
	UPROPERTY(SaveGame) TArray<uint8> TrenchSectionBlocked;
	UPROPERTY(SaveGame) uint8 AttachVariant = 0;	// K7-5: Einbau-Variante
	UPROPERTY(SaveGame) int32 CoveredBy = -1;		// K7-5: ueberbautes Grabenstueck: Bauwerk darueber
	UPROPERTY(SaveGame) float Fire = 0.f;
	// KA-M10: Brand und Rauch je Raum des Grundrisses (leer = brennt nicht bzw. Bauwerk ohne Grundriss)
	UPROPERTY(SaveGame) TArray<float> RoomFire;
	UPROPERTY(SaveGame) TArray<float> RoomSmoke;
};

// KG-M1: Liste der Bauwerke als eigener Typ, damit sie gepackt abgelegt werden kann wie der Kern (SL-M5). Auf einer
// erzeugten 20 x 40 km-Karte sind es ueber 160 000 Eintraege (fast nur Hecken), ungepackt 1,5 KB je Eintrag.
USTRUCT()
struct FMilSavedStructureList
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) TArray<FMilSavedStructure> Items;
};

// Geraeumte Gasse durch ein Minenfeld
USTRUCT()
struct FMilSavedLane
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FVector Start = FVector::ZeroVector;
	UPROPERTY(SaveGame) FVector End = FVector::ZeroVector;
	UPROPERTY(SaveGame) float HalfWidth = 250.f;
	UPROPERTY(SaveGame) float Progress = 0.f;
};

// Minenfeld (Panzer-, Schuetzen- und Seeminen)
USTRUCT()
struct FMilSavedMinefield
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FVector Location = FVector::ZeroVector;
	UPROPERTY(SaveGame) FVector2D HalfExtent = FVector2D(1000.f, 1000.f);
	UPROPERTY(SaveGame) float Yaw = 0.f;
	UPROPERTY(SaveGame) FGameplayTag Faction;
	UPROPERTY(SaveGame) float DensityPerMeter = 0.1f;
	UPROPERTY(SaveGame) int32 Mines = 0;
	UPROPERTY(SaveGame) float Damage = 800.f;
	UPROPERTY(SaveGame) float Penetration = 150.f;
	UPROPERTY(SaveGame) bool bAntiPersonnel = false;
	UPROPERTY(SaveGame) bool bNaval = false;
	UPROPERTY(SaveGame) float MinDraftCm = 0.f;
	UPROPERTY(SaveGame) int32 MinesTarget = 0;
	UPROPERTY(SaveGame) float FullDensityPerMeter = 0.1f;
	UPROPERTY(SaveGame) int32 RandomSeed = 0;
	// Wer das Feld kennt (TSet ist nicht reflektiert, deshalb als Liste)
	UPROPERTY(SaveGame) TArray<FGameplayTag> KnownBy;
	UPROPERTY(SaveGame) TArray<FMilSavedLane> Lanes;
};

// Sprengfalle
USTRUCT()
struct FMilSavedIED
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FVector Location = FVector::ZeroVector;
	UPROPERTY(SaveGame) FGameplayTag Faction;
	UPROPERTY(SaveGame) uint8 Trigger = 0;
	UPROPERTY(SaveGame) float TriggerRadius = 300.f;
	UPROPERTY(SaveGame) float BlastDamage = 400.f;
	UPROPERTY(SaveGame) float LethalRadius = 400.f;
	UPROPERTY(SaveGame) float FragRadius = 1500.f;
	UPROPERTY(SaveGame) float VehicleDamage = 1500.f;
	UPROPERTY(SaveGame) float VehiclePenetration = 200.f;
	UPROPERTY(SaveGame) TArray<FGameplayTag> KnownBy;
	UPROPERTY(SaveGame) bool bActive = true;
	UPROPERTY(SaveGame) FMilUnitId Placer;
};

// Versorgungsdepot
USTRUCT()
struct FMilSavedDepot
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FString Name;
	UPROPERTY(SaveGame) FGameplayTag Faction;
	UPROPERTY(SaveGame) FVector Location = FVector::ZeroVector;
	UPROPERTY(SaveGame) float Radius = 3000.f;
	UPROPERTY(SaveGame) float CapacityKg = 0.f;
	UPROPERTY(SaveGame) FMilInventory Stock;
};

// Laufender Auftrag (Kapitel D)
USTRUCT()
struct FMilSavedOrder
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FMilCommandId Id;
	UPROPERTY(SaveGame) FMilCommandId Parent;
	UPROPERTY(SaveGame) TArray<FMilCommandId> Children;
	UPROPERTY(SaveGame) bool bRequiredForParent = true;
	UPROPERTY(SaveGame) bool bIsChain = false;
	UPROPERTY(SaveGame) FGameplayTag Type;
	UPROPERTY(SaveGame) FGameplayTag IssuerFaction;
	UPROPERTY(SaveGame) FVector TargetLocation = FVector::ZeroVector;
	UPROPERTY(SaveGame) FMilUnitId TargetUnit;
	UPROPERTY(SaveGame) FMilOrderOptions Options;
	UPROPERTY(SaveGame) TArray<FMilUnitId> Units;
	UPROPERTY(SaveGame) TArray<FMilUnitId> RemainingUnits;
	UPROPERTY(SaveGame) TArray<FMilOrgId> Orgs;
	UPROPERTY(SaveGame) TArray<FMilUnitId> ArrivedUnits;
	UPROPERTY(SaveGame) uint8 Status = 0;
	UPROPERTY(SaveGame) FGameplayTag Result;
	UPROPERTY(SaveGame) float ElapsedSeconds = 0.f;
	UPROPERTY(SaveGame) int32 InitialRounds = 0;
	UPROPERTY(SaveGame) int32 Arrived = 0;
	UPROPERTY(SaveGame) int32 Superseded = 0;
	UPROPERTY(SaveGame) int32 Stopped = 0;
	UPROPERTY(SaveGame) int32 Lost = 0;
};

// Schiff mit Wassereinbruch, Besatzung und Minen an Bord (Kapitel B)
USTRUCT()
struct FMilSavedShip
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FMilVehicleId Id;
	UPROPERTY(SaveGame) FMilShipState State;
	// Restzeit der Schiffbruechigen (0 = keine im Wasser)
	UPROPERTY(SaveGame) float SurvivorTimer = 0.f;
};

// Ein Fahrzeug im Spielstand
USTRUCT()
struct FMilSavedVehicle
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FMilVehicleId Id;
	UPROPERTY(SaveGame) FSoftObjectPath Definition;
	UPROPERTY(SaveGame) FGameplayTag Faction;
	UPROPERTY(SaveGame) FMilOrgId Org;
	UPROPERTY(SaveGame) FVector Location = FVector::ZeroVector;
	UPROPERTY(SaveGame) float Yaw = 0.f;
	UPROPERTY(SaveGame) float Speed = 0.f;
	UPROPERTY(SaveGame) FVector TargetLocation = FVector::ZeroVector;
	UPROPERTY(SaveGame) TArray<FVector> Waypoints;
	UPROPERTY(SaveGame) int32 NextWaypoint = 0;
	UPROPERTY(SaveGame) int32 RefinedUpTo = INDEX_NONE;
	UPROPERTY(SaveGame) float Altitude = 0.f;
	UPROPERTY(SaveGame) bool bAirborne = false;
	UPROPERTY(SaveGame) float Fuel = 0.f;
	UPROPERTY(SaveGame) bool bEngineOn = false;
	UPROPERTY(SaveGame) bool bDestroyed = false;
	UPROPERTY(SaveGame) int32 RandomSeed = 0;
	UPROPERTY(SaveGame) FMilVehicleId Carrier;		// B-M3/B-M11: getragen von
	UPROPERTY(SaveGame) TArray<float> ZoneHealth;
	UPROPERTY(SaveGame) TArray<FMilUnitId> Seats;
	UPROPERTY(SaveGame) int32 Countermeasures = 0;
	UPROPERTY(SaveGame) int32 SmokeSalvosUsed = 0;
	// TA-Rest: Tarnarbeit (additiv, aeltere Staende laden mit 0 = ungetarnt)
	UPROPERTY(SaveGame) float CamoSeconds = 0.f;
	UPROPERTY(SaveGame) bool bCamouflaging = false;
	UPROPERTY(SaveGame) float Heat = 0.f;	// NA-M2
	UPROPERTY(SaveGame) bool bLightsOn = false;	// NA-M4
};

UCLASS()
class MILSIMGAME_API UMilSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	// Format des Spielstands (SL-M5). Beim Laden gilt:
	//  - ein neuerer Stand wird abgelehnt (er koennte Felder haben, die diese Fassung falsch deutet),
	//  - ein aelterer wird uebernommen. Das traegt, weil der Kern ueber SerializeTaggedProperties laeuft:
	//    Felder stehen mit Namen und Typ im Archiv, unbekannte werden uebersprungen, fehlende behalten ihren
	//    Standardwert. Braucht eine Aenderung mehr als das (ein umbenanntes oder umgedeutetes Feld), kommt sie
	//    in Migrate() dazu, und CurrentFormatVersion wird erhoeht.
	static constexpr int32 CurrentFormatVersion = 1;

	// Aelteren Stand auf das heutige Format heben; liefert false, wenn das nicht geht. Siehe Migrate() in der .cpp.
	bool Migrate();

	UPROPERTY(SaveGame) int32 FormatVersion = CurrentFormatVersion;
	UPROPERTY(SaveGame) FString DisplayName;
	UPROPERTY(SaveGame) FString MapPackage;
	UPROPERTY(SaveGame) FDateTime SavedAt;
	UPROPERTY(SaveGame) int32 UnitCount = 0;
	UPROPERTY(SaveGame) int32 VehicleCount = 0;

	// Archive der reflektierten Datentypen (FMilUnitStore, FMilOrganizationModel). Sie werden gepackt abgelegt:
	// Die Felder stehen mit Namen im Archiv - einmal je Element eines Arrays -, deshalb wiederholen sich dieselben
	// Zeichenketten tausendfach, und zlib drueckt den Stand um gut das Zehnfache (SL-M5). Das Flag bleibt, damit
	// ein ungepackt geschriebener Stand aus der Entwicklung weiter lesbar ist.
	UPROPERTY(SaveGame) bool bCorePacked = false;
	UPROPERTY(SaveGame) TArray<uint8> UnitStoreData;
	UPROPERTY(SaveGame) TArray<uint8> OrganizationData;

	UPROPERTY(SaveGame) TArray<FMilSavedVehicle> Vehicles;

	// --- SL-M2: Welt und Szenario ---

	// Aufstellung als JSON (Karte, Seiten und Kraefte, Optionen, Siegbedingung, Startwert und Parameter der Welt)
	UPROPERTY(SaveGame) FString ScenarioJson;

	UPROPERTY(SaveGame) FMilSavedScenario Scenario;

	// GS-M5: Gefecht aus einer Gefechtsanfrage - Anfrage und Verfolgung der Verbaende (leer bei Menuegefechten)
	UPROPERTY(SaveGame) FString BattleRequestJson;
	UPROPERTY(SaveGame) FString BattleTrackingJson;

	// ZG-M3/M4: Krater, Brandflecken und Fahrzeugspuren
	UPROPERTY(SaveGame) FMilSavedGroundMarks GroundMarks;

	// ZG-M9: liegende Truemmerstuecke eingestuerzter Haeuser und Bruecken (nur Bild; leer in aelteren Spielstaenden)
	UPROPERTY(SaveGame) FMilSavedDebris Debris;

	// Verstrichene Zeit und Takt: Der Schrittzaehler steuert die Staffelung des Simulations-LOD; ohne ihn liefe
	// die Staffelung nach dem Laden anders als vorher.
	UPROPERTY(SaveGame) int64 SimulatedSteps = 0;

	// Welt: Liegt die Weltbeschreibung als Asset vor, steht hier nur ihr Pfad. Eine zur Laufzeit erzeugte oder im
	// Karteneditor bearbeitete Beschreibung gehoert dagegen in den Spielstand - sie laesst sich aus dem Startwert
	// allein nicht zurueckholen, sobald jemand sie bearbeitet hat. Sie wird gepackt abgelegt (zlib).
	UPROPERTY(SaveGame) FString WorldAssetPath;
	UPROPERTY(SaveGame) bool bWorldEmbedded = false;
	UPROPERTY(SaveGame) TArray<uint8> WorldData;
	// Groesse der Weltbeschreibung vor dem Packen, nur zur Anzeige
	UPROPERTY(SaveGame) int32 WorldRawBytes = 0;

	// --- SL-M3: Subsysteme ---
	// Bauwerke: gepackt in StructureData (KG-M1, bStructuresPacked); Structures bleibt dann leer. Aeltere Staende
	// haben nur Structures und laden unveraendert. Lesen ueber UMilSaveSubsystem::GetSavedStructures.
	UPROPERTY(SaveGame) TArray<FMilSavedStructure> Structures;
	UPROPERTY(SaveGame) bool bStructuresPacked = false;
	UPROPERTY(SaveGame) TArray<uint8> StructureData;
	UPROPERTY(SaveGame) TArray<FMilSavedMinefield> Minefields;
	UPROPERTY(SaveGame) TArray<FMilSavedIED> IEDs;
	UPROPERTY(SaveGame) TArray<FMilSavedDepot> Depots;
	UPROPERTY(SaveGame) TArray<FMilSavedOrder> Orders;
	UPROPERTY(SaveGame) TArray<FMilSavedShip> Ships;
	// Kapitel GK: Grabenplaetze und laufende Grabenkaempfe (aeltere Staende: leer)
	UPROPERTY(SaveGame) TArray<FMilSavedTrenchPost> TrenchPosts;
	UPROPERTY(SaveGame) TArray<FMilSavedTrenchAssault> TrenchAssaults;
};

// Kopfdaten eines Spielstands fuer die Liste im Menue (SL-M4): ohne den ganzen Stand zu laden waere das nicht
// zu haben - deshalb wird er geladen und nur das Noetige herausgereicht.
struct FMilSaveSlotInfo
{
	FString SlotName;
	FString DisplayName;
	FString MapPackage;
	FDateTime SavedAt;
	int32 UnitCount = 0;
	int32 VehicleCount = 0;
	float Elapsed = 0.f;
	bool bAutoSave = false;
};

// Speichern und Laden zur Laufzeit (SL-M1)
UCLASS()
class MILSIMGAME_API UMilSaveSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// Spielstand aus dem laufenden Gefecht erzeugen bzw. in einen Platz schreiben
	UMilSaveGame* CreateSnapshot(const FString& DisplayName) const;
	bool SaveToSlot(const FString& SlotName, const FString& DisplayName = FString());

	// Spielstand anwenden bzw. aus einem Platz laden. Der Zustand der Simulation wird dabei ersetzt.
	// Die Karte muss dieselbe sein - ein Spielstand einer anderen Karte wird abgelehnt (der Kartenwechsel kommt
	// mit der Oberflaeche in SL-M4).
	bool ApplySnapshot(const UMilSaveGame& Save, FString* OutReason = nullptr);
	bool LoadFromSlot(const FString& SlotName, FString* OutReason = nullptr);

	// Speichern jederzeit, Stand am Taktende (Entscheidung des Benutzers 2026-10-26): Der Wunsch wird vorgemerkt
	// und vom Simulationssubsystem nach dem naechsten vollstaendigen Schritt ausgefuehrt, damit kein halb
	// ausgefuehrter Schritt im Spielstand landet. Ergebnis im Protokoll und ueber WasLastRequestSaved abfragbar.
	void RequestSave(const FString& SlotName, const FString& DisplayName = FString());
	bool HasPendingSave() const { return bPendingSave; }
	// Vom Simulationssubsystem am Ende eines Schritts aufgerufen; true, wenn dabei gespeichert wurde
	bool ProcessPendingSave();

	// Kartenpaket ohne das Praefix der Editor-Vorschau (UEDPIE_0_...), damit ein im Editor gezogener Stand auch
	// im fertigen Spiel zur Karte passt
	static FString NormalizeMapPackage(const FString& Package);
	// Bauwerke eines Spielstands, gepackt oder nicht (KG-M1)
	static void GetSavedStructures(const UMilSaveGame& Save, TArray<FMilSavedStructure>& Out);

	static bool SlotExists(const FString& SlotName);
	static bool DeleteSlot(const FString& SlotName);
	// Groesse der Datei eines Platzes in Byte (0 = keine); fuer Messung und Anzeige
	static int64 SlotFileSize(const FString& SlotName);

	// Alle Spielstaende, neueste zuerst (SL-M4). Autostaende tragen das Praefix AutoSavePrefix.
	static TArray<FMilSaveSlotInfo> ListSlots();
	// Platzname fuer einen vom Spieler benannten Stand (Zeitstempel, damit nichts versehentlich ueberschrieben wird)
	static FString MakeSlotName(const FString& DisplayName);

	// Autospeichern vor dem Beenden (Entscheidung des Benutzers 2026-10-26: kein Zeittakt). Wird vor der Rueckkehr
	// ins Menue, vor dem Neustart und vor dem Beenden gezogen und liegt auf einem eigenen Platz.
	bool SaveAutoSave();
	static constexpr const TCHAR* AutoSavePrefix = TEXT("Auto_");
	static constexpr const TCHAR* AutoSaveSlot = TEXT("Auto_Letztes");

private:
	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;

	// Welt, die aus einem Spielstand entstanden ist (haelt sie am Leben, solange die Karte laeuft)
	UPROPERTY(Transient) TObjectPtr<UMilWorldDescription> LoadedWorld;

	bool bPendingSave = false;
	FString PendingSlot;
	FString PendingDisplayName;
};
