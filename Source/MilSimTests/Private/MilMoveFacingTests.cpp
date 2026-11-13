#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Zielausrichtung (Korrektur 2026-11-13): Ein Bewegungsbefehl mit vorgegebener Front (Ziehen mit der rechten
// Maustaste bzw. Strg + Mausrad) richtet Soldaten und mitfahrende Fahrzeuge am Ziel darauf aus - nicht auf die
// Richtung vom Schwerpunkt zum Ziel. Ohne Vorgabe bleibt es wie bisher (Front zum Ziel).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMoveFacingTest, "MilSim.Game.Integration.MoveFacing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilMoveFacingTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!UnitSys || UnitSys->GetStore().Num() == 0)
		{
			return false;
		}
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		const FMilUnitStore& Store = UnitSys->GetStore();
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Vorlage"), Template))
		{
			return true;
		}
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-5000.f, 0.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Units;
		Orgs->GetModel().CollectUnitsRecursive(Squad, Units);
		const TArray<FMilVehicleId> Jeeps = Orgs->GetModel().FindOrg(Squad)->Vehicles;
		if (!TestTrue(TEXT("Gruppe mit Fahrzeugen"), Units.Num() > 0 && Jeeps.Num() > 0))
		{
			return true;
		}
		auto Submit = [&](bool bYaw, float Yaw, const FVector& Target)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_Move;
			Request.Units = Units;
			Request.Vehicles = Jeeps;
			Request.TargetLocation = Target;
			Request.bHasTargetYaw = bYaw;
			Request.TargetYaw = Yaw;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(2);
		};
		// Anker der Soldaten: deren Front am Ziel
		auto AnchorYaws = [&](TArray<float>& Out)
		{
			Out.Reset();
			for (const FMilUnitId Unit : Units)
			{
				const FMilUnitOrderState* Order = Store.FindOrderState(Unit);
				if (Order && Order->bHasTargetYaw)
				{
					Out.Add(Order->TargetYaw);
				}
			}
		};
		auto Near = [](float A, float B) { return FMath::Abs(FRotator::NormalizeAxis(A - B)) < 1.f; };

		// (1) Ohne Vorgabe: Ziel im Osten -> Front nach Osten (0 Grad)
		Submit(false, 0.f, FVector(1000.f, 0.f, 0.f));
		TArray<float> Yaws;
		AnchorYaws(Yaws);
		TestTrue(TEXT("ohne Vorgabe: Anker vorhanden"), Yaws.Num() > 0);
		for (const float Y : Yaws)
		{
			TestTrue(FString::Printf(TEXT("ohne Vorgabe: Front zum Ziel (%.0f Grad)"), Y), Near(Y, 0.f));
		}

		// (2) Vorgabe 90 Grad (nach Norden), Ziel weiterhin im Osten
		Submit(true, 90.f, FVector(2000.f, 0.f, 0.f));
		AnchorYaws(Yaws);
		TestTrue(TEXT("mit Vorgabe: Anker vorhanden"), Yaws.Num() > 0);
		for (const float Y : Yaws)
		{
			TestTrue(FString::Printf(TEXT("mit Vorgabe: Soldaten-Front 90 Grad (%.0f)"), Y), Near(Y, 90.f));
		}
		// Die Fahrzeuge bekommen ihren Fahrbefehl einige Schritte spaeter (folgen der abgesessenen Gruppe)
		Simulation->RunStepsImmediately(20);
		int32 Aligned = 0;
		for (const FMilVehicleId Jeep : Jeeps)
		{
			const FMilVehicleMotion* Motion = VStore.FindMotion(Jeep);
			if (Motion && Motion->bHasFinalYaw && Near(Motion->FinalYaw, 90.f))
			{
				++Aligned;
			}
			else if (Motion)
			{
				AddInfo(FString::Printf(TEXT("Fahrzeug: Endausrichtung %s %.0f"), Motion->bHasFinalYaw ? TEXT("ja") : TEXT("nein"), Motion->FinalYaw));
			}
		}
		TestEqual(TEXT("mit Vorgabe: Fahrzeuge richten sich am Ziel auf 90 Grad aus"), Aligned, Jeeps.Num());
		return true;
	}));
	return true;
}

#endif
