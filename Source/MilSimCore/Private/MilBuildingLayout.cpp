#include "MilBuildingLayout.h"

int32 FMilBuildingLayout::RoomAt(int32 Floor, const FVector2D& Point) const
{
	for (int32 i = 0; i < Rooms.Num(); ++i)
	{
		if (Rooms[i].Floor == Floor && Rooms[i].Contains(Point))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void FMilBuildingLayout::GetNeighbors(int32 Room, TArray<int32>& Out) const
{
	Out.Reset();
	for (const FMilBuildingDoor& Door : Doors)
	{
		const int32 Other = Door.RoomA == Room ? Door.RoomB : Door.RoomB == Room ? Door.RoomA : INDEX_NONE;
		if (Other != INDEX_NONE)
		{
			Out.AddUnique(Other);
		}
	}
	for (const FMilBuildingStair& Stair : Stairs)
	{
		const int32 Other = Stair.LowerRoom == Room ? Stair.UpperRoom : Stair.UpperRoom == Room ? Stair.LowerRoom : INDEX_NONE;
		if (Other != INDEX_NONE)
		{
			Out.AddUnique(Other);
		}
	}
}

bool FMilBuildingLayout::IsEntranceRoom(int32 Room) const
{
	return Doors.ContainsByPredicate([Room](const FMilBuildingDoor& D) { return D.RoomA == Room && D.RoomB == INDEX_NONE; });
}

namespace MilSim::Building
{
	namespace
	{
		FMilStructureSlot MakeSlot(const FVector2D& Offset, float Yaw, int32 Floor, EMilSlotKind Kind)
		{
			FMilStructureSlot Slot;
			Slot.Offset = Offset;
			Slot.Yaw = Yaw;
			Slot.Floor = Floor;
			Slot.Kind = Kind;
			return Slot;
		}

		// Nach aussen zeigende Normale der Wand, auf der die Oeffnung liegt. Die Richtung Mitte -> Oeffnung
		// taugt dafuer nicht: Fuer eine Tuer nahe einer Ecke zeigt sie schraeg, und der Platz landet schief
		// neben der Tuer (Spieltest-Befund S4-3).
		FVector2D WallNormal(const FVector2D& Opening, const FVector2D& HalfExtent)
		{
			const double ToX = HalfExtent.X - FMath::Abs(Opening.X);
			const double ToY = HalfExtent.Y - FMath::Abs(Opening.Y);
			return ToX <= ToY ? FVector2D(Opening.X >= 0.f ? 1.f : -1.f, 0.f) : FVector2D(0.f, Opening.Y >= 0.f ? 1.f : -1.f);
		}

		// Count Positionen gleichmaessig auf einer Wand der Laenge Length, Abstand zu den Ecken (wie wall_positions im Inhaltsskript)
		void WallPositions(double Length, int32 Count, TArray<double>& Out)
		{
			Out.Reset();
			const double Step = Length / (Count + 1);
			for (int32 i = 0; i < Count; ++i)
			{
				Out.Add(-Length * 0.5 + Step * (i + 1));
			}
		}
	}

	void Generate(const FVector2D& HalfExtent, int32 Floors, TConstArrayView<FVector2D> Entrances, const FMilBuildingParams& Params, FMilBuildingLayout& Out)
	{
		Out = FMilBuildingLayout();
		Out.Floors = FMath::Max(1, Floors);
		const FVector2D Size = HalfExtent * 2.f;
		// Raster je Geschoss (hoechstens 8 x 8 Raeume)
		const int32 NX = Params.bOpenPlan ? 1 : FMath::Clamp(FMath::RoundToInt(Size.X / Params.RoomSize), 1, 8);
		const int32 NY = Params.bOpenPlan ? 1 : FMath::Clamp(FMath::RoundToInt(Size.Y / Params.RoomSize), 1, 8);
		const FVector2D Cell(Size.X / NX, Size.Y / NY);
		const bool bStairs = Out.Floors > 1 || Params.RoofSlots > 0;
		for (int32 Floor = 0; Floor < Out.Floors; ++Floor)
		{
			const int32 First = Out.Rooms.Num();
			for (int32 ix = 0; ix < NX; ++ix)
			{
				for (int32 iy = 0; iy < NY; ++iy)
				{
					FMilBuildingRoom& Room = Out.Rooms.AddDefaulted_GetRef();
					Room.Floor = Floor;
					Room.Min = -HalfExtent + FVector2D(Cell.X * ix, Cell.Y * iy);
					Room.Max = Room.Min + Cell;
					// Treppenhaus hinten links (bei Eingaengen vorn bzw. hinten bleibt der Eingangsraum frei, wenn moeglich)
					Room.bStairwell = bStairs && ix == 0 && iy == 0;
				}
			}
			// Tueren zwischen Nachbarraeumen (Wandmitte)
			for (int32 ix = 0; ix < NX; ++ix)
			{
				for (int32 iy = 0; iy < NY; ++iy)
				{
					const int32 Index = First + ix * NY + iy;
					const FMilBuildingRoom& Room = Out.Rooms[Index];
					if (ix + 1 < NX)
					{
						Out.Doors.Add({ Index, Index + NY, FVector2D(Room.Max.X, Room.Center().Y) });
					}
					if (iy + 1 < NY)
					{
						Out.Doors.Add({ Index, Index + 1, FVector2D(Room.Center().X, Room.Max.Y) });
					}
				}
			}
			if (Floor > 0 && bStairs)
			{
				Out.Stairs.Add({ First - NX * NY, First });
			}
		}
		if (Params.RoofSlots > 0)
		{
			Out.Stairs.Add({ (Out.Floors - 1) * NX * NY, INDEX_NONE });
		}

		// Eingaenge: Tuer nach aussen im Erdgeschoss, Oeffnung und Platz davor
		for (const FVector2D& Entrance : Entrances)
		{
			const FVector2D Inside(FMath::Clamp(Entrance.X, -HalfExtent.X + 1.f, HalfExtent.X - 1.f), FMath::Clamp(Entrance.Y, -HalfExtent.Y + 1.f, HalfExtent.Y - 1.f));
			const int32 Room = Out.RoomAt(0, Inside);
			if (Room == INDEX_NONE)
			{
				continue;
			}
			Out.Doors.Add({ Room, INDEX_NONE, Entrance });
			const FVector2D Normal = WallNormal(Entrance, HalfExtent);
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Normal.Y, Normal.X));
			Out.Openings.Add({ 0, Entrance, Yaw, EMilSlotKind::Door });
			Out.Slots.Add(MakeSlot(Entrance - Normal * DoorInset, Yaw, 0, EMilSlotKind::Door));
		}

		// Fenster: je Wand etwa alle WindowSpacing, hoechstens MaxWindowsPerFloor je Geschoss; nicht vor einer Tuer
		int32 PerX = FMath::Max(1, FMath::RoundToInt(Size.Y / Params.WindowSpacing)); // vorn/hinten (laengs Y)
		int32 PerY = FMath::Max(1, FMath::RoundToInt(Size.X / Params.WindowSpacing)); // links/rechts (laengs X)
		const int32 Total = 2 * PerX + 2 * PerY;
		if (Params.MaxWindowsPerFloor > 0 && Total > Params.MaxWindowsPerFloor)
		{
			const float Scale = static_cast<float>(Params.MaxWindowsPerFloor) / Total;
			PerX = FMath::Max(1, FMath::FloorToInt(PerX * Scale));
			PerY = FMath::Max(1, FMath::FloorToInt(PerY * Scale));
		}
		TArray<double> AlongY, AlongX;
		WallPositions(Size.Y, Params.MaxWindowsPerFloor > 0 ? PerX : 0, AlongY);
		WallPositions(Size.X, Params.MaxWindowsPerFloor > 0 ? PerY : 0, AlongX);
		auto AddWindow = [&](int32 Floor, const FVector2D& Wall, float Yaw)
		{
			if (Floor == 0 && Out.Openings.ContainsByPredicate([&](const FMilBuildingOpening& O) { return O.Kind == EMilSlotKind::Door && FVector2D::Distance(O.Position, Wall) < 150.f; }))
			{
				return;
			}
			const FVector2D Normal(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw)));
			Out.Openings.Add({ Floor, Wall, Yaw, EMilSlotKind::Window });
			Out.Slots.Add(MakeSlot(Wall - Normal * WindowInset, Yaw, Floor, EMilSlotKind::Window));
		};
		for (int32 Floor = 0; Floor < Out.Floors; ++Floor)
		{
			for (const double Y : AlongY)
			{
				AddWindow(Floor, FVector2D(HalfExtent.X, Y), 0.f);
				AddWindow(Floor, FVector2D(-HalfExtent.X, Y), 180.f);
			}
			for (const double X : AlongX)
			{
				AddWindow(Floor, FVector2D(X, HalfExtent.Y), 90.f);
				AddWindow(Floor, FVector2D(X, -HalfExtent.Y), -90.f);
			}
			// Innenplaetze in den Raeumen des Geschosses (reihum, Treppenhaus zuletzt)
			TArray<int32> FloorRooms;
			for (int32 i = 0; i < Out.Rooms.Num(); ++i)
			{
				if (Out.Rooms[i].Floor == Floor)
				{
					FloorRooms.Add(i);
				}
			}
			FloorRooms.StableSort([&](int32 A, int32 B) { return !Out.Rooms[A].bStairwell && Out.Rooms[B].bStairwell; });
			for (int32 k = 0; k < Params.InteriorPerFloor && !FloorRooms.IsEmpty(); ++k)
			{
				const FMilBuildingRoom& Room = Out.Rooms[FloorRooms[k % FloorRooms.Num()]];
				// mehrere Plaetze im selben Raum versetzt
				const int32 Round = k / FloorRooms.Num();
				const FVector2D Shift = Round == 0 ? FVector2D::ZeroVector : (Room.Max - Room.Min) * 0.25f * FVector2D(Round % 2 ? 1.f : -1.f, Round % 2 ? -1.f : 1.f);
				Out.Slots.Add(MakeSlot(Room.Center() + Shift, 0.f, Floor, EMilSlotKind::Interior));
			}
		}
		// Keller (S-M4): Plaetze unter dem Erdgeschoss - bester Schutz gegen Steilfeuer, kein Schussfeld.
		// Nur Gebaeude mit Innenplaetzen bekommen einen (eine Scheune hat keinen Keller).
		if (Params.InteriorPerFloor > 0 && Out.Floors > 0)
		{
			static const FVector2D Spots[4] = { FVector2D(0.3f, 0.3f), FVector2D(-0.3f, 0.3f), FVector2D(0.3f, -0.3f), FVector2D(-0.3f, -0.3f) };
			for (int32 i = 0; i < FMath::Min(Params.InteriorPerFloor, 4); ++i)
			{
				Out.Slots.Add(MakeSlot(Spots[i] * HalfExtent, 0.f, 0, EMilSlotKind::Basement));
			}
		}
		// Dach: Ecken nach innen versetzt, Blick nach aussen
		static const FVector2D Corners[4] = { FVector2D(1.f, 1.f), FVector2D(-1.f, -1.f), FVector2D(1.f, -1.f), FVector2D(-1.f, 1.f) };
		for (int32 i = 0; i < Params.RoofSlots; ++i)
		{
			const FVector2D C = Corners[i % 4];
			Out.Slots.Add(MakeSlot(C * HalfExtent * 0.7f, FMath::RadiansToDegrees(FMath::Atan2(C.Y, C.X)), Out.Floors, EMilSlotKind::Roof));
		}
	}

	bool Validate(const FMilBuildingLayout& Layout, const FVector2D& HalfExtent, FString* OutError)
	{
		auto Fail = [OutError](const FString& Message)
		{
			if (OutError)
			{
				*OutError = Message;
			}
			return false;
		};
		const double Footprint = 4.0 * HalfExtent.X * HalfExtent.Y;
		const FBox2D Bounds(-HalfExtent - FVector2D(1.f), HalfExtent + FVector2D(1.f));
		for (int32 Floor = 0; Floor < Layout.Floors; ++Floor)
		{
			double Area = 0.0;
			bool bStairwell = false;
			TArray<int32> FloorRooms;
			for (int32 i = 0; i < Layout.Rooms.Num(); ++i)
			{
				const FMilBuildingRoom& Room = Layout.Rooms[i];
				if (Room.Floor != Floor)
				{
					continue;
				}
				if (!Bounds.IsInside(Room.Min) || !Bounds.IsInside(Room.Max) || Room.Area() <= 0.0)
				{
					return Fail(FString::Printf(TEXT("Raum %d ausserhalb des Grundrisses"), i));
				}
				for (const int32 Other : FloorRooms)
				{
					const FMilBuildingRoom& O = Layout.Rooms[Other];
					if (Room.Min.X < O.Max.X - 1.f && O.Min.X < Room.Max.X - 1.f && Room.Min.Y < O.Max.Y - 1.f && O.Min.Y < Room.Max.Y - 1.f)
					{
						return Fail(FString::Printf(TEXT("Raeume %d und %d ueberlappen"), Other, i));
					}
				}
				FloorRooms.Add(i);
				Area += Room.Area();
				bStairwell |= Room.bStairwell;
			}
			if (FMath::Abs(Area - Footprint) > Footprint * 0.001)
			{
				return Fail(FString::Printf(TEXT("Geschoss %d: Raeume decken den Grundriss nicht (%.0f von %.0f)"), Floor, Area, Footprint));
			}
			if (Layout.Floors > 1 && !bStairwell)
			{
				return Fail(FString::Printf(TEXT("Geschoss %d ohne Treppenhaus"), Floor));
			}
		}
		// Erreichbarkeit vom Eingang
		TArray<int32> Open;
		TSet<int32> Seen;
		for (int32 i = 0; i < Layout.Rooms.Num(); ++i)
		{
			if (Layout.IsEntranceRoom(i))
			{
				Open.Add(i);
				Seen.Add(i);
			}
		}
		if (Open.IsEmpty())
		{
			return Fail(TEXT("kein Eingang"));
		}
		TArray<int32> Neighbors;
		while (!Open.IsEmpty())
		{
			const int32 Room = Open.Pop(EAllowShrinking::No);
			Layout.GetNeighbors(Room, Neighbors);
			for (const int32 N : Neighbors)
			{
				if (N != INDEX_NONE && !Seen.Contains(N))
				{
					Seen.Add(N);
					Open.Add(N);
				}
			}
		}
		if (Seen.Num() != Layout.Rooms.Num())
		{
			return Fail(FString::Printf(TEXT("%d von %d Raeumen erreichbar"), Seen.Num(), Layout.Rooms.Num()));
		}
		for (const FMilBuildingOpening& Opening : Layout.Openings)
		{
			const bool bOnWall = FMath::IsNearlyEqual(FMath::Abs(Opening.Position.X), HalfExtent.X, 1.f) || FMath::IsNearlyEqual(FMath::Abs(Opening.Position.Y), HalfExtent.Y, 1.f);
			if (!bOnWall || !Bounds.IsInside(Opening.Position) || Opening.Floor < 0 || Opening.Floor >= Layout.Floors)
			{
				return Fail(FString::Printf(TEXT("Oeffnung bei %s nicht auf einer Aussenwand"), *Opening.Position.ToString()));
			}
		}
		// Plaetze liegen im Grundriss (die Dachplaetze eingeschlossen); 1 cm Toleranz fuer das Runden
		const FBox2D SlotBounds(-HalfExtent - FVector2D(1.f), HalfExtent + FVector2D(1.f));
		for (const FMilStructureSlot& Slot : Layout.Slots)
		{
			if (!SlotBounds.IsInside(Slot.Offset) || Slot.Floor < 0 || Slot.Floor > Layout.Floors)
			{
				return Fail(FString::Printf(TEXT("Platz bei %s ausserhalb"), *Slot.Offset.ToString()));
			}
		}
		return true;
	}

	bool FindRoomPath(const FMilBuildingLayout& Layout, int32 From, int32 To, TArray<int32>& OutRooms)
	{
		OutRooms.Reset();
		if (!Layout.Rooms.IsValidIndex(From) || !Layout.Rooms.IsValidIndex(To))
		{
			return false;
		}
		TArray<int32> Previous;
		Previous.Init(INDEX_NONE - 1, Layout.Rooms.Num()); // INDEX_NONE - 1 = nicht besucht
		Previous[From] = INDEX_NONE;
		TArray<int32> Queue = { From };
		TArray<int32> Neighbors;
		for (int32 Head = 0; Head < Queue.Num() && Previous[To] == INDEX_NONE - 1; ++Head)
		{
			Layout.GetNeighbors(Queue[Head], Neighbors);
			for (const int32 N : Neighbors)
			{
				if (N != INDEX_NONE && Previous[N] == INDEX_NONE - 1)
				{
					Previous[N] = Queue[Head];
					Queue.Add(N);
				}
			}
		}
		if (From != To && Previous[To] == INDEX_NONE - 1)
		{
			return false;
		}
		for (int32 Room = To; Room != INDEX_NONE; Room = Previous[Room])
		{
			OutRooms.Insert(Room, 0);
		}
		return true;
	}
}
