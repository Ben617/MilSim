#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Fehlerkorrektur FK-1 (docs/CONCEPT_FIX_CROSSINGS.md): Ein Zug in Gefechtsgliederung (Verbaende nebeneinander)
// quert die Strassenbruecke der Talkarte. Gemessen wird, wie viele Soldaten zugleich auf der Bruecke stehen, wie
// nah sie sich dort kommen, wer schwimmt und ob alle ankommen. Befund des Benutzers 2026-11-15: "bei
// Gefechtsgliederung passieren alle gleichzeitig".
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCrossingFormationTest, "MilSim.Game.Integration.CrossingFormation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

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
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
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
	// Navmesh um den Zug entstehen lassen (echte Ticks)
	{
		const TSharedRef<double> Started = MakeShared<double>(0.0);
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Started]()
		{
			if (*Started <= 0.0)
			{
				*Started = FPlatformTime::Seconds();
			}
			return FPlatformTime::Seconds() - *Started > 20.0;
		}));
	}
	// 2) Gefechtsgliederung einnehmen, ueber die Bruecke befehlen und messen
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, Blue]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilUnitSubsystem* UnitSubsystem = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Commands || !Engineering || !Simulation || !UnitSubsystem || Run->Bridge == INDEX_NONE || Run->Units.IsEmpty())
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
		Submit(MilSimTags::Command_Move, Run->Goal, FGameplayTag());

		const FMilStructureState& Bridge = Engineering->GetStructures()[Run->Bridge];
		const float StepSeconds = Simulation->GetClock().GetStepSeconds();
		int32 MaxOnBridge = 0, StepsWithCrowd = 0, FirstOn = -1, LastOn = -1;
		float MinGapOnBridge = TNumericLimits<float>::Max();
		TSet<FMilUnitId> Crossed;
		const int32 MaxSteps = 20 * 240;	// 4 Minuten
		int32 Step = 0;
		for (; Step < MaxSteps; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			TArray<FVector, TInlineAllocator<64>> On;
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
					MinGapOnBridge = FMath::Min(MinGapOnBridge, static_cast<float>(FVector::Dist2D(On[a], On[b])));
				}
			}
			if (Crossed.Num() == Run->Units.Num() && Step > LastOn + 200)
			{
				break;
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
		TestTrue(TEXT("der Zug kommt ueber die Bruecke"), Crossed.Num() >= Run->Units.Num() - 1);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
