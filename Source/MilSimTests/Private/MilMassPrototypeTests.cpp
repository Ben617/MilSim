#include "Misc/AutomationTest.h"
#include "MassEntityManager.h"
#include "MassExecutor.h"
#include "MassProcessingContext.h"
#include "MilGameplayTags.h"
#include "MilMassPrototype.h"
#include "MilMovement.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

// Prototyp P3-M2: derselbe Bewegungskern einmal ueber unsere parallelen Arrays (= FMilUnitStore-Layout) und einmal als
// Mass-Prozessor ueber einen eigenstaendigen FMassEntityManager (ohne Welt, eigener Takt). Prueft Gleichheit der
// Ergebnisse und misst beide Wege.
namespace MilMassPrototype
{
	struct FArrays
	{
		TArray<FMilUnitTransform> Transforms;
		TArray<FMilUnitMovement> Movements;
		TArray<FMilUnitOrderState> OrderStates;
		TArray<FMilUnitPath> Paths;
	};

	// Reproduzierbarer Ausgangszustand: Raster, je 3 Wegpunkte im Abstand von ~30 m, unterschiedliche Geschwindigkeiten
	FArrays MakeInitialState(int32 Num)
	{
		FArrays A;
		A.Transforms.SetNum(Num);
		A.Movements.SetNum(Num);
		A.OrderStates.SetNum(Num);
		A.Paths.SetNum(Num);
		for (int32 i = 0; i < Num; ++i)
		{
			const FVector Start((i % 100) * 300.f, (i / 100) * 300.f, 0.f);
			A.Transforms[i].Location = Start;
			A.Movements[i].DesiredSpeed = 150.f + (i % 5) * 50.f;
			A.OrderStates[i].State = MilSimTags::UnitState_Moving;
			const FVector Direction = FRotator(0.f, (i * 37) % 360, 0.f).Vector();
			for (int32 w = 1; w <= 3; ++w)
			{
				A.Paths[i].Waypoints.Add(Start + Direction * (3000.f * w) + FVector(0.f, (w % 2) * 1000.f, 0.f));
			}
		}
		return A;
	}

	struct FMassSetup
	{
		TSharedPtr<FMassEntityManager> Manager;
		TArray<FMassEntityHandle> Entities;
		UMilMassMovementPrototypeProcessor* Processor = nullptr;

		explicit FMassSetup(const FArrays& Initial, bool bParallel)
		{
			Manager = MakeShareable(new FMassEntityManager());
			Manager->Initialize();
			const FMassArchetypeHandle Archetype = Manager->CreateArchetype({
				FMilMassTransformFragment::StaticStruct(), FMilMassMovementFragment::StaticStruct(),
				FMilMassOrderStateFragment::StaticStruct(), FMilMassPathFragment::StaticStruct() });
			{
				// Erzeugungskontext freigeben, bevor verarbeitet wird
				TSharedRef<FMassEntityManager::FEntityCreationContext> Context = Manager->BatchCreateEntities(Archetype, Initial.Transforms.Num(), Entities);
			}
			for (int32 i = 0; i < Entities.Num(); ++i)
			{
				Manager->GetFragmentDataChecked<FMilMassTransformFragment>(Entities[i]).Value = Initial.Transforms[i];
				Manager->GetFragmentDataChecked<FMilMassMovementFragment>(Entities[i]).Value = Initial.Movements[i];
				Manager->GetFragmentDataChecked<FMilMassOrderStateFragment>(Entities[i]).Value = Initial.OrderStates[i];
				Manager->GetFragmentDataChecked<FMilMassPathFragment>(Entities[i]).Value = Initial.Paths[i];
			}
			Processor = NewObject<UMilMassMovementPrototypeProcessor>(GetTransientPackage());
			Processor->AddToRoot();
			Processor->bParallel = bParallel;
			Processor->CallInitialize(GetTransientPackage(), Manager.ToSharedRef());
		}

		~FMassSetup()
		{
			Processor->RemoveFromRoot();
		}

		void Step(float DeltaSeconds)
		{
			UMassProcessor* Processors[] = { Processor };
			FMassProcessingContext Context(Manager, DeltaSeconds);
			UE::Mass::Executor::RunProcessorsView(MakeArrayView(Processors), Context);
		}
	};

