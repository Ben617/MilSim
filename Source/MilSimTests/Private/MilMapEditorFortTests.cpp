#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilEngineeringSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldGenerator.h"
#include "MilWorldSubsystem.h"
#include "MilPreparedPositions.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel KE (KE-M4): Befestigungen aus dem Karteneditor. Karte mit Graben (Blau, Linie), Kampfstand (Blau),
// Bunker (Rot), Panzersperre (neutral) und Minenfeld (Rot) -> Gefecht startet -> alle Bauwerke stehen fertig, die
// Seite wird zur Fraktion der Aufstellung, der Bunker ist besetzbar, das Minenfeld kennt nur Rot.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMapEditorFortBattleTest, "MilSim.Game.Integration.MapEditorFort",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace MilMapEditorFortTest
{
	// Punkt an Land nahe Near, mit 30 m trockenem Umfeld (die erzeugte Welt hat Wasser nicht an festen Stellen)
	bool FindLand(const UMilWorldDescription& World, const FVector2D& Near, FVector2D& Out)
	{
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		double Best = TNumericLimits<double>::Max();
		bool bFound = false;
		const FVector2D Size = World.HeightField.SizeCm();
		for (double X = -Size.X * 0.4; X <= Size.X * 0.4; X += 2000.0)
		{
			for (double Y = -Size.Y * 0.4; Y <= Size.Y * 0.4; Y += 2000.0)
			{
				const FVector2D At = World.Center + FVector2D(X, Y);
				bool bDry = true;
				for (const FVector2D Offset : { FVector2D(0, 0), FVector2D(3000, 0), FVector2D(-3000, 0), FVector2D(0, 3000), FVector2D(0, -3000) })
				{
					bDry &= World.SurfaceAt(FVector(At.X + Offset.X, At.Y + Offset.Y, 0.f)) != Water;
				}
				const double Distance = FVector2D::Distance(At, Near);
				if (bDry && Distance < Best)
				{
					Best = Distance;
					Out = At;
					bFound = true;
				}
			}
		}
		return bFound;
	}
}

