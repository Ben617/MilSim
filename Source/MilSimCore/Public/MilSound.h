#pragma once

#include "CoreMinimal.h"
#include "MilSound.generated.h"

// Block TO (Ton), TO-M1: Auswahl statt Abspielen. Die Simulation meldet Tonereignisse (Schuss, Einschlag, Explosion,
// Abschuss, Fahrzeug); der Ton waehlt je Klasse die lautesten aus (Stimmenbudget) und fasst den Rest zu einem
// Gefechtslaerm-Bett je Richtung zusammen - so klingt fernes Dauerfeuer auch wirklich. Dazu Schalllaufzeit (340 m/s) und
// Abstandsdaempfung. Reine Funktionen ohne Engine-Ton (Core-Tests); abgespielt wird in UMilSoundSubsystem.
UENUM(BlueprintType)
enum class EMilSoundClass : uint8
{
	SmallArms,		// Handwaffen, Maschinengewehre
	HeavyWeapons,	// Bordwaffen, Kanonen, Abschuss von Steilfeuer
	Impact,			// Einschlag von Geschossen (nah)
	Explosion,		// Handgranate, Granate, Mine, Sprengung, Bombe
	Vehicle,		// Motoren (TO-M4)
	Air,			// Hubschrauber, Flugzeuge, Drohnen (TO-M4)
	UI,				// Oberflaeche (nicht raeumlich, nie zusammengefasst)
	Num UMETA(Hidden)
};

// TO-M4: Art des Motorgeraeuschs (je eine Schleife im Katalog)
UENUM(BlueprintType)
enum class EMilEngineKind : uint8
{
	Wheeled,	// Radfahrzeug, Boot
	Tracked,	// Kettenfahrzeug
	Rotor,		// Hubschrauber
	Jet,		// Starrfluegler
	Drone,		// Drohne (Spieltest 2026-11-20: Summen - Hubschrauber haben seither eigenes Blattschlagen)
	Num UMETA(Hidden)
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSoundClassParams
{
	GENERATED_BODY()

	// Hoerweite: darueber still (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0", Units = "Centimeters"))
	float Range = 150000.f;

	// bis hierher volle Lautstaerke, danach faellt sie mit dem Abstand (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "1", Units = "Centimeters"))
	float FullVolumeDistance = 2000.f;

	// hoechstens so viele Einzeltoene je Takt dieser Klasse gleichzeitig
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0"))
	int32 Voices = 12;

	// Anteil, mit dem nicht gespielte Ereignisse ins Gefechtslaerm-Bett eingehen (0 = gar nicht)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0"))
	float BedWeight = 1.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSoundParams
{
	GENERATED_BODY()

	FMilSoundParams();

	// je EMilSoundClass (ohne Num)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, EditFixedSize, Category = "Sound")
	TArray<FMilSoundClassParams> Classes;

	// Schallgeschwindigkeit (cm/s); 0 = ohne Laufzeit
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0"))
	float SpeedOfSound = 34300.f;

	// Richtungen des Gefechtslaerm-Betts rund um den Hoerer
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "1", ClampMax = "16"))
	int32 BedSectors = 8;

	// Pegel des Betts klingt mit dieser Halbwertszeit ab (s), wenn keine Ereignisse mehr kommen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.05", Units = "Seconds"))
	float BedHalfLife = 1.5f;

	// Pegel, bei dem das Bett voll laut ist (Summe der Ereignisstaerken je Sekunde in einer Richtung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.01"))
	float BedFullLevel = 6.f;

	const FMilSoundClassParams& For(EMilSoundClass Class) const;
};

namespace MilSim::Sound
{
	struct FEvent
	{
		EMilSoundClass Class = EMilSoundClass::SmallArms;
		FVector Location = FVector::ZeroVector;
		float Strength = 1.f;		// Lautstaerke an der Quelle (0..~2; Gewehr 0,5, Kanone 1, Bombe 2)
		FName Key;					// Ton im Katalog (Waffenklasse, Explosionsgroesse ...)
	};

