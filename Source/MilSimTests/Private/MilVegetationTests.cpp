#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "MilSimSettings.h"
#include "MilSurfaceSubsystem.h"
#include "MilTerrainActor.h"
#include "MilTestHelpers.h"
#include "MilVegetation.h"
#include "MilVegetationComponent.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// GR-M5 (rein): Streuung der Vegetation - reproduzierbar, unabhaengig von der Kachelung, nur auf dem passenden
// Untergrund, Dichte je Hektar und je Grafikstufe, Budget je Kachel
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVegetationScatterTest, "MilSim.Core.Vegetation.Scatter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVegetationScatterTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Vegetation;
	const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"));
	const FGameplayTag Open = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"));
	const FGameplayTag Tree = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Visual.Tree"));
	FMilVegetationRule Rule;
	Rule.Surface = Forest;
	Rule.Visual = Tree;
	Rule.PerHectare = 100.f;
	const TArray<FMilVegetationRule> Rules = { Rule };
	// Wald westlich von x = 0, offen oestlich
	auto SurfaceAt = [&](const FVector2D& P) { return P.X < 0.f ? Forest : Open; };

	// 1) Dichte: 400 x 400 m Wald = 16 ha -> etwa 1600 Baeume bei voller Dichte
	TArray<FInstance> Full;
	Scatter(FVector2D(-40000.f, 0.f), FVector2D(0.f, 40000.f), 7u, Rules, 1.f, SurfaceAt, Full);
	AddInfo(FString::Printf(TEXT("16 ha Wald, 100 je ha: %d Baeume"), Full.Num()));
	TestTrue(TEXT("Dichte je Hektar (+-10 %)"), Full.Num() > 1440 && Full.Num() < 1760);

	// 2) Nur auf dem passenden Untergrund
	TArray<FInstance> Mixed;
	Scatter(FVector2D(-20000.f, 0.f), FVector2D(20000.f, 40000.f), 7u, Rules, 1.f, SurfaceAt, Mixed);
	TestTrue(TEXT("keine Baeume auf offenem Gelaende"), !Mixed.ContainsByPredicate([](const FInstance& I) { return I.Location.X >= 0.f; }));
	TestTrue(TEXT("Baeume im Wald"), Mixed.Num() > 600);

	// 3) Reproduzierbar: gleicher Startwert -> gleiche Baeume; anderer Startwert -> andere
	TArray<FInstance> Again;
	Scatter(FVector2D(-40000.f, 0.f), FVector2D(0.f, 40000.f), 7u, Rules, 1.f, SurfaceAt, Again);
	bool bSame = Again.Num() == Full.Num();
	for (int32 i = 0; bSame && i < Full.Num(); ++i)
	{
		bSame = Full[i].Location.Equals(Again[i].Location) && Full[i].Yaw == Again[i].Yaw && Full[i].Scale == Again[i].Scale;
	}
	TestTrue(TEXT("gleicher Startwert, gleicher Wald"), bSame);
	TArray<FInstance> Other;
	Scatter(FVector2D(-40000.f, 0.f), FVector2D(0.f, 40000.f), 8u, Rules, 1.f, SurfaceAt, Other);
	TestTrue(TEXT("anderer Startwert, anderer Wald"), Other.Num() == 0 || !Other[0].Location.Equals(Full[0].Location));

	// 4) Unabhaengig von der Kachelung: vier Viertel ergeben genau das Ganze
	TSet<FVector2D> Whole;
	for (const FInstance& I : Full)
	{
		Whole.Add(I.Location);
	}
	TSet<FVector2D> Pieces;
	int32 PieceCount = 0;
	for (int32 qx = 0; qx < 2; ++qx)
	{
		for (int32 qy = 0; qy < 2; ++qy)
		{
			TArray<FInstance> Part;
			const FVector2D Min(-40000.f + qx * 20000.f, qy * 20000.f);
			Scatter(Min, Min + FVector2D(20000.f, 20000.f), 7u, Rules, 1.f, SurfaceAt, Part);
			PieceCount += Part.Num();
			for (const FInstance& I : Part)
			{
				Pieces.Add(I.Location);
			}
		}
	}
	TestEqual(TEXT("vier Kacheln = eine grosse (Anzahl)"), PieceCount, Full.Num());
	TestTrue(TEXT("vier Kacheln = eine grosse (Orte)"), Pieces.Num() == Whole.Num() && Pieces.Includes(Whole));

	// 5) Grafikstufe: Niedrig ein Viertel der Baeume von Hoch, Mittel dazwischen
	TArray<FInstance> Low, Medium;
	Scatter(FVector2D(-40000.f, 0.f), FVector2D(0.f, 40000.f), 7u, Rules, DensityFactor(0), SurfaceAt, Low);
	Scatter(FVector2D(-40000.f, 0.f), FVector2D(0.f, 40000.f), 7u, Rules, DensityFactor(1), SurfaceAt, Medium);
	AddInfo(FString::Printf(TEXT("Baeume je Stufe: Niedrig %d, Mittel %d, Hoch %d"), Low.Num(), Medium.Num(), Full.Num()));
	TestTrue(TEXT("Niedrig etwa ein Viertel"), FMath::Abs(Low.Num() * 4 - Full.Num()) < Full.Num() / 8);
	TestTrue(TEXT("Mittel zwischen Niedrig und Hoch"), Medium.Num() > Low.Num() && Medium.Num() < Full.Num());
	TestTrue(TEXT("Ausblendabstand steigt mit der Stufe"), CullDistance(0) < CullDistance(1) && CullDistance(2) < CullDistance(3));

	// 6) Groesse und Drehung in den Grenzen der Regel
	TestFalse(TEXT("Groesse in [MinScale, MaxScale]"), Full.ContainsByPredicate([&](const FInstance& I) { return I.Scale < Rule.MinScale - 1e-3f || I.Scale > Rule.MaxScale + 1e-3f; }));
	TestFalse(TEXT("Drehung in [0, 360)"), Full.ContainsByPredicate([](const FInstance& I) { return I.Yaw < 0.f || I.Yaw >= 360.f; }));

	// 7) Budget: abgeschnitten wird gemeldet, nicht still
	TArray<FInstance> Capped;
	TestTrue(TEXT("Budget greift und meldet"), Scatter(FVector2D(-40000.f, 0.f), FVector2D(0.f, 40000.f), 7u, Rules, 1.f, SurfaceAt, Capped, 100));
	TestEqual(TEXT("hoechstens Budget"), Capped.Num(), 100);
	TestFalse(TEXT("ohne Ueberschreitung keine Meldung"), Scatter(FVector2D(-40000.f, 0.f), FVector2D(0.f, 40000.f), 7u, Rules, 1.f, SurfaceAt, Capped, 100000));

	// 8) Regel ohne Dichte oder ohne Schluessel streut nichts
	FMilVegetationRule Empty = Rule;
	Empty.PerHectare = 0.f;
	TArray<FInstance> None;
	Scatter(FVector2D(-40000.f, 0.f), FVector2D(0.f, 40000.f), 7u, { Empty }, 1.f, SurfaceAt, None);
	TestEqual(TEXT("Dichte 0 -> nichts"), None.Num(), 0);
	return true;
}

