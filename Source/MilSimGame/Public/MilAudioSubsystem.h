#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MilAudioSubsystem.generated.h"

class USoundClass;
class USoundMix;

// Block TO, TO-M3: Lautstaerken der Mischung (Benutzereinstellung, wie die Grafik in GameUserSettings gespeichert)
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilAudioLevels
{
	GENERATED_BODY()

	UPROPERTY(Config, EditAnywhere, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1"))
	float Master = 0.8f;

	// Schuesse, Einschlaege, Explosionen, Gefechtslaerm
	UPROPERTY(Config, EditAnywhere, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1"))
	float Combat = 0.8f;

	// Motoren, Luftfahrzeuge
	UPROPERTY(Config, EditAnywhere, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1"))
	float Vehicles = 0.7f;

	// Oberflaeche: leise voreingestellt (Entscheidung des Benutzers 2026-11-05: "leise und dezent und ausstellbar")
	UPROPERTY(Config, EditAnywhere, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1"))
	float UI = 0.3f;

	// Oberflaechengeraeusche ganz aus (beruehrt den Gefechtston nicht)
	UPROPERTY(Config, EditAnywhere, Category = "Audio")
	bool bUISounds = true;
};

UCLASS(Config = GameUserSettings)
class MILSIMGAME_API UMilAudioUserSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config)
	FMilAudioLevels Levels;
};

// Mischung: Tonklassen SC_MilCombat, SC_MilVehicles, SC_MilUI (Gesamt als Faktor auf jede), gesteuert ueber den Sound-Mix
// SM_MilVolumes (create_sound_content.py). Haelt die Benutzereinstellung und wendet sie auf jede Spielwelt an.
UCLASS()
class MILSIMGAME_API UMilAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const FMilAudioLevels& GetLevels() const { return Levels; }
	void SetLevels(const FMilAudioLevels& InLevels);
	bool AreUISoundsOn() const { return Levels.bUISounds && Levels.UI > 0.f; }
	// Lautstaerken auf die Welt anwenden (Sound-Mix); bei jeder neuen Spielwelt und nach jeder Aenderung
	void ApplyToWorld(UObject* WorldContext) const;

private:
	bool UsesUserFile() const;
	FMilAudioLevels Levels;
};
