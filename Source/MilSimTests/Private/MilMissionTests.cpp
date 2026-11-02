#include "Misc/AutomationTest.h"
#include "MilMissions.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UT, UT-M11: Aufklärung, Sichern, Reserve. Reine Funktionen.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReserveTriggerTest, "MilSim.Core.ReserveTrigger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilReserveTriggerTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Missions;
	FMilReserveTrigger None;
	TestTrue(TEXT("ohne Auslöser ist die Bedingung leer"), None.IsDefault());
	TestEqual(TEXT("ohne Auslöser greift die Reserve nicht von selbst ein"),
		ShouldCommitReserve(None, 0.1f, 100.f, 9999.f), EMilCommitReason::None);

	FMilReserveTrigger Weak;
	Weak.NeighbourStrengthBelow = 0.5f;
	TestEqual(TEXT("ueber der Grenze bleibt sie zurueck"),
		ShouldCommitReserve(Weak, 0.6f, -1.f, 0.f), EMilCommitReason::None);
	TestEqual(TEXT("unter der Grenze greift sie ein"),
		ShouldCommitReserve(Weak, 0.4f, -1.f, 0.f), EMilCommitReason::NeighbourWeak);
	// Unbekannte Staerke darf nichts ausloesen - sonst greift die Reserve ein, bevor etwas geschehen ist
	TestEqual(TEXT("unbekannte Staerke loest nichts aus"),
		ShouldCommitReserve(Weak, -1.f, -1.f, 0.f), EMilCommitReason::None);

	FMilReserveTrigger Close;
	Close.EnemyWithinCm = 20000.f;
	TestEqual(TEXT("ferner Gegner loest nicht aus"),
		ShouldCommitReserve(Close, -1.f, 30000.f, 0.f), EMilCommitReason::None);
	TestEqual(TEXT("naher Gegner loest aus"),
		ShouldCommitReserve(Close, -1.f, 15000.f, 0.f), EMilCommitReason::EnemyClose);
	TestEqual(TEXT("kein gemeldeter Gegner loest nichts aus"),
		ShouldCommitReserve(Close, -1.f, -1.f, 0.f), EMilCommitReason::None);

	FMilReserveTrigger Late;
	Late.AfterSeconds = 300.f;
	TestEqual(TEXT("vor Ablauf bleibt sie zurueck"),
		ShouldCommitReserve(Late, -1.f, -1.f, 299.f), EMilCommitReason::None);
	TestEqual(TEXT("nach Ablauf greift sie ein"),
		ShouldCommitReserve(Late, -1.f, -1.f, 300.f), EMilCommitReason::TimeElapsed);

	// Mehrere Auslöser: Der geschwaechte Nachbar ist der eigentliche Grund, die Zeit nur der Rueckfall
	FMilReserveTrigger Both;
	Both.NeighbourStrengthBelow = 0.5f;
	Both.AfterSeconds = 100.f;
	TestEqual(TEXT("der Nachbar zaehlt vor der Zeit"),
		ShouldCommitReserve(Both, 0.3f, -1.f, 200.f), EMilCommitReason::NeighbourWeak);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSecurePostsTest, "MilSim.Core.SecurePosts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilSecurePostsTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Missions;
	const FVector2D Centre(1000.f, -2000.f);

	// Ein Mann sichert, wo er steht - kein Ring aus einem Posten
	TArray<FVector2D> One;
	SecurePosts(Centre, 5000.f, 1, 0.f, One);
	TestEqual(TEXT("ein Posten"), One.Num(), 1);
	TestEqual(TEXT("und zwar in der Mitte"), One[0], Centre);

	// Acht Posten auf einem Ring: gleich weit von der Mitte, gleich weit voneinander
	TArray<FVector2D> Ring;
	SecurePosts(Centre, 5000.f, 8, 0.f, Ring);
	TestEqual(TEXT("acht Posten"), Ring.Num(), 8);
	for (int32 Index = 0; Index < Ring.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("Posten %d steht auf dem Ring"), Index),
			FMath::IsNearlyEqual(static_cast<float>(FVector2D::Distance(Centre, Ring[Index])), 5000.f, 1.f));
		const FVector2D& Next = Ring[(Index + 1) % Ring.Num()];
		TestTrue(FString::Printf(TEXT("Posten %d haelt Abstand zum Nachbarn"), Index),
			FVector2D::Distance(Ring[Index], Next) >= MinPostSpacingCm - 1.f);
	}

	// Viele Posten auf kleinem Ring: Der Radius wird so weit aufgezogen, dass der Abstand stimmt
	TArray<FVector2D> Dense;
	SecurePosts(Centre, 500.f, 12, 0.f, Dense);
	TestEqual(TEXT("zwoelf Posten"), Dense.Num(), 12);
	const float Spacing = static_cast<float>(FVector2D::Distance(Dense[0], Dense[1]));
	TestTrue(FString::Printf(TEXT("der Ring wird aufgezogen (Abstand %.0f cm)"), Spacing),
		Spacing >= MinPostSpacingCm - 1.f);
	TestTrue(TEXT("und ist groesser als gewuenscht"), FVector2D::Distance(Centre, Dense[0]) > 500.f);

	// Blickrichtung: Der erste Posten steht in Richtung Facing
	TArray<FVector2D> Facing;
	SecurePosts(FVector2D::ZeroVector, 5000.f, 4, 90.f, Facing);
	TestTrue(TEXT("der erste Posten steht in Blickrichtung"), Facing[0].Y > 4000.f && FMath::Abs(Facing[0].X) < 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReconLegsTest, "MilSim.Core.ReconLegs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilReconLegsTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Missions;
	const FVector2D From(0.f, 0.f), To(50000.f, 0.f);	// 500 m

	TArray<FVector2D> Legs;
	ReconLegs(From, To, ReconLegCm, Legs);
	TestTrue(FString::Printf(TEXT("der Spaehtrupp geht in Spruengen (%d)"), Legs.Num()), Legs.Num() > 1);
	TestEqual(TEXT("der letzte Sprung endet am Ziel"), Legs.Last(), To);
	// Kein Sprung ist laenger als vorgegeben - sonst waere es kein Sprung, sondern ein Marsch
	FVector2D Last = From;
	for (int32 Index = 0; Index < Legs.Num(); ++Index)
	{
		const float Length = static_cast<float>(FVector2D::Distance(Last, Legs[Index]));
		TestTrue(FString::Printf(TEXT("Sprung %d ist hoechstens %.0f m lang (%.0f m)"),
			Index, ReconLegCm / 100.f, Length / 100.f), Length <= ReconLegCm + 1.f);
		Last = Legs[Index];
	}

	// Kurze Strecke: ein Sprung
	TArray<FVector2D> Short;
	ReconLegs(From, FVector2D(5000.f, 0.f), ReconLegCm, Short);
	TestEqual(TEXT("kurze Strecke in einem Sprung"), Short.Num(), 1);

	// Null-Strecke: ein Punkt, kein Absturz
	TArray<FVector2D> Same;
	ReconLegs(From, From, ReconLegCm, Same);
	TestEqual(TEXT("ohne Strecke ein Punkt"), Same.Num(), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
