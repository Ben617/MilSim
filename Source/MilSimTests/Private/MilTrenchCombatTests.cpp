#include "Misc/AutomationTest.h"
#include "Algo/Reverse.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilSaveGame.h"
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

namespace MilTrenchCombatTest
{
	// trockener Platz auf der Talkarte (nicht dort, wo die anderen Grabentests bauen): Rechteck um den Platz
	FVector2D FindDry(const UMilWorldDescription& Description, TConstArrayView<FVector2D> Candidates, float Half)
	{
		for (const FVector2D& Offset : Candidates)
		{
			bool bDry = true;
			for (float Dx = -Half; Dx <= Half && bDry; Dx += 250.f)
			{
				for (float Dy = -Half; Dy <= Half && bDry; Dy += 250.f)
				{
					bDry = Description.WaterDepthAt(FVector(Description.Center + Offset + FVector2D(Dx, Dy), 0.f)) <= 0.f;
				}
			}
			if (bDry)
			{
				return Description.Center + Offset;
			}
		}
		return Description.Center + Candidates[0];
	}

	struct FTrenchScene
	{
		UWorld* World = nullptr;
		UMilEngineeringSubsystem* Engineering = nullptr;
		UMilUnitSubsystem* Units = nullptr;
		UMilSimulationSubsystem* Simulation = nullptr;
		UMilCommandSubsystem* Commands = nullptr;
		const UMilWorldDescription* Description = nullptr;

		bool Init()
		{
			World = AutomationCommon::GetAnyGameWorld();
			UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
			Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
			Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
			Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
			Commands = World ? World->GetSubsystem<UMilCommandSubsystem>() : nullptr;
			Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
			return Description && WorldSubsystem->GetTerrain() && Engineering && Units && Simulation && Commands;
		}

		FVector Ground(FVector P) const
		{
			P.Z = Description->HeightAt(P);
			return P;
		}

		FMilUnitId Spawn(const TCHAR* Name, const FGameplayTag& Faction, const FVector& At, const TCHAR* Role = nullptr) const
		{
			const UMilUnitDefinition* Def = LoadObject<UMilUnitDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Units/%s.%s"), Name, Name));
			if (!Def)
			{
				return FMilUnitId();
			}
			FMilUnitSpawnParams Params;
			Params.Faction = Faction;
			Params.Location = Ground(At);
			if (Role)
			{
				Params.Role = FGameplayTag::RequestGameplayTag(Role);	// Rolle kommt sonst aus der Gliederung
			}
			return Units->CreateUnit(*Def, Params);
		}

		// Graben laengs Y (geschlaengelt), Front nach +X; liefert den Linienindex
		int32 Trench(const UMilStructureDefinition& Def, const FVector& Focus, int32 Points, const FGameplayTag& Faction) const
		{
			TArray<FVector> P;
			for (int32 k = 0; k < Points; ++k)
			{
				P.Add(Ground(Focus + FVector(FMath::Sin(k * 0.4f) * 100.f, (k - (Points - 1) * 0.5f) * 130.f, 0.f)));
			}
			Engineering->PlaceFinishedLine(Def, P, Focus - FVector(3000.f, 0.f, 0.f), false, Faction);
			return Engineering->GetTrenchLines().Num() - 1;
		}

		FVector At(int32 Line, float S, float Lateral) const
		{
			FVector2D Pos, T, F;
			float Scale;
			Engineering->GetTrenchLines()[Line].Line->Frame(S, Pos, T, F, Scale);
			return Ground(FVector(Pos + F.GetSafeNormal() * Lateral, 0.f));
		}

		FVector FrontAt(int32 Line, float S) const
		{
			FVector2D Pos, T, F;
			float Scale;
			Engineering->GetTrenchLines()[Line].Line->Frame(S, Pos, T, F, Scale);
			return FVector(F.GetSafeNormal(), 0.f);
		}

		void Submit(const FGameplayTag& Type, const FGameplayTag& Faction, const TArray<FMilUnitId>& InUnits) const
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.bImmediate = true;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(2);
		}
	};
}

