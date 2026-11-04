#include "Misc/AutomationTest.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "MilSettlement.h"
#include "MilStructure.h"
#include "MilWorldDescription.h"
#include "MilWorldGenerator.h"

#if WITH_DEV_AUTOMATION_TESTS

// Grundrisse und Abstaende (Spieltest 2026-11-02: "Gebaeude stehen ineinander").
// Geprueft wird dreifach: die reine Funktion, die Ortschaftsbausteine als Daten und eine erzeugte Welt.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOverlapDepthTest, "MilSim.Core.OverlapDepth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilOverlapDepthTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Structure;
	const FVector2D Half(500.f, 400.f);	// 10 x 8 m

	TestEqual(TEXT("deckungsgleich: volle Tiefe in der kurzen Richtung"),
		OverlapDepth(FVector2D::ZeroVector, 0.f, Half, FVector2D::ZeroVector, 0.f, Half), 800.f);
	TestEqual(TEXT("genau aneinander: keine Durchdringung"),
		OverlapDepth(FVector2D::ZeroVector, 0.f, Half, FVector2D(1000.f, 0.f), 0.f, Half), 0.f);
	TestEqual(TEXT("weit auseinander: keine Durchdringung"),
		OverlapDepth(FVector2D::ZeroVector, 0.f, Half, FVector2D(5000.f, 0.f), 0.f, Half), 0.f);
	TestEqual(TEXT("2 m Versatz zu wenig: 2 m Durchdringung"),
		OverlapDepth(FVector2D::ZeroVector, 0.f, Half, FVector2D(800.f, 0.f), 0.f, Half), 200.f);

	// Gedreht: Dasselbe Gebaeude um 90 Grad gedreht tauscht seine Richtungen. Daran scheiterte die alte
	// Kreisnaeherung - sie kennt keine Drehung.
	TestEqual(TEXT("um 90 Grad gedreht und laengs versetzt: keine Durchdringung"),
		OverlapDepth(FVector2D::ZeroVector, 90.f, Half, FVector2D(0.f, 1000.f), 90.f, Half), 0.f);
	TestTrue(TEXT("um 45 Grad gedreht greift ueber die Ecke"),
		OverlapDepth(FVector2D::ZeroVector, 0.f, Half, FVector2D(900.f, 0.f), 45.f, Half) > 0.f);

	// Lange Halle: Ihr Kreis um die Diagonale reicht 22 m, ihr Grundriss aber nur 10 m quer. Ein Haus 15 m
	// daneben stoesst nicht an - die Kreisnaeherung hatte es trotzdem verworfen.
	const FVector2D Hall(2000.f, 1000.f), House(500.f, 400.f);
	TestEqual(TEXT("Haus 15 m neben der Halle stoesst nicht an"),
		OverlapDepth(FVector2D::ZeroVector, 0.f, Hall, FVector2D(0.f, 1500.f), 0.f, House), 0.f);
	const float OldKeep = (static_cast<float>(Hall.Size()) + static_cast<float>(House.Size())) * 0.8f;
	TestTrue(TEXT("die alte Kreisnaeherung haette es verworfen"), OldKeep > 1500.f);
	return true;
}

