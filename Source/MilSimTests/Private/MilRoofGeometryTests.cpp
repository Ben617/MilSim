#include "Misc/AutomationTest.h"
#include "MilContextCommand.h"
#include "MilGameplayTags.h"
#include "MilEngineeringSubsystem.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilMinimapSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilStructure.h"
#include "MilStructureParts.h"
#include "MilTestHelpers.h"
#include "MilWorldDescription.h"
#include "MilWorldGenerator.h"
#include "MilWorldSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest-Korrektur (Benutzer 2026-10-27): "Die Schraegdaecher haben noch den falschen Winkel, sie sehen aus
// wie ein V." Ein Satteldach muss in der Mitte am hoechsten sein (First) und zu beiden Seiten abfallen
// (Traufe). Geprueft wird nicht der Rollwinkel als Zahl, sondern die **gedrehte Geometrie**: Die Kanten der
// beiden Platten werden mit demselben FRotator gedreht, den die Darstellung benutzt
// (AMilStructureActor: FRotator(Pitch, Yaw, Roll)), und dann verglichen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoofGeometryTest, "MilSim.Core.RoofGeometry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilRoofGeometryTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Parts;

	// Kleines, niedriges Gebaeude -> Satteldach
	UMilStructureDefinition* Definition = NewObject<UMilStructureDefinition>();
	Definition->Floors = 1;
	Definition->HalfExtent = FVector2D(400.f, 300.f);
	Definition->Height = 300.f;

	TArray<FPart> Parts;
	BuildBuilding(*Definition, Parts);

	TArray<const FPart*> Roofs;
	for (const FPart& Part : Parts)
	{
		if (Part.Kind == EKind::Roof)
		{
			Roofs.Add(&Part);
		}
	}
	if (!TestEqual(TEXT("Satteldach aus zwei Platten"), Roofs.Num(), 2))
	{
		return false;
	}

	for (const FPart* Roof : Roofs)
	{
		// Innere und aeussere Kante der Platte im eigenen Rahmen: halbe Laenge in Y nach innen bzw. aussen
		const float HalfY = Roof->Size.Y * 0.5f;
		const float TowardCentre = Roof->Center.Y > 0.f ? -HalfY : HalfY;	// zur Gebaeudemitte hin
		const FRotator Rotation(Roof->Pitch, Roof->Yaw, Roof->Roll);
		const FVector Inner = Roof->Center + Rotation.RotateVector(FVector(0.f, TowardCentre, 0.f));
		const FVector Outer = Roof->Center + Rotation.RotateVector(FVector(0.f, -TowardCentre, 0.f));
		AddInfo(FString::Printf(TEXT("Dachplatte bei Y=%.0f: innen Z=%.0f, aussen Z=%.0f (Roll %.1f Grad)"),
			Roof->Center.Y, Inner.Z, Outer.Z, Roof->Roll));
		TestTrue(FString::Printf(TEXT("First liegt hoeher als die Traufe (innen %.0f > aussen %.0f)"), Inner.Z, Outer.Z),
			Inner.Z > Outer.Z);
		// Und die innere Kante liegt tatsaechlich naeher an der Gebaeudemitte
		TestTrue(TEXT("die hohe Kante zeigt zur Mitte"), FMath::Abs(Inner.Y) < FMath::Abs(Outer.Y));
	}

	// Beide Platten treffen sich auf derselben Hoehe - sonst klafft der First auseinander
	const FRotator R0(Roofs[0]->Pitch, Roofs[0]->Yaw, Roofs[0]->Roll);
	const FRotator R1(Roofs[1]->Pitch, Roofs[1]->Yaw, Roofs[1]->Roll);
	const float Half0 = Roofs[0]->Size.Y * 0.5f;
	const float Half1 = Roofs[1]->Size.Y * 0.5f;
	const FVector Ridge0 = Roofs[0]->Center + R0.RotateVector(FVector(0.f, Roofs[0]->Center.Y > 0.f ? -Half0 : Half0, 0.f));
	const FVector Ridge1 = Roofs[1]->Center + R1.RotateVector(FVector(0.f, Roofs[1]->Center.Y > 0.f ? -Half1 : Half1, 0.f));
	AddInfo(FString::Printf(TEXT("First: Platte A Z=%.0f Y=%.0f, Platte B Z=%.0f Y=%.0f"),
		Ridge0.Z, Ridge0.Y, Ridge1.Z, Ridge1.Y));
	TestTrue(TEXT("beide Platten treffen sich auf gleicher Hoehe"), FMath::IsNearlyEqual(Ridge0.Z, Ridge1.Z, 5.f));
	TestTrue(TEXT("und ueber der Mitte"), FMath::Abs(Ridge0.Y) < 60.f && FMath::Abs(Ridge1.Y) < 60.f);

	// Flachdach: breites oder hohes Gebaeude bekommt eine waagerechte Platte
	UMilStructureDefinition* Block = NewObject<UMilStructureDefinition>();
	Block->Floors = 4;
	Block->HalfExtent = FVector2D(1200.f, 1000.f);
	Block->Height = 1200.f;
	TArray<FPart> BlockParts;
	BuildBuilding(*Block, BlockParts);
	int32 FlatRoofs = 0;
	for (const FPart& Part : BlockParts)
	{
		if (Part.Kind == EKind::Roof)
		{
			++FlatRoofs;
			TestTrue(TEXT("Flachdach ist nicht geneigt"), FMath::IsNearlyZero(Part.Roll) && FMath::IsNearlyZero(Part.Pitch));
		}
	}
	TestEqual(TEXT("Flachdach aus einer Platte"), FlatRoofs, 1);
	return true;
}

