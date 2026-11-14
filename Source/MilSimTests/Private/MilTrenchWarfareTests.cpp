#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilTrenchMesh.h"
#include "MilUnitDefinition.h"
#include "MilUnitSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel GK (GK-M1, GK-M4), Spieltest 2026-11-14: frei gezeichneter Graben aus lauter kurzen Eckstuecken.
//  - Einruecken: Soldat auf der Brustwehr neben einem Eckstueck rueckt in die Grube (aus der Linie, nicht dem Grundriss)
//  - Graben besetzen: sechs Soldaten verteilen sich entlang der Linie, an der Brustwehr, Blick zur Front, auf der Sohle
//  - Bewegen gibt die Plaetze frei
//  - Einbau: offener Kampfstand rastet auch an einem Eckstueck ein (hinein), richtet sich nach der Front aus; dahinter
//    mit Verbindungsgraben; beim Besetzen des Grabens bekommt der angebaute Kampfstand Soldaten
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchOccupyTest, "MilSim.Game.Integration.TrenchOccupy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchOccupyTest::RunTest(const FString& Parameters)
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
		UMilCommandSubsystem* Commands = World ? World->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Description || !WorldSubsystem->GetTerrain() || !Engineering || !Units || !Simulation || !Commands)
		{
			return false;
		}
		auto Def = [Engineering](const TCHAR* Tag)
		{
			return Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false));
		};
		const UMilStructureDefinition* Shallow = Def(TEXT("TrenchShallow"));
		const UMilStructureDefinition* Open = Def(TEXT("FightPosRifleOpen"));
		const UMilStructureDefinition* OpenMG = Def(TEXT("FightPosMGOpen"));
		const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
		if (!TestTrue(TEXT("Definitionen (flacher Graben, offene Kampfstaende, Schuetze)"), Shallow && Open && OpenMG && Rifleman))
		{
			return true;
		}
		TestTrue(TEXT("offener Kampfstand besetzbar und am Graben baubar"), UMilEngineeringSubsystem::IsOccupiable(*Open) && Open->bTrenchAttach);
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));

		// Frei gezeichnet: alle 1,3 m ein Punkt, leicht geschlaengelt - wie im Spieltest (lauter Eckstuecke)
		const FVector2D C = Description->Center + FVector2D(3000.f, -7500.f);	// frei von den Graeben der uebrigen Tests
		const FVector Focus(C.X, C.Y, Description->HeightAt(FVector(C, 0.f)));
		TArray<FVector> Points;
		for (int32 k = 0; k <= 22; ++k)
		{
			Points.Add(Focus + FVector(-1430.f + k * 130.f, (k % 2 == 0 ? -1.f : 1.f) * 25.f + FMath::Sin(k * 0.3f) * 120.f, 0.f));
		}
		const FVector From = Focus - FVector(0.f, 3000.f, 0.f);	// Bauende hinten: Front nach +Y
		const int32 LinesBefore = Engineering->GetTrenchLines().Num();
		Engineering->PlaceFinishedLine(*Shallow, Points, From, false, Blue);
		if (!TestEqual(TEXT("eine Grabenlinie dazu"), Engineering->GetTrenchLines().Num(), LinesBefore + 1))
		{
			return true;
		}
		const int32 LineIndex = Engineering->GetTrenchLines().Num() - 1;
		const FMilTrenchLineState& LineState = Engineering->GetTrenchLines()[LineIndex];
		const MilSim::TrenchMesh::FLine& Line = *LineState.Line;
		int32 Corners = 0;
		for (const int32 s : LineState.Pieces)
		{
			Corners += Engineering->GetStructures()[s].Definition->LineSegmentLength <= 0.f ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("%d Stuecke, davon %d ohne Abschnittslaenge (Ecken, Enden), %.0f m"), LineState.Pieces.Num(), Corners, Line.Length() / 100.f));
		auto At = [&Line](float S, float Lateral)
		{
			FVector2D Pos, T, F;
			float Scale;
			Line.Frame(S, Pos, T, F, Scale);
			return FVector(Pos + F.GetSafeNormal() * Lateral, 0.f);
		};
		auto FrontAt = [&Line](float S)
		{
			FVector2D Pos, T, F;
			float Scale;
			Line.Frame(S, Pos, T, F, Scale);
			return FVector(F.GetSafeNormal(), 0.f);
		};
		auto Ground = [Description](FVector P) { P.Z = Description->HeightAt(P); return P; };

		// 1) Einruecken neben einem Eckstueck
		const float Mid = Line.Length() * 0.5f;
		FMilUnitSpawnParams Params;
		Params.Faction = Blue;
		Params.Location = Ground(At(Mid, 120.f));	// auf der Brustwehr
		const FMilUnitId Single = Units->CreateUnit(*Rifleman, Params);
		FMilUnitStore& Store = Units->GetStoreMutable();
		const int32 si = Store.IndexOf(Single);
		if (!TestTrue(TEXT("Soldat erzeugt"), si != INDEX_NONE))
		{
			return true;
		}
		TestEqual(TEXT("auf dem Wall: nicht abgesenkt"), Engineering->GetFloorDropAt(Store.GetTransforms()[si].Location), 0.f, 1.f);
		Engineering->UpdateOccupancy();
		TestEqual(TEXT("eingerueckt: auf der Sohle (0,9 m)"), Engineering->GetFloorDropOfUnit(si, Store.GetTransforms()[si].Location), Shallow->DigDepth, 1.f);
		Units->ApplyDamage(Single, 100000.f);	// aus dem Weg

		// Sohle durchgehend entlang der Achse (auch an Knicken und Fugen der Eckstuecke)
		int32 Low = 0, Samples = 0;
		for (float S = 100.f; S < Line.Length() - 100.f; S += 37.f, ++Samples)
		{
			Low += Engineering->GetFloorDropAt(Ground(At(S, 0.f))) > Shallow->DigDepth * 0.9f ? 1 : 0;
		}
		TestEqual(TEXT("Sohle entlang der ganzen Linie"), Low, Samples);

		// 2) Graben besetzen: sechs Soldaten 5 m hinter dem Graben
		TArray<FMilUnitId> Squad;
		for (int32 k = 0; k < 6; ++k)
		{
			Params.Location = Ground(At(Mid + (k - 2.5f) * 150.f, -500.f));
			Squad.Add(Units->CreateUnit(*Rifleman, Params));
		}
		const FVector Click = Ground(At(Mid, 0.f));
		const int32 Target = Engineering->FindOccupiableAt(Click);
		TestTrue(TEXT("Graben am Ort ist besetzbar (Stueck einer Linie)"), Engineering->IsTrenchLinePiece(Target));
		FString Reason;
		TestEqual(FString::Printf(TEXT("sechs Soldaten besetzen den Graben (%s)"), *Reason), Engineering->StartOccupy(Squad, Click, Blue, &Reason), 6);
		for (int32 Step = 0; Step < 1600 && Engineering->CountTrenchOccupants(LineIndex) < 6; ++Step)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestEqual(TEXT("alle am Platz"), Engineering->CountTrenchOccupants(LineIndex), 6);
		Simulation->RunStepsImmediately(20);
		TArray<float> PostS;
		int32 OnFloor = 0, Facing = 0, AtParapet = 0, FrontAway = 0, ViewFront = 0;
		for (const FMilUnitId Unit : Squad)
		{
			FVector Post;
			float Yaw = 0.f;
			bool bArrived = false;
			if (!Engineering->GetTrenchPost(Unit, Post, Yaw, &bArrived))
			{
				continue;
			}
			const int32 i = Store.IndexOf(Unit);
			const FVector Location = Store.GetTransforms()[i].Location;
			const float S = Line.Project(Location);
			PostS.Add(S);
			OnFloor += FMath::Abs(Engineering->GetFloorDropOfUnit(i, Location) - Shallow->DigDepth) < 1.f ? 1 : 0;
			Facing += FVector::DotProduct(FRotator(0.f, Yaw, 0.f).Vector(), FrontAt(S)) > 0.9f ? 1 : 0;
			// an der Brustwehr: vor der Achse, und die Front zeigt von den Bauenden weg (+Y)
			AtParapet += FVector::DotProduct((Location - At(S, 0.f)) * FVector(1.f, 1.f, 0.f), FrontAt(S)) > 10.f ? 1 : 0;
			FrontAway += FrontAt(S).Y > 0.5f ? 1 : 0;
			ViewFront += FRotator(0.f, Store.GetTransforms()[i].Yaw, 0.f).Vector().Y > 0.7f ? 1 : 0;
		}
		TestEqual(TEXT("alle an der Brustwehr"), AtParapet, 6);
		TestEqual(TEXT("Front der Linie von den Bauenden weg"), FrontAway, 6);
		TestEqual(TEXT("Soldaten schauen zur Front (+Y)"), ViewFront, 6);
		PostS.Sort();
		float MinGap = TNumericLimits<float>::Max();
		for (int32 k = 1; k < PostS.Num(); ++k)
		{
			MinGap = FMath::Min(MinGap, PostS[k] - PostS[k - 1]);
		}
		TestEqual(TEXT("alle auf der Sohle"), OnFloor, 6);
		TestEqual(TEXT("alle mit Blick zur Front"), Facing, 6);
		TestTrue(FString::Printf(TEXT("verteilt entlang der Linie (kleinster Abstand %.0f cm)"), MinGap), MinGap >= UMilEngineeringSubsystem::TrenchPostSpacing * 0.8f);
		TestTrue(TEXT("um den angeklickten Punkt"), PostS.Num() == 6 && PostS[0] < Mid && PostS.Last() > Mid);

		// 3) Bewegen gibt die Plaetze frei
		FMilCommandRequest Move;
		Move.IssuerFaction = Blue;
		Move.CommandType = MilSimTags::Command_Move;
		Move.Units = Squad;
		Move.TargetLocation = Ground(At(Mid, -1500.f));
		Commands->SubmitRequest(Move);
		Simulation->RunStepsImmediately(3);
		TestEqual(TEXT("nach Bewegen keine Grabenplaetze mehr"), Engineering->CountTrenchOccupants(LineIndex, false), 0);

		// 4) Einbau: offener Kampfstand hinein an einer beliebigen Stelle (Eckstuecke), Ausrichtung nach der Front
		const float SFp = Line.Length() * 0.3f;
		FMilTrenchSnap Snap;
		const int32 Fp = Engineering->PlaceFinishedAttached(*Open, Ground(At(SFp, 10.f)), false, Blue, &Snap);
		if (TestTrue(TEXT("offener Kampfstand rastet ein (hinein)"), Engineering->GetStructures().IsValidIndex(Fp) && Snap.Mode == EMilTrenchAttach::Into))
		{
			TestTrue(TEXT("Kampfstand nach der Front ausgerichtet"),
				FVector::DotProduct(FRotator(0.f, Snap.Yaw, 0.f).Vector(), FrontAt(Line.Project(Snap.Location))) > 0.95f);
			TestTrue(TEXT("auf der Linie"), FVector::Dist2D(Snap.Location, At(Line.Project(Snap.Location), 0.f)) < 5.f);
			TestTrue(TEXT("Stuecke darunter ueberbaut"), !Snap.Covered.IsEmpty());
			TestEqual(TEXT("Einbau-Variante hinein flach"), static_cast<int32>(Engineering->GetStructures()[Fp].AttachVariant), 1);
		}
		// dahinter (3 m hinter der Linie): mit Verbindungsgraben
		FMilTrenchSnap Rear;
		TestTrue(TEXT("dahinter rastet ein"), Engineering->SnapToTrench(*OpenMG, Ground(At(Line.Length() * 0.7f, -300.f)), false, Rear)
			&& Rear.Mode == EMilTrenchAttach::Rear && !Rear.Connectors.IsEmpty());
		// Benutzer 2026-11-14: Kampfstand dahinter schaut zur Front, der Verbindungsgraben fuehrt neben ihm vorbei zum Eingang
		TestTrue(TEXT("dahinter: Blick zur Front"), FVector::DotProduct(FRotator(0.f, Rear.Yaw, 0.f).Vector(), FrontAt(Line.Project(Rear.Location))) > 0.95f);
		TestTrue(TEXT("dahinter: hinter dem Graben"), FVector::DotProduct((Rear.Location - At(Line.Project(Rear.Location), 0.f)) * FVector(1.f, 1.f, 0.f),
			FrontAt(Line.Project(Rear.Location))) < -100.f);
		if (Rear.Connectors.Num() > 0)
		{
			const FVector Entrance = Rear.Location + FRotator(0.f, Rear.Yaw, 0.f).RotateVector(FVector(OpenMG->GetEntrance(), 0.f));
			float Nearest = TNumericLimits<float>::Max();
			for (const FMilLineSegment& Segment : Rear.Connectors)
			{
				Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist2D(Segment.Location, Entrance)));
			}
			TestTrue(FString::Printf(TEXT("dahinter: Verbindungsgraben endet am Eingang (%.0f cm)"), Nearest), Nearest < 120.f);
			TestTrue(TEXT("dahinter: Verbindungsgraben mit Knick (quer und laengs)"), Rear.Connectors.Num() >= 2);
		}

		// 5) Graben am Kampfstand besetzen: dessen Plaetze gehoeren zum Graben
		if (Engineering->GetStructures().IsValidIndex(Fp))
		{
			TArray<FMilUnitId> Second;
			for (int32 k = 0; k < 4; ++k)
			{
				Params.Location = Ground(At(SFp + (k - 1.5f) * 150.f, -500.f));
				Second.Add(Units->CreateUnit(*Rifleman, Params));
			}
			const FVector Next = Ground(At(SFp + 300.f, 0.f));
			TestEqual(TEXT("vier besetzen (Graben und Kampfstand)"), Engineering->StartOccupy(Second, Next, Blue, &Reason), 4);
			TestTrue(FString::Printf(TEXT("Kampfstand bekommt Soldaten (%d)"), Engineering->CountOccupants(Fp, false)), Engineering->CountOccupants(Fp, false) >= 1);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// GK-M5 (Spieltest 2026-11-14: "die Tunnel funktionieren nicht"): Enden rasten an einer frei gezeichneten Grabenlinie
// bzw. an einem Bunker ein, auch wenn daneben angesetzt; zwei Enden am selben Graben sind kein Tunnel; Durchgang mit Bewegen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTunnelSnapTest, "MilSim.Game.Integration.TunnelSnap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTunnelSnapTest::RunTest(const FString& Parameters)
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
		UMilCommandSubsystem* Commands = World ? World->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Description || !WorldSubsystem->GetTerrain() || !Engineering || !Units || !Simulation || !Commands)
		{
			return false;
		}
		auto Def = [Engineering](const TCHAR* Tag)
		{
			return Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false));
		};
		const UMilStructureDefinition* Shallow = Def(TEXT("TrenchShallow"));
		const UMilStructureDefinition* Bunker = Def(TEXT("Bunker"));
		const UMilStructureDefinition* Tunnel = Def(TEXT("Tunnel"));
		const UMilUnitDefinition* Rifleman = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Rifleman.DA_Unit_Rifleman"));
		if (!TestTrue(TEXT("Definitionen"), Shallow && Bunker && Tunnel && Rifleman))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		// trockener Platz, nicht dort, wo die anderen Grabentests bauen
		FVector2D C = Description->Center + FVector2D(0.f, -12000.f);
		const FVector2D Candidates[] = { { 0.f, -12000.f }, { 12000.f, 6000.f }, { -12000.f, -6000.f }, { -8000.f, 8000.f }, { 12000.f, -12000.f } };
		for (const FVector2D& Offset : Candidates)
		{
			bool bDry = true;
			for (float Dx = -4000.f; Dx <= 1500.f && bDry; Dx += 250.f)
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
		auto Ground = [Description](FVector P) { P.Z = Description->HeightAt(P); return P; };
		const FVector Focus = Ground(FVector(C, 0.f));
		// frei gezeichneter Graben laengs Y, Front nach +X; Bunker 25 m dahinter
		TArray<FVector> Points;
		for (int32 k = 0; k <= 18; ++k)
		{
			Points.Add(Ground(Focus + FVector(FMath::Sin(k * 0.4f) * 120.f + (k % 2 ? 20.f : -20.f), -1170.f + k * 130.f, 0.f)));
		}
		Engineering->PlaceFinishedLine(*Shallow, Points, Focus - FVector(3000.f, 0.f, 0.f), false, Blue);
		const MilSim::TrenchMesh::FLine& Line = *Engineering->GetTrenchLines().Last().Line;
		const FVector BunkerAt = Ground(Focus - FVector(2500.f, 0.f, 0.f));
		const int32 b = Engineering->PlaceFinishedStructure(*Bunker, BunkerAt, 0.f, Blue);

		// zwei Enden am selben Graben: kein Tunnel, mit Grund
		TArray<FMilLineSegment> Plan;
		const TArray<FVector> SameLine = { Points[3] + FVector(-200.f, 0.f, 0.f), Points[12] + FVector(-150.f, 0.f, 0.f) };
		Engineering->PlanStructureLine(*Tunnel, SameLine, Focus, false, Plan);
		TestTrue(TEXT("zweimal derselbe Graben: ungueltig"), !Plan.IsEmpty() && !Plan[0].bValid && Plan[0].Reason.Contains(TEXT("verschiedene")));
		TestTrue(TEXT("Vorschau nennt den Grund"), Engineering->DescribeTunnelLine(SameLine).Contains(TEXT("verschiedene")));

		// daneben angesetzt (2,5 m hinter der Grabenachse, 4 m vor dem Bunker): rastet ein, gueltig
		const FVector Start = Points[9] - FVector(250.f, 0.f, 0.f);
		const FVector End = BunkerAt + FVector(Bunker->HalfExtent.X + 400.f, 0.f, 0.f);
		const TArray<FVector> TunnelLine = { Start, End };
		Engineering->PlanStructureLine(*Tunnel, TunnelLine, Focus, false, Plan);
		TestTrue(TEXT("Graben - Bunker gueltig"), !Plan.IsEmpty() && Plan[0].bValid);
		TestTrue(FString::Printf(TEXT("Vorschau: %s"), *Engineering->DescribeTunnelLine(TunnelLine)), Engineering->DescribeTunnelLine(TunnelLine).Contains(TEXT(" nach ")));
		const int32 Before = Engineering->GetTunnels().Num();
		Engineering->PlaceFinishedLine(*Tunnel, TunnelLine, Focus, false, Blue);
		if (!TestEqual(TEXT("ein Tunnel dazu"), Engineering->GetTunnels().Num(), Before + 1))
		{
			return true;
		}
		const int32 t = Engineering->GetTunnels().Num() - 1;
		const FMilTunnelState& State = Engineering->GetTunnels()[t];
		TestTrue(TEXT("Ende A: Stueck der Grabenlinie"), Engineering->IsTrenchLinePiece(State.EndA));
		TestEqual(TEXT("Ende B: Bunker"), State.EndB, b);
		TestTrue(TEXT("Tunnel offen"), Engineering->IsTunnelOpen(t));
		if (!State.Path.IsEmpty())
		{
			const float SA = Line.Project(State.Path[0]);
			FVector2D Pos, Tg, F;
			float Scale;
			Line.Frame(SA, Pos, Tg, F, Scale);
			TestTrue(TEXT("Mundloch A auf der Grabenachse"), FVector2D::Distance(Pos, FVector2D(State.Path[0])) < 5.0);
		}

		// Durchgang: zwei Soldaten im Graben am Mundloch, Bewegen hinter den Bunker - durch den Tunnel
		TArray<FMilUnitId> Pair;
		for (int32 k = 0; k < 2; ++k)
		{
			FMilUnitSpawnParams Params;
			Params.Faction = Blue;
			Params.Location = State.Path.IsEmpty() ? Points[9] : State.Path[0] + FVector(0.f, k * 120.f, 0.f);
			Pair.Add(Units->CreateUnit(*Rifleman, Params));
		}
		Simulation->RunStepsImmediately(2);
		FMilCommandRequest Move;
		Move.IssuerFaction = Blue;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true;
		Move.Units = Pair;
		Move.TargetLocation = BunkerAt - FVector(600.f, 0.f, 0.f);
		Commands->SubmitRequest(Move);
		Simulation->RunStepsImmediately(20);
		int32 Entered = 0;
		for (const FMilUnitId Unit : Pair)
		{
			Entered += Engineering->IsInTunnel(Unit) ? 1 : 0;
		}
		TestEqual(TEXT("beide nehmen den Tunnel"), Entered, 2);
		for (int32 Step = 0; Step < 4000 && Engineering->NumTunnelTravelers() > 0; ++Step)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestEqual(TEXT("niemand mehr im Tunnel"), Engineering->NumTunnelTravelers(), 0);
		int32 Near = 0;
		for (const FMilUnitId Unit : Pair)
		{
			Near += FVector::Dist2D(Units->GetStore().FindTransform(Unit)->Location, BunkerAt) < 1500.f ? 1 : 0;
		}
		TestEqual(TEXT("am Bunker herausgekommen"), Near, 2);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
