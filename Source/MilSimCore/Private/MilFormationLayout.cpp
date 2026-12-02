#include "MilFormationLayout.h"
#include "Misc/ScopeExit.h"
#include "MilFormation.h"
#include "MilOrganizationModel.h"

namespace MilSim::Formation
{
	// Schwerpunkt (UT-M7): die ganze Reihe seitlich versetzen, nachdem die Plaetze stehen. So bleiben Form und
	// Abstaende, aber die Kraefte liegen auf einer Seite der Achse.
	static void ApplyFocus(const FMilFormationParams& Params, TArray<FVector2D>& Offsets)
	{
		if (FMath::IsNearlyZero(Params.FocusOffset) || Offsets.IsEmpty())
		{
			return;
		}
		float MinY = TNumericLimits<float>::Max(), MaxY = TNumericLimits<float>::Lowest();
		for (const FVector2D& Offset : Offsets)
		{
			MinY = FMath::Min(MinY, Offset.Y);
			MaxY = FMath::Max(MaxY, Offset.Y);
		}
		const float Shift = (MaxY - MinY) * Params.FocusOffset;
		for (FVector2D& Offset : Offsets)
		{
			Offset.Y += Shift;
		}
	}

	void FExtent::Include(const FVector2D& Point)
	{
		MinX = FMath::Min(MinX, static_cast<float>(Point.X));
		MaxX = FMath::Max(MaxX, static_cast<float>(Point.X));
		MinY = FMath::Min(MinY, static_cast<float>(Point.Y));
		MaxY = FMath::Max(MaxY, static_cast<float>(Point.Y));
	}

	void FExtent::Include(const FExtent& Other, const FVector2D& Offset)
	{
		Include(FVector2D(Other.MinX, Other.MinY) + Offset);
		Include(FVector2D(Other.MaxX, Other.MaxY) + Offset);
	}

	FVector RotateOffset(const FVector2D& Offset, float YawDegrees)
	{
		const float YawRad = FMath::DegreesToRadians(YawDegrees);
		const float C = FMath::Cos(YawRad), S = FMath::Sin(YawRad);
		// Vorne = (C, S), Rechts = (-S, C)
		return FVector(Offset.X * C - Offset.Y * S, Offset.X * S + Offset.Y * C, 0.f);
	}

	namespace
	{
		// Plaetze (Formationsrahmen) auf die Elemente verteilen: Element 0 (Fuehrer) auf LeaderSlot, die uebrigen der Reihe nach
		void AssignSlots(TConstArrayView<FVector2D> Slots, int32 LeaderSlot, TArray<FVector2D>& OutOffsets)
		{
			const FVector2D Origin = Slots[LeaderSlot];
			int32 Next = 0;
			for (int32 i = 0; i < OutOffsets.Num(); ++i)
			{
				if (i == 0)
				{
					OutOffsets[0] = FVector2D::ZeroVector;
					continue;
				}
				if (Next == LeaderSlot)
				{
					++Next;
				}
				OutOffsets[i] = Slots[Next++] - Origin;
			}
		}

