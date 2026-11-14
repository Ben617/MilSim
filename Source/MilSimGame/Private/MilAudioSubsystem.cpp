#include "MilAudioSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

namespace
{
	const TCHAR* MixPath = TEXT("/Game/MilSim/Audio/SM_MilVolumes.SM_MilVolumes");
	const TCHAR* CombatPath = TEXT("/Game/MilSim/Audio/SC_MilCombat.SC_MilCombat");
	const TCHAR* VehiclesPath = TEXT("/Game/MilSim/Audio/SC_MilVehicles.SC_MilVehicles");
	const TCHAR* UIPath = TEXT("/Game/MilSim/Audio/SC_MilUI.SC_MilUI");
}

bool UMilAudioSubsystem::UsesUserFile() const
{
	return !FApp::IsUnattended() && !GIsAutomationTesting;
}

void UMilAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UsesUserFile())
	{
		Levels = GetDefault<UMilAudioUserSettings>()->Levels;
	}
	// jede neue Spielwelt bekommt die Mischung
	FWorldDelegates::OnPostWorldInitialization.AddWeakLambda(this, [this](UWorld* World, const UWorld::InitializationValues)
	{
		if (World && World->IsGameWorld() && World->GetGameInstance() == GetGameInstance())
		{
			ApplyToWorld(World);
		}
	});
}

void UMilAudioSubsystem::SetLevels(const FMilAudioLevels& InLevels)
{
	Levels = InLevels;
	if (UsesUserFile())
	{
		UMilAudioUserSettings* User = GetMutableDefault<UMilAudioUserSettings>();
		User->Levels = Levels;
		User->SaveConfig();
	}
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		ApplyToWorld(World);
	}
}

void UMilAudioSubsystem::ApplyToWorld(UObject* WorldContext) const
{
	USoundMix* Mix = LoadObject<USoundMix>(nullptr, MixPath);
	if (!Mix || !WorldContext)
	{
		return;
	}
	auto Set = [&](const TCHAR* Path, float Volume)
	{
		if (USoundClass* Class = LoadObject<USoundClass>(nullptr, Path))
		{
			UGameplayStatics::SetSoundMixClassOverride(WorldContext, Mix, Class, Volume, 1.f, 0.f, true);
		}
	};
	// Gesamt wirkt als Faktor auf jeden Kanal (keine Klassenhierarchie noetig)
	Set(CombatPath, Levels.Master * Levels.Combat);
	Set(VehiclesPath, Levels.Master * Levels.Vehicles);
	Set(UIPath, Levels.bUISounds ? Levels.Master * Levels.UI : 0.f);
	UGameplayStatics::PushSoundMixModifier(WorldContext, Mix);
}
