#include "MilAirLift.h"
#include "Engine/World.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilFormationSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "NavigationSystem.h"

bool UMilAirLiftSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

const FMilSlingLoad* UMilAirLiftSubsystem::FindLoad(FMilVehicleId Carrier) const
{
	return SlingLoads.FindByPredicate([Carrier](const FMilSlingLoad& L) { return L.Carrier == Carrier; });
}

bool UMilAirLiftSubsystem::IsHooked(FMilVehicleId Load) const
{
	return SlingLoads.ContainsByPredicate([Load](const FMilSlingLoad& L) { return L.Load == Load; });
}

float UMilAirLiftSubsystem::GetSpeedFactor(FMilVehicleId Carrier) const
{
	const FMilSlingLoad* Load = FindLoad(Carrier);
	return Load ? Load->SpeedFactor : 1.f;
}

bool UMilAirLiftSubsystem::Hook(FMilVehicleId Carrier, FMilVehicleId Load, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	const FMilVehicleStore& Store = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	const int32 CarrierIndex = Store.IndexOf(Carrier);
	const int32 LoadIndex = Store.IndexOf(Load);
	if (CarrierIndex == INDEX_NONE || LoadIndex == INDEX_NONE)
	{
		return Fail(TEXT("Fahrzeug nicht vorhanden"));
	}
	const UMilVehicleDefinition* CarrierDef = Store.GetDefinitions()[CarrierIndex];
	const UMilVehicleDefinition* LoadDef = Store.GetDefinitions()[LoadIndex];
	if (CarrierDef->Category != EMilVehicleCategory::Air || !CarrierDef->Flight.bRotaryWing)
	{
		return Fail(TEXT("nur Hubschrauber tragen Aussenlast"));
	}
	if (CarrierDef->SlingLoadCapacityKg <= 0.f)
	{
		return Fail(TEXT("kein Lasthaken"));
	}
	if (LoadDef->WeightTons * 1000.f > CarrierDef->SlingLoadCapacityKg)
	{
		return Fail(TEXT("Last zu schwer fuer den Haken"));
	}
	if (FindLoad(Carrier))
	{
		return Fail(TEXT("Haken schon belegt"));
	}
	if (IsHooked(Load))
	{
		return Fail(TEXT("Last haengt schon an einem anderen Haken"));
	}
	if (FVector::DistSquared2D(Store.GetTransforms()[CarrierIndex].Location, Store.GetTransforms()[LoadIndex].Location) > FMath::Square(3000.f))
	{
		return Fail(TEXT("Traeger steht nicht ueber der Last"));
	}
	FMilSlingLoad& Entry = SlingLoads.AddDefaulted_GetRef();
	Entry.Carrier = Carrier;
	Entry.Load = Load;
	// Je schwerer die Last, desto langsamer der Traeger (halbe Last = 80 %, volle Last = 50 %)
	const float Fraction = FMath::Clamp(LoadDef->WeightTons * 1000.f / FMath::Max(CarrierDef->SlingLoadCapacityKg, 1.f), 0.f, 1.f);
	Entry.SpeedFactor = FMath::Lerp(1.f, 0.5f, Fraction);
	UE_LOG(LogMilSim, Log, TEXT("Aussenlast: %s haengt an %s (%.0f %% Geschwindigkeit)"), *Load.ToString(), *Carrier.ToString(), Entry.SpeedFactor * 100.f);
	return true;
}

bool UMilAirLiftSubsystem::Release(FMilVehicleId Carrier, FString* OutReason)
{
	const int32 Index = SlingLoads.IndexOfByPredicate([Carrier](const FMilSlingLoad& L) { return L.Carrier == Carrier; });
	if (Index == INDEX_NONE)
	{
		if (OutReason) { *OutReason = TEXT("keine Last am Haken"); }
		return false;
	}
	const FMilVehicleStore& Store = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	const int32 CarrierIndex = Store.IndexOf(Carrier);
	if (CarrierIndex != INDEX_NONE && Store.GetMotions()[CarrierIndex].Altitude > MaxReleaseAltitude)
	{
		if (OutReason) { *OutReason = TEXT("zu hoch zum Absetzen"); }
		return false;
	}
	UE_LOG(LogMilSim, Log, TEXT("Aussenlast %s abgesetzt"), *SlingLoads[Index].Load.ToString());
	SlingLoads.RemoveAt(Index);
	return true;
}

void UMilAirLiftSubsystem::SimulateStep(float StepSeconds)
{
	if (SlingLoads.IsEmpty())
	{
		return;
	}
	FMilVehicleStore& Store = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStoreMutable();
	for (int32 k = SlingLoads.Num() - 1; k >= 0; --k)
	{
		const int32 CarrierIndex = Store.IndexOf(SlingLoads[k].Carrier);
		const int32 LoadIndex = Store.IndexOf(SlingLoads[k].Load);
		if (CarrierIndex == INDEX_NONE || LoadIndex == INDEX_NONE || Store.GetStates()[CarrierIndex].bDestroyed)
		{
			UE_LOG(LogMilSim, Log, TEXT("Aussenlast verloren (Traeger ausgefallen)"));
			SlingLoads.RemoveAtSwap(k, EAllowShrinking::No);
			continue;
		}
		// Die Last haengt unter dem Traeger und folgt ihm
		const FMilVehicleTransform& Carrier = Store.GetTransforms()[CarrierIndex];
		FMilVehicleTransform& Load = Store.GetTransformsMutable()[LoadIndex];
		const float Altitude = Store.GetMotions()[CarrierIndex].Altitude;
		Load.Location = FVector(Carrier.Location.X, Carrier.Location.Y, Carrier.Location.Z - FMath::Min(Altitude, 1000.f));
		Load.Yaw = Carrier.Yaw;
		FMilVehicleMotion& LoadMotion = Store.GetMotionsMutable()[LoadIndex];
		LoadMotion.Waypoints.Reset();
		LoadMotion.Speed = 0.f;
	}
}

