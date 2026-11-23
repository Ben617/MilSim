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
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "HAL/PlatformTime.h"
#include "HAL/IConsoleManager.h"
#include "Engine/GameInstance.h"

// Gegenprobe in Lastfaellen: Ton ganz aus (keine Meldungen, keine Auswahl)
static TAutoConsoleVariable<int32> CVarMilSoundEnabled(TEXT("MilSim.Sound.Enabled"), 1,
	TEXT("Ton an (1) oder ganz aus (0, Gegenprobe der Kosten)"));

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
	if (Catalog)
	{
		auto Keep = [this](UObject* Object) { if (Object) { Preloaded.AddUnique(Object); } };
		for (const FMilSoundWeapon& Weapon : Catalog->Weapons)
		{
			Keep(Weapon.Shot.LoadSynchronous());
		}
		Keep(Catalog->DefaultWeapon.Shot.LoadSynchronous());
		Keep(Catalog->Impact.LoadSynchronous());
		Keep(Catalog->ExplosionSmall.LoadSynchronous());
		Keep(Catalog->ExplosionLarge.LoadSynchronous());
		Keep(Catalog->Launch.LoadSynchronous());
		Keep(Catalog->BedLoop.LoadSynchronous());
		Keep(Catalog->UIClick.LoadSynchronous());
		Keep(Catalog->Spatial.LoadSynchronous());
		for (const FMilSoundEngine& Engine : Catalog->Engines)
		{
			Keep(Engine.Loop.LoadSynchronous());
		}
	}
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
	auto StopAll = [](auto& Components)
	{
		for (auto& Component : Components)
		{
			if (Component)
			{
				Component->Stop();
				Component->DestroyComponent();
			}
		}
	};
	TArray<TObjectPtr<UAudioComponent>> Engines;
	EngineComponents.GenerateValueArray(Engines);
	StopAll(Engines);
	StopAll(GroupComponents);
	EngineComponents.Reset();
	GroupComponents.Reset();
	if (Stats.ProcessCalls > 0)
	{
		UE_LOG(LogMilSim, Log, TEXT("Ton: %d gemeldet, %d ins Bett, Motoren zuletzt %d (einzeln %d, Gruppen %d mit %d), Auswahl im Mittel %.3f ms, hoechstens %.3f ms (Summen ms: Auswahl %.2f, Abspielen %.2f, Bett %.2f, Motoren %.2f; %d Aufrufe)"),
			Stats.Reported, Stats.Bedded, Stats.EngineSources, Stats.EngineVoices, Stats.EngineGroups, Stats.EngineGrouped,
			Stats.ProcessSeconds * 1000.0 / Stats.ProcessCalls, Stats.ProcessMaxSeconds * 1000.0,
			Stats.SelectSeconds * 1000.0, Stats.PlaySeconds * 1000.0, Stats.BedSeconds * 1000.0, Stats.EngineSeconds * 1000.0, Stats.ProcessCalls);
	}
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
	if (CVarMilSoundEnabled.GetValueOnGameThread() == 0)
	{
		return;
	}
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
	// Haufen nach Faelligkeit (O(log n) auch bei Tausenden wartender Ereignisse, z. B. im blockierenden Lastfall)
	Pending.HeapPush(MoveTemp(Entry), FPendingEarlier());
}

