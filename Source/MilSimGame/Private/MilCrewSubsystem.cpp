#include "MilCrewSubsystem.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilCrew.h"
#include "MilGridPath.h"
#include "MilSurfaceSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilNavigationUtils.h"
#include "MilOrganizationSubsystem.h"
#include "MilPosture.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMath.h"
#include "MilVehicleSubsystem.h"
#include "MilWeaponCycle.h"

bool UMilCrewSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilCrewSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	FormationSubsystem = Collection.InitializeDependency<UMilFormationSubsystem>();
	VehicleSubsystem->OnVehicleRemoved.AddUObject(this, &UMilCrewSubsystem::HandleVehicleRemoved);
}

void UMilCrewSubsystem::Deinitialize()
{
	if (VehicleSubsystem)
	{
		VehicleSubsystem->OnVehicleRemoved.RemoveAll(this);
	}
	Tasks.Reset();
	Mounted.Reset();
	Super::Deinitialize();
}

FMilVehicleId UMilCrewSubsystem::GetVehicleOf(FMilUnitId Unit, int32* OutSeat) const
{
	if (const TPair<FMilVehicleId, int32>* Found = Mounted.Find(Unit))
	{
		if (OutSeat)
		{
			*OutSeat = Found->Value;
		}
		return Found->Key;
	}
	return FMilVehicleId();
}

bool UMilCrewSubsystem::CanDrive(FMilVehicleId Vehicle) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const UMilVehicleDefinition* Definition = VStore.FindDefinition(Vehicle);
	const FMilVehicleRuntime* Runtime = VStore.FindRuntime(Vehicle);
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	return Definition && Runtime && MilSim::Crew::HasRole(*Definition, Runtime->Seats, MilSimTags::SeatRole_Driver,
		[&Store](FMilUnitId U) { return Store.CanAct(U); });
}

bool UMilCrewSubsystem::GetLandPoint(FMilVehicleId Vehicle, int32 SeatIndex, FVector& OutPoint) const
{
	const FVector Seat = GetSeatPoint(Vehicle, SeatIndex);
	const UMilVehicleDefinition* Definition = VehicleSubsystem->GetStore().FindDefinition(Vehicle);
	const bool bWater = Definition && Definition->Category == EMilVehicleCategory::Water;
	if (bWater)
	{
		// Boot: naechste Landzelle (Untergrund nicht Wasser) im Umkreis von 20 m, dann aufs Infanterie-Navmesh
		UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"));
		const float Cell = 250.f;
		auto Center = [&](const FIntPoint& C) { return FVector((C.X + 0.5f) * Cell, (C.Y + 0.5f) * Cell, Seat.Z); };
		FIntPoint LandCell;
		if (!Surfaces || !MilSim::GridPath::FindNearestPassable(FIntPoint(FMath::FloorToInt(Seat.X / Cell), FMath::FloorToInt(Seat.Y / Cell)), 8,
			[&](const FIntPoint& C) { return Surfaces->GetSurfaceAt(Center(C)) != Water; }, LandCell))
		{
			OutPoint = Seat;
			return false;
		}
		// Etwas landeinwaerts (Zellmitte plus halbe Zelle weg vom Boot)
		const FVector Land = Center(LandCell);
		const FVector Inland = Land + (Land - Seat).GetSafeNormal2D() * Cell * 0.5f;
		if (!MilSim::Navigation::ProjectForAgent(GetWorld(), Inland, 34.f, 144.f, OutPoint, FVector(300.f, 300.f, 1000.f)))
		{
			OutPoint = Inland;
		}
		return true;
	}
	// Infanterie-Agent
	if (MilSim::Navigation::ProjectForAgent(GetWorld(), Seat, 34.f, 144.f, OutPoint, FVector(400.f, 400.f, 1000.f)))
	{
		return true;
	}
	OutPoint = Seat;
	return true;
}

bool UMilCrewSubsystem::CanBoardNow(FMilVehicleId Vehicle) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const UMilVehicleDefinition* Definition = VStore.FindDefinition(Vehicle);
	const FMilVehicleMotion* Motion = VStore.FindMotion(Vehicle);
	if (!Definition || !Motion)
	{
		return false;
	}
	switch (Definition->Category)
	{
	case EMilVehicleCategory::Air:   return !Motion->bAirborne;
	case EMilVehicleCategory::Water: return FMath::Abs(Motion->Speed) < 50.f;
	default:                         return true;
	}
}

FVector UMilCrewSubsystem::GetSeatPoint(FMilVehicleId Vehicle, int32 SeatIndex) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const UMilVehicleDefinition* Definition = VStore.FindDefinition(Vehicle);
	const FMilVehicleTransform* Transform = VStore.FindTransform(Vehicle);
	if (!Definition || !Transform)
	{
		return FVector::ZeroVector;
	}
	const FVector2D Offset = Definition->Seats.IsValidIndex(SeatIndex) ? Definition->Seats[SeatIndex].ExitOffset : FVector2D(0.f, Definition->Dimensions.Y);
	return MilSim::VehicleMath::LocalToWorld(Transform->Location, Transform->Yaw, Offset);
}

