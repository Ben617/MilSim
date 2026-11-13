#include "Misc/AutomationTest.h"
#include "MilStructure.h"
#include "MilTownPlan.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel OG (OG-M1): Ortsplan als reine Rechnung - Strassen, Platz, Grundstuecke mit Eingang zur Strasse, ohne
// Ueberlappung, Zonen und Rollen; reproduzierbar.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTownPlanTest, "MilSim.Core.TownPlan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTownPlanTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Town;
	// Gebaeudearten: Eingang an +X (Haus), an -Y (Reihenhaus), Kirche, Hof, Tankstelle, Schule, Gewerbe
	auto MakeDef = [](const FVector2D& Half, const FVector2D& Entrance)
	{
		UMilStructureDefinition* Def = NewObject<UMilStructureDefinition>();
		Def->HalfExtent = Half;
		Def->Entrances.Add(Entrance);
		return Def;
	};
	TArray<UMilStructureDefinition*> Keep;
	TArray<FKind> Kinds;
	auto Add = [&](const FVector2D& Half, const FVector2D& Entrance, int32 Zones, EMilTownRole Role, float Weight = 1.f)
	{
		UMilStructureDefinition* Def = MakeDef(Half, Entrance);
		Keep.Add(Def);
		FKind& Kind = Kinds.AddDefaulted_GetRef();
		Kind.Definition = Def;
		Kind.Half = Half;
		Kind.FrontYaw = FrontYawOf(*Def);
		Kind.Zones = Zones;
		Kind.Weight = Weight;
		Kind.Role = Role;
	};
	Add(FVector2D(500.f, 600.f), FVector2D(500.f, 0.f), 7, EMilTownRole::House, 2.f);
	Add(FVector2D(400.f, 900.f), FVector2D(0.f, -900.f), MilTownZone::Core | MilTownZone::Middle, EMilTownRole::House);
	Add(FVector2D(1200.f, 700.f), FVector2D(1200.f, 0.f), 7, EMilTownRole::Church);
	Add(FVector2D(800.f, 1000.f), FVector2D(800.f, 0.f), MilTownZone::Outer, EMilTownRole::Farm);
	Add(FVector2D(700.f, 900.f), FVector2D(700.f, 0.f), 7, EMilTownRole::Fuel);
	Add(FVector2D(1200.f, 1500.f), FVector2D(1200.f, 0.f), MilTownZone::Middle, EMilTownRole::School);
	Add(FVector2D(1500.f, 2000.f), FVector2D(1500.f, 0.f), MilTownZone::Outer | MilTownZone::Middle, EMilTownRole::Industry);

	TestEqual(TEXT("Eingang +X: Front 0 Grad"), FrontYawOf(*Keep[0]), 0.f);
	TestEqual(TEXT("Eingang -Y: Front -90 Grad"), FrontYawOf(*Keep[1]), -90.f);
	TestTrue(TEXT("Ueberlappung erkannt"), BoxesOverlap(FVector2D(0, 0), FVector2D(100, 100), 0.f, FVector2D(150, 0), FVector2D(100, 100), 45.f));
	TestFalse(TEXT("getrennte Rechtecke"), BoxesOverlap(FVector2D(0, 0), FVector2D(100, 100), 0.f, FVector2D(300, 0), FVector2D(100, 100), 0.f));

	const auto Always = [](const FVector2D&, const FVector2D&, float) { return true; };
	FPlan Town, Village, Hamlet, Again;
	Plan({ FVector2D(0.f, 0.f), 30.f, 3, 7u }, Kinds, Always, Town);
	Plan({ FVector2D(0.f, 0.f), 30.f, 2, 7u }, Kinds, Always, Village);
	Plan({ FVector2D(0.f, 0.f), 30.f, 1, 7u }, Kinds, Always, Hamlet);
	Plan({ FVector2D(0.f, 0.f), 30.f, 3, 7u }, Kinds, Always, Again);
	AddInfo(FString::Printf(TEXT("Kleinstadt %d Gebaeude/%d Strassen, Dorf %d/%d, Weiler %d/%d"),
		Town.Lots.Num(), Town.Streets.Num(), Village.Lots.Num(), Village.Streets.Num(), Hamlet.Lots.Num(), Hamlet.Streets.Num()));
	TestTrue(TEXT("Kleinstadt groesser als Dorf groesser als Weiler"), Town.Lots.Num() > Village.Lots.Num() && Village.Lots.Num() > Hamlet.Lots.Num());
	TestTrue(TEXT("Kleinstadt mindestens 50 Gebaeude"), Town.Lots.Num() >= 50);
	TestTrue(TEXT("Dorf 15 bis 40 Gebaeude"), Village.Lots.Num() >= 15 && Village.Lots.Num() <= 40);
	TestTrue(TEXT("Weiler 2 bis 10 Gebaeude"), Hamlet.Lots.Num() >= 2 && Hamlet.Lots.Num() <= 10);
	TestTrue(TEXT("Kleinstadt hat Nebenstrassen"), Town.Streets.Num() >= 6);
	TestEqual(TEXT("zwei Ortsausgaenge"), Town.Exits.Num(), 2);
	TestTrue(TEXT("Platz in Dorf und Kleinstadt, nicht im Weiler"), Town.SquareRadius > 0.f && Village.SquareRadius > 0.f && Hamlet.SquareRadius == 0.f);
	TestTrue(TEXT("reproduzierbar"), Again.Lots.Num() == Town.Lots.Num() && Again.Lots.Num() > 0 && Again.Lots.Last().Location.Equals(Town.Lots.Last().Location));

	// Keine Ueberlappung, keine Strasse durch ein Haus, Eingang zeigt zur naechsten Strasse
	int32 Overlaps = 0, OnStreet = 0, FacingStreet = 0;
	TMap<EMilTownRole, int32> Roles;
	TMap<int32, int32> Zones;
	for (int32 i = 0; i < Town.Lots.Num(); ++i)
	{
		const FLot& Lot = Town.Lots[i];
		const FKind& Kind = Kinds[Lot.Kind];
		Roles.FindOrAdd(Kind.Role)++;
		Zones.FindOrAdd(Lot.Zone)++;
		for (int32 j = i + 1; j < Town.Lots.Num(); ++j)
		{
			Overlaps += BoxesOverlap(Lot.Location, Kind.Half, Lot.Yaw, Town.Lots[j].Location, Kinds[Town.Lots[j].Kind].Half, Town.Lots[j].Yaw) ? 1 : 0;
		}
		float Nearest = TNumericLimits<float>::Max();
		const FStreet* NearestStreet = nullptr;
		for (const FStreet& Street : Town.Streets)
		{
			const float D = DistanceToPolyline(Lot.Location, Street.Points);
			OnStreet += D < Street.Width * 0.5f ? 1 : 0;
			if (D < Nearest)
			{
				Nearest = D;
				NearestStreet = &Street;
			}
		}
		// Eingangsrichtung: ein Schritt in Richtung Eingang bringt naeher an eine Strasse oder den Platz
		const FVector2D Front = FVector2D(FMath::Cos(FMath::DegreesToRadians(Lot.Yaw + Kind.FrontYaw)), FMath::Sin(FMath::DegreesToRadians(Lot.Yaw + Kind.FrontYaw)));
		const FVector2D Step = Lot.Location + Front * 300.f;
		float NearestStep = TNumericLimits<float>::Max();
		for (const FStreet& Street : Town.Streets)
		{
			NearestStep = FMath::Min(NearestStep, DistanceToPolyline(Step, Street.Points));
		}
		const bool bToSquare = Kind.Role == EMilTownRole::Church && FVector2D::Distance(Step, Town.Square) < FVector2D::Distance(Lot.Location, Town.Square);
		FacingStreet += (NearestStep < Nearest || bToSquare) ? 1 : 0;
	}
	TestEqual(TEXT("keine Gebaeude ueberlappen"), Overlaps, 0);
	TestEqual(TEXT("kein Gebaeude auf einer Strasse"), OnStreet, 0);
	TestTrue(FString::Printf(TEXT("Eingaenge zur Strasse (%d von %d)"), FacingStreet, Town.Lots.Num()), FacingStreet * 10 >= Town.Lots.Num() * 9);
	TestTrue(TEXT("Kirche gesetzt"), Roles.FindRef(EMilTownRole::Church) == 1);
	TestTrue(TEXT("Tankstelle gesetzt"), Roles.FindRef(EMilTownRole::Fuel) >= 1);
	TestTrue(TEXT("Gewerbe gesetzt"), Roles.FindRef(EMilTownRole::Industry) >= 1);
	TestTrue(TEXT("Schule gesetzt"), Roles.FindRef(EMilTownRole::School) == 1);
	TestTrue(TEXT("Hoefe am Rand"), Roles.FindRef(EMilTownRole::Farm) >= 1);
	TestTrue(TEXT("alle drei Zonen bebaut"), Zones.FindRef(MilTownZone::Core) > 0 && Zones.FindRef(MilTownZone::Middle) > 0 && Zones.FindRef(MilTownZone::Outer) > 0);

	// Bauplatzpruefung der Welt wird beachtet: alles westlich von x = 0 verboten
	FPlan East;
	Plan({ FVector2D(0.f, 0.f), 0.f, 3, 7u }, Kinds, [](const FVector2D& At, const FVector2D&, float) { return At.X > 0.f; }, East);
	int32 West = 0;
	for (const FLot& Lot : East.Lots)
	{
		West += Lot.Location.X <= 0.f ? 1 : 0;
	}
	TestEqual(TEXT("verbotene Bauplaetze bleiben frei"), West, 0);
	TestTrue(TEXT("die andere Seite wird bebaut"), East.Lots.Num() > 10);
	return true;
}

#endif
