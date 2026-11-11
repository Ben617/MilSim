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
	// Das Flag allein genuegt nicht (Befund 2026-11-10): Die Navmesh-Generatoren merken sich beim Anlegen, ob sie
	// nur aktive Kacheln bauen. Ohne die Weitergabe bauten sie trotz Rufern die **ganze Karte** - gemessen
	// 2 x 576 Kacheln zu 128 m, rund sechs Minuten, und um eine neu aufgestellte Gruppe lag 202 s lang kein Navmesh.
	void SetGenerateOnlyAroundInvokers(bool bEnabled);

	// Auf "nur um die Rufer" schalten und dabei Kachel- und Zellgroesse der Navmeshs setzen (0 = lassen).
	// Kleine Kacheln, damit die erste Kachel am Standort schnell da ist; grobe Zellen fuer den breiten Agenten
	// (Fahrzeuge), weil dessen Navmesh keine Tueren und Flure aufloesen muss.
	void ConfigureInvokerNavMesh(float TileSizeCm, float VehicleCellSizeCm, float VehicleAgentRadiusCm);
};
