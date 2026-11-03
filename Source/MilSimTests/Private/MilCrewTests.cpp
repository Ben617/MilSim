#include "Misc/AutomationTest.h"
#include "MilCrew.h"
#include "MilGameplayTags.h"
#include "MilOrganizationModel.h"
#include "MilVehicleDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Besatzungsregeln (P5-M3): Sitzverteilung, Nachruecken, Faehigkeiten, eigene Gruppe, Sitzwechsel
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCrewRulesTest, "MilSim.Core.Crew.SeatsAndReplacement",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCrewRulesTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Crew;
	UMilVehicleDefinition* Jeep = NewObject<UMilVehicleDefinition>();
	auto Seat = [](const FGameplayTag& Role, int32 Station = -1)
	{
		FMilVehicleSeatDef S;
		S.Role = Role;
		S.WeaponStation = Station;
		return S;
	};
	// Sitzreihenfolge absichtlich gemischt: Mitfahrer, Kommandant, Fahrer, Schuetze, Mitfahrer
	Jeep->Seats = { Seat(MilSimTags::SeatRole_Passenger), Seat(MilSimTags::SeatRole_Commander), Seat(MilSimTags::SeatRole_Driver),
		Seat(MilSimTags::SeatRole_Gunner, 0), Seat(MilSimTags::SeatRole_Passenger) };

	TestTrue(TEXT("Prioritaet Fahrer < Schuetze < Kommandant < Mitfahrer"), SeatPriority(MilSimTags::SeatRole_Driver) < SeatPriority(MilSimTags::SeatRole_Gunner)
		&& SeatPriority(MilSimTags::SeatRole_Gunner) < SeatPriority(MilSimTags::SeatRole_Commander)
		&& SeatPriority(MilSimTags::SeatRole_Commander) < SeatPriority(MilSimTags::SeatRole_Passenger));

	// Zwei leere Jeeps, 9 Soldaten, Fuehrer U1
	TArray<FMilUnitId> Empty;
	Empty.Init(FMilUnitId(), 5);
	TArray<FMilUnitId> Units;
	for (uint32 i = 1; i <= 9; ++i) { Units.Add(FMilUnitId(i)); }
	TArray<FSeatAssignment> Out;
	AssignSeats({ FVehicleSeats{ Jeep, Empty }, FVehicleSeats{ Jeep, Empty } }, Units, FMilUnitId(1), Out);
	TestEqual(TEXT("9 Soldaten verteilt"), Out.Num(), 9);
	const FSeatAssignment* Leader = Out.FindByPredicate([](const FSeatAssignment& A) { return A.Unit == FMilUnitId(1); });
	TestTrue(TEXT("Fuehrer auf Kommandantensitz des ersten Jeeps"), Leader && Leader->VehicleIndex == 0 && Leader->Seat == 1);
	auto SeatOf = [&Out](uint32 U) { const FSeatAssignment* A = Out.FindByPredicate([U](const FSeatAssignment& X) { return X.Unit == FMilUnitId(U); }); return A ? TPair<int32, int32>(A->VehicleIndex, A->Seat) : TPair<int32, int32>(-1, -1); };
	TestTrue(TEXT("U2 faehrt Jeep 1"), SeatOf(2) == TPair<int32, int32>(0, 2));
	TestTrue(TEXT("U3 faehrt Jeep 2"), SeatOf(3) == TPair<int32, int32>(1, 2));
	TestTrue(TEXT("U4/U5 Schuetzen"), SeatOf(4) == TPair<int32, int32>(0, 3) && SeatOf(5) == TPair<int32, int32>(1, 3));
	TestTrue(TEXT("U6 Kommandant Jeep 2"), SeatOf(6) == TPair<int32, int32>(1, 1));
	TSet<TPair<int32, int32>> Used;
	for (const FSeatAssignment& A : Out) { Used.Add(TPair<int32, int32>(A.VehicleIndex, A.Seat)); }
	TestEqual(TEXT("Kein Sitz doppelt"), Used.Num(), 9);

	// Ueberzaehlige bleiben draussen; belegte Sitze werden nicht vergeben
	TArray<FMilUnitId> Partly = Empty;
	Partly[2] = FMilUnitId(99); // Fahrer schon da
	AssignSeats({ FVehicleSeats{ Jeep, Partly } }, Units, FMilUnitId(), Out);
	TestEqual(TEXT("Nur 4 freie Sitze"), Out.Num(), 4);
	TestFalse(TEXT("Fahrersitz nicht neu vergeben"), Out.ContainsByPredicate([](const FSeatAssignment& A) { return A.Seat == 2; }));
	TestTrue(TEXT("Ohne Fuehrer: erster auf den Schuetzensitz"), Out[0].Unit == FMilUnitId(1) && Out[0].Seat == 3);

	// Faehigkeiten und Nachruecken: Fahrer U10 und Schuetze U12 fallen aus -> Mitfahrer U13 und U14 ruecken nach
	TArray<FMilUnitId> Crew = { FMilUnitId(13), FMilUnitId(11), FMilUnitId(10), FMilUnitId(12), FMilUnitId(14) };
	TSet<FMilUnitId> Down = { FMilUnitId(10), FMilUnitId(12) };
	auto CanAct = [&Down](FMilUnitId U) { return !Down.Contains(U); };
	TestFalse(TEXT("Ohne faehigen Fahrer nicht fahrbereit"), HasRole(*Jeep, Crew, MilSimTags::SeatRole_Driver, CanAct));
	TestFalse(TEXT("Station ohne Bediener"), CanOperateStation(*Jeep, Crew, 0, CanAct));
	TArray<TPair<int32, int32>> Moves;
	ComputeReplacements(*Jeep, Crew, CanAct, Moves);
	TestEqual(TEXT("Zwei Nachruecker"), Moves.Num(), 2);
	TestTrue(TEXT("Mitfahrer (Sitz 0) -> Fahrer (Sitz 2)"), Moves.IsValidIndex(0) && Moves[0] == TPair<int32, int32>(0, 2));
	TestTrue(TEXT("Mitfahrer (Sitz 4) -> Schuetze (Sitz 3)"), Moves.IsValidIndex(1) && Moves[1] == TPair<int32, int32>(4, 3));
	for (const TPair<int32, int32>& Move : Moves) { Swap(Crew[Move.Key], Crew[Move.Value]); }
	TestTrue(TEXT("Danach fahrbereit"), HasRole(*Jeep, Crew, MilSimTags::SeatRole_Driver, CanAct));
	TestTrue(TEXT("Station bedient"), CanOperateStation(*Jeep, Crew, 0, CanAct));
	// Nur noch der Kommandant, Fahrer ausgefallen: Kommandant rueckt auf den Fahrersitz
	TArray<FMilUnitId> OnlyCommander = { FMilUnitId(), FMilUnitId(11), FMilUnitId(10), FMilUnitId(), FMilUnitId() };
	ComputeReplacements(*Jeep, OnlyCommander, CanAct, Moves);
	TestTrue(TEXT("Kommandant -> Fahrer"), Moves.Num() == 1 && Moves[0] == TPair<int32, int32>(1, 2));
	// Freiwillig geraeumter Fahrersitz bleibt frei
	TArray<FMilUnitId> Vacated = { FMilUnitId(13), FMilUnitId(11), FMilUnitId(), FMilUnitId(), FMilUnitId() };
	ComputeReplacements(*Jeep, Vacated, CanAct, Moves);
	TestEqual(TEXT("Leerer Sitz: kein Nachruecken"), Moves.Num(), 0);

	// Sitzwechsel
	// Nach dem Nachruecken: [U10 (ausgefallen), U11, U13, U14, U12 (ausgefallen)] -> kein freier Sitz
	TestEqual(TEXT("Kein freier Sitz"), NextFreeSeat(Crew, 0), INDEX_NONE);
	TArray<FMilUnitId> Full = { FMilUnitId(1), FMilUnitId(2), FMilUnitId(3), FMilUnitId(4), FMilUnitId(5) };
	TestEqual(TEXT("Voll: kein freier Sitz"), NextFreeSeat(Full, 2), INDEX_NONE);
	TArray<FMilUnitId> OneFree = Full;
	OneFree[0] = FMilUnitId();
	TestEqual(TEXT("Zyklisch zum freien Sitz 0"), NextFreeSeat(OneFree, 3), 0);

	// Eigene Gruppe: Gruppe mit Trupp; Fahrzeug der Gruppe -> Gruppe und Trupp ja, Nachbargruppe nein
	FMilOrganizationModel Model;
	FMilOrgId Platoon, Squad, Team, Other;
	Model.AddOrg(TEXT("Zug"), FGameplayTag(), FMilOrgId(), Platoon);
	Model.AddOrg(TEXT("Gruppe"), FGameplayTag(), Platoon, Squad);
	Model.AddOrg(TEXT("Trupp"), FGameplayTag(), Squad, Team);
	Model.AddOrg(TEXT("Andere"), FGameplayTag(), Platoon, Other);
	Model.AssignUnit(FMilUnitId(1), Squad);
	Model.AssignUnit(FMilUnitId(2), Team);
	Model.AssignUnit(FMilUnitId(3), Other);
	Model.AssignUnit(FMilUnitId(4), Platoon);
	TestTrue(TEXT("Gruppe selbst"), IsOwnGroup(Model, Squad, FMilUnitId(1)));
	TestTrue(TEXT("Trupp der Gruppe"), IsOwnGroup(Model, Squad, FMilUnitId(2)));
	TestFalse(TEXT("Nachbargruppe"), IsOwnGroup(Model, Squad, FMilUnitId(3)));
	TestFalse(TEXT("Zugfuehrer (uebergeordnet)"), IsOwnGroup(Model, Squad, FMilUnitId(4)));
	TestFalse(TEXT("Ohne Fahrzeug-Org"), IsOwnGroup(Model, FMilOrgId(), FMilUnitId(1)));

	// Zusammenhalt beim Aufsitzen (Spieltest-Befund S4-1, 2026-11-03): "Gruppen sitzen gemischt auf".
	// Zwei Trupps zu vier Mann, zwei Jeeps mit je fuenf Sitzen. Ohne Zusammenhalt verteilt die Sitzprioritaet
	// sie ueber beide Fahrzeuge (erst beide Fahrer, dann beide Schuetzen ...) - genau der Befund.
	{
		TArray<FMilUnitId> Both;
		TArray<int32> Groups;
		for (uint32 i = 1; i <= 8; ++i)
		{
			Both.Add(FMilUnitId(i));
			Groups.Add(i <= 4 ? 10 : 20);	// 1. Trupp U1-U4, 2. Trupp U5-U8
		}
		auto Any = [](FMilUnitId, const FMilVehicleSeatDef&) { return true; };
		TArray<FSeatAssignment> Mixed;
		AssignSeats({ FVehicleSeats{ Jeep, Empty }, FVehicleSeats{ Jeep, Empty } }, Both, FMilUnitId(), Mixed, Any);
		auto VehicleOfGroup = [](const TArray<FSeatAssignment>& In, uint32 First, uint32 Last)
		{
			TSet<int32> Used;
			for (const FSeatAssignment& A : In)
			{
				if (A.Unit.Value >= First && A.Unit.Value <= Last) { Used.Add(A.VehicleIndex); }
			}
			return Used.Num();
		};
		AddInfo(FString::Printf(TEXT("ohne Zusammenhalt: 1. Trupp auf %d Fahrzeugen, 2. Trupp auf %d"),
			VehicleOfGroup(Mixed, 1, 4), VehicleOfGroup(Mixed, 5, 8)));
		TestEqual(TEXT("ohne Zusammenhalt ist der 1. Trupp geteilt"), VehicleOfGroup(Mixed, 1, 4), 2);

		TArray<FSeatAssignment> Together;
		AssignSeats({ FVehicleSeats{ Jeep, Empty }, FVehicleSeats{ Jeep, Empty } }, Both, FMilUnitId(2), Together, Any, Groups);
		TestEqual(TEXT("alle acht sitzen auf"), Together.Num(), 8);
		TestEqual(TEXT("1. Trupp in einem Fahrzeug"), VehicleOfGroup(Together, 1, 4), 1);
		TestEqual(TEXT("2. Trupp in einem Fahrzeug"), VehicleOfGroup(Together, 5, 8), 1);
		const FSeatAssignment* A1 = Together.FindByPredicate([](const FSeatAssignment& A) { return A.Unit == FMilUnitId(1); });
		const FSeatAssignment* A5 = Together.FindByPredicate([](const FSeatAssignment& A) { return A.Unit == FMilUnitId(5); });
		TestTrue(TEXT("die Truppe teilen sich kein Fahrzeug"), A1 && A5 && A1->VehicleIndex != A5->VehicleIndex);
		// Der Fuehrer wird vor den Teilverbaenden gesetzt und bekommt den ersten freien Kommandantensitz -
		// sonst bliebe er als Letzter uebrig und saesse auf einem Mitfahrersitz. Sein eigener Trupp faehrt
		// anschliessend bevorzugt in seinem Fahrzeug.
		const FSeatAssignment* Lead = Together.FindByPredicate([](const FSeatAssignment& A) { return A.Unit == FMilUnitId(2); });
		TestTrue(TEXT("der Fuehrer sitzt auf dem Kommandantensitz seines eigenen Fahrzeugs"),
			Lead && Lead->Seat == 1 && A1 && Lead->VehicleIndex == A1->VehicleIndex);
		// Jeder Jeep hat einen Fahrer - sonst stuende er
		for (int32 v = 0; v < 2; ++v)
		{
			TestTrue(FString::Printf(TEXT("Jeep %d hat einen Fahrer"), v + 1),
				Together.ContainsByPredicate([v](const FSeatAssignment& A) { return A.VehicleIndex == v && A.Seat == 2; }));
		}

		// Mehr Soldaten als Platz im eigenen Fahrzeug: der Rest weicht aus, statt zurueckzubleiben
		TArray<FMilUnitId> OneBig;
		TArray<int32> OneGroup;
		for (uint32 i = 1; i <= 8; ++i) { OneBig.Add(FMilUnitId(i)); OneGroup.Add(10); }
		TArray<FSeatAssignment> Spill;
		AssignSeats({ FVehicleSeats{ Jeep, Empty }, FVehicleSeats{ Jeep, Empty } }, OneBig, FMilUnitId(), Spill, Any, OneGroup);
		TestEqual(TEXT("ein Trupp von acht nutzt beide Jeeps"), Spill.Num(), 8);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
