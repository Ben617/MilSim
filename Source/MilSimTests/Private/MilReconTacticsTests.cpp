#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilReportSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel AU (AU-M4): Ein deutscher Spaehtrupp Fennek klaert gegen eine feindliche Gruppe auf.
// - aufgesessen, Feuer halten, solange er unentdeckt ist
// - meldet gesichtete Gegner (Meldung "meldet Feind")
// - sieht ihn der Gegner, weicht er zum letzten Beobachtungshalt aus und darf das Feuer erwidern
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReconTacticsTest, "MilSim.Game.Integration.ReconTactics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilReconTacticsTest::RunTest(const FString& Parameters)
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
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilPerceptionSubsystem* Perception = W ? W->GetSubsystem<UMilPerceptionSubsystem>() : nullptr;
		UMilCrewSubsystem* Crew = W ? W->GetSubsystem<UMilCrewSubsystem>() : nullptr;
		if (!Orgs || !Commands || !Units || !Simulation || !Perception || !Crew)
		{
			return false;
		}
		const UMilOrgTemplate* Recon = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_TeamRecon.DA_Org_DEU_TeamRecon"));
		const UMilOrgTemplate* Enemy = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Fireteam.DA_Org_Fireteam"));
		if (!TestNotNull(TEXT("Spaehtrupp Fennek"), Recon) || !TestNotNull(TEXT("Gegner"), Enemy))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const FVector Start(-3000.f, 5000.f, 0.f);
		const FVector EnemyAt = Start + FVector(30000.f, 0.f, 0.f);		// 300 m voraus
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Recon, Blue, FTransform(FRotator::ZeroRotator, Start), 300.f);
		const FMilOrgId Foe = Orgs->SpawnFromTemplate(*Enemy, Red, FTransform(FRotator(0.f, 180.f, 0.f), EnemyAt), 300.f);
		Crew->MountImmediately(Team);	// Spaehwagen: aufgesessen
		Simulation->RunStepsImmediately(40);
		TArray<FMilUnitId> TeamUnits, FoeUnits;
		Orgs->GetModel().CollectUnitsRecursive(Team, TeamUnits);
		Orgs->GetModel().CollectUnitsRecursive(Foe, FoeUnits);
		if (!TestTrue(TEXT("beide stehen"), TeamUnits.Num() > 1 && FoeUnits.Num() > 1))
		{
			return true;
		}
		int32 Mounted = 0;
		for (const FMilUnitId Unit : TeamUnits)
		{
			Mounted += Crew->IsMounted(Unit) ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("Spaehtrupp: %d Soldaten, %d aufgesessen"), TeamUnits.Num(), Mounted));
		TestTrue(TEXT("der Spaehtrupp sitzt im Fennek"), Mounted > 0);

		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Recon;
		Request.Units = TeamUnits;
		Request.TargetLocation = Start + FVector(80000.f, 0.f, 0.f);	// 800 m: durch den Gegner hindurch
		Request.bImmediate = true;
		if (!TestTrue(TEXT("Aufklaerungsbefehl angenommen"), Commands->SubmitRequest(Request).IsAccepted()))
		{
			return true;
		}
		Simulation->RunStepsImmediately(5);
		TestEqual(TEXT("eine laufende Aufklaerung"), Commands->GetNumReconRuns(), 1);
		bool bHolding = true;
		for (const FMilUnitId Unit : TeamUnits)
		{
			bHolding &= Units->GetStore().FindCombat(Unit)->ROE == MilSimTags::ROE_HoldFire;
		}
		TestTrue(TEXT("Feuer halten, solange unentdeckt"), bHolding);

		// Bis zur ersten Feindmeldung (hoechstens 90 s); naechste Annaeherung an den Gegner mitschreiben
		double Closest = TNumericLimits<double>::Max();
		auto Track = [&]()
		{
			FVector C;
			if (Units->GetStore().ComputeCentroid(TeamUnits, C))
			{
				Closest = FMath::Min(Closest, FVector::Dist2D(C, EnemyAt));
			}
		};
		for (int32 Step = 0; Step < 1800 && Commands->GetReconContactReports() == 0; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			Track();
		}
		TestTrue(TEXT("der Spaehtrupp meldet den Feind"), Commands->GetReconContactReports() > 0);
		TArray<FMilReport> Recent;
		W->GetSubsystem<UMilReportSubsystem>()->GetRecent(Blue, 600.f, Recent);
		const bool bReported = Recent.ContainsByPredicate([](const FMilReport& R) { return R.Text.Contains(TEXT("meldet Feind")); });
		TestTrue(TEXT("Meldung in der Liste"), bReported);
		for (const FMilReport& R : Recent)
		{
			AddInfo(FString::Printf(TEXT("Meldung: %s"), *R.Text));
		}

		// Der Gegner entdeckt den Trupp - von selbst (Karte mit weiteren Einheiten) oder hier deterministisch gemeldet
		for (int32 Step = 0; Step < 200 && Commands->GetReconEvasions() == 0; ++Step)
		{
			for (const FMilUnitId Unit : TeamUnits)
			{
				Perception->ReportSeen(Red, Unit, Units->GetStore().FindTransform(Unit)->Location);
			}
			Simulation->RunStepsImmediately(1);
			Track();
		}
		TestEqual(TEXT("entdeckt: der Trupp weicht einmal aus"), Commands->GetReconEvasions(), 1);
		TestEqual(TEXT("die Aufklaerung ist beendet"), Commands->GetNumReconRuns(), 0);
		bool bFree = true;
		for (const FMilUnitId Unit : TeamUnits)
		{
			bFree &= Units->GetStore().FindCombat(Unit)->ROE == MilSimTags::ROE_FireAtWill;
		}
		TestTrue(TEXT("nach der Entdeckung darf er das Feuer erwidern"), bFree);
		Simulation->RunStepsImmediately(600);	// 30 s
		FVector After;
		Units->GetStore().ComputeCentroid(TeamUnits, After);
		const float Gain = static_cast<float>(FVector::Dist2D(After, EnemyAt) - Closest);
		AddInfo(FString::Printf(TEXT("Abstand zum Gegner: naechste Annaeherung %.0f m, nach dem Ausweichen %.0f m"),
			Closest / 100.0, FVector::Dist2D(After, EnemyAt) / 100.0));
		TestTrue(TEXT("er hat sich vom Gegner abgesetzt (mehr als 50 m)"), Gain > 5000.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
