#include "MilVehicleSubsystem.h"
#include "MilSimLog.h"
#include "MilVehicleDefinition.h"

bool UMilVehicleSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilVehicleSubsystem::Deinitialize()
{
	Store.Reset();
	Definitions.Reset();
	OnVehicleCreated.Clear();
	OnVehicleRemoved.Clear();
	Super::Deinitialize();
}

FMilVehicleId UMilVehicleSubsystem::CreateVehicle(const UMilVehicleDefinition& Definition, const FMilVehicleSpawnParams& Params)
{
	Definitions.AddUnique(&Definition);
	const FMilVehicleId Id = Store.Add(Definition, Params);
	UE_LOG(LogMilSim, Log, TEXT("Fahrzeug %s (%s) erzeugt: %s, %d Sitze, %d Waffenstationen"), *Id.ToString(), *Definition.GetName(),
		*Params.Faction.ToString(), Definition.Seats.Num(), Definition.WeaponStations.Num());
	OnVehicleCreated.Broadcast(Id);
	return Id;
}

bool UMilVehicleSubsystem::RemoveVehicle(FMilVehicleId Vehicle)
{
	if (!Store.Contains(Vehicle))
	{
		return false;
	}
	OnVehicleRemoved.Broadcast(Vehicle);
	return Store.Remove(Vehicle);
}

FMilVehicleId UMilVehicleSubsystem::FindVehicleOfUnit(FMilUnitId Unit) const
{
	if (!Unit.IsValid())
	{
		return FMilVehicleId();
	}
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (Store.GetRuntimes()[i].Seats.Contains(Unit))
		{
			return Store.GetIdentities()[i].Id;
		}
	}
	return FMilVehicleId();
}
