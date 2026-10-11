#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Sandbox im PIE: der blaue Zug (Linie, ca. 50 m breit) marschiert um das Gebaeude. Zu keinem Zeitpunkt darf
// eine Einheit in einem Hindernis stehen (Folger nehmen Umwege), am Ende ueberlappen sich keine Einheiten.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilObstacleIntegrationTest, "MilSim.Game.Integration.ObstacleAvoidance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilObstacleIntegrationTest::RunTest(const FString& Parameters)
{
	static constexpr double TimeoutSeconds = 150.0;

	struct FState
	{
		double PhaseStart = -1.0;
		bool bFailed = false;
		FMilOrgId BlueRoot;
		int32 Samples = 0;
		int32 Violations = 0;
		FString FirstViolation;
	};
	TSharedRef<FState> State = MakeShared<FState>();

	auto World = []() { return AutomationCommon::GetAnyGameWorld(); };
	auto Blue = []() { return FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")); };
	auto BlueUnits = [World, State]()
	{
		TArray<FMilUnitId> Units;
		World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(State->BlueRoot, Units);
		return Units;
	};
	// Steht eine Einheit in einem Hindernis? (Kugel in Brusthoehe gegen WorldStatic, Boden liegt darunter)
	auto SampleObstacles = [World, State, BlueUnits]()
	{
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		for (const FMilUnitId Unit : BlueUnits())
		{
			const FVector Probe = Store.FindTransform(Unit)->Location + FVector(0.f, 0.f, 90.f);
			++State->Samples;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(MilObstacleProbe), false);
			TArray<FOverlapResult> Overlaps;
			if (World()->OverlapMultiByChannel(Overlaps, Probe, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(20.f), Params))
			{
				if (State->Violations++ == 0 && Overlaps.Num() > 0 && Overlaps[0].GetActor())
				{
					State->FirstViolation = FString::Printf(TEXT("%s in %s"), *Unit.ToString(), *Overlaps[0].GetActor()->GetActorLabel());
				}
			}
		}
	};
	auto Wait = [this, State](const TCHAR* What, TFunction<bool()> Condition)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, What, Condition]()
		{
			if (State->bFailed) { return true; }
			const double Now = FPlatformTime::Seconds();
			if (State->PhaseStart < 0.0) { State->PhaseStart = Now; }
			if (Now - State->PhaseStart > TimeoutSeconds)
			{
				AddError(FString::Printf(TEXT("Zeitueberschreitung: %s"), What));
				State->bFailed = true;
				return true;
			}
			if (!Condition()) { return false; }
			State->PhaseStart = -1.0;
			return true;
		}));
	};

	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Sandbox geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase2_Sandbox"))))
	{
		return false;
	}

	Wait(TEXT("Verbaende erzeugt"), [World, State, Blue]()
	{
		UWorld* W = World();
		const UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		if (!Orgs) { return false; }
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs())
		{
			if (Orgs->GetModel().FindOrg(Root)->Faction == Blue()) { State->BlueRoot = Root; }
		}
		return State->BlueRoot.IsValid();
	});

	// Ganzer Zug nach Nordosten hinter das Gebaeude (Weg fuehrt am Gebaeude vorbei)
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, BlueUnits, Blue]()
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Blue();
		Move.CommandType = MilSimTags::Command_MoveFast;
		Move.Units = BlueUnits();
		Move.TargetLocation = FVector(6500.f, 7000.f, 0.f);
		TestTrue(TEXT("Marschbefehl angenommen"), World()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Move).IsAccepted());
		return true;
	}));

	// Waehrend des Marsches jeden Frame pruefen, bis alle stehen und der Befehl erledigt ist
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	Wait(TEXT("Marsch abgeschlossen"), [World, State, BlueUnits, SampleObstacles]()
	{
		SampleObstacles();
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		if (World()->GetSubsystem<UMilCommandSubsystem>()->NumActiveCommands() > 0) { return false; }
		for (const FMilUnitId Unit : BlueUnits())
		{
			if (Store.FindOrderState(Unit)->State != MilSimTags::UnitState_Idle) { return false; }
		}
		return true;
	});

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, BlueUnits]()
	{
		if (State->bFailed) { return true; }
		TestEqual(FString::Printf(TEXT("Keine Einheit in einem Hindernis (%d Stichproben%s%s)"), State->Samples,
			State->FirstViolation.IsEmpty() ? TEXT("") : TEXT(", erste: "), *State->FirstViolation), State->Violations, 0);

		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		const TArray<FMilUnitId> Units = BlueUnits();
		float MinDistance = TNumericLimits<float>::Max();
		FVector Centroid = FVector::ZeroVector;
		for (int32 a = 0; a < Units.Num(); ++a)
		{
			Centroid += Store.FindTransform(Units[a])->Location;
			for (int32 b = a + 1; b < Units.Num(); ++b)
			{
				MinDistance = FMath::Min(MinDistance, static_cast<float>(FVector::Dist2D(Store.FindTransform(Units[a])->Location, Store.FindTransform(Units[b])->Location)));
			}
		}
		Centroid /= FMath::Max(1, Units.Num());
		TestTrue(FString::Printf(TEXT("Keine Ueberlappung am Ziel (min. %.0f cm)"), MinDistance), MinDistance >= 79.f);
		TestTrue(FString::Printf(TEXT("Zug hinter dem Gebaeude angekommen (%s)"), *Centroid.ToCompactString()), FVector::Dist2D(Centroid, FVector(6500, 7000, 0)) < 1500.f);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
