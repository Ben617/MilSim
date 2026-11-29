#include "MilStackSampler.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformStackWalk.h"
#include "HAL/PlatformTime.h"
#include "HAL/RunnableThread.h"

FMilStackSampler::FMilStackSampler(uint32 InTargetThreadId, float InIntervalMs)
	: TargetThreadId(InTargetThreadId)
	, IntervalMs(FMath::Max(0.1f, InIntervalMs))
{
}

FMilStackSampler::~FMilStackSampler()
{
	Finish();
}

void FMilStackSampler::Begin()
{
	if (Thread)
	{
		return;
	}
	// Speicher vorab: Der Messthread soll nicht wachsen muessen (Reallokation geschieht ohnehin nur bei laufendem
	// Ziel-Thread, siehe Run)
	Frames.Reserve(20000 * 16);
	Depths.Reserve(20000);
	bStopping = false;
	Thread = FRunnableThread::Create(this, TEXT("MilStackSampler"), 0, TPri_AboveNormal);
}

void FMilStackSampler::Finish()
{
	if (Thread)
	{
		bStopping = true;
		Thread->WaitForCompletion();
		delete Thread;
		Thread = nullptr;
	}
}

uint32 FMilStackSampler::Run()
{
	uint64 Local[MaxDepth];
	double Next = FPlatformTime::Seconds();
	while (!bStopping)
	{
		// Der Ziel-Thread ist nur waehrend des Aufrufs angehalten; das Kopieren danach laeuft parallel zu ihm
		const uint32 Depth = FPlatformStackWalk::CaptureThreadStackBackTrace(TargetThreadId, Local, MaxDepth);
		if (Depth > 0)
		{
			// Ruecksprungadressen zeigen hinter den Aufruf; endet eine Funktion mit einem Aufruf, laege die Adresse schon
			// in der naechsten Funktion. Darum alle Rahmen ausser dem obersten um 1 zuruecksetzen (in den Aufruf hinein).
			for (uint32 f = 1; f < Depth; ++f)
			{
				Local[f] -= 1;
			}
			Frames.Append(Local, static_cast<int32>(Depth));
			Depths.Add(static_cast<int32>(Depth));
		}
		Next += IntervalMs / 1000.0;
		const double Wait = Next - FPlatformTime::Seconds();
		if (Wait > 0.0)
		{
			FPlatformProcess::SleepNoStats(static_cast<float>(Wait));
		}
		else
		{
			Next = FPlatformTime::Seconds();	// hinterher: nicht aufholen, sonst Stichproben in Folge
		}
	}
	return 0;
}

namespace
{
	struct FRow
	{
		FString Name;
		int32 Count = 0;
	};

	void SortedRows(const TMap<FString, int32>& Counts, TArray<FRow>& Out)
	{
		Out.Reset(Counts.Num());
		for (const TPair<FString, int32>& Pair : Counts)
		{
			Out.Add({ Pair.Key, Pair.Value });
		}
		Out.Sort([](const FRow& A, const FRow& B) { return A.Count != B.Count ? A.Count > B.Count : A.Name < B.Name; });
	}

	bool IsProjectFunction(const FString& Name)
	{
		return Name.Contains(TEXT("Mil"), ESearchCase::CaseSensitive);
	}
}

FString FMilStackSampler::BuildReport(const FString& Title, double MeanStepMs, int32 TopN, const FString& StackFilter) const
{
	FPlatformStackWalk::InitStackWalking();
	// Adressen einmal uebersetzen
	TMap<uint64, FString> Names;
	for (const uint64 Pc : Frames)
	{
		if (!Names.Contains(Pc))
		{
			FProgramCounterSymbolInfo Info;
			FPlatformStackWalk::ProgramCounterToSymbolInfo(Pc, Info);
			FString Name = ANSI_TO_TCHAR(Info.FunctionName);
			if (Name.IsEmpty())
			{
				Name = FString::Printf(TEXT("%s+0x%llx"), ANSI_TO_TCHAR(Info.ModuleName), Info.OffsetInModule);
			}
			Names.Add(Pc, MoveTemp(Name));
		}
	}

	// Nur Stichproben im Simulationsschritt zaehlen (irgendein Rahmen aus UMilSimulationSubsystem)
	TMap<FString, int32> Self, SelfProject, Inclusive, Callers;
	int32 InStep = 0;
	int32 Offset = 0;
	TSet<FString> Seen;
	for (const int32 Depth : Depths)
	{
		const TConstArrayView<uint64> Stack(Frames.GetData() + Offset, Depth);
		Offset += Depth;
		bool bStep = StackFilter.IsEmpty();
		for (const uint64 Pc : Stack)
		{
			if (bStep || Names[Pc].StartsWith(StackFilter))
			{
				bStep = true;
				break;
			}
		}
		if (!bStep)
		{
			continue;
		}
		++InStep;
		Self.FindOrAdd(Names[Stack[0]])++;
		for (int32 f = 0; f < Stack.Num(); ++f)
		{
			if (IsProjectFunction(Names[Stack[f]]))
			{
				SelfProject.FindOrAdd(Names[Stack[f]])++;
				// Aufrufer: naechster andere Projektrahmen darunter
				for (int32 g = f + 1; g < Stack.Num(); ++g)
				{
					if (IsProjectFunction(Names[Stack[g]]) && Names[Stack[g]] != Names[Stack[f]])
					{
						Callers.FindOrAdd(Names[Stack[f]] + TEXT("` <- `") + Names[Stack[g]])++;
						break;
					}
				}
				break;
			}
		}
		Seen.Reset();
		for (const uint64 Pc : Stack)
		{
			const FString& Name = Names[Pc];
			if (IsProjectFunction(Name) && !Seen.Contains(Name))
			{
				Seen.Add(Name);
				Inclusive.FindOrAdd(Name)++;
			}
		}
	}

	FString Out = FString::Printf(TEXT("# Stichproben %s\n\n"), *Title);
	Out += FString::Printf(TEXT("- Stichproben: %d, davon im Simulationsschritt %d (Abstand %.1f ms)\n"), Depths.Num(), InStep, IntervalMs);
	Out += FString::Printf(TEXT("- ms je Schritt = Anteil x mittlerer Schritt (%.2f ms, Lauf mit Stichproben)\n\n"), MeanStepMs);
	auto Table = [&](const TCHAR* Heading, const TMap<FString, int32>& Counts)
	{
		TArray<FRow> Rows;
		SortedRows(Counts, Rows);
		Out += FString::Printf(TEXT("## %s\n\n| Funktion | Stichproben | Anteil | ms je Schritt |\n|---|---|---|---|\n"), Heading);
		for (int32 i = 0; i < FMath::Min(TopN, Rows.Num()); ++i)
		{
			const double Share = InStep > 0 ? static_cast<double>(Rows[i].Count) / InStep : 0.0;
			Out += FString::Printf(TEXT("| `%s` | %d | %.1f %% | %.3f |\n"), *Rows[i].Name, Rows[i].Count, 100.0 * Share, Share * MeanStepMs);
		}
		Out += TEXT("\n");
	};
	Table(TEXT("Eigenzeit MilSim (oberster Rahmen aus dem Projekt)"), SelfProject);
	Table(TEXT("Eigenzeit MilSim nach Aufrufer (Funktion <- Aufrufer)"), Callers);
	Table(TEXT("Eigenzeit (oberster Rahmen)"), Self);
	Table(TEXT("Gesamtzeit MilSim (Funktion im Stapel)"), Inclusive);
	return Out;
}
