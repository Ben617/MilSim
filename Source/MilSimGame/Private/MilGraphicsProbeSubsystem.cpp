#include "MilGraphicsProbeSubsystem.h"
#include "MilRtsCameraPawn.h"
#include "MilSimLog.h"
#include "MilSimProfiling.h"
#include "MilUnitRepresentationActor.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "RHIGlobals.h"
#include "RHIStats.h"
#include "Scalability.h"
#include "UnrealClient.h"

bool UMilGraphicsProbeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UMilGraphicsProbeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMilGraphicsProbeSubsystem, STATGROUP_Tickables);
}

bool UMilGraphicsProbeSubsystem::CanMeasure()
{
	return FApp::CanEverRender() && !GUsingNullRHI;
}

void UMilGraphicsProbeSubsystem::SetQualityLevel(int32 Level)
{
	Scalability::FQualityLevels Levels;
	Levels.SetFromSingleQualityLevel(FMath::Clamp(Level, 0, 3));
	Scalability::SetQualityLevels(Levels, true);
}

int32 UMilGraphicsProbeSubsystem::GetQualityLevel()
{
	return Scalability::GetQualityLevels().GetSingleQualityLevel();
}

bool UMilGraphicsProbeSubsystem::Start(int32 Frames, const FString& Label, int32 SkipFrames)
{
	if (bMeasuring || !CanMeasure())
	{
		UE_CLOG(!CanMeasure(), LogMilSim, Warning, TEXT("Grafikmessung: ohne Rendering (z. B. -NullRHI) nicht moeglich"));
		return false;
	}
	FramesWanted = FMath::Max(1, Frames);
	FramesToSkip = FMath::Max(0, SkipFrames);
	Samples.Reset();
	Samples.Reserve(FramesWanted);
	Context = FMilGraphicsContext();
	Context.Label = Label;
	// Die Statistik der Simulation beginnt mit der Messung neu, damit die Aufteilung dieselben Bilder meint
	if (FMilSimProfiler* Profiler = MilSim::Profiling::Get(GetWorld()))
	{
		Profiler->Reset();
	}
	bMeasuring = true;
	bHasResult = false;
	return true;
}

void UMilGraphicsProbeSubsystem::Tick(float DeltaTime)
{
	if (!bMeasuring)
	{
		return;
	}
	if (FramesToSkip > 0)
	{
		--FramesToSkip;
		return;
	}
	// Die Zaehler der Engine gelten fuer das zuletzt fertige Bild; ueber die Messreihe gleicht sich das aus.
	FMilFrameSample Sample;
	Sample.FrameMs = static_cast<float>(FApp::GetDeltaTime() * 1000.0);
	Sample.GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
	Sample.RenderMs = FPlatformTime::ToMilliseconds(GRenderThreadTime);
	Sample.GpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	Sample.DrawCalls = GNumDrawCallsRHI[0];
	Sample.Triangles = GNumPrimitivesDrawnRHI[0];
	Samples.Add(Sample);
	if (Samples.Num() >= FramesWanted)
	{
		Finish();
	}
}

void UMilGraphicsProbeSubsystem::CollectContext()
{
	UWorld* World = GetWorld();
	Context.Adapter = GRHIAdapterName;
	Context.QualityLevel = GetQualityLevel();
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
	{
		Context.Resolution = GEngine->GameViewport->Viewport->GetSizeXY();
	}
	if (const UMilUnitSubsystem* Units = World->GetSubsystem<UMilUnitSubsystem>())
	{
		Context.Soldiers = Units->GetStore().Num();
	}
	if (const UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>())
	{
		Context.Vehicles = Vehicles->GetStore().Num();
	}
	for (TActorIterator<AMilUnitRepresentationActor> It(World); It; ++It)
	{
		Context.RepresentationActors += It->IsHidden() ? 0 : 1;
	}
	for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
	{
		if (It->GetWorld() == World && It->IsRegistered() && It->GetInstanceCount() > 0)
		{
			++Context.InstancedComponents;
			Context.Instances += It->GetInstanceCount();
		}
	}
	Context.UsedPhysicalBytes = static_cast<int64>(FPlatformMemory::GetStats().UsedPhysical);
	FTextureMemoryStats Textures;
	RHIGetTextureMemoryStats(Textures);
	Context.TextureBytes = static_cast<int64>(Textures.StreamingMemorySize + Textures.NonStreamingMemorySize);
	Context.VideoMemoryBytes = Textures.DedicatedVideoMemory;
	if (const FMilSimProfiler* Profiler = MilSim::Profiling::Get(World))
	{
		const int32 Frames = FMath::Max(1, Samples.Num() + 30);	// die Statistik laeuft seit Start(), also samt Einschwingen
		Context.StepMs = Profiler->GetSeries(EMilSimSegment::Step).Mean();
		Context.StepsPerFrame = static_cast<double>(Profiler->GetSeries(EMilSimSegment::Step).Num()) / Frames;
		Context.SimMsPerFrame = Context.StepMs * Context.StepsPerFrame;
		Context.RepresentationMs = Profiler->GetSeries(EMilSimSegment::Representation).Mean();
		Context.HudMs = Profiler->GetSeries(EMilSimSegment::Hud).Mean();
		// die teuersten Abschnitte des Schritts (ohne den Schritt selbst und ohne Unterabschnitte doppelt zu werten)
		TArray<TPair<double, const TCHAR*>> Segments;
		for (int32 k = static_cast<int32>(EMilSimSegment::Commands); k < static_cast<int32>(EMilSimSegment::Frame); ++k)
		{
			const EMilSimSegment Segment = static_cast<EMilSimSegment>(k);
			Segments.Emplace(Profiler->GetSeries(Segment).Mean(), FMilSimProfiler::GetSegmentName(Segment));
		}
		Segments.Sort([](const TPair<double, const TCHAR*>& A, const TPair<double, const TCHAR*>& B) { return A.Key > B.Key; });
		for (int32 k = 0; k < Segments.Num() && k < 8; ++k)
		{
			Context.TopSegments += FString::Printf(TEXT("%s%s %.2f"), k > 0 ? TEXT(", ") : TEXT(""), Segments[k].Value, Segments[k].Key);
		}
	}
	if (const APlayerController* Controller = World->GetFirstPlayerController())
	{
		if (const AMilRtsCameraPawn* Camera = Cast<AMilRtsCameraPawn>(Controller->GetPawn()))
		{
			Context.CameraDistance = Camera->GetCurrentArmLength();
		}
	}
}

