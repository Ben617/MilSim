#include "MilWorldPreview.h"
#include "MilWorldDescription.h"

namespace MilSim::WorldPreview
{
	FColor SurfaceColor(const FGameplayTag& Surface)
	{
		{
			static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
			static const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"), false);
			static const FGameplayTag Mud = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud"), false);
			static const FGameplayTag Snow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow"), false);
			static const FGameplayTag Road = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road"), false);
			static const FGameplayTag Field = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Field"), false);
			static const FGameplayTag Beach = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Beach"), false);
			if (Surface == Water) { return FColor(52, 96, 148); }
			if (Surface == Forest) { return FColor(46, 86, 46); }
			if (Surface == Mud) { return FColor(104, 92, 64); }
			if (Surface == Snow) { return FColor(226, 230, 236); }
			if (Surface == Road) { return FColor(136, 130, 120); }
			if (Surface == Field) { return FColor(122, 98, 72); }	// Acker (ohne Ort: mittleres Braun)
			if (Surface == Beach) { return FColor(214, 198, 140); }	// Strand (B-M1): sandgelb
			return FColor(118, 128, 86);	// offenes Gelaende (Wiese)
		}
	}

	FColor SurfaceColorAt(const FGameplayTag& Surface, const FVector2D& World)
	{
		// Acker als braun-graue Streifen (Ackerfurchen): zwei Toene im Wechsel, 12 m breit, leicht schraeg,
		// damit die Streifen nicht mit dem Kachelraster des Gelaendes zusammenfallen.
		static const FGameplayTag Field = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Field"), false);
		if (Field.IsValid() && Surface == Field)
		{
			constexpr double StripeWidth = 1200.0;	// cm
			const double Along = World.X * 0.94 + World.Y * 0.34;	// rund 20 Grad schraeg
			const bool bDark = FMath::FloorToInt(Along / StripeWidth) % 2 == 0;
			return bDark ? FColor(112, 88, 64) : FColor(146, 140, 124);
		}
		return SurfaceColor(Surface);
	}

	FVector2D ImageToWorld(const UMilWorldDescription& World, int32 SizeX, int32 SizeY, const FVector2D& Pixel)
	{
		const FVector2D SizeCm = World.HeightField.SizeCm();
		const double LocalX = (Pixel.X + 0.5) / FMath::Max(1, SizeX) * SizeCm.X;
		const double LocalY = (1.0 - (Pixel.Y + 0.5) / FMath::Max(1, SizeY)) * SizeCm.Y;	// Bild: Norden oben
		return World.OriginCm() + FVector2D(LocalX, LocalY);
	}

	FVector2D WorldToImage(const UMilWorldDescription& World, int32 SizeX, int32 SizeY, const FVector2D& WorldCm)
	{
		const FVector2D SizeCm = World.HeightField.SizeCm();
		const FVector2D Local = WorldCm - World.OriginCm();
		return FVector2D(Local.X / FMath::Max(1.0, SizeCm.X) * SizeX - 0.5, (1.0 - Local.Y / FMath::Max(1.0, SizeCm.Y)) * SizeY - 0.5);
	}

	int32 SizeXForLongSide(const UMilWorldDescription& World, int32 LongSide)
	{
		const FVector2D SizeCm = World.HeightField.SizeCm();
		if (SizeCm.X <= 0.0 || SizeCm.Y <= 0.0)
		{
			return LongSide;
		}
		// Render begrenzt die Hoehe auf 4096 Pixel - sehr hohe Karten bekommen entsprechend weniger Breite
		const double Width = SizeCm.X >= SizeCm.Y ? LongSide : LongSide * SizeCm.X / SizeCm.Y;
		return FMath::Clamp(FMath::RoundToInt(Width), 64, 2048);
	}

