#include "MilStructureParts.h"
#include "MilBuildingLayout.h"
#include "MilStructure.h"

namespace MilSim::Parts
{
	namespace
	{
		// Eine Oeffnung in einer Aussenwand, auf die Wandachse abgebildet
		struct FWallOpening
		{
			double Along = 0.0;		// Mitte entlang der Wand (lokal, cm)
			double Width = 0.0;
			double Bottom = 0.0;	// Unterkante ueber dem Geschossboden
			double Top = 0.0;
			bool bDoor = false;
			EMilOpeningState State = EMilOpeningState::Open;
		};

		// Aussenwand einer Seite: Laeuft entlang Achse, laesst die Oeffnungen frei und setzt Bruestung und Sturz.
		// Side: 0 = Sued (-Y), 1 = Nord (+Y), 2 = West (-X), 3 = Ost (+X)
		void AddWall(TArray<FPart>& Out, int32 Side, const FVector2D& HalfExtent, int32 Floor, float FloorHeight,
			TConstArrayView<FWallOpening> Openings)
		{
			const bool bAlongX = Side < 2;
			const double Length = 2.0 * (bAlongX ? HalfExtent.X : HalfExtent.Y);
			const double Fixed = Side == 0 ? -HalfExtent.Y : Side == 1 ? HalfExtent.Y : Side == 2 ? -HalfExtent.X : HalfExtent.X;
			const double Base = Floor * FloorHeight;
			const double Top = Base + FloorHeight;
			// Die Kantenlaengen unten stehen bereits in Weltachsen, deshalb bleibt die Drehung 0. Vor dem Spieltest
			// 2026-11-03 trug ein Wandstueck der Ost-/Westseite zusaetzlich Yaw 90; die Darstellung setzt die Groesse
			// aber im **lokalen** System (MilStructureActor::BuildParts), drehte sie also ein zweites Mal - die
			// Wandstuecke lagen quer zur Wand und ragten als "Balken" aus dem Gebaeude.
			const float Yaw = 0.f;

			auto Add = [&Out, bAlongX, Fixed, Yaw, Floor](double FromAlong, double ToAlong, double FromZ, double ToZ, EKind Kind)
			{
				if (ToAlong - FromAlong < 1.0 || ToZ - FromZ < 1.0)
				{
					return;
				}
				const double Mid = (FromAlong + ToAlong) * 0.5;
				const FVector Centre = bAlongX ? FVector(Mid, Fixed, (FromZ + ToZ) * 0.5) : FVector(Fixed, Mid, (FromZ + ToZ) * 0.5);
				const FVector Size = bAlongX ? FVector(ToAlong - FromAlong, WallThickness, ToZ - FromZ)
					: FVector(WallThickness, ToAlong - FromAlong, ToZ - FromZ);
				Out.Add({ Centre, Size, Yaw, 0.f, EMaterial::Plaster, Kind, Floor });
			};

			// Oeffnungen entlang der Wand sortieren
			TArray<FWallOpening> Sorted(Openings.GetData(), Openings.Num());
			Sorted.Sort([](const FWallOpening& A, const FWallOpening& B) { return A.Along < B.Along; });

			double Cursor = -Length * 0.5;
			for (const FWallOpening& Opening : Sorted)
			{
				const double Left = FMath::Max(Cursor, Opening.Along - Opening.Width * 0.5);
				const double Right = FMath::Min(Length * 0.5, Opening.Along + Opening.Width * 0.5);
				if (Right <= Left)
				{
					continue;	// liegt ausserhalb der Wand
				}
				Add(Cursor, Left, Base, Top, EKind::Wall);					// volles Stueck davor
				Add(Left, Right, Base, Base + Opening.Bottom, EKind::Sill);	// Bruestung unter dem Fenster
				Add(Left, Right, Base + Opening.Top, Top, EKind::Lintel);	// Sturz darueber
				// Fuellung der Oeffnung: dunkle Scheibe, Tuerblatt oder Bretter (verbarrikadiert); der Mauerbruch bleibt leer
				if (Opening.State != EMilOpeningState::Breached)
				{
					const FVector FillCentre = bAlongX
						? FVector((Left + Right) * 0.5, Fixed, Base + (Opening.Bottom + Opening.Top) * 0.5)
						: FVector(Fixed, (Left + Right) * 0.5, Base + (Opening.Bottom + Opening.Top) * 0.5);
					const double Thickness = Opening.State == EMilOpeningState::Barricaded ? WallThickness * 0.8 : WallThickness * 0.3;
					const FVector FillSize = bAlongX ? FVector(Right - Left, Thickness, Opening.Top - Opening.Bottom)
						: FVector(Thickness, Right - Left, Opening.Top - Opening.Bottom);
					const EMaterial Fill = Opening.State == EMilOpeningState::Barricaded ? EMaterial::Wood
						: Opening.bDoor ? EMaterial::Wood : EMaterial::Glass;
					Out.Add({ FillCentre, FillSize, Yaw, 0.f, Fill, EKind::Opening, Floor });
				}
				Cursor = Right;
			}
			Add(Cursor, Length * 0.5, Base, Top, EKind::Wall);	// Rest bis zur Ecke
		}
	}