void UMilGraphicsProbeSubsystem::Finish()
{
	bMeasuring = false;
	Summary = MilSim::Graphics::Summarize(Samples);
	CollectContext();
	ReportPath = WriteReport();
	bHasResult = true;
	UE_LOG(LogMilSim, Log, TEXT("Grafikmessung %s, Spiel-Thread je Bild: Simulation %.2f ms (%.2f Schritte zu %.2f ms), Darstellung %.2f, HUD %.2f, Rest %.2f; Schritt: %s"),
		*Context.Label, Context.SimMsPerFrame, Context.StepsPerFrame, Context.StepMs, Context.RepresentationMs, Context.HudMs,
		Summary.Game.Mean - Context.SimMsPerFrame - Context.RepresentationMs - Context.HudMs, *Context.TopSegments);
	UE_LOG(LogMilSim, Log, TEXT("Grafikmessung %s: %d Bilder, %.1f Bilder/s im Mittel (p99 %.1f); Bild %.2f ms (p95 %.2f, p99 %.2f), Spiel %.2f, Render %.2f, Grafikkarte %.2f ms; %.0f Zeichenaufrufe, %.0f Dreiecke; Stufe %d, %dx%d, %d Soldaten (%d Actor, %d Instanzen in %d Bauteilen)"),
		*Context.Label, Summary.Frames, Summary.FpsMean, Summary.FpsP99, Summary.Frame.Mean, Summary.Frame.P95, Summary.Frame.P99,
		Summary.Game.Mean, Summary.Render.Mean, Summary.Gpu.Mean, Summary.DrawCalls.Mean, Summary.Triangles.Mean,
		Context.QualityLevel, Context.Resolution.X, Context.Resolution.Y, Context.Soldiers, Context.RepresentationActors,
		Context.Instances, Context.InstancedComponents);
}

