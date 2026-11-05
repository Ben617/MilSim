#include "Misc/AutomationTest.h"
#include "MilVisual.h"

// GR-M1: Auswahlregeln des Darstellungssatzes als reine Funktion, ohne Welt und ohne Assets.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVisualChooseTest, "MilSim.Core.Visual.Choose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilVisualChooseTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Visual;

	// Platzzuordnung: Actor = 0, Instanz = 1, Hidden = kein Platz
	TestEqual(TEXT("Actor-Stufe ist Platz 0"), SlotForLevel(EMilRepresentationLevel::Actor), 0);
	TestEqual(TEXT("Instanzstufe ist Platz 1"), SlotForLevel(EMilRepresentationLevel::Instanced), 1);
	TestEqual(TEXT("Hidden hat keinen Platz"), SlotForLevel(EMilRepresentationLevel::Hidden), (int32)INDEX_NONE);

	// 1. Hidden: nichts zeichnen, kein Platzhalter, kein Mangel - auch wenn Inhalte da waeren
	{
		const bool Present[NumSlots] = { true, true };
		const FChoice C = Choose(TConstArrayView<bool>(Present, NumSlots), EMilRepresentationLevel::Hidden, true);
		TestTrue(TEXT("Hidden: nichts zu zeichnen"), C.bHidden);
		TestFalse(TEXT("Hidden: kein Platzhalter"), C.bPlaceholder);
		TestFalse(TEXT("Hidden: kein Mangel"), C.bMissing);
		TestEqual(TEXT("Hidden: kein Mesh"), C.MeshIndex, (int32)INDEX_NONE);
	}

	// 2. Beide Plaetze vorhanden: jede Stufe nimmt ihren eigenen, kein Mangel
	{
		const bool Present[NumSlots] = { true, true };
		const FChoice Near = Choose(TConstArrayView<bool>(Present, NumSlots), EMilRepresentationLevel::Actor, true);
		TestEqual(TEXT("nah nimmt Platz 0"), Near.MeshIndex, 0);
		TestFalse(TEXT("nah: kein Mangel"), Near.bMissing);
		TestFalse(TEXT("nah: kein Platzhalter"), Near.bPlaceholder);

		const FChoice Far = Choose(TConstArrayView<bool>(Present, NumSlots), EMilRepresentationLevel::Instanced, true);
		TestEqual(TEXT("fern nimmt Platz 1"), Far.MeshIndex, 1);
		TestFalse(TEXT("fern: kein Mangel"), Far.bMissing);
	}

	// 3. Nur die ferne Stufe vorhanden: nah weicht darauf aus statt auf den Platzhalter,
	//    meldet aber das Fehlen. Ein grobes Modell nah ist besser als ein Quader.
	{
		const bool Present[NumSlots] = { false, true };
		const FChoice Near = Choose(TConstArrayView<bool>(Present, NumSlots), EMilRepresentationLevel::Actor, true);
		TestEqual(TEXT("nah weicht auf Platz 1 aus"), Near.MeshIndex, 1);
		TestFalse(TEXT("Ausweichen ist kein Platzhalter"), Near.bPlaceholder);
		TestTrue(TEXT("Ausweichen wird gemeldet"), Near.bMissing);
		TestEqual(TEXT("angefordert war Platz 0"), Near.RequestedIndex, 0);
	}

	// 4. Nur die nahe Stufe vorhanden: fern weicht darauf aus (besser als nichts)
	{
		const bool Present[NumSlots] = { true, false };
		const FChoice Far = Choose(TConstArrayView<bool>(Present, NumSlots), EMilRepresentationLevel::Instanced, true);
		TestEqual(TEXT("fern weicht auf Platz 0 aus"), Far.MeshIndex, 0);
		TestTrue(TEXT("Ausweichen wird gemeldet"), Far.bMissing);
	}

	// 5. Kein Inhalt, aber Satz fuehrt Inhalte: Platzhalter UND Mangel
	{
		const bool Present[NumSlots] = { false, false };
		const FChoice C = Choose(TConstArrayView<bool>(Present, NumSlots), EMilRepresentationLevel::Actor, true);
		TestTrue(TEXT("Platzhalter"), C.bPlaceholder);
		TestTrue(TEXT("Mangel, weil der Satz Inhalte fuehren soll"), C.bMissing);
		TestEqual(TEXT("kein Mesh aus dem Satz"), C.MeshIndex, (int32)INDEX_NONE);
	}

	// 6. Kein Inhalt und der Satz fuehrt keine: Platzhalter OHNE Mangel.
	//    Das ist der heutige Normalfall - sonst wuerde jede Einheit in jedem Frame melden.
	{
		const bool Present[NumSlots] = { false, false };
		const FChoice C = Choose(TConstArrayView<bool>(Present, NumSlots), EMilRepresentationLevel::Actor, false);
		TestTrue(TEXT("Platzhalter"), C.bPlaceholder);
		TestFalse(TEXT("kein Mangel bei einem bewussten Platzhaltersatz"), C.bMissing);
	}

	// 7. Kuerzeres Feld als NumSlots darf nicht ueberlaufen
	{
		const bool Present[1] = { true };
		const FChoice Far = Choose(TConstArrayView<bool>(Present, 1), EMilRepresentationLevel::Instanced, true);
		TestEqual(TEXT("kurzes Feld: weicht auf Platz 0 aus"), Far.MeshIndex, 0);

		const FChoice Empty = Choose(TConstArrayView<bool>(), EMilRepresentationLevel::Actor, true);
		TestTrue(TEXT("leeres Feld: Platzhalter"), Empty.bPlaceholder);
	}

	return true;
}

