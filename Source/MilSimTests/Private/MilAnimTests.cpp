#include "Misc/AutomationTest.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilAnim.h"
#include "MilAnimCatalog.h"
#include "MilBenchmarkSubsystem.h"
#include "MilRepresentationSubsystem.h"
#include "MilSimSettings.h"
#include "MilSoldierAnimInstance.h"
#include "MilTestHelpers.h"
#include "MilUnitRepresentationActor.h"
#include "MilUnitSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilGraphicsProbeSubsystem.h"
#include "MilPosture.h"
#include "MilRtsCameraPawn.h"
#include "MilUnitDefinition.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// AN-M1: Animationszustand als reine Funktion - Zustand je Lage, Phase aus der Strecke (kein Rutschen), Versatz
// reproduzierbar, Einmalbewegungen aus Zustandswechseln mit Vorrang, Tod haelt, kampfunfaehig faellt nach hinten
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAnimStateTest, "MilSim.Core.Anim.State",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilAnimStateTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Anim;
	const FMilAnimParams Params;
	FSample S;
	TestEqual(TEXT("steht"), Classify(S, Params), EMilAnimState::Stand);
	S.bAiming = true;
	TestEqual(TEXT("Anschlag"), Classify(S, Params), EMilAnimState::AimStand);
	S.Speed = 150.f;
	TestEqual(TEXT("geht (Anschlag im Oberkoerper)"), Classify(S, Params), EMilAnimState::Walk);
	S.Speed = 450.f;
	TestEqual(TEXT("laeuft"), Classify(S, Params), EMilAnimState::Run);
	S.Pose = EMilAnimPose::Kneel;
	TestEqual(TEXT("kniend gehen"), Classify(S, Params), EMilAnimState::KneelWalk);
	S.Pose = EMilAnimPose::Prone;
	TestEqual(TEXT("kriecht"), Classify(S, Params), EMilAnimState::Crawl);
	S.Speed = 0.f;
	TestEqual(TEXT("liegend im Anschlag"), Classify(S, Params), EMilAnimState::AimProne);
	S.bDown = true;
	TestEqual(TEXT("kampfunfaehig"), Classify(S, Params), EMilAnimState::Down);
	S.bDead = true;
	TestEqual(TEXT("gefallen"), Classify(S, Params), EMilAnimState::Dead);

	// Phase aus der Strecke: gleiche Strecke = gleiche Phase, egal in wie vielen Schritten bzw. wie schnell
	FSample Walk;
	Walk.Speed = 150.f;
	FTrack A, B;
	Update(A, Walk, 0.f, 0.f, 42u, Params);
	Update(B, Walk, 0.f, 0.f, 42u, Params);
	TestEqual(TEXT("Versatz reproduzierbar"), A.Phase, B.Phase);
	TestEqual(TEXT("Versatz = PhaseOffset"), A.Phase, PhaseOffset(42u));
	TestTrue(TEXT("Versatz je Soldat verschieden"), FMath::Abs(PhaseOffset(42u) - PhaseOffset(43u)) > 0.01f);
	const float Start = A.Phase;
	for (int32 k = 0; k < 10; ++k) { Update(A, Walk, 0.1f, 15.f, 42u, Params); }	// 150 cm in 1 s
	Walk.Speed = 300.f - 1.f;
	for (int32 k = 0; k < 5; ++k) { Update(B, Walk, 0.1f, 30.f, 42u, Params); }	// 150 cm in 0,5 s
	TestEqual(TEXT("Phase haengt nur an der Strecke"), A.Phase, B.Phase, 1e-4f);
	TestEqual(TEXT("1,5 Schleifen (Gehen 100 cm)"), A.Phase, FMath::Fractional(Start + 1.5f), 1e-4f);
	TestEqual(TEXT("Einzelbild"), FrameOf(0.99f, 8), 7);
	TestEqual(TEXT("Einzelbild 0"), FrameOf(1.0f, 8), 0);

	// Einmalbewegungen aus Zustandswechseln
	FSample Fight;
	Fight.bAiming = true;
	Fight.Rounds = 30;
	FTrack T;
	Update(T, Fight, 0.f, 0.f, 7u, Params);
	TestEqual(TEXT("erster Aufruf ohne Ereignis"), T.Action, EMilAnimAction::None);
	Fight.Rounds = 29;
	Update(T, Fight, 0.05f, 0.f, 7u, Params);
	TestEqual(TEXT("Patrone weniger = Schuss"), T.Action, EMilAnimAction::Fire);
	for (int32 k = 0; k < 10; ++k) { Update(T, Fight, 0.05f, 0.f, 7u, Params); }
	TestEqual(TEXT("Schuss endet"), T.Action, EMilAnimAction::None);
	Fight.bReloading = true;
	Update(T, Fight, 0.05f, 0.f, 7u, Params);
	TestEqual(TEXT("Nachladen"), T.Action, EMilAnimAction::Reload);
	for (int32 k = 0; k < 40; ++k) { Update(T, Fight, 0.05f, 0.f, 7u, Params); }
	TestEqual(TEXT("Nachladen haelt, solange nachgeladen wird"), T.Action, EMilAnimAction::Reload);
	Fight.Health = 60.f;
	Update(T, Fight, 0.05f, 0.f, 7u, Params);
	TestEqual(TEXT("Treffer verdraengt Nachladen (Vorrang)"), T.Action, EMilAnimAction::Hit);
	Fight.Rounds = 28;
	Update(T, Fight, 0.05f, 0.f, 7u, Params);
	TestEqual(TEXT("Schuss verdraengt Treffer nicht"), T.Action, EMilAnimAction::Hit);
	Fight.bReloading = false;
	for (int32 k = 0; k < 10; ++k) { Update(T, Fight, 0.05f, 0.f, 7u, Params); }	// Treffer laeuft aus
	TestEqual(TEXT("Treffer endet"), T.Action, EMilAnimAction::None);
	Fight.bThrow = true;
	for (int32 k = 0; k < 20; ++k) { Update(T, Fight, 0.05f, 0.f, 7u, Params); Fight.bThrow = false; }
	TestEqual(TEXT("Wurf"), T.Action, EMilAnimAction::Throw);
	// Haltungswechsel: Ziel waehrend des Wechsels
	FSample Change;
	FTrack C;
	Update(C, Change, 0.f, 0.f, 9u, Params);
	Change.TargetPose = EMilAnimPose::Prone;
	Update(C, Change, 0.05f, 0.f, 9u, Params);
	TestTrue(TEXT("Wechsel Stehen -> Liegen"), C.Action == EMilAnimAction::Transition && C.FromPose == EMilAnimPose::Stand && C.ActionPose == EMilAnimPose::Prone);

	// kampfunfaehig: faellt nach hinten, danach Lage "verwundet"; gefallen: Fallen haelt am Ende
	FSample Down;
	FTrack D;
	Update(D, Down, 0.f, 0.f, 11u, Params);
	Down.bDown = true;
	Update(D, Down, 0.05f, 0.f, 11u, Params);
	TestTrue(TEXT("faellt nach hinten"), D.Action == EMilAnimAction::Die && D.DeathVariant == 1);
	for (int32 k = 0; k < 40; ++k) { Update(D, Down, 0.05f, 0.f, 11u, Params); }
	TestTrue(TEXT("danach liegt er verwundet"), D.Action == EMilAnimAction::None && D.State == EMilAnimState::Down);
	FSample Dead;
	FTrack E;
	Update(E, Dead, 0.f, 0.f, 12u, Params);
	Dead.bDead = true;
	for (int32 k = 0; k < 60; ++k) { Update(E, Dead, 0.05f, 0.f, 12u, Params); }
	TestTrue(TEXT("Fallen haelt (gefallen)"), E.Action == EMilAnimAction::Die && E.State == EMilAnimState::Dead);
	// Taetigkeiten am Ort: Nahkampf, Erste Hilfe, Schanzen, Einsteigen - im Lauf gilt die Gangart
	FSample Busy;
	Busy.bMelee = true;
	TestEqual(TEXT("Nahkampf am Gegner"), Classify(Busy, Params), EMilAnimState::Melee);
	Busy.Speed = 400.f;
	TestEqual(TEXT("Ansturm laeuft"), Classify(Busy, Params), EMilAnimState::Run);
	Busy = FSample();
	Busy.bTreating = true;
	TestEqual(TEXT("Erste Hilfe"), Classify(Busy, Params), EMilAnimState::Treat);
	TestEqual(TEXT("Erste Hilfe kniet"), PoseOf(EMilAnimState::Treat), EMilAnimPose::Kneel);
	Busy = FSample();
	Busy.bDigging = true;
	TestEqual(TEXT("Schanzen"), Classify(Busy, Params), EMilAnimState::Dig);
	Busy = FSample();
	Busy.bBoarding = true;
	TestEqual(TEXT("Einsteigen"), Classify(Busy, Params), EMilAnimState::Mount);
	// Absitzen: auch als erstes Bild ein Ereignis (vorher im Fahrzeug verdeckt)
	FSample Out;
	Out.bDismounted = true;
	FTrack G;
	Update(G, Out, 0.f, 0.f, 21u, Params);
	TestEqual(TEXT("Absitzen beim ersten Bild"), G.Action, EMilAnimAction::Dismount);
	TestTrue(TEXT("Absitzen ist Ganzkoerper"), IsFullBody(EMilAnimAction::Dismount));
	Out.bDismounted = false;
	for (int32 k = 0; k < 20; ++k) { Update(G, Out, 0.05f, 0.f, 21u, Params); }
	TestEqual(TEXT("Absitzen endet"), G.Action, EMilAnimAction::None);
	FTrack F;
	Update(F, Dead, 0.f, 0.f, 13u, Params);
	TestEqual(TEXT("schon gefallen ins Bild: kein Fallen"), F.Action, EMilAnimAction::None);
	return true;
}

