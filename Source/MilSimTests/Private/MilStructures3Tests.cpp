#include "Misc/AutomationTest.h"
#include "MilBuildingLayout.h"
#include "MilCombatSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilStructureParts.h"
#include "MilStructureSlot.h"
#include "MilTestHelpers.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

// Kapitel S (Strukturen nutzbar und ansehnlich), S-M1: Zerlegung eines Gebaeudes in Platzhalter-Bauteile.
// Rein rechnend, ohne Welt: Wandstuecke lassen die Oeffnungen frei, jedes Geschoss hat eine Decke, das Dach sitzt oben,
// alles bleibt im Grundriss.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStructureParts3Test, "MilSim.Core.Structures3.Parts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	const UMilStructureDefinition* LoadBuilding3(const TCHAR* Name)
	{
		return LoadObject<UMilStructureDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Structures/%s.%s"), Name, Name));
	}
}

bool FMilStructureParts3Test::RunTest(const FString& Parameters)
{
	using namespace MilSim::Parts;

	// Bauwerke ohne Geschosse (Mauer, Hecke) bleiben der einfache Quader
	if (const UMilStructureDefinition* Hedge = LoadBuilding3(TEXT("DA_Terrain_Hedge")))
	{
		TArray<FPart> None;
		BuildBuilding(*Hedge, None);
		TestEqual(TEXT("Hecke hat keine Bauteile"), None.Num(), 0);
	}

	const TCHAR* Names[] = { TEXT("DA_Building_House"), TEXT("DA_Building_Apartment"), TEXT("DA_Building_Barn"), TEXT("DA_Building_Church") };
	for (const TCHAR* Name : Names)
	{
		const UMilStructureDefinition* Building = LoadBuilding3(Name);
		if (!TestNotNull(*FString::Printf(TEXT("Gebaeude %s geladen"), Name), Building))
		{
			continue;
		}
		TArray<FPart> Parts;
		BuildBuilding(*Building, Parts);
		const float Total = Building->GetTotalHeight();
		const FVector2D Half = Building->HalfExtent;

		int32 Walls = 0, Slabs = 0, Roofs = 0, Fills = 0, Inner = 0;
		int32 OutsideFootprint = 0, AboveRoof = 0, BelowGround = 0, Protruding = 0;
		for (const FPart& Part : Parts)
		{
			Walls += Part.Kind == EKind::Wall ? 1 : 0;
			Slabs += Part.Kind == EKind::FloorSlab ? 1 : 0;
			Roofs += Part.Kind == EKind::Roof ? 1 : 0;
			Fills += Part.Kind == EKind::Opening ? 1 : 0;
			Inner += Part.Kind == EKind::InnerWall ? 1 : 0;
			// Im Grundriss bleiben (Dachueberstand und Wandstaerke zugelassen)
			OutsideFootprint += (FMath::Abs(Part.Center.X) > Half.X + 60.f || FMath::Abs(Part.Center.Y) > Half.Y + 60.f) ? 1 : 0;
			AboveRoof += Part.Center.Z > Total + Half.Y + 10.f ? 1 : 0;
			BelowGround += Part.Center.Z < -1.f ? 1 : 0;
			// Nicht nur die Mitte, sondern die **gedrehte** Ausdehnung muss im Grundriss bleiben: die Darstellung
			// setzt Size im lokalen System und dreht sie mit Yaw (MilStructureActor::BuildParts). Trug ein Wandstueck
			// eine Groesse in Weltachsen *und* eine Drehung, lag es quer zur Wand und ragte heraus (Spieltest
			// 2026-11-03, "Balken aus den Waenden"). Geprueft werden die aufrechten Teile - Dach und Treppe sind
			// geneigt, ihre Ausdehnung ist hier nicht einfach zu rechnen.
			const bool bUpright = Part.Kind == EKind::Wall || Part.Kind == EKind::InnerWall || Part.Kind == EKind::Sill
				|| Part.Kind == EKind::Lintel || Part.Kind == EKind::Opening;
			if (bUpright)
			{
				const bool bTurned = FMath::Abs(FMath::Fmod(FMath::Abs(Part.Yaw) + 45.f, 180.f) - 135.f) < 45.f;
				const float ExtentX = (bTurned ? Part.Size.Y : Part.Size.X) * 0.5f;
				const float ExtentY = (bTurned ? Part.Size.X : Part.Size.Y) * 0.5f;
				Protruding += (FMath::Abs(Part.Center.X) + ExtentX > Half.X + 20.f
					|| FMath::Abs(Part.Center.Y) + ExtentY > Half.Y + 20.f) ? 1 : 0;
			}
		}
		AddInfo(FString::Printf(TEXT("%s (%d Geschosse, %.0f x %.0f m): %d Bauteile - %d Wand, %d Innenwand, %d Decke, %d Dach, %d Oeffnung"),
			Name, Building->Floors, Half.X / 50.f, Half.Y / 50.f, Parts.Num(), Walls, Inner, Slabs, Roofs, Fills));

		TestTrue(FString::Printf(TEXT("%s: Bauteile erzeugt"), Name), Parts.Num() > 8);
		TestEqual(FString::Printf(TEXT("%s: je Geschoss eine Decke"), Name), Slabs, Building->Floors);
		TestTrue(FString::Printf(TEXT("%s: Dach vorhanden"), Name), Roofs > 0);
		TestEqual(FString::Printf(TEXT("%s: nichts ausserhalb des Grundrisses"), Name), OutsideFootprint, 0);
		TestEqual(FString::Printf(TEXT("%s: nichts ueber dem Dach"), Name), AboveRoof, 0);
		TestEqual(FString::Printf(TEXT("%s: nichts unter dem Boden"), Name), BelowGround, 0);
		TestEqual(FString::Printf(TEXT("%s: kein Bauteil ragt aus der Wand"), Name), Protruding, 0);

		// Oeffnungen bleiben frei: an der Stelle einer Fenstermitte steht kein volles Wandstueck
		const FMilBuildingLayout& Layout = Building->GetLayout();
		int32 Checked = 0, Blocked = 0;
		for (const FMilBuildingOpening& Opening : Layout.Openings)
		{
			if (Opening.Kind != EMilSlotKind::Window || Opening.Floor != 0)
			{
				continue;
			}
			const float Z = WindowSill + WindowHeight * 0.5f;
			++Checked;
			for (const FPart& Part : Parts)
			{
				if (Part.Kind != EKind::Wall && Part.Kind != EKind::Sill && Part.Kind != EKind::Lintel)
				{
					continue;
				}
				const bool bInX = FMath::Abs(Part.Center.X - Opening.Position.X) < Part.Size.X * 0.5f - 1.f;
				const bool bInY = FMath::Abs(Part.Center.Y - Opening.Position.Y) < Part.Size.Y * 0.5f - 1.f;
				const bool bInZ = FMath::Abs(Part.Center.Z - Z) < Part.Size.Z * 0.5f - 1.f;
				if (bInX && bInY && bInZ)
				{
					++Blocked;
					break;
				}
			}
		}
		AddInfo(FString::Printf(TEXT("%s: %d Fenster im Erdgeschoss geprueft, %d zugemauert"), Name, Checked, Blocked));
		if (Checked > 0)
		{
			TestEqual(FString::Printf(TEXT("%s: Fenster bleiben frei"), Name), Blocked, 0);
			TestTrue(FString::Printf(TEXT("%s: Oeffnungen gefuellt (Scheibe/Tuerblatt)"), Name), Fills > 0);
		}

		// Innentueren bleiben frei (Spieltest 2026-11-03: "in den Gebaeuden fehlen Tueren"). Die Wegfindung geht
		// ueber `Layout.Doors`; an derselben Stelle darf in Durchgangshoehe keine Innenwand stehen.
		int32 DoorsChecked = 0, DoorsWalled = 0;
		for (const FMilBuildingDoor& Door : Layout.Doors)
		{
			if (Door.RoomB == INDEX_NONE || !Layout.Rooms.IsValidIndex(Door.RoomA) || Layout.Rooms[Door.RoomA].Floor != 0)
			{
				continue;	// Eingaenge stecken in der Aussenwand, obere Geschosse hier nicht
			}
			++DoorsChecked;
			const float Z = DoorHeight * 0.5f;
			for (const FPart& Part : Parts)
			{
				if (Part.Kind != EKind::InnerWall)
				{
					continue;
				}
				const bool bInX = FMath::Abs(Part.Center.X - Door.Position.X) < Part.Size.X * 0.5f - 1.f;
				const bool bInY = FMath::Abs(Part.Center.Y - Door.Position.Y) < Part.Size.Y * 0.5f - 1.f;
				const bool bInZ = FMath::Abs(Part.Center.Z - Z) < Part.Size.Z * 0.5f - 1.f;
				if (bInX && bInY && bInZ)
				{
					++DoorsWalled;
					break;
				}
			}
		}
		AddInfo(FString::Printf(TEXT("%s: %d Innentueren im Erdgeschoss geprueft, %d zugemauert"), Name, DoorsChecked, DoorsWalled));
		TestEqual(FString::Printf(TEXT("%s: Innentueren bleiben frei"), Name), DoorsWalled, 0);

		// Teileinsturz: nur die unteren Geschosse
		if (Building->Floors > 1)
		{
			TArray<FPart> Partial;
			BuildBuilding(*Building, Partial, 1);
			int32 Upper = 0;
			for (const FPart& Part : Partial)
			{
				Upper += Part.Floor > 1 ? 1 : 0;
			}
			TestTrue(FString::Printf(TEXT("%s: ein Geschoss hat weniger Bauteile"), Name), Partial.Num() < Parts.Num());
			TestEqual(FString::Printf(TEXT("%s: nichts oberhalb des stehenden Geschosses"), Name), Upper, 0);
		}
	}
	return true;
}


