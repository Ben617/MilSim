#pragma once

#include "CoreMinimal.h"
#include "NavigationSystem.h"
#include "MilNavigationSystem.generated.h"

// Navigationssystem des Projekts (Kapitel W, W-M3). Es verhaelt sich wie UNavigationSystemV1; nur auf grossen Karten
// schaltet der Weltbauer zur Laufzeit auf "Navmesh nur um Navigations-Rufer" um (das Flag ist in der Engine geschuetzt
// und sonst nur ueber die Konfiguration erreichbar - hier soll es je Karte gelten, nicht fuer das ganze Projekt).
UCLASS()
class MILSIMGAME_API UMilNavigationSystem : public UNavigationSystemV1
{
	GENERATED_BODY()

public:
	void SetGenerateOnlyAroundInvokers(bool bEnabled) { bGenerateNavigationOnlyAroundNavigationInvokers = bEnabled; }
};
