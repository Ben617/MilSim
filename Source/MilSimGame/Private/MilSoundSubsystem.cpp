#include "MilSoundSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilSoundCatalog.h"
#include "MilAudioSubsystem.h"
#include "Engine/GameInstance.h"

const FMilSoundWeapon& UMilSoundCatalog::FindWeapon(const FGameplayTag& WeaponClass) const
{
	for (const FMilSoundWeapon& Weapon : Weapons)
	{
		if (Weapon.WeaponClass == WeaponClass)
		{
			return Weapon;
		}
	}
	return DefaultWeapon;
}

bool UMilSoundSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilSoundSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UMilCombatSubsystem* Combat = Collection.InitializeDependency<UMilCombatSubsystem>();
	ShotsHandle = Combat->OnFxShots.AddUObject(this, &UMilSoundSubsystem::HandleShots);
	ExplosionHandle = Combat->OnExplosion.AddUObject(this, &UMilSoundSubsystem::HandleExplosion);
	LaunchHandle = Combat->OnShellLaunched.AddUObject(this, &UMilSoundSubsystem::HandleShellLaunched);
	Catalog = GetDefault<UMilSimSettings>()->SoundCatalog.LoadSynchronous();
	UE_CLOG(!Catalog, LogMilSim, Log, TEXT("Ton: kein Tonkatalog (SoundCatalog) - Auswahl laeuft, es klingt nichts"));
}

void UMilSoundSubsystem::Deinitialize()
{
	if (UMilCombatSubsystem* Combat = GetWorld() ? GetWorld()->GetSubsystem<UMilCombatSubsystem>() : nullptr)
	{
		Combat->OnFxShots.Remove(ShotsHandle);
		Combat->OnExplosion.Remove(ExplosionHandle);
		Combat->OnShellLaunched.Remove(LaunchHandle);
	}
	for (UAudioComponent* Component : BedComponents)
	{
		if (Component)
		{
			Component->Stop();
			Component->DestroyComponent();
		}
	}
	BedComponents.Reset();
	Pending.Reset();
	Active.Reset();
	Super::Deinitialize();
}

TStatId UMilSoundSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMilSoundSubsystem, STATGROUP_Tickables);
}

const FMilSoundParams& UMilSoundSubsystem::GetParams() const
{
	return GetDefault<UMilSimSettings>()->Sound;
}

