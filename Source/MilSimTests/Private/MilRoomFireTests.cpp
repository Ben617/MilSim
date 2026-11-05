#include "Misc/AutomationTest.h"
#include "MilBuildingLayout.h"
#include "MilRoomFire.h"

#if WITH_DEV_AUTOMATION_TESTS

// KA-M10 (C6): Brand im Gebaeude - Ausbreitung ueber den Raumgraph, Wind, Rauch im Treppenhaus, Loeschen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoomFireSpreadTest, "MilSim.Core.RoomFire.Spread",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilRoomFireSpreadTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::RoomFire;
	// Wohnhaus 10 x 8 m, drei Geschosse, Eingang hinten (wie im Grundrisstest)
	FMilBuildingParams BuildingParams;
	BuildingParams.RoomSize = 400.f;
	BuildingParams.InteriorPerFloor = 3;
	FMilBuildingLayout Layout;
	const TArray<FVector2D> Entrances = { FVector2D(-500.f, 0.f) };
	MilSim::Building::Generate(FVector2D(500.f, 400.f), 3, Entrances, BuildingParams, Layout);
	if (!TestTrue(TEXT("Grundriss mit Raeumen und Treppen"), Layout.Rooms.Num() > 4 && !Layout.Stairs.IsEmpty()))
	{
		return true;
	}
	FMilRoomFireParams Params;
	const float Dt = 0.5f;	// Schrittweite des Pioniersystems

	// Ein Raum brennt: er waechst, die anderen bleiben zunaechst kalt
	TArray<float> Fire, Smoke;
	Fire.Init(0.f, Layout.Rooms.Num());
	Smoke.Init(0.f, Layout.Rooms.Num());
	Fire[0] = 0.2f;
	FRandomStream Random(1234);
	Step(Layout, Params, 1.f, FVector2D::ZeroVector, 0.f, Dt, Random, Fire, Smoke);
	TestTrue(FString::Printf(TEXT("Feuer waechst im Raum (%.3f)"), Fire[0]), Fire[0] > 0.2f);
	TestTrue(FString::Printf(TEXT("Rauch entsteht im Raum (%.3f)"), Smoke[0]), Smoke[0] > 0.f);

	// Ohne Entzuendlichkeit (Betonbau) greift es nicht ueber
	TArray<float> ConcreteFire, ConcreteSmoke;
	ConcreteFire.Init(0.f, Layout.Rooms.Num());
	ConcreteSmoke.Init(0.f, Layout.Rooms.Num());
	ConcreteFire[0] = 1.f;
	FRandomStream ConcreteRandom(7);
	for (int32 k = 0; k < 200; ++k)
	{
		Step(Layout, Params, 0.f, FVector2D::ZeroVector, 0.f, Dt, ConcreteRandom, ConcreteFire, ConcreteSmoke);
	}
	TestEqual(TEXT("Betonbau: der Brand bleibt in seinem Raum"), BurningRooms(ConcreteFire), 1);

	// Entzuendliches Haus: der Brand erfasst nach und nach das ganze Haus, und er steigt
	TArray<float> HouseFire, HouseSmoke;
	HouseFire.Init(0.f, Layout.Rooms.Num());
	HouseSmoke.Init(0.f, Layout.Rooms.Num());
	HouseFire[0] = 0.3f;
	FRandomStream HouseRandom(99);
	int32 StepsToSecondRoom = 0;
	for (int32 k = 0; k < 400; ++k)
	{
		Step(Layout, Params, 1.f, FVector2D::ZeroVector, 0.f, Dt, HouseRandom, HouseFire, HouseSmoke);
		if (StepsToSecondRoom == 0 && BurningRooms(HouseFire) > 1)
		{
			StepsToSecondRoom = k + 1;
		}
	}
	AddInfo(FString::Printf(TEXT("Brand: zweiter Raum nach %.1f s, nach 200 s brennen %d von %d Raeumen, Brand des Hauses %.2f"),
		StepsToSecondRoom * Dt, BurningRooms(HouseFire), HouseFire.Num(), Intensity(HouseFire)));
	TestTrue(TEXT("Brand greift auf Nachbarraeume ueber"), BurningRooms(HouseFire) > 1);
	TestTrue(FString::Printf(TEXT("Brand des Hauses steigt (%.2f)"), Intensity(HouseFire)), Intensity(HouseFire) > 0.1f);
	int32 TopFloorBurning = 0;
	for (int32 r = 0; r < HouseFire.Num(); ++r)
	{
		TopFloorBurning += HouseFire[r] > 0.f && Layout.Rooms[r].Floor > 0 ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("Feuer steigt in die oberen Geschosse (%d Raeume)"), TopFloorBurning), TopFloorBurning > 0);

	// Rauch steigt im Treppenhaus auf: der Raum ueber dem Treppenhaus bekommt Rauch, auch ohne Feuer
	const FMilBuildingStair& Stair = Layout.Stairs[0];
	if (Layout.Rooms.IsValidIndex(Stair.UpperRoom))
	{
		TArray<float> StairFire, StairSmoke;
		StairFire.Init(0.f, Layout.Rooms.Num());
		StairSmoke.Init(0.f, Layout.Rooms.Num());
		StairFire[Stair.LowerRoom] = 1.f;
		FRandomStream StairRandom(5);
		FMilRoomFireParams NoSpread = Params;
		NoSpread.SpreadChancePerSecond = 0.f;	// nur den Rauch betrachten
		for (int32 k = 0; k < 20; ++k)
		{
			Step(Layout, NoSpread, 1.f, FVector2D::ZeroVector, 0.f, Dt, StairRandom, StairFire, StairSmoke);
		}
		TestTrue(FString::Printf(TEXT("Rauch steigt ins Treppenhaus darueber (%.2f)"), StairSmoke[Stair.UpperRoom]),
			StairSmoke[Stair.UpperRoom] > 0.1f);
		TestEqual(TEXT("ohne Ausbreitung brennt nur ein Raum"), BurningRooms(StairFire), 1);
		TestFalse(TEXT("verrauchter Raum ist unbenutzbar"), IsRoomUsable(NoSpread, StairFire, StairSmoke, Stair.LowerRoom));
	}

	// Wind: in Windrichtung greift es schneller ueber als dagegen (ueber viele Laeufe gemittelt)
	const FVector2D WindDirection(1.f, 0.f);
	int32 WithWind = 0, AgainstWind = 0;
	for (int32 Run = 0; Run < 60; ++Run)
	{
		for (int32 Direction = 0; Direction < 2; ++Direction)
		{
			TArray<float> F, S;
			F.Init(0.f, Layout.Rooms.Num());
			S.Init(0.f, Layout.Rooms.Num());
			F[0] = 0.5f;
			FRandomStream R(Run);
			for (int32 k = 0; k < 10; ++k)
			{
				Step(Layout, Params, 1.f, Direction == 0 ? WindDirection : -WindDirection, 1.f, Dt, R, F, S);
			}
			// Raeume, die in +X vom Startraum liegen (der Wind treibt das Feuer dorthin)
			int32 Downwind = 0;
			for (int32 r = 1; r < F.Num(); ++r)
			{
				Downwind += F[r] > 0.f && Layout.Rooms[r].Floor == Layout.Rooms[0].Floor
					&& Layout.Rooms[r].Center().X > Layout.Rooms[0].Center().X ? 1 : 0;
			}
			if (Direction == 0) { WithWind += Downwind; } else { AgainstWind += Downwind; }
		}
	}
	TestTrue(FString::Printf(TEXT("mit dem Wind greift es weiter (%d gegen %d Raeume)"), WithWind, AgainstWind), WithWind > AgainstWind);

	// Loeschen: so viel Feuer nimmt ein Pionier je Sekunde - und der heisseste Raum ist zu finden
	TArray<float> DouseFire = { 0.2f, 0.9f, 0.f };
	TestEqual(TEXT("heissester Raum"), HottestRoom(DouseFire), 1);
	TestEqual(TEXT("kein Feuer: kein Raum"), HottestRoom(TArray<float>({ 0.f, 0.f })), INDEX_NONE);
	TestFalse(TEXT("brennender Raum ist unbenutzbar"), IsRoomUsable(Params, DouseFire, TArray<float>(), 1));
	TestTrue(TEXT("kalter Raum ist benutzbar"), IsRoomUsable(Params, DouseFire, TArray<float>(), 2));

	// Reproduzierbar: gleicher Zufallsstrom, gleicher Brand (Multiplayer-Grundsatz)
	TArray<float> FirstFire, FirstSmoke, SecondFire, SecondSmoke;
	FirstFire.Init(0.f, Layout.Rooms.Num());
	FirstSmoke.Init(0.f, Layout.Rooms.Num());
	FirstFire[0] = 0.4f;
	SecondFire = FirstFire;
	SecondSmoke = FirstSmoke;
	FRandomStream A(321), B(321);
	for (int32 k = 0; k < 100; ++k)
	{
		Step(Layout, Params, 1.f, WindDirection, 0.5f, Dt, A, FirstFire, FirstSmoke);
		Step(Layout, Params, 1.f, WindDirection, 0.5f, Dt, B, SecondFire, SecondSmoke);
	}
	TestEqual(TEXT("gleicher Zufallsstrom, gleiche Zahl brennender Raeume"), BurningRooms(SecondFire), BurningRooms(FirstFire));
	TestTrue(TEXT("gleicher Zufallsstrom, gleicher Brand"), FMath::IsNearlyEqual(Intensity(SecondFire), Intensity(FirstFire)));
	return true;
}

#endif
