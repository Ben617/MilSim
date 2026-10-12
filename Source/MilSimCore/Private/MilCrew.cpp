#include "MilCrew.h"
#include "MilGameplayTags.h"
#include "MilOrganizationModel.h"
#include "MilVehicleDefinition.h"

namespace MilSim::Crew
{
	int32 SeatPriority(const FGameplayTag& Role)
	{
		if (Role == MilSimTags::SeatRole_Driver) { return 0; }
		if (Role == MilSimTags::SeatRole_Gunner) { return 1; }
		if (Role == MilSimTags::SeatRole_Commander) { return 2; }
		return 3;
	}

	void AssignSeats(TConstArrayView<FVehicleSeats> Vehicles, TConstArrayView<FMilUnitId> Units, FMilUnitId Leader,
		TArray<FSeatAssignment>& OutAssignments)
	{
		AssignSeats(Vehicles, Units, Leader, OutAssignments, [](FMilUnitId, const FMilVehicleSeatDef&) { return true; });
	}

	void AssignSeats(TConstArrayView<FVehicleSeats> Vehicles, TConstArrayView<FMilUnitId> Units, FMilUnitId Leader,
		TArray<FSeatAssignment>& OutAssignments, FCanTakeSeat CanTake)
	{
		OutAssignments.Reset();
		// Freie Sitze aller Fahrzeuge, sortiert nach Prioritaet, dann Fahrzeug, dann Sitzindex (deterministisch)
		struct FFree { int32 Priority; int32 Vehicle; int32 Seat; };
		TArray<FFree> Free;
		for (int32 v = 0; v < Vehicles.Num(); ++v)
		{
			const UMilVehicleDefinition* Definition = Vehicles[v].Definition;
			if (!Definition)
			{
				continue;
			}
			for (int32 s = 0; s < Definition->Seats.Num(); ++s)
			{
				const bool bOccupied = Vehicles[v].Occupants.IsValidIndex(s) && Vehicles[v].Occupants[s].IsValid();
				if (!bOccupied)
				{
					Free.Add({ SeatPriority(Definition->Seats[s].Role), v, s });
				}
			}
		}
		Free.Sort([](const FFree& A, const FFree& B)
		{
			return A.Priority != B.Priority ? A.Priority < B.Priority : (A.Vehicle != B.Vehicle ? A.Vehicle < B.Vehicle : A.Seat < B.Seat);
		});
		TArray<bool> Used;
		Used.Init(false, Free.Num());

		// Fuehrer auf den ersten freien Kommandantensitz
		bool bLeaderPlaced = false;
		if (Leader.IsValid() && Units.Contains(Leader))
		{
			for (int32 k = 0; k < Free.Num(); ++k)
			{
				const FMilVehicleSeatDef& SeatDef = Vehicles[Free[k].Vehicle].Definition->Seats[Free[k].Seat];
				if (SeatDef.Role == MilSimTags::SeatRole_Commander && CanTake(Leader, SeatDef))
				{
					OutAssignments.Add({ Leader, Free[k].Vehicle, Free[k].Seat });
					Used[k] = true;
					bLeaderPlaced = true;
					break;
				}
			}
		}
		for (const FMilUnitId Unit : Units)
		{
			if (!Unit.IsValid() || (bLeaderPlaced && Unit == Leader))
			{
				continue;
			}
			// Erster freier Sitz (nach Prioritaet), den dieser Soldat besetzen darf
			for (int32 k = 0; k < Free.Num(); ++k)
			{
				if (!Used[k] && CanTake(Unit, Vehicles[Free[k].Vehicle].Definition->Seats[Free[k].Seat]))
				{
					OutAssignments.Add({ Unit, Free[k].Vehicle, Free[k].Seat });
					Used[k] = true;
					break;
				}
			}
		}
	}

	void ComputeReplacements(const UMilVehicleDefinition& Definition, TConstArrayView<FMilUnitId> Occupants,
		TFunctionRef<bool(FMilUnitId)> CanAct, TArray<TPair<int32, int32>>& OutMoves)
	{
		ComputeReplacements(Definition, Occupants, CanAct, OutMoves, [](FMilUnitId, const FMilVehicleSeatDef&) { return true; });
	}