bool UMilCrewSubsystem::IsSeatReserved(FMilVehicleId Vehicle, int32 SeatIndex) const
{
	for (const TPair<FMilUnitId, FTask>& Pair : Tasks)
	{
		if (!Pair.Value.bDismount && Pair.Value.Vehicle == Vehicle && Pair.Value.Seat == SeatIndex)
		{
			return true;
		}
	}
	return false;
}

void UMilCrewSubsystem::SendTo(FMilUnitId Unit, const FVector& Location)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	FMilUnitPath* Path = Store.FindPathMutable(Unit);
	const FMilUnitTransform* Transform = Store.FindTransform(Unit);
	if (!Path || !Transform)
	{
		return;
	}
	Path->Reset();
	if (!MilSim::Navigation::FindPath(GetWorld(), Transform->Location, Location, Path->Waypoints) || Path->Waypoints.IsEmpty())
	{
		Path->Waypoints = { Location };
	}
	Store.FindMovementMutable(Unit)->DesiredSpeed = Store.FindStats(Unit)->FastMoveSpeed;
	FMilUnitOrderState* Order = Store.FindOrderStateMutable(Unit);
	Order->State = MilSimTags::UnitState_Moving;
	Order->TargetLocation = Location;
}

int32 UMilCrewSubsystem::ExecuteMount(TConstArrayView<FMilUnitId> Units, FMilVehicleId TargetVehicle)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();

	// Soldaten je fuehrender Organisation (Fahrzeug-Org): Zielfahrzeug bzw. naechster Vorgesetzter mit Fahrzeugen
	TMap<FMilOrgId, TArray<FMilUnitId>> UnitsByOrg;
	TArray<FMilOrgId> OrgOrder;
	for (const FMilUnitId Unit : Units)
	{
		if (!Store.CanAct(Unit) || Mounted.Contains(Unit))
		{
			continue;
		}
		FMilOrgId VehicleOrg;
		if (TargetVehicle.IsValid())
		{
			const FMilVehicleIdentity* Identity = VStore.FindIdentity(TargetVehicle);
			VehicleOrg = Identity && MilSim::Crew::IsOwnGroup(Model, Identity->Org, Unit) ? Identity->Org : FMilOrgId();
		}
		else
		{
			for (FMilOrgId Org = Model.GetOrgOfUnit(Unit); Org.IsValid(); Org = Model.FindOrg(Org)->Parent)
			{
				if (!Model.FindOrg(Org)->Vehicles.IsEmpty())
				{
					VehicleOrg = Org;
					break;
				}
			}
		}
		if (!VehicleOrg.IsValid())
		{
			continue;
		}
		if (!UnitsByOrg.Contains(VehicleOrg))
		{
			OrgOrder.Add(VehicleOrg);
		}
		UnitsByOrg.FindOrAdd(VehicleOrg).Add(Unit);
	}

	int32 Assigned = 0;
	for (const FMilOrgId Org : OrgOrder)
	{
		TArray<FMilVehicleId> Vehicles;
		if (TargetVehicle.IsValid())
		{
			Vehicles.Add(TargetVehicle);
		}
		else
		{
			Vehicles = Model.FindOrg(Org)->Vehicles;
		}
		Vehicles.RemoveAll([&VStore](FMilVehicleId V) { const FMilVehicleState* S = VStore.FindState(V); return !S || S->bDestroyed; });
		// Belegung inkl. Reservierungen laufender Einstiege
		TArray<TArray<FMilUnitId>> Occupancy;
		TArray<MilSim::Crew::FVehicleSeats> Seats;
		for (const FMilVehicleId Vehicle : Vehicles)
		{
			TArray<FMilUnitId>& Occupants = Occupancy.Add_GetRef(TArray<FMilUnitId>(VStore.FindRuntime(Vehicle)->Seats));
			for (int32 s = 0; s < Occupants.Num(); ++s)
			{
				if (!Occupants[s].IsValid() && IsSeatReserved(Vehicle, s))
				{
					Occupants[s] = FMilUnitId(MAX_uint32);
				}
			}
		}
		for (int32 v = 0; v < Vehicles.Num(); ++v)
		{
			Seats.Add({ VStore.FindDefinition(Vehicles[v]), Occupancy[v] });
		}
		// Zusammenhalt (Spieltest-Befund S4-1): je Soldat der Teilverband unmittelbar unter dem Verband, dem
		// die Fahrzeuge gehoeren - also in der Regel sein Trupp. So faehrt ein Trupp in einem Fahrzeug, statt
		// nach Sitzprioritaet ueber alle Fahrzeuge der Gruppe verteilt zu werden.
		TArray<int32> UnitGroups;
		UnitGroups.Reserve(UnitsByOrg[Org].Num());
		for (const FMilUnitId Unit : UnitsByOrg[Org])
		{
			FMilOrgId Group = Model.GetOrgOfUnit(Unit);
			while (Group.IsValid() && Group != Org && Model.FindOrg(Group) && Model.FindOrg(Group)->Parent != Org)
			{
				Group = Model.FindOrg(Group)->Parent;
			}
			UnitGroups.Add(static_cast<int32>(Group.IsValid() ? Group.Value : Org.Value));
		}
		TArray<MilSim::Crew::FSeatAssignment> Assignments;
		MilSim::Crew::AssignSeats(Seats, UnitsByOrg[Org], Model.FindOrg(Org)->Commander, Assignments,
			[this](FMilUnitId U, const FMilVehicleSeatDef& SeatDef) { return CanTakeSeat(U, SeatDef); }, UnitGroups);
		for (const MilSim::Crew::FSeatAssignment& Assignment : Assignments)
		{
			FTask& Task = Tasks.FindOrAdd(Assignment.Unit);
			Task = FTask();
			Task.Vehicle = Vehicles[Assignment.VehicleIndex];
			Task.Seat = Assignment.Seat;
			FormationSubsystem->SetDetached({ Assignment.Unit }, true);
			MilSim::Posture::Request(*Store.FindPostureMutable(Assignment.Unit), MilSimTags::Posture_Standing, *Store.FindStats(Assignment.Unit));
			FVector Entry;
			GetLandPoint(Task.Vehicle, Task.Seat, Entry);
			SendTo(Assignment.Unit, Entry);
			++Assigned;
		}
	}
	// A-M3: unterstuetzende Fahrzeuge der Aufsitzenden fahren ihnen entgegen (bis auf 15 m an den Schwerpunkt)
	{
		TArray<FMilVehicleId> Toward;
		for (const TPair<FMilVehicleId, FSupport>& Pair : Supports)
		{
			if (UnitsByOrg.Contains(Pair.Value.Org))
			{
				Toward.Add(Pair.Key);
			}
		}
		for (const FMilVehicleId Vehicle : Toward)
		{
			FVector Center;
			const FMilVehicleTransform* T = VStore.FindTransform(Vehicle);
			if (T && Store.ComputeCentroid(UnitsByOrg[Supports[Vehicle].Org], Center) && FVector::Dist2D(Center, T->Location) > 2500.f)
			{
				const FVector Target = Center + (T->Location - Center).GetSafeNormal2D() * 1500.f;
				if (UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>())
				{
					Movement->ExecuteMove({ Vehicle }, Target, false);
				}
			}
			Supports.Remove(Vehicle);
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Einsteigen: %d von %d Soldaten beauftragt%s"), Assigned, Units.Num(),
		TargetVehicle.IsValid() ? *FString::Printf(TEXT(" (Fahrzeug %s)"), *TargetVehicle.ToString()) : TEXT(" (Fahrzeuge der eigenen Gruppe)"));
	return Assigned;
}

