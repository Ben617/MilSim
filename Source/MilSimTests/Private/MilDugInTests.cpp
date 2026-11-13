#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCrewSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilTestHelpers.h"
#include "MilUnitDefinition.h"
#include "MilUnitSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// FW-M5: Eingegrabene Bauwerke begehbar. Bunker und Unterstand liegen in der Erde (Sohle 1,5 bzw. 1,8 m), frei gebaut
// mit Eingangsgraben; Soldaten besetzen sie wie ein Gebaeude - an den Scharten sichtbar mit Schussfeld, im Innenraum
// verdeckt -, stehen auf der Sohle; die Schnittansicht nimmt die Decke ab und zeigt die verdeckten Insassen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDugInTest, "MilSim.Game.Integration.DugIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDugInTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilCrewSubsystem* Crew = World ? World->GetSubsystem<UMilCrewSubsystem>() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Description || !WorldSubsystem->GetTerrain() || !Engineering || !Units || !Simulation || !Crew)
		{
			return false;
		}
		auto Def = [Engineering](const TCHAR* Tag)
		{
			return Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false));
		};
		const UMilStructureDefinition* Bunker = Def(TEXT("Bunker"));
		const UMilStructureDefinition* Dugout = Def(TEXT("Dugout"));
		const UMilStructureDefinition* MG = Def(TEXT("FightPosMGWood"));
		const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
		if (!TestTrue(TEXT("Definitionen"), Bunker && Dugout && MG && Rifleman))
		{
			return true;
		}
		// Inhalte: eingegraben, Plaetze an den Scharten und innen, Eingangsgraben
		auto CountKind = [](const UMilStructureDefinition* D, EMilSlotKind Kind)
		{
			int32 N = 0;
			for (const FMilStructureSlot& Slot : D->GetSlots()) { N += Slot.Kind == Kind ? 1 : 0; }
			return N;
		};
		TestTrue(TEXT("Bunker eingegraben (1,5 m)"), Bunker->DigDepth >= 140.f);
		TestTrue(TEXT("Unterstand ganz in der Erde (Sohle tiefer als die Decke hoch)"), Dugout->DigDepth >= 170.f && Dugout->Height < Dugout->DigDepth);
		TestEqual(TEXT("Bunker: Plaetze an den Scharten"), CountKind(Bunker, EMilSlotKind::Window), 4);
		TestEqual(TEXT("Bunker: Plaetze innen"), CountKind(Bunker, EMilSlotKind::Interior), 2);
		TestEqual(TEXT("MG-Kampfstand: Schuetze an der Scharte"), CountKind(MG, EMilSlotKind::Window), 1);
		TestTrue(TEXT("besetzbar"), UMilEngineeringSubsystem::IsOccupiable(*Bunker) && UMilEngineeringSubsystem::IsOccupiable(*Dugout)
			&& UMilEngineeringSubsystem::IsOccupiable(*MG));
		TestTrue(TEXT("Eingangsgraben definiert"), Bunker->EntranceTrench && Bunker->EntranceTrenchEnd && Dugout->EntranceTrench);

		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector2D C = Description->Center + FVector2D(-3000.f, 2500.f);
		const FVector Focus(C.X, C.Y, Description->HeightAt(FVector(C, 0.f)));
		const float Yaw = 90.f;	// Scharten nach +Y
		const FRotator Rotation(0.f, Yaw, 0.f);

		// Bunker frei setzen: mit Eingangsgraben (Stuecke auf Grabentiefe, Stirnwand am Ende)
		TArray<FMilLineSegment> Entrance;
		Engineering->PlanEntrance(*Bunker, Focus, Yaw, Entrance);
		TestTrue(FString::Printf(TEXT("Eingangsgraben geplant (%d Stuecke)"), Entrance.Num()), Entrance.Num() >= 3);
		const int32 Before = Engineering->GetStructures().Num();
		const int32 b = Engineering->PlaceFinishedStructure(*Bunker, Focus, Yaw, Blue);
		if (!TestTrue(TEXT("Bunker gesetzt"), Engineering->GetStructures().IsValidIndex(b)))
		{
			return true;
		}
		TestEqual(TEXT("Bunker und Eingangsgraben gesetzt"), Engineering->GetStructures().Num(), Before + 1 + Entrance.Num());
		TestEqual(TEXT("Sohle im Bunker"), Engineering->GetFloorDropAt(Focus), Bunker->DigDepth, 1.f);
		int32 DeepPieces = 0;
		for (const FMilLineSegment& Piece : Entrance)
		{
			DeepPieces += Engineering->GetFloorDropAt(Piece.Location) > Bunker->DigDepth ? 1 : 0;
		}
		TestEqual(TEXT("Eingangsgraben auf Grabentiefe (1,8 m)"), DeepPieces, Entrance.Num());
		const FVector Door = Focus + Rotation.RotateVector(FVector(Bunker->GetEntrance(), 0.f));
		TestTrue(TEXT("Eingangsgraben beginnt an der Tuer"), FVector::Dist2D(Entrance[0].Location, Door) < 100.f);

		// Sechs Schuetzen hinter dem Bunker besetzen ihn
		TArray<FMilUnitId> Squad;
		for (int32 k = 0; k < 6; ++k)
		{
			FMilUnitSpawnParams Params;
			Params.Faction = Blue;
			Params.Location = Door + Rotation.RotateVector(FVector(-400.f, -200.f + 80.f * k, 0.f));
			Params.Yaw = Yaw;
			Squad.Add(Units->CreateUnit(*Rifleman, Params));
		}
		Simulation->RunStepsImmediately(2);
		TestEqual(TEXT("Bunker am Ort gefunden"), Engineering->FindOccupiableAt(Focus), b);
		FString Reason;
		const int32 Assigned = Engineering->StartOccupy(Squad, Focus, Blue, &Reason);
		TestEqual(FString::Printf(TEXT("alle sechs besetzen (%s)"), *Reason), Assigned, 6);
		for (int32 Step = 0; Step < 1200 && Engineering->CountOccupants(b) < Assigned; ++Step)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestEqual(TEXT("alle im Bunker"), Engineering->CountOccupants(b), Assigned);
		Simulation->RunStepsImmediately(20);
		const FMilUnitStore& Store = Units->GetStore();
		int32 AtEmbrasure = 0, Inside = 0, OnFloor = 0, HiddenInside = -1;
		for (const FMilUnitId Unit : Squad)
		{
			const int32 i = Store.IndexOf(Unit);
			if (i == INDEX_NONE)
			{
				continue;
			}
			const bool bHidden = Crew->IsHiddenInVehicle(i);
			const int32 Mask = Engineering->GetBuildingMask().IsValidIndex(i) ? Engineering->GetBuildingMask()[i] : 0;
			AtEmbrasure += Mask == 1 && !bHidden ? 1 : 0;
			Inside += Mask == 2 && bHidden ? 1 : 0;
			OnFloor += FMath::Abs(Engineering->GetFloorDropOfUnit(i, Store.GetTransforms()[i].Location) - Bunker->DigDepth) < 1.f ? 1 : 0;
			if (Mask == 2)
			{
				HiddenInside = i;
			}
		}
		TestEqual(TEXT("vier an den Scharten (sichtbar)"), AtEmbrasure, 4);
		TestEqual(TEXT("zwei innen (verdeckt)"), Inside, 2);
		TestEqual(TEXT("alle auf der Sohle des Bunkers"), OnFloor, 6);

		// Schnittansicht: Decke ab (Modell _Cut), verdeckte Insassen werden gezeigt; zurueck: wieder verdeckt
		AMilStructureActor* Actor = Cast<AMilStructureActor>(Engineering->GetStructures()[b].Actor.Get());
		if (TestNotNull(TEXT("Bunker-Actor"), Actor) && HiddenInside != -1)
		{
			TestFalse(TEXT("ohne Schnitt: innen nicht gezeigt"), Engineering->IsShownInCutaway(HiddenInside));
			Actor->SetCutawayFloors(0);
			TestTrue(TEXT("Schnittansicht: Decke ab"), Actor->IsRoofCut());
			TestTrue(TEXT("Schnittansicht: Pioniersystem kennt sie"), Engineering->GetStructures()[b].bCutaway);
			TestTrue(TEXT("Schnittansicht: Insasse innen gezeigt"), Engineering->IsShownInCutaway(HiddenInside));
			TestTrue(TEXT("fuer den Gegner weiter verdeckt"), Crew->IsHiddenInVehicle(HiddenInside));
			Actor->SetCutawayFloors(-1);
			TestFalse(TEXT("Schnitt aus"), Actor->IsRoofCut() || Engineering->IsShownInCutaway(HiddenInside));
		}

		// Unterstand: ganz in der Erde, alle innen verdeckt
		const FVector DugoutAt = Focus + Rotation.RotateVector(FVector(0.f, 1500.f, 0.f));
		const int32 d = Engineering->PlaceFinishedStructure(*Dugout, DugoutAt, Yaw, Blue);
		TestEqual(TEXT("Sohle im Unterstand (1,8 m)"), Engineering->GetFloorDropAt(DugoutAt), Dugout->DigDepth, 1.f);
		TArray<FMilUnitId> Rest;
		for (int32 k = 0; k < 3; ++k)
		{
			FMilUnitSpawnParams Params;
			Params.Faction = Blue;
			Params.Location = DugoutAt + Rotation.RotateVector(FVector(-500.f, -100.f + 100.f * k, 0.f));
			Rest.Add(Units->CreateUnit(*Rifleman, Params));
		}
		Simulation->RunStepsImmediately(2);
		const int32 InDugout = Engineering->StartOccupy(Rest, DugoutAt, Blue);
		for (int32 Step = 0; Step < 1200 && Engineering->CountOccupants(d) < InDugout; ++Step)
		{
			Simulation->RunStepsImmediately(1);
		}
		Simulation->RunStepsImmediately(20);
		int32 Covered = 0;
		for (const FMilUnitId Unit : Rest)
		{
			const int32 i = Store.IndexOf(Unit);
			Covered += i != INDEX_NONE && Crew->IsHiddenInVehicle(i) ? 1 : 0;
		}
		TestEqual(TEXT("Unterstand: alle drei innen verdeckt"), Covered, 3);
		return true;
	}));
	return true;
}

#endif
