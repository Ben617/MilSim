#include "MilUnitSubsystem.h"
#include "MilUnitDefinition.h"
#include "MilSimLog.h"

bool UMilUnitSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilUnitSubsystem::Deinitialize()
{
	OnUnitCreated.Clear();
	OnUnitRemoved.Clear();
	Store.Reset();
	Super::Deinitialize();
}

FMilUnitId UMilUnitSubsystem::CreateUnit(const UMilUnitDefinition& Definition, const FMilUnitSpawnParams& Params)
{
	const FMilUnitId Id = Store.Add(Definition.GetPrimaryAssetId(), Definition.Stats, Params);
	UE_LOG(LogMilSim, Verbose, TEXT("Einheit %s erzeugt (%s) bei %s"), *Id.ToString(), *Definition.GetName(), *Params.Location.ToCompactString());
	OnUnitCreated.Broadcast(Id);
	return Id;
}

bool UMilUnitSubsystem::RemoveUnit(FMilUnitId Id)
{
	if (!Store.Contains(Id))
	{
		return false;
	}
	OnUnitRemoved.Broadcast(Id); // vor dem Entfernen, damit Empfaenger noch Daten lesen koennen
	return Store.Remove(Id);
}