bool UMilCrewSubsystem::CanTakeSeat(FMilUnitId Unit, const FMilVehicleSeatDef& SeatDef) const
{
	return UnitSubsystem->HasAnyAbility(Unit, SeatDef.RequiredAbilities);
}

EMilCommandRejectReason UMilCrewSubsystem::ValidateMount(TConstArrayView<FMilUnitId> Units, FMilVehicleId TargetVehicle, int32& OutCount) const
{
	OutCount = 0;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const FMilVehicleIdentity* Identity = VStore.FindIdentity(TargetVehicle);
	const FMilVehicleState* State = VStore.FindState(TargetVehicle);
	if (!Identity || !State || State->bDestroyed)
	{
		return EMilCommandRejectReason::InvalidTarget;
	}
	int32 OwnGroup = 0;
	for (const FMilUnitId Unit : Units)
	{
		if (Store.CanAct(Unit) && !Mounted.Contains(Unit) && MilSim::Crew::IsOwnGroup(OrganizationSubsystem->GetModel(), Identity->Org, Unit))
		{
			++OwnGroup;
		}
	}
	if (OwnGroup == 0)
	{
		return EMilCommandRejectReason::NotOwnGroup;
	}
	int32 Free = 0;
	const FMilVehicleRuntime* Runtime = VStore.FindRuntime(TargetVehicle);
	for (int32 s = 0; s < Runtime->Seats.Num(); ++s)
	{
		Free += !Runtime->Seats[s].IsValid() && !IsSeatReserved(TargetVehicle, s) ? 1 : 0;
	}
	OutCount = FMath::Min(OwnGroup, Free);
	return OutCount > 0 ? EMilCommandRejectReason::None : EMilCommandRejectReason::NoSeat;
}