	void ComputeReplacements(const UMilVehicleDefinition& Definition, TConstArrayView<FMilUnitId> Occupants,
		TFunctionRef<bool(FMilUnitId)> CanAct, TArray<TPair<int32, int32>>& OutMoves, FCanTakeSeat CanTake)
	{
		OutMoves.Reset();
		TArray<FMilUnitId> Seats(Occupants.GetData(), Occupants.Num());
		Seats.SetNum(Definition.Seats.Num());
		auto IsAble = [&](int32 Seat) { return Seats[Seat].IsValid() && CanAct(Seats[Seat]); };
		// Kritische Sitze in Prioritaetsreihenfolge: Fahrer, dann Schuetzen
		for (const FGameplayTag& Critical : { MilSimTags::SeatRole_Driver.GetTag(), MilSimTags::SeatRole_Gunner.GetTag() })
		{
			for (int32 Target = 0; Target < Seats.Num(); ++Target)
			{
				// Nur nach Ausfall (Sitz besetzt, Insasse nicht handlungsfaehig)
				if (Definition.Seats[Target].Role != Critical || !Seats[Target].IsValid() || IsAble(Target))
				{
					continue;
				}
				// Spender: Mitfahrer zuerst, dann Kommandant (nie aus einem anderen kritischen Sitz)
				int32 Donor = INDEX_NONE;
				for (const FGameplayTag& From : { MilSimTags::SeatRole_Passenger.GetTag(), MilSimTags::SeatRole_Commander.GetTag() })
				{
					for (int32 s = 0; s < Seats.Num() && Donor == INDEX_NONE; ++s)
					{
						if (Definition.Seats[s].Role == From && IsAble(s) && CanTake(Seats[s], Definition.Seats[Target]))
						{
							Donor = s;
						}
					}
					if (Donor != INDEX_NONE)
					{
						break;
					}
				}
				if (Donor == INDEX_NONE)
				{
					continue;
				}
				OutMoves.Add({ Donor, Target });
				Swap(Seats[Donor], Seats[Target]);
			}
		}
	}

	bool HasRole(const UMilVehicleDefinition& Definition, TConstArrayView<FMilUnitId> Occupants, const FGameplayTag& Role,
		TFunctionRef<bool(FMilUnitId)> CanAct)
	{
		for (int32 s = 0; s < Definition.Seats.Num() && s < Occupants.Num(); ++s)
		{
			if (Definition.Seats[s].Role == Role && Occupants[s].IsValid() && CanAct(Occupants[s]))
			{
				return true;
			}
		}
		return false;
	}

	bool CanOperateStation(const UMilVehicleDefinition& Definition, TConstArrayView<FMilUnitId> Occupants, int32 Station,
		TFunctionRef<bool(FMilUnitId)> CanAct)
	{
		for (int32 s = 0; s < Definition.Seats.Num() && s < Occupants.Num(); ++s)
		{
			if (Definition.Seats[s].WeaponStation == Station && Occupants[s].IsValid() && CanAct(Occupants[s]))
			{
				return true;
			}
		}
		return false;
	}

	bool IsOwnGroup(const FMilOrganizationModel& Model, FMilOrgId VehicleOrg, FMilUnitId Unit)
	{
		const FMilOrgId UnitOrg = Model.GetOrgOfUnit(Unit);
		return VehicleOrg.IsValid() && UnitOrg.IsValid() && (UnitOrg == VehicleOrg || Model.IsInSubtree(VehicleOrg, UnitOrg));
	}

	int32 NextFreeSeat(TConstArrayView<FMilUnitId> Occupants, int32 Current)
	{
		const int32 Num = Occupants.Num();
		for (int32 k = 1; k <= Num; ++k)
		{
			const int32 Seat = (FMath::Max(Current, 0) + k) % FMath::Max(1, Num);
			if (Seat != Current && !Occupants[Seat].IsValid())
			{
				return Seat;
			}
		}
		return INDEX_NONE;
	}
}