// GK-M2: Platzarten nach Rolle (MG-Platz, Beobachter, Schuetzenauftritt) mit ihrem Schussfeld; In Deckung (liegend, kein
// Schussfeld, besser geschuetzt), Feuerbereit, Front umkehren; die Befehle gibt es nur fuer Soldaten auf Grabenplaetzen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchPostsTest, "MilSim.Game.Integration.TrenchPosts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchPostsTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		using namespace MilTrenchCombatTest;
		FTrenchScene Sc;
		if (!Sc.Init())
		{
			return false;
		}
		const UMilStructureDefinition* Shallow = Sc.Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.TrenchShallow"), false));
		if (!TestNotNull(TEXT("flacher Graben"), Shallow))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector2D Candidates[] = { { 12000.f, -12000.f }, { -12000.f, 12000.f }, { 12000.f, 12000.f }, { -12000.f, -12000.f } };
		const FVector2D C = FindDry(*Sc.Description, Candidates, 1500.f);
		const int32 Line = Sc.Trench(*Shallow, FVector(C, 0.f), 17, Blue);
		const float Mid = Sc.Engineering->GetTrenchLines()[Line].Line->Length() * 0.5f;
		const FMilUnitId Leader = Sc.Spawn(TEXT("DA_Unit_Leader"), Blue, Sc.At(Line, Mid, -500.f), TEXT("MilSim.Role.Leader"));
		const FMilUnitId Gunner = Sc.Spawn(TEXT("DA_Unit_MachineGunner"), Blue, Sc.At(Line, Mid + 200.f, -500.f), TEXT("MilSim.Role.MachineGunner"));
		TArray<FMilUnitId> Squad = { Leader, Gunner };
		for (int32 k = 0; k < 3; ++k)
		{
			Squad.Add(Sc.Spawn(TEXT("DA_Unit_Rifleman"), Blue, Sc.At(Line, Mid - 200.f + k * 150.f, -600.f)));
		}
		if (!TestFalse(TEXT("Trupp erzeugt"), Squad.Contains(FMilUnitId())))
		{
			return true;
		}
		FGameplayTagContainer Before;
		Sc.Commands->GetAvailableCommands(Blue, Squad, {}, Before);
		TestFalse(TEXT("vor dem Besetzen kein In Deckung"), Before.HasTagExact(MilSimTags::Command_TrenchCover));
		TestEqual(TEXT("fuenf besetzen"), Sc.Engineering->StartOccupy(Squad, Sc.At(Line, Mid, 0.f), Blue), 5);
		for (int32 Step = 0; Step < 1600 && Sc.Engineering->CountTrenchOccupants(Line) < 5; ++Step)
		{
			Sc.Simulation->RunStepsImmediately(1);
		}
		Sc.Simulation->RunStepsImmediately(12);
		TestEqual(TEXT("alle am Platz"), Sc.Engineering->CountTrenchOccupants(Line), 5);
		EMilTrenchPost Kind = EMilTrenchPost::FireStep;
		bool bCover = false, bRear = false;
		TestTrue(TEXT("MG-Schuetze am MG-Platz"), Sc.Engineering->GetTrenchPostState(Gunner, Kind, bCover, bRear) && Kind == EMilTrenchPost::MG);
		TestTrue(TEXT("Fuehrer beobachtet"), Sc.Engineering->GetTrenchPostState(Leader, Kind, bCover, bRear) && Kind == EMilTrenchPost::Observer);
		TestTrue(TEXT("Schuetze am Schuetzenauftritt"), Sc.Engineering->GetTrenchPostState(Squad[2], Kind, bCover, bRear) && Kind == EMilTrenchPost::FireStep);
		const FMilUnitStore& Store = Sc.Units->GetStore();
		auto Arc = [&](FMilUnitId U)
		{
			const int32 i = Store.IndexOf(U);
			return Sc.Engineering->GetFireArcs().IsValidIndex(i) ? Sc.Engineering->GetFireArcs()[i].HalfAngle : -1.f;
		};
		TestTrue(FString::Printf(TEXT("MG-Platz: groesseres Schussfeld (%.0f > %.0f)"), Arc(Gunner), Arc(Squad[2])), Arc(Gunner) > Arc(Squad[2]) && Arc(Squad[2]) > 10.f);
		FGameplayTagContainer Available;
		Sc.Commands->GetAvailableCommands(Blue, Squad, {}, Available);
		TestTrue(TEXT("im Graben: In Deckung, Feuerbereit, Front umkehren, Abriegeln"), Available.HasTagExact(MilSimTags::Command_TrenchCover)
			&& Available.HasTagExact(MilSimTags::Command_TrenchReady) && Available.HasTagExact(MilSimTags::Command_TrenchReverse)
			&& Available.HasTagExact(MilSimTags::Command_TrenchBlock));

		// In Deckung: liegend, feuert nicht, besser geschuetzt (Feuer von vorn)
		const int32 r = Store.IndexOf(Squad[2]);
		const FVector Shooter = Store.GetTransforms()[r].Location + Sc.FrontAt(Line, Mid) * 20000.f;
		const float Open = Sc.Engineering->DamageFactor(r, EMilStructureThreat::Rifle, nullptr, &Shooter);
		Sc.Submit(MilSimTags::Command_TrenchCover, Blue, Squad);
		Sc.Simulation->RunStepsImmediately(12);
		TestTrue(TEXT("in Deckung"), Sc.Engineering->GetTrenchPostState(Squad[2], Kind, bCover, bRear) && bCover);
		TestTrue(TEXT("liegt"), Store.GetPostures()[r].Current == MilSimTags::Posture_Prone);
		TestTrue(TEXT("kein Schussfeld"), Arc(Squad[2]) < 1.f);
		const float Covered = Sc.Engineering->DamageFactor(r, EMilStructureThreat::Rifle, nullptr, &Shooter);
		TestTrue(FString::Printf(TEXT("besser geschuetzt (%.2f -> %.2f)"), Open, Covered), Covered < Open * 0.5f);
		TestTrue(TEXT("Anzeige nennt den Platz"), Sc.Engineering->DescribeTrenchPost(Squad[2]).Contains(TEXT("in Deckung")));
		// Feuerbereit
		Sc.Submit(MilSimTags::Command_TrenchReady, Blue, Squad);
		Sc.Simulation->RunStepsImmediately(12);
		TestTrue(TEXT("feuerbereit: kniet wieder"), Store.GetPostures()[r].Current == MilSimTags::Posture_Kneeling);
		TestTrue(TEXT("feuerbereit: Schussfeld wieder offen"), Arc(Squad[2]) > 10.f);
		// Front umkehren: an die Rueckwand, Blick nach hinten
		Sc.Submit(MilSimTags::Command_TrenchReverse, Blue, Squad);
		Sc.Simulation->RunStepsImmediately(12);
		FVector Post;
		float Yaw = 0.f;
		Sc.Engineering->GetTrenchPost(Squad[2], Post, Yaw);
		const float S = Sc.Engineering->GetTrenchLines()[Line].Line->Project(Store.GetTransforms()[r].Location);
		TestTrue(TEXT("umgekehrt: Blick nach hinten"), FVector::DotProduct(FRotator(0.f, Yaw, 0.f).Vector(), Sc.FrontAt(Line, S)) < -0.9f);
		TestTrue(TEXT("umgekehrt: an der Rueckwand"),
			FVector::DotProduct((Store.GetTransforms()[r].Location - Sc.At(Line, S, 0.f)) * FVector(1.f, 1.f, 0.f), Sc.FrontAt(Line, S)) < -10.f);
		TestEqual(TEXT("umgekehrt: weiter auf der Sohle"), Sc.Engineering->GetFloorDropOfUnit(r, Store.GetTransforms()[r].Location), Shallow->DigDepth, 1.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// GK-M3: Grabenkampf abschnittsweise. Roter Graben (vier Abschnitte), vier rote Schuetzen im ersten Teil; acht blaue
// stuermen (Graben besetzen auf einen gegnerischen Graben). Die Angreifer brechen ein, werfen Handgranaten, kaempfen
// Abschnitt fuer Abschnitt; eroberte Abschnitte gehoeren Blau. Abriegeln: blaue Verteidiger geben ihren Abschnitt auf.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchAssaultTest, "MilSim.Game.Integration.TrenchAssault",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchAssaultTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		using namespace MilTrenchCombatTest;
		FTrenchScene Sc;
		if (!Sc.Init())
		{
			return false;
		}
		const UMilStructureDefinition* Shallow = Sc.Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.TrenchShallow"), false));
		if (!TestNotNull(TEXT("flacher Graben"), Shallow))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const FVector2D Candidates[] = { { -12000.f, 12000.f }, { 12000.f, 12000.f }, { -12000.f, -12000.f }, { 12000.f, -12000.f } };
		const FVector2D C = FindDry(*Sc.Description, Candidates, 2500.f);
		const int32 Line = Sc.Trench(*Shallow, FVector(C, 0.f), 29, Red);	// ~37 m: vier Abschnitte
		const MilSim::TrenchMesh::FLine& L = *Sc.Engineering->GetTrenchLines()[Line].Line;
		TestTrue(FString::Printf(TEXT("mehrere Abschnitte (%.0f m)"), L.Length() / 100.f), L.Length() > 2.5f * UMilEngineeringSubsystem::TrenchSectionLength);
		TestTrue(TEXT("Graben gehoert Rot"), Sc.Engineering->GetTrenchSectionOwner(Line, 500.f) == Red);

		// vier rote Verteidiger im ersten Teil
		TArray<FMilUnitId> Defenders;
		for (int32 k = 0; k < 4; ++k)
		{
			Defenders.Add(Sc.Spawn(TEXT("DA_Unit_Rifleman"), Red, Sc.At(Line, 600.f + k * 150.f, -400.f)));
		}
		TestEqual(TEXT("Rot besetzt den eigenen Graben"), Sc.Engineering->StartOccupy(Defenders, Sc.At(Line, 900.f, 0.f), Red), 4);
		for (int32 Step = 0; Step < 1600 && Sc.Engineering->CountTrenchOccupants(Line) < 4; ++Step)
		{
			Sc.Simulation->RunStepsImmediately(1);
		}
		// acht blaue Angreifer vor dem Graben
		TArray<FMilUnitId> Attackers;
		for (int32 k = 0; k < 8; ++k)
		{
			Attackers.Add(Sc.Spawn(TEXT("DA_Unit_Rifleman"), Blue, Sc.At(Line, 300.f + k * 120.f, 900.f)));
		}
		const FVector Entry = Sc.At(Line, 500.f, 0.f);
		const int32 Piece = Sc.Engineering->FindOccupiableAt(Entry);
		TestTrue(TEXT("roter Graben ist fuer Blau ein gegnerischer Graben"), Sc.Engineering->IsEnemyTrench(Piece, Entry, Blue));
		TestEqual(TEXT("Blau stuermt (Graben besetzen auf gegnerischen Graben)"), Sc.Engineering->StartOccupy(Attackers, Entry, Blue), 8);
		TestEqual(TEXT("ein Grabenkampf"), Sc.Engineering->NumTrenchAssaults(), 1);
		for (int32 Step = 0; Step < 6000 && Sc.Engineering->NumTrenchAssaults() > 0; ++Step)
		{
			Sc.Simulation->RunStepsImmediately(1);
		}
		TestEqual(TEXT("Grabenkampf beendet"), Sc.Engineering->NumTrenchAssaults(), 0);
		const FMilUnitStore& Store = Sc.Units->GetStore();
		int32 RedActiveInTrench = 0, BlueActive = 0;
		for (const FMilUnitId U : Defenders)
		{
			RedActiveInTrench += Store.CanAct(U) && Sc.Engineering->HasTrenchPost(U) ? 1 : 0;
		}
		for (const FMilUnitId U : Attackers)
		{
			BlueActive += Store.CanAct(U) ? 1 : 0;
		}
		int32 BlueSections = 0;
		for (float S = 500.f; S < L.Length(); S += UMilEngineeringSubsystem::TrenchSectionLength)
		{
			BlueSections += Sc.Engineering->GetTrenchSectionOwner(Line, S) == Blue ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("Blau aktiv %d von 8, Rot noch im Graben %d, blaue Abschnitte %d"), BlueActive, RedActiveInTrench, BlueSections));
		TestEqual(TEXT("kein roter Verteidiger mehr im Graben"), RedActiveInTrench, 0);
		TestTrue(TEXT("Einbruchsabschnitt gehoert Blau"), Sc.Engineering->GetTrenchSectionOwner(Line, 500.f) == Blue);
		TestTrue(TEXT("Angreifer halten den Graben"), BlueActive > 0 && Sc.Engineering->CountTrenchOccupants(Line, false) > 0);

		// Abriegeln: blaue Verteidiger auf einem eigenen Abschnitt, Rot stuermt ihn
		TArray<FMilUnitId> Holders;
		for (const FMilUnitId U : Attackers)
		{
			if (Store.CanAct(U) && Sc.Engineering->HasTrenchPost(U) && Holders.Num() < 2)
			{
				Holders.Add(U);
			}
		}
		if (TestTrue(TEXT("blaue Grabenbesatzung"), !Holders.IsEmpty()))
		{
			// die uebrigen raeumen den Graben, damit im Nachbarabschnitt Platz ist
			TArray<FMilUnitId> Others = Attackers.FilterByPredicate([&](FMilUnitId U) { return !Holders.Contains(U) && Store.CanAct(U); });
			FMilCommandRequest Away;
			Away.IssuerFaction = Blue;
			Away.CommandType = MilSimTags::Command_Move;
			Away.bImmediate = true;
			Away.Units = Others;
			Away.TargetLocation = Sc.At(Line, 500.f, -2500.f);
			Sc.Commands->SubmitRequest(Away);
			Sc.Simulation->RunStepsImmediately(3);
			FVector Post;
			float Yaw = 0.f;
			Sc.Engineering->GetTrenchPost(Holders[0], Post, Yaw);
			const int32 Before = Sc.Engineering->TrenchSectionAt(Line, L.Project(Post));
			TArray<FMilUnitId> RedAssault;
			RedAssault.Add(Sc.Spawn(TEXT("DA_Unit_Rifleman"), Red, Post + FVector(800.f, 0.f, 0.f)));
			Sc.Engineering->StartTrenchAssault(RedAssault, Sc.Engineering->FindTrenchPieceAt(Post), Post, Red);
			FString Reason;
			const int32 Moved = Sc.Engineering->StartTrenchBlock(Holders, &Reason);
			TestTrue(FString::Printf(TEXT("abgeriegelt (%s)"), *Reason), Moved > 0);
			if (Moved > 0)
			{
				Sc.Engineering->GetTrenchPost(Holders[0], Post, Yaw);
				TestTrue(TEXT("im naechsten Abschnitt"), Sc.Engineering->TrenchSectionAt(Line, L.Project(Post)) != Before);
			}
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Spieltest 2026-11-14: Front frei gezeichneter Graeben (lauter Eckstuecke) haengt von den Bauenden ab, nicht von der
// Zeichenrichtung; Tunnel zwischen zwei nahen Graeben (6 m) verbindet beide (nicht zweimal derselbe)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchFrontTunnelTest, "MilSim.Game.Integration.TrenchFrontTunnel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchFrontTunnelTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		using namespace MilTrenchCombatTest;
		FTrenchScene Sc;
		if (!Sc.Init())
		{
			return false;
		}
		auto Def = [&Sc](const TCHAR* Tag)
		{
			return Sc.Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false));
		};
		const UMilStructureDefinition* Shallow = Def(TEXT("TrenchShallow"));
		const UMilStructureDefinition* Deep = Def(TEXT("TrenchDeep"));
		const UMilStructureDefinition* Tunnel = Def(TEXT("Tunnel"));
		if (!TestTrue(TEXT("Definitionen"), Shallow && Deep && Tunnel))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector2D Candidates[] = { { 0.f, 12000.f }, { 12000.f, 0.f }, { -12000.f, 0.f }, { 6000.f, 14000.f } };
		const FVector2D C = FindDry(*Sc.Description, Candidates, 2500.f);
		const FVector Focus = Sc.Ground(FVector(C, 0.f));
		auto Freehand = [&](float X, bool bReverse)
		{
			TArray<FVector> P;
			for (int32 k = 0; k <= 16; ++k)
			{
				P.Add(Sc.Ground(Focus + FVector(X + FMath::Sin(k * 0.5f) * 60.f, -1040.f + k * 130.f, 0.f)));
			}
			if (bReverse)
			{
				Algo::Reverse(P);
			}
			return P;
		};
		// beide Zeichenrichtungen, Bauende hinten (-X): Front jeweils nach +X; Bauende vorn: Front nach -X
		const struct { float X; bool bReverse; float FromX; float Expected; } Cases[] = {
			{ -1500.f, false, -4500.f, 1.f }, { -1500.f, true, -4500.f, 1.f }, { 1500.f, false, 4500.f, -1.f }, { 1500.f, true, 4500.f, -1.f } };
		TArray<int32> Lines;
		for (const auto& Case : Cases)
		{
			const TArray<FVector> P = Freehand(Case.X + (Lines.Num() % 2) * 600.f, Case.bReverse);
			Sc.Engineering->PlaceFinishedLine(*Shallow, P, Focus + FVector(Case.FromX, 0.f, 0.f), false, Blue);
			const int32 Line = Sc.Engineering->GetTrenchLines().Num() - 1;
			Lines.Add(Line);
			const float S = Sc.Engineering->GetTrenchLines()[Line].Line->Length() * 0.5f;
			TestTrue(FString::Printf(TEXT("Front von den Bauenden weg (Linie %d, %s gezeichnet)"), Line, Case.bReverse ? TEXT("rueckwaerts") : TEXT("vorwaerts")),
				Sc.FrontAt(Line, S).X * Case.Expected > 0.7f);
		}
		// Tunnel zwischen den beiden nahen Graeben links (6 m auseinander): beide Enden an verschiedenen Linien
		const FVector From = Sc.At(Lines[0], 900.f, 100.f);
		const FVector To = Sc.At(Lines[1], 900.f, -100.f);
		const TArray<FVector> TunnelLine = { From, To };
		TArray<FMilLineSegment> Plan;
		Sc.Engineering->PlanStructureLine(*Tunnel, TunnelLine, From, false, Plan);
		TestTrue(FString::Printf(TEXT("Tunnel zwischen nahen Graeben gueltig (%s)"), Plan.IsEmpty() ? TEXT("leer") : *Plan[0].Reason),
			!Plan.IsEmpty() && Plan[0].bValid);
		const int32 Before = Sc.Engineering->GetTunnels().Num();
		Sc.Engineering->PlaceFinishedLine(*Tunnel, TunnelLine, From, false, Blue);
		if (TestEqual(TEXT("Tunnel gesetzt"), Sc.Engineering->GetTunnels().Num(), Before + 1))
		{
			const FMilTunnelState& State = Sc.Engineering->GetTunnels().Last();
			TestTrue(TEXT("Enden an zwei verschiedenen Graeben"), Sc.Engineering->IsTrenchLinePiece(State.EndA) && Sc.Engineering->IsTrenchLinePiece(State.EndB)
				&& Sc.Engineering->GetStructures()[State.EndA].TrenchLine != Sc.Engineering->GetStructures()[State.EndB].TrenchLine);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Abrundung GK (Benutzer 2026-11-14): Graeben vollstaendig speichern (Grabenplaetze mit Art/Deckung/Front, Besitz der
// Abschnitte) und die KI nutzt eigene Graeben - ein roter Trupp ohne Feindkontakt besetzt den Graben neben sich.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchSaveAITest, "MilSim.Game.Integration.TrenchSaveAI",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchSaveAITest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		using namespace MilTrenchCombatTest;
		FTrenchScene Sc;
		if (!Sc.Init())
		{
			return false;
		}
		const UMilStructureDefinition* Shallow = Sc.Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.TrenchShallow"), false));
		UMilOrganizationSubsystem* Orgs = Sc.World->GetSubsystem<UMilOrganizationSubsystem>();
		const UMilOrgTemplate* Fireteam = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Fireteam.DA_Org_Fireteam"));
		if (!TestTrue(TEXT("Graben, Gliederung, Vorlage"), Shallow && Orgs && Fireteam))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const FVector2D Candidates[] = { { 6000.f, 14000.f }, { -6000.f, 14000.f }, { 14000.f, 6000.f }, { -14000.f, -6000.f } };
		const FVector2D C = FindDry(*Sc.Description, Candidates, 2500.f);

		// 1) Speichern und Laden: blauer Graben, Trupp auf Plaetzen (einer in Deckung, einer umgekehrt), ein Abschnitt rot
		const int32 Line = Sc.Trench(*Shallow, FVector(C, 0.f) - FVector(0.f, 1200.f, 0.f), 17, Blue);
		const float Mid = Sc.Engineering->GetTrenchLines()[Line].Line->Length() * 0.5f;
		TArray<FMilUnitId> Squad;
		for (int32 k = 0; k < 3; ++k)
		{
			Squad.Add(Sc.Spawn(TEXT("DA_Unit_Rifleman"), Blue, Sc.At(Line, Mid - 150.f + k * 150.f, -500.f)));
		}
		Sc.Engineering->StartOccupy(Squad, Sc.At(Line, Mid, 0.f), Blue);
		for (int32 Step = 0; Step < 1600 && Sc.Engineering->CountTrenchOccupants(Line) < 3; ++Step)
		{
			Sc.Simulation->RunStepsImmediately(1);
		}
		Sc.Engineering->SetTrenchCover({ Squad[0] }, true);
		Sc.Engineering->ReverseTrenchFront({ Squad[1] });
		TArray<FMilSavedStructure> Saved;
		TArray<FMilSavedMinefield> Fields;
		TArray<FMilSavedIED> IEDs;
		TArray<FMilSavedTrenchPost> Posts;
		TArray<FMilSavedTrenchAssault> Assaults;
		Sc.Engineering->CaptureState(Saved, Fields, IEDs);
		Sc.Engineering->CaptureTrenchState(Posts, Assaults);
		TestEqual(TEXT("drei Grabenplaetze gespeichert"), Posts.Num(), 3);
		Sc.Engineering->RestoreState(Saved, Fields, IEDs);
		Sc.Engineering->RestoreTrenchState(Posts, Assaults);
		TestEqual(TEXT("geladen: drei Grabenplaetze"), Sc.Engineering->NumTrenchPosts(), 3);
		EMilTrenchPost Kind = EMilTrenchPost::FireStep;
		bool bCover = false, bRear = false;
		TestTrue(TEXT("geladen: in Deckung"), Sc.Engineering->GetTrenchPostState(Squad[0], Kind, bCover, bRear) && bCover);
		TestTrue(TEXT("geladen: Front umgekehrt"), Sc.Engineering->GetTrenchPostState(Squad[1], Kind, bCover, bRear) && bRear);
		int32 NewLine = INDEX_NONE;
		for (int32 l = 0; l < Sc.Engineering->GetTrenchLines().Num(); ++l)
		{
			if (Sc.Engineering->GetTrenchLines()[l].Line->Project(Sc.At(Line, Mid, 0.f)) > 0.f
				&& FVector::Dist2D(Sc.At(l, Sc.Engineering->GetTrenchLines()[l].Line->Project(Sc.At(Line, Mid, 0.f)), 0.f), Sc.At(Line, Mid, 0.f)) < 10.f)
			{
				NewLine = l;
			}
		}
		TestTrue(TEXT("geladen: Abschnitte gehoeren weiter Blau"), NewLine != INDEX_NONE && Sc.Engineering->GetTrenchSectionOwner(NewLine, Mid) == Blue);

		// 2) KI: roter Feuertrupp ohne Feindkontakt neben einem roten Graben besetzt ihn
		const int32 RedLine = Sc.Trench(*Shallow, FVector(C, 0.f) + FVector(0.f, 1500.f, 0.f), 17, Red);
		const float RedMid = Sc.Engineering->GetTrenchLines()[RedLine].Line->Length() * 0.5f;
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Fireteam, Red, FTransform(FRotator::ZeroRotator, Sc.At(RedLine, RedMid, -1500.f)), 250.f);
		TestTrue(TEXT("roter Feuertrupp"), Team.IsValid());
		MilTest::SetAIEnabled(true);
		for (int32 Step = 0; Step < 2400 && Sc.Engineering->CountTrenchOccupants(RedLine, false) == 0; ++Step)
		{
			Sc.Simulation->RunStepsImmediately(1);
		}
		MilTest::SetAIEnabled(false);
		TestTrue(FString::Printf(TEXT("KI besetzt den eigenen Graben (%d)"), Sc.Engineering->CountTrenchOccupants(RedLine, false)),
			Sc.Engineering->CountTrenchOccupants(RedLine, false) > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
