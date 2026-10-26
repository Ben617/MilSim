#include "MilSeaSubsystem.h"
#include "MilSaveGame.h"
#include "MilCrewSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilVehicleMovementSubsystem.h"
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

int32 UMilSeaSubsystem::GetMinesAboard(FMilVehicleId Ship) const
{
	const FMilShipState* State = Ships.Find(Ship);
	return State ? State->Mines : 0;
}

int32 UMilSeaSubsystem::LayNavalMines(FMilVehicleId Ship, const FVector& Location, const FVector2D& HalfExtent, float MinDraftCm)
{
	// B-M10: Der Minenleger gibt aus seinem Vorrat ab; eine Sperre bekommt hoechstens 40 Minen.
	FMilShipState* State = Ships.Find(Ship);
	UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	const int32 Index = Store.IndexOf(Ship);
	if (!State || !Engineering || Index == INDEX_NONE || State->Mines <= 0)
	{
		return 0;
	}
	const int32 Laid = FMath::Min(State->Mines, 40);
	State->Mines -= Laid;
	Engineering->AddNavalMinefield(Location, HalfExtent, Store.GetTransforms()[Index].Yaw,
		Store.GetIdentities()[Index].Faction, Laid, MinDraftCm);
	UE_LOG(LogMilSim, Log, TEXT("Minenleger %s: %d Minen gelegt, %d an Bord"), *Ship.ToString(), Laid, State->Mines);
	return Laid;
}

int32 UMilSeaSubsystem::HuntNavalMines(FMilVehicleId Ship, float StepSeconds)
{
	// B-M10: Das Minenjagdboot raeumt die Sperre, in der es steht - langsam, Mine fuer Mine.
	UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	const int32 Index = Store.IndexOf(Ship);
	if (!Engineering || Index == INDEX_NONE)
	{
		return 0;
	}
	const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
	if (!Definition || !Definition->Ship.bMineHunter || Store.GetStates()[Index].bDestroyed)
	{
		return 0;
	}
	return Engineering->ClearNavalMinesAt(Store.GetTransforms()[Index].Location, MineHuntRange,
		MineHuntPerSecond * StepSeconds, Store.GetIdentities()[Index].Faction);
}

bool UMilSeaSubsystem::EmbarkAircraft(FMilVehicleId Carrier, FMilVehicleId Aircraft, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	const int32 CarrierIndex = Store.IndexOf(Carrier);
	const int32 AircraftIndex = Store.IndexOf(Aircraft);
	if (CarrierIndex == INDEX_NONE || AircraftIndex == INDEX_NONE)
	{
		return Fail(TEXT("Fahrzeug nicht gefunden"));
	}
	const UMilVehicleDefinition* CarrierDef = Store.GetDefinitions()[CarrierIndex];
	const UMilVehicleDefinition* AircraftDef = Store.GetDefinitions()[AircraftIndex];
	if (!CarrierDef || !AircraftDef || AircraftDef->Category != EMilVehicleCategory::Air)
	{
		return Fail(TEXT("kein Luftfahrzeug"));
	}
	const int32 Bays = CarrierDef->Ship.AircraftBays + (CarrierDef->Ship.bHelicopterDeck ? 1 : 0);
	if (Bays <= 0 || AircraftAboard(Carrier) >= Bays)
	{
		return Fail(TEXT("kein Platz auf dem Flugdeck"));
	}
	Store.GetStatesMutable()[AircraftIndex].Carrier = Carrier;
	FMilVehicleMotion& Motion = Store.GetMotionsMutable()[AircraftIndex];
	Motion.Waypoints.Reset();
	Motion.NextWaypoint = 0;
	Motion.bAirborne = false;
	Motion.Altitude = 0.f;
	return true;
}

int32 UMilSeaSubsystem::AircraftAboard(FMilVehicleId Carrier) const
{
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	int32 Count = 0;
	for (int32 Index = 0; Index < Store.Num(); ++Index)
	{
		Count += (Store.GetStates()[Index].Carrier == Carrier && Store.GetDefinitions()[Index]
			&& Store.GetDefinitions()[Index]->Category == EMilVehicleCategory::Air) ? 1 : 0;
	}
	return Count;
}

int32 UMilSeaSubsystem::LaunchAircraft(FMilVehicleId Carrier, const FVector& Target)
{
	// B-M11: Vom Deck starten - das Luftfahrzeug hebt ueber dem Traeger ab und fliegt zum Ziel
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	const int32 CarrierIndex = Store.IndexOf(Carrier);
	if (CarrierIndex == INDEX_NONE)
	{
		return 0;
	}
	const FVector Deck = Store.GetTransforms()[CarrierIndex].Location;
	TArray<FMilVehicleId> Launched;
	for (int32 Index = 0; Index < Store.Num(); ++Index)
	{
		if (Store.GetStates()[Index].Carrier != Carrier || !Store.GetDefinitions()[Index]
			|| Store.GetDefinitions()[Index]->Category != EMilVehicleCategory::Air)
		{
			continue;
		}
		Store.GetStatesMutable()[Index].Carrier = FMilVehicleId();
		Store.GetTransformsMutable()[Index].Location = Deck + FVector(0.f, 0.f, 500.f);
		Store.GetMotionsMutable()[Index].bAirborne = true;
		Launched.Add(Store.GetIdentities()[Index].Id);
	}
	if (!Launched.IsEmpty())
	{
		if (UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>())
		{
			Movement->ExecuteMove(Launched, Target, true);
		}
		UE_LOG(LogMilSim, Log, TEXT("Flugdeck %s: %d Luftfahrzeuge gestartet"), *Carrier.ToString(), Launched.Num());
	}
	return Launched.Num();
}

