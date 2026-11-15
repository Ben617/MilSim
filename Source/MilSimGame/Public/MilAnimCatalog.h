#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MilAnim.h"
#include "MilAnimCatalog.generated.h"

class UAnimSequence;
class USkeletalMesh;
class UStaticMesh;

// Einzelbilder einer Schleife (mittlere Stufe)
USTRUCT(BlueprintType)
struct MILSIMGAME_API FMilAnimFrames
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim")
	TArray<TSoftObjectPtr<UStaticMesh>> Frames;
};

// Kapitel AN: Bewegungskatalog (Austauschpunkt wie Ton- und Darstellungskatalog). Bewegungen unter festen Namen:
//   Zustaende   Stand, Walk, Run, Kneel, KneelWalk, Prone, Crawl, AimStand, AimKneel, AimProne, Down
//   Taetigkeit  Melee (Nahkampf), Dig (Schanzen), Treat (Erste Hilfe), Mount (Einsteigen); einmalig Dismount (Absitzen)
//   Einmal      Fire_<Pose>, Reload_<Pose>, Throw_<Pose>, Hit_<Pose>   (Pose = Stand, Kneel, Prone)
//   Fallen      Die_Stand_0..2 (vorn, hinten, seitlich), Die_Kneel_0, Die_Prone_0 - das letzte Bild ist "gefallen"
//   Wechsel     StandToKneel, KneelToStand, KneelToProne, ProneToKneel, StandToProne, ProneToStand
// Einzelbilder der Schleifen unter Walk, Run, KneelWalk, Crawl. Was fehlt, faellt auf die statische Figur zurueck.
// Inhalt aus Scripts/Blender/build_soldier_rig.py und Scripts/Python/import_soldier_anims.py (PLATZHALTER-Bewegungen).
UCLASS(BlueprintType)
class MILSIMGAME_API UMilAnimCatalog : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim")
	TMap<FName, TSoftObjectPtr<UAnimSequence>> Sequences;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Anim")
	TMap<FName, FMilAnimFrames> Frames;

	UAnimSequence* FindSequence(FName Name) const;

	// Namen nach dem Schema oben
	static FName StateName(EMilAnimState State);
	static FName PoseName(EMilAnimPose Pose);
	static FName ActionName(EMilAnimAction Action, EMilAnimPose Pose, EMilAnimPose FromPose, uint8 Variant);
};