int32 UMilAirLiftSubsystem::DropParatroopers(FMilVehicleId Aircraft, const FVector& DropZone, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return 0; };
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>();
	UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const int32 Index = Vehicles ? Vehicles->GetStore().IndexOf(Aircraft) : INDEX_NONE;
	if (Index == INDEX_NONE || !Crew || !Units)
	{
		return Fail(TEXT("Luftfahrzeug nicht vorhanden"));
	}
	const FMilVehicleStore& Store = Vehicles->GetStore();
	if (!Store.GetMotions()[Index].bAirborne || Store.GetMotions()[Index].Altitude < MinDropAltitude)
	{
		return Fail(TEXT("zu niedrig fuer einen Absprung"));
	}
	// Mitfahrer springen ab (Besatzung bleibt an Bord)
	TArray<FMilUnitId> Jumpers;
	const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
	const FMilVehicleRuntime& Runtime = Store.GetRuntimes()[Index];
	for (int32 Seat = 0; Seat < Runtime.Seats.Num(); ++Seat)
	{
		const bool bPassenger = Definition->Seats.IsValidIndex(Seat) && Definition->Seats[Seat].Role == MilSimTags::SeatRole_Passenger;
		if (bPassenger && Runtime.Seats[Seat].IsValid())
		{
			Jumpers.Add(Runtime.Seats[Seat]);
		}
	}
	if (Jumpers.IsEmpty())
	{
		return Fail(TEXT("keine Springer an Bord"));
	}
	for (const FMilUnitId Jumper : Jumpers)
	{
		Crew->Unseat(Jumper, false); // springt sofort ab; den Landeort setzt der Fallschirm unten
	}
	// Am Boden mit Streuung um die Absprungzone verteilen
	FMilUnitStore& UnitStore = Units->GetStoreMutable();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FRandomStream Random(static_cast<int32>(Aircraft.Value * 2654435761u));
	int32 Landed = 0;
	for (const FMilUnitId Jumper : Jumpers)
	{
		const float Angle = Random.FRandRange(0.f, 2.f * UE_PI);
		const float Radius = ParachuteScatter * FMath::Sqrt(Random.FRand());
		FVector At = DropZone + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
		FNavLocation Projected;
		if (Navigation && Navigation->ProjectPointToNavigation(At, Projected, FVector(2000.f, 2000.f, 5000.f)))
		{
			At = Projected.Location;
		}
		if (FMilUnitTransform* Transform = UnitStore.FindTransformMutable(Jumper))
		{
			Transform->Location = At;
			++Landed;
		}
		if (FMilUnitPath* Path = UnitStore.FindPathMutable(Jumper))
		{
			Path->Reset();
		}
	}
	UnitStore.CapturePreviousTransforms();
	if (UMilFormationSubsystem* Formations = GetWorld()->GetSubsystem<UMilFormationSubsystem>())
	{
		Formations->MarkDirty(); // die Springer sammeln sich wieder in ihrer Formation
	}
	UE_LOG(LogMilSim, Log, TEXT("Absprung: %d Springer ueber %s"), Landed, *DropZone.ToCompactString());
	return Landed;
}

int32 UMilAirLiftSubsystem::DropSupplies(FMilVehicleId Aircraft, const FVector& DropZone, const FGameplayTag& Faction,
	TConstArrayView<FMilInventoryItem> Supplies, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return 0; };
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>();
	const int32 Index = Vehicles ? Vehicles->GetStore().IndexOf(Aircraft) : INDEX_NONE;
	if (Index == INDEX_NONE || !Logistics)
	{
		return Fail(TEXT("Luftfahrzeug oder Logistik fehlt"));
	}
	if (!Vehicles->GetStore().GetMotions()[Index].bAirborne)
	{
		return Fail(TEXT("am Boden wird nichts abgeworfen"));
	}
	if (Supplies.IsEmpty())
	{
		return Fail(TEXT("nichts zu werfen"));
	}
	FMilDepotState Depot;
	Depot.Name = TEXT("Versorgungsabwurf");
	Depot.Faction = Faction;
	Depot.Location = FVector(DropZone.X, DropZone.Y, DropZone.Z);
	Depot.Radius = 2000.f;
	for (const FMilInventoryItem& Item : Supplies)
	{
		Depot.Stock.Add(Item.Supply, Item.Amount);
	}
	const int32 DepotIndex = Logistics->RegisterDepot(Depot);
	UE_LOG(LogMilSim, Log, TEXT("Versorgungsabwurf bei %s: %d Gueterarten (Depot %d)"), *DropZone.ToCompactString(), Supplies.Num(), DepotIndex);
	return DepotIndex != INDEX_NONE ? Supplies.Num() : 0;
}