// AN-M2: Bewegungskatalog - Figur mit 19 Knochen, alle Namen aus dem Schema, Sequenzen am Skelett der Figur,
// Laengen > 0, Einzelbilder 4 x 8
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAnimCatalogTest, "MilSim.Game.Anim.Catalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAnimCatalogTest::RunTest(const FString& Parameters)
{
	const UMilAnimCatalog* Catalog = GetDefault<UMilSimSettings>()->AnimCatalog.LoadSynchronous();
	if (!TestNotNull(TEXT("Bewegungskatalog eingetragen"), Catalog))
	{
		return false;
	}
	const USkeletalMesh* Mesh = Catalog->Mesh.LoadSynchronous();
	if (!TestNotNull(TEXT("Figur mit Skelett"), Mesh))
	{
		return false;
	}
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	TestEqual(TEXT("20 Knochen"), Ref.GetNum(), 20);
	for (const TCHAR* Bone : { TEXT("root"), TEXT("pelvis"), TEXT("chest"), TEXT("head"), TEXT("weapon"), TEXT("muzzle"), TEXT("hand_r"), TEXT("foot_l") })
	{
		TestTrue(FString::Printf(TEXT("Knochen %s"), Bone), Ref.FindBoneIndex(FName(Bone)) != INDEX_NONE);
	}
	TestEqual(TEXT("Wurzel ist root"), Ref.GetBoneName(0), FName(TEXT("root")));
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	TestTrue(FString::Printf(TEXT("Groesse ~1,8 m (%.0f cm)"), Bounds.BoxExtent.Z * 2.f), Bounds.BoxExtent.Z * 2.f > 160.f && Bounds.BoxExtent.Z * 2.f < 210.f);

	TArray<FName> Expected;
	for (int32 s = 0; s < static_cast<int32>(EMilAnimState::Dead); ++s)
	{
		Expected.Add(UMilAnimCatalog::StateName(static_cast<EMilAnimState>(s)));
	}
	const EMilAnimPose Poses[] = { EMilAnimPose::Stand, EMilAnimPose::Kneel, EMilAnimPose::Prone };
	for (const EMilAnimPose Pose : Poses)
	{
		for (const EMilAnimAction Action : { EMilAnimAction::Fire, EMilAnimAction::Reload, EMilAnimAction::Throw, EMilAnimAction::Hit })
		{
			Expected.Add(UMilAnimCatalog::ActionName(Action, Pose, Pose, 0));
		}
		for (const EMilAnimPose To : Poses)
		{
			if (To != Pose)
			{
				Expected.Add(UMilAnimCatalog::ActionName(EMilAnimAction::Transition, To, Pose, 0));
			}
		}
	}
	for (uint8 v = 0; v < 3; ++v)
	{
		Expected.Add(UMilAnimCatalog::ActionName(EMilAnimAction::Die, EMilAnimPose::Stand, EMilAnimPose::Stand, v));
	}
	Expected.Add(UMilAnimCatalog::ActionName(EMilAnimAction::Die, EMilAnimPose::Kneel, EMilAnimPose::Kneel, 0));
	Expected.Add(UMilAnimCatalog::ActionName(EMilAnimAction::Die, EMilAnimPose::Prone, EMilAnimPose::Prone, 0));
	Expected.Add(UMilAnimCatalog::ActionName(EMilAnimAction::Dismount, EMilAnimPose::Stand, EMilAnimPose::Stand, 0));
	TestEqual(TEXT("39 Bewegungen erwartet"), Expected.Num(), 39);
	for (const FName& Name : Expected)
	{
		const UAnimSequence* Sequence = Catalog->FindSequence(Name);
		if (TestNotNull(*FString::Printf(TEXT("Bewegung %s"), *Name.ToString()), Sequence))
		{
			TestTrue(*FString::Printf(TEXT("%s am Skelett der Figur"), *Name.ToString()), Sequence->GetSkeleton() == Mesh->GetSkeleton());
			TestTrue(*FString::Printf(TEXT("%s hat Laenge"), *Name.ToString()), Sequence->GetPlayLength() > 0.1f);
		}
	}
	for (const TCHAR* Loop : { TEXT("Walk"), TEXT("Run"), TEXT("KneelWalk"), TEXT("Crawl") })
	{
		const FMilAnimFrames* Frames = Catalog->Frames.Find(FName(Loop));
		int32 Loaded = 0;
		if (Frames)
		{
			for (const TSoftObjectPtr<UStaticMesh>& Frame : Frames->Frames)
			{
				Loaded += Frame.LoadSynchronous() ? 1 : 0;
			}
		}
		TestEqual(FString::Printf(TEXT("Einzelbilder %s"), Loop), Loaded, 8);
	}
	return true;
}