int32 UMilCrewSubsystem::ExecuteDismount(TConstArrayView<FMilUnitId> Units)
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	static const FGameplayTag DismountCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Dismount"), false);
	auto IsCrewSeat = [&VStore](FMilVehicleId Vehicle, int32 SeatIndex)
	{
		const UMilVehicleDefinition* Def = VStore.FindDefinition(Vehicle);
		const FGameplayTag Role = Def && Def->Seats.IsValidIndex(SeatIndex) ? Def->Seats[SeatIndex].Role : FGameplayTag();
		return Role == MilSimTags::SeatRole_Driver || Role == MilSimTags::SeatRole_Gunner;
	};
	// Fahrzeuge mit Absitzenden im Befehl: Besatzung (Fahrer, Richtschuetze) bleibt, ausser es wurde nur die Besatzung gewaehlt
	TSet<FMilVehicleId> KeepCrew;
	for (const FMilUnitId Unit : Units)
	{
		const TPair<FMilVehicleId, int32>* Seat = Mounted.Find(Unit);
		const UMilVehicleDefinition* Def = Seat ? VStore.FindDefinition(Seat->Key) : nullptr;
		if (Def && DismountCap.IsValid() && Def->HasCapability(DismountCap) && !IsCrewSeat(Seat->Key, Seat->Value))
		{
			KeepCrew.Add(Seat->Key);
		}
	}
	int32 Count = 0;
	for (const FMilUnitId Unit : Units)
	{
		const TPair<FMilVehicleId, int32>* Seat = Mounted.Find(Unit);
		if (!Seat)
		{
			Tasks.Remove(Unit); // laufender Einstieg: abbrechen
			continue;
		}
		if (KeepCrew.Contains(Seat->Key) && IsCrewSeat(Seat->Key, Seat->Value))
		{
			continue;
		}
		if (const FTask* Running = Tasks.Find(Unit); Running && Running->bDismount)
		{
			++Count; // Ausstieg laeuft bereits (wiederholter Befehl setzt die Dauer nicht zurueck)
			continue;
		}
		FTask& Task = Tasks.FindOrAdd(Unit);
		Task = FTask();
		Task.Vehicle = Seat->Key;
		Task.Seat = Seat->Value;
		Task.bDismount = true;
		Task.bAtVehicle = true;
		Task.Timer = 0.f;
		++Count;
	}
	// Unterstuetzung: Fahrzeug folgt der abgesessenen Gruppe
	for (const FMilVehicleId Vehicle : KeepCrew)
	{
		const FMilVehicleIdentity* Identity = VStore.FindIdentity(Vehicle);
		const FMilVehicleTransform* T = VStore.FindTransform(Vehicle);
		if (Identity && T)
		{
			FSupport& Support = Supports.FindOrAdd(Vehicle);
			Support = FSupport();
			Support.Org = Identity->Org;
			Support.Forward = FRotator(0.f, T->Yaw, 0.f).Vector();
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Aussteigen: %d Soldaten%s"), Count, KeepCrew.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(", %d Fahrzeuge unterstuetzen"), KeepCrew.Num()));
	return Count;
}

int32 UMilCrewSubsystem::DisembarkAtShore(FMilVehicleId Vehicle, const FVector& Shore)
{
	// B-M2: Wer mitfaehrt, geht an Land; der Bootsfuehrer (Fahrersitz) bleibt, damit das Boot zurueckfahren kann.
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const UMilVehicleDefinition* Definition = VStore.FindDefinition(Vehicle);
	const FMilVehicleRuntime* Runtime = VStore.FindRuntime(Vehicle);
	if (!Definition || !Runtime)
	{
		return 0;
	}
	TArray<FMilUnitId> Landing;
	for (int32 Seat = 0; Seat < Runtime->Seats.Num(); ++Seat)
	{
		const FMilUnitId Unit = Runtime->Seats[Seat];
		const FGameplayTag Role = Definition->Seats.IsValidIndex(Seat) ? Definition->Seats[Seat].Role : FGameplayTag();
		if (Unit.IsValid() && Role != MilSimTags::SeatRole_Driver)
		{
			Landing.Add(Unit);
		}
	}
	if (Landing.IsEmpty())
	{
		return 0;
	}
	// Den Ausstiegsort sucht GetLandPoint schon beim Aussteigen aus einem Boot (naechste Landzelle, aufs
	// Infanterie-Navmesh projiziert) - Shore dient hier nur der Meldung.
	(void)Shore;
	return ExecuteDismount(Landing);
}

bool UMilCrewSubsystem::ExecuteSwitchSeat(FMilUnitId Unit, const FGameplayTag& Role)
{
	TPair<FMilVehicleId, int32>* Current = Mounted.Find(Unit);
	if (!Current)
	{
		return false;
	}
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	const UMilVehicleDefinition* Definition = VStore.FindDefinition(Current->Key);
	FMilVehicleRuntime* Runtime = VStore.FindRuntimeMutable(Current->Key);
	if (!Definition || !Runtime)
	{
		return false;
	}
	int32 Target = INDEX_NONE;
	if (Role.IsValid())
	{
		for (int32 s = 0; s < Runtime->Seats.Num(); ++s)
		{
			if (Definition->Seats[s].Role == Role && !Runtime->Seats[s].IsValid() && !IsSeatReserved(Current->Key, s) && CanTakeSeat(Unit, Definition->Seats[s]))
			{
				Target = s;
				break;
			}
		}
	}
	else
	{
		// Naechster freier Sitz (zyklisch), den der Soldat besetzen darf (Sitzregel E-M7)
		for (int32 Step = 1; Step < Runtime->Seats.Num() && Target == INDEX_NONE; ++Step)
		{
			const int32 s = (Current->Value + Step) % Runtime->Seats.Num();
			if (!Runtime->Seats[s].IsValid() && !IsSeatReserved(Current->Key, s) && CanTakeSeat(Unit, Definition->Seats[s]))
			{
				Target = s;
			}
		}
	}
	if (Target == INDEX_NONE)
	{
		return false;
	}
	Runtime->Seats[Current->Value] = FMilUnitId();
	Runtime->Seats[Target] = Unit;
	UE_LOG(LogMilSim, Log, TEXT("%s wechselt in %s von Sitz %d auf %d (%s)"), *Unit.ToString(), *Current->Key.ToString(), Current->Value, Target,
		*Definition->Seats[Target].DisplayName.ToString());
	Current->Value = Target;
	bMaskDirty = true;
	return true;
}

int32 UMilCrewSubsystem::MountImmediately(FMilOrgId Org)
{
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	// Je Organisation mit Fahrzeugen: ihre Soldaten (inkl. Unterverbaende ohne eigene Fahrzeuge)
	TArray<FMilOrgId> Subtree;
	Model.CollectSubtree(Org, Subtree);
	int32 Seated = 0;
	for (const FMilOrgId VehicleOrg : Subtree)
	{
		const FMilOrgNode* Node = Model.FindOrg(VehicleOrg);
		if (!Node || Node->Vehicles.IsEmpty())
		{
			continue;
		}
		TArray<FMilUnitId> Units;
		Model.CollectUnitsRecursive(VehicleOrg, Units);
		Units.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U) || Mounted.Contains(U); });
		TArray<FMilVehicleId> Vehicles = Node->Vehicles;
		TArray<MilSim::Crew::FVehicleSeats> Seats;
		for (const FMilVehicleId Vehicle : Vehicles)
		{
			Seats.Add({ VStore.FindDefinition(Vehicle), VStore.FindRuntime(Vehicle)->Seats });
		}
		TArray<MilSim::Crew::FSeatAssignment> Assignments;
		MilSim::Crew::AssignSeats(Seats, Units, Node->Commander, Assignments,
			[this](FMilUnitId U, const FMilVehicleSeatDef& SeatDef) { return CanTakeSeat(U, SeatDef); });
		for (const MilSim::Crew::FSeatAssignment& Assignment : Assignments)
		{
			FormationSubsystem->SetDetached({ Assignment.Unit }, true);
			Seat(Assignment.Unit, Vehicles[Assignment.VehicleIndex], Assignment.Seat);
			++Seated;
		}
	}
	RebuildMask();
	return Seated;
}

