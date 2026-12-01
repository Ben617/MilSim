#pragma once

#include "CoreMinimal.h"
#include "NavAreas/NavArea.h"
#include "NavAreas/NavArea_Null.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "MilNavAreas.generated.h"

// Navmesh-Flaechen fuer Sperren (Kapitel Pioniere, ENG-M4). Agenten laut DefaultEngine.ini: 0 = Infantry, 1 = Vehicle.

// Nur fuer Fahrzeuge gesperrt (Panzersperre, Barrikade); auf dem Infanterie-Navmesh wird die Flaeche verworfen
UCLASS(Config = Engine)
class MILSIMGAME_API UMilNavArea_VehicleBlocked : public UNavArea_Null
{
	GENERATED_BODY()

public:
	UMilNavArea_VehicleBlocked(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};

// Strasse (H2-M1): Grundkosten 1; Fahrzeuge zahlen abseits der Strassen mehr (UMilNavFilter_Vehicle)
UCLASS(Config = Engine)
class MILSIMGAME_API UMilNavArea_Road : public UNavArea
{
	GENERATED_BODY()

public:
	UMilNavArea_Road(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};

// Wegfindung der Landfahrzeuge (H2-M1): Gelaende (Standardflaeche) kostet VehicleOffRoadCost, Strassen 1 -> Kolonnen bleiben auf der Strasse
UCLASS()
class MILSIMGAME_API UMilNavFilter_Vehicle : public UNavigationQueryFilter
{
	GENERATED_BODY()

public:
	UMilNavFilter_Vehicle(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	// Heuristik der A*-Suche Richtung Gelaendekosten anheben: sonst unterschaetzt sie die Restkosten um VehicleOffRoadCost, durchsucht ein
	// Vielfaches an Knoten und bricht am Knotenlimit mit einem Teilweg ab (Strassen bleiben ueber die Wegkosten bevorzugt)
	virtual void InitializeFilter(const ANavigationData& NavData, const UObject* Querier, FNavigationQueryFilter& Filter) const override;
	static constexpr float VehicleOffRoadCost = 3.f;
	static constexpr float VehicleHeuristicScale = 2.f; // zwischen 1 (genau, viele Knoten) und VehicleOffRoadCost (schnell, ohne Strassenvorzug)
};

// Marscharten der Infanterie (UT-M10): Der Strassenmarsch nimmt Umwege ueber die Strasse in Kauf, der
// verdeckte Marsch meidet sie - eine Strasse wird beobachtet. Die Zahlen entsprechen
// MilSim::March::RoadCostFactor, hier als Wegkosten des Navmesh.
UCLASS()
class MILSIMGAME_API UMilNavFilter_MarchRoad : public UNavigationQueryFilter
{
	GENERATED_BODY()

public:
	UMilNavFilter_MarchRoad(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	// Wie beim Fahrzeugfilter die Heuristik anheben, sonst durchsucht die Suche ein Vielfaches an Knoten
	virtual void InitializeFilter(const ANavigationData& NavData, const UObject* Querier, FNavigationQueryFilter& Filter) const override;
	static constexpr float OffRoadCost = 2.f;
};

UCLASS()
class MILSIMGAME_API UMilNavFilter_MarchCovered : public UNavigationQueryFilter
{
	GENERATED_BODY()

public:
	UMilNavFilter_MarchCovered(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	static constexpr float RoadCost = 1.6f;	// MilSim::March::RoadCostFactor(Covered)
};

// Graben (S-M7): gedeckter Weg; Kosten wie offenes Gelaende, die Wegsuche bevorzugt ihn ueber den Filter.
UCLASS(Config = Engine)
class MILSIMGAME_API UMilNavArea_Trench : public UNavArea
{
	GENERATED_BODY()

public:
	UMilNavArea_Trench(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};

// N-1 Brueckendeck (2026-12-01): Flaeche auf dem Deck jeder Bruecke, damit die Wegsuche schwere Fahrzeuge um eine
// Bruecke herumfuehren kann, die sie nicht traegt (Filter ..._NoBridge). Kosten wie die Strasse, dazu 1 cm
// Eintrittskosten: Die Engine legt ueberlappende Flaechen nach Kosten und Eintrittskosten aufsteigend an, die zuletzt
// angelegte gewinnt - so liegt das Deck ueber der Strasse, die darueber fuehrt. In allen Filtern wie die Strasse.
UCLASS(Config = Engine)
class MILSIMGAME_API UMilNavArea_Bridge : public UNavArea
{
	GENERATED_BODY()

public:
	UMilNavArea_Bridge(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};

// Fahrzeugfilter ohne Brueckendecks (Strassenvorzug wie UMilNavFilter_Vehicle)
UCLASS()
class MILSIMGAME_API UMilNavFilter_VehicleNoBridge : public UMilNavFilter_Vehicle
{
	GENERATED_BODY()

public:
	UMilNavFilter_VehicleNoBridge(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};

// Ohne Strassen auf der Karte: nur die Brueckendecks ausschliessen
UCLASS()
class MILSIMGAME_API UMilNavFilter_NoBridge : public UNavigationQueryFilter
{
	GENERATED_BODY()

public:
	UMilNavFilter_NoBridge(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};

// Stacheldraht: fuer alle passierbar, aber teuer (Wegfindung meidet ihn)
UCLASS(Config = Engine)
class MILSIMGAME_API UMilNavArea_Wire : public UNavArea
{
	GENERATED_BODY()

public:
	UMilNavArea_Wire(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