// S-M2: Oeffnungen wirken - durch ein Fenster geht die Sicht, die geschlossene Wand daneben sperrt; das Schussfeld
// eines Platzes begrenzt den Sektor.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOpenings3Test, "MilSim.Game.Integration.Structures3Openings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOpenings3Test::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	const FVector At(-6000.f, 0.f, 0.f);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, At]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		if (!World)
		{
			return false;
		}
		const UMilStructureDefinition* House = LoadBuilding3(TEXT("DA_Building_House"));
		if (!TestNotNull(TEXT("Wohnhaus geladen"), House))
		{
			return true;
		}
		const FTransform Transform(FRotator::ZeroRotator, At + FVector(0.f, 0.f, House->GetTotalHeight() * 0.5f));
		AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		Actor->Definition = House;
		Actor->FinishSpawning(Transform);

		// Ein Fenster im Erdgeschoss suchen und quer durch das Gebaeude schauen
		const FMilBuildingLayout& Layout = House->GetLayout();
		const FMilBuildingOpening* Window = Layout.Openings.FindByPredicate(
			[](const FMilBuildingOpening& O) { return O.Kind == EMilSlotKind::Window && O.Floor == 0; });
		if (!TestNotNull(TEXT("Fenster im Erdgeschoss"), Window))
		{
			return true;
		}
		const float Z = At.Z + MilSim::Parts::WindowSill + MilSim::Parts::WindowHeight * 0.5f;
		const FVector Centre(At.X + Window->Position.X, At.Y + Window->Position.Y, Z);
		TestTrue(TEXT("Punkt im Fenster wird als Oeffnung erkannt"), Actor->IsOpeningAt(Centre));
		// Zwei Meter neben dem Fenster steht Wand
		const FVector Beside = Centre + FVector(200.f, 0.f, 0.f);
		const FVector BesideY = Centre + FVector(0.f, 200.f, 0.f);
		TestFalse(TEXT("neben dem Fenster ist keine Oeffnung"), Actor->IsOpeningAt(Beside) && Actor->IsOpeningAt(BesideY));
		// Unter der Bruestung ist Wand
		TestFalse(TEXT("unter der Bruestung ist keine Oeffnung"),
			Actor->IsOpeningAt(FVector(Centre.X, Centre.Y, At.Z + 30.f)));

		// Schussfeld: Fensterplatz deckt einen Sektor, der Dachplatz nicht
		FMilStructureSlot WindowSlot;
		WindowSlot.Kind = EMilSlotKind::Window;
		FMilStructureSlot RoofSlot;
		RoofSlot.Kind = EMilSlotKind::Roof;
		TestTrue(TEXT("Fensterplatz hat ein Schussfeld"), WindowSlot.EffectiveFireArc() > 0.f);
		TestEqual(TEXT("Dachplatz ohne Sektor"), RoofSlot.EffectiveFireArc(), 0.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}


