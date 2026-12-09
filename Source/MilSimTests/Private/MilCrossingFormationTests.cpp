#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "NavigationSystem.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#include "MilDefileCrossing.h"

#if WITH_DEV_AUTOMATION_TESTS

// FK-2: Engstelle im Verband - Reihenfolge, Reihen nach der Breite, Platz in der Reihe, schraege Bruecke
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDefileCrossingCoreTest, "MilSim.Core.Formation.DefileCrossing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDefileCrossingCoreTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	// Bruecke 24 x 4 m quer zur X-Achse (Laengsachse X), Mitte im Ursprung, Lauf in +X
	const FDefile Narrow = FDefile::FromCrossing(FVector::ZeroVector, 0.f, FVector2D(1200.f, 200.f), FVector(1.f, 0.f, 0.f));
	TestEqual(TEXT("Einfahrt vor der Bruecke"), Narrow.Entry.X, -1200.0);
	TestEqual(TEXT("Ausfahrt dahinter"), Narrow.Exit.X, 1200.0);
	TestEqual(TEXT("Breite"), Narrow.Width, 400.f);
	// Gegenrichtung: Einfahrt und Ausfahrt tauschen
	const FDefile Back = FDefile::FromCrossing(FVector::ZeroVector, 0.f, FVector2D(1200.f, 200.f), FVector(-1.f, 0.2f, 0.f));
	TestEqual(TEXT("Gegenrichtung: Einfahrt auf der +X-Seite"), Back.Entry.X, 1200.0);
	TestTrue(TEXT("hinueber erst hinter der Ausfahrt"), !Narrow.HasPassed(FVector(1300.f, 0.f, 0.f)) && Narrow.HasPassed(FVector(1600.f, 0.f, 0.f)));

	// Zug in Linie 30 m vor der Einfahrt, 6 Soldaten auf 25 m Breite, einer weiter vorn
	const TArray<FVector> Line = { FVector(-4200.f, -1250.f, 0.f), FVector(-4200.f, -750.f, 0.f), FVector(-4200.f, 250.f, 0.f),
		FVector(-4200.f, 750.f, 0.f), FVector(-3500.f, 1250.f, 0.f), FVector(-4200.f, -250.f, 0.f) };
	const FDefilePlan Plan = PlanDefileCrossing(Line, Narrow);
	TestEqual(TEXT("4 m: eine Reihe"), Plan.Files, 1);
	TestEqual(TEXT("alle eingereiht"), Plan.Order.Num(), Line.Num());
	TestEqual(TEXT("der Vorderste geht zuerst"), Plan.Order[0], 4);
	TestEqual(TEXT("bei gleichem Abstand der Mittlere zuerst"), Plan.Order[1] == 2 || Plan.Order[1] == 5, true);
	TestEqual(TEXT("am Rand zuletzt"), Plan.Order.Last() == 0, true);
	for (int32 q = 0; q < Plan.Order.Num(); ++q)
	{
		TestEqual(TEXT("Umkehrung stimmt"), Plan.QueueOf[Plan.Order[q]], q);
	}
	TestEqual(TEXT("Platz 0 eine Reihe hinter dem Fuehrer"), DefileOffset(Plan, 0), FVector2D(-Defile::Spacing, 0.f));
	TestEqual(TEXT("Platz 3 vier Reihen hinter dem Fuehrer"), DefileOffset(Plan, 3), FVector2D(-4.f * Defile::Spacing, 0.f));

	// 6 m: zwei Reihen, in der Breite der Bruecke
	const FDefile Wide = FDefile::FromCrossing(FVector::ZeroVector, 0.f, FVector2D(1200.f, 300.f), FVector(1.f, 0.f, 0.f));
	const FDefilePlan Two = PlanDefileCrossing(Line, Wide);
	TestEqual(TEXT("6 m: zwei Reihen"), Two.Files, 2);
	TestEqual(TEXT("Platz 0 links"), DefileOffset(Two, 0), FVector2D(-Defile::Spacing, -0.5f * Two.FileSpacing));
	TestEqual(TEXT("Platz 1 rechts daneben"), DefileOffset(Two, 1), FVector2D(-Defile::Spacing, 0.5f * Two.FileSpacing));
	TestEqual(TEXT("Platz 2 in der naechsten Reihe"), static_cast<float>(DefileOffset(Two, 2).X), -2.f * Defile::Spacing);
	TestTrue(TEXT("Reihen innerhalb der Breite"), Two.FileSpacing * Two.Files <= Wide.Width + 1.f);
	// Breite Bruecke: hoechstens MaxFiles
	const FDefile Broad = FDefile::FromCrossing(FVector::ZeroVector, 0.f, FVector2D(1200.f, 1500.f), FVector(1.f, 0.f, 0.f));
	TestEqual(TEXT("30 m: hoechstens drei Reihen"), PlanDefileCrossing(Line, Broad).Files, Defile::MaxFiles);

	// Schraege Bruecke (45 Grad): Reihenfolge nach dem Abstand zur Einfahrt entlang der Brueckenachse
	const FDefile Oblique = FDefile::FromCrossing(FVector(1000.f, 1000.f, 0.f), 45.f, FVector2D(1000.f, 200.f), FVector(1.f, 1.f, 0.f));
	const TArray<FVector> Pair = { FVector(-3000.f, -3000.f, 0.f), FVector(-1000.f, -1000.f, 0.f) };
	const FDefilePlan OPlan = PlanDefileCrossing(Pair, Oblique);
	TestEqual(TEXT("schraeg: der Naehere zuerst"), OPlan.Order[0], 1);
	TestTrue(TEXT("Hoechstdauer positiv und endlich"), DefileTimeoutSeconds(Plan, Narrow) > Defile::ExtraSeconds && DefileTimeoutSeconds(Plan, Narrow) < 600.f);
	return true;
}