bool UMilSeaSubsystem::SetSubmerged(FMilVehicleId Submarine, bool bSubmerged)
{
	// B-M13: Tauchen. Getaucht ist das Boot fuer Sicht und Radar weg; nur Sonar findet es.
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	const int32 Index = Store.IndexOf(Submarine);
	const UMilVehicleDefinition* Definition = Index != INDEX_NONE ? Store.GetDefinitions()[Index] : nullptr;
	if (!Definition || !Definition->Ship.bSubmarine)
	{
		return false;
	}
	FMilShipState* State = Ships.Find(Submarine);
	if (!State)
	{
		RegisterShip(Submarine, Definition->Ship.CrewComplement > 0 ? Definition->Ship.CrewComplement : Definition->Seats.Num());
		State = Ships.Find(Submarine);
	}
	if (!State)
	{
		return false;
	}
	State->bSubmerged = bSubmerged;
	UE_LOG(LogMilSim, Log, TEXT("%s %s"), *Definition->DisplayName.ToString(), bSubmerged ? TEXT("taucht") : TEXT("taucht auf"));
	return true;
}

bool UMilSeaSubsystem::IsSubmerged(FMilVehicleId Submarine) const
{
	const FMilShipState* State = Ships.Find(Submarine);
	return State && State->bSubmerged;
}

int32 UMilSeaSubsystem::DetectSubmarines(FMilVehicleId Hunter, TArray<FMilVehicleId>& OutFound) const
{
	OutFound.Reset();
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	const int32 HunterIndex = Store.IndexOf(Hunter);
	const UMilVehicleDefinition* HunterDef = HunterIndex != INDEX_NONE ? Store.GetDefinitions()[HunterIndex] : nullptr;
	if (!HunterDef || HunterDef->Ship.SonarRange <= 0.f)
	{
		return 0;
	}
	// Generation (B-M9): aeltere Anlagen reichen weniger weit
	const float Range = HunterDef->Ship.SonarRange * HunterDef->Ship.GenerationFactor();
	const FVector At = Store.GetTransforms()[HunterIndex].Location;
	const FGameplayTag Faction = Store.GetIdentities()[HunterIndex].Faction;
	for (const TPair<FMilVehicleId, FMilShipState>& Pair : Ships)
	{
		if (!Pair.Value.bSubmerged)
		{
			continue;
		}
		const int32 Index = Store.IndexOf(Pair.Key);
		if (Index == INDEX_NONE || Store.GetStates()[Index].bDestroyed || Store.GetIdentities()[Index].Faction == Faction)
		{
			continue;
		}
		if (FVector::DistSquared2D(Store.GetTransforms()[Index].Location, At) <= FMath::Square(Range))
		{
			OutFound.Add(Pair.Key);
		}
	}
	return OutFound.Num();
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
				const FMilVehicleId Id = Store.GetIdentities()[Index].Id;
				const bool bNew = !Ships.Contains(Id);
				RegisterShip(Id, Crew);
				if (bNew && Definition->Ship.NavalMines > 0)
				{
					Ships[Id].Mines = Definition->Ship.NavalMines;	// Minenleger (B-M10): Vorrat an Bord
				}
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

void UMilSeaSubsystem::CaptureState(TArray<FMilSavedShip>& Out) const
{
	Out.Reset(Ships.Num());
	for (const TPair<FMilVehicleId, FMilShipState>& Pair : Ships)
	{
		FMilSavedShip& Saved = Out.AddDefaulted_GetRef();
		Saved.Id = Pair.Key;
		Saved.State = Pair.Value;
		if (const float* Timer = SurvivorTimers.Find(Pair.Key))
		{
			Saved.SurvivorTimer = *Timer;
		}
	}
}

void UMilSeaSubsystem::RestoreState(const TArray<FMilSavedShip>& In)
{
	Ships.Reset();
	SurvivorTimers.Reset();
	for (const FMilSavedShip& Saved : In)
	{
		Ships.Add(Saved.Id, Saved.State);
		if (Saved.SurvivorTimer > 0.f)
		{
			SurvivorTimers.Add(Saved.Id, Saved.SurvivorTimer);
		}
	}
	LastVehicleCount = -1;	// beim naechsten Schritt neu anmelden, was dazugekommen ist
	UE_LOG(LogMilSim, Log, TEXT("Spielstand: %d Schiffe wiederhergestellt"), Ships.Num());
}
