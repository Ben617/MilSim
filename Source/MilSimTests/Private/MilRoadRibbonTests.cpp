#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilRoadActor.h"
#include "MilStructure.h"
#include "MilWorldDescription.h"
#include "MilTestHelpers.h"
#include "MilWorldSubsystem.h"
#include "MilTerrainActor.h"

#if WITH_DEV_AUTOMATION_TESTS

// N-4 / S4 (docs/CONCEPT_FIX_CROSSINGS.md §3): Liegt das gebaute Strassenband auf dem Gelaende? Gemessen am Band selbst
// (Dreiecke des Ribbon), nicht an der Mittellinie: an jeder Ecke und in der Mitte jedes Dreiecks die Hoehe gegen das
// Gelaende. "Im Hang" = das Gelaende liegt ueber dem Belag, "schwebt" = der Belag liegt deutlich ueber dem Gelaende.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoadRibbonHeightTest, "MilSim.Game.Integration.RoadRibbonHeight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRoadRibbonHeightTest::RunTest(const FString& Parameters)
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
		const UMilWorldSubsystem* Heights = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!Heights || !Heights->HasRelief() || !Heights->GetTerrain())
		{
			return false;
		}
		// Bruecken samt Rampe (15 m vor jedem Ende): dort liegt das Band gewollt ueber dem Boden
		struct FBridge { FVector2D Location; float Yaw; FVector2D Half; };
		TArray<FBridge> Bridges;
		for (const FMilWorldStructure& Entry : Heights->GetDescription()->Structures)
		{
			const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
			if (Definition && Definition->BridgeLoadTons > 0.f)
			{
				Bridges.Add({ Entry.Location, Entry.Yaw, Definition->HalfExtent + FVector2D(1500.f, 300.f) });
			}
		}
		auto OnBridge = [&Bridges](const FVector& P)
		{
			return Bridges.ContainsByPredicate([&P](const FBridge& B) { return MilSim::Structure::Contains(FVector(B.Location, 0.f), B.Yaw, B.Half, P, 0.f); });
		};
		// sichtbares Gelaende: Strahl gegen das Geländenetz (ebene Dreiecke; GetHeightAt rechnet dazwischen anders)
		const AActor* TerrainActor = Heights->GetTerrain();
		auto MeshGround = [World, TerrainActor](const FVector& P, float& OutZ)
		{
			TArray<FHitResult> Hits;
			World->LineTraceMultiByChannel(Hits, P + FVector(0.f, 0.f, 2000.f), P - FVector(0.f, 0.f, 2000.f), ECC_WorldStatic);
			for (const FHitResult& Hit : Hits)
			{
				if (Hit.GetActor() == TerrainActor)
				{
					OutZ = static_cast<float>(Hit.ImpactPoint.Z);
					return true;
				}
			}
			return false;
		};
		int32 MeshBuried10 = 0, MeshChecked = 0;
		FString WorstTri;
		float MeshWorst = 0.f;
		int32 Triangles = 0, Roads = 0, Samples = 0, Buried = 0, Floating = 0, BridgeSamples = 0, Buried10 = 0, Buried25 = 0, BuriedVertex10 = 0;
		float WorstBury = 0.f, WorstFloat = 0.f;
		FVector WorstBuryAt = FVector::ZeroVector, WorstFloatAt = FVector::ZeroVector;
		for (TActorIterator<AMilRoadActor> It(World); It; ++It)
		{
			Triangles += It->GetRibbonTriangles();
			TArray<UProceduralMeshComponent*> Meshes;
			It->GetComponents(Meshes);
			for (const UProceduralMeshComponent* Mesh : Meshes)
			{
				if (!Mesh || !Mesh->GetName().StartsWith(TEXT("RoadRibbon")))
				{
					continue;
				}
				++Roads;
				const FTransform& ToWorld = Mesh->GetComponentTransform();
				for (int32 s = 0; s < Mesh->GetNumSections(); ++s)
				{
					const FProcMeshSection* Section = const_cast<UProceduralMeshComponent*>(Mesh)->GetProcMeshSection(s);
					if (!Section)
					{
						continue;
					}
					const TArray<uint32>& Index = Section->ProcIndexBuffer;
					for (int32 t = 0; t + 2 < Index.Num(); t += 3)
					{
						const FVector A = ToWorld.TransformPosition(Section->ProcVertexBuffer[Index[t]].Position);
						const FVector B = ToWorld.TransformPosition(Section->ProcVertexBuffer[Index[t + 1]].Position);
						const FVector C = ToWorld.TransformPosition(Section->ProcVertexBuffer[Index[t + 2]].Position);
						const FVector Points[] = { A, B, C, (A + B + C) / 3.f, (A + B) * 0.5f, (B + C) * 0.5f, (C + A) * 0.5f };
						for (int32 i = 0; i < 7; ++i)
						{
							const FVector& P = Points[i];
							if (OnBridge(P))
							{
								++BridgeSamples;
								continue;
							}
							const float Delta = static_cast<float>(P.Z) - Heights->GetHeightAt(P, P.Z);
							++Samples;
							if (-Delta > WorstBury)
							{
								WorstBury = -Delta;
								WorstBuryAt = P;
								WorstTri = FString::Printf(TEXT("Punkt %d, Ecken %s / %s / %s, Kanten %.0f/%.0f/%.0f cm, Ecken ueber Boden %.0f/%.0f/%.0f cm, Strasse %s"), i,
									*A.ToCompactString(), *B.ToCompactString(), *C.ToCompactString(), FVector::Dist2D(A, B), FVector::Dist2D(B, C), FVector::Dist2D(C, A),
									A.Z - Heights->GetHeightAt(A, A.Z), B.Z - Heights->GetHeightAt(B, B.Z), C.Z - Heights->GetHeightAt(C, C.Z), *It->GetName())
									+ FString::Printf(TEXT(", Boden entlang A-C: %.0f %.0f %.0f %.0f %.0f, Hoehenfeld-Zelle %.0f cm"),
									Heights->GetHeightAt(A, 0.f), Heights->GetHeightAt(FMath::Lerp(A, C, 0.25f), 0.f), Heights->GetHeightAt(FMath::Lerp(A, C, 0.5f), 0.f),
									Heights->GetHeightAt(FMath::Lerp(A, C, 0.75f), 0.f), Heights->GetHeightAt(C, 0.f), Heights->GetDescription()->HeightField.CellSize);
							}
							if (Delta > WorstFloat)
							{
								WorstFloat = Delta;
								WorstFloatAt = P;
							}
							Buried += Delta < 0.f ? 1 : 0;
							Buried10 += Delta < -10.f ? 1 : 0;
							float MeshZ = 0.f;
							if (Delta < -10.f && MeshGround(P, MeshZ))
							{
								++MeshChecked;
								MeshBuried10 += MeshZ - P.Z > 10.f ? 1 : 0;
								MeshWorst = FMath::Max(MeshWorst, static_cast<float>(MeshZ - P.Z));
							}
							Buried25 += Delta < -25.f ? 1 : 0;
							BuriedVertex10 += Delta < -10.f && i < 3 ? 1 : 0;
							Floating += Delta > 50.f ? 1 : 0;
						}
					}
				}
			}
		}
		AddInfo(FString::Printf(TEXT("%d Strassen, %d Messpunkte (%d an Bruecken ausgenommen): %d unter dem Gelaende (schlimmster %.0f cm bei %s), %d mehr als 50 cm darueber (schlimmster %.0f cm bei %s)"),
			Roads, Samples, BridgeSamples, Buried, WorstBury, *WorstBuryAt.ToCompactString(), Floating, WorstFloat, *WorstFloatAt.ToCompactString()));
		AddInfo(FString::Printf(TEXT("unter dem Gelaende: %d tiefer als 10 cm (davon %d an Ecken), %d tiefer als 25 cm; %d Dreiecke"), Buried10, BuriedVertex10, Buried25, Triangles));
		AddInfo(FString::Printf(TEXT("gegen das Gelaendenetz: von %d Punkten tiefer als 10 cm (Hoehenfeld) sind %d auch im Netz tiefer als 10 cm, schlimmster %.0f cm"),
			MeshChecked, MeshBuried10, MeshWorst));
		AddInfo(TEXT("schlimmstes Dreieck: ") + WorstTri);
		TestTrue(TEXT("Strassen gebaut"), Roads > 0);
		// Grenzwerte (gemessen 2026-12-03 nach der Korrektur: 0 schwebend, schlimmster 21 cm, 42 von rund 100000
		// Messpunkten tiefer als 10 cm; vorher 2816 schwebend bis 2,55 m und bis 51 cm im Hang). Der Rest liegt an den
		// Knicken zwischen den 8-m-Zellen des Gelaendes.
		TestEqual(TEXT("kein Belag mehr als 50 cm ueber dem Gelaende (ausser Bruecken)"), Floating, 0);
		TestTrue(FString::Printf(TEXT("nirgends tiefer als 25 cm im Gelaende (%.0f cm)"), WorstBury), WorstBury < 25.f);
		TestTrue(FString::Printf(TEXT("hoechstens 0,1 %% der Messpunkte tiefer als 10 cm (%d von %d)"), Buried10, Samples), Buried10 * 1000 <= Samples);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