	struct FVoice
	{
		int32 Event = INDEX_NONE;	// Index in der Ereignisliste
		float Volume = 0.f;			// 0..1 nach Abstand und Staerke
	};

	// Sekunden, bis der Schall vom Ort beim Hoerer ist
	MILSIMCORE_API float TravelSeconds(float Distance, const FMilSoundParams& Params);

	// Abstandsdaempfung 0..1 (1 bis FullVolumeDistance, dann ~1/Abstand, bei Range 0)
	MILSIMCORE_API float Attenuation(float Distance, const FMilSoundClassParams& Class);

	// Richtung (Sektor 0..Sectors-1, 0 = +X, gegen den Uhrzeigersinn) vom Hoerer zum Ort
	MILSIMCORE_API int32 SectorOf(const FVector& Listener, const FVector& Location, int32 Sectors);

	// Auswahl der faelligen Ereignisse: je Klasse die lautesten (Staerke x Daempfung) bis zum Budget minus der schon
	// klingenden (ActiveVoices je Klasse, darf leer sein); der Rest geht nach Richtung ins Bett (OutBed je Sektor,
	// Summe von Lautstaerke x BedWeight). UI wird nie zusammengefasst. Unhoerbares faellt weg.
	MILSIMCORE_API void Select(TConstArrayView<FEvent> Events, const FVector& Listener, const FMilSoundParams& Params,
		TConstArrayView<int32> ActiveVoices, TArray<FVoice>& OutVoices, TArray<float>& OutBed);

	// TO-M4: Motor einer Quelle (Fahrzeug, Luftfahrzeug); Last 0..1 aus Geschwindigkeit bzw. Flugzustand
	struct FEngineSource
	{
		uint32 Id = 0;				// stabile Fahrzeug-ID (Zuordnung der Schleife ueber die Takte)
		EMilEngineKind Kind = EMilEngineKind::Wheeled;
		FVector Location = FVector::ZeroVector;
		float Load = 0.f;
		float Strength = 1.f;		// Lautstaerke an der Quelle
	};

	struct FEngineVoice
	{
		int32 Source = INDEX_NONE;	// Index in der Quellenliste
		float Volume = 0.f;
		float Pitch = 1.f;
	};

	// ferne bzw. ueberzaehlige Motoren einer Art als eine Schleife am gewichteten Schwerpunkt
	struct FEngineGroup
	{
		EMilEngineKind Kind = EMilEngineKind::Wheeled;
		FVector Location = FVector::ZeroVector;
		float Volume = 0.f;
		float Pitch = 1.f;
		int32 Count = 0;
	};

	// Klasse fuer Hoerweite und Stimmenbudget: Rotor/Jet -> Air, sonst Vehicle
	MILSIMCORE_API EMilSoundClass EngineClass(EMilEngineKind Kind);
	// Drehzahl als Tonhoehe und Lautstaerke nach Last (Leerlauf 0 .. Vollgas 1)
	MILSIMCORE_API float EnginePitch(float Load);
	MILSIMCORE_API float EngineLevel(float Load);

	// Auswahl: je Klasse (Vehicle, Air) die lautesten bis zum Budget einzeln, der hoerbare Rest je Art zu einer Gruppe
	// zusammengefasst (Lautstaerke als Wurzel der Quadratsumme, hoechstens 1). Unhoerbares faellt weg.
	MILSIMCORE_API void SelectEngines(TConstArrayView<FEngineSource> Sources, const FVector& Listener, const FMilSoundParams& Params,
		TArray<FEngineVoice>& OutVoices, TArray<FEngineGroup>& OutGroups);

	// Bett-Pegel nachfuehren: abklingen lassen und die neuen Beitraege (je Sekunde gerechnet) hinzunehmen
	MILSIMCORE_API void AdvanceBed(TArray<float>& InOutLevel, TConstArrayView<float> Added, float DeltaSeconds, const FMilSoundParams& Params);

	// Lautstaerke 0..1 eines Bett-Sektors
	MILSIMCORE_API float BedVolume(float Level, const FMilSoundParams& Params);
}
