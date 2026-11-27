#pragma once

#include "CoreMinimal.h"
#include "MilBattleContract.generated.h"

// Kapitel GS – Gefechtsschnittstelle (docs/CONCEPT_BATTLE_INTERFACE.md). Ein Gefecht wird auf genau einem Weg
// gestartet (FMilBattleRequest) und liefert auf genau einem Weg sein Ergebnis (FMilBattleResult). Beide reisen als
// versioniertes JSON zwischen Weltkarte und Gefecht. Feldnamen im JSON = Eigenschaftsnamen mit kleinem Anfang
// (FJsonObjectConverter), Aufzaehlungen als Namen. Neue Felder nur additiv; Bedeutungsaenderungen erhoehen die
// Schemaversion.
//
// Koordinaten: Die Gefechtskarte ist ein lokales Rechteck wie im Spiel - +X Norden, +Y Osten, Zentimeter, Ursprung
// in der Kartenmitte. Die Georeferenz bildet Breite/Laenge darauf ab (MilSim::BattleContract::GeoToLocal).

UENUM(BlueprintType)
enum class EMilBattleControl : uint8
{
	Player,		// ein Mensch fuehrt die Seite
	AI,			// die Gefechts-KI fuehrt die Seite
};

UENUM(BlueprintType)
enum class EMilBattleOrder : uint8
{
	None,		// ohne Auftrag (Sandbox)
	Defend,		// verteidigen im eigenen Raum
	Attack,		// angreifen auf den Raum des Gegners
};

UENUM(BlueprintType)
enum class EMilBattleEndReason : uint8
{
	None,		// noch nicht beendet
	Victory,	// Siegbedingung erfuellt (WinningSide)
	Withdrawal,	// eine Seite hat sich zurueckgezogen
	TimeLimit,	// Zeitlimit erreicht
	Aborted,	// vom Spieler abgebrochen - zaehlt wie Rueckzug der Spielerseite (Verluste bis dahin gelten)
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleGeoPoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double Latitude = 0.0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double Longitude = 0.0;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleMap
{
	GENERATED_BODY()

	// Fertige Gefechtskarte (UMilMapInfo, Asset-Name wie "DA_Map_Land" oder voller Pfad); leer = erzeugen
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString MapInfo;
	// Kartenpaket der Weltkarte (z. B. "/Game/MilSim/Maps/L_World_Brigade"); das Gefecht sucht die passende MapInfo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString MapAssetPath;
	// Erzeugte Karte (ohne MapInfo/MapAssetPath)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Seed = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float SizeMetersX = 3000.f;	// Nord-Sued
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float SizeMetersY = 3000.f;	// Ost-West
	// "Flat", "Hills", "Mountains"
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString Terrain = TEXT("Hills");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float SettlementsPerSqKm = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float ForestFraction = 0.25f;
	// Georeferenz: Breite/Laenge der Kartenmitte; bGeoReferenced = false heisst ohne Bezug (Menuegefecht)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") bool bGeoReferenced = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FMilBattleGeoPoint Center;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleEnvironment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float HourOfDay = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float Precipitation = 0.f;	// 0..1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float Fog = 0.f;			// 0..1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float WindDirectionYaw = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float WindSpeed = 1.f;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleSide
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName ActorId;		// Akteur der Weltkarte
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString Faction;	// Gameplay-Tag, z. B. "MilSim.Faction.Blue"
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString Nation;	// Gameplay-Tag, z. B. "MilSim.Nation.Germany"; leer = allgemein
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") EMilBattleControl Control = EMilBattleControl::AI;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") EMilBattleOrder Order = EMilBattleOrder::Defend;
	// Strategie des Gefechts (Asset-Pfad); leer = Vorgabe nach Auftrag
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString Strategy;
	// bekannte gegnerische Verbaende (Aufklaerungsstand der Weltkarte); unbekannt bleibt unbekannt
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FName> KnownEnemyFormationIds;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattlePersonnel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName CategoryId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Deployable = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Wounded = 0;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleSystem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName SystemId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Operational = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Damaged = 0;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleSupply
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName ResourceId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double Available = 0.0;
	// hoechster zulaessiger Verbrauch (Reservierung der Weltkarte); < 0 = ohne Grenze
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double MaximumConsumption = -1.0;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleFormation
{
	GENERATED_BODY()

	// Herkunft (Weltkarte); das Gefecht fuehrt sie am Verband mit und berichtet nur in diesen IDs
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName FormationId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName ParentFormationId;
	// Gliederung des Gefechts (Asset-Name, z. B. "DA_Org_DEU_PzKp"); Untergliederungen eines aufgestellten Verbands
	// stehen mit ParentFormationId darunter und werden nicht ein zweites Mal aufgestellt
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName TacticalTemplateId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Side = 0;			// Index in Sides
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FMilBattleGeoPoint Position;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") bool bMounted = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattlePersonnel> Personnel;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleSystem> Systems;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleSupply> Supply;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float Morale = 1.f;		// 0..1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float Experience = 0.f;	// 0..1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float Readiness = 1.f;	// 0..1
	// Kapitel G (Veteranen, additiv): Ausbildung des Verbands 0..1 (Handwerk bzw. Koerper); < 0 = Vorgabe der Gliederung
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float CraftTraining = -1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float PhysicalTraining = -1.f;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName ObjectiveId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FMilBattleGeoPoint Position;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 HeldBySide = -1;	// -1 = niemand
};

// Anfrage: alles, was ein Gefecht zum Start braucht
USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Schema = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName RequestId;
	// Weltkarte: Gefechtspaket, Gefecht und Vorgang (idempotente Rueckuebernahme); leer bei Menuegefechten
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName PackageId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString PackageHash;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName EngagementId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName OperationId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 SourceSessionRevision = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Seed = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FMilBattleMap Map;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FMilBattleEnvironment Environment;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleSide> Sides;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleFormation> Formations;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleObjective> Objectives;
	// Infrastrukturobjekte der Weltkarte im Gefechtsraum (Bruecken, Knoten); nur diese darf das Ergebnis beschaedigen
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FName> InfrastructureObjectIds;
	// 0 = ohne Zeitlimit (Ende durch Siegbedingung oder Rueckzug)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float TimeLimitMinutes = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") bool bPlacementPhase = true;
	// Pruefsumme ueber den Inhalt (ohne dieses Feld); leer = ungeprueft (Menue, Tests)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString ContentHash;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattlePersonnelLoss
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName CategoryId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Killed = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Wounded = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Missing = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Captured = 0;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleSystemLoss
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName SystemId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Destroyed = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Damaged = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Abandoned = 0;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleConsumption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName ResourceId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") double Consumed = 0.0;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleFormationResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName FormationId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattlePersonnelLoss> PersonnelLosses;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleSystemLoss> SystemLosses;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleConsumption> Consumption;
	// Aenderungen gegenueber der Anfrage (wie WK7-Bericht): Moral -1..1, Erfahrung 0..1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float MoraleDelta = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float ExperienceDelta = 0.f;
	// Eigene Bewegung in km quer zur Front: positiv = vorgerueckt, negativ = ausgewichen (WK7-Bericht: DisplacementKm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float DisplacementKm = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FMilBattleGeoPoint EndPosition;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") bool bWithdrew = false;
	// Kapitel G (Veteranen, additiv): Zuwachs der Ausbildung 0..1 wie ExperienceDelta
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float CraftDelta = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float PhysicalDelta = 0.f;
};

USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleInfrastructureEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName ObjectId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float DamageFraction = 0.f;	// 0..1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString Explanation;
};

// Ergebnis: dasselbe Format fuer gespielte, KI- und aggregierte Gefechte (WK7 §11)
USTRUCT(BlueprintType)
struct MILSIMCONTRACT_API FMilBattleResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 Schema = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName ResultId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName RequestId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName PackageId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString PackageHash;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName OperationId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") EMilBattleEndReason EndReason = EMilBattleEndReason::None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 WinningSide = -1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float PlayedMinutes = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleFormationResult> Formations;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleObjective> Objectives;
	// Raumgewinn in km entlang der Frontnormalen; positiv = Anfrage-Seite 0 hat Raum gewonnen (WK7: Seite A)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") float TerritorialShiftKm = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TArray<FMilBattleInfrastructureEffect> Infrastructure;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString Summary;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FString ContentHash;
};

namespace MilSim::BattleContract
{
	// Hoechste Schemaversion, die dieser Stand lesen und schreiben kann
	inline constexpr int32 SchemaVersion = 1;

	// JSON lesen/schreiben (FJsonObjectConverter). Lesen lehnt eine neuere Schemaversion ab; aeltere werden migriert.
	MILSIMCONTRACT_API bool ToJson(const FMilBattleRequest& Request, FString& OutJson);
	MILSIMCONTRACT_API bool FromJson(const FString& Json, FMilBattleRequest& OutRequest, FString* OutError = nullptr);
	MILSIMCONTRACT_API bool ToJson(const FMilBattleResult& Result, FString& OutJson);
	MILSIMCONTRACT_API bool FromJson(const FString& Json, FMilBattleResult& OutResult, FString* OutError = nullptr);

	// Pruefsumme (SHA-1 des JSON ohne ContentHash) - setzen bzw. pruefen
	MILSIMCONTRACT_API FString ComputeHash(const FMilBattleRequest& Request);
	MILSIMCONTRACT_API FString ComputeHash(const FMilBattleResult& Result);
	MILSIMCONTRACT_API void Seal(FMilBattleRequest& Request);
	MILSIMCONTRACT_API void Seal(FMilBattleResult& Result);

	// Inhaltliche Pruefung (Schema, IDs, zwei Seiten, Verbaende mit Seite und Gliederung, keine negativen Mengen,
	// Pruefsumme falls gesetzt). Liefert alle Befunde, nicht nur den ersten.
	MILSIMCONTRACT_API bool Validate(const FMilBattleRequest& Request, TArray<FString>& OutProblems);
	MILSIMCONTRACT_API bool Validate(const FMilBattleResult& Result, const FMilBattleRequest* Request, TArray<FString>& OutProblems);

	// Verbaende, die aufgestellt werden: ohne Eltern im selben Paket (Untergliederungen stecken in deren Gliederung)
	MILSIMCONTRACT_API void TopLevelFormations(const FMilBattleRequest& Request, TArray<int32>& OutIndices);

	// Georeferenz (Kartenmitte = Map.Center): Breite/Laenge <-> Karte (cm; +X Norden, +Y Osten). Gleichabstandige
	// Naeherung um die Mitte - fuer Gefechtsraeume bis einige zehn Kilometer genauer als 1 m je km.
	MILSIMCONTRACT_API FVector2D GeoToLocal(const FMilBattleGeoPoint& Center, const FMilBattleGeoPoint& Point);
	MILSIMCONTRACT_API FMilBattleGeoPoint LocalToGeo(const FMilBattleGeoPoint& Center, const FVector2D& LocalCm);
}
