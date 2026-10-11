#include "MilFormationLayout.h"
#include "MilFormation.h"
#include "MilOrganizationModel.h"

namespace MilSim::Formation
{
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

	void LayoutElements(const FMilFormationParams& Params, TConstArrayView<FExtent> Elements, TArray<FVector2D>& OutOffsets)
	{
		const int32 Num = Elements.Num();
		OutOffsets.Reset(Num);
		OutOffsets.SetNumZeroed(Num);
		if (Num <= 1)
		{
			return;
		}
		const float S = Params.Spacing;
		const float D = Params.DepthSpacing;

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
			float MaxAbsX = 0.f, MaxAbsY = 0.f;
			for (const FExtent& E : Elements)
			{
				MaxAbsX = FMath::Max(MaxAbsX, E.MaxAbsX());
				MaxAbsY = FMath::Max(MaxAbsY, E.MaxAbsY());
			}
			const float CellY = 2.f * MaxAbsY + S;
			const float CellX = 2.f * MaxAbsX + D;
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
			float MaxAbsX = 0.f, MaxAbsY = 0.f;
			for (const FExtent& E : Elements)
			{
				MaxAbsX = FMath::Max(MaxAbsX, E.MaxAbsX());
				MaxAbsY = FMath::Max(MaxAbsY, E.MaxAbsY());
			}
			const float CellY = 2.f * MaxAbsY + S;
			const float CellX = 2.f * MaxAbsX + D;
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

				for (const FMilUnitId Unit : Node->Units)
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
				for (const FMilOrgId Child : Node->Children)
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
				LayoutElements(Params(Org), Extents, Offsets);
				if (Poses)
				{
					AssignByPose(Layout.Anchor, Elements, Extents, Offsets);
				}
				for (int32 i = 0; i < Elements.Num(); ++i)
				{
					Elements[i].Offset = Offsets[i];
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
						Out.Add({ Element.Anchor, Layout->Anchor, Element.Offset });
					}
					if (Element.Org.IsValid())
					{
						EmitAssignments(Element.Org, Out);
					}
				}
			}

			// Sollversaetze aller Einheiten relativ zum Anker von Org
			void CollectUnitOffsets(FMilOrgId Org, const FVector2D& Base, TArray<TPair<FMilUnitId, FVector2D>>& Out)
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
					}
					else
					{
						CollectUnitOffsets(Element.Org, Base + Element.Offset, Out);
					}
				}
			}

		private:
			// Plaetze innerhalb von Gruppen gleicher Ausdehnung nach aktueller Lage zuordnen (ohne Fuehrungselement)
			void AssignByPose(FMilUnitId Anchor, const TArray<FElement>& Elements, const TArray<FExtent>& Extents, TArray<FVector2D>& InOutOffsets) const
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
		Builder.CollectUnitOffsets(Org, FVector2D::ZeroVector, Result.UnitOffsets);
		for (const TPair<FMilUnitId, FVector2D>& Pair : Result.UnitOffsets)
		{
			Result.Center += Pair.Value;
		}
		Result.Center /= FMath::Max(1, Result.UnitOffsets.Num());
		return Result;
	}
}