void UMilCrewSubsystem::EjectAll(FMilVehicleId Vehicle, float Damage)
{
	TArray<FMilUnitId> Occupants;
	for (const TPair<FMilUnitId, TPair<FMilVehicleId, int32>>& Pair : Mounted)
	{
		if (Pair.Value.Key == Vehicle)
		{
			Occupants.Add(Pair.Key);
		}
	}
	Occupants.Sort();
	for (const FMilUnitId Unit : Occupants)
	{
		Unseat(Unit, true);
		if (Damage > 0.f)
		{
			UnitSubsystem->ApplyDamage(Unit, Damage);
		}
	}
	for (auto It = Tasks.CreateIterator(); It; ++It)
	{
		if (It.Value().Vehicle == Vehicle)
		{
			It.RemoveCurrent();
		}
	}
	RebuildMask();
}

void UMilCrewSubsystem::CancelTasks(TConstArrayView<FMilUnitId> Units)
{
	for (const FMilUnitId Unit : Units)
	{
		Tasks.Remove(Unit);
	}
}

void UMilCrewSubsystem::Seat(FMilUnitId Unit, FMilVehicleId Vehicle, int32 SeatIndex)
{
	FMilVehicleRuntime* Runtime = VehicleSubsystem->GetStoreMutable().FindRuntimeMutable(Vehicle);
	if (!Runtime || !Runtime->Seats.IsValidIndex(SeatIndex))
	{
		return;
	}
	Runtime->Seats[SeatIndex] = Unit;
	Mounted.Add(Unit, TPair<FMilVehicleId, int32>(Vehicle, SeatIndex));
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	Store.FindPathMutable(Unit)->Reset();
	Store.FindMovementMutable(Unit)->DesiredSpeed = 0.f;
	Store.FindMovementMutable(Unit)->Velocity = FVector::ZeroVector;
	Store.FindOrderStateMutable(Unit)->State = MilSimTags::UnitState_Idle;
	Store.FindCombatMutable(Unit)->Target = FMilUnitId();
	bMaskDirty = true;
}

