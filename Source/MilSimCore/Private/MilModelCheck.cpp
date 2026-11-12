#include "MilModelCheck.h"

FBox3f FMilBaseBodyMesh::Bounds() const
{
	FBox3f Box(ForceInit);
	for (const FVector3f& P : Positions)
	{
		Box += P;
	}
	return Box;
}

namespace
{
	// UVs dreiseitig projiziert: die Achse mit dem groessten Normalenanteil faellt weg, 1 UV-Einheit = 1 m
	FVector2f ProjectUV(const FVector3f& P, const FVector3f& N)
	{
		const FVector3f A = N.GetAbs();
		if (A.X >= A.Y && A.X >= A.Z)
		{
			return FVector2f(P.Y, -P.Z) / 100.f;
		}
		if (A.Y >= A.Z)
		{
			return FVector2f(P.X, -P.Z) / 100.f;
		}
		return FVector2f(P.X, P.Y) / 100.f;
	}

	// Ein Dreieck mit gegebener Aussennormale. Windungssinn wie Unreal (FStaticMeshOperations): die Normale ist
	// (P2 - P0) x (P1 - P0); passt die Reihenfolge nicht, werden zwei Ecken getauscht.
	void AddTriangle(FMilBaseBodyMesh& Out, const FVector3f& A, FVector3f B, FVector3f C, const FVector3f& N)
	{
		if (FVector3f::DotProduct(FVector3f::CrossProduct(C - A, B - A), N) < 0.f)
		{
			Swap(B, C);
		}
		for (const FVector3f& P : { A, B, C })
		{
			Out.Indices.Add(Out.Positions.Num());
			Out.Positions.Add(P);
			Out.Normals.Add(N);
			Out.UVs.Add(ProjectUV(P, N));
		}
	}

	// Viereck A-B-C-D (umlaufend), Normale aus der Geometrie, nach aussen gerichtet (weg von Inside)
	void AddQuad(FMilBaseBodyMesh& Out, const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& D, const FVector3f& Inside)
	{
		FVector3f N = FVector3f::CrossProduct(B - A, D - A).GetSafeNormal();
		const FVector3f Mid = (A + B + C + D) * 0.25f;
		if (FVector3f::DotProduct(N, Mid - Inside) < 0.f)
		{
			N = -N;
		}
		AddTriangle(Out, A, B, C, N);
		AddTriangle(Out, A, C, D, N);
	}

	void AddSocket(FMilBaseBodyMesh& Out, const TCHAR* Name, const FVector3f& Location)
	{
		FMilModelSocket Socket;
		Socket.Name = Name;
		Socket.Location = FVector(Location);
		Out.Sockets.Add(Socket);
	}

	void AddSocket(FMilBaseBodyMesh& Out, const FString& Name, const FVector3f& Location)
	{
		AddSocket(Out, *Name, Location);
	}

	float GunRadius(float CaliberMm)
	{
		// Aussendurchmesser eines Rohrs gut anderthalbfach des Kalibers; Maschinengewehr mindestens 2,5 cm
		return FMath::Max(CaliberMm * 0.08f, 2.5f);
	}

	// Sitze im Innenraum, vorn beginnend, abwechselnd links und rechts
	void AddSeats(FMilBaseBodyMesh& Out, int32 Seats, float FrontX, float RearX, float HalfWidth, float Z)
	{
		const int32 Rows = FMath::Max((Seats + 1) / 2, 1);
		for (int32 s = 0; s < Seats; ++s)
		{
			const int32 Row = s / 2;
			const float X = Rows > 1 ? FMath::Lerp(FrontX, RearX, float(Row) / (Rows - 1)) : FrontX;
			const float Y = (s % 2 == 0 ? -1.f : 1.f) * HalfWidth;
			AddSocket(Out, FString::Printf(TEXT("Seat_%d"), s), FVector3f(X, Y, Z));
		}
	}
}

