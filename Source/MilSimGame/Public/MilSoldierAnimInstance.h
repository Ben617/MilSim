#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "MilAnim.h"
#include "MilSoldierAnimInstance.generated.h"

class UAnimSequence;
class UMilAnimCatalog;

// Kapitel AN (AN-M3): Animation der nahen Soldaten ohne Animations-Blueprint. Die Darstellung reicht je Bild den
// Animationszustand (MilSim::Anim::FTrack) herein; daraus werden Grundbewegung (mit Ueberblendung beim Wechsel) und
// eine Oberkoerper-Schicht (Anschlag, Schuss, Nachladen, Wurf, Treffer) bestimmt und im Proxy direkt aus den Sequenzen
// gemischt - kein Graph, keine Handarbeit im Editor.
UCLASS(Transient, NotBlueprintable)
class MILSIMGAME_API UMilSoldierAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	struct FFrameData
	{
		const UAnimSequence* Base = nullptr;
		float BaseTime = 0.f;
		bool bBaseLoop = true;
		const UAnimSequence* Prev = nullptr;	// Ueberblendung von ... (eingefroren)
		float PrevTime = 0.f;
		float Blend = 1.f;						// 1 = nur Base
		const UAnimSequence* Upper = nullptr;
		float UpperTime = 0.f;
		bool bUpperLoop = false;
		float UpperWeight = 0.f;
	};

	// Je Bild aus der Darstellung (Spiel-Thread)
	void Drive(const MilSim::Anim::FTrack& Track, float DeltaSeconds, const UMilAnimCatalog& Catalog, const FMilAnimParams& Params);
	void ResetBlend() { Data.Prev = nullptr; Data.Blend = 1.f; Data.UpperWeight = 0.f; }

	const FFrameData& GetFrameData() const { return Data; }

	// Knochen der Oberkoerper-Schicht (Brust und alles darueber, Arme, Waffe)
	static bool IsUpperBone(FName Bone);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	FFrameData Data;
	float UpperTarget = 0.f;
	// Die Sequenzen haelt UMilRepresentationSubsystem fest (beim Start aus dem Katalog geladen)

	friend struct FMilSoldierAnimProxy;
};