// AN-M3/M4/M5: im Spiel - naher Soldat mit Skelett spielt den Zustand; Schuss (Patrone weniger) legt die
// Oberkoerper-Schicht auf, Tod spielt das Fallen; mittlere Stufe zeigt in Bewegung Einzelbilder
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAnimIntegrationTest, "MilSim.Game.Integration.Anim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAnimIntegrationTest::RunTest(const FString& Parameters)
{
	struct FState
	{
		FMilUnitId Probe;
		int32 Frames = 0;
	};
	TSharedRef<FState> State = MakeShared<FState>();
	auto World = []() { return AutomationCommon::GetAnyGameWorld(); };
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State]()
	{
		UWorld* W = World();
		UMilBenchmarkSubsystem* Bench = W ? W->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		UMilRepresentationSubsystem* Rep = W ? W->GetSubsystem<UMilRepresentationSubsystem>() : nullptr;
		if (!Bench || !Rep)
		{
			return false;
		}
		TestTrue(TEXT("Verbaende erzeugt"), Bench->SpawnForces(500) >= 500);
		TestTrue(TEXT("Bewegungskatalog geladen"), Rep->HasAnimation());
		TestEqual(TEXT("32 Einzelbilder"), Rep->NumAnimFrameMeshes(), 32);
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		State->Probe = Store.GetIdentities()[0].Id;
		Rep->SetViewerOverride({ Store.FindTransform(State->Probe)->Location + FVector(0.f, 0.f, 1500.f) });
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([State]() { return ++State->Frames >= 3; }));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State]()
	{
		UWorld* W = World();
		UMilRepresentationSubsystem* Rep = W->GetSubsystem<UMilRepresentationSubsystem>();
		UMilUnitSubsystem* Units = W->GetSubsystem<UMilUnitSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		const int32 Index = Store.IndexOf(State->Probe);
		AMilUnitRepresentationActor* Actor = Rep->FindRepresentation(State->Probe);
		if (!TestNotNull(TEXT("Probe ist nah (Actor)"), Actor) || !TestTrue(TEXT("Figur mit Skelett"), Actor->UsesSkeleton()))
		{
			return true;
		}
		const UMilAnimCatalog* Catalog = GetDefault<UMilSimSettings>()->AnimCatalog.LoadSynchronous();
		Rep->UpdateRepresentations(1.f, 0.05f);
		const MilSim::Anim::FTrack* Track = Rep->FindAnimTrack(State->Probe);
		UMilSoldierAnimInstance* Anim = Actor->GetSoldierAnim();
		if (!TestNotNull(TEXT("Animationszustand"), Track) || !TestNotNull(TEXT("AnimInstance"), Anim))
		{
			return true;
		}
		// Pose tatsaechlich angewendet: Kopf ueber dem Ursprung in Koerperhoehe, Figur nicht verschoben/verzerrt
		{
			USkeletalMeshComponent* Skel = Actor->GetSkeleton();
			Skel->TickAnimation(0.05f, false);
			Skel->RefreshBoneTransforms();
			Skel->FinalizeBoneTransform();
			const FVector Head = Skel->GetBoneLocation(TEXT("head"));
			const FVector Root = Actor->GetActorLocation();
			AddInfo(FString::Printf(TEXT("Kopf relativ %s, Grenzen %s"), *(Head - Root).ToString(), *Skel->Bounds.BoxExtent.ToString()));
			TestTrue(TEXT("Kopf in Koerperhoehe ueber dem Ursprung"), FVector::Dist2D(Head, Root) < 100.f && Head.Z - Root.Z > 20.f && Head.Z - Root.Z < 200.f);
			// Muendung der Waffe (Muendungsfeuer): vor der Figur in Waffenhoehe
			FVector Muzzle;
			if (TestTrue(TEXT("Muendung der nahen Figur"), Rep->GetMuzzleLocation(State->Probe, Muzzle)))
			{
				AddInfo(FString::Printf(TEXT("Muendung relativ %s"), *(Muzzle - Root).ToString()));
				TestTrue(TEXT("Muendung an der Waffe"), FVector::Dist2D(Muzzle, Root) > 30.f && FVector::Dist2D(Muzzle, Root) < 160.f
					&& Muzzle.Z - Root.Z > 10.f && Muzzle.Z - Root.Z < 190.f);
			}
		}
		TestEqual(TEXT("Grundbewegung = Zustand"), Anim->GetFrameData().Base,
			static_cast<const UAnimSequence*>(Catalog->FindSequence(UMilAnimCatalog::StateName(Track->State))));
		// Schuss: eine Patrone weniger
		FMilUnitWeaponState& Weapon = Store.GetWeaponStatesMutable()[Index];
		if (TestTrue(TEXT("Probe hat ein Magazin"), Weapon.RoundsLoaded() > 0))
		{
			--Weapon.Magazines[Weapon.LoadedMagazine];
			Rep->UpdateRepresentations(1.f, 0.05f);
			Track = Rep->FindAnimTrack(State->Probe);
			TestEqual(TEXT("Schuss erkannt"), Track->Action, EMilAnimAction::Fire);
			Rep->UpdateRepresentations(1.f, 0.05f);
			const UAnimSequence* Fire = Catalog->FindSequence(UMilAnimCatalog::ActionName(EMilAnimAction::Fire, Track->ActionPose, Track->FromPose, 0));
			TestTrue(TEXT("Oberkoerper spielt den Schuss"), Anim->GetFrameData().Upper == Fire && Anim->GetFrameData().UpperWeight > 0.f);
		}
		// mittlere Stufe: Einheiten in 50..150 m bewegen sich -> Einzelbilder
		const FVector Probe = Store.FindTransform(State->Probe)->Location;
		TArrayView<FMilUnitTransform> Transforms = Store.GetTransformsMutable();
		for (int32 i = 0; i < Store.Num(); ++i)
		{
			Transforms[i].Location += FVector(10.f, 0.f, 0.f);	// 10 cm je Schritt = 2 m/s
		}
		Rep->UpdateRepresentations(1.f, 0.05f);
		Rep->UpdateRepresentations(1.f, 0.05f);
		const UMilRepresentationSubsystem::FStats& Stats = Rep->GetStats();
		AddInfo(FString::Printf(TEXT("nah %d, Instanzen %d, mit Zustand %d, Einzelbilder %d"), Stats.Actors, Stats.Instances, Stats.Animated, Stats.FrameInstances));
		TestTrue(TEXT("mittlere Stufe zeigt Einzelbilder"), Stats.FrameInstances > 0);
		TestTrue(TEXT("nah im Gehen"), Rep->FindAnimTrack(State->Probe) && Rep->FindAnimTrack(State->Probe)->State == EMilAnimState::Walk);
		// Tod: Fallen als Ganzkoerperbewegung
		Units->ApplyDamage(State->Probe, 10000.f);
		Rep->UpdateRepresentations(1.f, 0.05f);
		Rep->UpdateRepresentations(1.f, 0.05f);
		Track = Rep->FindAnimTrack(State->Probe);
		TestTrue(TEXT("Fallen"), Track && Track->Action == EMilAnimAction::Die);
		const FName DieName = Track ? UMilAnimCatalog::ActionName(EMilAnimAction::Die, Track->ActionPose, Track->FromPose, Track->DeathVariant) : NAME_None;
		TestTrue(*FString::Printf(TEXT("Grundbewegung ist %s"), *DieName.ToString()), Anim->GetFrameData().Base == Catalog->FindSequence(DieName));
		Rep->ClearViewerOverride();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}


