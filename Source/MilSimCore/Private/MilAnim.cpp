#include "MilAnim.h"

namespace MilSim::Anim
{
	EMilAnimState Classify(const FSample& Sample, const FMilAnimParams& Params)
	{
		if (Sample.bDead)
		{
			return EMilAnimState::Dead;
		}
		if (Sample.bDown)
		{
			return EMilAnimState::Down;
		}
		const bool bMoving = Sample.Speed >= Params.MoveSpeed;
		// Taetigkeiten am Ort (im Lauf gilt die Gangart): Nahkampf vor Erster Hilfe vor Schanzen vor Einsteigen
		if (!bMoving)
		{
			if (Sample.bMelee) { return EMilAnimState::Melee; }
			if (Sample.bTreating) { return EMilAnimState::Treat; }
			if (Sample.bDigging) { return EMilAnimState::Dig; }
			if (Sample.bBoarding) { return EMilAnimState::Mount; }
		}
		switch (Sample.Pose)
		{
		case EMilAnimPose::Prone:
			return bMoving ? EMilAnimState::Crawl : Sample.bAiming ? EMilAnimState::AimProne : EMilAnimState::Prone;
		case EMilAnimPose::Kneel:
			return bMoving ? EMilAnimState::KneelWalk : Sample.bAiming ? EMilAnimState::AimKneel : EMilAnimState::Kneel;
		default:
			if (bMoving)
			{
				return Sample.Speed >= Params.RunSpeed ? EMilAnimState::Run : EMilAnimState::Walk;
			}
			return Sample.bAiming ? EMilAnimState::AimStand : EMilAnimState::Stand;
		}
	}

	EMilAnimPose PoseOf(EMilAnimState State)
	{
		switch (State)
		{
		case EMilAnimState::Kneel:
		case EMilAnimState::KneelWalk:
		case EMilAnimState::AimKneel:
		case EMilAnimState::Treat:
			return EMilAnimPose::Kneel;
		case EMilAnimState::Prone:
		case EMilAnimState::Crawl:
		case EMilAnimState::AimProne:
		case EMilAnimState::Down:
		case EMilAnimState::Dead:
			return EMilAnimPose::Prone;
		default:
			return EMilAnimPose::Stand;
		}
	}

	bool IsLoop(EMilAnimState State)
	{
		return State != EMilAnimState::Dead;
	}

	float CycleLength(EMilAnimState State, const FMilAnimParams& Params)
	{
		switch (State)
		{
		case EMilAnimState::Walk: return Params.WalkCycle;
		case EMilAnimState::Run: return Params.RunCycle;
		case EMilAnimState::KneelWalk: return Params.KneelWalkCycle;
		case EMilAnimState::Crawl: return Params.CrawlCycle;
		default: return 0.f;
		}
	}

	float PhaseOffset(uint32 Id)
	{
		// Knuth-Hash, gleichverteilt genug fuer einen Versatz
		const uint32 H = Id * 2654435761u;
		return static_cast<float>(H >> 8) / static_cast<float>(1u << 24);
	}

	int32 FrameOf(float Phase, int32 Frames)
	{
		if (Frames <= 0)
		{
			return 0;
		}
		const float P = Phase - FMath::FloorToFloat(Phase);
		return FMath::Clamp(FMath::FloorToInt32(P * Frames), 0, Frames - 1);
	}

	bool IsFullBody(EMilAnimAction Action)
	{
		return Action == EMilAnimAction::Die || Action == EMilAnimAction::Transition || Action == EMilAnimAction::Dismount;
	}

	namespace
	{
		void Start(FTrack& Track, EMilAnimAction Action, EMilAnimPose Pose, float Length)
		{
			// Vorrang: eine laufende Einmalbewegung wird nur von einer gleich- oder hoeherrangigen verdraengt
			if (Track.Action != EMilAnimAction::None && static_cast<uint8>(Action) < static_cast<uint8>(Track.Action))
			{
				return;
			}
			Track.Action = Action;
			Track.ActionPose = Pose;
			Track.ActionTime = 0.f;
			Track.ActionLength = Length;
		}
	}

