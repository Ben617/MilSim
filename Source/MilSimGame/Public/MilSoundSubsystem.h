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
	};
	const FStats& GetStats() const { return Stats; }
	void ResetStats() { Stats = FStats(); }
	int32 NumPending() const { return Pending.Num(); }
	int32 NumActive(EMilSoundClass Class) const;
	TConstArrayView<float> GetBedLevels() const { return BedLevel; }
	const FMilSoundParams& GetParams() const;

private:
	struct FPending
	{
		MilSim::Sound::FEvent Event;
		double Due = 0.0;
		FGameplayTag WeaponClass;
		float Pitch = 1.f;
	};
	TArray<FPending> Pending;	// nach Faelligkeit sortiert
	struct FActive
	{
		EMilSoundClass Class = EMilSoundClass::SmallArms;
		double Ends = 0.0;
	};
	TArray<FActive> Active;
	TArray<float> BedLevel;
	UPROPERTY(Transient) TArray<TObjectPtr<UAudioComponent>> BedComponents;
	UPROPERTY(Transient) TObjectPtr<const UMilSoundCatalog> Catalog;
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
	double Now() const;
};