	void StepArrays(FArrays& A, float DeltaSeconds)
	{
		TArray<int32> Finished;
		MilSim::Movement::Step(A.Transforms, A.Movements, A.OrderStates, A.Paths, DeltaSeconds, MilSim::Movement::FStepParams(), Finished);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMassPrototypeParityTest, "MilSim.Core.MassPrototype.MovementParity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilMassPrototypeParityTest::RunTest(const FString& Parameters)
{
	using namespace MilMassPrototype;
	constexpr int32 Num = 1000;
	constexpr float Dt = 0.05f;

	FArrays Arrays = MakeInitialState(Num);
	FMassSetup Mass(Arrays, false);
	FMassSetup MassParallel(Arrays, true);
	TestEqual(TEXT("Alle Mass-Entities erzeugt"), Mass.Entities.Num(), Num);

	for (int32 Step = 0; Step < 300; ++Step) // 15 s: einige Einheiten erreichen Wegpunkte, keine das Ziel
	{
		StepArrays(Arrays, Dt);
		Mass.Step(Dt);
		MassParallel.Step(Dt);
	}

	int32 Mismatches = 0;
	int32 MismatchesParallel = 0;
	for (int32 i = 0; i < Num; ++i)
	{
		const FMilUnitTransform& Expected = Arrays.Transforms[i];
		const FMilUnitTransform& Actual = Mass.Manager->GetFragmentDataChecked<FMilMassTransformFragment>(Mass.Entities[i]).Value;
		const FMilUnitTransform& Parallel = MassParallel.Manager->GetFragmentDataChecked<FMilMassTransformFragment>(MassParallel.Entities[i]).Value;
		Mismatches += (Expected.Location != Actual.Location || Expected.Yaw != Actual.Yaw) ? 1 : 0;
		MismatchesParallel += (Expected.Location != Parallel.Location || Expected.Yaw != Parallel.Yaw) ? 1 : 0;
	}
	TestEqual(TEXT("Mass-Prozessor liefert bitgleiche Ergebnisse"), Mismatches, 0);
	TestEqual(TEXT("Parallele Chunk-Verarbeitung liefert bitgleiche Ergebnisse"), MismatchesParallel, 0);
	TestTrue(TEXT("Einheiten haben sich bewegt"), FVector::Dist(Arrays.Transforms[0].Location, FVector::ZeroVector) > 1000.f);
	TestTrue(TEXT("Wegpunkte fortgeschaltet"), Arrays.Paths[Num - 1].NextWaypoint >= 1);
	return true;
}

// Vergleichsmessung (eigenes Praefix, nicht in der normalen Suite)
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilMassPrototypePerfTest, "MilSimPerf.Mass.Movement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)

void FMilMassPrototypePerfTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const int32 Num : { 5000, 20000, 100000 })
	{
		OutBeautifiedNames.Add(FString::FromInt(Num));
		OutTestCommands.Add(FString::FromInt(Num));
	}
}

bool FMilMassPrototypePerfTest::RunTest(const FString& Parameters)
{
	using namespace MilMassPrototype;
	const int32 Num = FCString::Atoi(*Parameters);
	constexpr int32 Steps = 200;
	constexpr float Dt = 0.05f;

	FArrays Arrays = MakeInitialState(Num);
	const double CreateStart = FPlatformTime::Seconds();
	FMassSetup Mass(Arrays, false);
	const double CreateMs = (FPlatformTime::Seconds() - CreateStart) * 1000.0;
	FMassSetup MassParallel(Arrays, true);

	auto Measure = [Steps, Dt](TFunctionRef<void(float)> StepFunction)
	{
		const double Start = FPlatformTime::Seconds();
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			StepFunction(Dt);
		}
		return (FPlatformTime::Seconds() - Start) * 1000.0 / Steps;
	};
	const double ArraysMs = Measure([&Arrays](float DeltaSeconds) { StepArrays(Arrays, DeltaSeconds); });
	const double MassMs = Measure([&Mass](float DeltaSeconds) { Mass.Step(DeltaSeconds); });
	const double MassParallelMs = Measure([&MassParallel](float DeltaSeconds) { MassParallel.Step(DeltaSeconds); });

	AddInfo(FString::Printf(TEXT("Bewegung %d Einheiten, je Schritt: Arrays %.3f ms | Mass %.3f ms | Mass parallel %.3f ms | Mass-Erzeugung %.1f ms"),
		Num, ArraysMs, MassMs, MassParallelMs, CreateMs));
	TestTrue(TEXT("Messwerte gueltig"), ArraysMs > 0.0 && MassMs > 0.0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
