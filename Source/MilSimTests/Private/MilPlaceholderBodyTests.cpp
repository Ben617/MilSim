#include "Misc/AutomationTest.h"
#include "MilPlaceholderBodyComponent.h"
#include "MilVisualSubsystem.h"
#include "MilVisualSet.h"
#include "MilGameplayTags.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

// GR-M3: der zusammengesetzte Platzhalterkoerper in einer echten Welt.
// Geprueft wird, was die Kernrechnung nicht zeigen kann: dass tatsaechlich je Paar
// (Form, Farbgruppe) EINE Instanzkomponente entsteht - nicht je Teil eine -, dass ein Satz ohne
// Teile false liefert (dann bleibt der einfache Platzhalter zustaendig) und dass ein
// Haltungswechsel die Instanzen umlegt, ohne Komponenten neu zu bauen.

namespace MilPlaceholderBodyTest
{
	UMilVisualSet* MakeSet(const FGameplayTag& Key, bool bWithParts)
	{
		UMilVisualSet* Set = NewObject<UMilVisualSet>(GetTransientPackage());
		Set->Key = Key;
		Set->PlaceholderShape = EMilPlaceholderShape::Cube;
		Set->PlaceholderPartsSize = FVector(80.f, 80.f, 180.f);
		if (!bWithParts)
		{
			return Set;
		}

		auto Add = [Set](EMilPlaceholderShape Shape, int32 Group, float CenterZ)
		{
			FMilPlaceholderPart Part;
			Part.Shape = Shape;
			Part.ColorGroup = Group;
			Part.Center = FVector(0.f, 0.f, CenterZ);
			Part.Size = FVector(0.5f, 0.5f, 0.3f);
			// Gruppe 1 fuehrt eine eigene Farbe, Gruppe 0 nicht - dieselbe Aufteilung wie in den
			// echten Saetzen: Koerper olivgruen, Abzeichen in der Fraktionsfarbe.
			if (Group == 1)
			{
				Part.bUseOwnColor = true;
				Part.OwnColor = FLinearColor(0.2f, 0.25f, 0.15f);
			}
			Set->PlaceholderParts.Add(Part);
		};
		Add(EMilPlaceholderShape::Cube, 1, 0.2f);	// Beine (eigene Farbe)
		Add(EMilPlaceholderShape::Cube, 1, 0.6f);	// Rumpf (eigene Farbe, gleiche Gruppe)
		Add(EMilPlaceholderShape::Sphere, 1, 0.9f);	// Kopf (eigene Farbe, eigene Gruppe wegen der Form)
		Add(EMilPlaceholderShape::Cube, 0, 0.78f);	// Abzeichen (ohne eigene Farbe -> Fraktion)
		return Set;
	}

