#include "MilGraphicsSubsystem.h"
#include "EngineUtils.h"
#include "MilTerrainActor.h"
#include "MilVegetationComponent.h"
#include "MilRepresentationSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Scalability.h"

namespace
{
	void SetCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByGameSetting);
		}
	}
}

bool UMilGraphicsSubsystem::UsesUserFile() const
{
	return !FApp::IsUnattended() && !GIsAutomationTesting;
}

void UMilGraphicsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	Presets = Settings->GraphicsPresets;
	for (FMilGraphicsLevel& Preset : Presets)
	{
		MilSim::GraphicsSettings::Sanitize(Preset);
	}
	// Ohne Stufen in den Projekteinstellungen: eine, die der bisherigen Darstellung entspricht
	if (Presets.IsEmpty())
	{
		FMilGraphicsLevel Fallback;
		Fallback.DisplayName = TEXT("Standard");
		Fallback.ActorDistance = Settings->RepresentationActorDistance;
		Fallback.MaxActors = Settings->MaxRepresentationActors;
		Fallback.HiddenDistance = Settings->RepresentationHiddenDistance;
		MilSim::GraphicsSettings::Sanitize(Fallback);
		Presets.Add(Fallback);
	}
	Current = Presets[FMath::Clamp(Settings->DefaultGraphicsPreset, 0, Presets.Num() - 1)];
	bHasChoice = false;
	if (UsesUserFile())
	{
		const UMilGraphicsUserSettings* User = GetDefault<UMilGraphicsUserSettings>();
		if (User->bHasChoice)
		{
			Current = User->Current;
			MilSim::GraphicsSettings::Sanitize(Current);
			bHasChoice = true;
		}
		// Nur im Spiel des Spielers gleich anwenden; im unbeaufsichtigten Lauf bleibt alles, wie die Engine startet
		Apply();
	}
}

int32 UMilGraphicsSubsystem::GetPresetIndex() const
{
	return MilSim::GraphicsSettings::FindMatchingPreset(Presets, Current);
}

void UMilGraphicsSubsystem::SetCurrent(const FMilGraphicsLevel& Level)
{
	Current = Level;
	MilSim::GraphicsSettings::Sanitize(Current);
	bHasChoice = true;
	Apply();
	Save();
}

bool UMilGraphicsSubsystem::ApplyPreset(int32 PresetIndex)
{
	if (!Presets.IsValidIndex(PresetIndex))
	{
		return false;
	}
	SetCurrent(MilSim::GraphicsSettings::WithPreset(Presets[PresetIndex], Current));
	UE_LOG(LogMilSim, Log, TEXT("Grafikstufe: %s"), *Presets[PresetIndex].DisplayName);
	return true;
}

void UMilGraphicsSubsystem::ResetToDefault()
{
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	Current = Presets[FMath::Clamp(Settings->DefaultGraphicsPreset, 0, Presets.Num() - 1)];
	bHasChoice = false;
	// Darstellungsstufen wieder aus den Projektwerten
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		if (UMilRepresentationSubsystem* Representation = World->GetSubsystem<UMilRepresentationSubsystem>())
		{
			FMilRepresentationLODParams Params = Representation->GetLODParams();
			Params.ActorDistance = Settings->RepresentationActorDistance;
			Params.MaxActors = Settings->MaxRepresentationActors;
			Params.HiddenDistance = Settings->RepresentationHiddenDistance;
			Representation->SetLODParams(Params);
		}
	}
}

void UMilGraphicsSubsystem::Apply() const
{
	// Engine: nur mit Rendering sinnvoll
	if (FApp::CanEverRender())
	{
		Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
		Levels.ShadowQuality = Current.ShadowQuality;
		Levels.TextureQuality = Current.TextureQuality;
		Levels.EffectsQuality = Current.EffectsQuality;
		Levels.FoliageQuality = Current.FoliageQuality;
		Levels.ViewDistanceQuality = Current.ViewDistanceQuality;
		Levels.PostProcessQuality = Current.PostProcessQuality;
		Levels.AntiAliasingQuality = Current.PostProcessQuality;
		Levels.ShadingQuality = Current.EffectsQuality;
		// Beleuchtung und Spiegelungen folgen dem Lumen-Schalter: ohne Lumen die einfachste Stufe der Gruppen
		Levels.GlobalIlluminationQuality = Current.bLumen ? FMath::Max(1, Current.ShadowQuality) : 0;
		Levels.ReflectionQuality = Current.bLumen ? FMath::Max(1, Current.EffectsQuality) : 0;
		Scalability::SetQualityLevels(Levels, true);
		// 1 = Lumen; 0 = keine dynamische globale Beleuchtung bzw. 2 = Spiegelungen im Bildraum
		SetCVar(TEXT("r.DynamicGlobalIlluminationMethod"), Current.bLumen ? 1 : 0);
		SetCVar(TEXT("r.ReflectionMethod"), Current.bLumen ? 1 : 2);
		SetCVar(TEXT("r.VSync"), Current.bVSync ? 1 : 0);
		SetCVar(TEXT("t.MaxFPS"), Current.FrameLimit);
	}
	// Eigene Schalter: Darstellungsstufen der Einheiten in der laufenden Welt
	if (bHasChoice)
	{
		ApplyToWorld(GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr);
	}
}