		// Blickrichtung je Element aus der Lage der Plaetze (F-M1)
		void ComputeFacings(EMilFormationFacing Facing, TConstArrayView<FVector2D> Offsets, TArray<float>& OutFacings)
		{
			const int32 Num = Offsets.Num();
			OutFacings.Init(0.f, Num);
			if (Num <= 1 || Facing == EMilFormationFacing::Front)
			{
				return;
			}
			FVector2D Center = FVector2D::ZeroVector;
			for (const FVector2D& O : Offsets)
			{
				Center += O;
			}
			Center /= Num;
			int32 Front = 0, Back = 0, Left = 0, Right = 0;
			for (int32 i = 1; i < Num; ++i)
			{
				Front = Offsets[i].X > Offsets[Front].X + 1.f ? i : Front;
				Back = Offsets[i].X < Offsets[Back].X - 1.f ? i : Back;
				Left = Offsets[i].Y < Offsets[Left].Y - 1.f ? i : Left;
				Right = Offsets[i].Y > Offsets[Right].Y + 1.f ? i : Right;
			}
			for (int32 i = 0; i < Num; ++i)
			{
				const FVector2D Delta = Offsets[i] - Center;
				switch (Facing)
				{
				case EMilFormationFacing::Outward:
					OutFacings[i] = Delta.SizeSquared() > 1.f ? FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)) : 0.f;
					break;
				case EMilFormationFacing::Sectors:
					OutFacings[i] = i == Front ? 0.f : i == Back ? 180.f : (Delta.Y >= 0.f ? 90.f : -90.f);
					break;
				case EMilFormationFacing::Flanks:
					OutFacings[i] = i == Left ? -90.f : i == Right ? 90.f : 0.f;
					break;
				default:
					break;
				}
			}
		}

		void LayoutShape(const FMilFormationParams& Params, TConstArrayView<FExtent> Elements, TArray<FVector2D>& OutOffsets);
		bool LayoutOrderedSubunits(const FMilFormationParams& Params, TConstArrayView<FExtent> Elements, int32 FirstSubunit,
			TConstArrayView<bool> Rear,
			TArray<FVector2D>& OutOffsets);
	}

	void LayoutElements(const FMilFormationParams& Params, TConstArrayView<FExtent> Elements, TArray<FVector2D>& OutOffsets, TArray<float>* OutFacings,
		int32 FirstSubunit, TConstArrayView<bool> Rear)
	{
		if (LayoutOrderedSubunits(Params, Elements, FirstSubunit, Rear, OutOffsets))
		{
			if (OutFacings)
			{
				ComputeFacings(Params.Facing, OutOffsets, *OutFacings);
			}
			return;
		}
		LayoutShape(Params, Elements, OutOffsets);
		if (OutFacings)
		{
			ComputeFacings(Params.Facing, OutOffsets, *OutFacings);
		}
	}

	namespace
	{
	// Verbaende nebeneinander: Unterverbaende in ihrer Reihenfolge nebeneinander, Fuehrung und eigene Soldaten
	// dahinter in der Mitte. Liefert false, wenn die Form nicht passt (dann gilt die allgemeine Regel).
	bool LayoutOrderedSubunits(const FMilFormationParams& Params, TConstArrayView<FExtent> Elements, int32 FirstSubunit,
		TConstArrayView<bool> Rear, TArray<FVector2D>& OutOffsets)
	{
		const int32 Num = Elements.Num();
		if (!Params.bOrderedSubunits || Params.Shape != EMilFormationShape::Line || Params.bFlattenSubunits
			|| FirstSubunit == INDEX_NONE || FirstSubunit >= Num || Num <= 2)
		{
			return false;
		}
		OutOffsets.Reset(Num);
		OutOffsets.SetNumZeroed(Num);
		const float D = FMath::Max(Params.DepthSpacing, 200.f);

		// Aufstellung in zwei Linien (Vorgabe des Benutzers 2026-11-09): vordere Linie in der Reihenfolge der
		// Unterverbaende von links nach rechts, die hintere Linie geschlossen dahinter. Jeder Unterverband bleibt
		// ein Block - sein Inneres legt er selbst fest, hier wird nur der Block als Ganzes gesetzt. Deshalb kann
		// kein Zug auf zwei Linien verteilt werden.
		if (Rear.Num() == Num && Rear.Contains(true))
		{
			TArray<int32, TInlineAllocator<16>> Front, Back;
			for (int32 i = FirstSubunit; i < Num; ++i)
			{
				(Rear[i] ? Back : Front).Add(i);
			}
			if (!Front.IsEmpty())
			{
				auto PlaceRow = [&Elements, &OutOffsets](TConstArrayView<int32> Row, float X, float Gap)
				{
					float Total = 0.f;
					for (const int32 i : Row)
					{
						Total += Elements[i].MaxY - Elements[i].MinY;
					}
					Total += FMath::Max(0, Row.Num() - 1) * Gap;
					float RowCursor = -Total * 0.5f;
					for (const int32 i : Row)
					{
						OutOffsets[i] = FVector2D(X, RowCursor - Elements[i].MinY);
						RowCursor += Elements[i].MaxY - Elements[i].MinY + Gap;
					}
				};
				// Vordere Linie: Abstand wie in der einen Linie, die Gefechtsbreite gilt fuer die vordere Linie
				float FrontOwn = 0.f, FrontBack = 0.f, BackFront = 0.f;
				for (const int32 i : Front)
				{
					FrontOwn += Elements[i].MaxY - Elements[i].MinY;
					FrontBack = FMath::Min(FrontBack, Elements[i].MinX);
				}
				for (const int32 i : Back)
				{
					BackFront = FMath::Max(BackFront, Elements[i].MaxX);
				}
				float FrontGap = Params.Spacing;
				if (Params.TargetWidth > 0.f && Front.Num() > 1)
				{
					FrontGap = FMath::Clamp((Params.TargetWidth - FrontOwn) / (Front.Num() - 1), Params.Spacing * 0.25f, Params.Spacing * 8.f);
				}
				PlaceRow(Front, 0.f, FrontGap);
				// Eigene Soldaten (Gefechtsstand) wie bisher eine Tiefe hinter der vorderen Linie
				for (int32 i = 1; i < FirstSubunit; ++i)
				{
					const float Side = ((i % 2 == 1) ? 1.f : -1.f) * Params.Spacing * 0.5f * FMath::CeilToFloat(i * 0.5f);
					OutOffsets[i] = FVector2D(-D, Side);
				}
				if (FirstSubunit > 1)
				{
					FrontBack = FMath::Min(FrontBack, -D);
				}
				// Hintere Linie: ihre Vorderkante liegt einen Linienabstand hinter der Hinterkante der vorderen.
				// Der Abstand ist mindestens der seitliche Abstand der Unterverbaende - sonst stuenden die Linien
				// dichter hintereinander als die Zuege nebeneinander und waeren nicht als Linien zu erkennen.
				const float LineGap = FMath::Max(D, Params.Spacing);
				PlaceRow(Back, FrontBack - LineGap - BackFront, Params.Spacing);
				// Das Fuehrungselement bleibt der Ursprung des Rahmens, auch wenn es hinten steht
				if (FirstSubunit == 0)
				{
					const FVector2D Leader = OutOffsets[0];
					for (FVector2D& Offset : OutOffsets)
					{
						Offset -= Leader;
					}
				}
				ApplyFocus(Params, OutOffsets);
				return true;
			}
		}

		// Eigenbreite der Unterverbaende
		float Own = 0.f;
		for (int32 i = FirstSubunit; i < Num; ++i)
		{
			Own += Elements[i].MaxY - Elements[i].MinY;
		}
		// Abstand: aus der Gefechtsbreite des Auftrags, sonst der Abstand der Formation. Die Gefechtsbreite gilt
		// fuer die ganze Reihe - der Zwischenraum ist also die Breite abzueglich dessen, was die Unterverbaende
		// selbst einnehmen (nie weniger als ein Viertel des Formationsabstands, nie mehr als das Achtfache).
		const int32 Gaps = Num - FirstSubunit - 1;
		float S = Params.Spacing;
		if (Params.TargetWidth > 0.f && Gaps > 0)
		{
			S = FMath::Clamp((Params.TargetWidth - Own) / Gaps, Params.Spacing * 0.25f, Params.Spacing * 8.f);
		}
		float Width = Own + Gaps * S;
		float Cursor = -Width * 0.5f;
		for (int32 i = FirstSubunit; i < Num; ++i)
		{
			const float Size = Elements[i].MaxY - Elements[i].MinY;
			// Auf gleicher Hoehe wie die Fuehrung: nur die Reihenfolge aendert sich gegenueber der bisherigen
			// Linie (abwechselnd rechts/links), nicht die Lage der Reihe - sonst verschieben sich alle Verbaende.
			OutOffsets[i] = FVector2D(0.f, Cursor - Elements[i].MinY);
			Cursor += Size + S;
		}
		// Eigene Soldaten (Gefechtsstand, Versorgung) eine Tiefe hinter der Reihe, nebeneinander
		for (int32 i = 1; i < FirstSubunit; ++i)
		{
			const float Side = ((i % 2 == 1) ? 1.f : -1.f) * S * 0.5f * FMath::CeilToFloat(i * 0.5f);
			OutOffsets[i] = FVector2D(-D, Side);
		}
		ApplyFocus(Params, OutOffsets);	// Schwerpunkt (UT-M7)
		return true;
	}

	void LayoutShape(const FMilFormationParams& Params, TConstArrayView<FExtent> Elements, TArray<FVector2D>& OutOffsets)
	{
		const int32 Num = Elements.Num();
		OutOffsets.Reset(Num);
		OutOffsets.SetNumZeroed(Num);
		if (Num <= 1)
		{
			return;
		}
		ON_SCOPE_EXIT{ ApplyFocus(Params, OutOffsets); };
		const float S = Params.Spacing;
		const float D = Params.DepthSpacing;
		// Zellgroesse fuer Raster-/Ringformen: groesste Ausdehnung plus Abstand
		float MaxAbsX = 0.f, MaxAbsY = 0.f;
		for (const FExtent& E : Elements)
		{
			MaxAbsX = FMath::Max(MaxAbsX, E.MaxAbsX());
			MaxAbsY = FMath::Max(MaxAbsY, E.MaxAbsY());
		}
		const float CellY = 2.f * MaxAbsY + S;
		const float CellX = 2.f * MaxAbsX + D;
		TArray<FVector2D, TInlineAllocator<64>> Slots;

		switch (Params.Shape)
		{
		case EMilFormationShape::File:
		{
			// Hintereinander im Zickzack, Fuehrer nach dem ersten Drittel (Benutzer)
			for (int32 j = 0; j < Num; ++j)
			{
				Slots.Add(FVector2D(-j * CellX, (j % 2 == 0 ? -1.f : 1.f) * Params.Jitter));
			}
			AssignSlots(Slots, Num / 3, OutOffsets);
			return;
		}
		case EMilFormationShape::Cluster:
		{
			// Zwei versetzte Reihen, Fuehrer in der Mitte (Benutzer)
			const int32 Others = Num - 1;
			const int32 FrontCount = (Others + 1) / 2;
			const int32 BackCount = Others - FrontCount;
			Slots.Add(FVector2D::ZeroVector);
			for (int32 k = 0; k < FrontCount; ++k)
			{
				Slots.Add(FVector2D(0.5f * CellX, (k - (FrontCount - 1) * 0.5f) * CellY));
			}
			const float Stagger = BackCount == FrontCount ? 0.5f * CellY : 0.f;
			for (int32 k = 0; k < BackCount; ++k)
			{
				Slots.Add(FVector2D(-0.5f * CellX, (k - (BackCount - 1) * 0.5f) * CellY + Stagger));
			}
			AssignSlots(Slots, 0, OutOffsets);
			return;
		}
		case EMilFormationShape::Diamond:
		{
			// Ringe: vorne, rechts, links, hinten; ab dem zweiten Ring zuerst die Diagonalen
			const float Radius = FMath::Max(CellX, CellY);
			static const float FirstRing[] = { 0.f, 90.f, -90.f, 180.f };
			static const float OuterRing[] = { 45.f, -45.f, 135.f, -135.f, 0.f, 90.f, -90.f, 180.f };
			for (int32 j = 0; Slots.Num() < Num; ++j)
			{
				const int32 Ring = j < 4 ? 1 : 2 + (j - 4) / 8;
				const float Angle = j < 4 ? FirstRing[j] : OuterRing[(j - 4) % 8];
				const float Rad = FMath::DegreesToRadians(Angle);
				Slots.Add(FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * Radius * Ring);
			}
			AssignSlots(Slots, 0, OutOffsets);
			return;
		}
		case EMilFormationShape::Perimeter:
		{
			// Ring mit Blick nach aussen; ab 5 Elementen steht der Fuehrer in der Mitte
			const bool bLeaderCenter = Num >= 5;
			const int32 OnRing = bLeaderCenter ? Num - 1 : Num;
			const float Cell = FMath::Max(CellX, CellY);
			const float Radius = FMath::Max(Cell, OnRing * Cell / (2.f * UE_PI));
			if (bLeaderCenter)
			{
				Slots.Add(FVector2D::ZeroVector);
			}
			for (int32 k = 0; k < OnRing; ++k)
			{
				const float Rad = 2.f * UE_PI * k / OnRing;
				Slots.Add(FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * Radius);
			}
			AssignSlots(Slots, 0, OutOffsets);
			return;
		}
		case EMilFormationShape::FileBlock:
		{
			// Fuehrer vorne, dahinter Reihen zu Columns (Zug-Kolonne 3 x n)
			const int32 Columns = Params.Columns > 0 ? Params.Columns : 3;
			Slots.Add(FVector2D::ZeroVector);
			for (int32 i = 1; i < Num; ++i)
			{
				const int32 Row = (i - 1) / Columns;
				const int32 Col = (i - 1) % Columns;
				const int32 InRow = FMath::Min(Columns, Num - 1 - Row * Columns);
				Slots.Add(FVector2D(-(Row + 1) * CellX, (Col - (InRow - 1) * 0.5f) * CellY));
			}
			AssignSlots(Slots, 0, OutOffsets);
			return;
		}
		case EMilFormationShape::Dispersed:
		{
			// Raster mit reproduzierbarem Versatz (Startwert je Verband), Fuehrer vorne Mitte
			const FBlockLayout Layout = ComputeBlockLayout(Num);
			FRandomStream Random(static_cast<int32>(Params.Seed));
			for (int32 Row = 0; Row < Layout.Rows && Slots.Num() < Num; ++Row)
			{
				const int32 InRow = FMath::Min(Layout.Columns, Num - Row * Layout.Columns);
				for (int32 Col = 0; Col < InRow; ++Col)
				{
					const FVector2D Jitter(Random.FRandRange(-Params.Jitter, Params.Jitter), Random.FRandRange(-Params.Jitter, Params.Jitter));
					Slots.Add(FVector2D(-Row * CellX, (Col - (InRow - 1) * 0.5f) * CellY) + Jitter);
				}
			}
			AssignSlots(Slots, (FMath::Min(Layout.Columns, Num) - 1) / 2, OutOffsets);
			return;
		}
		default:
			break;
		}

		switch (Params.Shape)
		{
		case EMilFormationShape::Line:
		case EMilFormationShape::Wedge:
		{
			// Seitlich abwechselnd rechts/links, Raender halten den Abstand S ein
			float RightEdge = Elements[0].MaxY;
			float LeftEdge = Elements[0].MinY;
			for (int32 i = 1; i < Num; ++i)
			{
				float Y;
				if (i % 2 == 1)
				{
					Y = RightEdge + S - Elements[i].MinY;
					RightEdge = Y + Elements[i].MaxY;
				}
				else
				{
					Y = LeftEdge - S - Elements[i].MaxY;
					LeftEdge = Y + Elements[i].MinY;
				}
				// Keil: je Seitenabstand S eine Tiefe D nach hinten
				const float X = Params.Shape == EMilFormationShape::Wedge ? -FMath::Abs(Y) / S * D : 0.f;
				OutOffsets[i] = FVector2D(X, Y);
			}
			break;
		}
		case EMilFormationShape::Column:
		{
			float BackEdge = Elements[0].MinX;
			for (int32 i = 1; i < Num; ++i)
			{
				const float X = BackEdge - D - Elements[i].MaxX;
				BackEdge = X + Elements[i].MinX;
				OutOffsets[i] = FVector2D(X, 0.f);
			}
			break;
		}
		case EMilFormationShape::EchelonLeft:
		case EMilFormationShape::EchelonRight:
		{
			// Staffel: jedes Element seitlich (Raender halten S) und um D nach hinten versetzt
			const float Side = Params.Shape == EMilFormationShape::EchelonRight ? 1.f : -1.f;
			float Edge = Side > 0.f ? Elements[0].MaxY : Elements[0].MinY;
			float BackEdge = Elements[0].MinX;
			for (int32 i = 1; i < Num; ++i)
			{
				const float Y = Side > 0.f ? Edge + S - Elements[i].MinY : Edge - S - Elements[i].MaxY;
				Edge = Y + (Side > 0.f ? Elements[i].MaxY : Elements[i].MinY);
				const float X = BackEdge - D - Elements[i].MaxX;
				BackEdge = X + Elements[i].MinX;
				OutOffsets[i] = FVector2D(X, Y);
			}
			break;
		}
		case EMilFormationShape::DoubleColumn:
		{
			// Fuehrer vorne Mitte, dahinter Paare (links, rechts) in Reihen
			for (int32 i = 1; i < Num; ++i)
			{
				const int32 Row = (i - 1) / 2;
				const float Y = ((i - 1) % 2 == 0 ? -0.5f : 0.5f) * CellY;
				OutOffsets[i] = FVector2D(-(Row + 1) * CellX, Y);
			}
			break;
		}
		case EMilFormationShape::Block:
		{
			const FBlockLayout Layout = ComputeBlockLayout(Num);

			// Rasterplaetze: vorne zuerst, seitlich zentriert
			TArray<FVector2D> Cells;
			for (int32 Row = 0; Row < Layout.Rows; ++Row)
			{
				const int32 InRow = FMath::Min(Layout.Columns, Num - Row * Layout.Columns);
				for (int32 Col = 0; Col < InRow; ++Col)
				{
					Cells.Add(FVector2D(-Row * CellX, (Col - (InRow - 1) * 0.5f) * CellY));
				}
			}
			// Fuehrer auf den vorderen mittleren Platz, uebrige Elemente der Reihe nach
			const int32 LeaderCell = (FMath::Min(Layout.Columns, Num) - 1) / 2;
			const FVector2D Origin = Cells[LeaderCell];
			int32 Next = 0;
			for (int32 i = 1; i < Num; ++i)
			{
				if (Next == LeaderCell)
				{
					++Next;
				}
				OutOffsets[i] = Cells[Next++] - Origin;
			}
			break;
		}
		default:
			break;
		}
	}
	}

	FMilUnitId FindAnchorUnit(const FMilOrganizationModel& Model, FMilOrgId Org, FUnitFilter IsAvailable)
	{
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node)
		{
			return FMilUnitId();
		}
		if (Node->Commander.IsValid() && Node->Units.Contains(Node->Commander) && IsAvailable(Node->Commander))
		{
			return Node->Commander;
		}
		for (const FMilUnitId Unit : Node->Units)
		{
			if (IsAvailable(Unit))
			{
				return Unit;
			}
		}
		for (const FMilOrgId Child : Node->Children)
		{
			if (Model.FindOrg(Child)->bIndependent)
			{
				continue;
			}
			const FMilUnitId ChildAnchor = FindAnchorUnit(Model, Child, IsAvailable);
			if (ChildAnchor.IsValid())
			{
				return ChildAnchor;
			}
		}
		return FMilUnitId();
	}

	namespace
	{
		struct FElement
		{
			FMilUnitId Unit;	// gesetzt bei Einzel-Einheit
			FMilOrgId Org;		// gesetzt bei Untereinheit
			FMilUnitId Anchor;	// Anker des Elements (Einheit selbst bzw. Anker der Untereinheit)
			FVector2D Offset = FVector2D::ZeroVector;
			float Facing = 0.f;	// Blickrichtung im Stand relativ zur Front (nur Einzel-Einheiten, F-M1)
		};

		struct FOrgLayout
		{
			FMilUnitId Anchor;
			FExtent Extent;
			TArray<FElement> Elements;	// [0] = Fuehrungselement (Anker selbst bzw. Untereinheit mit dem Anker)
		};

		class FLayoutBuilder
		{
		public:
			FLayoutBuilder(const FMilOrganizationModel& InModel, FParamsLookup InParams, FUnitFilter InFilter, const FPoseLookup* InPoses = nullptr)
				: Model(InModel), Params(InParams), IsAvailable(InFilter), Poses(InPoses) {}

			// Nachordnung: Untereinheiten zuerst, dann eigene Anordnung
			const FOrgLayout* Build(FMilOrgId Org)
			{
				if (const FOrgLayout* Cached = Layouts.Find(Org))
				{
					return Cached;
				}
				const FMilOrgNode* Node = Model.FindOrg(Org);
				if (!Node)
				{
					return nullptr;
				}

				FOrgLayout Layout;
				Layout.Anchor = FindAnchorUnit(Model, Org, IsAvailable);
				if (!Layout.Anchor.IsValid())
				{
					return &Layouts.Add(Org, MoveTemp(Layout)); // keine verfuegbaren Einheiten
				}

				TArray<FElement> Elements;
				TArray<FExtent> Extents;
				int32 LeaderElement = INDEX_NONE;
				const FMilFormationParams OrgParams = Params(Org);

				if (OrgParams.bFlattenSubunits)
				{
					// Untereinheiten aufloesen (F-M1): alle Einheiten des Teilbaums als Einzel-Elemente
					TArray<FMilUnitId> Units;
					CollectFlatUnits(Org, Units);
					const FMilUnitId Deputy = FindDeputy(*Node, Layout.Anchor);
					for (const FMilUnitId Unit : Units)
					{
						if (Unit == Deputy)
						{
							continue;
						}
						if (Unit == Layout.Anchor)
						{
							LeaderElement = Elements.Num();
						}
						Elements.Add({ Unit, FMilOrgId(), Unit });
						Extents.AddDefaulted();
					}
					if (Deputy.IsValid())
					{
						Elements.Add({ Deputy, FMilOrgId(), Deputy }); // Stellvertreter zuletzt (Schuetzenreihe: hinten)
						Extents.AddDefaulted();
					}
				}
				for (const FMilUnitId Unit : OrgParams.bFlattenSubunits ? TArrayView<const FMilUnitId>() : TArrayView<const FMilUnitId>(Node->Units))
				{
					if (!IsAvailable(Unit))
					{
						continue;
					}
					if (Unit == Layout.Anchor)
					{
						LeaderElement = Elements.Num();
					}
					Elements.Add({ Unit, FMilOrgId(), Unit });
					Extents.AddDefaulted();
				}
				for (const FMilOrgId Child : OrgParams.bFlattenSubunits ? TArrayView<const FMilOrgId>() : TArrayView<const FMilOrgId>(Node->Children))
				{
					if (Model.FindOrg(Child)->bIndependent)
					{
						continue; // eigene Wurzel, siehe BuildFollowAssignments
					}
					const FOrgLayout* ChildLayout = Build(Child);
					if (!ChildLayout || !ChildLayout->Anchor.IsValid())
					{
						continue;
					}
					if (ChildLayout->Anchor == Layout.Anchor)
					{
						LeaderElement = Elements.Num();
					}
					Elements.Add({ FMilUnitId(), Child, ChildLayout->Anchor });
					Extents.Add(ChildLayout->Extent);
				}

				// Fuehrungselement nach vorne (Index 0)
				check(LeaderElement != INDEX_NONE);
				if (LeaderElement != 0)
				{
					Elements.Swap(0, LeaderElement);
					Extents.Swap(0, LeaderElement);
				}

				TArray<FVector2D> Offsets;
				TArray<float> Facings;
				// Erstes Element, das ein Unterverband ist (eigene Soldaten stehen davor). Danach richtet sich,
				// ob die Reihe geordnet aufgebaut wird (Spieltest 2026-10-25: ein Zug stand an zwei Stellen).
				int32 FirstSubunit = INDEX_NONE;
				for (int32 i = 0; i < Elements.Num(); ++i)
				{
					if (Elements[i].Org.IsValid())
					{
						FirstSubunit = i;
						break;
					}
				}
				const bool bOrdered = OrgParams.bOrderedSubunits && FirstSubunit != INDEX_NONE && !OrgParams.bFlattenSubunits
					&& OrgParams.Shape == EMilFormationShape::Line && Elements.Num() > 2;
				// Aufstellung in zwei Linien: welche Elemente hinten stehen, kommt als Liste von Unterverbaenden
				TArray<bool> Rear;
				if (bOrdered && (!OrgParams.RearSubunits.IsEmpty() || OrgParams.bLeaderSubunitRear))
				{
					Rear.SetNumZeroed(Elements.Num());
					for (int32 i = 0; i < Elements.Num(); ++i)
					{
						Rear[i] = Elements[i].Org.IsValid()
							&& (OrgParams.RearSubunits.Contains(Elements[i].Org) || (i == 0 && OrgParams.bLeaderSubunitRear));
					}
				}
				LayoutElements(OrgParams, Extents, Offsets, &Facings, FirstSubunit, Rear);
				if (Poses && !bOrdered)
				{
					// Stellvertreter der Schuetzenreihe bleibt hinten (nicht nach Lage tauschen)
					const bool bPinLast = OrgParams.bFlattenSubunits && OrgParams.Shape == EMilFormationShape::File && FindDeputy(*Node, Layout.Anchor).IsValid();
					AssignByPose(Layout.Anchor, Elements, Extents, Offsets, Facings, bPinLast);
					// Geordnete Reihe: die Lage darf die Reihenfolge der Unterverbaende nicht vertauschen
				}
				for (int32 i = 0; i < Elements.Num(); ++i)
				{
					Elements[i].Offset = Offsets[i];
					Elements[i].Facing = Elements[i].Unit.IsValid() && i > 0 ? Facings[i] : 0.f;
					Layout.Extent.Include(Extents[i], Offsets[i]);
				}
				Layout.Elements = MoveTemp(Elements);
				return &Layouts.Add(Org, MoveTemp(Layout));
			}

			// Vorordnung: Anker vor Folgern
			void EmitAssignments(FMilOrgId Org, TArray<FFollowAssignment>& Out)
			{
				const FOrgLayout* Layout = Layouts.Find(Org);
				if (!Layout || !Layout->Anchor.IsValid())
				{
					return;
				}
				for (const FElement& Element : Layout->Elements)
				{
					if (Element.Anchor != Layout->Anchor)
					{
						Out.Add({ Element.Anchor, Layout->Anchor, Element.Offset, Element.Facing });
					}
					if (Element.Org.IsValid())
					{
						EmitAssignments(Element.Org, Out);
					}
				}
			}

			// Sollversaetze aller Einheiten relativ zum Anker von Org
			void CollectUnitOffsets(FMilOrgId Org, const FVector2D& Base, TArray<TPair<FMilUnitId, FVector2D>>& Out, TArray<float>& OutFacings)
			{
				const FOrgLayout* Layout = Layouts.Find(Org);
				if (!Layout || !Layout->Anchor.IsValid())
				{
					return;
				}
				for (const FElement& Element : Layout->Elements)
				{
					if (Element.Unit.IsValid())
					{
						Out.Add({ Element.Unit, Base + Element.Offset });
						OutFacings.Add(Element.Facing);
					}
					else
					{
						CollectUnitOffsets(Element.Org, Base + Element.Offset, Out, OutFacings);
					}
				}
			}

		private:
			// Alle verfuegbaren Einheiten des Teilbaums (ohne selbststaendige Unterverbaende), eigene Einheiten zuerst
			void CollectFlatUnits(FMilOrgId Org, TArray<FMilUnitId>& Out) const
			{
				const FMilOrgNode* Node = Model.FindOrg(Org);
				if (!Node)
				{
					return;
				}
				for (const FMilUnitId Unit : Node->Units)
				{
					if (IsAvailable(Unit))
					{
						Out.Add(Unit);
					}
				}
				for (const FMilOrgId Child : Node->Children)
				{
					const FMilOrgNode* ChildNode = Model.FindOrg(Child);
					if (ChildNode && !ChildNode->bIndependent)
					{
						CollectFlatUnits(Child, Out);
					}
				}
			}

			// Stellvertreter: Fuehrer der letzten eingegliederten Untereinheit (verfuegbar, nicht der Anker)
			FMilUnitId FindDeputy(const FMilOrgNode& Node, FMilUnitId Anchor) const
			{
				for (int32 c = Node.Children.Num() - 1; c >= 0; --c)
				{
					const FMilOrgNode* Child = Model.FindOrg(Node.Children[c]);
					if (!Child || Child->bIndependent)
					{
						continue;
					}
					const FMilUnitId Leader = FindAnchorUnit(Model, Node.Children[c], IsAvailable);
					return Leader != Anchor ? Leader : FMilUnitId();
				}
				return FMilUnitId();
			}

			// Plaetze innerhalb von Gruppen gleicher Ausdehnung nach aktueller Lage zuordnen (ohne Fuehrungselement)
			void AssignByPose(FMilUnitId Anchor, const TArray<FElement>& Elements, const TArray<FExtent>& Extents, TArray<FVector2D>& InOutOffsets,
				TArray<float>& InOutFacings, bool bPinLast) const
			{
				FVector2D AnchorLocation;
				float AnchorYaw = 0.f;
				if (!(*Poses)(Anchor, AnchorLocation, AnchorYaw))
				{
					return;
				}
				const FVector2D Forward = FVector2D(FMath::Cos(FMath::DegreesToRadians(AnchorYaw)), FMath::Sin(FMath::DegreesToRadians(AnchorYaw)));
				const FVector2D Right(-Forward.Y, Forward.X);
				auto SameExtent = [](const FExtent& A, const FExtent& B)
				{
					return FMath::IsNearlyEqual(A.MinX, B.MinX, 1.f) && FMath::IsNearlyEqual(A.MaxX, B.MaxX, 1.f)
						&& FMath::IsNearlyEqual(A.MinY, B.MinY, 1.f) && FMath::IsNearlyEqual(A.MaxY, B.MaxY, 1.f);
				};
				TArray<bool> Done;
				Done.Init(false, Elements.Num());
				if (bPinLast)
				{
					Done.Last() = true;
				}
				for (int32 i = 1; i < Elements.Num(); ++i)
				{
					if (Done[i])
					{
						continue;
					}
					// Gruppe gleicher Ausdehnung
					TArray<int32> Group;
					for (int32 j = i; j < Elements.Num(); ++j)
					{
						if (!Done[j] && SameExtent(Extents[i], Extents[j]))
						{
							Group.Add(j);
							Done[j] = true;
						}
					}
					if (Group.Num() < 2)
					{
						continue;
					}
					TArray<FVector2D> Positions, Slots;
					TArray<float> SlotFacings;
					bool bAllKnown = true;
					for (const int32 Index : Group)
					{
						FVector2D Location;
						float Yaw;
						if (!(*Poses)(Elements[Index].Anchor, Location, Yaw))
						{
							bAllKnown = false;
							break;
						}
						const FVector2D Delta = Location - AnchorLocation;
						Positions.Add(FVector2D(FVector2D::DotProduct(Delta, Forward), FVector2D::DotProduct(Delta, Right)));
						Slots.Add(InOutOffsets[Index]);
						SlotFacings.Add(InOutFacings[Index]);
					}
					if (!bAllKnown)
					{
						continue;
					}
					TArray<int32> SlotOfElement;
					AssignNearestSlots(Positions, Slots, SlotOfElement);
					for (int32 k = 0; k < Group.Num(); ++k)
					{
						InOutOffsets[Group[k]] = Slots[SlotOfElement[k]];
						InOutFacings[Group[k]] = SlotFacings[SlotOfElement[k]];
					}
				}
			}

			const FMilOrganizationModel& Model;
			FParamsLookup Params;
			FUnitFilter IsAvailable;
			const FPoseLookup* Poses = nullptr;
			TMap<FMilOrgId, FOrgLayout> Layouts;
		};
	}

	namespace
	{
		// Formations-Wurzeln: oberste Verbaende und selbststaendig handelnde Unterverbaende (Vorordnung)
		void CollectFormationRoots(const FMilOrganizationModel& Model, FMilOrgId Org, bool bIsRoot, TArray<FMilOrgId>& OutRoots)
		{
			const FMilOrgNode* Node = Model.FindOrg(Org);
			if (!Node)
			{
				return;
			}
			if (bIsRoot || Node->bIndependent)
			{
				OutRoots.Add(Org);
			}
			for (const FMilOrgId Child : Node->Children)
			{
				CollectFormationRoots(Model, Child, false, OutRoots);
			}
		}
	}

	void BuildFollowAssignmentsImpl(const FMilOrganizationModel& Model, FParamsLookup Params, FUnitFilter IsAvailable, const FPoseLookup* Poses, TArray<FFollowAssignment>& OutAssignments,
		const TSet<FMilOrgId>* OnlyTopRoots = nullptr);

	void AssignNearestSlots(TConstArrayView<FVector2D> ElementPositions, TConstArrayView<FVector2D> Slots, TArray<int32>& OutSlotOfElement)
	{
		const int32 Num = FMath::Min(ElementPositions.Num(), Slots.Num());
		OutSlotOfElement.Init(INDEX_NONE, ElementPositions.Num());
		struct FPair { double DistSq; int32 Element; int32 Slot; };
		TArray<FPair> Pairs;
		Pairs.Reserve(Num * Num);
		for (int32 e = 0; e < Num; ++e)
		{
			for (int32 s = 0; s < Num; ++s)
			{
				Pairs.Add({ FVector2D::DistSquared(ElementPositions[e], Slots[s]), e, s });
			}
		}
		Pairs.Sort([](const FPair& A, const FPair& B)
		{
			return A.DistSq != B.DistSq ? A.DistSq < B.DistSq : (A.Element != B.Element ? A.Element < B.Element : A.Slot < B.Slot);
		});
		TArray<bool> SlotUsed;
		SlotUsed.Init(false, Num);
		int32 Assigned = 0;
		for (const FPair& Pair : Pairs)
		{
			if (OutSlotOfElement[Pair.Element] != INDEX_NONE || SlotUsed[Pair.Slot])
			{
				continue;
			}
			OutSlotOfElement[Pair.Element] = Pair.Slot;
			SlotUsed[Pair.Slot] = true;
			if (++Assigned == Num)
			{
				break;
			}
		}
		// Verbesserung (K-M2): Paare tauschen, wenn die Summe der Wege kuerzer wird - gekreuzte Wege verschwinden dabei
		// (Dreiecksungleichung); begrenzte Durchlaeufe, deterministische Reihenfolge
		auto Dist = [&](int32 e, int32 s) { return FVector2D::Distance(ElementPositions[e], Slots[s]); };
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			bool bImproved = false;
			for (int32 a = 0; a < Num; ++a)
			{
				for (int32 b = a + 1; b < Num; ++b)
				{
					const int32 Sa = OutSlotOfElement[a], Sb = OutSlotOfElement[b];
					if (Sa == INDEX_NONE || Sb == INDEX_NONE)
					{
						continue;
					}
					if (Dist(a, Sb) + Dist(b, Sa) < Dist(a, Sa) + Dist(b, Sb) - 1.0)
					{
						OutSlotOfElement[a] = Sb;
						OutSlotOfElement[b] = Sa;
						bImproved = true;
					}
				}
			}
			if (!bImproved)
			{
				break;
			}
		}
	}

	void BuildFollowAssignments(const FMilOrganizationModel& Model, FParamsLookup Params, FUnitFilter IsAvailable, TArray<FFollowAssignment>& OutAssignments)
	{
		BuildFollowAssignmentsImpl(Model, Params, IsAvailable, nullptr, OutAssignments);
	}

	void BuildFollowAssignments(const FMilOrganizationModel& Model, FParamsLookup Params, FUnitFilter IsAvailable, FPoseLookup Poses, TArray<FFollowAssignment>& OutAssignments)
	{
		BuildFollowAssignmentsImpl(Model, Params, IsAvailable, &Poses, OutAssignments);
	}

	void BuildFollowAssignmentsForRoots(const FMilOrganizationModel& Model, FParamsLookup Params, FUnitFilter IsAvailable, FPoseLookup Poses,
		TConstArrayView<FMilOrgId> TopRoots, TArray<FFollowAssignment>& OutAssignments)
	{
		const TSet<FMilOrgId> Only(TopRoots);
		BuildFollowAssignmentsImpl(Model, Params, IsAvailable, &Poses, OutAssignments, &Only);
	}

	void BuildFollowAssignmentsImpl(const FMilOrganizationModel& Model, FParamsLookup Params, FUnitFilter IsAvailable, const FPoseLookup* Poses, TArray<FFollowAssignment>& OutAssignments,
		const TSet<FMilOrgId>* OnlyTopRoots)
	{
		OutAssignments.Reset();
		FLayoutBuilder Builder(Model, Params, IsAvailable, Poses);
		TArray<FMilOrgId> FormationRoots;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			if (!OnlyTopRoots || OnlyTopRoots->Contains(Root))
			{
				CollectFormationRoots(Model, Root, true, FormationRoots);
			}
		}
		for (const FMilOrgId Root : FormationRoots)
		{
			const FOrgLayout* Layout = Builder.Build(Root);
			if (Layout && Layout->Anchor.IsValid())
			{
				OutAssignments.Add({ Layout->Anchor, FMilUnitId(), FVector2D::ZeroVector });
				Builder.EmitAssignments(Root, OutAssignments);
			}
		}
	}

	void SelectRearSubunits(const FMilSubunitLineRule& Rule, TConstArrayView<FGameplayTag> Branches,
		const FGameplayTagContainer& CombatBranches, TArray<bool>& OutRear)
	{
		OutRear.Reset();
		OutRear.SetNumZeroed(Branches.Num());
		int32 FrontCount = 0;
		for (int32 k = 0; k < Branches.Num(); ++k)
		{
			bool bRear = k < Rule.RearFirst;
			bRear |= Rule.bRearNonCombat && !(Branches[k].IsValid() && CombatBranches.HasTag(Branches[k]));
			// Die Grenze der vorderen Linie zaehlt nur, wer nicht schon aus anderem Grund hinten steht
			bRear |= !bRear && Rule.MaxFront > 0 && FrontCount >= Rule.MaxFront;
			OutRear[k] = bRear;
			FrontCount += bRear ? 0 : 1;
		}
		if (FrontCount == 0)
		{
			// Niemand vorn (z. B. ein Verband nur aus Unterstuetzung): dann gibt es keine zweite Linie
			for (bool& bRear : OutRear)
			{
				bRear = false;
			}
		}
	}

	void ComputeRearSubunits(const FMilOrganizationModel& Model, FMilOrgId Org, const FMilSubunitLineRule& Rule,
		const FGameplayTagContainer& CombatBranches, FUnitFilter IsAvailable, TArray<FMilOrgId>& OutRear, bool bInheritBranch)
	{
		OutRear.Reset();
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node)
		{
			return;
		}
		FGameplayTag Inherited;
		for (const FMilOrgNode* At = Node; bInheritBranch && At && !Inherited.IsValid(); At = Model.FindOrg(At->Parent))
		{
			Inherited = At->Branch;
		}
		const FMilUnitId Anchor = FindAnchorUnit(Model, Org, IsAvailable);
		TArray<FMilOrgId, TInlineAllocator<16>> Subunits;
		TArray<FGameplayTag, TInlineAllocator<16>> Branches;
		for (const FMilOrgId Child : Node->Children)
		{
			const FMilOrgNode* ChildNode = Model.FindOrg(Child);
			if (!ChildNode || ChildNode->bIndependent)
			{
				continue;
			}
			const FMilUnitId ChildAnchor = FindAnchorUnit(Model, Child, IsAvailable);
			if (!ChildAnchor.IsValid() || ChildAnchor == Anchor)
			{
				continue;	// leer, oder das Fuehrungselement: zaehlt nicht mit
			}
			Subunits.Add(Child);
			Branches.Add(ChildNode->Branch.IsValid() ? ChildNode->Branch : Inherited);
		}
		TArray<bool> Rear;
		SelectRearSubunits(Rule, Branches, CombatBranches, Rear);
		for (int32 k = 0; k < Subunits.Num(); ++k)
		{
			if (Rear[k])
			{
				OutRear.Add(Subunits[k]);
			}
		}
	}

	FOrgFormation ComputeOrgFormation(const FMilOrganizationModel& Model, FMilOrgId Org, FParamsLookup Params, FUnitFilter IsAvailable)
	{
		FOrgFormation Result;
		FLayoutBuilder Builder(Model, Params, IsAvailable);
		const FOrgLayout* Layout = Builder.Build(Org);
		if (!Layout || !Layout->Anchor.IsValid())
		{
			return Result;
		}
		Result.Anchor = Layout->Anchor;
		Result.Extent = Layout->Extent;
		Builder.CollectUnitOffsets(Org, FVector2D::ZeroVector, Result.UnitOffsets, Result.UnitFacings);
		for (const TPair<FMilUnitId, FVector2D>& Pair : Result.UnitOffsets)
		{
			Result.Center += Pair.Value;
		}
		Result.Center /= FMath::Max(1, Result.UnitOffsets.Num());
		return Result;
	}
}