	UMilVisualCatalog* MakeCatalog(const TArray<UMilVisualSet*>& Sets)
	{
		UMilVisualCatalog* Catalog = NewObject<UMilVisualCatalog>(GetTransientPackage());
		for (UMilVisualSet* Set : Sets)
		{
			Catalog->Sets.Add(Set);
		}
		return Catalog;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPlaceholderBodyTest, "MilSim.Game.Integration.PlaceholderBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPlaceholderBodyTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		if (!W) { AddError(TEXT("Keine Welt")); return true; }

		UMilVisualSubsystem* Visual = W->GetSubsystem<UMilVisualSubsystem>();
		if (!Visual) { AddError(TEXT("Kein UMilVisualSubsystem")); return true; }

		UMilVisualSet* WithParts = MilPlaceholderBodyTest::MakeSet(MilSimTags::Visual_Soldier, true);
		UMilVisualSet* NoParts = MilPlaceholderBodyTest::MakeSet(MilSimTags::Visual_Vehicle, false);
		Visual->SetCatalogForTesting(MilPlaceholderBodyTest::MakeCatalog({ WithParts, NoParts }));

		AActor* Host = W->SpawnActor<AActor>();
		if (!Host) { AddError(TEXT("Kein Actor")); return true; }
		Host->SetRootComponent(NewObject<USceneComponent>(Host, TEXT("Root")));
		Host->GetRootComponent()->RegisterComponent();

		// --- 1. Satz mit Teilen: vier Teile, drei Zeichengruppen -----------------------
		UMilPlaceholderBodyComponent* Body = NewObject<UMilPlaceholderBodyComponent>(Host, TEXT("Body"));
		Body->SetupAttachment(Host->GetRootComponent());
		Body->RegisterComponent();

		const bool bBuilt = Body->Build(Visual, MilSimTags::Visual_Soldier, FVector(80.f, 80.f, 180.f));
		TestTrue(TEXT("Satz mit Teilen wird gebaut"), bBuilt);
		TestTrue(TEXT("gilt als gebaut"), Body->IsBuilt());
		TestEqual(TEXT("vier Teile"), Body->GetPartCount(), 4);
		TestEqual(TEXT("vier Teile kosten drei Zeichenaufrufe"), Body->GetDrawGroupCount(), 3);

		// Tatsaechliche Komponenten in der Welt: genau drei, mit insgesamt vier Instanzen
		TArray<USceneComponent*> Children;
		Body->GetChildrenComponents(false, Children);
		int32 Components = 0;
		int32 Instances = 0;
		for (USceneComponent* Child : Children)
		{
			if (UInstancedStaticMeshComponent* ISM = Cast<UInstancedStaticMeshComponent>(Child))
			{
				++Components;
				Instances += ISM->GetInstanceCount();
				TestNotNull(TEXT("jede Gruppe hat ein Mesh"), ISM->GetStaticMesh().Get());
			}
		}
		TestEqual(TEXT("drei Instanzkomponenten, nicht vier"), Components, 3);
		TestEqual(TEXT("vier Instanzen insgesamt"), Instances, 4);

		// --- 2. Haltungswechsel: Groesse aendern, Komponentenzahl bleibt ---------------
		Body->SetOverallSize(FVector(80.f, 80.f, 60.f));
		TestEqual(TEXT("neue Gesamtgroesse uebernommen"), (float)Body->GetOverallSize().Z, 60.f, 0.01f);

		Children.Reset();
		Body->GetChildrenComponents(false, Children);
		int32 AfterComponents = 0;
		int32 AfterInstances = 0;
		for (USceneComponent* Child : Children)
		{
			if (UInstancedStaticMeshComponent* ISM = Cast<UInstancedStaticMeshComponent>(Child))
			{
				++AfterComponents;
				AfterInstances += ISM->GetInstanceCount();
			}
		}
		TestEqual(TEXT("Haltungswechsel baut keine Komponente neu"), AfterComponents, 3);
		TestEqual(TEXT("und keine Instanz neu"), AfterInstances, 4);

		// --- 3. Satz ohne Teile: false, damit der einfache Platzhalter bleibt ----------
		UMilPlaceholderBodyComponent* Empty = NewObject<UMilPlaceholderBodyComponent>(Host, TEXT("Empty"));
		Empty->SetupAttachment(Host->GetRootComponent());
		Empty->RegisterComponent();
		TestFalse(TEXT("Satz ohne Teile: nicht gebaut"), Empty->Build(Visual, MilSimTags::Visual_Vehicle, FVector(100.f)));
		TestFalse(TEXT("und gilt nicht als gebaut"), Empty->IsBuilt());
		TestEqual(TEXT("keine Zeichengruppe"), Empty->GetDrawGroupCount(), 0);

		// --- 4. Unbekannter Schluessel: ebenfalls false, kein Absturz ------------------
		UMilPlaceholderBodyComponent* Unknown = NewObject<UMilPlaceholderBodyComponent>(Host, TEXT("Unknown"));
		Unknown->SetupAttachment(Host->GetRootComponent());
		Unknown->RegisterComponent();
		TestFalse(TEXT("unbekannter Schluessel: nicht gebaut"),
			Unknown->Build(Visual, MilSimTags::Visual_ControlMeasure, FVector(100.f)));
		TestFalse(TEXT("ohne Subsystem: nicht gebaut"),
			Unknown->Build(nullptr, MilSimTags::Visual_Soldier, FVector(100.f)));

		// --- 5. Farben: eigene Farbe schlaegt die Grundfarbe ---------------------------
		// Das ist die Korrektur vom 2026-11-05: vorher faerbte die Fraktionsfarbe den ganzen Koerper,
		// ein Soldat war "einfach blau". Jetzt traegt nur die Gruppe OHNE eigene Farbe die Fraktion.
		Body->SetBaseColor(FLinearColor::Blue);
		TestEqual(TEXT("Gruppe ohne eigene Farbe traegt die Fraktionsfarbe"),
			Body->ResolveGroupColor(0), FLinearColor::Blue);
		const FLinearColor Own = Body->ResolveGroupColor(1);
		TestTrue(TEXT("Gruppe mit eigener Farbe bleibt bei ihrer Farbe"),
			Own.Equals(FLinearColor(0.2f, 0.25f, 0.15f), 0.001f));
		TestFalse(TEXT("und ist nicht die Fraktionsfarbe"), Own.Equals(FLinearColor::Blue, 0.01f));

		// Ausdruecklich gesetzt schlaegt beides
		Body->SetGroupColor(1, FLinearColor::Black);
		TestEqual(TEXT("SetGroupColor schlaegt die eigene Farbe"), Body->ResolveGroupColor(1), FLinearColor::Black);

		// Toenung wirkt auf alle Gruppen und veraendert die aufgeloeste Farbe NICHT - sie kommt erst
		// beim Setzen des Materials dazu. Sonst wuerde ein zweiter Zustandswechsel doppelt toenen.
		Body->SetTint(FLinearColor(0.2f, 0.2f, 0.2f));
		TestEqual(TEXT("Toenung aendert die Gruppenfarbe nicht"), Body->ResolveGroupColor(0), FLinearColor::Blue);
		Body->SetTint(FLinearColor::White);

		TestEqual(TEXT("Farbwechsel aendert die Zeichenaufrufe nicht"), Body->GetDrawGroupCount(), 3);

		Host->Destroy();
		Visual->SetCatalogForTesting(nullptr);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
