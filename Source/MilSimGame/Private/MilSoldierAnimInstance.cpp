#include "MilSoldierAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Engine/SkeletalMesh.h"
#include "MilAnimCatalog.h"

// ---------------------------------------------------------------------------------------------------------------
// Katalog: Namen
// ---------------------------------------------------------------------------------------------------------------
UAnimSequence* UMilAnimCatalog::FindSequence(FName Name) const
{
	const TSoftObjectPtr<UAnimSequence>* Found = Sequences.Find(Name);
	return Found ? Found->LoadSynchronous() : nullptr;
}

FName UMilAnimCatalog::StateName(EMilAnimState State)
{
	static const FName Names[] = { TEXT("Stand"), TEXT("Walk"), TEXT("Run"), TEXT("Kneel"), TEXT("KneelWalk"), TEXT("Prone"),
		TEXT("Crawl"), TEXT("AimStand"), TEXT("AimKneel"), TEXT("AimProne"), TEXT("Melee"), TEXT("Dig"), TEXT("Treat"), TEXT("Mount"),
		TEXT("Down"), TEXT("Dead") };
	const int32 Index = static_cast<int32>(State);
	return Index >= 0 && Index < UE_ARRAY_COUNT(Names) ? Names[Index] : NAME_None;
}

FName UMilAnimCatalog::PoseName(EMilAnimPose Pose)
{
	return Pose == EMilAnimPose::Kneel ? FName(TEXT("Kneel")) : Pose == EMilAnimPose::Prone ? FName(TEXT("Prone")) : FName(TEXT("Stand"));
}

FName UMilAnimCatalog::ActionName(EMilAnimAction Action, EMilAnimPose Pose, EMilAnimPose FromPose, uint8 Variant)
{
	const FString P = PoseName(Pose).ToString();
	switch (Action)
	{
	case EMilAnimAction::Fire: return FName(*(TEXT("Fire_") + P));
	case EMilAnimAction::Reload: return FName(*(TEXT("Reload_") + P));
	case EMilAnimAction::Throw: return FName(*(TEXT("Throw_") + P));
	case EMilAnimAction::Hit: return FName(*(TEXT("Hit_") + P));
	case EMilAnimAction::Dismount: return FName(TEXT("Dismount"));
	case EMilAnimAction::Die: return FName(*FString::Printf(TEXT("Die_%s_%d"), *P, Pose == EMilAnimPose::Stand ? FMath::Min<int32>(Variant, 2) : 0));
	case EMilAnimAction::Transition: return FName(*(PoseName(FromPose).ToString() + TEXT("To") + P));
	default: return NAME_None;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Proxy: Posen direkt aus den Sequenzen mischen
// ---------------------------------------------------------------------------------------------------------------
struct FMilSoldierAnimProxy : public FAnimInstanceProxy
{
	explicit FMilSoldierAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
		if (const UMilSoldierAnimInstance* Instance = Cast<UMilSoldierAnimInstance>(InAnimInstance))
		{
			Data = Instance->Data;
		}
	}

	static void Sample(const UAnimSequence* Sequence, float Time, bool bLoop, FPoseContext& Pose)
	{
		if (!Sequence)
		{
			Pose.ResetToRefPose();
			return;
		}
		const float Length = Sequence->GetPlayLength();
		const float T = bLoop && Length > 0.f ? FMath::Fmod(FMath::Max(Time, 0.f), Length) : FMath::Clamp(Time, 0.f, Length);
		FAnimationPoseData PoseData(Pose);
		Sequence->GetAnimationPose(PoseData, FAnimExtractContext(static_cast<double>(T), false, {}, bLoop));
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		if (!Data.Base)
		{
			Output.ResetToRefPose();
			return true;
		}
		Sample(Data.Base, Data.BaseTime, Data.bBaseLoop, Output);
		if (Data.Prev && Data.Blend < 1.f)
		{
			FPoseContext From(Output);
			Sample(Data.Prev, Data.PrevTime, true, From);
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				FTransform Mixed;
				Mixed.Blend(From.Pose[Bone], Output.Pose[Bone], Data.Blend);
				Output.Pose[Bone] = Mixed;
			}
		}
		if (Data.Upper && Data.UpperWeight > 0.f)
		{
			FPoseContext Upper(Output);
			Sample(Data.Upper, Data.UpperTime, Data.bUpperLoop, Upper);
			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			if (Mask.Num() != Output.Pose.GetNumBones())
			{
				Mask.SetNumZeroed(Output.Pose.GetNumBones());
				for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
				{
					const int32 MeshIndex = Bones.MakeMeshPoseIndex(Bone).GetInt();
					Mask[Bone.GetInt()] = UMilSoldierAnimInstance::IsUpperBone(Bones.GetReferenceSkeleton().GetBoneName(MeshIndex)) ? 1 : 0;
				}
			}
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				if (Mask[Bone.GetInt()])
				{
					FTransform Mixed;
					Mixed.Blend(Output.Pose[Bone], Upper.Pose[Bone], Data.UpperWeight);
					Output.Pose[Bone] = Mixed;
				}
			}
		}
		return true;
	}

	UMilSoldierAnimInstance::FFrameData Data;
	TArray<uint8> Mask;
};

