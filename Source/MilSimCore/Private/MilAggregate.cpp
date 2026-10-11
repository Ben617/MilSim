#include "MilAggregate.h"
#include "MilUnitStore.h"
#include "MilWeaponCycle.h"

namespace MilSim::Aggregate
{
	float ComputeCombatValue(int32 Strength, int32 Rounds, float HealthFraction)
	{
		if (Strength <= 0)
		{
			return 0.f;
		}
		const float AmmoFactor = FMath::Clamp(static_cast<float>(Rounds) / (Strength * 60.f), 0.f, 1.f);
		return Strength * FMath::Clamp(HealthFraction, 0.f, 1.f) * AmmoFactor;
	}

	FVector MemberWorldLocation(const FMilAggregateRecord& Record, const FMilAggregateMember& Member)
	{
		return Record.Location + FQuat(FVector::UpVector, FMath::DegreesToRadians(Record.Yaw)).RotateVector(Member.LocalOffset);
	}

	bool Build(const FMilUnitStore& Store, FMilOrgId Org, FMilUnitId Anchor, TConstArrayView<FMilUnitId> Units, FMilAggregateRecord& OutRecord)
	{
		const FMilUnitTransform* AnchorTransform = Store.FindTransform(Anchor);
		if (!AnchorTransform || !Store.CanAct(Anchor))
		{
			return false;
		}
		OutRecord = FMilAggregateRecord();
		OutRecord.Org = Org;
		OutRecord.Anchor = Anchor;
		OutRecord.Location = AnchorTransform->Location;
		OutRecord.Yaw = AnchorTransform->Yaw;
		const FRotator Inverse(0.f, -OutRecord.Yaw, 0.f);
		for (const FMilUnitId Unit : Units)
		{
			const FMilUnitTransform* Transform = Store.FindTransform(Unit);
			// Ausgefallene bleiben liegen, wo sie sind (werden nicht mitgefuehrt)
			if (Unit == Anchor || !Transform || !Store.CanAct(Unit))
			{
				continue;
			}
			FMilAggregateMember& Member = OutRecord.Members.AddDefaulted_GetRef();
			Member.Unit = Unit;
			Member.LocalOffset = Inverse.RotateVector(Transform->Location - OutRecord.Location);
			Member.LocalYaw = FMath::FindDeltaAngleDegrees(OutRecord.Yaw, Transform->Yaw);
		}
		RefreshSummary(OutRecord, Store);
		return true;
	}

	void RefreshSummary(FMilAggregateRecord& Record, const FMilUnitStore& Store)
	{
		Record.Strength = 0;
		Record.Rounds = 0;
		float HealthSum = 0.f;
		auto Add = [&](FMilUnitId Unit)
		{
			const FMilUnitHealth* Health = Store.FindHealth(Unit);
			const FMilUnitWeaponState* Weapon = Store.FindWeaponState(Unit);
			if (!Health || !MilSim::Health::CanAct(*Health))
			{
				return;
			}
			++Record.Strength;
			HealthSum += Health->MaxHealth > 0.f ? Health->Health / Health->MaxHealth : 0.f;
			Record.Rounds += Weapon ? MilSim::Weapons::TotalRounds(*Weapon) : 0;
		};
		Add(Record.Anchor);
		for (const FMilAggregateMember& Member : Record.Members)
		{
			Add(Member.Unit);
		}
		Record.HealthFraction = Record.Strength > 0 ? HealthSum / Record.Strength : 0.f;
		Record.CombatValue = ComputeCombatValue(Record.Strength, Record.Rounds, Record.HealthFraction);
	}

	int32 ResolveIndex(FMilAggregateMember& Member, const FMilUnitStore& Store)
	{
		const TConstArrayView<FMilUnitIdentity> Identities = Store.GetIdentities();
		if (!Identities.IsValidIndex(Member.CachedIndex) || Identities[Member.CachedIndex].Id != Member.Unit)
		{
			Member.CachedIndex = Store.IndexOf(Member.Unit);
		}
		return Member.CachedIndex;
	}

	void FollowAnchor(FMilAggregateRecord& Record, FMilUnitStore& Store)
	{
		const int32 AnchorIndex = Store.IndexOf(Record.Anchor);
		if (AnchorIndex == INDEX_NONE)
		{
			return;
		}
		Record.Location = Store.GetTransforms()[AnchorIndex].Location;
		Record.Yaw = Store.GetTransforms()[AnchorIndex].Yaw;
		const FVector AnchorVelocity = Store.GetMovements()[AnchorIndex].Velocity;
		const FQuat Rotation(FVector::UpVector, FMath::DegreesToRadians(Record.Yaw));
		for (FMilAggregateMember& Member : Record.Members)
		{
			const int32 Index = ResolveIndex(Member, Store);
			if (Index == INDEX_NONE || !MilSim::Health::CanAct(Store.GetHealth()[Index]))
			{
				continue;
			}
			FMilUnitTransform& Transform = Store.GetTransformsMutable()[Index];
			const FVector Target = Record.Location + Rotation.RotateVector(Member.LocalOffset) + Member.Correction;
			Transform.Location = FVector(Target.X, Target.Y, Transform.Location.Z);
			Transform.Yaw = FRotator::NormalizeAxis(Record.Yaw + Member.LocalYaw);
			Store.GetMovementsMutable()[Index].Velocity = AnchorVelocity;
		}
	}
}