void UMilSoundSubsystem::HandleShots(TConstArrayView<UMilCombatSubsystem::FFxShot> Shots)
{
	if (CVarMilSoundEnabled.GetValueOnGameThread() == 0)
	{
		return;
	}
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
			// leicht schwankende Tonhoehe je Schuss (Spieltest 2026-11-16): Feuerstoesse klingen sonst wie eine Maschine
			Enqueue(Event, (Weapon ? Weapon->Pitch : 1.f) * FMath::FRandRange(0.95f, 1.05f));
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

void UMilSoundSubsystem::SetLoopsPaused(bool bPaused)
{
	bLoopsPaused = bPaused;
	auto Apply = [bPaused](UAudioComponent* Component)
	{
		if (Component)
		{
			Component->SetPaused(bPaused);
		}
	};
	for (UAudioComponent* Component : BedComponents)
	{
		Apply(Component);
	}
	for (UAudioComponent* Component : GroupComponents)
	{
		Apply(Component);
	}
	for (const TPair<uint32, TObjectPtr<UAudioComponent>>& Pair : EngineComponents)
	{
		Apply(Pair.Value);
	}
}

void UMilSoundSubsystem::Process(float DeltaSeconds)
{
	// TO-M7: Kosten der Tonauswahl messen (Lastfaelle)
	const double Start = FPlatformTime::Seconds();
	ProcessInner(DeltaSeconds);
	const double Spent = FPlatformTime::Seconds() - Start;
	Stats.ProcessSeconds += Spent;
	Stats.ProcessMaxSeconds = FMath::Max(Stats.ProcessMaxSeconds, Spent);
	++Stats.ProcessCalls;
}

void UMilSoundSubsystem::ProcessInner(float DeltaSeconds)
{
	// TO-M3: Spieltempo 0 (Pause) - Schleifen anhalten; die Simulationszeit steht, faellig wird nichts
	const UMilSimulationSubsystem* Simulation = GetWorld() ? GetWorld()->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
	const bool bPaused = Simulation && Simulation->GetTimeScale() <= 0.f;
	if (bPaused != bLoopsPaused)
	{
		SetLoopsPaused(bPaused);
	}
	if (bPaused)
	{
		return;
	}
	const double T = Now();
	Active.RemoveAll([T](const FActive& A) { return A.Ends <= T; });
	// faellige Ereignisse
	TArray<FPending> DueList;
	while (Pending.Num() > 0 && Pending.HeapTop().Due <= T)
	{
		FPending Entry;
		Pending.HeapPop(Entry, FPendingEarlier(), EAllowShrinking::No);
		DueList.Add(MoveTemp(Entry));
	}
	const int32 DueCount = DueList.Num();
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
			Events.Add(DueList[k].Event);
		}
		TArray<int32> ActiveVoices;
		ActiveVoices.Init(0, static_cast<int32>(EMilSoundClass::Num));
		for (const FActive& A : Active)
		{
			++ActiveVoices[static_cast<int32>(A.Class)];
		}
		TArray<MilSim::Sound::FVoice> Voices;
		const double T0 = FPlatformTime::Seconds();
		MilSim::Sound::Select(Events, Listener, Params, ActiveVoices, Voices, Added);
		const double T1 = FPlatformTime::Seconds();
		Stats.SelectSeconds += T1 - T0;
		const USoundAttenuation* Spatial = Catalog ? Catalog->Spatial.LoadSynchronous() : nullptr;
		for (const MilSim::Sound::FVoice& Voice : Voices)
		{
			const FPending& Entry = DueList[Voice.Event];
			const EMilSoundClass Class = Entry.Event.Class;
			++Stats.Played[static_cast<int32>(Class)];
			USoundBase* Sound = SoundFor(Entry.Event);
			const float Duration = Sound ? FMath::Max(Sound->GetDuration(), 0.05f) / FMath::Max(Entry.Pitch, 0.2f) : 0.3f;
			// Spieltest 2026-11-16: Schuesse haben jetzt einen langen Nachhall - fuers Budget zaehlt nur der laute Teil,
			// sonst kaemen im Feuergefecht weniger neue Schuesse durch (der Nachhall klingt trotzdem aus)
			const bool bShot = Class == EMilSoundClass::SmallArms || Class == EMilSoundClass::HeavyWeapons;
			Active.Add({ Class, T + FMath::Min(Duration, bShot ? 0.5f : 4.f) });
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
		Stats.PlaySeconds += FPlatformTime::Seconds() - T1;
		const int32 Heard = Voices.Num();
		int32 BedCount = 0;
		for (int32 k = 0; k < Events.Num(); ++k)
		{
			const FMilSoundClassParams& P = Params.For(Events[k].Class);
			const float Volume = MilSim::Sound::Attenuation(static_cast<float>(FVector::Dist(Listener, Events[k].Location)), P) * Events[k].Strength;
			BedCount += Volume > 0.001f && P.BedWeight > 0.f ? 1 : 0;
		}
		Stats.Bedded += FMath::Max(0, BedCount - Heard);
	}
	// ohne Hoerer (kein Spieler) sind die faelligen Ereignisse damit verworfen
	MilSim::Sound::AdvanceBed(BedLevel, Added, FMath::Max(DeltaSeconds, 1e-3f), Params);
	if (bListener)
	{
		const double B0 = FPlatformTime::Seconds();
		UpdateBed(Listener);
		Stats.BedSeconds += FPlatformTime::Seconds() - B0;
		EngineClock += DeltaSeconds;
		if (EngineClock >= EngineInterval)
		{
			EngineClock = 0.f;
			const double E0 = FPlatformTime::Seconds();
			UpdateEngines(Listener);
			Stats.EngineSeconds += FPlatformTime::Seconds() - E0;
		}
	}
}

void UMilSoundSubsystem::RefreshEngines()
{
	FVector Listener;
	if (GetListener(Listener))
	{
		UpdateEngines(Listener);
	}
}

