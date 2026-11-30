#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "HAL/PlatformMemory.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Kismet/GameplayStatics.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "HAL/IConsoleManager.h"
#include "MilSaveGame.h"
#include "MilStackSampler.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel KG, KG-M1 Messung: erzeugte Welt in vier Groessen (8 x 8 bis 20 x 40 km) mit den Vorgaben des Menues (0,4 Orte je km2), dazu 20 x 40 km mit 0,15 und dem Hoechstwert 2.
// Gemessen werden der Aufbau (Generator und Weltbauer; Einzelabschnitte im Log unter "Weltgenerierung" und
// "Weltbauer: Dauer"), Speicher, Zahl der Actors und Komponenten, Spielstandgroesse und 200 Simulationsschritte
// mit einer kleinen Truppe je Seite. Zeile je Lauf in Saved/Benchmarks/mapsize.csv. Parameter "<X>x<Y>[_<Orte je km2>]".
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilMapSizePerfTest, "MilSimPerf.MapSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

void FMilMapSizePerfTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const TCHAR* Case : { TEXT("8x8"), TEXT("12x12"), TEXT("20x20"), TEXT("20x40"), TEXT("20x40_0.15"), TEXT("20x40_2") })
	{
		OutBeautifiedNames.Add(Case);
		OutTestCommands.Add(Case);
	}
}

