#include "MilSeaSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilSimLog.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleStore.h"
#include "MilVehicleSubsystem.h"
#include "Engine/World.h"

void UMilSeaSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
}

bool UMilSeaSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilSeaSubsystem::RegisterShip(FMilVehicleId Ship, int32 CrewTotal)
{
	if (!Ship.IsValid() || Ships.Contains(Ship))
	{
		return;
	}
	FMilShipState State;
	State.CrewTotal = FMath::Max(0, CrewTotal);
	State.CrewAboard = State.CrewTotal;
	Ships.Add(Ship, State);
}

void UMilSeaSubsystem::AddFlooding(FMilVehicleId Ship, float Amount)
{
	if (Amount <= 0.f)
	{
		return;
	}
	FMilShipState* State = Ships.Find(Ship);
	if (!State)
	{
		// Noch nicht angemeldet: Besatzungsstaerke aus den Sitzen der Definition
		const UMilVehicleDefinition* Definition = VehicleSubsystem->GetStore().FindDefinition(Ship);
		RegisterShip(Ship, Definition ? Definition->Seats.Num() : 0);
		State = Ships.Find(Ship);
	}
	if (!State || State->bSinking)
	{
		return;
	}
	State->Flooding = FMath::Clamp(State->Flooding + Amount, 0.f, SinkThreshold);
	UE_LOG(LogMilSim, Verbose, TEXT("Schiff %s: Wassereinbruch %.2f"), *Ship.ToString(), State->Flooding);
}

int32 UMilSeaSubsystem::NumSinking() const
{
	int32 Count = 0;
	for (const TPair<FMilVehicleId, FMilShipState>& Pair : Ships)
	{
		Count += Pair.Value.bSinking ? 1 : 0;
	}
	return Count;
}

int32 UMilSeaSubsystem::RescueFrom(FMilVehicleId Ship, int32 Capacity)
{
	FMilShipState* State = Ships.Find(Ship);
	if (!State || Capacity <= 0)
	{
		return 0;
	}
	const int32 Rescued = FMath::Min(State->CrewInWater, Capacity);
	State->CrewInWater -= Rescued;
	return Rescued;
}

void UMilSeaSubsystem::SimulateStep(float StepSeconds)
{
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	// Schiffe anmelden: jedes Wasserfahrzeug mit Rumpfzone wird gefuehrt (Besatzungsstaerke aus den Sitzen).
	// Das kostet nur einen Durchlauf ueber die wenigen Wasserfahrzeuge.
	if (Store.Num() != LastVehicleCount)
	{
		LastVehicleCount = Store.Num();
		for (int32 Index = 0; Index < Store.Num(); ++Index)
		{
			const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
			if (Definition && Definition->Category == EMilVehicleCategory::Water)
			{
				// Besatzungsstaerke zahlenmaessig (Entscheidung Paragraph 10 Nr. 5); ohne Angabe so viele wie Sitze
				const int32 Crew = Definition->Ship.CrewComplement > 0 ? Definition->Ship.CrewComplement : Definition->Seats.Num();
				RegisterShip(Store.GetIdentities()[Index].Id, Crew);
			}
		}
	}
	if (Ships.IsEmpty())
	{
		return;
	}
	static const FGameplayTag Hull = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleZone.Hull"), false);
	TArray<FMilVehicleId> Sunk;
	for (TPair<FMilVehicleId, FMilShipState>& Pair : Ships)
	{
		FMilShipState& State = Pair.Value;
		const int32 Index = Store.IndexOf(Pair.Key);
		if (Index == INDEX_NONE)
		{
			continue;
		}
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
		const FMilVehicleRuntime& Runtime = Store.GetRuntimes()[Index];
		if (!Definition || Store.GetStates()[Index].bDestroyed)
		{
			continue;
		}
		// Offenes Leck: aus dem Zustand der Rumpfzone. Ein halb zerschossener Rumpf nimmt staendig Wasser.
		const int32 HullZone = Definition->FindZone(Hull);
		const float HullFraction = Runtime.ZoneHealth.IsValidIndex(HullZone) && Definition->Zones.IsValidIndex(HullZone)
			&& Definition->Zones[HullZone].MaxHealth > 0.f
			? FMath::Clamp(Runtime.ZoneHealth[HullZone] / Definition->Zones[HullZone].MaxHealth, 0.f, 1.f) : 1.f;
		const float Leak = (1.f - HullFraction) * FloodPerSecond;

		// Leckabwehr: die Besatzung an Bord haelt dagegen; sie bindet einen Teil der Mannschaft
		const float CrewShare = State.CrewTotal > 0 ? static_cast<float>(State.CrewAboard) / State.CrewTotal : 0.f;
		State.DamageControl = Leak > 0.f ? FMath::Min(1.f, CrewShare) : 0.f;
		const float Control = State.DamageControl * ControlPerSecond;
		State.Flooding = FMath::Clamp(State.Flooding + (Leak - Control) * StepSeconds, 0.f, SinkThreshold);

		if (!State.bSinking && State.Flooding >= SinkThreshold)
		{
			State.bSinking = true;
			State.SinkingLeft = SinkSeconds;
			UE_LOG(LogMilSim, Log, TEXT("%s sinkt (Besatzung %d)"), *Definition->DisplayName.ToString(), State.CrewAboard);
		}
		if (State.bSinking)
		{
			State.SinkingLeft -= StepSeconds;
			// Das Schiff wird langsamer, waehrend es sinkt
			Store.GetMotionsMutable()[Index].DesiredSpeed *= 0.5f;
			if (State.SinkingLeft <= 0.f)
			{
				// Untergegangen: Besatzung geht ueber Bord (Schiffbruechige), das Schiff ist zerstoert
				State.CrewInWater += State.CrewAboard;
				State.CrewAboard = 0;
				Store.GetStatesMutable()[Index].bDestroyed = true;
				SurvivorTimers.FindOrAdd(Pair.Key) = SwimSeconds;
				Sunk.Add(Pair.Key);
				UE_LOG(LogMilSim, Log, TEXT("%s ist gesunken: %d Schiffbruechige im Wasser"),
					*Definition->DisplayName.ToString(), State.CrewInWater);
			}
		}
	}
	// Sonar (B-M7): Schiffe mit Sonar klaeren Seeminensperren in Reichweite auf - die eigene Seite kennt sie danach
	if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
	{
		for (int32 Index = 0; Index < Store.Num(); ++Index)
		{
			const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
			if (!Definition || Definition->Ship.SonarRange <= 0.f || Store.GetStates()[Index].bDestroyed)
			{
				continue;
			}
			Engineering->RevealNavalMinefields(Store.GetTransforms()[Index].Location, Definition->Ship.SonarRange,
				Store.GetIdentities()[Index].Faction);
		}
	}

	// Schiffbruechige: Wer nicht rechtzeitig aufgenommen wird, gilt als Verlust (Entscheidung Paragraph 9 Nr. 3)
	for (TPair<FMilVehicleId, float>& Pair : SurvivorTimers)
	{
		FMilShipState* State = Ships.Find(Pair.Key);
		if (!State || State->CrewInWater <= 0)
		{
			continue;
		}
		Pair.Value -= StepSeconds;
		if (Pair.Value <= 0.f)
		{
			State->CrewLost += State->CrewInWater;
			UE_LOG(LogMilSim, Log, TEXT("Schiffbruechige von %s: %d nicht gerettet"), *Pair.Key.ToString(), State->CrewInWater);
			State->CrewInWater = 0;
		}
	}
}
