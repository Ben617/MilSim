#include "MilSituationMap.h"

namespace MilSim::SituationMap
{
	const TCHAR* EchelonTagName(ELevel Level)
	{
		switch (Level)
		{
		case ELevel::Squad:		return TEXT("MilSim.Echelon.Squad");
		case ELevel::Platoon:	return TEXT("MilSim.Echelon.Platoon");
		case ELevel::Company:	return TEXT("MilSim.Echelon.Company");
		default:				return TEXT("MilSim.Echelon.Battalion");
		}
	}

	const TCHAR* LevelName(ELevel Level)
	{
		switch (Level)
		{
		case ELevel::Squad:		return TEXT("Gruppe");
		case ELevel::Platoon:	return TEXT("Zug");
		case ELevel::Company:	return TEXT("Kompanie");
		default:				return TEXT("Bataillon");
		}
	}

	ELevel StepLevel(ELevel Level, int32 Delta)
	{
		const int32 Next = FMath::Clamp(static_cast<int32>(Level) + Delta, 0, static_cast<int32>(ELevel::Count) - 1);
		return static_cast<ELevel>(Next);
	}

	FBox2D FView::Visible(const FBox2D& World) const
	{
		if (!World.bIsValid)
		{
			return World;
		}
		const float Z = FMath::Clamp(Zoom, MinZoom, MaxZoom);
		const FVector2D Half = World.GetSize() * 0.5 / Z;
		// Mittelpunkt so halten, dass der Ausschnitt in der Karte bleibt (bei Zoom 1 ist das die Kartenmitte)
		const FVector2D C(
			FMath::Clamp(Center.X, World.Min.X + Half.X, World.Max.X - Half.X),
			FMath::Clamp(Center.Y, World.Min.Y + Half.Y, World.Max.Y - Half.Y));
		return FBox2D(C - Half, C + Half);
	}

	void FView::Clamp(const FBox2D& World)
	{
		Zoom = FMath::Clamp(Zoom, MinZoom, MaxZoom);
		if (World.bIsValid)
		{
			Center = Visible(World).GetCenter();
		}
	}

	void FView::Pan(const FBox2D& World, const FVector2D& Fraction)
	{
		if (!World.bIsValid)
		{
			return;
		}
		const FVector2D Size = Visible(World).GetSize();
		// Bildschirm -> Welt: rechts = Welt +Y, oben = Welt +X
		Center += FVector2D(Fraction.Y * Size.X, Fraction.X * Size.Y);
		Clamp(World);
	}

	MilSim::Minimap::FLayout MakeLayout(const FBox2D& World, const FView& View, const FVector2D& Viewport, float Margin)
	{
		MilSim::Minimap::FLayout Layout;
		if (!World.bIsValid)
		{
			return Layout;
		}
		Layout.World = View.Visible(World);
		const FVector2D Extent = Layout.World.GetSize();
		const double Width = FMath::Max(16.0, Viewport.X - 2.0 * Margin);
		const double Height = FMath::Max(16.0, Viewport.Y - 2.0 * Margin);
		// Breite auf dem Bildschirm entspricht Welt-Y, Hoehe entspricht Welt-X
		const double Scale = FMath::Min(Width / FMath::Max(1.0, Extent.Y), Height / FMath::Max(1.0, Extent.X));
		Layout.Size = FVector2D(Extent.Y * Scale, Extent.X * Scale);
		Layout.Origin = (Viewport - Layout.Size) * 0.5;
		return Layout;
	}

	void ZoomAt(FView& View, const FBox2D& World, const MilSim::Minimap::FLayout& Layout,
		const FVector2D& Screen, float Steps)
	{
		if (!World.bIsValid || FMath::IsNearlyZero(Steps))
		{
			return;
		}
		const float Before = FMath::Clamp(View.Zoom, FView::MinZoom, FView::MaxZoom);
		const float After = FMath::Clamp(Before * FMath::Pow(FView::ZoomStep, Steps), FView::MinZoom, FView::MaxZoom);
		if (FMath::IsNearlyEqual(Before, After))
		{
			View.Zoom = After;
			View.Clamp(World);
			return;
		}
		// Weltpunkt unter dem Zeiger und seine Lage im Ausschnitt (0..1)
		const FBox2D Visible = View.Visible(World);
		const FVector Point = Layout.IsValid() ? Layout.ScreenToWorld(Screen) : FVector(Visible.GetCenter(), 0.0);
		const FVector2D Size = Visible.GetSize();
		const FVector2D Alpha(
			FMath::Clamp((Point.X - Visible.Min.X) / FMath::Max(1.0, Size.X), 0.0, 1.0),
			FMath::Clamp((Point.Y - Visible.Min.Y) / FMath::Max(1.0, Size.Y), 0.0, 1.0));
		// Neuer Ausschnitt so legen, dass derselbe Weltpunkt an derselben Stelle liegt
		View.Zoom = After;
		const FVector2D NewSize = World.GetSize() / After;
		const FVector2D NewMin(Point.X - Alpha.X * NewSize.X, Point.Y - Alpha.Y * NewSize.Y);
		View.Center = NewMin + NewSize * 0.5;
		View.Clamp(World);
	}

	int32 FindSymbolAt(const MilSim::Minimap::FLayout& Layout, TConstArrayView<FVector> Locations,
		const FVector2D& Screen, float RadiusPixels)
	{
		if (!Layout.IsValid())
		{
			return INDEX_NONE;
		}
		int32 Best = INDEX_NONE;
		double BestDistance = static_cast<double>(RadiusPixels) * RadiusPixels;
		for (int32 Index = 0; Index < Locations.Num(); ++Index)
		{
			const FVector2D P = Layout.WorldToScreen(Locations[Index]);
			const double Distance = FVector2D::DistSquared(P, Screen);
			if (Distance <= BestDistance)
			{
				BestDistance = Distance;
				Best = Index;
			}
		}
		return Best;
	}
}