// AN-M3: Bilder der animierten Soldaten auf der Talkarte (nur mit Rendering: Scripts/run_gfx.sh "MilSimPerf.Anim").
// Reihen stehend, kniend, liegend, ein Trupp geht, einer faellt - Bilder Saved/Studio/Anim_*.png
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAnimShotsTest, "MilSimPerf.Anim.Shots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAnimShotsTest::RunTest(const FString& Parameters)
{
	if (!UMilGraphicsProbeSubsystem::CanMeasure())
	{
		AddInfo(TEXT("uebersprungen: ohne Rendering (-NullRHI) gibt es keine Bilder - Aufruf ueber Scripts/run_gfx.sh"));
		return true;
	}
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	struct FView { FString Name; float Yaw; float Pitch; float Distance; double Wait; };
	struct FState
	{
		TArray<FView> Views;
		int32 View = -1;
		int32 Phase = 0;
		double Since = 0.0;
		FVector Focus = FVector::ZeroVector;
		TArray<FMilUnitId> Walkers;
		FMilUnitId Victim;
		bool bCaptured = false;
		TArray<FColor> Bitmap;
		int32 Width = 0, Height = 0;
		FDelegateHandle Handle;
	};
	TSharedRef<FState> State = MakeShared<FState>();
	State->Views = {
		{ TEXT("Ueberblick"), 210.f, -35.f, 2600.f, 6.0 },
		{ TEXT("Nah_vorn"), 160.f, -20.f, 1300.f, 1.0 },
		{ TEXT("Nah_seitlich"), 270.f, -15.f, 1200.f, 0.6 },
		{ TEXT("Gehend"), 200.f, -25.f, 1500.f, 1.5 },
		{ TEXT("Gehend_spaeter"), 200.f, -25.f, 1700.f, 1.2 },
		{ TEXT("Fallen"), 230.f, -30.f, 1000.f, 2.0 },
		{ TEXT("Mittel"), 210.f, -30.f, 9000.f, 1.0 },
	};
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Studio");
	IFileManager::Get().MakeDirectory(*Folder, true);
	State->Handle = UGameViewportClient::OnScreenshotCaptured().AddLambda([State](int32 W, int32 H, const TArray<FColor>& Colors)
	{
		State->Bitmap = Colors;
		State->Width = W;
		State->Height = H;
		State->bCaptured = true;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Folder]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		AMilRtsCameraPawn* Camera = Controller ? Cast<AMilRtsCameraPawn>(Controller->GetPawn()) : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Camera || !Description || !WorldSubsystem->GetTerrain() || !Units)
		{
			return false;
		}
		const double Now = FPlatformTime::Seconds();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		auto Ground = [World](FVector P)
		{
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 50000.f), P - FVector(0.f, 0.f, 50000.f), ECC_WorldStatic))
			{
				P.Z = Hit.ImpactPoint.Z;
			}
			return P;
		};
		if (State->View < 0)
		{
			GEngine->Exec(World, TEXT("t.IdleWhenNotForeground 0"));
			if (AHUD* Hud = Controller->GetHUD())
			{
				Hud->bShowHUD = false;
			}
			const FVector2D C = Description->Center + FVector2D(-4000.f, 6000.f);
			State->Focus = Ground(FVector(C.X, C.Y, 0.f));
			const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
			if (!Rifleman)
			{
				AddError(TEXT("DA_Unit_Rifleman fehlt"));
				return true;
			}
			FMilUnitStore& Store = Units->GetStoreMutable();
			const FGameplayTag Postures[3] = { MilSimTags::Posture_Standing, MilSimTags::Posture_Kneeling, MilSimTags::Posture_Prone };
			for (int32 Row = 0; Row < 4; ++Row)
			{
				for (int32 k = 0; k < 5; ++k)
				{
					FMilUnitSpawnParams Params;
					Params.Faction = Blue;
					Params.Location = Ground(State->Focus + FVector(Row * 300.f - 450.f, k * 220.f - 440.f, 0.f));
					Params.Yaw = 0.f;
					const FMilUnitId Id = Units->CreateUnit(*Rifleman, Params);
					const int32 Index = Store.IndexOf(Id);
					if (Row < 3 && Index != INDEX_NONE)
					{
						Store.GetPosturesMutable()[Index] = MilSim::Posture::MakeInitial(Postures[Row]);
					}
					if (Row == 3)
					{
						State->Walkers.Add(Id);
					}
					if (Row == 0 && k == 2)
					{
						State->Victim = Id;
					}
				}
			}
			State->View = 0;
			State->Phase = 0;
			State->Since = Now;
			return false;
		}
		if (State->View >= State->Views.Num())
		{
			UGameViewportClient::OnScreenshotCaptured().Remove(State->Handle);
			AddInfo(FString::Printf(TEXT("%d Bilder: %s/Anim_*.png"), State->Views.Num(), *Folder));
			return true;
		}
		const FView& View = State->Views[State->View];
		if (State->Phase == 0)
		{
			if (View.Name == TEXT("Gehend"))
			{
				FMilCommandRequest Request;
				Request.IssuerFaction = Blue;
				Request.CommandType = MilSimTags::Command_Move;
				Request.Units = State->Walkers;
				Request.TargetLocation = State->Focus + FVector(6000.f, 0.f, 0.f);
				World->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
			}
			if (View.Name == TEXT("Fallen"))
			{
				Units->ApplyDamage(State->Victim, 10000.f);
			}
			FVector Focus = State->Focus;
			if (View.Name.StartsWith(TEXT("Gehend")) && State->Walkers.Num() > 2)
			{
				if (const FMilUnitTransform* T = Units->GetStore().FindTransform(State->Walkers[2]))
				{
					Focus = T->Location;
				}
			}
			Camera->FocusOn(Focus);
			Camera->SetViewAngles(View.Yaw, View.Pitch);
			Camera->SetZoomDistance(View.Distance);
			State->Phase = 1;
			State->Since = Now;
			return false;
		}
		if (State->Phase == 1)
		{
			if (Now - State->Since < (State->View == 0 ? 12.0 : View.Wait))
			{
				return false;
			}
			State->bCaptured = false;
			FScreenshotRequest::RequestScreenshot(false);
			State->Phase = 2;
			State->Since = Now;
			return false;
		}
		if (!State->bCaptured)
		{
			if (Now - State->Since > 20.0)
			{
				AddError(TEXT("Kein Bild erhalten"));
				UGameViewportClient::OnScreenshotCaptured().Remove(State->Handle);
				return true;
			}
			return false;
		}
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(State->Width, State->Height, TArrayView64<const FColor>(State->Bitmap.GetData(), State->Bitmap.Num()), Png);
		FFileHelper::SaveArrayToFile(Png, *(Folder / FString::Printf(TEXT("Anim_%d_%s.png"), State->View, *View.Name)));
		++State->View;
		State->Phase = 0;
		return false;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
