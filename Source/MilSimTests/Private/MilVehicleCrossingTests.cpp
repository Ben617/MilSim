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
#include "MilCrewSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest 2026-11-20 ("auf der Bruecke ineinander stecken geblieben, manche Fahrzeuge bewegen sich nicht mehr"):
// eine deutsche Panzerkompanie (14 Leopard, aufgesessen) faehrt im Keil ueber die Strassenbruecke der Talkarte.
// Gemessen: wie nah sich Fahrzeuge auf der Bruecke kommen, wie viele ihren Weg aufgeben und wie viele ankommen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleCrossingTest, "MilSim.Game.Integration.VehicleCrossing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	struct FVehicleCrossingRun
	{
		FMilOrgId Org;
		TArray<FMilUnitId> Units;
		int32 Bridge = INDEX_NONE;
		FVector Axis = FVector::ForwardVector;
		FVector Goal = FVector::ZeroVector;
		TArray<FMilVehicleId> Vehicles;
	};
}

bool FMilVehicleCrossingTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	const TSharedRef<FVehicleCrossingRun> Run = MakeShared<FVehicleCrossingRun>();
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
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_PzKp.DA_Org_DEU_PzKp"));
		if (!TestNotNull(TEXT("Panzerkompanie geladen"), Template))
		{
			return true;
		}
		Run->Org = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator(0.f, Bridge.Yaw, 0.f), Start), 600.f);
		W->GetSubsystem<UMilCrewSubsystem>()->MountImmediately(Run->Org);
		Orgs->GetModel().CollectUnitsRecursive(Run->Org, Run->Units);
		Orgs->GetModel().CollectVehiclesRecursive(Run->Org, Run->Vehicles);
		AddInfo(FString::Printf(TEXT("Panzerkompanie mit %d Fahrzeugen 120 m vor der Bruecke"), Run->Vehicles.Num()));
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
		Submit(MilSimTags::Command_Move, Run->Goal, FGameplayTag());
		const FMilVehicleStore& VStore = W->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const FMilStructureState& Bridge = Engineering->GetStructures()[Run->Bridge];
		const float StepSeconds = Simulation->GetClock().GetStepSeconds();
		float MinGap = TNumericLimits<float>::Max();
		FString MinGapInfo;
		int32 MaxOnBridge = 0;
		TSet<FMilVehicleId> Crossed, GaveUp;
		const int32 MaxSteps = 20 * 300;	// 5 Minuten
		int32 Step = 0;
		for (; Step < MaxSteps; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			TArray<FVector, TInlineAllocator<16>> On;
			TArray<int32, TInlineAllocator<16>> OnIdx;
			for (const FMilVehicleId V : Run->Vehicles)
			{
				const int32 i = VStore.IndexOf(V);
				if (i == INDEX_NONE)
				{
					continue;
				}
				const FVector P = VStore.GetTransforms()[i].Location;
				if (Engineering->FindCrossingAt(P) == &Bridge)
				{
					On.Add(P);
					OnIdx.Add(i);
				}
				if (FVector::DotProduct(P - Bridge.Location, Run->Axis) > Bridge.Definition->HalfExtent.X)
				{
					Crossed.Add(V);
				}
				const FMilVehicleMotion& M = VStore.GetMotions()[i];
				if (!Crossed.Contains(V) && !M.Waypoints.IsValidIndex(M.NextWaypoint) && Step > 200)
				{
					GaveUp.Add(V);
				}
			}
			MaxOnBridge = FMath::Max(MaxOnBridge, On.Num());
			for (int32 a = 0; a < On.Num(); ++a)
			{
				for (int32 b = a + 1; b < On.Num(); ++b)
				{
					const float Gap = static_cast<float>(FVector::Dist2D(On[a], On[b]));
					if (Gap < MinGap)
					{
						MinGap = Gap;
						const FMilVehicleMotion& MA = VStore.GetMotions()[OnIdx[a]];
						const FMilVehicleMotion& MB = VStore.GetMotions()[OnIdx[b]];
						MinGapInfo = FString::Printf(TEXT("%.1f m bei %.0f s: #%d v=%.0f wait=%.1f wp=%d/%d yaw=%.0f | #%d v=%.0f wait=%.1f wp=%d/%d yaw=%.0f"),
							Gap / 100.f, Step * StepSeconds, OnIdx[a], MA.Speed, MA.YieldSeconds, MA.NextWaypoint, MA.Waypoints.Num(), VStore.GetTransforms()[OnIdx[a]].Yaw,
							OnIdx[b], MB.Speed, MB.YieldSeconds, MB.NextWaypoint, MB.Waypoints.Num(), VStore.GetTransforms()[OnIdx[b]].Yaw);
					}
				}
			}
			if (Crossed.Num() == Run->Vehicles.Num())
			{
				break;
			}
		}
		AddInfo(FString::Printf(TEXT("Fahrzeuge: %d von %d ueber der Bruecke nach %.0f s; hoechstens %d zugleich darauf; kleinster Abstand dort %.1f m; %d ohne Weg vor der Bruecke stehen geblieben"),
			Crossed.Num(), Run->Vehicles.Num(), Step * StepSeconds, MaxOnBridge, MinGap < 1e8f ? MinGap / 100.f : -1.f, GaveUp.Num()));
		TestEqual(TEXT("alle Fahrzeuge kommen ueber die Bruecke"), Crossed.Num(), Run->Vehicles.Num());
		AddInfo(TEXT("Engste Stelle: ") + MinGapInfo);
		TestEqual(TEXT("kein Fahrzeug gibt seinen Weg auf"), GaveUp.Num(), 0);
		TestTrue(FString::Printf(TEXT("auf der Bruecke kein Fahrzeug im anderen (kleinster Abstand %.1f m, verlangt ueber 5 m)"), MinGap / 100.f), MinGap > 500.f);
		// FK-4 Traglast: zugleich auf der Bruecke hoechstens so viele, wie sie traegt (Traglast / schwerstes Fahrzeug)
		float Heaviest = 0.f;
		for (const FMilVehicleId V : Run->Vehicles)
		{
			const int32 i = VStore.IndexOf(V);
			Heaviest = i != INDEX_NONE ? FMath::Max(Heaviest, VStore.GetDefinitions()[i]->WeightTons) : Heaviest;
		}
		const int32 Allowed = FMath::Max(1, FMath::FloorToInt(Bridge.Definition->BridgeLoadTons / FMath::Max(Heaviest, 1.f)));
		AddInfo(FString::Printf(TEXT("FK-4: Traglast %.0f t, schwerstes Fahrzeug %.1f t -> hoechstens %d zugleich"), Bridge.Definition->BridgeLoadTons, Heaviest, Allowed));
		TestTrue(FString::Printf(TEXT("Traglast eingehalten: hoechstens %d zugleich auf der Bruecke (%d)"), Allowed, MaxOnBridge), MaxOnBridge <= Allowed);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