// Die Bausteine sind von Hand gebaut: Hier faellt auf, wenn zwei Bauwerke darin ineinander stehen. Beim Setzen
// wuerde das zweite wegfallen und der Strassenzug bekaeme eine Luecke.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSettlementBlockFootprintTest, "MilSim.Core.SettlementBlockFootprints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilSettlementBlockFootprintTest::RunTest(const FString& Parameters)
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({ TEXT("/Game/MilSim/Data/Settlements") }, true);
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(TEXT("/Game/MilSim/Data/Settlements"), Assets, true);
	if (!TestTrue(TEXT("Ortschaftsbausteine gefunden"), Assets.Num() > 0))
	{
		return false;
	}

	int32 Blocks = 0, Overlaps = 0, RoadThroughBuilding = 0, Outside = 0;
	for (const FAssetData& Asset : Assets)
	{
		const UMilSettlementBlock* Block = Cast<UMilSettlementBlock>(Asset.GetAsset());
		if (!Block)
		{
			continue;
		}
		++Blocks;
		for (int32 A = 0; A < Block->Entries.Num(); ++A)
		{
			const UMilStructureDefinition* First = Block->Entries[A].Structure;
			for (int32 B = A + 1; First && B < Block->Entries.Num(); ++B)
			{
				const UMilStructureDefinition* Second = Block->Entries[B].Structure;
				if (!Second)
				{
					continue;
				}
				const float Depth = MilSim::Structure::OverlapDepth(
					Block->Entries[A].Offset, Block->Entries[A].Yaw, First->HalfExtent,
					Block->Entries[B].Offset, Block->Entries[B].Yaw, Second->HalfExtent);
				if (Depth > 20.f)
				{
					++Overlaps;
					AddError(FString::Printf(TEXT("%s: %s und %s stehen %.1f m ineinander"),
						*Block->GetName(), *First->GetName(), *Second->GetName(), Depth / 100.f));
				}
			}
		}
		// Spieltest-Befund S3-7: Die Ortsstrasse des Bausteins darf nicht durch seine eigenen Haeuser
		// laufen. In der erzeugten Welt blieben nach dem Abschneiden der Landstrassen genau solche Treffer
		// uebrig - und das ist ein Datenfehler im Baustein, kein Ergebnis der Wegsuche.
		//
		// Gerechnet wird das **Band** der Strasse gegen den Grundriss (Rechteck gegen Rechteck, 2026-11-04).
		// Die erste Fassung prueft nur, ob der Mittelpunkt des Gebaeudes auf der Strassenachse liegt - sie
		// fand 6 Treffer, ein Haus mit der Ecke in der Fahrbahn aber nicht. Mit dem Band sind es 11.
		for (const FMilSettlementRoad& Road : Block->Roads)
		{
			for (const FMilSettlementEntry& Entry : Block->Entries)
			{
				const UMilStructureDefinition* Definition = Entry.Structure;
				if (!Definition)
				{
					continue;
				}
				const float Depth = MilSim::Structure::OverlapDepth(Road.Offset, Road.Yaw, Road.HalfExtent,
					Entry.Offset, Entry.Yaw, Definition->HalfExtent);
				if (Depth <= 20.f)
				{
					continue;
				}
				++RoadThroughBuilding;
				const FString Line = FString::Printf(TEXT("%s: die Ortsstrasse laeuft %.1f m in %s"),
					*Block->GetName(), Depth / 100.f, *Definition->GetName());
				if (Definition->GetSlots().IsEmpty())
				{
					// Gelaende (Mast, Graben, Allee, Wrack): gemeldet, aber nicht gewertet - ein Hindernis
					// an der Strasse kann gewollt sein, mitten in der Fahrbahn nicht.
					AddInfo(Line);
				}
				else
				{
					AddError(Line);
				}
			}
		}
		// Was ueber den Baustein hinausragt, zaehlt der Generator beim Abstand nicht mit: Nachbarbausteine
		// stossen dann in dieses Bauwerk (Bahndamm und Boeschung lagen 2 bzw. 5 m draussen).
		for (const FMilSettlementEntry& Entry : Block->Entries)
		{
			const UMilStructureDefinition* Definition = Entry.Structure;
			if (!Definition)
			{
				continue;
			}
			const float Radians = FMath::DegreesToRadians(Entry.Yaw);
			const float Cos = FMath::Abs(FMath::Cos(Radians)), Sin = FMath::Abs(FMath::Sin(Radians));
			const FVector2D Reach(Definition->HalfExtent.X * Cos + Definition->HalfExtent.Y * Sin,
				Definition->HalfExtent.X * Sin + Definition->HalfExtent.Y * Cos);
			const FVector2D Out(FMath::Abs(Entry.Offset.X) + Reach.X - Block->HalfExtent.X,
				FMath::Abs(Entry.Offset.Y) + Reach.Y - Block->HalfExtent.Y);
			if (Out.X > 20.f || Out.Y > 20.f)
			{
				++Outside;
				AddError(FString::Printf(TEXT("%s: %s ragt %.1f m aus dem Baustein"),
					*Block->GetName(), *Definition->GetName(), FMath::Max(Out.X, Out.Y) / 100.f));
			}
		}
	}
	AddInfo(FString::Printf(TEXT("%d Bausteine geprueft, %d Durchdringungen, %d Strassentreffer, %d ueber den Rand"),
		Blocks, Overlaps, RoadThroughBuilding, Outside));
	return true;
}