void UMilCrewSubsystem::Unseat(FMilUnitId Unit, bool bPlaceAtExit)
{
	TPair<FMilVehicleId, int32> Seat;
	if (!Mounted.RemoveAndCopyValue(Unit, Seat))
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	if (FMilVehicleRuntime* Runtime = VehicleSubsystem->GetStoreMutable().FindRuntimeMutable(Seat.Key))
	{
		if (Runtime->Seats.IsValidIndex(Seat.Value) && Runtime->Seats[Seat.Value] == Unit)
		{
			Runtime->Seats[Seat.Value] = FMilUnitId();
		}
	}
	if (bPlaceAtExit)
	{
		FVector Exit;
		GetLandPoint(Seat.Key, Seat.Value, Exit);
		if (FMilUnitTransform* Transform = Store.FindTransformMutable(Unit))
		{
			Transform->Location = FVector(Exit.X, Exit.Y, Transform->Location.Z);
		}
	}
	if (Store.CanAct(Unit))
	{
		FormationSubsystem->SetDetached({ Unit }, false);
	}
	bMaskDirty = true;
}

void UMilCrewSubsystem::HandleVehicleRemoved(FMilVehicleId Vehicle)
{
	TArray<FMilUnitId> Occupants;
	for (const TPair<FMilUnitId, TPair<FMilVehicleId, int32>>& Pair : Mounted)
	{
		if (Pair.Value.Key == Vehicle)
		{
			Occupants.Add(Pair.Key);
		}
	}
	for (const FMilUnitId Unit : Occupants)
	{
		Unseat(Unit, true);
	}
	for (auto It = Tasks.CreateIterator(); It; ++It)
	{
		if (It.Value().Vehicle == Vehicle)
		{
			It.RemoveCurrent();
		}
	}
}

void UMilCrewSubsystem::UpdateSupports(float StepSeconds)
{
	SupportTimer += StepSeconds;
	if (Supports.IsEmpty() || SupportTimer < 1.f)
	{
		return;
	}
	SupportTimer = 0.f;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
	TArray<FMilVehicleId> Keys;
	Supports.GetKeys(Keys);
	Keys.Sort();
	for (const FMilVehicleId Vehicle : Keys)
	{
		FSupport& Support = Supports[Vehicle];
		const FMilVehicleTransform* T = VStore.FindTransform(Vehicle);
		const FMilVehicleState* S = VStore.FindState(Vehicle);
		TArray<FMilUnitId> Members;
		OrganizationSubsystem->GetModel().CollectUnitsRecursive(Support.Org, Members);
		if (Members.ContainsByPredicate([&](FMilUnitId U) { return Tasks.Contains(U); }))
		{
			continue; // Aus-/Einstieg laeuft noch
		}
		Members.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U) || Mounted.Contains(U); });
		FVector Center;
		if (!T || !S || S->bDestroyed || !CanDrive(Vehicle) || Members.IsEmpty() || !Store.ComputeCentroid(Members, Center))
		{
			UE_LOG(LogMilSim, Log, TEXT("Unterstuetzung %s beendet (fahrbereit %d, Abgesessene %d)"), *Vehicle.ToString(), CanDrive(Vehicle) ? 1 : 0, Members.Num());
			Supports.Remove(Vehicle);
			continue;
		}
		// Bewegungsrichtung der Gruppe (ab 2 m Weg), sonst bisherige
		if (Support.bHasCenter && FVector::Dist2D(Center, Support.LastCenter) > 200.f)
		{
			Support.Forward = (Center - Support.LastCenter).GetSafeNormal2D();
			Support.bHasDirection = true;
		}
		Support.LastCenter = Center;
		Support.bHasCenter = true;
		if (!Support.bHasDirection)
		{
			continue; // Gruppe steht: Fahrzeug bleibt, wo es abgesetzt hat
		}
		// Nur nachruecken (nicht zurueck), neu planen, wenn sich der Platz um mehr als 20 m verschoben hat
		const FVector Desired = Center - Support.Forward * SupportDistance;
		const bool bAhead = FVector::DotProduct(Desired - T->Location, Support.Forward) > 0.f;
		if (Movement && bAhead && FVector::Dist2D(Desired, T->Location) > 3000.f
			&& (!Support.bOrdered || FVector::Dist2D(Desired, Support.LastOrder) > 2000.f || !Movement->IsMoving(Vehicle)))
		{
			const int32 Moved = Movement->ExecuteMove({ Vehicle }, Desired, false);
			UE_LOG(LogMilSim, Verbose, TEXT("Unterstuetzung %s: nachruecken nach %s (%d)"), *Vehicle.ToString(), *Desired.ToCompactString(), Moved);
			Support.LastOrder = Desired;
			Support.bOrdered = true;
		}
	}
}

