#pragma once

#include "CoreMinimal.h"
#include "MilWorldDescription.h"

class UMilStructureDefinition;

// Kapitel KE (KE-M5): vorbereitete Stellungen als Szenario-Einstellung je Seite. Rein (keine Welt): aus dem
// Aufstellungsraum, der Stufe und einem Startwert entsteht dieselbe Anlage wie im Karteneditor (FMilWorldFortification),
// gebaut wird sie wie dort (UMilWorldSubsystem::PlaceFortifications).
//
// Anlage im System des Raums (X = Blickrichtung zum Feind, Y = Breite), vorn im Raum:
// - eine Grabenlinie quer zur Feindrichtung (leicht geknickt),
// - Kampfstaende 5 m vor dem Graben, gleichmaessig verteilt,
// - Unterstaende 25 m hinter dem Graben,
// - bei "stark" eine Drahtsperre 30 m vor dem Graben.
namespace MilSim::Prepared
{
	// Stufen: 0 keine, 1 leicht, 2 mittel, 3 stark
	struct FCounts
	{
		float TrenchLengthCm = 0.f;
		int32 FightPositions = 0;
		int32 Dugouts = 0;
		bool bObstacle = false;
	};
	MILSIMCORE_API FCounts CountsFor(int32 Level);

	struct FKit
	{
		UMilStructureDefinition* Trench = nullptr;
		UMilStructureDefinition* FightPosition = nullptr;
		UMilStructureDefinition* Dugout = nullptr;
		UMilStructureDefinition* Obstacle = nullptr;
	};

	// Center/HalfExtent/FacingYaw wie FMilDeploymentZone (HalfExtent.X = Tiefe, .Y = Breite). Haengt nur von den
	// Eingaben ab (gleiche Stufe und gleicher Startwert = gleiche Anlage). Fehlende Teile des Baukastens fallen weg.
	MILSIMCORE_API void Generate(const FVector2D& Center, const FVector2D& HalfExtent, float FacingYaw, int32 Level, int32 Seed, int32 Side,
		const FKit& Kit, TArray<FMilWorldFortification>& Out);
}