namespace MilSim::BaseBody
{
	void AddBox(FMilBaseBodyMesh& Out, const FVector3f& Center, const FVector3f& Size)
	{
		AddSlopedBox(Out, Center, Size, 0.f);
	}

	void AddSlopedBox(FMilBaseBodyMesh& Out, const FVector3f& Center, const FVector3f& Size, float FrontSetback)
	{
		const FVector3f H = Size * 0.5f;
		const float Setback = FMath::Clamp(FrontSetback, 0.f, Size.X * 0.9f);
		// Unten: volle Laenge; oben: Vorderkante um Setback zurueck (Glacis)
		const FVector3f B0 = Center + FVector3f(-H.X, -H.Y, -H.Z);
		const FVector3f B1 = Center + FVector3f(H.X, -H.Y, -H.Z);
		const FVector3f B2 = Center + FVector3f(H.X, H.Y, -H.Z);
		const FVector3f B3 = Center + FVector3f(-H.X, H.Y, -H.Z);
		const FVector3f T0 = Center + FVector3f(-H.X, -H.Y, H.Z);
		const FVector3f T1 = Center + FVector3f(H.X - Setback, -H.Y, H.Z);
		const FVector3f T2 = Center + FVector3f(H.X - Setback, H.Y, H.Z);
		const FVector3f T3 = Center + FVector3f(-H.X, H.Y, H.Z);
		const FVector3f In = Center;
		AddQuad(Out, B0, B1, B2, B3, In);	// unten
		AddQuad(Out, T0, T1, T2, T3, In);	// oben
		AddQuad(Out, B0, B3, T3, T0, In);	// hinten
		AddQuad(Out, B1, B2, T2, T1, In);	// vorn (schraeg)
		AddQuad(Out, B0, B1, T1, T0, In);	// links
		AddQuad(Out, B3, B2, T2, T3, In);	// rechts
		++Out.Parts;
	}

	void AddCylinder(FMilBaseBodyMesh& Out, const FVector3f& Center, float Radius, float Length, int32 Axis, int32 Segments)
	{
		Segments = FMath::Max(Segments, 3);
		// Achse und zwei Querrichtungen
		const FVector3f Dir = Axis == 0 ? FVector3f(1, 0, 0) : Axis == 1 ? FVector3f(0, 1, 0) : FVector3f(0, 0, 1);
		const FVector3f U = Axis == 2 ? FVector3f(1, 0, 0) : FVector3f(0, 0, 1);
		const FVector3f V = FVector3f::CrossProduct(Dir, U);
		const FVector3f Front = Center + Dir * (Length * 0.5f);
		const FVector3f Back = Center - Dir * (Length * 0.5f);
		for (int32 k = 0; k < Segments; ++k)
		{
			const float A0 = 2.f * UE_PI * k / Segments;
			const float A1 = 2.f * UE_PI * (k + 1) / Segments;
			const FVector3f R0 = (U * FMath::Cos(A0) + V * FMath::Sin(A0)) * Radius;
			const FVector3f R1 = (U * FMath::Cos(A1) + V * FMath::Sin(A1)) * Radius;
			// Mantel (flach je Segment), Deckel vorn und hinten
			AddQuad(Out, Back + R0, Front + R0, Front + R1, Back + R1, Center);
			AddTriangle(Out, Front, Front + R0, Front + R1, Dir);
			AddTriangle(Out, Back, Back + R1, Back + R0, -Dir);
		}
		++Out.Parts;
	}