bool FMilMapEditorFortBattleTest::RunTest(const FString& Parameters)
{
	using namespace MilMapEditorFortTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilWorldSubsystem* WorldSubsystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Scenario || !WorldSubsystem || !Engineering || !Instance)
		{
			return false;
		}
		auto Load = [](const TCHAR* Name)
		{
			return LoadObject<UMilStructureDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Structures/DA_Structure_%s.DA_Structure_%s"), Name, Name));
		};
		UMilStructureDefinition* Trench = Load(TEXT("TrenchShallow"));
		UMilStructureDefinition* FightPos = Load(TEXT("FightPosMGWood"));
		UMilStructureDefinition* Bunker = Load(TEXT("Bunker"));
		UMilStructureDefinition* TankTrap = Load(TEXT("TankTrap"));
		if (!TestTrue(TEXT("Definitionen geladen"), Trench && FightPos && Bunker && TankTrap))
		{
			return true;
		}
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(Settings->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World.Seed = 556;
		Setup.World.SizeMetersX = 1500.f;
		Setup.World.SizeMetersY = 1500.f;
		Setup.World.SettlementsPerSqKm = 0.f;
		Setup.Options.bPlacementPhase = false;
		FMilScenarioForce Force;
		Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad");
		Setup.Sides[0].Forces = { Force };
		Setup.Sides[1].Forces = { Force };

		UMilWorldDescription* Edited = NewObject<UMilWorldDescription>(Instance);
		UMilWorldGenerator::GenerateWorld(Edited, MilSim::Scenario::MakeGenParams(Setup.World));
		const FMilWorldZone* BlueZone = Edited->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 0; });
		const FMilWorldZone* RedZone = Edited->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 1; });
		FVector2D BlueAt = FVector2D::ZeroVector, RedAt = FVector2D::ZeroVector, MidAt = FVector2D::ZeroVector;
		if (!TestTrue(TEXT("Land fuer die Befestigungen"), BlueZone && RedZone && FindLand(*Edited, BlueZone->Center, BlueAt)
			&& FindLand(*Edited, RedZone->Center, RedAt) && FindLand(*Edited, (BlueZone->Center + RedZone->Center) * 0.5, MidAt)))
		{
			return true;
		}
		const FVector2D Forward = (RedAt - BlueAt).GetSafeNormal();
		const FVector2D Across = Forward.GetRotated(90.0);
		Edited->AddFortification(Trench, { BlueAt - Across * 1500.0, BlueAt + Across * 1500.0 }, 0.f, 0);
		const FVector2D FightAt = BlueAt + Forward * 1500.0;
		Edited->AddFortification(FightPos, { FightAt }, 0.f, 0);
		Edited->AddFortification(Bunker, { RedAt }, 180.f, 1);
		Edited->AddFortification(TankTrap, { MidAt }, 0.f, -1);
		const FVector2D MineAt = RedAt - Forward * 4000.0;
		Edited->AddMinefield(1, MineAt, FVector2D(2000.0, 800.0), 0.f, 30);
		Instance->SetEditedWorld(Edited);

		const int32 MinefieldsBefore = Engineering->GetMinefields().Num();
		FString Error;
		const bool bBuilt = Scenario->BuildScenario(Setup, &Error);
		Instance->SetEditedWorld(nullptr);
		if (!TestTrue(FString::Printf(TEXT("Gefecht mit Befestigungen aufgebaut (%s)"), *Error), bBuilt))
		{
			return true;
		}
		// Je Definition: Anzahl, Fraktion, fertig
		auto Count = [Engineering](const UMilStructureDefinition* Definition, const FGameplayTag& Faction, int32& OutUnfinished)
		{
			int32 N = 0;
			OutUnfinished = 0;
			for (const FMilStructureState& S : Engineering->GetStructures())
			{
				if (S.Definition == Definition && S.Faction == Faction)
				{
					++N;
					OutUnfinished += S.BuildProgress < 1.f ? 1 : 0;
				}
			}
			return N;
		};
		int32 Unfinished = 0;
		const int32 TrenchPieces = Count(Trench, Blue, Unfinished);
		AddInfo(FString::Printf(TEXT("KE-M4: %d Bauwerke, Graben %d Abschnitte"), Engineering->GetStructures().Num(), TrenchPieces));
		TestTrue(TEXT("Graben (Blau) als Linie mit mehreren Abschnitten, fertig"), TrenchPieces >= 5 && Unfinished == 0);
		TestEqual(TEXT("Kampfstand (Blau)"), Count(FightPos, Blue, Unfinished), 1);
		TestEqual(TEXT("Kampfstand ohne Bauzeit"), Unfinished, 0);
		TestEqual(TEXT("Bunker (Rot)"), Count(Bunker, Red, Unfinished), 1);
		TestEqual(TEXT("Bunker ohne Bauzeit"), Unfinished, 0);
		TestEqual(TEXT("Panzersperre neutral"), Count(TankTrap, FGameplayTag(), Unfinished), 1);
		TestEqual(TEXT("keine blaue Panzersperre"), Count(TankTrap, Blue, Unfinished), 0);
		// Bunker besetzbar
		const FVector BunkerGround(RedAt.X, RedAt.Y, WorldSubsystem->GetHeightAt(FVector(RedAt.X, RedAt.Y, 0.f)));
		const int32 Occupiable = Engineering->FindOccupiableAt(BunkerGround, 300.f);
		TestTrue(TEXT("Bunker besetzbar"), Occupiable != INDEX_NONE && Engineering->GetStructures()[Occupiable].Definition == Bunker);
		// Minenfeld: Rot, nur Rot kennt es
		if (TestEqual(TEXT("ein Minenfeld dazu"), Engineering->GetMinefields().Num(), MinefieldsBefore + 1))
		{
			const int32 Index = Engineering->GetMinefields().Num() - 1;
			const FMilMinefieldState& Field = Engineering->GetMinefields()[Index];
			TestTrue(TEXT("Minenfeld Rot mit 30 Minen"), Field.Faction == Red && Field.Mines == 30);
			TestTrue(TEXT("Rot kennt das Feld"), Engineering->IsMinefieldKnownBy(Index, Red));
			TestFalse(TEXT("Blau kennt das Feld nicht"), Engineering->IsMinefieldKnownBy(Index, Blue));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}


