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
