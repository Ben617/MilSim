#pragma once

#include "CoreMinimal.h"
#include "MilAnim.generated.h"

// Kapitel AN (AN-M1): Animationszustand je Soldat als reine Funktion des Simulationszustands - nur Darstellung, kein
// Spielwert haengt daran. Grundzustand (Haltung x Gangart bzw. Anschlag, verwundet, gefallen), Einmalbewegungen aus
// Zustandswechseln (Schuss = Patrone weniger, Nachladen, Wurf, Treffer = Gesundheit weniger, Tod, Haltungswechsel) und
// die Schrittphase aus der zurueckgelegten STRECKE (nicht aus der Zeit) - so rutschen die Fuesse nicht, wenn sich die
// Geschwindigkeit aendert. Der Versatz je Soldat kommt reproduzierbar aus der ID (keine Gruppe im Gleichschritt).
UENUM(BlueprintType)
enum class EMilAnimState : uint8
{
	Stand,
	Walk,
	Run,
	Kneel,
	KneelWalk,
	Prone,
	Crawl,
	AimStand,
	AimKneel,
	AimProne,
	Melee,		// Nahkampf am Gegner (Stoss mit der Waffe)
	Dig,		// arbeitet an einem Bauwerk (Schanzen)
	Treat,		// Erste Hilfe am Verwundeten (kniend)
	Mount,		// steigt in ein Fahrzeug
	Down,		// kampfunfaehig (liegt, lebt)
	Dead,
	Num UMETA(Hidden)
};

// Einmalbewegungen; die Reihenfolge ist zugleich der Vorrang (spaetere verdraengen fruehere)
UENUM(BlueprintType)
enum class EMilAnimAction : uint8
{
	None,
	Fire,
	Reload,
	Throw,
	Hit,
	Dismount,	// abgesessen: Absprung vom Fahrzeug (ganzer Koerper)
	Transition,	// Haltungswechsel (ganzer Koerper)
	Die,		// ganzer Koerper, endet in der Lage "gefallen" bzw. "kampfunfaehig"
	Num UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EMilAnimPose : uint8
{
	Stand,
	Kneel,
	Prone,
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilAnimParams
{
	GENERATED_BODY()

	// ab dieser Geschwindigkeit bewegt sich die Figur (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float MoveSpeed = 25.f;

	// ab dieser Geschwindigkeit laeuft sie (stehend)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float RunSpeed = 300.f;

	// Strecke je Schleife (muss zu den Bewegungen passen: Scripts/Blender/build_soldier_rig.py, CYCLE)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "1", Units = "Centimeters"))
	float WalkCycle = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "1", Units = "Centimeters"))
	float RunCycle = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "1", Units = "Centimeters"))
	float KneelWalkCycle = 80.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "1", Units = "Centimeters"))
	float CrawlCycle = 60.f;

	// Dauer der Einmalbewegungen (s); Nachladen haelt, solange die Simulation nachlaedt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "0.05", Units = "Seconds"))
	float FireSeconds = 0.27f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "0.05", Units = "Seconds"))
	float ThrowSeconds = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "0.05", Units = "Seconds"))
	float HitSeconds = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "0.05", Units = "Seconds"))
	float DieSeconds = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "0.05", Units = "Seconds"))
	float TransitionSeconds = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "0.05", Units = "Seconds"))
	float DismountSeconds = 0.8f;

	// Ueberblendung zwischen Zustaenden (s)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim", meta = (ClampMin = "0", Units = "Seconds"))
	float BlendSeconds = 0.2f;
};

namespace MilSim::Anim
{
	// Was die Darstellung je Soldat aus der Simulation abliest
	struct FSample
	{
		EMilAnimPose Pose = EMilAnimPose::Stand;
		EMilAnimPose TargetPose = EMilAnimPose::Stand;	// waehrend eines Haltungswechsels
		float Speed = 0.f;			// cm/s
		bool bAiming = false;		// Ziel oder Feuerauftrag
		bool bReloading = false;
		int32 Rounds = 0;			// Patronen im Magazin (weniger = Schuss)
		float Health = 100.f;		// weniger = Treffer
		bool bThrow = false;		// Wurf in diesem Schritt (Ereignis)
		bool bDismounted = false;	// eben aus einem Fahrzeug gekommen (Ereignis)
		bool bMelee = false;		// im Nahkampf-Ansturm
		bool bDigging = false;		// arbeitet an einem Bauwerk
		bool bTreating = false;		// leistet Erste Hilfe
		bool bBoarding = false;		// wartet am Einstieg auf das Einsteigen
		bool bDown = false;			// kampfunfaehig
		bool bDead = false;
	};

	// Laufender Zustand je Soldat (in der Darstellung gehalten)
	struct FTrack
	{
		EMilAnimState State = EMilAnimState::Stand;
		EMilAnimAction Action = EMilAnimAction::None;
		EMilAnimPose ActionPose = EMilAnimPose::Stand;	// Haltung, in der die Einmalbewegung spielt
		EMilAnimPose FromPose = EMilAnimPose::Stand;		// Haltungswechsel: von
		float ActionTime = 0.f;		// seit Beginn der Einmalbewegung (s)
		float ActionLength = 0.f;
		float Phase = 0.f;			// Schleifenphase 0..1
		float StateTime = 0.f;		// seit Eintritt in den Zustand (s; fuer Schleifen ohne Strecke)
		int32 LastRounds = -1;
		float LastHealth = -1.f;
		uint8 DeathVariant = 0;		// Fallrichtung (0 vorn, 1 hinten, 2 seitlich)
		bool bAimLayer = false;		// Anschlag im Oberkoerper (z. B. im Gehen)
		bool bInitialized = false;
	};

	MILSIMCORE_API EMilAnimState Classify(const FSample& Sample, const FMilAnimParams& Params);
	MILSIMCORE_API EMilAnimPose PoseOf(EMilAnimState State);
	MILSIMCORE_API bool IsLoop(EMilAnimState State);
	// Strecke je Schleife (cm), 0 = Schleife nach Zeit (Stehen, Anschlag ...)
	MILSIMCORE_API float CycleLength(EMilAnimState State, const FMilAnimParams& Params);
	// reproduzierbarer Phasenversatz 0..1 je Soldat
	MILSIMCORE_API float PhaseOffset(uint32 Id);
	// Einzelbild 0..Frames-1 einer Phase
	MILSIMCORE_API int32 FrameOf(float Phase, int32 Frames);
	// Ganzkoerper-Bewegung (sonst Oberkoerper ueber dem Grundzustand)
	MILSIMCORE_API bool IsFullBody(EMilAnimAction Action);

	// Einen Darstellungsschritt fortschreiben: Zustand, Phase aus der Strecke (Distance in cm), Einmalbewegungen aus
	// Zustandswechseln. Beim ersten Aufruf (nicht initialisiert) werden keine Ereignisse erkannt - ein Soldat, der
	// schon gefallen ins Bild kommt, liegt einfach da.
	MILSIMCORE_API void Update(FTrack& Track, const FSample& Sample, float DeltaSeconds, float Distance, uint32 Id,
		const FMilAnimParams& Params);
}
