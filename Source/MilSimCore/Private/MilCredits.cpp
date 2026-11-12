#include "MilCredits.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace MilSim::Credits
{
	static void SplitRow(const FString& Line, TArray<FString>& Cells)
	{
		Cells.Reset();
		FString Row = Line.TrimStartAndEnd();
		Row.RemoveFromStart(TEXT("|"));
		Row.RemoveFromEnd(TEXT("|"));
		Row.ParseIntoArray(Cells, TEXT("|"), false);
		for (FString& Cell : Cells)
		{
			Cell.TrimStartAndEndInline();
		}
	}

	int32 Parse(const FString& Markdown, TArray<FMilCreditEntry>& Out, TArray<FString>* Problems)
	{
		Out.Reset();
		TArray<FString> Lines;
		Markdown.ParseIntoArrayLines(Lines, false);
		bool bInTable = false;
		TArray<FString> Cells;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			const FString Line = Lines[i].TrimStartAndEnd();
			if (!Line.StartsWith(TEXT("|")))
			{
				bInTable = false;
				continue;
			}
			SplitRow(Line, Cells);
			if (!bInTable)
			{
				// Kopfzeile des Registers erkennen; andere Tabellen in der Datei bleiben unberuehrt
				bInTable = Cells.Num() > 0 && Cells[0] == TEXT("Inhalt");
				continue;
			}
			if (Cells.Num() > 0 && Cells[0].StartsWith(TEXT("---")))
			{
				continue;	// Trennzeile
			}
			if (Cells.Num() != 6)
			{
				if (Problems)
				{
					Problems->Add(FString::Printf(TEXT("Zeile %d: %d statt 6 Spalten"), i + 1, Cells.Num()));
				}
				continue;
			}
			FMilCreditEntry Entry{ Cells[0], Cells[1], Cells[2], Cells[3], Cells[4], Cells[5] };
			if (Entry.Content.IsEmpty() || Entry.License.IsEmpty() || Entry.Author.IsEmpty())
			{
				if (Problems)
				{
					Problems->Add(FString::Printf(TEXT("Zeile %d: Inhalt, Lizenz und Urheber sind Pflicht"), i + 1));
				}
				continue;
			}
			Out.Add(MoveTemp(Entry));
		}
		return Out.Num();
	}

	FString RegisterPath()
	{
		return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("MilSim/Credits/CREDITS.md"));
	}

	bool LoadRegister(TArray<FMilCreditEntry>& Out, TArray<FString>* Problems)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *RegisterPath()))
		{
			Out.Reset();
			if (Problems)
			{
				Problems->Add(FString::Printf(TEXT("Register fehlt: %s"), *RegisterPath()));
			}
			return false;
		}
		Parse(Text, Out, Problems);
		return true;
	}

	TArray<FString> FormatLines(TConstArrayView<FMilCreditEntry> Entries)
	{
		TArray<FString> Lines;
		for (const FMilCreditEntry& Entry : Entries)
		{
			FString Line = FString::Printf(TEXT("%s - %s - %s"), *Entry.Content, *Entry.Author, *Entry.License);
			if (!Entry.Source.IsEmpty())
			{
				Line += FString::Printf(TEXT(" (%s)"), *Entry.Source);
			}
			Lines.Add(MoveTemp(Line));
		}
		return Lines;
	}
}