// KE-M5: Szenario-Einstellung "vorbereitete Stellungen". Blau leicht, Rot stark auf einer erzeugten Welt: die Anlagen
// stehen fertig, gehoeren der Seite und liegen in ihrem Aufstellungsraum.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPreparedPositionsBattleTest, "MilSim.Game.Integration.PreparedPositions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPreparedPositionsBattleTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Scenario || !Engineering || !Instance)
		{
			return false;
		}
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(Settings->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World.Seed = 557;
		Setup.World.SizeMetersX = 1500.f;
		Setup.World.SizeMetersY = 1500.f;
		Setup.World.SettlementsPerSqKm = 0.f;
		Setup.Options.bPlacementPhase = false;
		Setup.Sides[0].PreparedPositions = EMilPreparedPositions::Light;
		Setup.Sides[1].PreparedPositions = EMilPreparedPositions::Strong;
		FMilScenarioForce Force;
		Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad");
		Setup.Sides[0].Forces = { Force };
		Setup.Sides[1].Forces = { Force };
		Instance->SetEditedWorld(nullptr);
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), Scenario->BuildScenario(Setup, &Error)))
		{
			return true;
		}
		const UMilStructureDefinition* Trench = Settings->PreparedTrench.LoadSynchronous();
		const UMilStructureDefinition* FightPos = Settings->PreparedFightPosition.LoadSynchronous();
		const UMilStructureDefinition* Dugout = Settings->PreparedDugout.LoadSynchronous();
		const UMilStructureDefinition* Wire = Settings->PreparedObstacle.LoadSynchronous();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FGameplayTag Faction = Side == 0 ? Blue : Red;
			const FMilDeploymentZone* Zone = Scenario->FindZone(Side);
			if (!TestNotNull(TEXT("Aufstellungsraum"), Zone))
			{
				continue;
			}
			int32 Trenches = 0, Fights = 0, Dugouts = 0, Wires = 0, Outside = 0, Unfinished = 0;
			for (const FMilStructureState& S : Engineering->GetStructures())
			{
				if (S.Faction != Faction || !S.Definition)
				{
					continue;
				}
				const bool bKit = S.Definition == Trench || S.Definition == FightPos || S.Definition == Dugout || S.Definition == Wire;
				Trenches += S.Definition == Trench ? 1 : 0;
				Fights += S.Definition == FightPos ? 1 : 0;
				Dugouts += S.Definition == Dugout ? 1 : 0;
				Wires += S.Definition == Wire ? 1 : 0;
				if (bKit)
				{
					// Raum im eigenen System, 10 m Rand fuer die Ausdehnung der Bauwerke
					const FVector2D Local = (FVector2D(S.Location) - Zone->Center).GetRotated(-Zone->FacingYaw);
					Outside += FMath::Abs(Local.X) > Zone->HalfExtent.X + 1000.0 || FMath::Abs(Local.Y) > Zone->HalfExtent.Y + 1000.0 ? 1 : 0;
					Unfinished += S.BuildProgress < 1.f ? 1 : 0;
				}
			}
			const MilSim::Prepared::FCounts Counts = MilSim::Prepared::CountsFor(Side == 0 ? 1 : 3);
			AddInfo(FString::Printf(TEXT("KE-M5 Seite %d: Graben %d Abschnitte, %d Kampfstaende, %d Unterstaende, Draht %d Abschnitte"), Side, Trenches, Fights, Dugouts, Wires));
			TestTrue(FString::Printf(TEXT("Seite %d: Graben"), Side), Trenches >= 5);
			TestEqual(FString::Printf(TEXT("Seite %d: Kampfstaende"), Side), Fights, Counts.FightPositions);
			TestEqual(FString::Printf(TEXT("Seite %d: Unterstaende"), Side), Dugouts, Counts.Dugouts);
			TestEqual(FString::Printf(TEXT("Seite %d: Draht nur bei stark"), Side), Wires > 0, Counts.bObstacle);
			TestEqual(FString::Printf(TEXT("Seite %d: alles im eigenen Raum"), Side), Outside, 0);
			TestEqual(FString::Printf(TEXT("Seite %d: alles fertig"), Side), Unfinished, 0);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}


