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

	namespace
	{
		// Freie Sitze eines Fahrzeugs, nach Prioritaet und Sitzindex (deterministisch)
		void FreeSeatsOf(const FVehicleSeats& Vehicle, TArray<int32>& OutSeats)
		{
			OutSeats.Reset();
			if (!Vehicle.Definition)
			{
				return;
			}
			for (int32 s = 0; s < Vehicle.Definition->Seats.Num(); ++s)
			{
				if (!Vehicle.Occupants.IsValidIndex(s) || !Vehicle.Occupants[s].IsValid())
				{
					OutSeats.Add(s);
				}
			}
			const UMilVehicleDefinition* Definition = Vehicle.Definition;
			OutSeats.Sort([Definition](int32 A, int32 B)
			{
				const int32 PA = SeatPriority(Definition->Seats[A].Role);
				const int32 PB = SeatPriority(Definition->Seats[B].Role);
				return PA != PB ? PA < PB : A < B;
			});
		}
	}

	void AssignSeats(TConstArrayView<FVehicleSeats> Vehicles, TConstArrayView<FMilUnitId> Units, FMilUnitId Leader,
		TArray<FSeatAssignment>& OutAssignments, FCanTakeSeat CanTake, TConstArrayView<int32> UnitGroups)
	{
		if (UnitGroups.Num() != Units.Num())
		{
			AssignSeats(Vehicles, Units, Leader, OutAssignments, CanTake);	// ohne Zusammenhalt wie bisher
			return;
		}
		OutAssignments.Reset();
		// Teilverbaende in der Reihenfolge ihres ersten Soldaten
		TArray<int32> GroupOrder;
		TMap<int32, TArray<FMilUnitId>> ByGroup;
		for (int32 i = 0; i < Units.Num(); ++i)
		{
			if (!Units[i].IsValid())
			{
				continue;
			}
			if (!ByGroup.Contains(UnitGroups[i]))
			{
				GroupOrder.Add(UnitGroups[i]);
			}
			TArray<FMilUnitId>& List = ByGroup.FindOrAdd(UnitGroups[i]);
			List.Add(Units[i]);
		}

		TArray<TArray<int32>> Free;			// freie Sitze je Fahrzeug
		Free.SetNum(Vehicles.Num());
		for (int32 v = 0; v < Vehicles.Num(); ++v)
		{
			FreeSeatsOf(Vehicles[v], Free[v]);
		}
		TArray<bool> Taken;					// Fahrzeug hat schon einen Teilverband
		Taken.Init(false, Vehicles.Num());

		// Der Fuehrer zuerst, noch vor den Teilverbaenden: Er gehoert auf einen Kommandantensitz, und zwar auf
		// den ersten freien. Liesse man ihn mit seinem Teilverband laufen, bliebe er als Letzter uebrig und saesse
		// auf irgendeinem Mitfahrersitz (so fiel MilSim.Game.Integration.VehicleCombatP5 aus).
		int32 LeaderVehicle = INDEX_NONE;
		int32 LeaderGroup = INDEX_NONE;
		if (Leader.IsValid())
		{
			for (int32 v = 0; v < Vehicles.Num(); ++v)
			{
				bool bPlaced = false;
				for (int32 k = 0; k < Free[v].Num(); ++k)
				{
					const FMilVehicleSeatDef& SeatDef = Vehicles[v].Definition->Seats[Free[v][k]];
					if (SeatDef.Role != MilSimTags::SeatRole_Commander || !CanTake(Leader, SeatDef))
					{
						continue;
					}
					for (TPair<int32, TArray<FMilUnitId>>& Entry : ByGroup)
					{
						if (Entry.Value.Remove(Leader) > 0)
						{
							LeaderGroup = Entry.Key;	// sein eigener Teilverband faehrt mit ihm
						}
					}
					LeaderVehicle = v;
					OutAssignments.Add({ Leader, v, Free[v][k] });
					Free[v].RemoveAt(k);
					bPlaced = true;
					break;
				}
				if (bPlaced)
				{
					break;
				}
			}
		}

		TArray<FMilUnitId> Leftover;
		for (const int32 Group : GroupOrder)
		{
			TArray<FMilUnitId>& Members = ByGroup[Group];
			while (!Members.IsEmpty())
			{
				// Fahrzeug mit den meisten freien Sitzen, das noch keiner hat; der Teilverband des Fuehrers nimmt
				// zuerst dessen Fahrzeug (er sitzt schon darin)
				int32 Best = INDEX_NONE;
				if (Group == LeaderGroup && LeaderVehicle != INDEX_NONE && !Taken[LeaderVehicle] && !Free[LeaderVehicle].IsEmpty())
				{
					Best = LeaderVehicle;
				}
				if (Best == INDEX_NONE)
				{
					for (int32 v = 0; v < Vehicles.Num(); ++v)
					{
						if (!Taken[v] && !Free[v].IsEmpty() && (Best == INDEX_NONE || Free[v].Num() > Free[Best].Num()))
						{
							Best = v;
						}
					}
				}
				if (Best == INDEX_NONE)
				{
					Leftover.Append(Members);	// kein eigenes Fahrzeug mehr frei
					break;
				}
				Taken[Best] = true;
				const UMilVehicleDefinition* Definition = Vehicles[Best].Definition;
				for (int32 k = 0; k < Free[Best].Num() && !Members.IsEmpty(); )
				{
					const FMilVehicleSeatDef& SeatDef = Definition->Seats[Free[Best][k]];
					// Erster Soldat dieses Teilverbands, der diesen Sitz besetzen darf
					const int32 Who = Members.IndexOfByPredicate([&CanTake, &SeatDef](FMilUnitId U) { return CanTake(U, SeatDef); });
					if (Who == INDEX_NONE)
					{
						++k;
						continue;
					}
					OutAssignments.Add({ Members[Who], Best, Free[Best][k] });
					Members.RemoveAt(Who);
					Free[Best].RemoveAt(k);
				}
				if (!Free[Best].IsEmpty() && !Members.IsEmpty())
				{
					// Niemand aus diesem Teilverband darf die uebrigen Sitze besetzen
					Leftover.Append(Members);
					break;
				}
			}
			Members.Reset();
		}

		// Wer keinen Platz im eigenen Fahrzeug fand, nimmt irgendeinen freien Sitz (sonst bliebe er zurueck)
		for (const FMilUnitId Unit : Leftover)
		{
			bool bPlaced = false;
			for (int32 v = 0; v < Vehicles.Num() && !bPlaced; ++v)
			{
				for (int32 k = 0; k < Free[v].Num(); ++k)
				{
					if (CanTake(Unit, Vehicles[v].Definition->Seats[Free[v][k]]))
					{
						OutAssignments.Add({ Unit, v, Free[v][k] });
						Free[v].RemoveAt(k);
						bPlaced = true;
						break;
					}
				}
			}
		}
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