bool FMilMapSizePerfTest::RunTest(const FString& Parameters)
{
	FString Size = Parameters;
	FString DensityText;
	Parameters.Split(TEXT("_"), &Size, &DensityText);
	if (Size.IsEmpty())
	{
		Size = Parameters;
	}
	FString XText, YText;
	if (!Size.Split(TEXT("x"), &XText, &YText))
	{
		AddError(FString::Printf(TEXT("Parameter %s"), *Parameters));
		return false;
	}
	const float SizeX = FCString::Atof(*XText) * 1000.f;
	const float SizeY = FCString::Atof(*YText) * 1000.f;
	const float Density = DensityText.IsEmpty() ? -1.f : FCString::Atof(*DensityText);

	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, SizeX, SizeY, Density, Parameters]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilSaveSubsystem* Saves = W ? W->GetSubsystem<UMilSaveSubsystem>() : nullptr;
		if (!Scenario || !Instance || !Simulation || !Saves)
		{
			return false;
		}
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(GetDefault<UMilSimSettings>()->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World.Seed = 1;
		Setup.World.SizeMetersX = SizeX;
		Setup.World.SizeMetersY = SizeY;
		if (Density >= 0.f)
		{
			Setup.World.SettlementsPerSqKm = Density;
		}
		Setup.Options.bPlacementPhase = false;
		auto Force = [](const TCHAR* Path) { FMilScenarioForce F; F.Template = Path; return F; };
		Setup.Sides[0].Forces = { Force(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_PzGrenKp.DA_Org_DEU_PzGrenKp")) };
		Setup.Sides[1].Forces = { Force(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_RUS_MotSchtzKp.DA_Org_RUS_MotSchtzKp")) };
		Setup.Sides[0].AIOrder = EMilScenarioAIOrder::Defend;
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Attack;
		Instance->SetEditedWorld(nullptr);

		// Stichproben-Profiler auch fuer den Aufbau (-dpcvars=MilSim.Perf.Sample=<ms>); Spalte "ms" = Sekunden des Aufbaus x 1000
		const IConsoleVariable* SampleVar = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.Perf.Sample"));
		const float SampleMs = SampleVar ? SampleVar->GetFloat() : 0.f;
		TUniquePtr<FMilStackSampler> Sampler;
		if (SampleMs > 0.f)
		{
			Sampler = MakeUnique<FMilStackSampler>(FPlatformTLS::GetCurrentThreadId(), SampleMs);
			Sampler->Begin();
		}
		const uint64 MemoryBefore = FPlatformMemory::GetStats().UsedPhysical;
		FString Error;
		const double BuildStart = FPlatformTime::Seconds();
		const bool bBuilt = Scenario->BuildScenario(Setup, &Error);
		const double BuildSeconds = FPlatformTime::Seconds() - BuildStart;
		if (Sampler)
		{
			Sampler->Finish();
			const FString SamplePath = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Benchmarks")
				/ FString::Printf(TEXT("Samples_MapSize_%s_%s.md"), *Parameters, *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))));
			FFileHelper::SaveStringToFile(Sampler->BuildReport(FString::Printf(TEXT("Aufbau Kartengroesse %s"), *Parameters), BuildSeconds * 1000.0, 60, FString()),
				*SamplePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
		const uint64 MemoryAfter = FPlatformMemory::GetStats().UsedPhysical;
		if (!TestTrue(FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), bBuilt))
		{
			return true;
		}

		int32 Actors = 0;
		int32 Components = 0;
		TMap<FName, int32> ByClass;
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			++Actors;
			Components += It->GetComponents().Num();
			for (const UActorComponent* Component : It->GetComponents())
			{
				if (Component)
				{
					++ByClass.FindOrAdd(FName(*FString::Printf(TEXT("%s/%s"), *It->GetClass()->GetName(), *Component->GetClass()->GetName())));
				}
			}
		}
		ByClass.ValueSort(TGreater<int32>());
		FString Top;
		int32 Shown = 0;
		for (const TPair<FName, int32>& Pair : ByClass)
		{
			if (Shown++ >= 12) { break; }
			Top += FString::Printf(TEXT("%s %d; "), *Pair.Key.ToString(), Pair.Value);
		}
		AddInfo(FString::Printf(TEXT("Komponenten %s nach Actor/Klasse: %s"), *Parameters, *Top));
		// Speicher je Objektklasse (Ressourcengroesse exklusiv, ohne Engine-Grundlast nur grob): die groessten
		{
			TMap<FName, double> Bytes;
			double Sum = 0.0;
			for (TObjectIterator<UObject> It; It; ++It)
			{
				const double Size = static_cast<double>(It->GetResourceSizeBytes(EResourceSizeMode::EstimatedTotal));
				if (Size > 0.0)
				{
					Bytes.FindOrAdd(It->GetClass()->GetFName()) += Size;
					Sum += Size;
				}
			}
			Bytes.ValueSort(TGreater<double>());
			FString Mem;
			int32 Count = 0;
			for (const TPair<FName, double>& Pair : Bytes)
			{
				if (Count++ >= 12) { break; }
				Mem += FString::Printf(TEXT("%s %.0f MB; "), *Pair.Key.ToString(), Pair.Value / 1048576.0);
			}
			AddInfo(FString::Printf(TEXT("Speicher %s nach Klasse (gesamt %.0f MB, Prozess %.0f MB): %s"), *Parameters, Sum / 1048576.0,
				FPlatformMemory::GetStats().UsedPhysical / 1048576.0, *Mem));
		}

		const double SaveStart = FPlatformTime::Seconds();
		UMilSaveGame* Save = Saves->CreateSnapshot(TEXT("KG-M1"));
		TArray<uint8> SaveBytes;
		const bool bSaved = Save && UGameplayStatics::SaveGameToMemory(Save, SaveBytes);
		const double SaveSeconds = FPlatformTime::Seconds() - SaveStart;
		TestTrue(TEXT("Spielstand erzeugt"), bSaved);
		// Aufschluesselung: Spielstand ohne Weltbeschreibung, dann zusaetzlich ohne Bauwerke (nur Messung, Kopie)
		if (bSaved)
		{
			// je Feld: Feld leeren, neu schreiben, Unterschied (Felder nacheinander, Reihenfolge der Klasse)
			{
				TArray<uint8> Before;
				UMilSaveGame* Copy = DuplicateObject<UMilSaveGame>(Save, GetTransientPackage());
				UGameplayStatics::SaveGameToMemory(Copy, Before);
				FString Fields;
				for (TFieldIterator<FProperty> It(UMilSaveGame::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
				{
					It->ClearValue_InContainer(Copy);
					TArray<uint8> After;
					UGameplayStatics::SaveGameToMemory(Copy, After);
					if (Before.Num() - After.Num() > 512 * 1024)
					{
						Fields += FString::Printf(TEXT("%s %.1f MB; "), *It->GetName(), (Before.Num() - After.Num()) / 1048576.0);
					}
					Before = MoveTemp(After);
				}
				AddInfo(FString::Printf(TEXT("Spielstand %s nach Feld: %s"), *Parameters, *Fields));
			}
			// Bauwerke im Spielstand nach Art (die haeufigsten)
			TMap<FString, int32> ByDefinition;
			TArray<FMilSavedStructure> SavedStructures;
			UMilSaveSubsystem::GetSavedStructures(*Save, SavedStructures);
			for (const FMilSavedStructure& Entry : SavedStructures)
			{
				++ByDefinition.FindOrAdd(Entry.Definition.GetAssetName());
			}
			ByDefinition.ValueSort(TGreater<int32>());
			FString Kinds;
			int32 Listed = 0;
			for (const TPair<FString, int32>& Pair : ByDefinition)
			{
				if (Listed++ >= 8) { break; }
				Kinds += FString::Printf(TEXT("%s %d; "), *Pair.Key, Pair.Value);
			}
			AddInfo(FString::Printf(TEXT("Spielstand %s: %d Bauwerke, Welt ungepackt %.1f MB; Arten: %s"), *Parameters, SavedStructures.Num(),
				Save->WorldRawBytes / 1048576.0, *Kinds));
		}

		constexpr int32 Steps = 200;
		TUniquePtr<FMilStackSampler> StepSampler;
		if (SampleMs > 0.f)
		{
			StepSampler = MakeUnique<FMilStackSampler>(FPlatformTLS::GetCurrentThreadId(), SampleMs);
			StepSampler->Begin();
		}
		const double SimStart = FPlatformTime::Seconds();
		Simulation->RunStepsImmediately(Steps);
		const double StepMs = (FPlatformTime::Seconds() - SimStart) * 1000.0 / Steps;
		if (StepSampler)
		{
			StepSampler->Finish();
			const FString SamplePath = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Benchmarks")
				/ FString::Printf(TEXT("Samples_MapSizeSteps_%s_%s.md"), *Parameters, *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))));
			FFileHelper::SaveStringToFile(StepSampler->BuildReport(FString::Printf(TEXT("Schritte Kartengroesse %s"), *Parameters), StepMs),
				*SamplePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}

		const double MemoryMB = MemoryAfter > MemoryBefore ? (MemoryAfter - MemoryBefore) / (1024.0 * 1024.0) : 0.0;
		const FString Line = FString::Printf(TEXT("%s;%s;%.0f;%.0f;%.2f;%.1f;%.0f;%d;%d;%.1f;%.2f;%.3f"),
			*FDateTime::UtcNow().ToIso8601(), *Parameters, SizeX, SizeY, Setup.World.SettlementsPerSqKm, BuildSeconds,
			MemoryMB, Actors, Components, SaveBytes.Num() / (1024.0 * 1024.0), SaveSeconds, StepMs);
		AddInfo(FString::Printf(TEXT("Kartengroesse %s: Aufbau %.1f s, Speicher +%.0f MB, %d Actors, %d Komponenten, Spielstand %.1f MB (%.2f s), Schritt %.3f ms"),
			*Parameters, BuildSeconds, MemoryMB, Actors, Components, SaveBytes.Num() / (1024.0 * 1024.0), SaveSeconds, StepMs));

		const FString Csv = FPaths::ProjectSavedDir() / TEXT("Benchmarks/mapsize.csv");
		if (!IFileManager::Get().FileExists(*Csv))
		{
			FFileHelper::SaveStringToFile(TEXT("timestamp;case;sizeX;sizeY;townsPerKm2;buildS;memoryMB;actors;components;saveMB;saveS;stepMs\n"), *Csv);
		}
		FFileHelper::SaveStringToFile(Line + TEXT("\n"), *Csv, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