	FLinearColor MaterialColor(EMaterial Material)
	{
		switch (Material)
		{
		case EMaterial::Plaster:	return FLinearColor(0.78f, 0.74f, 0.66f);
		case EMaterial::Concrete:	return FLinearColor(0.55f, 0.55f, 0.54f);
		case EMaterial::Brick:		return FLinearColor(0.50f, 0.26f, 0.19f);
		case EMaterial::Wood:		return FLinearColor(0.42f, 0.30f, 0.18f);
		case EMaterial::Earth:		return FLinearColor(0.35f, 0.28f, 0.18f);
		case EMaterial::Sandbag:	return FLinearColor(0.62f, 0.56f, 0.38f);
		case EMaterial::Glass:		return FLinearColor(0.06f, 0.08f, 0.11f);
		default:					return FLinearColor::White;
		}
	}

	void BuildBuilding(const UMilStructureDefinition& Definition, TArray<FPart>& OutParts, int32 StandingFloors)
	{
		static const FMilBuildingLayout Empty;
		const FMilBuildingLayout& Layout = Definition.Floors > 0 ? Definition.GetLayout() : Empty;
		BuildBuildingWithStates(Definition, Layout.Openings, TConstArrayView<EMilOpeningState>(), OutParts, StandingFloors);
	}