// KE-M6: Befestigen in der Aufstellungsphase. Blau hat 150 Bau-Punkte, Rot (KI, Verteidigen) 400.
// - Blau setzt einen Kampfstand dort, wo sein Trupp steht: Budget sinkt um die Kosten, ausserhalb des Raums und ueber
//   dem Budget wird abgelehnt.
// - Mit "Gefecht beginnen" baut Rot selbst (Stufe nach Budget) und besetzt; der blaue Trupp (Spieler) geht NICHT von
//   selbst hinein (Spieltest 2026-11-16: Besetzen nur auf ausdruecklichen Befehl).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPlacementFortifyTest, "MilSim.Game.Integration.PlacementFortify",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPlacementFortifyTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	struct FState { int32 FightIndex = INDEX_NONE; TArray<FMilUnitId> Squad; };
	const TSharedRef<FState> State = MakeShared<FState>();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Scenario || !Engineering || !Orgs || !Units || !Instance)
		{
			return false;
		}
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(Settings->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World.Seed = 558;
		Setup.World.SizeMetersX = 1500.f;
		Setup.World.SizeMetersY = 1500.f;
		Setup.World.SettlementsPerSqKm = 0.f;
		Setup.Options.bPlacementPhase = true;
		Setup.Sides[0].FortificationPoints = 150;
		Setup.Sides[1].FortificationPoints = 400;
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Defend;
		FMilScenarioForce Force;
		Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad");
		Force.bMounted = false;
		Setup.Sides[0].Forces = { Force };
		Setup.Sides[1].Forces = { Force, Force };
		Instance->SetEditedWorld(nullptr);
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), Scenario->BuildScenario(Setup, &Error))
			|| !TestTrue(TEXT("Aufstellungsphase"), Scenario->IsPlacementPhase()))
		{
			return true;
		}
		TestEqual(TEXT("Budget Blau"), Scenario->GetFortBudget(0), 150.f);
		const UMilStructureDefinition* FightPos = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Structure_FightPosRifleOpen.DA_Structure_FightPosRifleOpen"));
		const UMilStructureDefinition* Trench = Settings->PreparedTrench.LoadSynchronous();
		if (!TestTrue(TEXT("Definitionen"), FightPos && Trench) || !TestTrue(TEXT("blauer Trupp"), !Scenario->GetSideOrgs(0).IsEmpty()))
		{
			return true;
		}
		Orgs->GetModel().CollectUnitsRecursive(Scenario->GetSideOrgs(0)[0], State->Squad);
		FVector Centroid;
		Units->GetStore().ComputeCentroid(State->Squad, Centroid);
		const FMilDeploymentZone* Zone = Scenario->FindZone(0);
		const FMilDeploymentZone* RedZone = Scenario->FindZone(1);
		FString Reason;
		float Cost = 0.f;
		// ausserhalb des eigenen Raums: abgelehnt, Budget unveraendert
		TestFalse(TEXT("im gegnerischen Raum abgelehnt"), Scenario->PlaceFortification(0, *FightPos, { FVector(RedZone->Center, 0.f) }, 0.f, &Reason));
		TestEqual(TEXT("Budget unveraendert"), Scenario->GetFortBudget(0), 150.f);
		// zu teuer: Graben ueber die ganze Raumbreite
		const FVector2D Across = FVector2D(0.0, 1.0).GetRotated(Zone->FacingYaw);
		const TArray<FVector> Long = { FVector(Zone->Center - Across * (Zone->HalfExtent.Y * 0.95), 0.f), FVector(Zone->Center + Across * (Zone->HalfExtent.Y * 0.95), 0.f) };
		const bool bLong = Scenario->PlaceFortification(0, *Trench, Long, 0.f, &Reason, &Cost);
		AddInfo(FString::Printf(TEXT("KE-M6: Graben ueber %.0f m kostet %.0f Bau-Punkte (%s)"), Zone->HalfExtent.Y * 1.9 / 100.0, Cost, bLong ? TEXT("gesetzt") : *Reason));
		TestTrue(TEXT("Graben kostet nach Laenge"), Cost > UMilScenarioSubsystem::FortCost(*Trench));
		if (Cost > 150.f)
		{
			TestFalse(TEXT("zu teurer Graben abgelehnt"), bLong);
		}
		const float Before = Scenario->GetFortBudget(0);
		// Kampfstand dort, wo der Trupp steht
		const bool bPlaced = Scenario->PlaceFortification(0, *FightPos, { Centroid }, Zone->FacingYaw, &Reason, &Cost);
		if (!TestTrue(FString::Printf(TEXT("Kampfstand am Trupp gesetzt (%s)"), *Reason), bPlaced))
		{
			return true;
		}
		TestEqual(TEXT("Budget um die Kosten gesunken"), Scenario->GetFortBudget(0), Before - Cost, 0.01f);
		TestEqual(TEXT("Kosten = Bauarbeit in Soldatenminuten"), Cost, UMilScenarioSubsystem::FortCost(*FightPos));
		for (int32 s = Engineering->GetStructures().Num() - 1; s >= 0; --s)
		{
			if (Engineering->GetStructures()[s].Definition == FightPos)
			{
				State->FightIndex = s;
				break;
			}
		}
		const int32 RedBefore = Engineering->GetStructures().Num();
		Scenario->EndPlacementPhase();
		int32 Red = 0;
		const FGameplayTag RedFaction = Setup.Sides[1].Faction;
		for (int32 s = RedBefore; s < Engineering->GetStructures().Num(); ++s)
		{
			Red += Engineering->GetStructures()[s].Faction == RedFaction ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("KE-M6: Rot baut beim Start %d Bauwerke, Rest %.0f Bau-Punkte"), Red, Scenario->GetFortBudget(1)));
		TestTrue(TEXT("Rot baut selbst"), Red > 0 && Scenario->GetFortBudget(1) < 400.f);
		W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(400);	// 20 s: hinlaufen und besetzen
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		if (Engineering && State->FightIndex != INDEX_NONE)
		{
			const int32 Occupants = Engineering->CountOccupants(State->FightIndex, false);
			AddInfo(FString::Printf(TEXT("KE-M6: %d Soldaten im Kampfstand"), Occupants));
			TestEqual(TEXT("der Trupp des Spielers besetzt seinen Kampfstand nicht von selbst"), Occupants, 0);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
