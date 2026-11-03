#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilStructureSlot.h"
#include "MilBuildingLayout.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest-Befund S3-6 (Benutzer, 2026-11-02): "Beim Gebaeude besetzen bleibt der Soldat ausserhalb des
// Gebaeudes stehen." Im Protokoll der Sitzung wurde der Befehl **angenommen** ("Bauernhaus (34): 1 Soldaten
// besetzen, 19 Plaetze frei gewesen") - der Platz war also vergeben, nur hineingekommen ist niemand.
// Der vorhandene Test MilSim.Game.Integration.Occupy laeuft auf einer gebauten Karte; dieser hier nimmt die
// Lage des Spielers: eine **erzeugte** Welt mit ihren Gebaeuden.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOccupyGeneratedTest, "MilSim.Game.Integration.OccupyGenerated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOccupyGeneratedTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	const TSharedRef<int32> Building = MakeShared<int32>(INDEX_NONE);
	const TSharedRef<TArray<FMilUnitId>> Squad = MakeShared<TArray<FMilUnitId>>();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Building, Squad]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* Worlds = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Worlds || !Engineering || !Orgs || !Commands || !Simulation)
		{
			return false;
		}
		FMilWorldGenSetup Setup;
		FMilWorldGenReport Report;
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt erzeugt (%s)"), *Reason),
			Worlds->GenerateAndBuild(MilSim::Scenario::MakeGenParams(Setup), &Report, &Reason)))
		{
			return true;
		}
		// Ein Gebaeude mit Plaetzen aus der erzeugten Welt
		int32 Best = INDEX_NONE;
		int32 BestSlots = 0;
		for (int32 s = 0; s < Engineering->GetStructures().Num(); ++s)
		{
			const FMilStructureState& Structure = Engineering->GetStructures()[s];
			const int32 Slots = Structure.Definition ? Structure.Definition->GetSlots().Num() : 0;
			if (Slots > BestSlots)
			{
				BestSlots = Slots;
				Best = s;
			}
		}
		if (!TestTrue(FString::Printf(TEXT("ein Gebaeude mit Plaetzen gefunden (%d Bauwerke)"),
			Engineering->GetStructures().Num()), Best != INDEX_NONE))
		{
			return true;
		}
		*Building = Best;
		const FMilStructureState& Target = Engineering->GetStructures()[Best];
		AddInfo(FString::Printf(TEXT("Gebaeude %s mit %d Plaetzen bei %s"),
			*Target.Definition->DisplayName.ToString(), BestSlots, *Target.Location.ToCompactString()));
		// Spieltest-Befund S4-3 (2026-11-03): "Die Wegfindung im Gebaeude funktioniert nicht." Erste Frage:
		// Hat das Gebaeude ueberhaupt einen Grundriss? Ohne Raeume kann BuildIndoorRoute nichts planen, und der
		// Besetzer wird an seinen Platz gesetzt, statt dorthin zu laufen.
		{
			const FMilBuildingLayout& Layout = Target.Definition->GetLayout();
			AddInfo(FString::Printf(TEXT("Grundriss: %d Geschosse, %d Raeume, %d Tueren, %d Treppen"),
				Layout.Floors, Layout.Rooms.Num(), Layout.Doors.Num(), Layout.Stairs.Num()));
			int32 WithLayout = 0, Buildings = 0;
			for (const FMilStructureState& Entry : Engineering->GetStructures())
			{
				if (!Entry.Definition || Entry.Definition->GetSlots().IsEmpty())
				{
					continue;
				}
				++Buildings;
				WithLayout += Entry.Definition->GetLayout().Rooms.IsEmpty() ? 0 : 1;
			}
			AddInfo(FString::Printf(TEXT("%d von %d Gebaeuden der erzeugten Welt haben Raeume"), WithLayout, Buildings));
		}

		// Gruppe 50 m daneben aufstellen
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector At = Target.Location + FVector(5000.f, 0.f, 0.f);
		const FMilOrgId Org = Orgs->SpawnFromTemplate(*Template, Blue,
			FTransform(FRotator::ZeroRotator, FVector(At.X, At.Y, Worlds->GetHeightAt(At))), 250.f);
		Orgs->GetModel().CollectUnitsRecursive(Org, *Squad);
		Simulation->RunStepsImmediately(40);
		return TestTrue(TEXT("die Gruppe steht"), Squad->Num() > 4);
	}));

	// Dem Navmesh Zeit geben (es entsteht um die Gruppe herum; echte Ticks noetig)
	{
		const TSharedRef<double> Started = MakeShared<double>(0.0);
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Started]()
		{
			if (*Started <= 0.0)
			{
				*Started = FPlatformTime::Seconds();
			}
			return FPlatformTime::Seconds() - *Started > 25.0;
		}));
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Building, Squad]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Engineering || !Commands || !Simulation || *Building == INDEX_NONE || Squad->IsEmpty())
		{
			return true;
		}
		const FMilStructureState& Target = Engineering->GetStructures()[*Building];
		FMilCommandRequest Occupy;
		Occupy.IssuerFaction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		Occupy.CommandType = MilSimTags::Command_Occupy;
		Occupy.Units = *Squad;
		Occupy.TargetLocation = Target.Location;
		Occupy.bImmediate = true;
		if (!TestTrue(TEXT("Befehl angenommen"), Commands->SubmitRequest(Occupy).IsAccepted()))
		{
			return true;
		}
		// Bis zu zwei Minuten: hingehen, eintreten, zum Platz laufen
		int32 Inside = 0;
		int32 PeakWalkers = 0;
		for (int32 Second = 0; Second < 120 && Inside < Squad->Num(); ++Second)
		{
			Simulation->RunStepsImmediately(20);
			PeakWalkers = FMath::Max(PeakWalkers, Engineering->NumIndoorWalkers());
			Inside = Engineering->CountOccupants(*Building, true);
			if (Second == 9 || Second == 29 || Second == 59)
			{
				AddInfo(FString::Printf(TEXT("nach %d s: %d von %d im Gebaeude"), Second + 1, Inside, Squad->Num()));
			}
		}
		AddInfo(FString::Printf(TEXT("am Ende: %d von %d Soldaten im Gebaeude"), Inside, Squad->Num()));
		// "Drin" heisst noch nicht "auf dem Platz": Wer eingetreten ist, laeuft erst noch durch das Haus.
		// Also warten, bis niemand mehr unterwegs ist (hoechstens eine Minute).
		// Beginnt jeder Weg an einer Aussentuer? Sonst laeuft der Soldat vom Stehplatz schnurstracks zum
		// ersten Raum - durch die Wand (Spieltest-Befund S4-3).
		int32 Routes = 0, FromDoor = 0;
		double WorstToDoor = 0.0;
		{
			const FMilStructureState& House = Engineering->GetStructures()[*Building];
			const FMilBuildingLayout& Layout = House.Definition->GetLayout();
			const FTransform Frame(FRotator(0.f, House.Yaw, 0.f), House.Location);
			for (const FMilUnitId Unit : *Squad)
			{
				TArray<FVector> Route;
				if (!Engineering->GetIndoorRoute(Unit, Route) || Route.IsEmpty())
				{
					continue;
				}
				++Routes;
				double Nearest = TNumericLimits<double>::Max();
				for (const FMilBuildingDoor& Door : Layout.Doors)
				{
					if (Door.RoomB != INDEX_NONE)
					{
						continue;	// Innentuer
					}
					const FVector At = Frame.TransformPosition(FVector(Door.Position.X, Door.Position.Y, 0.f));
					Nearest = FMath::Min(Nearest, static_cast<double>(FVector::Dist2D(Route[0], At)));
				}
				FromDoor += Nearest < 100.0 ? 1 : 0;	// 1 m
				WorstToDoor = FMath::Max(WorstToDoor, Nearest);
			}
			AddInfo(FString::Printf(TEXT("%d von %d Wegen beginnen an einer Aussentuer (weiteste Abweichung %.1f m)"),
				FromDoor, Routes, WorstToDoor / 100.0));
			TestEqual(TEXT("jeder Weg im Gebaeude beginnt an einer Aussentuer"), FromDoor, Routes);
		}
		int32 WalkSeconds = 0;
		for (; WalkSeconds < 60 && Engineering->NumIndoorWalkers() > 0; ++WalkSeconds)
		{
			Simulation->RunStepsImmediately(20);
		}
		AddInfo(FString::Printf(TEXT("nach weiteren %d s sind noch %d Soldaten im Haus unterwegs"),
			WalkSeconds, Engineering->NumIndoorWalkers()));
		// S4-3: Wie viele sind durch das Gebaeude **gelaufen**? (0 heisst: alle wurden an ihren Platz gesetzt.)
		AddInfo(FString::Printf(TEXT("hoechstens %d Soldaten gleichzeitig auf einem Weg im Gebaeude"), PeakWalkers));
		// Und stehen sie am Ende wirklich auf ihrem Platz?
		{
			const FMilStructureState& Occupied = Engineering->GetStructures()[*Building];
			const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
			double Worst = 0.0;
			int32 OnSlot = 0;
			for (const FMilUnitId Unit : *Squad)
			{
				const FMilUnitTransform* T = Store.FindTransform(Unit);
				if (!T)
				{
					continue;
				}
				double Nearest = TNumericLimits<double>::Max();
				for (const FMilStructureSlot& Slot : Occupied.Definition->GetSlots())
				{
					Nearest = FMath::Min(Nearest, static_cast<double>(FVector::Dist(T->Location,
						MilSim::Structure::SlotLocation(Occupied.Location, Occupied.Yaw, Slot, Occupied.Definition->FloorHeight))));
				}
				OnSlot += Nearest < 100.0 ? 1 : 0;	// 1 m
				Worst = FMath::Max(Worst, Nearest);
			}
			AddInfo(FString::Printf(TEXT("%d von %d stehen auf einem Platz; der weiteste ist %.1f m davon entfernt"),
				OnSlot, Squad->Num(), Worst / 100.0));
			TestEqual(TEXT("am Ende steht jeder auf seinem Platz"), OnSlot, Squad->Num());
			// Spieltest-Befund S4-3 (2026-11-03): "Die Soldaten gehen durch Waende und stehen dann ausserhalb."
			// Gemessen wird deshalb, wie weit jeder Platz vom Grundriss entfernt liegt - und ob am Ende jemand
			// draussen steht.
			{
				const FVector2D Half = Occupied.Definition->HalfExtent;
				double WorstOutside = 0.0;
				int32 Outside = 0;
				for (const FMilStructureSlot& Slot : Occupied.Definition->GetSlots())
				{
					const double Over = FMath::Max(FMath::Abs(Slot.Offset.X) - Half.X, FMath::Abs(Slot.Offset.Y) - Half.Y);
					Outside += Over > 0.0 ? 1 : 0;
					WorstOutside = FMath::Max(WorstOutside, Over);
				}
				AddInfo(FString::Printf(TEXT("%d von %d Plaetzen liegen ausserhalb des Grundrisses (hoechstens %.2f m)"),
					Outside, Occupied.Definition->GetSlots().Num(), WorstOutside / 100.0));
				TestEqual(TEXT("kein Platz liegt ausserhalb des Gebaeudes"), Outside, 0);
				int32 StandingOutside = 0;
				for (const FMilUnitId Unit : *Squad)
				{
					const FMilUnitTransform* T = Store.FindTransform(Unit);
					StandingOutside += T && !MilSim::Structure::Contains(Occupied.Location, Occupied.Yaw, Half, T->Location, 0.f) ? 1 : 0;
				}
				AddInfo(FString::Printf(TEXT("%d von %d Soldaten stehen ausserhalb der Waende"), StandingOutside, Squad->Num()));
				TestEqual(TEXT("niemand steht ausserhalb der Waende"), StandingOutside, 0);
			}
		}
		// Der Befund des Spielers: Der Befehl wird angenommen, aber niemand kommt hinein.
		TestTrue(FString::Printf(TEXT("die Gruppe kommt ins Gebaeude (%d von %d)"), Inside, Squad->Num()),
			Inside >= Squad->Num() / 2);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
