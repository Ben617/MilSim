#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/PrimaryAssetId.h"
#include "MilIds.h"
#include "MilUnitData.generated.h"

// Laufzeitzustand einer Einheit, aufgeteilt in kleine, flache Structs.
// Jedes Struct entspricht einem spaeteren Mass-Fragment (Phase 3, FMassFragment aus
// MassEntityElementTypes.h). Der Zustand liegt in Subsystem-Arrays, nicht im Actor.
// Regeln: keine UObject-/Actor-Zeiger, nur IDs, Tags und Werte.

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitIdentity
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilUnitId Id;

	// Verweis auf UMilUnitDefinition ueber die stabile Asset-ID (kein Objektzeiger)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FPrimaryAssetId DefinitionId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilOrgId OrgId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FGameplayTag Role;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitTransform
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float Yaw = 0.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitMovement
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FVector Velocity = FVector::ZeroVector;

	// Aktuell gewuenschte Geschwindigkeit in cm/s (abhaengig vom Befehl, z. B. Move/MoveFast)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float DesiredSpeed = 0.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitOrderState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilCommandId CurrentCommand;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Command"))
	FGameplayTag CommandType;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.UnitState"))
	FGameplayTag State;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FVector TargetLocation = FVector::ZeroVector;

	// Befohlene Blickrichtung am Ziel (Spieltest-Befund S4-4: "die Ausrichtung der Einheiten stimmt nicht").
	// Bis dahin drehte sich jeder nur in seine Laufrichtung - wer aus einem Bogen ankam, stand schief, und die
	// Vorschau zeigte etwas anderes als das Ergebnis. Gilt erst nach dem Eintreffen und nur, solange gesetzt.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float TargetYaw = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	bool bHasTargetYaw = false;
};

// Aktueller Bewegungspfad (Wegpunkte aus der Navigation). Phase 3: Pfade werden in einen
// gemeinsamen Puffer ausgelagert, das Fragment haelt dann nur noch Verweis/Index.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitPath
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	TArray<FVector> Waypoints;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 NextWaypoint = 0;

	// true = Umweg eines Formations-Folgers um ein Hindernis (kein Befehlspfad; Ende ist keine "Ankunft")
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	bool bFormationRoute = false;

	// Fernweg (2026-11-10): Index des ersten Wegpunkts, der noch nicht gegen das Navmesh geprueft ist.
	// INDEX_NONE = kein Grobweg (der Weg stammt schon vom Navmesh). Siehe MilRouteRefine.h.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 RefinedUpTo = INDEX_NONE;

	bool HasRemainingWaypoints() const { return Waypoints.IsValidIndex(NextWaypoint); }
	void Reset() { Waypoints.Reset(); NextWaypoint = 0; bFormationRoute = false; RefinedUpTo = INDEX_NONE; }
};

// Platz einer Einheit in der Formation ihres Verbandes (wird vom Formationssystem berechnet).
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitFormationSlot
{
	GENERATED_BODY()

	// Einheit, der gefolgt wird (ungueltig = folgt niemandem: Wurzelanker oder abgekoppelt)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilUnitId Anchor;

	// Sollversatz relativ zum Anker im Formationsrahmen (X vorne, Y rechts)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FVector2D Offset = FVector2D::ZeroVector;

	// true = Einheit hat einen Einzelbefehl und ist voruebergehend nicht in der Formation
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	bool bDetached = false;
};