	void Update(FTrack& Track, const FSample& Sample, float DeltaSeconds, float Distance, uint32 Id, const FMilAnimParams& Params)
	{
		const EMilAnimState State = Classify(Sample, Params);
		if (!Track.bInitialized)
		{
			Track = FTrack();
			Track.bInitialized = true;
			Track.State = State;
			Track.Phase = PhaseOffset(Id);
			Track.LastRounds = Sample.Rounds;
			Track.LastHealth = Sample.Health;
			Track.DeathVariant = static_cast<uint8>((Id / 7u) % 3u);
			Track.FromPose = Sample.Pose;
			Track.bAimLayer = Sample.bAiming;
			// Absitzen ist der eine Fall, in dem der erste Aufruf selbst das Ereignis ist (vorher im Fahrzeug verdeckt)
			if (Sample.bDismounted && !Sample.bDown && !Sample.bDead)
			{
				Start(Track, EMilAnimAction::Dismount, EMilAnimPose::Stand, Params.DismountSeconds);
			}
			return;
		}

		// Einmalbewegung fortschreiben bzw. beenden (Nachladen haelt, solange nachgeladen wird; Tod bleibt am Ende stehen)
		if (Track.Action != EMilAnimAction::None)
		{
			Track.ActionTime += DeltaSeconds;
			const bool bHold = (Track.Action == EMilAnimAction::Reload && Sample.bReloading) || (Track.Action == EMilAnimAction::Die && Sample.bDead);
			if (!bHold && Track.ActionTime >= Track.ActionLength)
			{
				Track.Action = EMilAnimAction::None;
			}
		}

		const bool bWasDown = Track.State == EMilAnimState::Down || Track.State == EMilAnimState::Dead;
		const bool bIsDown = State == EMilAnimState::Down || State == EMilAnimState::Dead;
		if (bIsDown && !bWasDown)
		{
			// kampfunfaehig faellt nach hinten (passt zur Lage "verwundet"), gefallen in eine der drei Richtungen
			const EMilAnimPose From = PoseOf(Track.State);
			Track.Action = EMilAnimAction::None;
			Start(Track, EMilAnimAction::Die, From, Params.DieSeconds);
			if (From != EMilAnimPose::Stand)
			{
				Track.DeathVariant = 0;
			}
			else if (State == EMilAnimState::Down)
			{
				Track.DeathVariant = 1;
			}
		}
		else if (!bIsDown)
		{
			if (bWasDown && Track.Action == EMilAnimAction::Die)
			{
				Track.Action = EMilAnimAction::None;	// wieder auf (z. B. Laden eines Spielstands)
			}
			const EMilAnimPose Pose = Sample.Pose;
			// Haltungswechsel: die Simulation meldet das Ziel waehrend des Wechsels
			if (Sample.TargetPose != Sample.Pose && Track.Action != EMilAnimAction::Transition)
			{
				Track.FromPose = Sample.Pose;
				Start(Track, EMilAnimAction::Transition, Sample.TargetPose, Params.TransitionSeconds);
			}
			if (Sample.Health < Track.LastHealth - 0.01f)
			{
				Start(Track, EMilAnimAction::Hit, Pose, Params.HitSeconds);
			}
			if (Sample.bDismounted)
			{
				Start(Track, EMilAnimAction::Dismount, EMilAnimPose::Stand, Params.DismountSeconds);
			}
			if (Sample.bThrow)
			{
				Start(Track, EMilAnimAction::Throw, Pose, Params.ThrowSeconds);
			}
			if (Sample.bReloading && Track.Action != EMilAnimAction::Reload)
			{
				Start(Track, EMilAnimAction::Reload, Pose, 0.1f);
			}
			else if (Sample.Rounds < Track.LastRounds && !Sample.bReloading)
			{
				Start(Track, EMilAnimAction::Fire, Pose, Params.FireSeconds);
			}
		}

		// Schrittphase aus der Strecke; ohne Strecke laeuft die Schleife nach Zeit (das Spiel rechnet die Zeit um)
		if (State != Track.State)
		{
			Track.StateTime = 0.f;
		}
		Track.StateTime += DeltaSeconds;
		const float Cycle = CycleLength(State, Params);
		if (Cycle > 0.f)
		{
			Track.Phase = FMath::Fractional(Track.Phase + FMath::Max(Distance, 0.f) / Cycle);
		}
		Track.State = State;
		Track.bAimLayer = Sample.bAiming;
		Track.LastRounds = Sample.Rounds;
		Track.LastHealth = Sample.Health;
	}
}
