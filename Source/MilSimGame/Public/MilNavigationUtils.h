#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class UWorld;

class UNavigationQueryFilter;

namespace MilSim::Navigation
{
	// Synchrone Pfadsuche ohne UObject (P3-M6; statt UNavigationSystemV1::FindPathToLocationSynchronously, das je
	// Aufruf ein UNavigationPath anlegt). OutPoints ohne Startpunkt. CostLimit begrenzt die Suche (z. B. fuer kurze
	// Umwege), Standard unbegrenzt. false, wenn kein Navmesh oder kein Pfad.
	// FilterClass (UT-M10): Wegkosten je Marschart (Strasse suchen bzw. meiden); nullptr = Standardfilter
	MILSIMGAME_API bool FindPath(UWorld* World, const FVector& Start, const FVector& Goal, TArray<FVector>& OutPoints,
		double CostLimit = TNumericLimits<double>::Max(), TSubclassOf<class UNavigationQueryFilter> FilterClass = nullptr);

	// Wie FindPath, aber auf dem Navmesh des passenden Agenten (P5-M4: Fahrzeuge, Agent "Vehicle"); faellt auf den
	// Standard zurueck, wenn es keinen passenden gibt.
	// FilterClass (H2-M1): z. B. UMilNavFilter_Vehicle (Strassenvorzug); nullptr = Standardfilter
	MILSIMGAME_API bool FindPathForAgent(UWorld* World, const FVector& Start, const FVector& Goal, float AgentRadius, float AgentHeight,
		TArray<FVector>& OutPoints,
		TSubclassOf<UNavigationQueryFilter> FilterClass = nullptr);

	// Punkt auf das Navmesh des Agenten projizieren (false, wenn nicht moeglich)
	MILSIMGAME_API bool ProjectForAgent(UWorld* World, const FVector& Point, float AgentRadius, float AgentHeight, FVector& OutPoint,
		const FVector& Extent = FVector(500.f, 500.f, 500.f));
}