// Fehlerkorrektur FK-1 (docs/CONCEPT_FIX_CROSSINGS.md): Ein Zug in Gefechtsgliederung (Verbaende nebeneinander)
// quert die Strassenbruecke der Talkarte. Gemessen wird, wie viele Soldaten zugleich auf der Bruecke stehen, wie
// nah sie sich dort kommen, wer schwimmt und ob alle ankommen. Befund des Benutzers 2026-11-15: "bei
// Gefechtsgliederung passieren alle gleichzeitig".
// Zwei Laeufe: "Defile" mit der Engstellen-Regel (FK-3, mit Pruefung), "Off" ohne sie (Gegenprobe, nur Messwerte).
// Ohne Zuschauer faesst die Simulation Verbaende zusammen und fuehrt sie starr als Block mit - dann gaebe es keine
// Folger, deren Plaetze sich pruefen liessen. Die Aggregation ist deshalb fuer den Test aus (wie MilReportIntegrationTest).
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FMilCrossingFormationTest, "MilSim.Game.Integration.CrossingFormation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

void FMilCrossingFormationTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	OutBeautifiedNames.Add(TEXT("Defile"));
	OutTestCommands.Add(TEXT("Defile"));
	OutBeautifiedNames.Add(TEXT("Off"));
	OutTestCommands.Add(TEXT("Off"));
}

namespace
{
	void SetCrossingCVars(bool bAggregation, bool bDefile)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.Aggregation.Enabled")))
		{
			Var->Set(bAggregation ? 1 : 0, ECVF_SetByCode);
		}
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.Formation.Defile")))
		{
			Var->Set(bDefile ? 1 : 0, ECVF_SetByCode);
		}
	}
}

namespace
{
	struct FCrossingRun
	{
		FMilOrgId Org;
		TArray<FMilUnitId> Units;
		int32 Bridge = INDEX_NONE;
		FVector Axis = FVector::ForwardVector;
		FVector Goal = FVector::ZeroVector;
	};
}

