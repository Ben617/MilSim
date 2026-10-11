#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace MilSim::Navigation
{
	// Synchrone Pfadsuche ohne UObject (P3-M6; statt UNavigationSystemV1::FindPathToLocationSynchronously, das je
	// Aufruf ein UNavigationPath anlegt). OutPoints ohne Startpunkt. CostLimit begrenzt die Suche (z. B. fuer kurze
	// Umwege), Standard unbegrenzt. false, wenn kein Navmesh oder kein Pfad.
	MILSIMGAME_API bool FindPath(UWorld* World, const FVector& Start, const FVector& Goal, TArray<FVector>& OutPoints,
		double CostLimit = TNumericLimits<double>::Max());
}
