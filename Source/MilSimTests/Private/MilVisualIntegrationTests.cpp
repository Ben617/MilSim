#include "Misc/AutomationTest.h"
#include "MilVisualSubsystem.h"
#include "MilVisualSet.h"
#include "MilGameplayTags.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

// GR-M1: der Austauschpunkt der Darstellung (docs/CONCEPT_CONTENT.md Abschnitt 5.2).
// Kernaussage, die hier bewiesen wird: ein fehlender Inhalt fuehrt NIE zu "nichts gezeichnet",
// sondern immer zum Platzhalter - und wird genau einmal gemeldet, nicht je Abfrage.

namespace MilVisualTest
{
	UWorld* World() { return AutomationCommon::GetAnyGameWorld(); }

	UMilVisualSet* MakeSet(const FGameplayTag& Key, EMilPlaceholderShape Shape, bool bContentExpected)
	{
		UMilVisualSet* Set = NewObject<UMilVisualSet>(GetTransientPackage());
		Set->Key = Key;
		Set->PlaceholderShape = Shape;
		Set->bContentExpected = bContentExpected;
		return Set;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVisualResolveTest, "MilSim.Game.Integration.VisualResolve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVisualResolveTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = MilVisualTest::World();
		if (!W) { AddError(TEXT("Keine Welt")); return true; }

		UMilVisualSubsystem* Visual = W->GetSubsystem<UMilVisualSubsystem>();
		if (!Visual) { AddError(TEXT("Kein UMilVisualSubsystem")); return true; }

		// --- 1. Unbekannter Schluessel: Platzhalter statt nichts -------------------------
		Visual->SetCatalogForTesting(nullptr);
		Visual->ResetStats();

		const FGameplayTag Unknown = MilSimTags::Visual_Tree;
		const FMilVisualResult R1 = Visual->Resolve(Unknown, EMilRepresentationLevel::Actor);
		TestNotNull(TEXT("unbekannter Schluessel liefert trotzdem ein Mesh"), R1.Mesh);
		TestTrue(TEXT("und zwar als Platzhalter"), R1.bPlaceholder);
		TestTrue(TEXT("der Mangel wird gemeldet"), R1.bMissing);
		TestEqual(TEXT("unbekannte Schluessel gezaehlt"), Visual->GetStats().UnknownKeys, 1);

		// Zehn weitere Abfragen desselben Schluessels: gezaehlt, aber nur EINE Meldung.
		// Ohne das schreibt ein Frame mit 5000 Soldaten 5000 Zeilen.
		const int32 MissingBefore = Visual->GetReportedMissing().Num();
		for (int32 i = 0; i < 10; ++i)
		{
			Visual->Resolve(Unknown, EMilRepresentationLevel::Actor);
		}
		TestEqual(TEXT("Meldung bleibt einmalig je Schluessel und Stufe"),
			Visual->GetReportedMissing().Num(), MissingBefore);
		TestEqual(TEXT("Abfragen werden trotzdem alle gezaehlt"), Visual->GetStats().Resolved, 11);

		// --- 2. Stufe Hidden: nichts, und zwar ohne Platzhalter und ohne Meldung ---------
		const FMilVisualResult RHidden = Visual->Resolve(Unknown, EMilRepresentationLevel::Hidden);
		TestTrue(TEXT("Hidden: nichts zu zeichnen"), RHidden.bHidden);
		TestNull(TEXT("Hidden laedt kein Mesh"), RHidden.Mesh);
		TestFalse(TEXT("Hidden ist kein Platzhalter"), RHidden.bPlaceholder);

		// --- 3. Katalog mit bewusstem Platzhaltersatz: Platzhalter OHNE Mangel -----------
		// Das ist der heutige Normalfall fuer jedes Objekt im Spiel.
		UMilVisualCatalog* Catalog = NewObject<UMilVisualCatalog>(GetTransientPackage());
		UMilVisualSet* SoldierSet = MilVisualTest::MakeSet(MilSimTags::Visual_Soldier,
			EMilPlaceholderShape::Cylinder, /*bContentExpected*/ false);
		SoldierSet->PlaceholderSize = FVector(80.f, 80.f, 180.f);
		Catalog->Sets.Add(SoldierSet);

		// Satz mit Anspruch, aber ohne Inhalt: Platzhalter MIT Mangel
		UMilVisualSet* VehicleSet = MilVisualTest::MakeSet(MilSimTags::Visual_Vehicle,
			EMilPlaceholderShape::Cube, /*bContentExpected*/ true);
		Catalog->Sets.Add(VehicleSet);

		// Satz mit echtem Inhalt in der Instanzstufe (Engine-Kugel als Stellvertreter fuer ein
		// spaeteres Modell): beweist, dass der Weg zum Inhalt und das Ausweichen funktionieren
		UMilVisualSet* StructureSet = MilVisualTest::MakeSet(MilSimTags::Visual_Structure,
			EMilPlaceholderShape::Cube, /*bContentExpected*/ true);
		StructureSet->Meshes.Add(TSoftObjectPtr<UStaticMesh>());  // Platz 0 (nah) leer
		StructureSet->Meshes.Add(TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere"))));
		Catalog->Sets.Add(StructureSet);

		// Satz mit einem eingetragenen, aber nicht ladbaren Inhalt
		UMilVisualSet* BrokenSet = MilVisualTest::MakeSet(MilSimTags::Visual_Road,
			EMilPlaceholderShape::Plane, /*bContentExpected*/ false);
		BrokenSet->Meshes.Add(TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/MilSim/GibtEsNicht.GibtEsNicht"))));
		Catalog->Sets.Add(BrokenSet);

		Visual->SetCatalogForTesting(Catalog);
		Visual->ResetStats();
		TestEqual(TEXT("vier Saetze im Katalog"), Visual->GetStats().Sets, 4);

		const FMilVisualResult RSoldier = Visual->Resolve(MilSimTags::Visual_Soldier, EMilRepresentationLevel::Actor);
		TestNotNull(TEXT("Platzhaltersatz liefert ein Mesh"), RSoldier.Mesh);
		TestTrue(TEXT("als Platzhalter"), RSoldier.bPlaceholder);
		TestFalse(TEXT("aber OHNE Mangel - ein bewusster Platzhalter ist kein Fehler"), RSoldier.bMissing);
		TestEqual(TEXT("Platzhalterform kommt aus dem Satz"), (int32)RSoldier.Shape, (int32)EMilPlaceholderShape::Cylinder);
		TestEqual(TEXT("Platzhaltergroesse kommt aus dem Satz"), (float)RSoldier.PlaceholderSize.Z, 180.f);

		// --- 4. Satz mit Anspruch ohne Inhalt: Platzhalter MIT Mangel -------------------
		const FMilVisualResult RVehicle = Visual->Resolve(MilSimTags::Visual_Vehicle, EMilRepresentationLevel::Actor);
		TestNotNull(TEXT("auch hier ein Mesh"), RVehicle.Mesh);
		TestTrue(TEXT("Platzhalter"), RVehicle.bPlaceholder);
		TestTrue(TEXT("und ein gemeldeter Mangel, weil der Satz Inhalte fuehren soll"), RVehicle.bMissing);

		// --- 5. Echter Inhalt: kein Platzhalter; nah weicht auf die ferne Stufe aus ------
		const FMilVisualResult RFar = Visual->Resolve(MilSimTags::Visual_Structure, EMilRepresentationLevel::Instanced);
		TestNotNull(TEXT("Inhalt wird geliefert"), RFar.Mesh);
		TestFalse(TEXT("kein Platzhalter"), RFar.bPlaceholder);
		TestFalse(TEXT("kein Mangel: die angeforderte Stufe ist da"), RFar.bMissing);

		const FMilVisualResult RNear = Visual->Resolve(MilSimTags::Visual_Structure, EMilRepresentationLevel::Actor);
		TestNotNull(TEXT("nah: Mesh vorhanden"), RNear.Mesh);
		TestFalse(TEXT("nah: kein Platzhalter, es wird ausgewichen"), RNear.bPlaceholder);
		TestTrue(TEXT("nah: das Ausweichen wird gemeldet"), RNear.bMissing);
		TestEqual(TEXT("nah bekommt dasselbe Mesh wie fern"), RNear.Mesh, RFar.Mesh);

		// --- 6. Eingetragen, aber nicht ladbar: Platzhalter und Mangel ------------------
		// Die Warnungen aus dem Subsystem sind hier erwartet und kein Testfehler.
		const FMilVisualResult RBroken = Visual->Resolve(MilSimTags::Visual_Road, EMilRepresentationLevel::Actor);
		TestNotNull(TEXT("nicht ladbarer Inhalt: trotzdem ein Mesh"), RBroken.Mesh);
		TestTrue(TEXT("als Platzhalter"), RBroken.bPlaceholder);
		TestEqual(TEXT("Platzhalterform des Satzes"), (int32)RBroken.Shape, (int32)EMilPlaceholderShape::Plane);

		// --- 7. Nichts verschwindet: jede Abfolge liefert ein Ergebnis ------------------
		int32 WithoutMesh = 0;
		const TArray<FGameplayTag> AllKeys = {
			MilSimTags::Visual_Soldier, MilSimTags::Visual_Vehicle, MilSimTags::Visual_Structure,
			MilSimTags::Visual_Road, MilSimTags::Visual_Depot, MilSimTags::Visual_Smoke,
			MilSimTags::Visual_StructurePart, MilSimTags::Visual_Effect_Impact };
		for (const FGameplayTag& Key : AllKeys)
		{
			for (const EMilRepresentationLevel Level : { EMilRepresentationLevel::Actor, EMilRepresentationLevel::Instanced })
			{
				if (!Visual->Resolve(Key, Level).Mesh) { ++WithoutMesh; }
			}
		}
		TestEqual(TEXT("keine einzige Abfrage bleibt ohne Mesh (16 Abfragen)"), WithoutMesh, 0);

		AddInfo(FString::Printf(TEXT("GR-M1: %d Abfragen, %d Platzhalter, %d Maengel, %d unbekannte Schluessel, %d Meldungen"),
			Visual->GetStats().Resolved, Visual->GetStats().Placeholders, Visual->GetStats().Missing,
			Visual->GetStats().UnknownKeys, Visual->GetReportedMissing().Num()));

		// Katalog wieder abraeumen, damit der Test nichts hinterlaesst
		Visual->SetCatalogForTesting(nullptr);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