// ---------------------------------------------------------------------------------------------
// GR-M3: zusammengesetzter Platzhalter. Geprueft wird die Rechnung, nicht das Bild:
// dass der Einheitsrahmen auf jede Gesamtgroesse passt und dass die Zahl der Zeichenaufrufe
// den Paaren (Form, Farbgruppe) folgt und nicht der Zahl der Teile.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVisualPartsTest, "MilSim.Core.Visual.Parts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilVisualPartsTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Visual;

	auto MakePart = [](EMilPlaceholderShape Shape, int32 Group)
	{
		FMilPlaceholderPart P;
		P.Shape = Shape;
		P.ColorGroup = Group;
		return P;
	};

	// 1. Lage und Skalierung aus Anteilen: ein Kopf bei z = 0,9 sitzt bei 180 cm Hoehe auf 162 cm
	{
		FMilPlaceholderPart Head = MakePart(EMilPlaceholderShape::Sphere, 0);
		Head.Center = FVector(0.f, 0.f, 0.9f);
		Head.Size = FVector(0.4f, 0.4f, 0.16f);

		const FTransform T = PartTransform(Head, FVector(80.f, 80.f, 180.f));
		TestEqual(TEXT("Kopfhoehe"), (float)T.GetLocation().Z, 162.f, 0.01f);
		TestEqual(TEXT("Kopf seitlich mittig"), (float)T.GetLocation().Y, 0.f, 0.01f);
		// 0,4 * 80 cm = 32 cm Durchmesser; der Grundkoerper hat 100 cm
		TestEqual(TEXT("Kopfbreite als Faktor"), (float)T.GetScale3D().X, 0.32f, 0.001f);
		TestEqual(TEXT("Kopfhoehe als Faktor"), (float)T.GetScale3D().Z, 0.288f, 0.001f);
	}

	// 2. Dieselben Teile, andere Gesamtgroesse: alles waechst mit. Genau das erlaubt es, mit
	//    einem Satz jede Koerperhoehe und jede Haltung zu bedienen.
	{
		FMilPlaceholderPart Torso = MakePart(EMilPlaceholderShape::Cube, 0);
		Torso.Center = FVector(0.f, 0.f, 0.5f);
		Torso.Size = FVector(1.f, 1.f, 1.f);

		const FTransform Tall = PartTransform(Torso, FVector(100.f, 100.f, 200.f));
		const FTransform Low = PartTransform(Torso, FVector(100.f, 100.f, 60.f));
		TestEqual(TEXT("hoch: Mitte bei 100 cm"), (float)Tall.GetLocation().Z, 100.f, 0.01f);
		TestEqual(TEXT("flach: Mitte bei 30 cm"), (float)Low.GetLocation().Z, 30.f, 0.01f);
		TestEqual(TEXT("flach: Hoehenfaktor 0,6"), (float)Low.GetScale3D().Z, 0.6f, 0.001f);
	}

	// 3. Drehung bleibt erhalten
	{
		FMilPlaceholderPart Part = MakePart(EMilPlaceholderShape::Cylinder, 0);
		Part.Rotation = FRotator(0.f, 45.f, 0.f);
		const FTransform T = PartTransform(Part, FVector(100.f));
		TestEqual(TEXT("Drehung"), (float)T.Rotator().Yaw, 45.f, 0.01f);
	}

	// 4. Budgetregel: fuenf Teile, aber nur drei Paare (Form, Farbgruppe) -> drei Zeichenaufrufe
	{
		TArray<FMilPlaceholderPart> Parts;
		Parts.Add(MakePart(EMilPlaceholderShape::Cube, 0));		// Beine
		Parts.Add(MakePart(EMilPlaceholderShape::Cube, 0));		// Rumpf
		Parts.Add(MakePart(EMilPlaceholderShape::Sphere, 0));	// Kopf
		Parts.Add(MakePart(EMilPlaceholderShape::Cube, 1));		// Waffe
		Parts.Add(MakePart(EMilPlaceholderShape::Cube, 1));		// Gepaeck

		TestEqual(TEXT("fuenf Teile kosten drei Zeichenaufrufe"), CountDrawGroups(Parts), 3);

		TArray<FDrawGroup> Groups;
		BuildDrawGroups(Parts, Groups);
		TestEqual(TEXT("drei Gruppen"), Groups.Num(), 3);
		TestEqual(TEXT("erste Gruppe: Wuerfel, Grundfarbe"), (int32)Groups[0].Shape, (int32)EMilPlaceholderShape::Cube);
		TestEqual(TEXT("erste Gruppe hat zwei Teile"), Groups[0].Parts.Num(), 2);
		TestEqual(TEXT("zweite Gruppe: Kugel"), (int32)Groups[1].Shape, (int32)EMilPlaceholderShape::Sphere);
		TestEqual(TEXT("dritte Gruppe: Farbgruppe 1"), Groups[2].ColorGroup, 1);
		TestEqual(TEXT("dritte Gruppe hat zwei Teile"), Groups[2].Parts.Num(), 2);

		// Jedes Teil liegt in genau einer Gruppe
		int32 Total = 0;
		for (const FDrawGroup& G : Groups)
		{
			Total += G.Parts.Num();
		}
		TestEqual(TEXT("kein Teil geht verloren"), Total, Parts.Num());
	}

	// 5. Teil ohne Form wird uebersprungen und erzeugt keine Gruppe
	{
		TArray<FMilPlaceholderPart> Parts;
		Parts.Add(MakePart(EMilPlaceholderShape::None, 0));
		Parts.Add(MakePart(EMilPlaceholderShape::Cube, 0));
		TestEqual(TEXT("nur die Form zaehlt"), CountDrawGroups(Parts), 1);

		TArray<FDrawGroup> Groups;
		BuildDrawGroups(Parts, Groups);
		TestEqual(TEXT("Verweis zeigt auf das richtige Teil"), Groups[0].Parts[0], 1);
	}

	// 6. Leere Liste: keine Gruppen. Dann bleibt der einfache Platzhalter zustaendig.
	{
		TestEqual(TEXT("keine Teile, keine Gruppen"), CountDrawGroups(TArray<FMilPlaceholderPart>()), 0);
	}

	return true;
}
