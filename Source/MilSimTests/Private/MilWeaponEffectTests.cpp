#include "Misc/AutomationTest.h"
#include "MilBallistics.h"
#include "MilBallisticShell.h"

#if WITH_DEV_AUTOMATION_TESTS

// KA-M8 (C2): Vorhaltepunkt auf ein bewegtes Ziel
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLeadPointTest, "MilSim.Core.WeaponEffect.Lead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilLeadPointTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Ballistics;
	const FVector Muzzle(0.f, 0.f, 150.f);
	const FVector Target(100000.f, 0.f, 150.f);		// 1 km voraus
	const FVector Across(0.f, 1500.f, 0.f);			// 15 m/s quer (54 km/h)
	const float Rifle = 90000.f;					// 900 m/s

	// Stehendes Ziel bleibt, wo es ist
	TestTrue(TEXT("Stehendes Ziel: kein Vorhalt"), LeadPoint(Muzzle, Target, FVector::ZeroVector, Rifle).Equals(Target, 0.1f));
	// Ohne Geschossgeschwindigkeit keine Rechnung (Daten unvollstaendig)
	TestTrue(TEXT("Ohne Geschossgeschwindigkeit: kein Vorhalt"), LeadPoint(Muzzle, Target, Across, 0.f).Equals(Target, 0.1f));

	// Querfahrendes Ziel: Flugzeit 1000 m / 900 m/s = 1,11 s -> rund 16,7 m Vorhalt in Fahrtrichtung
	const FVector Lead = LeadPoint(Muzzle, Target, Across, Rifle);
	const float Offset = static_cast<float>(Lead.Y - Target.Y);
	AddInfo(FString::Printf(TEXT("1 km, 15 m/s quer, 900 m/s: Vorhalt %.2f m"), Offset / 100.f));
	TestTrue(FString::Printf(TEXT("Vorhalt in Fahrtrichtung (%.1f m)"), Offset / 100.f), Offset > 1600.f && Offset < 1750.f);
	TestTrue(TEXT("Vorhalt nur quer, nicht in der Tiefe"), FMath::IsNearlyEqual(static_cast<float>(Lead.X), static_cast<float>(Target.X), 1.f));

	// Je langsamer das Geschoss, desto groesser der Vorhalt
	const FVector Slow = LeadPoint(Muzzle, Target, Across, 20000.f);	// Lenkflugkoerper 200 m/s
	TestTrue(TEXT("Langsames Geschoss: groesserer Vorhalt"), Slow.Y > Lead.Y * 4.f);
	AddInfo(FString::Printf(TEXT("Dasselbe Ziel mit 200 m/s: Vorhalt %.2f m"), (Slow.Y - Target.Y) / 100.f));

	// Entgegenkommendes Ziel: Vorhalt nach vorn, nicht nach hinten
	const FVector Towards = LeadPoint(Muzzle, Target, FVector(-1500.f, 0.f, 0.f), Rifle);
	TestTrue(TEXT("Entgegenkommendes Ziel: naeher"), Towards.X < Target.X);

	// Reproduzierbar
	TestTrue(TEXT("Zweiter Aufruf, gleiches Ergebnis"), LeadPoint(Muzzle, Target, Across, Rifle).Equals(Lead, 0.001f));
	return true;
}

// KA-M8 (C4): Fallkurve der Kugel - die Erhoehung trifft, die Bahn faellt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBulletDropTest, "MilSim.Core.WeaponEffect.Drop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilBulletDropTest::RunTest(const FString& Parameters)
{
	const FVector Muzzle(0.f, 0.f, 150.f);
	const float Speed = 90000.f;	// 900 m/s
	// Dieselbe Bahn, die das Geschoss im Spiel fliegt: Erhoehung loesen, dann in 20-Hz-Schritten fallen lassen
	auto Simulate = [&](float DistanceCm, float& OutDropCm, float& OutMissCm)
	{
		const FVector Target(DistanceCm, 0.f, 150.f);
		FVector Velocity;
		if (!MilSim::Shell::VelocityForSpeed(Muzzle, Target, Speed, false, Velocity))
		{
			return false;
		}
		// Ohne Erhoehung: wie viel faellt die Kugel auf dieser Strecke?
		const float Time = DistanceCm / Speed;
		OutDropCm = 0.5f * MilSim::Shell::Gravity * Time * Time;
		// Mit Erhoehung: wo kreuzt die Bahn die Zielentfernung?
		FVector Position = Muzzle;
		FVector V = Velocity;
		const float Step = 1.f / 20.f;
		FVector Previous = Position;
		for (int32 i = 0; i < 400 && Position.X < DistanceCm; ++i)
		{
			Previous = Position;
			V.Z -= MilSim::Shell::Gravity * Step;
			Position += V * Step;
		}
		// Zwischen den beiden letzten Stuetzpunkten auf die Zielentfernung interpolieren
		const float Span = static_cast<float>(Position.X - Previous.X);
		const float Alpha = Span > 1.f ? (DistanceCm - static_cast<float>(Previous.X)) / Span : 0.f;
		const float HeightAtTarget = static_cast<float>(FMath::Lerp(Previous.Z, Position.Z, Alpha));
		OutMissCm = FMath::Abs(HeightAtTarget - 150.f);
		return true;
	};

	float Drop = 0.f, Miss = 0.f;
	if (TestTrue(TEXT("Bahn auf 600 m loesbar"), Simulate(60000.f, Drop, Miss)))
	{
		AddInfo(FString::Printf(TEXT("600 m: Fall ohne Erhoehung %.2f m, Abweichung mit Erhoehung %.2f m"), Drop / 100.f, Miss / 100.f));
		// Ohne Erhoehung faellt die Kugel auf 600 m rund 2,2 m - das ist der Unterschied zur alten geraden Bahn
		TestTrue(FString::Printf(TEXT("Fall auf 600 m ist spuerbar (%.2f m)"), Drop / 100.f), Drop > 150.f);
		// Mit Erhoehung trifft sie: der Schritt von 1/20 s ist die einzige Ungenauigkeit
		TestTrue(FString::Printf(TEXT("Mit Erhoehung trifft die Bahn (%.2f m daneben)"), Miss / 100.f), Miss < 50.f);
	}
	if (TestTrue(TEXT("Bahn auf 150 m loesbar"), Simulate(15000.f, Drop, Miss)))
	{
		AddInfo(FString::Printf(TEXT("150 m: Fall ohne Erhoehung %.3f m"), Drop / 100.f));
		// Auf kurze Entfernung ist der Fall bedeutungslos - deshalb bleibt es dort beim Sofortstrahl
		TestTrue(FString::Printf(TEXT("Fall auf 150 m unter 15 cm (%.1f cm)"), Drop), Drop < 15.f);
	}

	// Die Erhoehung zeigt nach oben und waechst mit der Entfernung
	FVector Near, Far;
	const bool bNear = MilSim::Shell::VelocityForSpeed(Muzzle, FVector(20000.f, 0.f, 150.f), Speed, false, Near);
	const bool bFar = MilSim::Shell::VelocityForSpeed(Muzzle, FVector(80000.f, 0.f, 150.f), Speed, false, Far);
	if (TestTrue(TEXT("Beide Bahnen loesbar"), bNear && bFar))
	{
		TestTrue(TEXT("Erhoehung zeigt nach oben"), Far.Z > 0.f);
		TestTrue(TEXT("Weiteres Ziel braucht mehr Erhoehung"), Far.Z > Near.Z);
	}
	return true;
}

#endif