	void BuildBuildingWithStates(const UMilStructureDefinition& Definition, TConstArrayView<FMilBuildingOpening> Openings,
		TConstArrayView<EMilOpeningState> States, TArray<FPart>& OutParts, int32 StandingFloors)
	{
		OutParts.Reset();
		if (Definition.Floors <= 0 || Definition.FloorHeight <= 0.f)
		{
			return;	// kein Gebaeude: Mauer, Hecke, Bruecke bleiben der einfache Quader
		}
		const int32 Floors = StandingFloors < 0 ? Definition.Floors : FMath::Clamp(StandingFloors, 0, Definition.Floors);
		if (Floors <= 0)
		{
			return;
		}
		const FVector2D Half = Definition.HalfExtent;
		const float FloorHeight = Definition.FloorHeight;
		const FMilBuildingLayout& Layout = Definition.GetLayout();	// Raeume, Treppen

		for (int32 Floor = 0; Floor < Floors; ++Floor)
		{
			// Geschossdecke (das Erdgeschoss bekommt die Bodenplatte)
			OutParts.Add({ FVector(0.f, 0.f, Floor * FloorHeight + SlabThickness * 0.5f),
				FVector(Half.X * 2.f, Half.Y * 2.f, SlabThickness), 0.f, 0.f, EMaterial::Concrete, EKind::FloorSlab, Floor });

			// Oeffnungen dieses Geschosses auf die vier Seiten verteilen
			TArray<FWallOpening> PerSide[4];
			for (int32 Index = 0; Index < Openings.Num(); ++Index)
			{
				const FMilBuildingOpening& Opening = Openings[Index];
				if (Opening.Floor != Floor)
				{
					continue;
				}
				const EMilOpeningState State = States.IsValidIndex(Index) ? States[Index] : EMilOpeningState::Open;
				// Seite aus der Lage im Grundriss: die naechste Aussenwand gewinnt
				const double ToSouth = FMath::Abs(Opening.Position.Y + Half.Y);
				const double ToNorth = FMath::Abs(Opening.Position.Y - Half.Y);
				const double ToWest = FMath::Abs(Opening.Position.X + Half.X);
				const double ToEast = FMath::Abs(Opening.Position.X - Half.X);
				const double Nearest = FMath::Min(FMath::Min(ToSouth, ToNorth), FMath::Min(ToWest, ToEast));
				const int32 Side = Nearest == ToSouth ? 0 : Nearest == ToNorth ? 1 : Nearest == ToWest ? 2 : 3;
				const bool bDoor = Opening.Kind == EMilSlotKind::Door;
				const bool bBreach = State == EMilOpeningState::Breached;
				FWallOpening Entry;
				Entry.Along = Side < 2 ? Opening.Position.X : Opening.Position.Y;
				Entry.Width = bBreach ? BreachWidth : bDoor ? DoorWidth : WindowWidth;
				Entry.Bottom = bBreach || bDoor ? 0.0 : WindowSill;
				Entry.Top = bBreach ? BreachHeight : bDoor ? DoorHeight : WindowSill + WindowHeight;
				Entry.bDoor = bDoor;
				Entry.State = State;
				PerSide[Side].Add(Entry);
			}
			for (int32 Side = 0; Side < 4; ++Side)
			{
				AddWall(OutParts, Side, Half, Floor, FloorHeight, PerSide[Side]);
			}

			// Tueren dieses Geschosses zwischen zwei Raeumen; Eingaenge (RoomB = INDEX_NONE) stecken schon in der
			// Aussenwand. Vor dem Spieltest 2026-11-03 las die Zerlegung `Layout.Doors` gar nicht: die Wegfindung
			// ging durch die Tueren (MilEngineeringSubsystem, Raumgraph), zu sehen war an der Stelle aber Wand.
			TArray<FVector2D> InnerDoors;
			for (const FMilBuildingDoor& Door : Layout.Doors)
			{
				if (Door.RoomB == INDEX_NONE || !Layout.Rooms.IsValidIndex(Door.RoomA) || Layout.Rooms[Door.RoomA].Floor != Floor)
				{
					continue;
				}
				InnerDoors.Add(Door.Position);
			}

			// Innenwaende aus dem Grundriss: je Raum die vier Seiten, doppelte Waende zwischen Nachbarraeumen
			// werden ueber ein grobes Raster zusammengefasst. Tueren werden ausgespart wie an der Aussenwand:
			// Stueck davor, Sturz darueber, Stueck dahinter.
			TSet<uint64> Seen;
			auto AddInner = [&OutParts, &Seen, &InnerDoors, Floor, FloorHeight](const FVector2D& Centre, const FVector2D& Size)
			{
				const int64 Key = (static_cast<int64>(FMath::RoundToInt(Centre.X / 10.f)) & 0xFFFFF)
					| ((static_cast<int64>(FMath::RoundToInt(Centre.Y / 10.f)) & 0xFFFFF) << 20)
					| ((static_cast<int64>(FMath::RoundToInt(Size.X / 10.f)) & 0xFFFFF) << 40);
				bool bAlready = false;
				Seen.Add(static_cast<uint64>(Key), &bAlready);
				if (bAlready)
				{
					return;
				}
				const bool bAlongX = Size.X >= Size.Y;
				const double Length = bAlongX ? Size.X : Size.Y;
				const double Middle = bAlongX ? Centre.X : Centre.Y;	// Mitte entlang der Wand
				const double Fixed = bAlongX ? Centre.Y : Centre.X;		// Lage quer zur Wand
				const double Base = Floor * FloorHeight;

				auto Piece = [&OutParts, bAlongX, Fixed, &Size, Floor](double From, double To, double FromZ, double ToZ, EKind Kind)
				{
					if (To - From < 1.0 || ToZ - FromZ < 1.0)
					{
						return;
					}
					const double Mid = (From + To) * 0.5;
					const FVector C = bAlongX ? FVector(Mid, Fixed, (FromZ + ToZ) * 0.5) : FVector(Fixed, Mid, (FromZ + ToZ) * 0.5);
					const FVector S = bAlongX ? FVector(To - From, Size.Y, ToZ - FromZ) : FVector(Size.X, To - From, ToZ - FromZ);
					OutParts.Add({ C, S, 0.f, 0.f, EMaterial::Plaster, Kind, Floor });
				};

				// Tueren, die auf dieser Wand liegen, auf die Wandachse abbilden und sortieren
				TArray<double> Gaps;
				for (const FVector2D& Door : InnerDoors)
				{
					const double Across = bAlongX ? Door.Y : Door.X;
					if (FMath::Abs(Across - Fixed) > InnerWallThickness)
					{
						continue;	// liegt auf einer anderen Wand
					}
					Gaps.Add(bAlongX ? Door.X : Door.Y);
				}
				Gaps.Sort();

				double Cursor = Middle - Length * 0.5;
				for (const double Gap : Gaps)
				{
					const double Left = FMath::Max(Cursor, Gap - DoorWidth * 0.5);
					const double Right = FMath::Min(Middle + Length * 0.5, Gap + DoorWidth * 0.5);
					if (Right <= Left)
					{
						continue;	// Tuer liegt ausserhalb dieses Wandstuecks
					}
					Piece(Cursor, Left, Base, Base + FloorHeight, EKind::InnerWall);
					Piece(Left, Right, Base + DoorHeight, Base + FloorHeight, EKind::Lintel);	// Sturz ueber der Tuer
					Cursor = Right;
				}
				Piece(Cursor, Middle + Length * 0.5, Base, Base + FloorHeight, EKind::InnerWall);
			};
			for (const FMilBuildingRoom& Room : Layout.Rooms)
			{
				if (Room.Floor != Floor)
				{
					continue;
				}
				const FVector2D Size = Room.Max - Room.Min;
				const FVector2D C = Room.Center();
				AddInner(FVector2D(C.X, Room.Min.Y), FVector2D(Size.X, InnerWallThickness));
				AddInner(FVector2D(C.X, Room.Max.Y), FVector2D(Size.X, InnerWallThickness));
				AddInner(FVector2D(Room.Min.X, C.Y), FVector2D(InnerWallThickness, Size.Y));
				AddInner(FVector2D(Room.Max.X, C.Y), FVector2D(InnerWallThickness, Size.Y));
			}

			// Treppe im Treppenhaus: schraege Platte von Geschoss zu Geschoss (PLATZHALTER)
			for (const FMilBuildingStair& Stair : Layout.Stairs)
			{
				if (!Layout.Rooms.IsValidIndex(Stair.LowerRoom) || Layout.Rooms[Stair.LowerRoom].Floor != Floor)
				{
					continue;
				}
				const FMilBuildingRoom& Room = Layout.Rooms[Stair.LowerRoom];
				const FVector2D C = Room.Center();
				const FVector2D Size = Room.Max - Room.Min;
				const float Run = FMath::Max(150.f, static_cast<float>(FMath::Min(Size.X, Size.Y)) - 50.f);
				OutParts.Add({ FVector(C.X, C.Y, Floor * FloorHeight + FloorHeight * 0.5f),
					FVector(Run, 110.f, 20.f), 0.f, FMath::RadiansToDegrees(FMath::Atan2(FloorHeight, Run)),
					EMaterial::Concrete, EKind::Stair, Floor });
			}
		}

		// Dach: niedrige, schmale Gebaeude bekommen ein Satteldach aus zwei geneigten Platten (Haus, Scheune,
		// Kirche), hohe oder breite ein Flachdach (Wohnblock, Halle, Hochhaus)
		const float Eaves = Floors * FloorHeight;
		const float Narrow = static_cast<float>(FMath::Min(Half.X, Half.Y)) * 2.f;
		if (Narrow <= 1600.f && Definition.Floors <= 2)
		{
			const float Ridge = FMath::Clamp(Narrow * 0.35f, 150.f, 400.f);
			const float Slope = FMath::Sqrt(FMath::Square(Half.Y) + FMath::Square(Ridge));
			const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Ridge, Half.Y));
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const float Sign = Side == 0 ? -1.f : 1.f;
				// Die Platte liegt laengs X und faellt in Y ab: gekippt wird um die X-Achse (Roll), nicht um Y.
				// Vorzeichen: In Unreal dreht positiver Roll von +Y nach -Z. Die Platte auf der Seite +Y muss
				// also **positiv** gerollt werden, damit ihre aeussere Kante sinkt und die innere den First
				// bildet. Mit dem umgekehrten Vorzeichen stand das Dach auf dem Kopf - zwei nach aussen
				// ansteigende Platten, also ein V (Spieltest 2026-10-27). Geprueft in MilSim.Core.RoofGeometry.
				OutParts.Add({ FVector(0.f, Sign * Half.Y * 0.5f, Eaves + Ridge * 0.5f),
					FVector(Half.X * 2.f + 40.f, Slope, 15.f), 0.f, 0.f, EMaterial::Brick, EKind::Roof, Floors, Sign * Pitch });
			}
		}
		else
		{
			OutParts.Add({ FVector(0.f, 0.f, Eaves + SlabThickness * 0.5f),
				FVector(Half.X * 2.f + 20.f, Half.Y * 2.f + 20.f, SlabThickness), 0.f, 0.f, EMaterial::Concrete, EKind::Roof, Floors });
		}
	}

	void BuildPosition(const UMilStructureDefinition& Definition, TArray<FPart>& OutParts)
	{
		OutParts.Reset();
		if (Definition.Floors > 0 || !Definition.StructureType.IsValid())
		{
			return;	// Gebaeude bauen BuildBuilding, alles ohne Kennung bleibt der Quader
		}
		const FString Tag = Definition.StructureType.ToString();
		const FVector2D Half = Definition.HalfExtent;
		const float Height = FMath::Max(Definition.Height, 30.f);
		auto Add = [&OutParts](const FVector& Centre, const FVector& Size, EMaterial Material, EKind Kind)
		{
			OutParts.Add({ Centre, Size, 0.f, 0.f, Material, Kind, 0 });
		};

		if (Tag.EndsWith(TEXT("Foxhole")) || Tag.EndsWith(TEXT("Trench")))
		{
			// Mulde mit Aushub: Erdwall zur Feindseite (+X) und flacher Wall an den Flanken, Grabensohle dunkel
			const float Wall = Tag.EndsWith(TEXT("Trench")) ? 70.f : 60.f;
			Add(FVector(0.f, 0.f, 5.f), FVector(Half.X * 2.f, Half.Y * 2.f, 10.f), EMaterial::Earth, EKind::FloorSlab);
			Add(FVector(Half.X + 20.f, 0.f, Wall * 0.5f), FVector(80.f, Half.Y * 2.f + 60.f, Wall), EMaterial::Earth, EKind::Rampart);
			Add(FVector(-Half.X - 20.f, 0.f, Wall * 0.3f), FVector(60.f, Half.Y * 2.f, Wall * 0.6f), EMaterial::Earth, EKind::Rampart);
			Add(FVector(0.f, Half.Y + 20.f, Wall * 0.4f), FVector(Half.X * 2.f, 50.f, Wall * 0.8f), EMaterial::Earth, EKind::Rampart);
			Add(FVector(0.f, -Half.Y - 20.f, Wall * 0.4f), FVector(Half.X * 2.f, 50.f, Wall * 0.8f), EMaterial::Earth, EKind::Rampart);
			return;
		}
		if (Tag.EndsWith(TEXT("Sandbag")) || Tag.EndsWith(TEXT("MGNest")))
		{
			// Zwei Sandsackreihen nach vorn, an den Flanken je eine kurze
			const float Row = FMath::Max(Height, 60.f);
			Add(FVector(Half.X - 20.f, 0.f, Row * 0.5f), FVector(60.f, Half.Y * 2.f, Row), EMaterial::Sandbag, EKind::Rampart);
			Add(FVector(Half.X - 80.f, 0.f, Row * 0.3f), FVector(50.f, Half.Y * 2.f - 40.f, Row * 0.6f), EMaterial::Sandbag, EKind::Rampart);
			Add(FVector(0.f, Half.Y - 20.f, Row * 0.4f), FVector(Half.X, 50.f, Row * 0.8f), EMaterial::Sandbag, EKind::Rampart);
			Add(FVector(0.f, -Half.Y + 20.f, Row * 0.4f), FVector(Half.X, 50.f, Row * 0.8f), EMaterial::Sandbag, EKind::Rampart);
			return;
		}
		if (Tag.EndsWith(TEXT("Bunker")))
		{
			// Betonkoerper mit Schiessscharte nach vorn und Erdabdeckung
			constexpr float WallThick = 60.f;
			Add(FVector(0.f, 0.f, 10.f), FVector(Half.X * 2.f, Half.Y * 2.f, 20.f), EMaterial::Concrete, EKind::FloorSlab);
			// Rueckwand und Flanken geschlossen
			Add(FVector(-Half.X + WallThick * 0.5f, 0.f, Height * 0.5f), FVector(WallThick, Half.Y * 2.f, Height), EMaterial::Concrete, EKind::Wall);
			Add(FVector(0.f, Half.Y - WallThick * 0.5f, Height * 0.5f), FVector(Half.X * 2.f, WallThick, Height), EMaterial::Concrete, EKind::Wall);
			Add(FVector(0.f, -Half.Y + WallThick * 0.5f, Height * 0.5f), FVector(Half.X * 2.f, WallThick, Height), EMaterial::Concrete, EKind::Wall);
			// Vorderwand mit Scharte: unten und oben Beton, dazwischen offen
			const float SlitLow = Height * 0.45f, SlitHigh = Height * 0.65f;
			Add(FVector(Half.X - WallThick * 0.5f, 0.f, SlitLow * 0.5f), FVector(WallThick, Half.Y * 2.f, SlitLow), EMaterial::Concrete, EKind::Wall);
			Add(FVector(Half.X - WallThick * 0.5f, 0.f, (SlitHigh + Height) * 0.5f), FVector(WallThick, Half.Y * 2.f, Height - SlitHigh),
				EMaterial::Concrete, EKind::Wall);
			OutParts.Add({ FVector(Half.X - WallThick * 0.5f, 0.f, (SlitLow + SlitHigh) * 0.5f),
				FVector(WallThick * 0.4f, Half.Y * 1.2f, SlitHigh - SlitLow), 0.f, 0.f, EMaterial::Glass, EKind::Embrasure, 0 });
			// Decke und Erdabdeckung
			Add(FVector(0.f, 0.f, Height - 15.f), FVector(Half.X * 2.f, Half.Y * 2.f, 30.f), EMaterial::Concrete, EKind::Roof);
			Add(FVector(0.f, 0.f, Height + 20.f), FVector(Half.X * 2.f + 60.f, Half.Y * 2.f + 60.f, 40.f), EMaterial::Earth, EKind::Roof);
			return;
		}
		if (Tag.EndsWith(TEXT("Dugout")) || Tag.EndsWith(TEXT("Cave")))
		{
			// Unterstand und Hoehle am Graben (S-M7): gedeckter Raum mit einem Eingang nach hinten (-X).
			// Der Unterstand ist ausgebaut (Beton unter der Erde), die Hoehle nur gegraben.
			const bool bCave = Tag.EndsWith(TEXT("Cave"));
			const EMaterial Body = bCave ? EMaterial::Earth : EMaterial::Concrete;
			constexpr float Thick = 50.f;
			Add(FVector(0.f, 0.f, 10.f), FVector(Half.X * 2.f, Half.Y * 2.f, 20.f), Body, EKind::FloorSlab);
			Add(FVector(Half.X - Thick * 0.5f, 0.f, Height * 0.5f), FVector(Thick, Half.Y * 2.f, Height), Body, EKind::Wall);
			Add(FVector(0.f, Half.Y - Thick * 0.5f, Height * 0.5f), FVector(Half.X * 2.f, Thick, Height), Body, EKind::Wall);
			Add(FVector(0.f, -Half.Y + Thick * 0.5f, Height * 0.5f), FVector(Half.X * 2.f, Thick, Height), Body, EKind::Wall);
			// Rueckwand mit Eingang in der Mitte
			const float Gap = 120.f;
			const float Side = FMath::Max(Half.Y - Gap * 0.5f, 10.f);
			Add(FVector(-Half.X + Thick * 0.5f, (Half.Y + Gap * 0.5f) * 0.5f, Height * 0.5f), FVector(Thick, Side, Height), Body, EKind::Wall);
			Add(FVector(-Half.X + Thick * 0.5f, -(Half.Y + Gap * 0.5f) * 0.5f, Height * 0.5f), FVector(Thick, Side, Height), Body, EKind::Wall);
			// Decke und Erdabdeckung (die Hoehle liegt ganz unter der Erde)
			Add(FVector(0.f, 0.f, Height - 15.f), FVector(Half.X * 2.f, Half.Y * 2.f, 30.f), Body, EKind::Roof);
			Add(FVector(0.f, 0.f, Height + (bCave ? 40.f : 25.f)), FVector(Half.X * 2.f + 80.f, Half.Y * 2.f + 80.f, bCave ? 80.f : 50.f),
				EMaterial::Earth, EKind::Roof);
			return;
		}
		if (Tag.EndsWith(TEXT("Hedge")) || Tag.EndsWith(TEXT("Fence")) || Tag.EndsWith(TEXT("WallLow")) || Tag.EndsWith(TEXT("WallHigh"))
			|| Tag.EndsWith(TEXT("Barricade")))
		{
			// Umgebung (S-M8): Hecke, Zaun, Mauer und Barrikade aus gleichen Modulen statt eines Quaders -
			// mehrere Abschnitte entlang der Laenge, damit die Linie gegliedert wirkt
			const EMaterial Material = Tag.EndsWith(TEXT("Hedge")) ? EMaterial::Earth
				: Tag.EndsWith(TEXT("Fence")) || Tag.EndsWith(TEXT("Barricade")) ? EMaterial::Wood : EMaterial::Concrete;
			const float Length = Half.Y * 2.f;
			const int32 Count = FMath::Clamp(FMath::RoundToInt(Length / 250.f), 1, 12);
			const float Step = Length / Count;
			for (int32 k = 0; k < Count; ++k)
			{
				const float Y = -Half.Y + Step * (k + 0.5f);
				const float Wobble = (k % 2 == 0 ? 1.f : -1.f) * Half.X * 0.15f;	// leicht versetzt: keine Betonwand aus einem Guss
				Add(FVector(Wobble, Y, Height * 0.5f), FVector(Half.X * 2.f, Step * 0.92f, Height), Material, EKind::Rampart);
			}
			return;
		}
		if (Tag.EndsWith(TEXT("VehiclePit")))
		{
			// Wanne mit Rampe nach hinten: Fahrzeug steht tiefer, nur der Turm schaut heraus
			Add(FVector(0.f, 0.f, 5.f), FVector(Half.X * 2.f, Half.Y * 2.f, 10.f), EMaterial::Earth, EKind::FloorSlab);
			Add(FVector(Half.X, 0.f, Height * 0.5f), FVector(100.f, Half.Y * 2.f + 80.f, Height), EMaterial::Earth, EKind::Rampart);
			Add(FVector(0.f, Half.Y, Height * 0.5f), FVector(Half.X * 2.f, 80.f, Height), EMaterial::Earth, EKind::Rampart);
			Add(FVector(0.f, -Half.Y, Height * 0.5f), FVector(Half.X * 2.f, 80.f, Height), EMaterial::Earth, EKind::Rampart);
			return;
		}
	}
}