	void Render(const UMilWorldDescription& World, int32 InSizeX, TArray<FColor>& OutPixels, int32& OutSizeY)
	{
		OutPixels.Reset();
		OutSizeY = 0;
		if (!World.HeightField.IsValid())
		{
			return;
		}
		const FVector2D SizeCm = World.HeightField.SizeCm();
		const int32 SizeX = FMath::Clamp(InSizeX, 64, 2048);
		OutSizeY = FMath::Clamp(FMath::RoundToInt(SizeX * SizeCm.Y / FMath::Max(1.0, SizeCm.X)), 64, 4096);
		const int32 SizeY = OutSizeY;

		float MinHeight = TNumericLimits<float>::Max(), MaxHeight = TNumericLimits<float>::Lowest();
		for (int32 Y = 0; Y < World.HeightField.CountY; Y += 4)
		{
			for (int32 X = 0; X < World.HeightField.CountX; X += 4)
			{
				const float Height = World.HeightField.SampleAt(X, Y);
				MinHeight = FMath::Min(MinHeight, Height);
				MaxHeight = FMath::Max(MaxHeight, Height);
			}
		}
		const float Range = FMath::Max(1.f, MaxHeight - MinHeight);
		const FVector LightDirection = FVector(-0.6f, -0.5f, 0.62f).GetSafeNormal();	// Sonne von Nordwest

		OutPixels.SetNumUninitialized(SizeX * SizeY);
		for (int32 Py = 0; Py < SizeY; ++Py)
		{
			for (int32 Px = 0; Px < SizeX; ++Px)
			{
				const FVector2D At = ImageToWorld(World, SizeX, SizeY, FVector2D(Px, Py));
				const FVector2D Local = At - World.OriginCm();
				FColor Color = SurfaceColorAt(World.SurfaceAt(FVector(At.X, At.Y, 0.f)), At);
				const FVector Normal = World.HeightField.NormalAtLocal(static_cast<float>(Local.X), static_cast<float>(Local.Y));
				const float Light = FMath::Clamp(0.55f + 0.75f * static_cast<float>(FVector::DotProduct(Normal, LightDirection)), 0.25f, 1.4f);
				const float HeightFactor = 0.85f + 0.3f * (World.HeightField.HeightAtLocal(static_cast<float>(Local.X), static_cast<float>(Local.Y)) - MinHeight) / Range;
				Color.R = static_cast<uint8>(FMath::Clamp(Color.R * Light * HeightFactor, 0.f, 255.f));
				Color.G = static_cast<uint8>(FMath::Clamp(Color.G * Light * HeightFactor, 0.f, 255.f));
				Color.B = static_cast<uint8>(FMath::Clamp(Color.B * Light * HeightFactor, 0.f, 255.f));
				Color.A = 255;
				OutPixels[Py * SizeX + Px] = Color;
			}
		}
		auto Plot = [&OutPixels, &World, SizeX, SizeY, &SizeCm](const FVector2D& WorldPoint, const FColor& Color, int32 Thickness)
		{
			const FVector2D Local = WorldPoint - World.OriginCm();
			const int32 Px = FMath::RoundToInt(Local.X / FMath::Max(1.0, SizeCm.X) * SizeX);
			const int32 Py = FMath::RoundToInt((1.0 - Local.Y / FMath::Max(1.0, SizeCm.Y)) * SizeY);
			for (int32 Dy = -Thickness; Dy <= Thickness; ++Dy)
			{
				for (int32 Dx = -Thickness; Dx <= Thickness; ++Dx)
				{
					const int32 X = Px + Dx, Y = Py + Dy;
					if (X >= 0 && Y >= 0 && X < SizeX && Y < SizeY)
					{
						OutPixels[Y * SizeX + X] = Color;
					}
				}
			}
		};
		for (const FMilWorldRoad& Road : World.Roads)
		{
			for (int32 k = 0; k + 1 < Road.Points.Num(); ++k)
			{
				const double Length = FVector2D::Distance(Road.Points[k], Road.Points[k + 1]);
				const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / FMath::Max(100.0, SizeCm.X / SizeX)));
				for (int32 Step = 0; Step <= Steps; ++Step)
				{
					Plot(FMath::Lerp(Road.Points[k], Road.Points[k + 1], static_cast<double>(Step) / Steps), FColor(206, 196, 176), 0);
				}
			}
		}
		for (const FMilWorldStructure& Structure : World.Structures)
		{
			Plot(Structure.Location, FColor(60, 50, 44), 1);
		}
		// Depots (W-M10): dunkler Rahmen mit Kern in der Farbe der Seite - gross genug, um auf 640 Bildpunkten
		// neben Gebaeuden (ein Punkt) aufzufallen
		for (const FMilWorldDepot& Depot : World.Depots)
		{
			Plot(Depot.Location, FColor(20, 20, 20), 4);
			Plot(Depot.Location, Depot.Side == 0 ? FColor(70, 110, 220) : FColor(210, 70, 60), 3);
			Plot(Depot.Location, FColor(245, 245, 235), 1);
		}
		for (const FMilWorldZone& Zone : World.Zones)
		{
			const FColor Color = Zone.Side == 0 ? FColor(70, 110, 220) : Zone.Side == 1 ? FColor(210, 70, 60) : FColor(240, 210, 90);
			// Ecken im eigenen System des Raums, dann gedreht (Karteneditor: Raeume lassen sich drehen)
			const double Sin = FMath::Sin(FMath::DegreesToRadians(Zone.Yaw)), Cos = FMath::Cos(FMath::DegreesToRadians(Zone.Yaw));
			auto Corner = [&Zone, Sin, Cos](double Dx, double Dy)
			{
				return Zone.Center + FVector2D(Cos * Dx - Sin * Dy, Sin * Dx + Cos * Dy);
			};
			const FVector2D Corners[4] = { Corner(-Zone.Extent.X, -Zone.Extent.Y), Corner(Zone.Extent.X, -Zone.Extent.Y),
				Corner(Zone.Extent.X, Zone.Extent.Y), Corner(-Zone.Extent.X, Zone.Extent.Y) };
			const int32 Steps = 64;
			for (int32 Side = 0; Side < 4; ++Side)
			{
				for (int32 Step = 0; Step <= Steps; ++Step)
				{
					Plot(FMath::Lerp(Corners[Side], Corners[(Side + 1) % 4], static_cast<double>(Step) / Steps), Color, 0);
				}
			}
		}
	}
}