	void Build(const FMilBaseBodySpec& Spec, FMilBaseBodyMesh& Out)
	{
		Out = FMilBaseBodyMesh();
		const float L = FMath::Max(Spec.Length, 100.f);
		const float W = FMath::Max(Spec.Width, 50.f);
		const float H = FMath::Max(Spec.Height, 50.f);
		const bool bHeli = Spec.Layout == EMilBaseBodyLayout::Heli;
		const bool bWheeled = Spec.Layout == EMilBaseBodyLayout::Wheeled;
		const EMilTurretKind Turret = bHeli ? EMilTurretKind::None : Spec.Turret;

		if (bHeli)
		{
			// Rumpf vorn (Bug abgeschraegt), Heckausleger, Seitenleitwerk, Stummelfluegel, Mast, Fahrwerk
			const float BodyBottom = H * 0.15f;
			const float BodyHeight = H * 0.42f;
			const float BodyWidth = FMath::Min(W * 0.3f, 160.f);
			AddSlopedBox(Out, FVector3f(L * 0.25f, 0.f, BodyBottom + BodyHeight * 0.5f), FVector3f(L * 0.5f, BodyWidth, BodyHeight), L * 0.12f);
			AddBox(Out, FVector3f(-L * 0.25f, 0.f, H * 0.42f), FVector3f(L * 0.5f, BodyWidth * 0.35f, H * 0.16f));
			AddBox(Out, FVector3f(-L * 0.47f, 0.f, H * 0.62f), FVector3f(L * 0.06f, 15.f, H * 0.44f));
			AddBox(Out, FVector3f(L * 0.1f, 0.f, H * 0.38f), FVector3f(110.f, W, 16.f));
			const float MastX = L * 0.15f;
			const float MastBottom = BodyBottom + BodyHeight;
			AddCylinder(Out, FVector3f(MastX, 0.f, (MastBottom + H) * 0.5f), 18.f, H - MastBottom, 2);
			for (const float X : { L * 0.32f, L * 0.02f })
			{
				AddBox(Out, FVector3f(X, 0.f, BodyBottom * 0.5f), FVector3f(20.f, BodyWidth * 1.4f, BodyBottom));
			}
			AddSocket(Out, TEXT("Rotor"), FVector3f(MastX, 0.f, H));
			AddSocket(Out, TEXT("Exhaust"), FVector3f(MastX - 80.f, BodyWidth * 0.5f, MastBottom));
			// Stationen: 0 = Bugkanone (wenn vorhanden) bzw. Fluegel, weitere abwechselnd an den Fluegeln
			for (int32 i = 0; i < Spec.Stations; ++i)
			{
				FVector3f Gun;
				float Length = 60.f;
				if (i == 0 && Spec.GunLength > 0.f)
				{
					Gun = FVector3f(L * 0.38f, 0.f, BodyBottom * 0.8f);
					Length = Spec.GunLength;
					AddCylinder(Out, Gun + FVector3f(Length * 0.5f, 0.f, 0.f), GunRadius(Spec.GunCaliberMm), Length, 0);
				}
				else
				{
					const int32 Side = (i % 2 == 0) ? 1 : -1;
					Gun = FVector3f(L * 0.1f, Side * W * (0.25f + 0.08f * (i / 2)), H * 0.33f);
					AddBox(Out, Gun + FVector3f(Length * 0.5f, 0.f, 0.f), FVector3f(Length, 25.f, 25.f));
				}
				AddSocket(Out, FString::Printf(TEXT("Gun_%d"), i), Gun);
				AddSocket(Out, FString::Printf(TEXT("Muzzle_%d"), i), Gun + FVector3f(Length, 0.f, 0.f));
			}
			AddSeats(Out, Spec.Seats, L * 0.4f, L * 0.28f, 0.f, BodyBottom + BodyHeight * 0.5f);
			return;
		}

		// Bodenfahrzeuge: Laufwerk, Wanne, Turm bzw. Waffenstation
		float HullBottom = 0.f;
		float HullTop = H;
		switch (Turret)
		{
		case EMilTurretKind::Large: HullTop = H * 0.6f; break;
		case EMilTurretKind::Small: HullTop = H * (bWheeled ? 0.72f : 0.64f); break;
		case EMilTurretKind::Station: HullTop = H - 55.f; break;
		default: break;
		}
		float HullWidth = W;
		if (bWheeled)
		{
			const float WheelR = H * 0.25f;
			const float WheelT = W * 0.12f;
			const int32 Axles = FMath::Max(Spec.Axles, 2);
			for (int32 a = 0; a < Axles; ++a)
			{
				const float X = FMath::Lerp(L * 0.33f, -L * 0.33f, float(a) / (Axles - 1));
				for (const float Side : { -1.f, 1.f })
				{
					AddCylinder(Out, FVector3f(X, Side * (W * 0.5f - WheelT * 0.5f), WheelR), WheelR, WheelT, 1, 16);
				}
			}
			HullBottom = WheelR * 0.6f;
			HullWidth = W * 0.8f;
		}
		else
		{
			const float TrackH = H * 0.36f;
			const float TrackW = W * 0.2f;
			for (const float Side : { -1.f, 1.f })
			{
				AddBox(Out, FVector3f(0.f, Side * (W * 0.5f - TrackW * 0.5f), TrackH * 0.5f), FVector3f(L * 0.98f, TrackW, TrackH));
				const int32 Wheels = FMath::Max(Spec.RoadWheels, 2);
				const float WheelR = TrackH * 0.38f;
				for (int32 k = 0; k < Wheels; ++k)
				{
					const float X = FMath::Lerp(-L * 0.38f, L * 0.32f, float(k) / (Wheels - 1));
					AddCylinder(Out, FVector3f(X, Side * (W * 0.5f - 2.f), WheelR + TrackH * 0.05f), WheelR, 6.f, 1, 12);
				}
			}
			// Unterwanne zwischen den Ketten
			AddBox(Out, FVector3f(0.f, 0.f, TrackH * 0.55f), FVector3f(L * 0.92f, W - 2.f * TrackW, TrackH * 0.9f));
			HullBottom = TrackH;
		}
		AddSlopedBox(Out, FVector3f(0.f, 0.f, (HullBottom + HullTop) * 0.5f), FVector3f(L, HullWidth, HullTop - HullBottom), L * (bWheeled ? 0.12f : 0.15f));
		AddSocket(Out, TEXT("Exhaust"), FVector3f(-L * 0.5f, W * 0.3f, HullTop * 0.8f));
		AddSocket(Out, TEXT("Hatch_1"), FVector3f(L * 0.3f, -W * 0.2f, HullTop));

		// Turm bzw. Waffenstation, Hauptwaffe = Station 0
		FVector3f TurretCenter = FVector3f::ZeroVector;
		FVector3f TurretSize = FVector3f::ZeroVector;
		const bool bHeavyGun = Spec.GunCaliberMm >= 150.f;
		switch (Turret)
		{
		case EMilTurretKind::Large:
			// Haubitzen tragen den grossen Turm hinten, Kampfpanzer etwa mittig
			TurretSize = FVector3f(L * (bHeavyGun ? 0.48f : 0.42f), W * (bHeavyGun ? 0.8f : 0.68f), H - HullTop);
			TurretCenter = FVector3f(bHeavyGun ? -L * 0.18f : -L * 0.04f, 0.f, HullTop + TurretSize.Z * 0.5f);
			AddSlopedBox(Out, TurretCenter, TurretSize, TurretSize.X * 0.25f);
			break;
		case EMilTurretKind::Small:
			TurretSize = FVector3f(L * 0.26f, W * 0.48f, H - HullTop);
			TurretCenter = FVector3f(bWheeled ? L * 0.12f : L * 0.02f, 0.f, HullTop + TurretSize.Z * 0.5f);
			AddSlopedBox(Out, TurretCenter, TurretSize, TurretSize.X * 0.3f);
			break;
		case EMilTurretKind::Station:
			TurretSize = FVector3f(90.f, 70.f, H - HullTop);
			TurretCenter = FVector3f(L * 0.05f, 0.f, HullTop + TurretSize.Z * 0.5f);
			AddBox(Out, TurretCenter, TurretSize);
			break;
		default:
			break;
		}
		if (Turret != EMilTurretKind::None)
		{
			AddSocket(Out, TEXT("Turret"), FVector3f(TurretCenter.X, 0.f, HullTop));
			AddSocket(Out, TEXT("Hatch_0"), FVector3f(TurretCenter.X - TurretSize.X * 0.2f, TurretSize.Y * 0.2f, H));
		}
		for (int32 i = 0; i < Spec.Stations; ++i)
		{
			FVector3f Gun;
			float Length;
			float Radius;
			if (i == 0 && Turret != EMilTurretKind::None)
			{
				Gun = FVector3f(TurretCenter.X + TurretSize.X * 0.5f, 0.f, HullTop + TurretSize.Z * 0.45f);
				Length = Spec.GunLength > 0.f ? Spec.GunLength : 110.f;
				Radius = Spec.GunLength > 0.f ? GunRadius(Spec.GunCaliberMm) : 2.5f;
			}
			else
			{
				// Weitere Stationen (Maschinengewehr, Werfer) an der Turm- bzw. Wannenfront, abwechselnd links und
				// rechts, unter dem Dach (sonst waere das Modell hoeher als angegeben)
				const float Side = (i % 2 == 0) ? 1.f : -1.f;
				const bool bOnTurret = Turret != EMilTurretKind::None;
				const float FrontX = bOnTurret ? TurretCenter.X + TurretSize.X * 0.45f : L * 0.4f;
				const float Roof = bOnTurret ? H : HullTop;
				Gun = FVector3f(FrontX, Side * FMath::Min(W * 0.12f, bOnTurret ? TurretSize.Y * 0.35f : W * 0.3f), Roof - 25.f);
				Length = 100.f;
				Radius = 2.5f;
			}
			AddCylinder(Out, Gun + FVector3f(Length * 0.5f, 0.f, 0.f), Radius, Length, 0, 10);
			AddSocket(Out, FString::Printf(TEXT("Gun_%d"), i), Gun);
			AddSocket(Out, FString::Printf(TEXT("Muzzle_%d"), i), Gun + FVector3f(Length, 0.f, 0.f));
		}
		AddSeats(Out, Spec.Seats, L * 0.3f, -L * 0.35f, HullWidth * 0.2f, HullBottom + 45.f);
	}
}

