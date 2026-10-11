#include "MilMassPrototype.h"
#include "MassExecutionContext.h"
#include "MilMovement.h"

namespace
{
	template<typename TCore, typename TWrapper>
	TArrayView<TCore> AsCoreView(TArrayView<TWrapper> View)
	{
		return MakeArrayView(reinterpret_cast<TCore*>(View.GetData()), View.Num());
	}
}

UMilMassMovementPrototypeProcessor::UMilMassMovementPrototypeProcessor()
	: EntityQuery(*this)
{
	bAutoRegisterWithProcessingPhases = false;
	ExecutionFlags = static_cast<uint8>(EProcessorExecutionFlags::All);
#if WITH_EDITORONLY_DATA
	bCanShowUpInSettings = false;
#endif
}

void UMilMassMovementPrototypeProcessor::ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager)
{
	EntityQuery.AddRequirement<FMilMassTransformFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FMilMassMovementFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FMilMassOrderStateFragment>(EMassFragmentAccess::ReadWrite);
	EntityQuery.AddRequirement<FMilMassPathFragment>(EMassFragmentAccess::ReadWrite);
}

void UMilMassMovementPrototypeProcessor::Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context)
{
	auto Kernel = [](FMassExecutionContext& ChunkContext)
	{
		TArray<int32> Finished;
		MilSim::Movement::Step(
			AsCoreView<FMilUnitTransform>(ChunkContext.GetMutableFragmentView<FMilMassTransformFragment>()),
			AsCoreView<FMilUnitMovement>(ChunkContext.GetMutableFragmentView<FMilMassMovementFragment>()),
			AsCoreView<FMilUnitOrderState>(ChunkContext.GetMutableFragmentView<FMilMassOrderStateFragment>()),
			AsCoreView<FMilUnitPath>(ChunkContext.GetMutableFragmentView<FMilMassPathFragment>()),
			ChunkContext.GetDeltaTimeSeconds(), MilSim::Movement::FStepParams(), Finished);
	};
	if (bParallel)
	{
		EntityQuery.ParallelForEachEntityChunk(Context, Kernel);
	}
	else
	{
		EntityQuery.ForEachEntityChunk(Context, Kernel);
	}
}