// Spieltest-Korrektur (Benutzer 2026-10-27): "Gebaeude werden von Soldaten nicht richtig erkannt."
// Ursache: Der Weltbauer hat die Gebaeude mit SpawnActor erzeugt und die Definition erst danach gesetzt -
// BeginPlay lief da schon und meldete das Gebaeude ohne Definition nicht beim Pioniersubsystem an. Damit
// war es fuer die Simulation nicht vorhanden: keine Deckung, kein Schutz, kein Besetzen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldStructuresRegisteredTest, "MilSim.Game.Integration.WorldStructuresRegistered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldStructuresRegisteredTest::RunTest(const FString& Parameters)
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
		UMilWorldSubsystem* WorldSystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!WorldSystem || !Engineering || !Instance)
		{
			return false;
		}
		// Welt mit Ortschaften erzeugen
		FMilWorldGenSetup Setup;
		Setup.Seed = 1234;
		Setup.SizeMetersX = 3000.f;
		Setup.SizeMetersY = 3000.f;
		Setup.SettlementsPerSqKm = 2.f;	// genug Ortschaften, damit auch Gebaeude mit Geschossen entstehen
		UMilWorldDescription* World = NewObject<UMilWorldDescription>(Instance);
		UMilWorldGenerator::GenerateWorld(World, MilSim::Scenario::MakeGenParams(Setup));
		const int32 Planned = World->Structures.Num();
		if (!TestTrue(FString::Printf(TEXT("die erzeugte Welt hat Gebaeude (%d)"), Planned), Planned > 5))
		{
			return true;
		}
		const int32 KnownBefore = Engineering->GetStructures().Num();
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt gebaut (%s)"), *Reason), WorldSystem->Build(World, &Reason)))
		{
			return true;
		}
		const int32 Known = Engineering->GetStructures().Num() - KnownBefore;
		AddInfo(FString::Printf(TEXT("Welt: %d Bauwerke geplant, %d gebaut, %d beim Pioniersubsystem angemeldet"),
			Planned, WorldSystem->NumBuiltStructures(), Known));
		TestEqual(TEXT("alle gebauten Bauwerke sind angemeldet"), Known, WorldSystem->NumBuiltStructures());
		TestTrue(TEXT("und es sind die der Welt"), Known >= Planned);

		// Ein angemeldetes Gebaeude hat seine Definition - nur dann wirkt es als Deckung und Schutz
		int32 WithDefinition = 0, WithSlots = 0, WithFloors = 0;
		FString Example;
		for (const FMilStructureState& State : Engineering->GetStructures())
		{
			WithDefinition += State.Definition != nullptr ? 1 : 0;
			WithSlots += State.Definition && State.Definition->GetSlots().Num() > 0 ? 1 : 0;
			if (State.Definition && State.Definition->Floors > 0)
			{
				++WithFloors;
				if (Example.IsEmpty())
				{
					Example = FString::Printf(TEXT("%s: %d Geschosse, %d Plaetze"), *State.Definition->GetName(),
						State.Definition->Floors, State.Definition->GetSlots().Num());
				}
			}
		}
		AddInfo(FString::Printf(TEXT("%d Bauwerke mit Geschossen; Beispiel %s"), WithFloors, Example.IsEmpty() ? TEXT("-") : *Example));
		TMap<FString, int32> ByType;
		for (const FMilStructureState& State : Engineering->GetStructures())
		{
			if (State.Definition) { ByType.FindOrAdd(State.Definition->GetName()) += 1; }
		}
		FString Types;
		for (const TPair<FString, int32>& Pair : ByType) { Types += FString::Printf(TEXT("%s x%d  "), *Pair.Key, Pair.Value); }
		AddInfo(FString::Printf(TEXT("Arten: %s"), *Types));
		AddInfo(FString::Printf(TEXT("%d Bauwerke mit Definition, davon %d mit Plaetzen zum Besetzen"), WithDefinition, WithSlots));
		TestEqual(TEXT("jedes angemeldete Bauwerk hat seine Definition"), WithDefinition, Engineering->GetStructures().Num());
		// Und sie sind zu besetzen: Die Plaetze kommen aus dem Grundriss, auch wenn im Asset keine stehen.
		// Ohne sie koennte kein Soldat hinein, obwohl der Generator Fenster und Tueren kennt.
		TestTrue(FString::Printf(TEXT("die Gebaeude haben Plaetze zum Besetzen (%d von %d)"), WithSlots, WithDefinition),
			WithSlots > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Spieltest-Korrektur (Benutzer 2026-10-27): "Die Minimap ist nicht auf die Spielfeldgroesse angepasst, der
// aeussere Bereich sind nur verzogene Farben." Der Ausschnitt kam aus den Navmesh-Volumen, die groesser oder
// kleiner sein koennen als die Karte. Jetzt gibt die Weltbeschreibung die Groesse vor.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMinimapBoundsTest, "MilSim.Game.Integration.MinimapBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilMinimapBoundsTest::RunTest(const FString& Parameters)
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
		UMilWorldSubsystem* WorldSystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilMinimapSubsystem* Minimap = W ? W->GetSubsystem<UMilMinimapSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!WorldSystem || !Minimap || !Instance)
		{
			return false;
		}
		// Ausschnitt einmal berechnen lassen, bevor die Welt steht - danach muss er sich anpassen
		Minimap->GetWorldBounds();

		FMilWorldGenSetup Setup;
		Setup.Seed = 77;
		Setup.SizeMetersX = 2000.f;
		Setup.SizeMetersY = 1200.f;	// bewusst nicht quadratisch
		UMilWorldDescription* World = NewObject<UMilWorldDescription>(Instance);
		UMilWorldGenerator::GenerateWorld(World, MilSim::Scenario::MakeGenParams(Setup));
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt gebaut (%s)"), *Reason), WorldSystem->Build(World, &Reason)))
		{
			return true;
		}

		const FBox2D Bounds = Minimap->GetWorldBounds();
		const FVector2D Expected = World->HeightField.SizeCm();
		const FVector2D Got = Bounds.GetSize();
		AddInfo(FString::Printf(TEXT("Karte %.0f x %.0f m, Minimap-Ausschnitt %.0f x %.0f m"),
			Expected.X / 100.f, Expected.Y / 100.f, Got.X / 100.f, Got.Y / 100.f));
		TestTrue(TEXT("der Ausschnitt ist gueltig"), Bounds.bIsValid);
		TestTrue(FString::Printf(TEXT("Breite passt (%.0f statt %.0f)"), Got.X, Expected.X),
			FMath::IsNearlyEqual(Got.X, Expected.X, 100.f));
		TestTrue(FString::Printf(TEXT("Hoehe passt (%.0f statt %.0f)"), Got.Y, Expected.Y),
			FMath::IsNearlyEqual(Got.Y, Expected.Y, 100.f));
		// Nicht quadratisch: Der Ausschnitt darf das Seitenverhaeltnis nicht verzerren
		TestTrue(TEXT("das Seitenverhaeltnis stimmt"),
			FMath::IsNearlyEqual(Got.X / Got.Y, Expected.X / Expected.Y, 0.02f));
		// Und er liegt ueber der Karte, nicht daneben
		const FVector2D Origin = World->OriginCm();
		TestTrue(TEXT("der Ausschnitt liegt auf der Karte"),
			FMath::IsNearlyEqual(Bounds.Min.X, Origin.X, 100.f) && FMath::IsNearlyEqual(Bounds.Min.Y, Origin.Y, 100.f));

		// Das Untergrundbild muss zum Ausschnitt passen - sonst liegt ein verzerrtes Bild ueber der richtigen
		// Flaeche, und am Rand erscheinen gestreckte Farben.
		if (UTexture2D* Surface = Minimap->GetSurfaceTexture())
		{
			const float ImageRatio = static_cast<float>(Surface->GetSizeX()) / FMath::Max(Surface->GetSizeY(), 1);
			// Das Bild ist in Kartenkoordinaten gedreht (Norden oben): Breite folgt Y, Hoehe folgt X
			const float MapRatio = static_cast<float>(Expected.Y / Expected.X);
			AddInfo(FString::Printf(TEXT("Untergrundbild %d x %d (Verhaeltnis %.2f), Karte %.2f"),
				Surface->GetSizeX(), Surface->GetSizeY(), ImageRatio, MapRatio));
			TestTrue(TEXT("das Bild hat das Seitenverhaeltnis der Karte"), FMath::IsNearlyEqual(ImageRatio, MapRatio, 0.08f));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Spieltest 2026-11-02: "Ortschaft immer noch nicht erkannt." Die Bauwerke sind seit der letzten Korrektur
// angemeldet und haben Plaetze - aber kommen die Soldaten auch hinein? Dieser Test geht den ganzen Weg:
// Welt erzeugen, ein Gebaeude der Ortschaft suchen, eine Gruppe davor stellen, besetzen lassen und nachsehen,
// ob sie drin ist.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSettlementOccupyTest, "MilSim.Game.Integration.SettlementOccupy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSettlementOccupyTest::RunTest(const FString& Parameters)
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
		UMilWorldSubsystem* WorldSystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!WorldSystem || !Engineering || !Orgs || !Units || !Simulation || !Instance)
		{
			return false;
		}
		FMilWorldGenSetup Setup;
		Setup.Seed = 1234;
		Setup.SizeMetersX = 3000.f;
		Setup.SizeMetersY = 3000.f;
		Setup.SettlementsPerSqKm = 2.f;
		UMilWorldDescription* World = NewObject<UMilWorldDescription>(Instance);
		UMilWorldGenerator::GenerateWorld(World, MilSim::Scenario::MakeGenParams(Setup));
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt gebaut (%s)"), *Reason), WorldSystem->Build(World, &Reason)))
		{
			return true;
		}

		// Ein Gebaeude der Ortschaft suchen (Geschosse, Plaetze)
		int32 Building = INDEX_NONE;
		for (int32 s = 0; s < Engineering->GetStructures().Num(); ++s)
		{
			const FMilStructureState& State = Engineering->GetStructures()[s];
			if (State.Definition && State.Definition->Floors > 0 && State.Definition->GetSlots().Num() > 0)
			{
				Building = s;
				break;
			}
		}
		if (!TestTrue(TEXT("die Ortschaft hat ein Gebaeude mit Plaetzen"), Building != INDEX_NONE))
		{
			return true;
		}
		const FMilStructureState& Target = Engineering->GetStructures()[Building];
		const FVector BuildingAt = Target.Location;
		AddInfo(FString::Printf(TEXT("Gebaeude %s bei %s, %d Geschosse, %d Plaetze"),
			*Target.Definition->GetName(), *BuildingAt.ToCompactString(),
			Target.Definition->Floors, Target.Definition->GetSlots().Num()));

		// Wird es am eigenen Ort gefunden? Das ist die Frage, die "erkannt" ausmacht.
		TestEqual(TEXT("das Gebaeude wird an seinem Ort gefunden"), Engineering->FindBuildingAt(BuildingAt), Building);

		// Eine Gruppe daneben aufstellen und besetzen lassen
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector Outside = BuildingAt + FVector(Target.Definition->HalfExtent.X + 800.f, 0.f, 0.f);
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, Outside), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Gruppe steht"), SquadUnits.Num() > 4))
		{
			return true;
		}
		FString OccupyReason;
		const int32 Assigned = Engineering->StartOccupy(SquadUnits, BuildingAt, Blue, &OccupyReason);
		AddInfo(FString::Printf(TEXT("Besetzen: %d Soldaten eingeteilt (%s)"), Assigned, *OccupyReason));
		TestTrue(FString::Printf(TEXT("Soldaten werden eingeteilt (%s)"), *OccupyReason), Assigned > 0);

		// Hineingehen lassen und nachsehen
		for (int32 i = 0; i < 600; ++i)	// 30 s
		{
			Simulation->RunStepsImmediately(1);
		}
		int32 InBuilding = 0;
		for (const FMilUnitId Unit : SquadUnits)
		{
			const int32 Index = Units->GetStore().IndexOf(Unit);
			if (Index != INDEX_NONE)
			{
				InBuilding += Engineering->GetStructureOfUnit(Index) == Building ? 1 : 0;
			}
		}
		const int32 Inside = Engineering->CountOccupants(Building, true);
		AddInfo(FString::Printf(TEXT("Nach 30 s: %d von %d Soldaten im Gebaeude, %d dem Gebaeude zugeordnet"),
			Inside, SquadUnits.Num(), InBuilding));
		TestTrue(FString::Printf(TEXT("Soldaten sind im Gebaeude (%d)"), Inside), Inside > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Spieltest 2026-11-02: Ein Klick auf ein Haus muss es besetzen, nicht die Soldaten an die Wand schicken.
// Geprueft wird die Zuordnung Kontextziel -> Befehl als reine Funktion.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBuildingContextTest, "MilSim.Core.BuildingContext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilBuildingContextTest::RunTest(const FString& Parameters)
{
	FMilContextInput Input;
	Input.Target = EMilContextTarget::Building;
	const FMilContextResult Plain = MilSim::Context::Resolve(Input);
	TestTrue(TEXT("ein Gebaeude ist ein gueltiges Ziel"), Plain.bValid);
	TestTrue(TEXT("Klick besetzt das Gebaeude"), Plain.CommandType == MilSimTags::Command_Occupy);
	TestTrue(TEXT("und es wird benannt"), FString(Plain.DisplayName).Contains(TEXT("besetzen")));

	Input.bCtrl = true;
	const FMilContextResult WithCtrl = MilSim::Context::Resolve(Input);
	TestTrue(TEXT("Strg nimmt das Gebaeude im Haeuserkampf"), WithCtrl.CommandType == MilSimTags::Command_ClearBuilding);

	Input.bCtrl = false;
	Input.bShift = true;
	const FMilContextResult WithShift = MilSim::Context::Resolve(Input);
	TestTrue(TEXT("Shift geht nur hin"), WithShift.CommandType == MilSimTags::Command_Move);

	// Der Boden bleibt, wie er war - die Aenderung darf den gewohnten Klick nicht verbiegen
	FMilContextInput Ground;
	Ground.Target = EMilContextTarget::Ground;
	TestTrue(TEXT("Boden bleibt Bewegen"), MilSim::Context::Resolve(Ground).CommandType == MilSimTags::Command_Move);
	return true;
}

// Spieltest 2026-11-02: "Die Fahrzeuge umgehen das Gewaesser immer noch nicht." Die vorige Korrektur liess
// den Weg am Ufer enden - das Fahrzeug fuhr nicht mehr hinein, aber es fuhr auch nicht herum. Jetzt sucht
// PlanAroundWater einen Weg um das Wasser, und nur wenn es keinen gibt, bleibt das Ufer.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleWaterDetourTest, "MilSim.Game.Integration.VehicleWaterDetour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleWaterDetourTest::RunTest(const FString& Parameters)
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
		UMilWorldSubsystem* WorldSystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilVehicleMovementSubsystem* Movement = W ? W->GetSubsystem<UMilVehicleMovementSubsystem>() : nullptr;
		UMilSurfaceSubsystem* Surfaces = W ? W->GetSubsystem<UMilSurfaceSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!WorldSystem || !Movement || !Surfaces || !Instance)
		{
			return false;
		}
		// Welt mit Fluss, aber ohne Furten: So muss das Fahrzeug wirklich herumfahren.
		FMilWorldGenSetup Setup;
		Setup.Seed = 2026;
		Setup.SizeMetersX = 2000.f;
		Setup.SizeMetersY = 2000.f;
		UMilWorldDescription* World = NewObject<UMilWorldDescription>(Instance);
		UMilWorldGenerator::GenerateWorld(World, MilSim::Scenario::MakeGenParams(Setup));
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt gebaut (%s)"), *Reason), WorldSystem->Build(World, &Reason)))
		{
			return true;
		}
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		if (!TestTrue(TEXT("die Karte hat Wasser"), Water.IsValid() && Surfaces->HasVolumeWith(Water)))
		{
			return true;
		}

		// Eine Wasserzelle suchen und beiderseits davon Start und Ziel setzen (quer ueber das Gewaesser)
		const FVector2D Origin = World->OriginCm();
		const FVector2D Size = World->HeightField.SizeCm();
		FVector WaterAt = FVector::ZeroVector;
		bool bFound = false;
		for (int32 Step = 0; Step < 4000 && !bFound; ++Step)
		{
			const float U = (Step % 64) / 64.f, V = (Step / 64) / 64.f;
			const FVector At(Origin.X + Size.X * U, Origin.Y + Size.Y * V, 0.f);
			if (Surfaces->GetSurfaceAt(At) == Water)
			{
				WaterAt = At;
				bFound = true;
			}
		}
		if (!TestTrue(TEXT("eine Wasserstelle gefunden"), bFound))
		{
			return true;
		}
		// Start und Ziel so, dass die **Luftlinie wirklich durch das Wasser** geht - sonst gaebe es nichts zu
		// umfahren, und der Test wuerde Sicherheit vortaeuschen.
		FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
		bool bCrossing = false;
		for (float D = 1500.f; D <= 15000.f && !bCrossing; D += 500.f)
		{
			for (int32 Axis = 0; Axis < 2 && !bCrossing; ++Axis)
			{
				const FVector Offset = Axis == 0 ? FVector(D, 0.f, 0.f) : FVector(0.f, D, 0.f);
				const FVector A = WaterAt - Offset;
				const FVector B = WaterAt + Offset;
				if (Surfaces->GetSurfaceAt(A) == Water || Surfaces->GetSurfaceAt(B) == Water)
				{
					continue;
				}
				// Die Verbindung muss Wasser treffen (in der Mitte und an mehreren Punkten)
				int32 Wet = 0;
				for (int32 k = 1; k < 10; ++k)
				{
					Wet += Surfaces->GetSurfaceAt(FMath::Lerp(A, B, k / 10.f)) == Water ? 1 : 0;
				}
				if (Wet >= 2)
				{
					From = A;
					To = B;
					bCrossing = true;
				}
			}
		}
		if (!TestTrue(TEXT("eine Strecke gefunden, deren Luftlinie durch das Wasser geht"), bCrossing))
		{
			return true;	// ohne echtes Hindernis sagt der Test nichts - dann gilt er als nicht anwendbar
		}
		AddInfo(FString::Printf(TEXT("Wasser bei %s; Start %s, Ziel %s"),
			*WaterAt.ToCompactString(), *From.ToCompactString(), *To.ToCompactString()));

		// Die Umfahrung selbst: Sie darf keinen Punkt im Wasser enthalten
		TArray<FVector> Detour;
		const bool bDetour = Movement->PlanAroundWater(From, To, 20.f, Detour);
		AddInfo(FString::Printf(TEXT("Umfahrung: %s, %d Wegpunkte"), bDetour ? TEXT("gefunden") : TEXT("keine"), Detour.Num()));
		if (bDetour)
		{
			int32 InWater = 0;
			for (const FVector& P : Detour)
			{
				InWater += Surfaces->GetSurfaceAt(P) == Water ? 1 : 0;
			}
			TestEqual(TEXT("kein Wegpunkt der Umfahrung liegt im Wasser"), InWater, 0);
			TestTrue(TEXT("die Umfahrung endet am Ziel"), FVector::Dist2D(Detour.Last(), To) < 200.f);
			// Entscheidend ist nicht die Laenge, sondern dass **keine Teilstrecke** durch Wasser fuehrt: Die
			// Wegpunkte selbst koennen trocken liegen, waehrend die Linie dazwischen einen Bach schneidet.
			// (Erst diese Pruefung hat gezeigt, dass das Raster die Zellen mehrfach abtasten muss.)
			float Length = 0.f;
			int32 WetSegments = 0;
			FVector Last = From;
			for (const FVector& P : Detour)
			{
				const int32 Steps = FMath::Max(2, FMath::CeilToInt(FVector::Dist2D(Last, P) / 300.f));
				for (int32 k = 1; k < Steps; ++k)
				{
					WetSegments += Surfaces->GetSurfaceAt(FMath::Lerp(Last, P, static_cast<float>(k) / Steps)) == Water ? 1 : 0;
				}
				Length += FVector::Dist2D(Last, P);
				Last = P;
			}
			AddInfo(FString::Printf(TEXT("Luftlinie %.0f m, Umfahrung %.0f m, nasse Teilstrecken %d"),
				FVector::Dist2D(From, To) / 100.f, Length / 100.f, WetSegments));
			TestEqual(TEXT("keine Teilstrecke der Umfahrung fuehrt durch Wasser"), WetSegments, 0);
		}

		// Und der eigentliche Weg: Ein Landfahrzeug darf keinen Wegpunkt im Wasser bekommen
		TArray<FVector> Path;
		Movement->PlanLandPath(From, To, Path, FGameplayTag(), 20.f, false);
		int32 PathInWater = 0;
		for (const FVector& P : Path)
		{
			PathInWater += Surfaces->GetSurfaceAt(P) == Water ? 1 : 0;
		}
		const float Reached = Path.IsEmpty() ? TNumericLimits<float>::Max() : FVector::Dist2D(Path.Last(), To);
		AddInfo(FString::Printf(TEXT("Weg des Fahrzeugs: %d Punkte, davon %d im Wasser; Endpunkt %.0f m vom Ziel"),
			Path.Num(), PathInWater, Reached / 100.f));
		TestEqual(TEXT("kein Wegpunkt des Fahrzeugs liegt im Wasser"), PathInWater, 0);
		TestTrue(TEXT("der Weg fuehrt zum Ziel, nicht nur ans Ufer"), Reached < 1000.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