// S-M3: Zustand der Oeffnungen - verbarrikadiert sperrt, Mauerbruch oeffnet; Eindringen kostet Zeit
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBreach3Test, "MilSim.Game.Integration.Structures3Breach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBreach3Test::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	const FVector At(-6000.f, 0.f, 0.f);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, At]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		if (!World)
		{
			return false;
		}
		const UMilStructureDefinition* House = LoadBuilding3(TEXT("DA_Building_House"));
		if (!TestNotNull(TEXT("Wohnhaus geladen"), House))
		{
			return true;
		}
		const FTransform Transform(FRotator::ZeroRotator, At + FVector(0.f, 0.f, House->GetTotalHeight() * 0.5f));
		AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		Actor->Definition = House;
		Actor->FinishSpawning(Transform);

		const FMilBuildingLayout& Layout = House->GetLayout();
		const FMilBuildingOpening* Window = Layout.Openings.FindByPredicate(
			[](const FMilBuildingOpening& O) { return O.Kind == EMilSlotKind::Window && O.Floor == 0; });
		if (!TestNotNull(TEXT("Fenster im Erdgeschoss"), Window))
		{
			return true;
		}
		const int32 Index = Layout.Openings.IndexOfByPredicate(
			[Window](const FMilBuildingOpening& O) { return &O == Window; });
		const FVector Centre(At.X + Window->Position.X, At.Y + Window->Position.Y,
			At.Z + MilSim::Parts::WindowSill + MilSim::Parts::WindowHeight * 0.5f);

		TestTrue(TEXT("offenes Fenster laesst durch"), Actor->IsOpeningAt(Centre));
		Actor->SetOpeningState(Index, EMilOpeningState::Barricaded);
		TestFalse(TEXT("verbarrikadiert sperrt"), Actor->IsOpeningAt(Centre));
		Actor->SetOpeningState(Index, EMilOpeningState::Closed);
		TestFalse(TEXT("geschlossen sperrt"), Actor->IsOpeningAt(Centre));
		Actor->SetOpeningState(Index, EMilOpeningState::Open);
		TestTrue(TEXT("wieder offen"), Actor->IsOpeningAt(Centre));

		// Mauerbruch an einer geschlossenen Wandstelle: danach ist dort eine Luecke bis zum Boden
		const FVector Wall(At.X, At.Y - House->HalfExtent.Y, At.Z + 100.f);
		TestFalse(TEXT("Wand ist zu"), Actor->IsOpeningAt(Wall));
		const int32 Breach = Actor->AddBreach(Wall);
		TestTrue(TEXT("Mauerbruch angelegt"), Breach != INDEX_NONE && Actor->NumBreaches() == 1);
		TestTrue(TEXT("durch den Mauerbruch geht der Blick"), Actor->IsOpeningAt(Wall));
		TestTrue(TEXT("Mauerbruch reicht bis zum Boden"), Actor->IsOpeningAt(FVector(Wall.X, Wall.Y, At.Z + 20.f)));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}