namespace MilSim::ModelCheck
{
	TArray<FName> RequiredSockets(int32 Stations, int32 Seats, bool bTurret)
	{
		TArray<FName> Out;
		if (bTurret && Stations > 0)
		{
			Out.Add(TEXT("Turret"));
		}
		for (int32 i = 0; i < Stations; ++i)
		{
			Out.Add(*FString::Printf(TEXT("Gun_%d"), i));
			Out.Add(*FString::Printf(TEXT("Muzzle_%d"), i));
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			Out.Add(*FString::Printf(TEXT("Seat_%d"), s));
		}
		Out.Add(TEXT("Exhaust"));
		return Out;
	}

	float TexelDensity(TConstArrayView<FVector3f> Positions, TConstArrayView<FVector2f> UVs, TConstArrayView<int32> Indices, float TextureSize)
	{
		double WorldArea = 0.0;
		double UVArea = 0.0;
		for (int32 t = 0; t + 2 < Indices.Num(); t += 3)
		{
			const int32 A = Indices[t], B = Indices[t + 1], C = Indices[t + 2];
			if (!Positions.IsValidIndex(A) || !Positions.IsValidIndex(B) || !Positions.IsValidIndex(C)
				|| !UVs.IsValidIndex(A) || !UVs.IsValidIndex(B) || !UVs.IsValidIndex(C))
			{
				continue;
			}
			// Flaeche in m^2 (Positionen in cm)
			WorldArea += 0.5 * FVector3f::CrossProduct(Positions[B] - Positions[A], Positions[C] - Positions[A]).Size() / 10000.0;
			const FVector2f E1 = UVs[B] - UVs[A];
			const FVector2f E2 = UVs[C] - UVs[A];
			UVArea += 0.5 * FMath::Abs(E1.X * E2.Y - E1.Y * E2.X);
		}
		if (WorldArea <= UE_SMALL_NUMBER || UVArea <= UE_SMALL_NUMBER)
		{
			return -1.f;
		}
		return static_cast<float>(FMath::Sqrt(UVArea / WorldArea) * TextureSize);
	}