double UMilSoundSubsystem::Now() const
{
	// Simulationszeit: steht in der Pause, laeuft mit dem Spieltempo (Schalllaufzeit in Spielzeit)
	if (const UMilSimulationSubsystem* Simulation = GetWorld() ? GetWorld()->GetSubsystem<UMilSimulationSubsystem>() : nullptr)
	{
		const float Step = Simulation->GetClock().GetStepSeconds();
		return (static_cast<double>(Simulation->GetSimulatedSteps()) + Simulation->GetClock().GetAlpha()) * Step;
	}
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

bool UMilSoundSubsystem::GetListener(FVector& OutLocation) const
{
	if (bListenerOverride)
	{
		OutLocation = ListenerOverride;
		return true;
	}
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (PC && PC->PlayerCameraManager)
	{
		OutLocation = PC->PlayerCameraManager->GetCameraLocation();
		return true;
	}
	return false;
}

int32 UMilSoundSubsystem::NumActive(EMilSoundClass Class) const
{
	int32 Count = 0;
	for (const FActive& A : Active)
	{
		Count += A.Class == Class ? 1 : 0;
	}
	return Count;
}

void UMilSoundSubsystem::Report(const MilSim::Sound::FEvent& Event)
{
	Enqueue(Event, 1.f);
}

void UMilSoundSubsystem::PlayUI(EMilUISound Sound)
{
	const UMilAudioSubsystem* Audio = GetWorld() && GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UMilAudioSubsystem>() : nullptr;
	if (Audio && !Audio->AreUISoundsOn())
	{
		++Stats.UISuppressed;
		return;
	}
	MilSim::Sound::FEvent Event;
	Event.Class = EMilSoundClass::UI;
	Event.Strength = 1.f;
	Event.Key = TEXT("UIClick");
	// derselbe leise Klick, je Anlass in anderer Tonhoehe
	const float Pitch = Sound == EMilUISound::Select ? 1.3f : Sound == EMilUISound::Warning ? 0.6f : Sound == EMilUISound::Map ? 0.85f : 1.f;
	Enqueue(Event, Pitch);
}

void UMilSoundSubsystem::Enqueue(const MilSim::Sound::FEvent& Event, float Pitch)
{
	++Stats.Reported;
	FVector Listener;
	const float Distance = GetListener(Listener) ? static_cast<float>(FVector::Dist(Listener, Event.Location)) : 0.f;
	const FMilSoundParams& Params = GetParams();
	if (Event.Class != EMilSoundClass::UI && Distance >= Params.For(Event.Class).Range)
	{
		++Stats.Inaudible;	// ausser Hoerweite: gar nicht erst einreihen
		return;
	}
	FPending Entry;
	Entry.Event = Event;
	Entry.Pitch = Pitch;
	Entry.Due = Now() + (Event.Class == EMilSoundClass::UI ? 0.f : MilSim::Sound::TravelSeconds(Distance, Params));
	// nach Faelligkeit einsortieren (meist ans Ende)
	int32 Index = Pending.Num();
	while (Index > 0 && Pending[Index - 1].Due > Entry.Due)
	{
		--Index;
	}
	Pending.Insert(MoveTemp(Entry), Index);
}

void UMilSoundSubsystem::HandleShots(TConstArrayView<UMilCombatSubsystem::FFxShot> Shots)
{
	using EHit = UMilCombatSubsystem::EFxHit;
	for (const UMilCombatSubsystem::FFxShot& Shot : Shots)
	{
		if (Shot.bMuzzle)
		{
			const FMilSoundWeapon* Weapon = Catalog ? &Catalog->FindWeapon(Shot.WeaponClass) : nullptr;
			MilSim::Sound::FEvent Event;
			Event.Class = Weapon ? Weapon->Class : EMilSoundClass::SmallArms;
			Event.Location = Shot.From;
			Event.Strength = Weapon ? Weapon->Strength : 0.5f;
			Event.Key = Shot.WeaponClass.GetTagName();
			Enqueue(Event, Weapon ? Weapon->Pitch : 1.f);
		}
		if (Shot.bImpact && Shot.Hit != EHit::None)
		{
			MilSim::Sound::FEvent Event;
			Event.Class = EMilSoundClass::Impact;
			Event.Location = Shot.To;
			Event.Strength = 0.4f;
			Event.Key = TEXT("Impact");
			Enqueue(Event, 1.f);
		}
	}
}

void UMilSoundSubsystem::HandleExplosion(const FVector& Location, float Radius)
{
	MilSim::Sound::FEvent Event;
	Event.Class = EMilSoundClass::Explosion;
	Event.Location = Location;
	Event.Strength = FMath::Clamp(Radius / 400.f, 0.4f, 2.f);
	const float Large = Catalog ? Catalog->LargeExplosionRadius : 800.f;
	Event.Key = Radius >= Large ? FName(TEXT("ExplosionLarge")) : FName(TEXT("ExplosionSmall"));
	Enqueue(Event, 1.f);
}

void UMilSoundSubsystem::HandleShellLaunched(const FVector& Muzzle, const FVector& Aim)
{
	MilSim::Sound::FEvent Event;
	Event.Class = EMilSoundClass::HeavyWeapons;
	Event.Location = Muzzle;
	Event.Strength = 1.5f;
	Event.Key = TEXT("Launch");
	Enqueue(Event, 1.f);
}

USoundBase* UMilSoundSubsystem::SoundFor(const MilSim::Sound::FEvent& Event) const
{
	if (!Catalog)
	{
		return nullptr;
	}
	if (Event.Key == TEXT("Impact"))
	{
		return Catalog->Impact.LoadSynchronous();
	}
	if (Event.Key == TEXT("ExplosionLarge"))
	{
		return Catalog->ExplosionLarge.LoadSynchronous();
	}
	if (Event.Key == TEXT("ExplosionSmall"))
	{
		return Catalog->ExplosionSmall.LoadSynchronous();
	}
	if (Event.Key == TEXT("Launch"))
	{
		return Catalog->Launch.LoadSynchronous();
	}
	if (Event.Key == TEXT("UIClick"))
	{
		return Catalog->UIClick.LoadSynchronous();
	}
	const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(Event.Key, false);
	return Catalog->FindWeapon(Tag).Shot.LoadSynchronous();
}

void UMilSoundSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Process(DeltaTime);
}

