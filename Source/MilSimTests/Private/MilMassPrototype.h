#pragma once

#include "CoreMinimal.h"
#include "MassEntityElementTypes.h"
#include "MassEntityQuery.h"
#include "MassProcessor.h"
#include "MilUnitData.h"
#include "MilMassPrototype.generated.h"

// Prototyp P3-M2: unsere Core-Fragmente als Mass-Fragmente. Huelle mit dem Core-Struct als einzigem Member -> gleiches
// Speicherlayout (leere Basis FMassFragment), damit der unveraenderte Core-Kern (Movement::Step) direkt auf den
// Chunk-Arrays laufen kann. Nur im Testmodul (Entscheidung Mass A/B/C siehe docs/PERFORMANCE.md).

USTRUCT()
struct FMilMassTransformFragment : public FMassFragment
{
	GENERATED_BODY()
	UPROPERTY() FMilUnitTransform Value;
};

USTRUCT()
struct FMilMassMovementFragment : public FMassFragment
{
	GENERATED_BODY()
	UPROPERTY() FMilUnitMovement Value;
};

USTRUCT()
struct FMilMassOrderStateFragment : public FMassFragment
{
	GENERATED_BODY()
	UPROPERTY() FMilUnitOrderState Value;
};

// Enthaelt ein TArray (Wegpunkte) -> nicht trivial kopierbar; Mass verlangt das ausdrueckliche Opt-out (siehe unten).
// Im Produktivcode wuerden Pfade in einen gemeinsamen Puffer wandern (ARCHITECTURE "Weg zu Mass Entity").
USTRUCT()
struct FMilMassPathFragment : public FMassFragment
{
	GENERATED_BODY()
	UPROPERTY() FMilUnitPath Value;
};

template<>
struct TMassFragmentTraits<FMilMassPathFragment> final
{
	enum { AuthorAcceptsItsNotTriviallyCopyable = true };
};

static_assert(sizeof(FMilMassTransformFragment) == sizeof(FMilUnitTransform), "Layout der Huelle muss dem Core-Fragment entsprechen");
static_assert(sizeof(FMilMassMovementFragment) == sizeof(FMilUnitMovement), "Layout der Huelle muss dem Core-Fragment entsprechen");
static_assert(sizeof(FMilMassOrderStateFragment) == sizeof(FMilUnitOrderState), "Layout der Huelle muss dem Core-Fragment entsprechen");
static_assert(sizeof(FMilMassPathFragment) == sizeof(FMilUnitPath), "Layout der Huelle muss dem Core-Fragment entsprechen");

// Bewegungsprozessor: ruft MilSim::Movement::Step je Chunk auf. Nicht automatisch registriert (eigener Takt).
UCLASS()
class UMilMassMovementPrototypeProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UMilMassMovementPrototypeProcessor();

	bool bParallel = false;

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

	FMassEntityQuery EntityQuery;
};