FString UMilGraphicsProbeSubsystem::WriteReport() const
{
	const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Benchmarks"));
	IFileManager::Get().MakeDirectory(*Directory, true);
	auto Series = [](const TCHAR* Name, const FMilSeriesStats& S)
	{
		return FString::Printf(TEXT("  \"%s\": { \"mean\": %.3f, \"p50\": %.3f, \"p95\": %.3f, \"p99\": %.3f, \"max\": %.3f }"),
			Name, S.Mean, S.P50, S.P95, S.P99, S.Max);
	};
	const FString Stamp = FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"));
	const FString Safe = FPaths::MakeValidFileName(Context.Label.IsEmpty() ? FString(TEXT("Messung")) : Context.Label);
	FString Json = TEXT("{\n");
	Json += FString::Printf(TEXT("  \"label\": \"%s\",\n  \"time\": \"%s\",\n  \"adapter\": \"%s\",\n  \"resolution\": [%d, %d],\n  \"quality\": %d,\n"),
		*Context.Label.ReplaceCharWithEscapedChar(), *Stamp, *Context.Adapter.ReplaceCharWithEscapedChar(),
		Context.Resolution.X, Context.Resolution.Y, Context.QualityLevel);
	Json += FString::Printf(TEXT("  \"soldiers\": %d,\n  \"vehicles\": %d,\n  \"representationActors\": %d,\n  \"instancedComponents\": %d,\n  \"instances\": %d,\n"),
		Context.Soldiers, Context.Vehicles, Context.RepresentationActors, Context.InstancedComponents, Context.Instances);
	Json += FString::Printf(TEXT("  \"cameraDistanceCm\": %.0f,\n  \"usedPhysicalMB\": %.0f,\n  \"textureMB\": %.0f,\n  \"videoMemoryMB\": %.0f,\n"),
		Context.CameraDistance, Context.UsedPhysicalBytes / 1048576.0, Context.TextureBytes / 1048576.0, Context.VideoMemoryBytes / 1048576.0);
	Json += FString::Printf(TEXT("  \"simMsPerFrame\": %.3f,\n  \"stepMs\": %.3f,\n  \"stepsPerFrame\": %.3f,\n  \"representationMs\": %.3f,\n  \"hudMs\": %.3f,\n  \"stepSegments\": \"%s\",\n"),
		Context.SimMsPerFrame, Context.StepMs, Context.StepsPerFrame, Context.RepresentationMs, Context.HudMs, *Context.TopSegments);
	Json += FString::Printf(TEXT("  \"frames\": %d,\n  \"fpsMean\": %.2f,\n  \"fpsP99\": %.2f,\n"), Summary.Frames, Summary.FpsMean, Summary.FpsP99);
	Json += Series(TEXT("frameMs"), Summary.Frame) + TEXT(",\n") + Series(TEXT("gameMs"), Summary.Game) + TEXT(",\n")
		+ Series(TEXT("renderMs"), Summary.Render) + TEXT(",\n") + Series(TEXT("gpuMs"), Summary.Gpu) + TEXT(",\n")
		+ Series(TEXT("drawCalls"), Summary.DrawCalls) + TEXT(",\n") + Series(TEXT("triangles"), Summary.Triangles) + TEXT("\n}\n");
	const FString Path = Directory / FString::Printf(TEXT("Graphics_%s_%s.json"), *Safe, *Stamp);
	FFileHelper::SaveStringToFile(Json, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	// Eine Zeile je Messung fuer den schnellen Vergleich
	const FString CsvPath = Directory / TEXT("graphics2.csv");
	FString Line;
	if (!IFileManager::Get().FileExists(*CsvPath))
	{
		Line += TEXT("Zeit;Name;Stufe;Aufloesung;Soldaten;Actor;Instanzen;Kamera m;Bilder/s;Bild ms;Bild p95;Bild p99;Spiel ms;Render ms;Grafikkarte ms;Zeichenaufrufe;Dreiecke;RAM MB;Textur MB;Simulation ms;Darstellung ms;HUD ms;Schritt ms\n");
	}
	Line += FString::Printf(TEXT("%s;%s;%d;%dx%d;%d;%d;%d;%.0f;%.1f;%.2f;%.2f;%.2f;%.2f;%.2f;%.2f;%.0f;%.0f;%.0f;%.0f;%.2f;%.2f;%.2f;%.2f\n"),
		*Stamp, *Context.Label, Context.QualityLevel, Context.Resolution.X, Context.Resolution.Y, Context.Soldiers,
		Context.RepresentationActors, Context.Instances, Context.CameraDistance / 100.f, Summary.FpsMean, Summary.Frame.Mean,
		Summary.Frame.P95, Summary.Frame.P99, Summary.Game.Mean, Summary.Render.Mean, Summary.Gpu.Mean, Summary.DrawCalls.Mean,
		Summary.Triangles.Mean, Context.UsedPhysicalBytes / 1048576.0, Context.TextureBytes / 1048576.0,
		Context.SimMsPerFrame, Context.RepresentationMs, Context.HudMs, Context.StepMs);
	FFileHelper::SaveStringToFile(Line, *CsvPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	return Path;
}

// ------------------------------------------------------------------------------------------------ Konsolenbefehle

static FAutoConsoleCommandWithWorldAndArgs GMilGfxMeasureCommand(
	TEXT("MilSim.Gfx.Measure"),
	TEXT("Grafikmessung: MilSim.Gfx.Measure [Bilder=600] [Name]. Misst Bildzeit, Zeichenaufrufe, Dreiecke und Speicher; Bericht unter Saved/Benchmarks."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UMilGraphicsProbeSubsystem* Probe = World ? World->GetSubsystem<UMilGraphicsProbeSubsystem>() : nullptr;
		if (!Probe)
		{
			UE_LOG(LogMilSim, Warning, TEXT("MilSim.Gfx.Measure: nur im laufenden Spiel"));
			return;
		}
		const int32 Frames = Args.Num() >= 1 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 600;
		const FString Label = Args.Num() >= 2 ? Args[1] : FString(TEXT("Konsole"));
		if (Probe->Start(Frames, Label))
		{
			UE_LOG(LogMilSim, Log, TEXT("Grafikmessung %s gestartet: %d Bilder"), *Label, Frames);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GMilGfxQualityCommand(
	TEXT("MilSim.Gfx.Quality"),
	TEXT("Qualitaetsstufe der Engine fuer alle Gruppen: MilSim.Gfx.Quality <0 niedrig | 1 mittel | 2 hoch | 3 episch>."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld*)
	{
		if (Args.Num() >= 1)
		{
			UMilGraphicsProbeSubsystem::SetQualityLevel(FCString::Atoi(*Args[0]));
		}
		UE_LOG(LogMilSim, Log, TEXT("Qualitaetsstufe: %d"), UMilGraphicsProbeSubsystem::GetQualityLevel());
	}));
