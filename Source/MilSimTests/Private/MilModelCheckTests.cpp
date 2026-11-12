#include "Misc/AutomationTest.h"
#include "MilModelCheck.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FMilBaseBodySpec MakeSpec(EMilBaseBodyLayout Layout, EMilTurretKind Turret, int32 Stations, int32 Seats)
	{
		FMilBaseBodySpec Spec;
		Spec.Id = TEXT("Test");
		Spec.Layout = Layout;
		Spec.Turret = Turret;
		Spec.Stations = Stations;
		Spec.Seats = Seats;
		Spec.Length = Layout == EMilBaseBodyLayout::Heli ? 1400.f : 770.f;
		Spec.Width = Layout == EMilBaseBodyLayout::Heli ? 450.f : 375.f;
		Spec.Height = Layout == EMilBaseBodyLayout::Heli ? 380.f : 300.f;
		Spec.Axles = 4;
		Spec.RoadWheels = 7;
		Spec.GunLength = Turret == EMilTurretKind::Large ? 530.f : Turret == EMilTurretKind::Small ? 300.f : 0.f;
		Spec.GunCaliberMm = Turret == EMilTurretKind::Large ? 120.f : 30.f;
		return Spec;
	}
}

// FM-2: Grundkoerper und Einlese-Pruefung (rein)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilModelCheckTest, "MilSim.Core.ModelCheck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilModelCheckTest::RunTest(const FString& Parameters)
{
	using namespace MilSim;
	const FMilModelLimits Limits;

	// 1) Verlangte Sockets: Turm, je Station Rohr und Muendung in Reihenfolge, Sitze, Auspuff
	const TArray<FName> Required = ModelCheck::RequiredSockets(2, 3, true);
	const TArray<FName> Expected = { TEXT("Turret"), TEXT("Gun_0"), TEXT("Muzzle_0"), TEXT("Gun_1"), TEXT("Muzzle_1"),
		TEXT("Seat_0"), TEXT("Seat_1"), TEXT("Seat_2"), TEXT("Exhaust") };
	TestEqual(TEXT("verlangte Sockets"), Required, Expected);
	TestFalse(TEXT("ohne Turm kein Turret-Socket"), ModelCheck::RequiredSockets(1, 0, false).Contains(FName(TEXT("Turret"))));
	TestFalse(TEXT("ohne Stationen kein Turret-Socket"), ModelCheck::RequiredSockets(0, 2, true).Contains(FName(TEXT("Turret"))));

	// 2) Jede Bauart: Grundkoerper besteht die eigene Pruefung, Masse und Texeldichte stimmen
	struct FCase { const TCHAR* Name; EMilBaseBodyLayout Layout; EMilTurretKind Turret; int32 Stations; int32 Seats; };
	const FCase Cases[] = {
		{ TEXT("Kampfpanzer"), EMilBaseBodyLayout::Tracked, EMilTurretKind::Large, 3, 4 },
		{ TEXT("Schuetzenpanzer"), EMilBaseBodyLayout::Tracked, EMilTurretKind::Small, 2, 9 },
		{ TEXT("Radpanzer mit Waffenstation"), EMilBaseBodyLayout::Wheeled, EMilTurretKind::Station, 1, 11 },
		{ TEXT("Radpanzer mit Turm"), EMilBaseBodyLayout::Wheeled, EMilTurretKind::Small, 2, 10 },
		{ TEXT("Kampfhubschrauber"), EMilBaseBodyLayout::Heli, EMilTurretKind::None, 3, 2 },
	};
	for (const FCase& Case : Cases)
	{
		const FMilBaseBodySpec Spec = MakeSpec(Case.Layout, Case.Turret, Case.Stations, Case.Seats);
		FMilBaseBodyMesh Mesh;
		BaseBody::Build(Spec, Mesh);
		TestTrue(FString::Printf(TEXT("%s: Netz vorhanden"), Case.Name), Mesh.NumTriangles() > 20);
		TestEqual(FString::Printf(TEXT("%s: je Ecke Normale und UV"), Case.Name), Mesh.Normals.Num() + Mesh.UVs.Num(), 2 * Mesh.Positions.Num());
		// Windungssinn: (P2 - P0) x (P1 - P0) zeigt wie die Normale (Unreal-Vorderseite)
		int32 Flipped = 0;
		for (int32 t = 0; t + 2 < Mesh.Indices.Num(); t += 3)
		{
			const FVector3f& A = Mesh.Positions[Mesh.Indices[t]];
			const FVector3f& B = Mesh.Positions[Mesh.Indices[t + 1]];
			const FVector3f& C = Mesh.Positions[Mesh.Indices[t + 2]];
			const FVector3f Face = FVector3f::CrossProduct(C - A, B - A);
			if (Face.SizeSquared() > 1e-6f && FVector3f::DotProduct(Face, Mesh.Normals[Mesh.Indices[t]]) <= 0.f)
			{
				++Flipped;
			}
		}
		TestEqual(FString::Printf(TEXT("%s: alle Dreiecke mit der Vorderseite nach aussen"), Case.Name), Flipped, 0);
		const FMilModelMeasure Measure = ModelCheck::Measure(Mesh, true, true);
		const FMilModelCheckResult Result = ModelCheck::Check(Measure, Spec, Limits);
		for (const FString& Error : Result.Errors)
		{
			AddError(FString::Printf(TEXT("%s: %s"), Case.Name, *Error));
		}
		TestEqual(FString::Printf(TEXT("%s: Breite"), Case.Name), float(Measure.BoundsMax.Y - Measure.BoundsMin.Y), Spec.Width, Spec.Width * 0.05f);
		TestEqual(FString::Printf(TEXT("%s: Hoehe"), Case.Name), float(Measure.BoundsMax.Z - Measure.BoundsMin.Z), Spec.Height, Spec.Height * 0.05f);
		// Schraege Flaechen werden auf eine Achse projiziert und bekommen dadurch etwas weniger Texel - darum 3 %
		TestEqual(FString::Printf(TEXT("%s: Texeldichte 1024 px/m"), Case.Name), Measure.TexelDensity, 1024.f, 30.f);
	}

	// 3) Fehler werden erkannt
	const FMilBaseBodySpec Tank = MakeSpec(EMilBaseBodyLayout::Tracked, EMilTurretKind::Large, 2, 4);
	FMilBaseBodyMesh Mesh;
	BaseBody::Build(Tank, Mesh);
	const FMilModelMeasure Good = ModelCheck::Measure(Mesh, true, true);
	auto HasError = [&](const FMilModelMeasure& M, const FMilBaseBodySpec& S, const TCHAR* Part)
	{
		return ModelCheck::Check(M, S, Limits).Errors.ContainsByPredicate([Part](const FString& E) { return E.Contains(Part); });
	};
	FMilModelMeasure NoSocket = Good;
	NoSocket.Sockets.RemoveAll([](const FMilModelSocket& S) { return S.Name == FName(TEXT("Muzzle_1")); });
	TestTrue(TEXT("fehlender Socket"), HasError(NoSocket, Tank, TEXT("Socket fehlt: Muzzle_1")));
	FMilBaseBodySpec MoreStations = Tank;
	MoreStations.Stations = 3;
	TestTrue(TEXT("Definition mit mehr Stationen als Sockets"), HasError(Good, MoreStations, TEXT("Socket fehlt: Gun_2")));
	FMilModelMeasure Mirrored = Good;
	for (FMilModelSocket& S : Mirrored.Sockets)
	{
		S.Location.X = -S.Location.X;
	}
	Swap(Mirrored.BoundsMin.X, Mirrored.BoundsMax.X);
	Mirrored.BoundsMin.X = -Mirrored.BoundsMin.X;
	Mirrored.BoundsMax.X = -Mirrored.BoundsMax.X;
	TestTrue(TEXT("vertauschte Achse (Muendung hinten)"), HasError(Mirrored, Tank, TEXT("Achsen vertauscht")));
	FMilModelMeasure Lifted = Good;
	Lifted.BoundsMin.Z += 50.f;
	Lifted.BoundsMax.Z += 50.f;
	TestTrue(TEXT("Ursprung nicht am Boden"), HasError(Lifted, Tank, TEXT("Ursprung nicht am Boden")));
	FMilModelMeasure Scaled = Good;
	Scaled.BoundsMin *= 100.f;
	Scaled.BoundsMax *= 100.f;
	TestTrue(TEXT("falscher Massstab (Meter statt Zentimeter)"), HasError(Scaled, Tank, TEXT("Breite")));
	FMilModelMeasure NoNanite = Good;
	NoNanite.bNanite = false;
	TestTrue(TEXT("Nanite aus"), HasError(NoNanite, Tank, TEXT("Nanite aus")));
	FMilModelMeasure Unlicensed = Good;
	Unlicensed.bLicensed = false;
	TestTrue(TEXT("ohne Lizenz"), HasError(Unlicensed, Tank, TEXT("Lizenzregister")));
	FMilModelMeasure Slots = Good;
	Slots.MaterialSlots = 3;
	TestTrue(TEXT("zu viele Werkstoffplaetze"), HasError(Slots, Tank, TEXT("Werkstoffplaetze")));
	FMilModelMeasure Heavy = Good;
	Heavy.bNanite = false;
	Heavy.Triangles = 40000;
	TestTrue(TEXT("zu viele Dreiecke ohne Nanite"), HasError(Heavy, Tank, TEXT("Dreiecke ohne Nanite")));
	// Nanite: die Quellgeometrie darf gross sein, die Grenze gilt fuer das Rueckfallmodell (FM-3)
	auto FallbackWarning = [&](const FMilModelMeasure& M)
	{
		return ModelCheck::Check(M, Tank, Limits).Warnings.ContainsByPredicate([](const FString& W) { return W.Contains(TEXT("Rueckfallmodell")); });
	};
	FMilModelMeasure Detailed = Good;
	Detailed.Triangles = 60000;
	Detailed.FallbackTriangles = 9000;
	TestFalse(TEXT("Nanite-Quelle gross, Rueckfall klein: kein Hinweis"), FallbackWarning(Detailed));
	Detailed.FallbackTriangles = 30000;
	TestTrue(TEXT("Rueckfallmodell zu gross: Hinweis"), FallbackWarning(Detailed));
	FMilModelMeasure Doubled = Good;
	const FMilModelSocket First = Doubled.Sockets[0];
	Doubled.Sockets.Add(First);
	TestTrue(TEXT("doppelter Socket"), HasError(Doubled, Tank, TEXT("Socket doppelt")));

	// 4) Texeldichte: halbe UV-Kantenlaenge = halbe Dichte
	const TArray<FVector3f> Quad = { FVector3f(0, 0, 0), FVector3f(100, 0, 0), FVector3f(100, 100, 0) };
	const TArray<int32> Tri = { 0, 1, 2 };
	TestEqual(TEXT("1 UV je Meter = 1024 px/m"), ModelCheck::TexelDensity(Quad, { FVector2f(0, 0), FVector2f(1, 0), FVector2f(1, 1) }, Tri), 1024.f, 0.1f);
	TestEqual(TEXT("0,5 UV je Meter = 512 px/m"), ModelCheck::TexelDensity(Quad, { FVector2f(0, 0), FVector2f(0.5f, 0), FVector2f(0.5f, 0.5f) }, Tri), 512.f, 0.1f);
	TestEqual(TEXT("ohne UV-Flaeche nicht messbar"), ModelCheck::TexelDensity(Quad, { FVector2f(0, 0), FVector2f(0, 0), FVector2f(0, 0) }, Tri), -1.f, 1e-6f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