FAnimInstanceProxy* UMilSoldierAnimInstance::CreateAnimInstanceProxy()
{
	return new FMilSoldierAnimProxy(this);
}

void UMilSoldierAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FMilSoldierAnimProxy*>(InProxy);
}

bool UMilSoldierAnimInstance::IsUpperBone(FName Bone)
{
	static const FName Upper[] = { TEXT("chest"), TEXT("neck"), TEXT("head"), TEXT("weapon"), TEXT("upperarm_l"), TEXT("lowerarm_l"),
		TEXT("hand_l"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r") };
	for (const FName& Name : Upper)
	{
		if (Name == Bone)
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------
// Zustand -> Sequenzen
// ---------------------------------------------------------------------------------------------------------------
void UMilSoldierAnimInstance::Drive(const MilSim::Anim::FTrack& Track, float DeltaSeconds, const UMilAnimCatalog& Catalog, const FMilAnimParams& Params)
{
	using namespace MilSim::Anim;
	// Grundbewegung
	const UAnimSequence* Base = nullptr;
	float BaseTime = 0.f;
	bool bBaseLoop = true;
	if (IsFullBody(Track.Action))
	{
		Base = Catalog.FindSequence(UMilAnimCatalog::ActionName(Track.Action, Track.ActionPose, Track.FromPose, Track.DeathVariant));
		BaseTime = Track.ActionTime;
		bBaseLoop = false;
	}
	if (!Base && Track.State == EMilAnimState::Dead)
	{
		// gefallen ohne laufende Bewegung (schon so ins Bild gekommen): letztes Bild des Fallens
		Base = Catalog.FindSequence(UMilAnimCatalog::ActionName(EMilAnimAction::Die, Track.ActionPose, Track.FromPose, Track.DeathVariant));
		if (!Base)
		{
			Base = Catalog.FindSequence(UMilAnimCatalog::ActionName(EMilAnimAction::Die, EMilAnimPose::Stand, EMilAnimPose::Stand, Track.DeathVariant));
		}
		BaseTime = Base ? Base->GetPlayLength() : 0.f;
		bBaseLoop = false;
	}
	if (!Base)
	{
		Base = Catalog.FindSequence(UMilAnimCatalog::StateName(Track.State));
		const float Length = Base ? FMath::Max(Base->GetPlayLength(), 0.01f) : 1.f;
		BaseTime = CycleLength(Track.State, Params) > 0.f ? Track.Phase * Length : Track.StateTime;
		bBaseLoop = true;
	}
	// Wechsel der Grundbewegung: von der alten ueberblenden (eingefroren an ihrer letzten Zeit)
	if (Base != Data.Base)
	{
		if (Data.Base && Params.BlendSeconds > 0.f)
		{
			Data.Prev = Data.Base;
			Data.PrevTime = Data.BaseTime;
			Data.Blend = 0.f;
		}
	}
	Data.Base = Base;
	Data.BaseTime = BaseTime;
	Data.bBaseLoop = bBaseLoop;
	Data.Blend = Params.BlendSeconds > 0.f ? FMath::Min(1.f, Data.Blend + DeltaSeconds / Params.BlendSeconds) : 1.f;
	if (Data.Blend >= 1.f)
	{
		Data.Prev = nullptr;
	}

	// Oberkoerper: Einmalbewegung, sonst Anschlag im Gehen
	const UAnimSequence* Upper = nullptr;
	float UpperTime = 0.f;
	bool bUpperLoop = false;
	if (Track.Action != EMilAnimAction::None && !IsFullBody(Track.Action))
	{
		Upper = Catalog.FindSequence(UMilAnimCatalog::ActionName(Track.Action, Track.ActionPose, Track.FromPose, Track.DeathVariant));
		UpperTime = Track.ActionTime;
	}
	else if (Track.bAimLayer && (Track.State == EMilAnimState::Walk || Track.State == EMilAnimState::KneelWalk))
	{
		Upper = Catalog.FindSequence(UMilAnimCatalog::StateName(Track.State == EMilAnimState::Walk ? EMilAnimState::AimStand : EMilAnimState::AimKneel));
		UpperTime = Track.StateTime;
		bUpperLoop = true;
	}
	if (Upper)
	{
		Data.Upper = Upper;
		Data.UpperTime = UpperTime;
		Data.bUpperLoop = bUpperLoop;
	}
	UpperTarget = Upper ? 1.f : 0.f;
	const float Rate = DeltaSeconds / 0.1f;	// 0,1 s ein- bzw. ausblenden
	Data.UpperWeight = UpperTarget > Data.UpperWeight ? FMath::Min(UpperTarget, Data.UpperWeight + Rate) : FMath::Max(UpperTarget, Data.UpperWeight - Rate);
	if (Data.UpperWeight <= 0.f)
	{
		Data.Upper = nullptr;
	}
}