// S-M4: Geschosse im Gefecht - Keller schuetzt gegen Steilfeuer, Obergeschosse schlechter, Dach gar nicht;
// Kellerplaetze liegen unter dem Erdgeschoss und haben kein Schussfeld.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFloors3Test, "MilSim.Core.Structures3.Floors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFloors3Test::RunTest(const FString& Parameters)
{
	// Schutzfaktor je Geschoss
	const float Basement = MilFloorProtectionFactor(EMilSlotKind::Basement, 0, 3);
	const float Ground = MilFloorProtectionFactor(EMilSlotKind::Interior, 0, 3);
	const float Upper = MilFloorProtectionFactor(EMilSlotKind::Window, 2, 3);
	const float Roof = MilFloorProtectionFactor(EMilSlotKind::Roof, 3, 3);
	AddInfo(FString::Printf(TEXT("Schadensfaktor: Keller %.2f, Erdgeschoss %.2f, 3. Geschoss %.2f, Dach %.2f"), Basement, Ground, Upper, Roof));
	TestTrue(TEXT("Keller schuetzt am besten"), Basement < Ground);
	TestTrue(TEXT("Obergeschoss schlechter als Erdgeschoss"), Upper > Ground);
	TestTrue(TEXT("Dach ohne Deckung"), Roof > Upper);

	const UMilStructureDefinition* House = LoadBuilding3(TEXT("DA_Building_House"));
	if (!TestNotNull(TEXT("Wohnhaus geladen"), House))
	{
		return false;
	}
	const FMilBuildingLayout& Layout = House->GetLayout();
	int32 Basements = 0;
	for (const FMilStructureSlot& Slot : Layout.Slots)
	{
		if (Slot.Kind == EMilSlotKind::Basement)
		{
			++Basements;
			TestEqual(TEXT("Kellerplatz ohne Schussfeld"), Slot.EffectiveFireArc(), 0.f);
			const FVector At = MilSim::Structure::SlotLocation(FVector::ZeroVector, 0.f, Slot, House->FloorHeight);
			TestTrue(TEXT("Kellerplatz liegt unter dem Erdgeschoss"), At.Z < 0.f);
		}
	}
	AddInfo(FString::Printf(TEXT("Kellerplaetze im Wohnhaus: %d"), Basements));
	TestTrue(TEXT("Wohnhaus hat einen Keller"), Basements > 0);

	// Ein Dachplatz hat Rundumsicht (kein Sektor)
	const FMilStructureSlot* RoofSlot = Layout.Slots.FindByPredicate([](const FMilStructureSlot& S) { return S.Kind == EMilSlotKind::Roof; });
	if (RoofSlot)
	{
		TestEqual(TEXT("Dachplatz ohne Sektor"), RoofSlot->EffectiveFireArc(), 0.f);
	}
	return true;
}