void UMilSoundSubsystem::Process(float DeltaSeconds)
{
	// TO-M3: Spieltempo 0 (Pause) - Schleifen anhalten; die Simulationszeit steht, faellig wird nichts
	const UMilSimulationSubsystem* Simulation = GetWorld() ? GetWorld()->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
	const bool bPaused = Simulation && Simulation->GetTimeScale() <= 0.f;
	if (bPaused != bLoopsPaused)
	{
		bLoopsPaused = bPaused;
		for (UAudioComponent* Component : BedComponents)
		{
			if (Component)
			{
				Component->SetPaused(bPaused);
			}
		}
	}
	if (bPaused)
	{
		return;
	}
	const double T = Now();
	Active.RemoveAll([T](const FActive& A) { return A.Ends <= T; });
	// faellige Ereignisse
	int32 DueCount = 0;
	while (DueCount < Pending.Num() && Pending[DueCount].Due <= T)
	{
		++DueCount;
	}
	FVector Listener;
	const bool bListener = GetListener(Listener);
	const FMilSoundParams& Params = GetParams();
	TArray<float> Added;
	if (DueCount > 0 && bListener)
	{
		TArray<MilSim::Sound::FEvent> Events;
		Events.Reserve(DueCount);
		for (int32 k = 0; k < DueCount; ++k)
		{
			Events.Add(Pending[k].Event);
		}
		TArray<int32> ActiveVoices;
		ActiveVoices.Init(0, static_cast<int32>(EMilSoundClass::Num));
		for (const FActive& A : Active)
		{
			++ActiveVoices[static_cast<int32>(A.Class)];
		}
		TArray<MilSim::Sound::FVoice> Voices;
		MilSim::Sound::Select(Events, Listener, Params, ActiveVoices, Voices, Added);
		const USoundAttenuation* Spatial = Catalog ? Catalog->Spatial.LoadSynchronous() : nullptr;
		for (const MilSim::Sound::FVoice& Voice : Voices)
		{
			const FPending& Entry = Pending[Voice.Event];
			const EMilSoundClass Class = Entry.Event.Class;
			++Stats.Played[static_cast<int32>(Class)];
			USoundBase* Sound = SoundFor(Entry.Event);
			const float Duration = Sound ? FMath::Max(Sound->GetDuration(), 0.05f) / FMath::Max(Entry.Pitch, 0.2f) : 0.3f;
			Active.Add({ Class, T + FMath::Min(Duration, 4.f) });
			if (Sound)
			{
				if (Class == EMilSoundClass::UI)
				{
					UGameplayStatics::PlaySound2D(this, Sound, Voice.Volume, Entry.Pitch);
				}
				else
				{
					UGameplayStatics::PlaySoundAtLocation(this, Sound, Entry.Event.Location, Voice.Volume, Entry.Pitch, 0.f,
						const_cast<USoundAttenuation*>(Spatial));
				}
			}
		}
		const int32 Heard = Voices.Num();
		int32 BedCount = 0;
		for (int32 k = 0; k < Events.Num(); ++k)
		{
			const FMilSoundClassParams& P = Params.For(Events[k].Class);
			const float Volume = MilSim::Sound::Attenuation(static_cast<float>(FVector::Dist(Listener, Events[k].Location)), P) * Events[k].Strength;
			BedCount += Volume > 0.001f && P.BedWeight > 0.f ? 1 : 0;
		}
		Stats.Bedded += FMath::Max(0, BedCount - Heard);
		Pending.RemoveAt(0, DueCount, EAllowShrinking::No);
	}
	else if (DueCount > 0)
	{
		Pending.RemoveAt(0, DueCount, EAllowShrinking::No);	// ohne Hoerer (kein Spieler): verwerfen
	}
	MilSim::Sound::AdvanceBed(BedLevel, Added, FMath::Max(DeltaSeconds, 1e-3f), Params);
	if (bListener)
	{
		UpdateBed(Listener);
	}
}

void UMilSoundSubsystem::UpdateBed(const FVector& Listener)
{
	USoundBase* Loop = Catalog ? Catalog->BedLoop.LoadSynchronous() : nullptr;
	if (!Loop)
	{
		return;
	}
	const FMilSoundParams& Params = GetParams();
	const int32 Sectors = FMath::Max(Params.BedSectors, 1);
	// je Richtung eine Schleife, 30 m vom Hoerer in Sektorrichtung (die Wiedergabe ortet sie dort)
	for (int32 s = 0; s < Sectors; ++s)
	{
		const float Volume = MilSim::Sound::BedVolume(BedLevel.IsValidIndex(s) ? BedLevel[s] : 0.f, Params);
		if (!BedComponents.IsValidIndex(s))
		{
			BedComponents.SetNum(Sectors);
		}
		TObjectPtr<UAudioComponent>& Component = BedComponents[s];
		const float Angle = 2.f * PI * s / Sectors;
		const FVector At = Listener + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * 3000.f;
		if (!Component && Volume > 0.01f)
		{
			Component = UGameplayStatics::SpawnSoundAtLocation(this, Loop, At, FRotator::ZeroRotator, Volume, 1.f, FMath::FRand() * 2.f,
				Catalog ? Catalog->Spatial.LoadSynchronous() : nullptr, nullptr, false);
		}
		if (Component)
		{
			Component->SetWorldLocation(At);
			Component->SetVolumeMultiplier(FMath::Max(Volume, 0.001f));
		}
	}
}
