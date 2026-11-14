#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilSound.h"
#include "MilSoundCatalog.generated.h"

class USoundBase;
class USoundAttenuation;

// Block TO: Ton je Waffenklasse (Abschuss) - Klasse fuer das Stimmenbudget und Lautstaerke an der Quelle
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilSoundWeapon
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (Categories = "MilSim.WeaponClass"))
	FGameplayTag WeaponClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	EMilSoundClass Class = EMilSoundClass::SmallArms;

	// Lautstaerke an der Quelle (Gewehr 0,5, MG 0,6, Kanone 1, Haubitze 1,5)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0"))
	float Strength = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	TSoftObjectPtr<USoundBase> Shot;

	// Tonhoehe (1 = unveraendert): denselben Platzhalterton fuer kleine bzw. grosse Kaliber
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.2", ClampMax = "4"))
	float Pitch = 1.f;
};

// TO-M4: Motorgeraeusch je Art (Schleife; Tonhoehe und Lautstaerke folgen der Last)
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilSoundEngine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	TSoftObjectPtr<USoundBase> Loop;

	// Lautstaerke an der Quelle (Radfahrzeug 0,7, Kette 1, Hubschrauber 1,2, Strahlflugzeug 1,5)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0"))
	float Strength = 1.f;
};

// Block TO: Tonkatalog (Austauschpunkt wie UMilVisualCatalog). Was fehlt, bleibt still - die Auswahl laeuft trotzdem.
// Platzhaltertoene aus Scripts/Python/create_sound_content.py (TO-M2), spaeter durch Aufnahmen ersetzbar (TO-M6).
UCLASS(BlueprintType)
class MILSIMGAME_API UMilSoundCatalog : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
	TArray<FMilSoundWeapon> Weapons;

	// fuer Waffenklassen ohne eigenen Eintrag
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
	FMilSoundWeapon DefaultWeapon;

	// Einschlag eines Geschosses in der Naehe
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impacts")
	TSoftObjectPtr<USoundBase> Impact;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosions")
	TSoftObjectPtr<USoundBase> ExplosionSmall;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosions")
	TSoftObjectPtr<USoundBase> ExplosionLarge;

	// ab diesem Wirkradius (cm) gilt eine Explosion als gross (Granate, Bombe)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosions", meta = (Units = "Centimeters"))
	float LargeExplosionRadius = 800.f;

	// Abschuss von Steilfeuer (Moerser, Geschuetz, Raketenwerfer)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
	TSoftObjectPtr<USoundBase> Launch;

	// Gefechtslaerm-Bett (Schleife), je Richtung ein Exemplar
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bed")
	TSoftObjectPtr<USoundBase> BedLoop;

	// Motoren je EMilEngineKind (Wheeled, Tracked, Rotor, Jet); fehlende Eintraege bleiben still
	UPROPERTY(EditAnywhere, BlueprintReadOnly, EditFixedSize, Category = "Engines")
	TArray<FMilSoundEngine> Engines;

	const FMilSoundEngine* FindEngine(EMilEngineKind Kind) const
	{
		return Engines.IsValidIndex(static_cast<int32>(Kind)) ? &Engines[static_cast<int32>(Kind)] : nullptr;
	}

	// Oberflaeche (TO-M3): ein leiser Klick, je Anlass in anderer Tonhoehe
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSoftObjectPtr<USoundBase> UIClick;

	// Raeumliche Wiedergabe ohne eigene Abstandsdaempfung (die rechnet MilSim::Sound)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix")
	TSoftObjectPtr<USoundAttenuation> Spatial;

	const FMilSoundWeapon& FindWeapon(const FGameplayTag& WeaponClass) const;
};
