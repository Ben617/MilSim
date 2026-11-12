#include "Misc/AutomationTest.h"
#include "MilCredits.h"

#if WITH_DEV_AUTOMATION_TESTS

// GR-M12: Lizenz- und Quellenregister - Lesen der Tabelle, Fehlerfaelle, und "jeder Registereintrag erscheint"
// in den Anzeigezeilen des Menues (SMilShell::BuildCredits zeigt genau MilSim::Credits::FormatLines).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCreditsTest, "MilSim.Core.Credits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCreditsTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Credits;
	const FString Text = TEXT(
		"# Register\n"
		"| Andere | Tabelle |\n|---|---|\n| bleibt | aussen vor |\n\n"
		"| Inhalt | Pfad | Quelle | Lizenz | Urheber | Nennung |\n"
		"|---|---|---|---|---|---|\n"
		"| Baum A | /Game/Art/Tree | Bibliothek X | CC0 1.0 | Jemand | nein |\n"
		"| Motor | /Game/Sound/Engine | eigene Aufnahme | CC-BY 4.0 | Andere Person | ja |\n"
		"| kaputt | nur | vier | Spalten |\n"
		"| Ohne Lizenz | p | q |  | U | nein |\n");
	TArray<FMilCreditEntry> Entries;
	TArray<FString> Problems;
	TestEqual(TEXT("zwei gueltige Eintraege"), Parse(Text, Entries, &Problems), 2);
	TestEqual(TEXT("zwei Beanstandungen (Spaltenzahl, fehlende Lizenz)"), Problems.Num(), 2);
	if (Entries.Num() == 2)
	{
		TestEqual(TEXT("Inhalt"), Entries[0].Content, FString(TEXT("Baum A")));
		TestEqual(TEXT("Lizenz"), Entries[1].License, FString(TEXT("CC-BY 4.0")));
		TestEqual(TEXT("Nennung"), Entries[1].Attribution, FString(TEXT("ja")));
	}
	TArray<FMilCreditEntry> None;
	TestEqual(TEXT("ohne Registertabelle nichts"), Parse(TEXT("| Andere | Tabelle |\n|---|---|\n| a | b |\n"), None), 0);

	// Das mitgelieferte Register: vorhanden, fehlerfrei, und jeder Eintrag erscheint in der Anzeige
	TArray<FMilCreditEntry> Register;
	TArray<FString> RegisterProblems;
	TestTrue(TEXT("Register vorhanden"), LoadRegister(Register, &RegisterProblems));
	TestEqual(FString::Printf(TEXT("Register fehlerfrei (%s)"), *FString::Join(RegisterProblems, TEXT("; "))), RegisterProblems.Num(), 0);
	TestTrue(TEXT("Register hat Eintraege"), Register.Num() > 0);
	const TArray<FString> Lines = FormatLines(Register);
	TestEqual(TEXT("eine Zeile je Eintrag"), Lines.Num(), Register.Num());
	for (int32 i = 0; i < Register.Num() && i < Lines.Num(); ++i)
	{
		TestTrue(FString::Printf(TEXT("%s erscheint mit Urheber und Lizenz"), *Register[i].Content),
			Lines[i].Contains(Register[i].Content) && Lines[i].Contains(Register[i].Author) && Lines[i].Contains(Register[i].License));
	}
	return true;
}

#endif