void UMilCrewSubsystem::SimulateStep(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	UpdateSupports(StepSeconds);

	// 1) Ein-/Ausstiege (sortiert nach Einheit, reproduzierbar)
	TArray<FMilUnitId> TaskUnits;
	Tasks.GetKeys(TaskUnits);
	TaskUnits.Sort();
	for (const FMilUnitId Unit : TaskUnits)
	{
		FTask& Task = Tasks.FindChecked(Unit);
		const FMilVehicleState* VState = VStore.FindState(Task.Vehicle);
		const UMilVehicleDefinition* Definition = VStore.FindDefinition(Task.Vehicle);
		if (!Store.CanAct(Unit) || !VState || !Definition || (VState->bDestroyed && !Task.bDismount))
		{
			Tasks.Remove(Unit);
			continue;
		}
		const float Duration = Definition->Seats.IsValidIndex(Task.Seat) ? Definition->Seats[Task.Seat].MountSeconds : 2.f;
		if (Task.bDismount)
		{
			FVector LandPoint;
			if (!GetLandPoint(Task.Vehicle, Task.Seat, LandPoint))
			{
				UE_LOG(LogMilSim, Log, TEXT("%s: Aussteigen nicht moeglich (kein Ufer erreichbar)"), *Unit.ToString());
				Tasks.Remove(Unit);
				continue;
			}
			if (!CanBoardNow(Task.Vehicle))
			{
				continue; // warten (Hubschrauber in der Luft, Boot in Fahrt)
			}
			Task.Timer += StepSeconds;
			if (Task.Timer >= Duration)
			{
				Unseat(Unit, true);
				Tasks.Remove(Unit);
			}
			continue;
		}
		FVector Entry;
		GetLandPoint(Task.Vehicle, Task.Seat, Entry);
		const float Distance = static_cast<float>(FVector::Dist2D(Store.FindTransform(Unit)->Location, Entry));
		if (!Task.bAtVehicle)
		{
			const bool bStopped = Store.FindPath(Unit)->Waypoints.IsEmpty() || Store.FindOrderState(Unit)->State != MilSimTags::UnitState_Moving;
			if (Distance <= BoardDistance || (bStopped && Distance <= BoardDistance * 3.f))
			{
				Task.bAtVehicle = true;
				Store.FindPathMutable(Unit)->Reset();
				Store.FindMovementMutable(Unit)->DesiredSpeed = 0.f;
				Store.FindMovementMutable(Unit)->Velocity = FVector::ZeroVector;
			}
			else
			{
				// Fahrzeug bewegt sich bzw. Weg verloren: Weg zum Einstiegspunkt erneuern (1 Hz)
				Task.RepathTimer += StepSeconds;
				if (Task.RepathTimer >= 1.f && (bStopped || FVector::Dist2D(Store.FindOrderState(Unit)->TargetLocation, Entry) > 300.0))
				{
					Task.RepathTimer = 0.f;
					SendTo(Unit, Entry);
				}
				continue;
			}
		}
		if (!CanBoardNow(Task.Vehicle))
		{
			continue;
		}
		Task.Timer += StepSeconds;
		if (Task.Timer >= Duration)
		{
			FMilVehicleRuntime* Runtime = VStore.FindRuntimeMutable(Task.Vehicle);
			if (Runtime && Runtime->Seats.IsValidIndex(Task.Seat) && !Runtime->Seats[Task.Seat].IsValid())
			{
				Seat(Unit, Task.Vehicle, Task.Seat);
			}
			else if (Runtime)
			{
				// Sitz inzwischen belegt: naechster freier Sitz, den der Soldat besetzen darf
				int32 Other = INDEX_NONE;
				const UMilVehicleDefinition* TaskDefinition = VStore.FindDefinition(Task.Vehicle);
				for (int32 Step = 1; Step < Runtime->Seats.Num() && Other == INDEX_NONE && TaskDefinition; ++Step)
				{
					const int32 s = (Task.Seat + Step) % Runtime->Seats.Num();
					if (!Runtime->Seats[s].IsValid() && CanTakeSeat(Unit, TaskDefinition->Seats[s]))
					{
						Other = s;
					}
				}
				if (Other != INDEX_NONE)
				{
					Seat(Unit, Task.Vehicle, Other);
				}
			}
			Tasks.Remove(Unit);
		}
	}

	// 2) Nachruecken auf Fahrer-/Schuetzensitze ausgefallener Insassen, danach fallen die Ausgefallenen heraus
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		FMilVehicleRuntime& Runtime = VStore.GetRuntimesMutable()[v];
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		bool bAnyFallen = false;
		for (const FMilUnitId Occupant : Runtime.Seats)
		{
			bAnyFallen |= Occupant.IsValid() && !Store.CanAct(Occupant);
		}
		if (!bAnyFallen)
		{
			continue; // nur nach Ausfall (P5-M9: spart die Pruefung je Schritt)
		}
		// Sitze, auf die gerade jemand einsteigt, gelten als besetzt (kein Nachruecken waehrend des Aufsitzens)
		const FMilVehicleId VehicleId = VStore.GetIdentities()[v].Id;
		const FMilUnitId Reserved(MAX_uint32);
		TArray<FMilUnitId> Occupancy(Runtime.Seats);
		for (int32 s = 0; s < Occupancy.Num(); ++s)
		{
			if (!Occupancy[s].IsValid() && IsSeatReserved(VehicleId, s))
			{
				Occupancy[s] = Reserved;
			}
		}
		TArray<TPair<int32, int32>> Moves;
		// Spieltest 2026-11-16 ("Fahrzeuge bewegen sich nach einem Kampf nicht mehr, kaempfen aber"): Fiel der Panzerfahrer,
		// durfte niemand nachruecken (Fahrersitz nur mit MilSim.Ability.TankDriver) - das Fahrzeug schoss weiter, fuhr
		// aber nie wieder. Im Notfall uebernimmt bei Landfahrzeugen jedes Besatzungsmitglied das Steuer; Luftfahrzeuge
		// brauchen weiter ihren Piloten.
		const bool bLand = Definition->Category == EMilVehicleCategory::Land;
		MilSim::Crew::ComputeReplacements(*Definition, Occupancy, [&Store, Reserved](FMilUnitId U) { return U == Reserved || Store.CanAct(U); }, Moves,
			[this, bLand](FMilUnitId U, const FMilVehicleSeatDef& SeatDef)
			{
				return CanTakeSeat(U, SeatDef) || (bLand && SeatDef.Role == MilSimTags::SeatRole_Driver);
			});
		for (const TPair<int32, int32>& Move : Moves)
		{
			const FMilUnitId Moving = Runtime.Seats[Move.Key];
			Swap(Runtime.Seats[Move.Key], Runtime.Seats[Move.Value]);
			if (TPair<FMilVehicleId, int32>* Entry = Mounted.Find(Moving))
			{
				Entry->Value = Move.Value;
			}
			// Der Ausgefallene sitzt jetzt auf dem Spendersitz (wird unten herausgenommen)
			if (TPair<FMilVehicleId, int32>* FallenEntry = Mounted.Find(Runtime.Seats[Move.Key]))
			{
				FallenEntry->Value = Move.Key;
			}
			UE_LOG(LogMilSim, Log, TEXT("%s: %s rueckt auf %s nach"), *VStore.GetIdentities()[v].Id.ToString(), *Moving.ToString(),
				*Definition->Seats[Move.Value].DisplayName.ToString());
			bMaskDirty = true;
		}
	}

	TArray<FMilUnitId> Fallen;
	for (const TPair<FMilUnitId, TPair<FMilVehicleId, int32>>& Pair : Mounted)
	{
		if (!Store.CanAct(Pair.Key))
		{
			Fallen.Add(Pair.Key);
		}
	}
	Fallen.Sort();
	for (const FMilUnitId Unit : Fallen)
	{
		Unseat(Unit, true);
	}
	// 3) Insassen mit dem Fahrzeug mitfuehren
	for (const TPair<FMilUnitId, TPair<FMilVehicleId, int32>>& Pair : Mounted)
	{
		const int32 V = VStore.IndexOf(Pair.Value.Key);
		FMilUnitTransform* Transform = Store.FindTransformMutable(Pair.Key);
		if (V == INDEX_NONE || !Transform)
		{
			continue;
		}
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[V];
		const FMilVehicleTransform& VT = VStore.GetTransforms()[V];
		const bool bExposed = Definition->Seats.IsValidIndex(Pair.Value.Value) && Definition->Seats[Pair.Value.Value].bExposed;
		const FVector2D Offset = Definition->Seats.IsValidIndex(Pair.Value.Value) ? Definition->Seats[Pair.Value.Value].ExitOffset * FVector2D(1.f, 0.3f) : FVector2D::ZeroVector;
		const FVector Location = MilSim::VehicleMath::LocalToWorld(VT.Location, VT.Yaw, bExposed ? FVector2D::ZeroVector : Offset);
		// Exponiert: Oberkoerper ueber dem Dach
		Transform->Location = FVector(Location.X, Location.Y, VT.Location.Z + (bExposed ? Definition->Dimensions.Z * 0.6f : 0.f));
		Transform->Yaw = VT.Yaw;
		Store.FindMovementMutable(Pair.Key)->Velocity = FVector::ZeroVector;
		Store.FindPathMutable(Pair.Key)->Reset();
	}

	// 4) Maske je Einheitenindex (jeden Schritt: Indizes aendern sich beim Entfernen von Einheiten)
	RebuildMask();
}

void UMilCrewSubsystem::RebuildMask()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	MountedMask.Init(0, Store.Num());
	for (const TPair<FMilUnitId, TPair<FMilVehicleId, int32>>& Pair : Mounted)
	{
		const int32 Index = Store.IndexOf(Pair.Key);
		const UMilVehicleDefinition* Definition = VStore.FindDefinition(Pair.Value.Key);
		if (Index != INDEX_NONE)
		{
			const bool bExposed = Definition && Definition->Seats.IsValidIndex(Pair.Value.Value) && Definition->Seats[Pair.Value.Value].bExposed;
			MountedMask[Index] = bExposed ? 2 : 1;
		}
	}
	bMaskDirty = false;
}
