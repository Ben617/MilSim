#include "Misc/AutomationTest.h"
#include "MilPerception.h"

#if WITH_DEV_AUTOMATION_TESTS

// Wahrnehmung (P5-M1): Erkennungsreichweite, gehoerter Ort, Kontaktliste (gesehen/gehoert, Alterung, Vergessen)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPerceptionCoreTest, "MilSim.Core.Perception.ContactsAndDetection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilPerceptionCoreTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	FMilPerceptionParams Target;
	Target.MovingSignatureFactor = 1.2f;
	Target.FiringSignatureFactor = 1.5f;

	// Erkennungsreichweite
	TestTrue(TEXT("Stehend, ruhig: Sichtweite"), FMath::IsNearlyEqual(DetectionRange(40000.f, 1.f, false, false, Target), 40000.f));
	TestTrue(TEXT("Liegend 0,35"), FMath::IsNearlyEqual(DetectionRange(40000.f, 0.35f, false, false, Target), 14000.f));
	TestTrue(TEXT("Bewegt x1,2"), FMath::IsNearlyEqual(DetectionRange(40000.f, 1.f, true, false, Target), 48000.f));
	TestTrue(TEXT("Feuernd x1,5"), FMath::IsNearlyEqual(DetectionRange(40000.f, 0.35f, false, true, Target), 21000.f));
	TestTrue(TEXT("Optik 1000 m"), FMath::IsNearlyEqual(DetectionRange(100000.f, 1.f, false, false, Target), 100000.f));
	TestEqual(TEXT("Sichtbarkeit negativ -> 0"), DetectionRange(40000.f, -1.f, false, false, Target), 0.f);

	// Gehoerter Ort: innerhalb der Unschaerfe, reproduzierbar, je Seed verschieden
	const FVector Source(1000.f, 2000.f, 50.f);
	const FVector A = HeardLocation(Source, 3000.f, 42u);
	TestTrue(TEXT("Innerhalb der Unschaerfe"), FVector::Dist2D(A, Source) <= 3000.f + 0.1f);
	TestTrue(TEXT("Hoehe bleibt"), FMath::IsNearlyEqual(A.Z, Source.Z));
	TestTrue(TEXT("Reproduzierbar"), A.Equals(HeardLocation(Source, 3000.f, 42u)));
	TestFalse(TEXT("Anderer Seed -> anderer Ort"), A.Equals(HeardLocation(Source, 3000.f, 43u), 1.f));
	TestTrue(TEXT("Unschaerfe mind. 10 m"), FMath::IsNearlyEqual(HearingAccuracy(1000.f), 1000.f));
	TestTrue(TEXT("Unschaerfe 15 %"), FMath::IsNearlyEqual(HearingAccuracy(40000.f), 6000.f));

	// Kontaktliste
	FMilContactList List;
	const FMilUnitId E1(10), E2(11);
	List.ReportSeen(E1, FVector(100, 0, 0), 1.0);
	TestTrue(TEXT("Gesehen"), List.IsSeen(E1, 1.0, 5.0));
	TestTrue(TEXT("Nach 4 s noch gesehen"), List.IsSeen(E1, 5.0, 5.0));
	TestFalse(TEXT("Nach 6 s nicht mehr aktuell"), List.IsSeen(E1, 7.0, 5.0));

	// Gehoert ueberschreibt keinen frisch gesehenen Ort
	List.ReportHeard(E1, FVector(900, 0, 0), 500.f, 2.0, 5.0);
	TestTrue(TEXT("Frisch gesehen: Ort bleibt genau"), List.Find(E1)->Location.Equals(FVector(100, 0, 0)) && List.Find(E1)->Accuracy == 0.f);
	List.ReportHeard(E1, FVector(900, 0, 0), 500.f, 8.0, 5.0);
	TestTrue(TEXT("Alt gesehen: gehoerter Ort"), List.Find(E1)->Location.Equals(FVector(900, 0, 0)) && List.Find(E1)->Accuracy == 500.f);
	TestFalse(TEXT("Gehoert ist nicht gesehen"), List.IsSeen(E1, 8.0, 5.0));

	List.ReportHeard(E2, FVector(0, 500, 0), 1000.f, 8.0, 5.0);
	TestEqual(TEXT("Zwei Kontakte"), List.Num(), 2);
	TestEqual(TEXT("Keiner gesehen"), List.NumSeen(8.0, 5.0), 0);
	TArray<const FMilContact*> Sorted;
	List.GetSorted(Sorted);
	TestTrue(TEXT("Sortiert nach ID"), Sorted.Num() == 2 && Sorted[0]->Unit == E1 && Sorted[1]->Unit == E2);

	// Vergessen nach ForgetSeconds ohne Meldung
	List.ReportSeen(E2, FVector(0, 500, 0), 20.0);
	List.Prune(39.0, 30.0);
	TestEqual(TEXT("E1 vergessen (Meldung 8 s), E2 bleibt"), List.Num(), 1);
	TestTrue(TEXT("E2 vorhanden"), List.Find(E2) != nullptr);
	List.Remove(E2);
	TestEqual(TEXT("Entfernt"), List.Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
