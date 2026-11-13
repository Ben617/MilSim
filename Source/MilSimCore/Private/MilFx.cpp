#include "MilFx.h"

const FMilFxEffect* UMilFxCatalog::FindEffect(FName Key) const
{
	if (Key.IsNone())
	{
		return nullptr;
	}
	return Effects.FindByPredicate([Key](const FMilFxEffect& E) { return E.Key == Key; });
}

const FMilFxWeapon& UMilFxCatalog::FindWeapon(const FGameplayTag& WeaponClass) const
{
	const FMilFxWeapon* Found = WeaponClass.IsValid()
		? Weapons.FindByPredicate([&WeaponClass](const FMilFxWeapon& W) { return W.WeaponClass == WeaponClass; }) : nullptr;
	return Found ? *Found : DefaultWeapon;
}

FName UMilFxCatalog::FindImpact(const FGameplayTag& Surface) const
{
	const FMilFxSurface* Found = Surface.IsValid()
		? Surfaces.FindByPredicate([&Surface](const FMilFxSurface& S) { return S.Surface == Surface; }) : nullptr;
	return Found ? Found->Impact : DefaultImpact;
}

namespace MilSim::Fx
{
	FLook Evaluate(const FParticle& P)
	{
		FLook Look;
		if (P.Age < 0.f || P.Age >= P.Life)
		{
			return Look;
		}
		const float T = FMath::Clamp(P.Age / FMath::Max(P.Life, 1e-3f), 0.f, 1.f);
		Look.Size = FMath::Lerp(P.SizeStart, P.SizeEnd, T);
		Look.Color = FMath::Lerp(P.ColorStart, P.ColorEnd, T);
		if (P.FadeIn > 0.f && T < P.FadeIn)
		{
			Look.Color.A *= T / P.FadeIn;
		}
		Look.Length = P.Shape == EMilFxShape::Streak ? FMath::Max(Look.Size, static_cast<float>(P.Velocity.Size()) * P.Stretch) : Look.Size;
		Look.bVisible = Look.Size > 0.01f && Look.Color.A > 0.002f;
		return Look;
	}

	bool FPool::Add(const FParticle& Particle)
	{
		int32& Count = Counts[static_cast<int32>(Particle.Layer)];
		if (Count >= MaxPerLayer)
		{
			++Dropped;
			return false;
		}
		++Count;
		Particles.Add(Particle);
		return true;
	}

	int32 FPool::Spawn(const FMilFxEffect& Effect, const FVector& At, const FVector& Direction, float Scale, FRandomStream& Random,
		const FVector& InheritVelocity, float Opacity)
	{
		const FVector Axis = Direction.IsNearlyZero() ? FVector::UpVector : Direction.GetSafeNormal();
		const float SafeScale = FMath::Max(Scale, 0.01f);
		int32 Spawned = 0;
		for (const FMilFxEmitter& E : Effect.Emitters)
		{
			int32 Count = Random.RandRange(FMath::Min(E.CountMin, E.CountMax), FMath::Max(E.CountMin, E.CountMax));
			if (E.bCountScales)
			{
				Count = FMath::Max(1, FMath::RoundToInt(Count * FMath::Sqrt(SafeScale)));
			}
			for (int32 k = 0; k < Count; ++k)
			{
				FParticle P;
				P.Layer = E.Layer;
				P.Shape = E.Shape;
				P.Life = FMath::Max(Random.FRandRange(E.LifeMin, FMath::Max(E.LifeMin, E.LifeMax)), 0.01f);
				P.Age = -E.Delay;
				const FVector Offset = E.SpawnRadius > 0.f ? Random.GetUnitVector() * Random.FRandRange(0.f, E.SpawnRadius * SafeScale) : FVector::ZeroVector;
				P.Position = At + Offset + FVector(0.f, 0.f, E.SpawnHeight * SafeScale);
				const FVector Dir = E.ConeDegrees >= 179.f ? Random.GetUnitVector()
					: E.ConeDegrees > 0.f ? Random.VRandCone(Axis, FMath::DegreesToRadians(E.ConeDegrees)) : Axis;
				const float Speed = Random.FRandRange(E.SpeedMin, FMath::Max(E.SpeedMin, E.SpeedMax)) * (E.bSpeedScales ? SafeScale : 1.f);
				P.Velocity = Dir * Speed + InheritVelocity;
				const float Jitter = 1.f + (E.SizeJitter > 0.f ? Random.FRandRange(-E.SizeJitter, E.SizeJitter) : 0.f);
				P.SizeStart = E.SizeStart * SafeScale * Jitter;
				P.SizeEnd = E.SizeEnd * SafeScale * Jitter;
				P.ColorStart = E.ColorStart;
				P.ColorEnd = E.ColorEnd;
				P.ColorStart.A *= Opacity;
				P.ColorEnd.A *= Opacity;
				P.FadeIn = E.FadeIn;
				P.Gravity = E.Gravity;
				P.Drag = E.Drag;
				P.Wind = E.Wind;
				P.Stretch = E.Stretch;
				P.Seed = Random.FRand();
				if (!Add(P))
				{
					break;	// dieser Satz ist voll - die Emitter der anderen Saetze kommen trotzdem
				}
				++Spawned;
			}
		}
		return Spawned;
	}

	void FPool::Step(float DeltaSeconds, const FVector& Wind)
	{
		constexpr float G = 981.f;
		for (int32 i = Particles.Num() - 1; i >= 0; --i)
		{
			FParticle& P = Particles[i];
			const bool bWasWaiting = P.Age < 0.f;
			P.Age += DeltaSeconds;
			if (P.Age >= P.Life)
			{
				--Counts[static_cast<int32>(P.Layer)];
				Particles.RemoveAtSwap(i, EAllowShrinking::No);
				continue;
			}
			if (bWasWaiting && P.Age < 0.f)
			{
				continue;	// noch verzoegert: steht still
			}
			P.Velocity.Z -= P.Gravity * G * DeltaSeconds;
			if (P.Drag > 0.f)
			{
				P.Velocity *= FMath::Max(0.f, 1.f - P.Drag * DeltaSeconds);
			}
			P.Position += (P.Velocity + Wind * P.Wind) * DeltaSeconds;
		}
	}
}