	FMilModelMeasure Measure(const FMilBaseBodyMesh& Mesh, bool bNanite, bool bLicensed)
	{
		FMilModelMeasure Out;
		const FBox3f Box = Mesh.Bounds();
		Out.BoundsMin = FVector(Box.Min);
		Out.BoundsMax = FVector(Box.Max);
		Out.Sockets = Mesh.Sockets;
		Out.Triangles = Mesh.NumTriangles();
		Out.MaterialSlots = 1;
		Out.bNanite = bNanite;
		Out.TexelDensity = TexelDensity(Mesh.Positions, Mesh.UVs, Mesh.Indices);
		Out.bLicensed = bLicensed;
		return Out;
	}

	FMilModelCheckResult Check(const FMilModelMeasure& M, const FMilBaseBodySpec& Spec, const FMilModelLimits& Limits)
	{
		FMilModelCheckResult R;
		const FVector Size = M.BoundsMax - M.BoundsMin;
		auto Within = [&](float Actual, float Expected) { return Expected > 0.f && FMath::Abs(Actual - Expected) <= Expected * Limits.SizeTolerance; };

		// Masse: Laenge ohne Rohr (Heck an der Soll-Lage, Front mindestens bis zur Wannenfront), Breite, Hoehe
		if (!Within(-M.BoundsMin.X, Spec.Length * 0.5f))
		{
			R.Errors.Add(FString::Printf(TEXT("Heck bei x = %.0f cm, erwartet %.0f cm (Laenge %.0f cm)"), M.BoundsMin.X, -Spec.Length * 0.5f, Spec.Length));
		}
		if (M.BoundsMax.X < Spec.Length * 0.5f * (1.f - Limits.SizeTolerance))
		{
			R.Errors.Add(FString::Printf(TEXT("Front bei x = %.0f cm, erwartet mindestens %.0f cm"), M.BoundsMax.X, Spec.Length * 0.5f));
		}
		if (!Within(Size.Y, Spec.Width))
		{
			R.Errors.Add(FString::Printf(TEXT("Breite %.0f cm, erwartet %.0f cm"), Size.Y, Spec.Width));
		}
		if (!Within(Size.Z, Spec.Height))
		{
			R.Errors.Add(FString::Printf(TEXT("Hoehe %.0f cm, erwartet %.0f cm"), Size.Z, Spec.Height));
		}
		// Ursprung: Bodenmitte
		if (FMath::Abs(M.BoundsMin.Z) > Limits.OriginTolerance)
		{
			R.Errors.Add(FString::Printf(TEXT("Ursprung nicht am Boden: Unterkante bei z = %.1f cm"), M.BoundsMin.Z));
		}
		if (FMath::Abs((M.BoundsMin.Y + M.BoundsMax.Y) * 0.5f) > Limits.OriginTolerance)
		{
			R.Errors.Add(FString::Printf(TEXT("Ursprung nicht mittig: Quermitte bei y = %.1f cm"), (M.BoundsMin.Y + M.BoundsMax.Y) * 0.5f));
		}

		// Sockets: alle verlangten da, keiner doppelt, Muendung vor dem Rohransatz (X nach vorn)
		TMap<FName, FVector> Found;
		for (const FMilModelSocket& Socket : M.Sockets)
		{
			if (Found.Contains(Socket.Name))
			{
				R.Errors.Add(FString::Printf(TEXT("Socket doppelt: %s"), *Socket.Name.ToString()));
			}
			Found.Add(Socket.Name, Socket.Location);
		}
		const bool bTurret = Spec.Layout != EMilBaseBodyLayout::Heli && Spec.Turret != EMilTurretKind::None;
		for (const FName& Name : RequiredSockets(Spec.Stations, Spec.Seats, bTurret))
		{
			if (!Found.Contains(Name))
			{
				R.Errors.Add(FString::Printf(TEXT("Socket fehlt: %s"), *Name.ToString()));
			}
		}
		for (int32 i = 0; i < Spec.Stations; ++i)
		{
			const FVector* Gun = Found.Find(*FString::Printf(TEXT("Gun_%d"), i));
			const FVector* Muzzle = Found.Find(*FString::Printf(TEXT("Muzzle_%d"), i));
			if (Gun && Muzzle && Muzzle->X <= Gun->X)
			{
				R.Errors.Add(FString::Printf(TEXT("Muzzle_%d liegt nicht vor Gun_%d - Achsen vertauscht? (X muss nach vorn zeigen)"), i, i));
			}
		}
		if (Found.Contains(*FString::Printf(TEXT("Gun_%d"), Spec.Stations)))
		{
			R.Warnings.Add(FString::Printf(TEXT("mehr Waffensockets als Stationen in der Definition (%d)"), Spec.Stations));
		}
		for (const TPair<FName, FVector>& Pair : Found)
		{
			const FVector& P = Pair.Value;
			const FBox Box(M.BoundsMin - FVector(50.f), M.BoundsMax + FVector(50.f));
			if (!Box.IsInside(P))
			{
				R.Warnings.Add(FString::Printf(TEXT("Socket %s liegt ausserhalb des Modells"), *Pair.Key.ToString()));
			}
		}

		// Darstellung: Nanite, Rueckfall, Werkstoffe, Texeldichte, Lizenz
		if (!M.bNanite)
		{
			R.Errors.Add(TEXT("Nanite aus (Vorgabe: an fuer Wanne, Turm, Rohr, Raeder)"));
		}
		const int32 Fallback = M.FallbackTriangles > 0 ? M.FallbackTriangles : M.Triangles;
		if (M.bNanite ? Fallback > Limits.MaxFallbackTriangles : M.Triangles > Limits.MaxFallbackTriangles)
		{
			if (M.bNanite)
			{
				R.Warnings.Add(FString::Printf(TEXT("Rueckfallmodell %d Dreiecke, erlaubt %d"), Fallback, Limits.MaxFallbackTriangles));
			}
			else
			{
				R.Errors.Add(FString::Printf(TEXT("%d Dreiecke ohne Nanite, erlaubt %d"), M.Triangles, Limits.MaxFallbackTriangles));
			}
		}
		if (M.MaterialSlots > Limits.MaxMaterialSlots)
		{
			R.Errors.Add(FString::Printf(TEXT("%d Werkstoffplaetze, erlaubt %d (Lack, Glas/Optik)"), M.MaterialSlots, Limits.MaxMaterialSlots));
		}
		if (M.TexelDensity < 0.f)
		{
			R.Warnings.Add(TEXT("Texeldichte nicht messbar (keine UVs)"));
		}
		else if (FMath::Abs(M.TexelDensity / Limits.TargetTexelDensity - 1.f) > Limits.TexelTolerance)
		{
			R.Warnings.Add(FString::Printf(TEXT("Texeldichte %.0f px/m, Vorgabe %.0f"), M.TexelDensity, Limits.TargetTexelDensity));
		}
		if (!M.bLicensed)
		{
			R.Errors.Add(TEXT("Herkunft nicht im Lizenzregister (Content/MilSim/Credits/CREDITS.md)"));
		}
		return R;
	}
}