void UMilGraphicsSubsystem::ApplyToWorld(UWorld* World) const
{
	// Vegetation (GR-M5): Dichte und Ausblendabstand
	if (World)
	{
		for (TActorIterator<AMilTerrainActor> It(World); It; ++It)
		{
			if (It->Vegetation)
			{
				It->Vegetation->SetQuality(Current.FoliageQuality, Current.ViewDistanceQuality);
			}
		}
	}
	UMilRepresentationSubsystem* Representation = World ? World->GetSubsystem<UMilRepresentationSubsystem>() : nullptr;
	if (!Representation)
	{
		return;
	}
	FMilRepresentationLODParams Params = Representation->GetLODParams();
	Params.ActorDistance = Current.ActorDistance;
	Params.MaxActors = Current.MaxActors;
	Params.HiddenDistance = Current.HiddenDistance;
	Representation->SetLODParams(Params);
}

void UMilGraphicsSubsystem::Save() const
{
	if (!UsesUserFile())
	{
		return;
	}
	UMilGraphicsUserSettings* User = GetMutableDefault<UMilGraphicsUserSettings>();
	User->bHasChoice = true;
	User->Current = Current;
	User->SaveConfig();
}

// ------------------------------------------------------------------------------------------------ Konsolenbefehle

static FAutoConsoleCommandWithWorldAndArgs GMilGfxPresetCommand(
	TEXT("MilSim.Gfx.Preset"),
	TEXT("Grafikstufe des Spiels setzen: MilSim.Gfx.Preset <Index> (Stufen aus den Projekteinstellungen, 0 = erste)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UMilGraphicsSubsystem* Graphics = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UMilGraphicsSubsystem>() : nullptr;
		if (!Graphics || Args.Num() < 1 || !Graphics->ApplyPreset(FCString::Atoi(*Args[0])))
		{
			UE_LOG(LogMilSim, Warning, TEXT("Aufruf: MilSim.Gfx.Preset <0..%d> (nur im laufenden Spiel)"), Graphics ? Graphics->GetPresets().Num() - 1 : 0);
		}
	}));

static FAutoConsoleCommandWithWorld GMilGfxShowCommand(
	TEXT("MilSim.Gfx.Show"),
	TEXT("Aktuelle Grafikeinstellung des Spiels ins Log schreiben."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		const UMilGraphicsSubsystem* Graphics = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UMilGraphicsSubsystem>() : nullptr;
		if (!Graphics)
		{
			return;
		}
		const FMilGraphicsLevel& C = Graphics->GetCurrent();
		const int32 Preset = Graphics->GetPresetIndex();
		UE_LOG(LogMilSim, Log, TEXT("Grafik: %s%s; Schatten %d, Texturen %d, Effekte %d, Vegetation %d, Sichtweite %d, Nachbearbeitung %d, Lumen %s; Nahdarstellung bis %.0f m (max. %d), sichtbar bis %.0f m; Bildgrenze %d, VSync %s"),
			Preset != INDEX_NONE ? *Graphics->GetPresets()[Preset].DisplayName : TEXT("Benutzerdefiniert"),
			Graphics->HasChoice() ? TEXT("") : TEXT(" (Standard, nichts gewaehlt)"),
			C.ShadowQuality, C.TextureQuality, C.EffectsQuality, C.FoliageQuality, C.ViewDistanceQuality, C.PostProcessQuality,
			C.bLumen ? TEXT("an") : TEXT("aus"), C.ActorDistance / 100.f, C.MaxActors, C.HiddenDistance / 100.f, C.FrameLimit,
			C.bVSync ? TEXT("an") : TEXT("aus"));
	}));