// GR-M5 (Spiel): Auf der Uebungskarte entsteht Wald aus der Flaechenkarte - auf dem Boden, nur auf den Untergruenden
// der Regeln, ohne Kollision (Sichtlinie und Navigation unveraendert), mit der Dichte der Grafikstufe
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVegetationWorldTest, "MilSim.Game.Integration.Vegetation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVegetationWorldTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!WorldSubsystem || !WorldSubsystem->GetDescription() || !WorldSubsystem->GetTerrain())
		{
			return false;	// warten, bis der Weltbauer gelaufen ist
		}
		const UMilWorldDescription* Description = WorldSubsystem->GetDescription();
		UMilVegetationComponent* Vegetation = WorldSubsystem->GetTerrain()->Vegetation;
		if (!TestNotNull(TEXT("Vegetation am Gelaende"), Vegetation))
		{
			return true;
		}
		// Baeume und Bueschel: Bodenbewuchs mit eigener Sichtweite (Gras, Schilf - Kapitel LA) zaehlt hier nicht mit,
		// er wuerde Wald-Anteil und Budget ueberdecken
		TArray<FMilVegetationRule> Rules;
		for (const FMilVegetationRule& Rule : GetDefault<UMilSimSettings>()->VegetationRules)
		{
			if (Rule.CullDistance <= 0.f)
			{
				Rules.Add(Rule);
			}
		}
		TestTrue(TEXT("Regeln in den Projekteinstellungen"), Rules.Num() > 0);
		Vegetation->SetRules(Rules);

		// Hohe Stufe fuer klare Zahlen
		Vegetation->SetQuality(3, 3);
		const int32 HighPlants = Vegetation->NumPlants();
		AddInfo(FString::Printf(TEXT("Hoch: %d Pflanzen in %d Kacheln, %d Instanzkomponenten, %d Kacheln ueber Budget"),
			HighPlants, Vegetation->NumTiles(), Vegetation->NumComponents(), Vegetation->NumTruncatedTiles()));
		TestTrue(TEXT("Wald entsteht"), HighPlants > 100);
		TestEqual(TEXT("Budget je Kachel reicht"), Vegetation->NumTruncatedTiles(), 0);

		// Zeichenaufrufe: je Kachel und Regel hoechstens so viele Komponenten wie Zeichengruppen (Baum: 2)
		TestTrue(TEXT("hoechstens 2 Komponenten je Kachel und Regel"), Vegetation->NumComponents() <= Vegetation->NumTiles() * Rules.Num() * 2);

		// Jede Pflanze auf einem Untergrund ihrer Regeln und auf dem Boden
		TArray<FVector> Plants;
		Vegetation->GetPlantLocations(Plants);
		TestEqual(TEXT("Fusspunkte = Pflanzen"), Plants.Num(), HighPlants);
		TSet<FGameplayTag> Allowed;
		for (const FMilVegetationRule& Rule : Rules)
		{
			Allowed.Add(Rule.Surface);
		}
		const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"));
		int32 WrongSurface = 0, Floating = 0, InForest = 0;
		for (const FVector& P : Plants)
		{
			const FGameplayTag Surface = Description->SurfaceAt(P);
			WrongSurface += Allowed.Contains(Surface) ? 0 : 1;
			InForest += Surface == Forest ? 1 : 0;
			Floating += FMath::Abs(P.Z - WorldSubsystem->GetHeightAt(P)) > 50.f ? 1 : 0;
		}
		TestEqual(TEXT("keine Pflanze auf einem fremden Untergrund (Schnee, Strasse, Wasser)"), WrongSurface, 0);
		TestEqual(TEXT("keine Pflanze schwebt oder steckt im Boden"), Floating, 0);
		// Auf Strassen waechst nichts (die Strasse schlaegt die Flaechenkarte)
		UMilSurfaceSubsystem* Surfaces = W->GetSubsystem<UMilSurfaceSubsystem>();
		const FGameplayTag Road = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road"));
		int32 OnRoad = 0;
		for (const FVector& P : Plants)
		{
			OnRoad += Surfaces && Surfaces->GetSurfaceAt(P) == Road ? 1 : 0;
		}
		TestEqual(TEXT("keine Pflanze auf einer Strasse"), OnRoad, 0);
		TestTrue(TEXT("der grosse Teil steht im Wald"), InForest * 2 > HighPlants);

		// Nur Darstellung: Die Spur von oben auf einen Baum trifft den Boden, nicht die Krone
		if (Plants.Num() > 0)
		{
			const FVector P = Plants[0];
			FHitResult Hit;
			const bool bHit = W->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 5000.f), P - FVector(0.f, 0.f, 5000.f), ECC_Visibility);
			TestTrue(FString::Printf(TEXT("Spur trifft den Boden unter dem Baum (%.0f vs. %.0f cm)"), bHit ? Hit.ImpactPoint.Z : -1.f, P.Z),
				bHit && FMath::Abs(Hit.ImpactPoint.Z - P.Z) < 100.f);
		}
		TArray<UInstancedStaticMeshComponent*> Components;
		WorldSubsystem->GetTerrain()->GetComponents(Components);
		int32 Colliding = 0, Navigating = 0;
		for (const UInstancedStaticMeshComponent* C : Components)
		{
			Colliding += C->IsCollisionEnabled() ? 1 : 0;
			Navigating += C->CanEverAffectNavigation() ? 1 : 0;
		}
		TestTrue(TEXT("Instanzkomponenten vorhanden"), Components.Num() > 0);
		TestEqual(TEXT("keine Kollision"), Colliding, 0);
		TestEqual(TEXT("kein Einfluss auf das Navmesh"), Navigating, 0);

		// Grafikstufe: Niedrig etwa ein Viertel, und zurueck auf Hoch ergibt denselben Wald
		Vegetation->SetQuality(0, 1);
		const int32 LowPlants = Vegetation->NumPlants();
		AddInfo(FString::Printf(TEXT("Niedrig: %d Pflanzen"), LowPlants));
		TestTrue(TEXT("Niedrig etwa ein Viertel von Hoch"), LowPlants * 3 < HighPlants && LowPlants * 6 > HighPlants);
		Vegetation->SetQuality(3, 3);
		TestEqual(TEXT("zurueck auf Hoch: derselbe Wald"), Vegetation->NumPlants(), HighPlants);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