// S-M6/S-M7: Stellungen - Deckungssektor nach vorn, Platzhalterbauteile (Erdwall, Sandsaecke, Bunker mit Scharte),
// Graben als gedeckter Weg, Unterstand und Hoehle am Graben
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPositions3Test, "MilSim.Core.Structures3.Positions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPositions3Test::RunTest(const FString& Parameters)
{
	using namespace MilSim::Parts;
	auto Load = [](const TCHAR* Name)
	{
		return LoadObject<UMilStructureDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Structures/%s.%s"), Name, Name));
	};

	// Deckungssektor: Stellungen decken nach vorn, Hoehle und Gebaeude rundum
	const UMilStructureDefinition* Foxhole = Load(TEXT("DA_Structure_Foxhole"));
	const UMilStructureDefinition* Trench = Load(TEXT("DA_Structure_Trench"));
	const UMilStructureDefinition* Bunker = Load(TEXT("DA_Structure_Bunker"));
	const UMilStructureDefinition* Pit = Load(TEXT("DA_Structure_VehiclePit"));
	const UMilStructureDefinition* Dugout = Load(TEXT("DA_Structure_Dugout"));
	const UMilStructureDefinition* Cave = Load(TEXT("DA_Structure_Cave"));
	if (!TestTrue(TEXT("Stellungen geladen"), Foxhole && Trench && Bunker && Pit && Dugout && Cave))
	{
		return false;
	}
	TestTrue(TEXT("Schuetzenloch deckt nach vorn"), Foxhole->CoverSector > 0.f && Foxhole->CoverSector < 180.f);
	TestTrue(TEXT("Graben deckt nach vorn"), Trench->CoverSector > 0.f);
	TestTrue(TEXT("Fahrzeugstellung deckt nach vorn"), Pit->CoverSector > 0.f);
	TestEqual(TEXT("Hoehle schuetzt rundum"), Cave->CoverSector, 0.f);

	// Graben ist ein gedeckter Weg fuer Infanterie
	TestTrue(TEXT("Graben als Weg"), Trench->ObstacleNav == EMilObstacleNav::Trench);

	// Schutzwerte: Hoehle und Unterstand halten Steilfeuer besser als ein Schuetzenloch
	TestTrue(TEXT("Hoehle schuetzt gegen Steilfeuer am besten"),
		Cave->Protection.Indirect < Dugout->Protection.Indirect && Dugout->Protection.Indirect < Foxhole->Protection.Indirect);

	// Bauteile der Stellungen
	struct FCase { const UMilStructureDefinition* Definition; const TCHAR* Name; };
	const FCase Cases[] = { { Foxhole, TEXT("Schuetzenloch") }, { Trench, TEXT("Graben") }, { Bunker, TEXT("Bunker") },
		{ Pit, TEXT("Fahrzeugstellung") } };
	for (const FCase& Case : Cases)
	{
		TArray<FPart> Parts;
		BuildPosition(*Case.Definition, Parts);
		int32 Ramparts = 0, Embrasures = 0;
		for (const FPart& Part : Parts)
		{
			Ramparts += Part.Kind == EKind::Rampart ? 1 : 0;
			Embrasures += Part.Kind == EKind::Embrasure ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("%s: %d Bauteile, davon %d Wall/Sandsack, %d Scharte"), Case.Name, Parts.Num(), Ramparts, Embrasures));
		TestTrue(FString::Printf(TEXT("%s hat Bauteile"), Case.Name), Parts.Num() >= 4);
	}
	// Der Bunker hat eine Schiessscharte nach vorn
	TArray<FPart> BunkerParts;
	BuildPosition(*Bunker, BunkerParts);
	const FPart* Embrasure = BunkerParts.FindByPredicate([](const FPart& P) { return P.Kind == EKind::Embrasure; });
	if (TestNotNull(TEXT("Bunker hat eine Schiessscharte"), Embrasure))
	{
		TestTrue(TEXT("Scharte liegt vorn"), Embrasure->Center.X > 0.f);
	}
	// Gebaeude liefern hier nichts (die baut BuildBuilding)
	if (const UMilStructureDefinition* House = LoadBuilding3(TEXT("DA_Building_House")))
	{
		TArray<FPart> None;
		BuildPosition(*House, None);
		TestEqual(TEXT("Gebaeude ist keine Stellung"), None.Num(), 0);
	}
	return true;
}
