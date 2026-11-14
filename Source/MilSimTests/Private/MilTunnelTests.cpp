#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilSaveGame.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilUnitDefinition.h"
#include "MilUnitSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// FW-M6: Ein Tunnel verbindet einen tiefen Graben mit einem Bunker. Ohne Enden in eingegrabenen Bauwerken laesst er
// sich nicht planen. Schuetzen im Graben, die den Bunker besetzen sollen, gehen hindurch - unterwegs verdeckt - und
// besetzen ihn. Wer ueber dem Tunnel steht, steht nicht darin. Ein Granatwerfer bringt ihn nicht zum Einsturz, ein
// schwerer Treffer schon: der Tunnel ist zu, die Durchgehenden vor dem Einsturz kehren um.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTunnelTest, "MilSim.Game.Integration.Tunnel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTunnelTest::RunTest(const FString& Parameters)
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
		UMilCommandSubsystem* Commands = World ? World->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Description || !WorldSubsystem->GetTerrain() || !Engineering || !Units || !Simulation || !Crew || !Commands)
		{
			return false;
		}
		auto Def = [Engineering](const TCHAR* Tag)
		{
			return Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false));
		};
		const UMilStructureDefinition* Deep = Def(TEXT("TrenchDeep"));
		const UMilStructureDefinition* Bunker = Def(TEXT("Bunker"));
		const UMilStructureDefinition* Tunnel = Def(TEXT("Tunnel"));
		const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
		if (!TestTrue(TEXT("Definitionen"), Deep && Bunker && Tunnel && Rifleman))
		{
			return true;
		}
		TestTrue(TEXT("Tunnel: unterirdisch, schwere Treffer"), Tunnel->bTunnel && Tunnel->TunnelDepth > 150.f && Tunnel->MinBlastDamage > 110.f
			&& Tunnel->DigDepth <= 0.f);

		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		// trockener Platz (nicht im Bach): 40 x 30 m um den Graben, Tunnel und Bunker nach +X
		FVector2D C = Description->Center + FVector2D(8000.f, 0.f);
		const FVector2D Candidates[] = { { 8000.f, 0.f }, { -8000.f, 0.f }, { 8000.f, -8000.f }, { -8000.f, 8000.f }, { 0.f, 12000.f },
			{ 0.f, -12000.f }, { 12000.f, 6000.f }, { -12000.f, -6000.f } };
		for (const FVector2D& Offset : Candidates)
		{
			bool bDry = true;
			for (float Dx = -1000.f; Dx <= 4000.f && bDry; Dx += 250.f)
			{
				for (float Dy = -1500.f; Dy <= 1500.f && bDry; Dy += 250.f)
				{
					bDry = Description->WaterDepthAt(FVector(Description->Center + Offset + FVector2D(Dx, Dy), 0.f)) <= 0.f;
				}
			}
			if (bDry)
			{
				C = Description->Center + Offset;
				break;
			}
		}
		const FVector Focus(C.X, C.Y, Description->HeightAt(FVector(C, 0.f)));
		const FVector Dir(1.f, 0.f, 0.f);
		const FVector Side(-Dir.Y, Dir.X, 0.f);
		const float BunkerYaw = static_cast<float>(Dir.Rotation().Yaw);
		FVector BunkerAt = Focus + Dir * 2500.f;
		BunkerAt.Z = Description->HeightAt(BunkerAt);
		const TArray<FVector> TrenchLine = { Focus - Side * 1200.f, Focus + Side * 1200.f };
		Engineering->PlaceFinishedLine(*Deep, TrenchLine, Focus - Dir * 2000.f, false, Blue);
		const int32 b = Engineering->PlaceFinishedStructure(*Bunker, BunkerAt, BunkerYaw, Blue);

		// ohne Enden in eingegrabenen Bauwerken nicht planbar
		TArray<FMilLineSegment> Plan;
		const TArray<FVector> Nowhere = { Focus - Dir * 1500.f + Side * 2500.f, Focus - Dir * 1500.f + Side * 300.f };
		Engineering->PlanStructureLine(*Tunnel, Nowhere, Focus, false, Plan);
		TestTrue(TEXT("ohne Enden ungueltig"), !Plan.IsEmpty() && !Plan[0].bValid);

		const TArray<FVector> TunnelLine = { Focus, BunkerAt };
		Engineering->PlanStructureLine(*Tunnel, TunnelLine, Focus, false, Plan);
		TestTrue(TEXT("zwischen Graben und Bunker gueltig"), !Plan.IsEmpty() && Plan[0].bValid);
		Engineering->PlaceFinishedLine(*Tunnel, TunnelLine, Focus, false, Blue);
		if (!TestEqual(TEXT("ein Tunnel"), Engineering->GetTunnels().Num(), 1))
		{
			return true;
		}
		const FMilTunnelState& State = Engineering->GetTunnels()[0];
		TestTrue(TEXT("Tunnel offen"), Engineering->IsTunnelOpen(0));
		TestEqual(TEXT("Ende B ist der Bunker"), State.EndB, b);
		TestTrue(TEXT("Ende A ist ein Grabenstueck"), Engineering->GetStructures().IsValidIndex(State.EndA)
			&& UMilEngineeringSubsystem::IsTrenchWork(*Engineering->GetStructures()[State.EndA].Definition));
		TestTrue(FString::Printf(TEXT("Laenge etwa 25 m (%.0f)"), State.Length()), FMath::Abs(State.Length() - 2500.f) < 100.f);

		// Speichern und Laden: Tunnel wieder angemeldet und offen; Bauwerke auf derselben Hoehe wie vorher
		{
			const int32 Count = Engineering->GetStructures().Num();
			const FVector BunkerBefore = Engineering->GetStructures()[b].Location;
			TArray<FMilSavedStructure> SavedStructures;
			TArray<FMilSavedMinefield> SavedFields;
			TArray<FMilSavedIED> SavedIEDs;
			Engineering->CaptureState(SavedStructures, SavedFields, SavedIEDs);
			Engineering->RestoreState(SavedStructures, SavedFields, SavedIEDs);
			TestEqual(TEXT("geladen: alle Bauwerke"), Engineering->GetStructures().Num(), Count);
			TestEqual(TEXT("geladen: ein Tunnel"), Engineering->GetTunnels().Num(), 1);
			TestTrue(TEXT("geladen: Tunnel offen"), Engineering->IsTunnelOpen(0));
			TestTrue(TEXT("geladen: Bunker auf derselben Hoehe"), Engineering->GetStructures().IsValidIndex(b)
				&& Engineering->GetStructures()[b].Location.Equals(BunkerBefore, 1.0));
		}

		// Wer ueber dem Tunnel steht, steht nicht darin
		FMilUnitSpawnParams Above;
		Above.Faction = Blue;
		Above.Location = Focus + Dir * 1250.f;
		const FMilUnitId Walker = Units->CreateUnit(*Rifleman, Above);
		// Vier Schuetzen im Graben am Mundloch
		TArray<FMilUnitId> Squad;
		for (int32 k = 0; k < 4; ++k)
		{
			FMilUnitSpawnParams Params;
			Params.Faction = Blue;
			Params.Location = Focus + Side * (-150.f + 100.f * k);
			Squad.Add(Units->CreateUnit(*Rifleman, Params));
		}
		Simulation->RunStepsImmediately(4);
		const FMilUnitStore& Store = Units->GetStore();
		const int32 w = Store.IndexOf(Walker);
		const int32 Above0 = Engineering->GetStructureOfUnit(w);
		TestTrue(TEXT("ueber dem Tunnel: nicht im Tunnel"), Above0 == INDEX_NONE || !Engineering->GetStructures()[Above0].Definition->bTunnel);

		// Besetzen-Befehl auf den Bunker: durch den Tunnel
		FMilCommandRequest Occupy;
		Occupy.IssuerFaction = Blue;
		Occupy.CommandType = MilSimTags::Command_Occupy;
		Occupy.bImmediate = true;
		Occupy.Units = Squad;
		Occupy.TargetLocation = BunkerAt;
		Commands->SubmitRequest(Occupy);
		Simulation->RunStepsImmediately(40);
		int32 Inside = 0, Hidden = 0;
		for (const FMilUnitId Unit : Squad)
		{
			Inside += Engineering->IsInsideTunnel(Unit) ? 1 : 0;
			Hidden += Crew->IsHiddenInVehicle(Store.IndexOf(Unit)) ? 1 : 0;
		}
		TestEqual(TEXT("alle im Tunnel"), Inside, 4);
		TestEqual(TEXT("im Tunnel verdeckt"), Hidden, 4);
		for (int32 Step = 0; Step < 4000 && Engineering->CountOccupants(b) < 4; ++Step)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestEqual(TEXT("am anderen Ende: Bunker besetzt"), Engineering->CountOccupants(b), 4);
		TestEqual(TEXT("niemand mehr im Tunnel"), Engineering->NumTunnelTravelers(), 0);

		// Zwei gehen zurueck in den Graben; der Granatwerfer bringt den Tunnel nicht zum Einsturz, ein schwerer Treffer schon
		TArray<FMilUnitId> Back = { Squad[0], Squad[1] };
		FMilCommandRequest Move;
		Move.IssuerFaction = Blue;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true;
		Move.Units = Back;
		Move.TargetLocation = Focus - Dir * 200.f;
		Commands->SubmitRequest(Move);
		Simulation->RunStepsImmediately(40);
		TestTrue(TEXT("zurueck: im Tunnel"), Engineering->IsInsideTunnel(Squad[0]) && Engineering->IsInsideTunnel(Squad[1]));
		const FVector Middle = Focus + Dir * 1250.f;
		Engineering->ApplyExplosion(Middle, 1500.f, 110.f, EMilStructureThreat::Indirect);
		TestTrue(TEXT("Granatwerfer: Tunnel haelt"), Engineering->IsTunnelOpen(0));
		Engineering->ApplyExplosion(Middle, 2500.f, 400.f, EMilStructureThreat::Indirect);
		TestFalse(TEXT("schwerer Treffer: eingestuerzt"), Engineering->IsTunnelOpen(0));
		TestTrue(TEXT("als eingestuerzt vermerkt"), Engineering->GetTunnels()[0].bCollapsed);
		for (int32 Step = 0; Step < 4000 && Engineering->NumTunnelTravelers() > 0; ++Step)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestEqual(TEXT("alle wieder heraus"), Engineering->NumTunnelTravelers(), 0);
		int32 AtBunker = 0;
		for (const FMilUnitId Unit : Back)
		{
			const int32 i = Store.IndexOf(Unit);
			AtBunker += i != INDEX_NONE && FVector::Dist2D(Store.GetTransforms()[i].Location, BunkerAt) < 600.f ? 1 : 0;
		}
		TestEqual(TEXT("umgekehrt: wieder am Bunker"), AtBunker, 2);
		// ein neuer Befehl nimmt den eingestuerzten Tunnel nicht
		TArray<FMilUnitId> Sent;
		Engineering->StartTunnelTransit(Back, Focus, Blue, false, &Sent);
		TestEqual(TEXT("eingestuerzt: niemand nimmt ihn"), Sent.Num(), 0);
		return true;
	}));
	return true;
}

#endif