bool FMilCrossingFormationTest::RunTest(const FString& Parameters)
{
	const bool bDefile = Parameters == TEXT("Defile");
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	SetCrossingCVars(false, bDefile);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	const TSharedRef<FCrossingRun> Run = MakeShared<FCrossingRun>();
	const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));

	// 1) Bruecke suchen, Zug 120 m davor aufstellen
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, Blue]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Engineering || !Orgs || !Simulation || Engineering->GetStructures().IsEmpty())
		{
			return false;
		}
		const TConstArrayView<FMilStructureState> Structures = Engineering->GetStructures();
		for (int32 s = 0; s < Structures.Num(); ++s)
		{
			const FMilStructureState& S = Structures[s];
			if (S.Definition && S.Definition->BridgeLoadTons > 0.f && !S.Definition->bFord && !S.bDestroyed)
			{
				Run->Bridge = s;
				break;
			}
		}
		if (!TestTrue(TEXT("Bruecke auf der Talkarte"), Run->Bridge != INDEX_NONE))
		{
			return true;
		}
		const FMilStructureState& Bridge = Structures[Run->Bridge];
		Run->Axis = FRotator(0.f, Bridge.Yaw, 0.f).Vector();
		const float Approach = Bridge.Definition->HalfExtent.X + 12000.f;
		const FVector Start = Bridge.Location - Run->Axis * Approach;
		Run->Goal = Bridge.Location + Run->Axis * Approach;
		AddInfo(FString::Printf(TEXT("Bruecke %s bei %s, Drehung %.0f Grad, %.0f x %.0f m"), *Bridge.Definition->GetName(),
			*Bridge.Location.ToCompactString(), Bridge.Yaw, Bridge.Definition->HalfExtent.X / 50.f, Bridge.Definition->HalfExtent.Y / 50.f));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Platoon.DA_Org_Platoon"));
		if (!TestNotNull(TEXT("Zug geladen"), Template))
		{
			return true;
		}
		Run->Org = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator(0.f, Bridge.Yaw, 0.f), Start), 250.f);
		Orgs->GetModel().CollectUnitsRecursive(Run->Org, Run->Units);
		AddInfo(FString::Printf(TEXT("Zug mit %d Soldaten 120 m vor der Bruecke"), Run->Units.Num()));
		Simulation->RunStepsImmediately(40);
		return true;
	}));
	// Navmesh fertig bauen lassen (echte Ticks). Die Simulation steht dabei still: Sonst liefe sie in den Frames der
	// Wartezeit mit, und wie viele Schritte das sind, haengt von der Bildrate ab - im vollen Testlauf eine andere als
	// im Teillauf. Danach geht es nur noch mit RunStepsImmediately weiter, also unabhaengig von der Rechnerlast.
	{
		const TSharedRef<double> Started = MakeShared<double>(0.0);
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Started]()
		{
			UWorld* W = AutomationCommon::GetAnyGameWorld();
			UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
			if (*Started <= 0.0)
			{
				*Started = FPlatformTime::Seconds();
				if (Simulation)
				{
					Simulation->SetTimeScale(0.f);
				}
			}
			UNavigationSystemV1* Navigation = W ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(W) : nullptr;
			const double Waited = FPlatformTime::Seconds() - *Started;
			const bool bNavIdle = Navigation && !Navigation->IsNavigationBuildInProgress() && !Navigation->HasDirtyAreasQueued();
			if (Waited < 2.0 || (!bNavIdle && Waited < 60.0))
			{
				return false;
			}
			if (Simulation)
			{
				AddInfo(FString::Printf(TEXT("Navmesh nach %.1f s fertig (%s), Simulation stand still (Schritt %lld)"), Waited,
					bNavIdle ? TEXT("ja") : TEXT("nein"), static_cast<long long>(Simulation->GetClock().GetStepCount())));
				Simulation->SetTimeScale(1.f);
			}
			return true;
		}));
	}
	// 2) Gefechtsgliederung einnehmen, ueber die Bruecke befehlen und messen
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, Blue, bDefile]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilUnitSubsystem* UnitSubsystem = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilFormationSubsystem* Formations = W ? W->GetSubsystem<UMilFormationSubsystem>() : nullptr;
		if (!Commands || !Engineering || !Simulation || !UnitSubsystem || !Formations || Run->Bridge == INDEX_NONE || Run->Units.IsEmpty())
		{
			return true;
		}
		const FMilUnitStore& Store = UnitSubsystem->GetStore();
		auto Submit = [&](const FGameplayTag& Type, const FVector& Target, const FGameplayTag& Param)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = Run->Units;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
		};
		Submit(MilSimTags::Command_SetFormation, FVector::ZeroVector, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.LineOfUnits")));
		Simulation->RunStepsImmediately(200);
		{
			// Fingerabdruck der Aufstellung vor dem Marsch (gleiche Zahl = gleicher Ausgangszustand)
			double Sum = 0.0;
			for (int32 i = 0; i < Run->Units.Num(); ++i)
			{
				if (const FMilUnitTransform* T = Store.FindTransform(Run->Units[i]))
				{
					Sum += (i + 1) * (T->Location.X * 0.7 + T->Location.Y * 1.3);
				}
			}
			AddInfo(FString::Printf(TEXT("Aufstellung vor dem Marsch: %.3f"), Sum));
		}
		Submit(MilSimTags::Command_Move, Run->Goal, FGameplayTag());

		const FMilStructureState& Bridge = Engineering->GetStructures()[Run->Bridge];
		const float StepSeconds = Simulation->GetClock().GetStepSeconds();
		int32 MaxOnBridge = 0, StepsWithCrowd = 0, FirstOn = -1, LastOn = -1, StepsInDefile = 0;
		float MinGapOnBridge = TNumericLimits<float>::Max();
		FString ClosestPair;	// wer sich auf der Bruecke am naechsten kam (Befund)
		TSet<FMilUnitId> Crossed;
		const int32 MaxSteps = 20 * 360;	// 6 Minuten
		int32 Step = 0;
		for (; Step < MaxSteps; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			StepsInDefile += Formations->NumActiveDefiles() > 0 ? 1 : 0;
			TArray<FVector, TInlineAllocator<64>> On;
			TArray<FMilUnitId, TInlineAllocator<64>> OnIds;
			for (const FMilUnitId U : Run->Units)
			{
				const FMilUnitTransform* T = Store.FindTransform(U);
				if (!T)
				{
					continue;
				}
				if (Engineering->FindCrossingAt(T->Location) == &Bridge)
				{
					On.Add(T->Location);
					OnIds.Add(U);
				}
				if (FVector::DotProduct(T->Location - Bridge.Location, Run->Axis) > Bridge.Definition->HalfExtent.X)
				{
					Crossed.Add(U);
				}
			}
			if (!On.IsEmpty())
			{
				FirstOn = FirstOn < 0 ? Step : FirstOn;
				LastOn = Step;
			}
			MaxOnBridge = FMath::Max(MaxOnBridge, On.Num());
			StepsWithCrowd += On.Num() >= 4 ? 1 : 0;
			for (int32 a = 0; a < On.Num(); ++a)
			{
				for (int32 b = a + 1; b < On.Num(); ++b)
				{
					const float Gap = static_cast<float>(FVector::Dist2D(On[a], On[b]));
					if (Gap < MinGapOnBridge)
					{
						ClosestPair = FString::Printf(TEXT("%s und %s nach %.1f s bei %s"), *OnIds[a].ToString(), *OnIds[b].ToString(),
							Step * StepSeconds, *On[a].ToCompactString());
					}
					MinGapOnBridge = FMath::Min(MinGapOnBridge, Gap);
				}
			}
			// Nach der Querung: bis alle am Ziel sind (hoechstens 100 s nach dem Letzten auf der Bruecke)
			if (Crossed.Num() == Run->Units.Num() && Step > LastOn + 200 && Step % 20 == 0)
			{
				int32 Arrived = 0;
				for (const FMilUnitId U : Run->Units)
				{
					const FMilUnitTransform* T = Store.FindTransform(U);
					Arrived += T && FVector::Dist2D(T->Location, Run->Goal) < 6000.f ? 1 : 0;
				}
				if (Arrived == Run->Units.Num() || Step > LastOn + 2000)
				{
					break;
				}
			}
		}
		int32 AtGoal = 0;
		for (const FMilUnitId U : Run->Units)
		{
			const FMilUnitTransform* T = Store.FindTransform(U);
			AtGoal += T && FVector::Dist2D(T->Location, Run->Goal) < 6000.f ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("FK-1: hoechstens %d Soldaten zugleich auf der Bruecke, %.1f s mit 4 oder mehr, kleinster Abstand dort %.2f m"),
			MaxOnBridge, StepsWithCrowd * StepSeconds, MinGapOnBridge < 1e8f ? MinGapOnBridge / 100.f : -1.f));
		AddInfo(FString::Printf(TEXT("FK-1: Querung von %.1f bis %.1f s (%.1f s), %d von %d jenseits der Bruecke, %d am Ziel, Ende nach %.1f s"),
			FirstOn * StepSeconds, LastOn * StepSeconds, (LastOn - FirstOn) * StepSeconds, Crossed.Num(), Run->Units.Num(), AtGoal, Step * StepSeconds));
		AddInfo(FString::Printf(TEXT("FK-1: am naechsten auf der Bruecke: %s"), *ClosestPair));
		if (!bDefile)
		{
			return true; // Gegenprobe: nur Messwerte
		}
		TestTrue(TEXT("der Zug kommt ueber die Bruecke"), Crossed.Num() >= Run->Units.Num() - 1);
		// FK-3: in Reihe ueber die Bruecke (Nachweis docs/CONCEPT_FIX_CROSSINGS.md Paragraph 4)
		using namespace MilSim::Formation;
		const FDefile Defile = FDefile::FromCrossing(Bridge.Location, Bridge.Yaw, FVector2D(Bridge.Definition->HalfExtent.X, Bridge.Definition->HalfExtent.Y), Run->Axis);
		const int32 Files = FMath::Clamp(FMath::FloorToInt(Defile.Width / Defile::FileSpacing), 1, Defile::MaxFiles);
		const int32 Allowed = Files * (FMath::CeilToInt(Defile.Length() / Defile::Spacing) + 2);
		AddInfo(FString::Printf(TEXT("FK-3: Engstelle %.1f s aktiv, %d Reihe(n), zulaessig zugleich auf der Bruecke %d"), StepsInDefile * StepSeconds, Files, Allowed));
		TestTrue(TEXT("Engstelle erkannt"), StepsInDefile > 0);
		TestTrue(FString::Printf(TEXT("hoechstens %d zugleich auf der Bruecke (%d)"), Allowed, MaxOnBridge), MaxOnBridge <= Allowed);
		// Keine Ueberlappung: mindestens eine Koerperbreite zwischen zwei Soldaten (Reihen 2,5 m, Abstand 3 m; beim
		// Aufschliessen und Entfalten kommen sie sich naeher)
		TestTrue(FString::Printf(TEXT("kein Uebereinanderstehen auf der Bruecke (%.2f m)"), MinGapOnBridge / 100.f), MinGapOnBridge >= 50.f);
		TestTrue(FString::Printf(TEXT("der Zug sammelt sich am Ziel (%d von %d)"), AtGoal, Run->Units.Num()), AtGoal >= Run->Units.Num() - 1);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); SetCrossingCVars(true, true); return true; }));
	return true;
}

#endif