void UMilSoundSubsystem::UpdateEngines(const FVector& Listener)
{
	const UMilVehicleSubsystem* Vehicles = GetWorld() ? GetWorld()->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
	if (!Vehicles)
	{
		return;
	}
	// Quellen: fahrende Fahrzeuge und fliegende Luftfahrzeuge (die Simulation kennt keinen Leerlauf - PLATZHALTER:
	// stehende Fahrzeuge schweigen)
	const FMilVehicleStore& Store = Vehicles->GetStore();
	const TConstArrayView<const UMilVehicleDefinition*> Definitions = Store.GetDefinitions();
	const TConstArrayView<FMilVehicleIdentity> Identities = Store.GetIdentities();
	const TConstArrayView<FMilVehicleTransform> Transforms = Store.GetTransforms();
	const TConstArrayView<FMilVehicleMotion> Motions = Store.GetMotions();
	const TConstArrayView<FMilVehicleState> States = Store.GetStates();
	TArray<MilSim::Sound::FEngineSource> Sources;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const UMilVehicleDefinition* Definition = Definitions[i];
		if (!Definition || States[i].bDestroyed)
		{
			continue;
		}
		const bool bAir = Definition->Category == EMilVehicleCategory::Air;
		const float Speed = FMath::Abs(Motions[i].Speed);
		if (bAir ? !Motions[i].bAirborne : Speed < 30.f)
		{
			continue;
		}
		MilSim::Sound::FEngineSource Source;
		Source.Id = Identities[i].Id.Value;
		Source.Kind = bAir ? (Definition->Drone.bIsDrone ? EMilEngineKind::Drone : Definition->Flight.bRotaryWing ? EMilEngineKind::Rotor : EMilEngineKind::Jet)
			: Definition->Movement.bTracked ? EMilEngineKind::Tracked : EMilEngineKind::Wheeled;
		Source.Location = Transforms[i].Location;
		const float Load = Speed / FMath::Max(Definition->Movement.MaxSpeed, 1.f);
		Source.Load = bAir ? FMath::Max(Load, 0.6f) : Load;	// in der Luft laeuft der Antrieb nie im Leerlauf
		const FMilSoundEngine* Engine = Catalog ? Catalog->FindEngine(Source.Kind) : nullptr;
		Source.Strength = Engine ? Engine->Strength : 1.f;
		Sources.Add(Source);
	}
	TArray<MilSim::Sound::FEngineVoice> Voices;
	TArray<MilSim::Sound::FEngineGroup> Groups;
	MilSim::Sound::SelectEngines(Sources, Listener, GetParams(), Voices, Groups);
	Stats.EngineSources = Sources.Num();
	Stats.EngineVoices = Voices.Num();
	Stats.EngineGroups = Groups.Num();
	Stats.EngineGrouped = 0;
	for (const MilSim::Sound::FEngineGroup& Group : Groups)
	{
		Stats.EngineGrouped += Group.Count;
	}
	if (!Catalog)
	{
		return;
	}
	USoundAttenuation* Spatial = const_cast<USoundAttenuation*>(Catalog->Spatial.LoadSynchronous());
	auto Loop = [this](EMilEngineKind Kind) -> USoundBase*
	{
		const FMilSoundEngine* Engine = Catalog->FindEngine(Kind);
		return Engine ? Engine->Loop.LoadSynchronous() : nullptr;
	};
	// Einzelstimmen: Schleife je Fahrzeug-ID behalten, bis es nicht mehr gewaehlt ist
	TSet<uint32> Keep;
	for (const MilSim::Sound::FEngineVoice& Voice : Voices)
	{
		const MilSim::Sound::FEngineSource& Source = Sources[Voice.Source];
		Keep.Add(Source.Id);
		TObjectPtr<UAudioComponent>& Component = EngineComponents.FindOrAdd(Source.Id);
		if (!Component)
		{
			if (USoundBase* Sound = Loop(Source.Kind))
			{
				Component = UGameplayStatics::SpawnSoundAtLocation(this, Sound, Source.Location, FRotator::ZeroRotator, Voice.Volume,
					Voice.Pitch, FMath::FRand() * 2.f, Spatial, nullptr, false);
			}
		}
		if (Component)
		{
			Component->SetWorldLocation(Source.Location);
			Component->SetVolumeMultiplier(FMath::Max(Voice.Volume, 0.001f));
			Component->SetPitchMultiplier(Voice.Pitch);
		}
	}
	for (auto It = EngineComponents.CreateIterator(); It; ++It)
	{
		if (!Keep.Contains(It.Key()))
		{
			if (It.Value())
			{
				It.Value()->Stop();
				It.Value()->DestroyComponent();
			}
			It.RemoveCurrent();
		}
	}
	// Gruppen: eine Schleife je Art, stumm wenn leer
	GroupComponents.SetNum(static_cast<int32>(EMilEngineKind::Num));
	for (int32 K = 0; K < GroupComponents.Num(); ++K)
	{
		const MilSim::Sound::FEngineGroup* Group = Groups.FindByPredicate([K](const MilSim::Sound::FEngineGroup& G) { return static_cast<int32>(G.Kind) == K; });
		TObjectPtr<UAudioComponent>& Component = GroupComponents[K];
		if (!Component && Group)
		{
			if (USoundBase* Sound = Loop(static_cast<EMilEngineKind>(K)))
			{
				Component = UGameplayStatics::SpawnSoundAtLocation(this, Sound, Group->Location, FRotator::ZeroRotator, Group->Volume,
					Group->Pitch, FMath::FRand() * 2.f, Spatial, nullptr, false);
			}
		}
		if (Component)
		{
			if (Group)
			{
				Component->SetWorldLocation(Group->Location);
				Component->SetPitchMultiplier(Group->Pitch);
			}
			Component->SetVolumeMultiplier(Group ? FMath::Max(Group->Volume, 0.001f) : 0.001f);
		}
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
