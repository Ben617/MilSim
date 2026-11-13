#include "Misc/AutomationTest.h"
#include "MilFx.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel FX (FX-M1): Teilchenpool - Anzahl, Budget, Ablauf, Verlauf von Groesse und Farbe, Schwerkraft, Verzoegerung,
// Wiederholbarkeit mit gleichem Zufall
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFxCoreTest, "MilSim.Core.Fx",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFxCoreTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Fx;
	FMilFxEffect Effect;
	Effect.Key = TEXT("Test");
	FMilFxEmitter Flash;
	Flash.Layer = EMilFxLayer::Additive;
	Flash.CountMin = 3;
	Flash.CountMax = 5;
	Flash.LifeMin = Flash.LifeMax = 1.f;
	Flash.SizeStart = 100.f;
	Flash.SizeEnd = 300.f;
	Flash.ColorStart = FLinearColor(1.f, 1.f, 1.f, 1.f);
	Flash.ColorEnd = FLinearColor(0.f, 0.f, 0.f, 0.f);
	FMilFxEmitter Smoke;
	Smoke.Layer = EMilFxLayer::Translucent;
	Smoke.CountMin = Smoke.CountMax = 2;
	Smoke.LifeMin = Smoke.LifeMax = 2.f;
	Smoke.Delay = 0.5f;
	Smoke.SpeedMin = Smoke.SpeedMax = 100.f;
	Smoke.FadeIn = 0.5f;
	FMilFxEmitter Debris;
	Debris.Layer = EMilFxLayer::Debris;
	Debris.CountMin = Debris.CountMax = 1;
	Debris.LifeMin = Debris.LifeMax = 3.f;
	Debris.SpeedMin = Debris.SpeedMax = 0.f;
	Debris.Gravity = 1.f;
	Effect.Emitters = { Flash, Smoke, Debris };

	FPool Pool;
	FRandomStream Random(42);
	const int32 Spawned = Pool.Spawn(Effect, FVector::ZeroVector, FVector::UpVector, 1.f, Random);
	TestTrue(FString::Printf(TEXT("Anzahl im Bereich (%d)"), Spawned), Spawned >= 6 && Spawned <= 8);
	TestEqual(TEXT("zwei Rauchteilchen"), Pool.NumIn(EMilFxLayer::Translucent), 2);
	TestEqual(TEXT("ein Truemmerstueck"), Pool.NumIn(EMilFxLayer::Debris), 1);

	// Gleicher Zufall -> gleiche Teilchen
	FPool Again;
	FRandomStream Random2(42);
	Again.Spawn(Effect, FVector::ZeroVector, FVector::UpVector, 1.f, Random2);
	TestEqual(TEXT("wiederholbar: gleiche Zahl"), Again.Num(), Pool.Num());
	TestTrue(TEXT("wiederholbar: gleiche Startgeschwindigkeit"), Again.GetParticles().Last().Velocity.Equals(Pool.GetParticles().Last().Velocity));

	// Verzoegerter Rauch ist zuerst unsichtbar und bewegt sich nicht
	const FParticle* SmokeP = Pool.GetParticles().FindByPredicate([](const FParticle& P) { return P.Layer == EMilFxLayer::Translucent; });
	TestFalse(TEXT("Rauch vor der Verzoegerung unsichtbar"), Evaluate(*SmokeP).bVisible);

	Pool.Step(0.5f, FVector::ZeroVector);
	const FParticle* FlashP = Pool.GetParticles().FindByPredicate([](const FParticle& P) { return P.Layer == EMilFxLayer::Additive; });
	const FLook Mid = Evaluate(*FlashP);
	TestEqual(TEXT("Groesse in der Mitte der Lebenszeit"), Mid.Size, 200.f, 0.5f);
	TestEqual(TEXT("Leuchtstaerke in der Mitte"), Mid.Color.A, 0.5f, 0.01f);
	const FParticle* DebrisP = Pool.GetParticles().FindByPredicate([](const FParticle& P) { return P.Layer == EMilFxLayer::Debris; });
	TestTrue(TEXT("Truemmer fallen"), DebrisP->Position.Z < 0.f && DebrisP->Velocity.Z < 0.f);

	// Rauch blendet nach der Verzoegerung ein (FadeIn)
	Pool.Step(0.25f, FVector(100.f, 0.f, 0.f));
	SmokeP = Pool.GetParticles().FindByPredicate([](const FParticle& P) { return P.Layer == EMilFxLayer::Translucent; });
	const FLook SmokeLook = Evaluate(*SmokeP);
	TestTrue(TEXT("Rauch sichtbar, aber noch nicht voll"), SmokeLook.bVisible && SmokeLook.Color.A < 0.99f);

	// Ablauf: Blitz nach 1 s weg, Rauch (0,5 + 2 s) noch da, nach 3 s alles weg
	Pool.Step(0.3f, FVector::ZeroVector);
	TestEqual(TEXT("Blitz abgelaufen"), Pool.NumIn(EMilFxLayer::Additive), 0);
	TestEqual(TEXT("Rauch lebt noch"), Pool.NumIn(EMilFxLayer::Translucent), 2);
	Pool.Step(3.f, FVector::ZeroVector);
	TestEqual(TEXT("alles abgelaufen"), Pool.Num(), 0);

	// Budget: volle Saetze nehmen nichts mehr auf
	FPool Small;
	Small.MaxPerLayer = 10;
	FRandomStream Random3(7);
	for (int32 k = 0; k < 10; ++k)
	{
		Small.Spawn(Effect, FVector::ZeroVector, FVector::UpVector, 1.f, Random3);
	}
	TestEqual(TEXT("Budget je Satz"), Small.NumIn(EMilFxLayer::Additive), 10);
	TestEqual(TEXT("anderer Satz unabhaengig"), Small.NumIn(EMilFxLayer::Debris), 10);
	TestTrue(TEXT("verworfene Teilchen gezaehlt"), Small.NumDropped() > 0);

	// Streifen: Laenge aus Geschwindigkeit
	FParticle Tracer;
	Tracer.Shape = EMilFxShape::Streak;
	Tracer.Velocity = FVector(80000.f, 0.f, 0.f);
	Tracer.Stretch = 0.01f;
	Tracer.SizeStart = Tracer.SizeEnd = 5.f;
	Tracer.Life = 1.f;
	TestEqual(TEXT("Leuchtspur 8 m lang"), Evaluate(Tracer).Length, 800.f, 0.5f);
	return true;
}

#endif
