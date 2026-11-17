#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest 2026-11-16: Ein einzeln gesetzter Kampfstand (Karteneditor, Pioniere ohne Graben) bekommt einen kurzen
// flachen Eingangsgraben mit Stirnwand - sein Eingang hinten fuehrte sonst ins Leere. Ohne Eingang gesetzt (Einbau am
// Graben) bleibt es ein Bauwerk.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFightPosEntranceTest, "MilSim.Game.Integration.FightPosEntrance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFightPosEntranceTest::RunTest(const FString& Parameters)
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
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilWorldSubsystem* WorldSystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!Engineering || !WorldSystem)
		{
			return false;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		int32 k = 0;
		for (const TCHAR* Tag : { TEXT("MilSim.Structure.FightPosRifleWood"), TEXT("MilSim.Structure.FightPosMGConcrete"), TEXT("MilSim.Structure.FightPosATOpen") })
		{
			const UMilStructureDefinition* Def = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(Tag, false));
			if (!TestNotNull(*FString::Printf(TEXT("%s vorhanden"), Tag), Def))
			{
				continue;
			}
			TestNotNull(*FString::Printf(TEXT("%s hat einen Eingangsgraben"), Tag), Def->EntranceTrench.Get());
			const FVector At(-60000.f + 3000.f * k++, -60000.f, 0.f);
			int32 Before = Engineering->GetStructures().Num();
			TestTrue(TEXT("frei gesetzt"), Engineering->PlaceFinishedStructure(*Def, At, 0.f, Blue) != INDEX_NONE);
			const int32 Free = Engineering->GetStructures().Num() - Before;
			Before = Engineering->GetStructures().Num();
			TestTrue(TEXT("ohne Eingang gesetzt"), Engineering->PlaceFinishedStructure(*Def, At + FVector(0.f, 3000.f, 0.f), 0.f, Blue, false) != INDEX_NONE);
			const int32 Bare = Engineering->GetStructures().Num() - Before;
			AddInfo(FString::Printf(TEXT("%s: frei %d Bauwerke (mit Eingangsgraben), ohne Eingang %d"), *Def->DisplayName.ToString(), Free, Bare));
			TestTrue(TEXT("frei: Kampfstand, Grabenstuecke und Stirnwand"), Free >= 3);
			TestEqual(TEXT("ohne Eingang: nur der Kampfstand"), Bare, 1);
		}
		// Weg ueber die Weltbeschreibung (Karteneditor): Einzelbauwerk bekommt den Eingangsgraben ebenso
		FMilWorldFortification Entry;
		Entry.Definition = const_cast<UMilStructureDefinition*>(Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.FightPosRifleWood"), false)));
		Entry.Points = { FVector2D(-60000.0, -50000.0) };
		Entry.Side = 0;
		const int32 Before = Engineering->GetStructures().Num();
		WorldSystem->PlaceFortifications({ Entry }, {}, FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector);
		TestTrue(TEXT("Karteneditor: Kampfstand mit Eingangsgraben"), Engineering->GetStructures().Num() - Before >= 3);

		// Einrasten (Spieltest 2026-11-16): Kampfstand auf der gezeichneten Grabenlinie - auch wenn er in der Liste VOR
		// dem Graben steht - wird eingebaut (ein Bauwerk, kein Eingangsgraben)
		FMilWorldFortification Trench;
		Trench.Definition = const_cast<UMilStructureDefinition*>(Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.TrenchShallow"), false)));
		Trench.Points = { FVector2D(-40000.0, -60000.0), FVector2D(-40000.0, -54000.0) };
		Trench.Side = 0;
		if (TestTrue(TEXT("Graben vorhanden"), Trench.Definition.IsValid()))
		{
			int32 Start = Engineering->GetStructures().Num();
			WorldSystem->PlaceFortifications({ Trench }, {}, FVector2D(-50000.0, -57000.0), FVector2D::ZeroVector, FVector2D::ZeroVector);
			const int32 LineOnly = Engineering->GetStructures().Num() - Start;
			FMilWorldFortification Trench2 = Trench;
			Trench2.Points = { FVector2D(-30000.0, -60000.0), FVector2D(-30000.0, -54000.0) };
			FMilWorldFortification Into = Entry;
			Into.Points = { FVector2D(-30000.0, -57000.0) };
			Start = Engineering->GetStructures().Num();
			WorldSystem->PlaceFortifications({ Into, Trench2 }, {}, FVector2D(-40000.0, -57000.0), FVector2D::ZeroVector, FVector2D::ZeroVector);
			const int32 WithFight = Engineering->GetStructures().Num() - Start;
			AddInfo(FString::Printf(TEXT("Graben allein %d Bauwerke, mit eingebautem Kampfstand %d"), LineOnly, WithFight));
			TestEqual(TEXT("Kampfstand in den Graben eingebaut (ohne Eingangsgraben)"), WithFight, LineOnly + 1);

			// Spieltest 2026-11-16: lange Zeichnung (900 m) kommt vollstaendig an - vorher endete jede Linie nach 80
			// Abschnitten (240 m)
			FMilWorldFortification Long = Trench;
			Long.Points = { FVector2D(-20000.0, -90000.0), FVector2D(-20000.0, 0.0) };
			Start = Engineering->GetStructures().Num();
			WorldSystem->PlaceFortifications({ Long }, {}, FVector2D(-30000.0, -45000.0), FVector2D::ZeroVector, FVector2D::ZeroVector);
			const int32 LongPieces = Engineering->GetStructures().Num() - Start;
			float MinY = TNumericLimits<float>::Max(), MaxY = TNumericLimits<float>::Lowest();
			for (int32 s = Start; s < Engineering->GetStructures().Num(); ++s)
			{
				MinY = FMath::Min(MinY, static_cast<float>(Engineering->GetStructures()[s].Location.Y));
				MaxY = FMath::Max(MaxY, static_cast<float>(Engineering->GetStructures()[s].Location.Y));
			}
			AddInfo(FString::Printf(TEXT("900-m-Graben: %d Stuecke, von %.0f bis %.0f m"), LongPieces, MinY / 100.f, MaxY / 100.f));
			TestTrue(TEXT("900-m-Graben vollstaendig (mehr als 80 Stuecke, reicht bis zum Ende)"), LongPieces > 80 && MaxY - MinY > 85000.f);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