// Dicht besiedelte Welt: Hier setzt der Generator Bausteine so nah aneinander, dass sie sich beruehren.
// Kein Gebaeude darf in einem anderen stehen - und die Pruefung darf nicht so grob sein, dass kaum noch
// Gebaeude uebrig bleiben.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGeneratedWorldFootprintTest, "MilSim.Core.GeneratedWorldFootprints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilGeneratedWorldFootprintTest::RunTest(const FString& Parameters)
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({ TEXT("/Game/MilSim/Data/Settlements") }, true);
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(TEXT("/Game/MilSim/Data/Settlements"), Assets, true);

	FMilWorldGenParams Params;
	Params.Seed = 2026;
	Params.SizeMetersX = 2000.f;
	Params.SizeMetersY = 2000.f;
	Params.SettlementsPerSqKm = 2.f;	// dicht: so stossen die Bausteine aneinander
	for (const FAssetData& Asset : Assets)
	{
		if (Cast<UMilSettlementBlock>(Asset.GetAsset()))
		{
			Params.SettlementBlocks.Add(TSoftObjectPtr<UMilSettlementBlock>(Asset.GetSoftObjectPath()));
		}
	}
	if (!TestTrue(TEXT("Ortschaftsbausteine gefunden"), Params.SettlementBlocks.Num() > 0))
	{
		return false;
	}

	UMilWorldDescription* World = NewObject<UMilWorldDescription>();
	const FMilWorldGenReport Report = UMilWorldGenerator::GenerateWorld(World, Params);
	AddInfo(FString::Printf(TEXT("%d Ortschaften, %d Gebaeude, %d Bauwerke insgesamt"),
		Report.Settlements, Report.Buildings, World->Structures.Num()));
	if (!TestTrue(TEXT("die Welt hat Ortschaften"), Report.Settlements > 0))
	{
		return false;
	}
	// Die Pruefung darf nicht so grob sein, dass die Ortschaft leer bleibt: im Mittel mindestens vier
	// Gebaeude je Ort (die kleinsten Bausteine haben vier Eintraege).
	TestTrue(FString::Printf(TEXT("genug Gebaeude je Ortschaft (%d/%d)"), Report.Buildings, Report.Settlements),
		Report.Buildings >= Report.Settlements * 4);

	int32 Overlaps = 0;
	float Deepest = 0.f;
	for (int32 A = 0; A < World->Structures.Num(); ++A)
	{
		const UMilStructureDefinition* First = World->Structures[A].Definition.LoadSynchronous();
		if (!First || First->Floors <= 0)
		{
			continue;	// nur Gebaeude; Hecken kreuzen sich an Feldecken absichtlich
		}
		for (int32 B = A + 1; B < World->Structures.Num(); ++B)
		{
			const UMilStructureDefinition* Second = World->Structures[B].Definition.LoadSynchronous();
			if (!Second || Second->Floors <= 0)
			{
				continue;
			}
			const float Depth = MilSim::Structure::OverlapDepth(
				World->Structures[A].Location, World->Structures[A].Yaw, First->HalfExtent,
				World->Structures[B].Location, World->Structures[B].Yaw, Second->HalfExtent);
			if (Depth > 20.f)
			{
				++Overlaps;
				Deepest = FMath::Max(Deepest, Depth);
			}
		}
	}
	TestEqual(FString::Printf(TEXT("kein Gebaeude steht in einem anderen (tiefste %.1f m)"), Deepest / 100.f),
		Overlaps, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
