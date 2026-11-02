#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilStructure.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest-Befunde S3-1 und S3-2 (Benutzer, 2026-11-02): "Beim Aussteigen faehrt das Fahrzeug sinnlos
// herum" und "die Einheiten bleiben beim Absitzen am Fahrzeug haengen". Beides ist messbar: Wie weit steht
// ein Abgesessener vom Fahrzeug weg, und wie weit faehrt das Fahrzeug, wenn die Gruppe stehen bleibt?
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDismountSpreadTest, "MilSim.Game.Integration.DismountSpread",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDismountSpreadTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilVehicleSubsystem* Vehicles = W ? W->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
		UMilCrewSubsystem* Crew = W ? W->GetSubsystem<UMilCrewSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Units || !Orgs || !Vehicles || !Crew || !Commands || !Simulation || Units->GetStore().Num() == 0)
		{
			return false;
		}
		const FMilUnitStore& Store = Units->GetStore();
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FVector At(-3000.f, 5000.f, 0.f);	// freies Gelaende der Testkarte
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, At), 250.f);
		Simulation->RunStepsImmediately(10);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		TArray<FMilVehicleId> Jeeps;
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			if (VStore.GetIdentities()[v].Faction == Blue)
			{
				Jeeps.Add(VStore.GetIdentities()[v].Id);
			}
		}
		if (!TestTrue(TEXT("Gruppe und Fahrzeug stehen"), SquadUnits.Num() > 4 && Jeeps.Num() > 0))
		{
			return true;
		}

		auto Submit = [&](const FGameplayTag& Type, const TArray<FMilUnitId>& Who)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = Who;
			Request.bImmediate = true;
			Commands->SubmitRequest(Request);
		};
		auto CountMounted = [&]()
		{
			int32 Count = 0;
			for (const FMilUnitId U : SquadUnits)
			{
				Count += Crew->IsMounted(U) ? 1 : 0;
			}
			return Count;
		};

		Submit(MilSimTags::Command_Mount, SquadUnits);
		for (int32 i = 0; i < 400 && CountMounted() == 0; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		if (!TestTrue(FString::Printf(TEXT("aufgesessen (%d von %d)"), CountMounted(), SquadUnits.Num()), CountMounted() > 0))
		{
			return true;
		}
		Simulation->RunStepsImmediately(100);

		Submit(MilSimTags::Command_Dismount, SquadUnits);
		for (int32 i = 0; i < 600 && CountMounted() > 0; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestEqual(TEXT("alle abgesessen"), CountMounted(), 0);
		Simulation->RunStepsImmediately(40);	// zwei Sekunden auseinandergehen

		// (1) Wie weit steht ein Abgesessener vom Fahrzeug? Der Sitzpunkt liegt **im** Fahrzeug; wer dort
		// stehen bleibt, haengt darin fest.
		// Ein Fahrzeug ist laenglich (Jeep 4,9 x 2,2 m): Der Abstand zur Mitte sagt nichts. Gemessen wird
		// gegen den **Umriss** - wer neben der Tuer steht, ist 2,3 m von der Mitte weg und trotzdem drausssen.
		float Nearest = TNumericLimits<float>::Max();
		int32 Inside = 0;
		for (const FMilUnitId U : SquadUnits)
		{
			const FVector Where = Store.FindTransform(U)->Location;
			for (const FMilVehicleId Jeep : Jeeps)
			{
				const FMilVehicleTransform* T = VStore.FindTransform(Jeep);
				const UMilVehicleDefinition* Definition = VStore.FindDefinition(Jeep);
				if (!T || !Definition)
				{
					continue;
				}
				Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist2D(Where, T->Location)));
				Inside += MilSim::Structure::Contains(T->Location, T->Yaw,
					FVector2D(Definition->Dimensions.X, Definition->Dimensions.Y) * 0.5f, Where, 0.f) ? 1 : 0;
			}
		}
		AddInfo(FString::Printf(TEXT("Abgesessene: naechster %.1f m von der Fahrzeugmitte, %d im Umriss"),
			Nearest / 100.f, Inside));
		TestEqual(TEXT("niemand steht im Fahrzeug"), Inside, 0);

		// (2) Die Gruppe bleibt stehen - dann hat auch das Fahrzeug keinen Grund zu fahren.
		FVector Before = FVector::ZeroVector;
		VStore.FindTransform(Jeeps[0]) ? Before = VStore.FindTransform(Jeeps[0])->Location : Before;
		float Driven = 0.f;
		FVector Last = Before;
		for (int32 Second = 0; Second < 60; ++Second)
		{
			Simulation->RunStepsImmediately(20);
			if (const FMilVehicleTransform* T = VStore.FindTransform(Jeeps[0]))
			{
				Driven += static_cast<float>(FVector::Dist2D(Last, T->Location));
				Last = T->Location;
			}
		}
		AddInfo(FString::Printf(TEXT("Gruppe steht - Fahrzeug in 60 s: %.0f m gefahren, %.0f m vom Ausgangspunkt entfernt"),
			Driven / 100.f, FVector::Dist2D(Before, Last) / 100.f));
		// Die Gruppe steht; das Fahrzeug darf sich setzen, aber nicht umherfahren.
		TestTrue(FString::Printf(TEXT("das Fahrzeug faehrt nicht umher (%.0f m)"), Driven / 100.f), Driven < 3000.f);

		// (3) Der Fall aus dem Spieltest: Absitzen **waehrend der Fahrt**. Der Fahrauftrag des Fahrzeugs
		// stammt vom Marsch der aufgesessenen Gruppe - wenn er bestehen bleibt, faehrt es allein weiter.
		Submit(MilSimTags::Command_Mount, SquadUnits);
		for (int32 i = 0; i < 600 && CountMounted() < SquadUnits.Num() - 2; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("wieder aufgesessen: %d von %d"), CountMounted(), SquadUnits.Num()));
		FMilCommandRequest Drive;
		Drive.IssuerFaction = Blue;
		Drive.CommandType = MilSimTags::Command_Move;
		Drive.Units = SquadUnits;
		Drive.TargetLocation = At + FVector(40000.f, 0.f, 0.f);	// 400 m nach Osten
		Drive.bImmediate = true;
		Commands->SubmitRequest(Drive);
		Simulation->RunStepsImmediately(200);	// 10 s fahren
		const FVector AtDismount = VStore.FindTransform(Jeeps[0])->Location;
		Submit(MilSimTags::Command_Dismount, SquadUnits);
		for (int32 i = 0; i < 600 && CountMounted() > 0; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		FVector LastDriving = VStore.FindTransform(Jeeps[0])->Location;
		float DrivenAfter = 0.f;
		for (int32 Second = 0; Second < 60; ++Second)
		{
			Simulation->RunStepsImmediately(20);
			if (const FMilVehicleTransform* T = VStore.FindTransform(Jeeps[0]))
			{
				DrivenAfter += static_cast<float>(FVector::Dist2D(LastDriving, T->Location));
				LastDriving = T->Location;
			}
		}
		FVector SquadCentre;
		Store.ComputeCentroid(SquadUnits, SquadCentre);
		AddInfo(FString::Printf(TEXT("nach dem Absitzen in Fahrt: Fahrzeug %.0f m gefahren, steht %.0f m von der Gruppe und %.0f m vom Absitzort"),
			DrivenAfter / 100.f, FVector::Dist2D(SquadCentre, LastDriving) / 100.f,
			FVector::Dist2D(AtDismount, LastDriving) / 100.f));
		// Es darf der Gruppe folgen (Unterstuetzung, A-M3) - aber nicht zu einem Ziel weiterfahren, das die
		// abgesessene Gruppe gar nicht mehr hat.
		TestTrue(FString::Printf(TEXT("das Fahrzeug bleibt bei der Gruppe (%.0f m)"),
			FVector::Dist2D(SquadCentre, LastDriving) / 100.f),
			FVector::Dist2D(SquadCentre, LastDriving) < 2.f * UMilCrewSubsystem::SupportDistance);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
