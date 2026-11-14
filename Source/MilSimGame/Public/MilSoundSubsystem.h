#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilSound.h"
#include "MilSoundSubsystem.generated.h"

class UAudioComponent;
class UMilSoundCatalog;
class USoundBase;

// TO-M3: Anlaesse fuer Oberflaechengeraeusche (leise, abschaltbar, nie zusammengefasst)
UENUM()
enum class EMilUISound : uint8
{
	Click,		// Befehl gegeben bzw. Rueckmeldung
	Select,		// Auswahl geaendert
	Warning,	// Befehl nicht ausfuehrbar
	Map,		// Lagekarte auf/zu
};

// Block TO (Ton), TO-M1: Die Simulation meldet, der Ton waehlt aus. Ereignisse kommen aus dem Kampfsystem (Schuesse,
// Einschlaege, Explosionen, Abschuesse - dieselben wie fuer die Effekte), werden nach der Schalllaufzeit faellig, je
// Klasse auf das Stimmenbudget beschnitten (MilSim::Sound::Select) und gespielt; der Rest geht ins Gefechtslaerm-Bett
// (je Richtung eine Schleife um den Hoerer). Kein Spielwert haengt am Ton. Ohne Tongeraet (Tests, -NullRHI) laeuft
// die Auswahl trotzdem und zaehlt mit.
UCLASS()
class MILSIMGAME_API UMilSoundSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// Ereignis melden (Ort, Klasse, Staerke, Katalogschluessel); faellig nach der Schalllaufzeit zum Hoerer
	void Report(const MilSim::Sound::FEvent& Event);
	// TO-M3: Oberflaechengeraeusch (entfaellt, wenn der Spieler sie ausgeschaltet hat)
	void PlayUI(EMilUISound Sound);
	// Hoererort fest vorgeben (Tests); ohne Vorgabe die Kamera des Spielers
	void SetListenerOverride(const FVector& Location) { ListenerOverride = Location; bListenerOverride = true; }
	void ClearListenerOverride() { bListenerOverride = false; }
	bool GetListener(FVector& OutLocation) const;

	// Ablauf je Takt (sonst im Tick): faellige Ereignisse auswaehlen, spielen, Bett nachfuehren
	void Process(float DeltaSeconds);

	struct FStats
	{
		int32 Reported = 0;
		int32 Played[static_cast<int32>(EMilSoundClass::Num)] = {};
		int32 Bedded = 0;		// ins Bett gegangene Ereignisse
		int32 Inaudible = 0;	// zu leise bzw. ausser Hoerweite
		int32 UISuppressed = 0;	// Oberflaechengeraeusche, die wegen "aus" entfielen
		// TO-M4: Motoren bei der letzten Auswahl
		int32 EngineSources = 0;	// laufende Motoren in der Welt
		int32 EngineVoices = 0;		// einzeln gespielt
		int32 EngineGroups = 0;		// Gruppenschleifen
		int32 EngineGrouped = 0;	// Motoren in Gruppen
		// TO-M7: Kosten der Tonauswahl im Spiel-Thread
		double ProcessSeconds = 0.0;
		int32 ProcessCalls = 0;
		double ProcessMaxSeconds = 0.0;
		double SelectSeconds = 0.0, PlaySeconds = 0.0, BedSeconds = 0.0, EngineSeconds = 0.0;
	};
	const FStats& GetStats() const { return Stats; }
	void ResetStats() { Stats = FStats(); }
	int32 NumPending() const { return Pending.Num(); }
	int32 NumActive(EMilSoundClass Class) const;
	TConstArrayView<float> GetBedLevels() const { return BedLevel; }
	// TO-M4: Motorauswahl sofort (sonst alle 0,25 s im Ablauf)
	void RefreshEngines();
	const FMilSoundParams& GetParams() const;

private:
	struct FPending
	{
		MilSim::Sound::FEvent Event;
		double Due = 0.0;
		FGameplayTag WeaponClass;
		float Pitch = 1.f;
	};
	struct FPendingEarlier
	{
		bool operator()(const FPending& A, const FPending& B) const { return A.Due < B.Due; }
	};
	TArray<FPending> Pending;	// Haufen nach Faelligkeit (oben das frueheste)
	struct FActive
	{
		EMilSoundClass Class = EMilSoundClass::SmallArms;
		double Ends = 0.0;
	};
	TArray<FActive> Active;
	TArray<float> BedLevel;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> BedComponents;
	UPROPERTY(Transient) TObjectPtr<const UMilSoundCatalog> Catalog;
	// alle Toene des Katalogs beim Start geladen und festgehalten (keine Ladespitze im Gefecht, kein Verwerfen durch GC)
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Preloaded;
	FStats Stats;
	FVector ListenerOverride = FVector::ZeroVector;
	bool bListenerOverride = false;
	bool bLoopsPaused = false;
	FDelegateHandle ShotsHandle, ExplosionHandle, LaunchHandle;

	void HandleShots(TConstArrayView<UMilCombatSubsystem::FFxShot> Shots);
	void HandleExplosion(const FVector& Location, float Radius);
	void HandleShellLaunched(const FVector& Muzzle, const FVector& Aim);
	void Enqueue(const MilSim::Sound::FEvent& Event, float Pitch);
	USoundBase* SoundFor(const MilSim::Sound::FEvent& Event) const;
	void UpdateBed(const FVector& Listener);
	// TO-M4: Motoren auswaehlen und die Schleifen nachfuehren (alle EngineInterval s)
	void UpdateEngines(const FVector& Listener);
	void SetLoopsPaused(bool bPaused);
	void ProcessInner(float DeltaSeconds);
	static constexpr float EngineInterval = 0.25f;
	float EngineClock = 0.f;
	UPROPERTY(Transient) TMap<uint32, TObjectPtr<UAudioComponent>> EngineComponents;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> GroupComponents;
	double Now() const;
};
