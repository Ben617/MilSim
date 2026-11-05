#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilBattery.h"
#include "MilCombatSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// KA-M8 (C1): Eine Feueranforderung geht an die ganze Batterie. Vorher nahm sie genau ein Rohr - drei
// Moersertrupps eines Zuges feuerten nur, wenn der Spieler drei Anforderungen stellte.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBatteryIntegrationTest, "MilSim.Game.Integration.Battery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBatteryIntegrationTest::RunTest(const FString& Parameters)
{
	// Kampf bleibt an: Der Steilfeuerablauf (Aufbau, Einschiessen, Wartezeit der Batterie) laeuft im
	// Kampfschritt. Nur die Verbands-KI ist aus, damit niemand die Moerser verlegt.
	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilCombatSubsystem* Combat = World ? World->GetSubsystem<UMilCombatSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Orgs || !Combat || !Simulation || !Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		const UMilOrgTemplate* MortarTeam = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamMortar.DA_Org_TeamMortar"));
		if (!TestNotNull(TEXT("Vorlage Moersertrupp geladen"), MortarTeam))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		// Elternverband: der blaue Zug der Testkarte. Ohne ihn gibt es keine Batterie - ein Moersertrupp hat
		// genau ein Rohr, erst die Geschwistertrupps eines Zuges bilden eine Feuerstellung.
		FMilOrgId Platoon;
		const FGameplayTag PlatoonEchelon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Platoon"));
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs())
		{
			const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Root);
			if (Node && Node->Faction == Blue && Node->Echelon == PlatoonEchelon && !Platoon.IsValid())
			{
				Platoon = Root;
			}
		}
		if (!TestTrue(TEXT("Blauer Zug gefunden"), Platoon.IsValid()))
		{
			return true;
		}
		// Drei Moersertrupps, 300 m hinter der eigenen Front, dem Zug unterstellt
		TArray<FMilOrgId> Teams;
		for (int32 i = 0; i < 3; ++i)
		{
			const FMilOrgId Team = Orgs->SpawnFromTemplate(*MortarTeam, Blue,
				FTransform(FRotator::ZeroRotator, FVector(-30000.f, -5000.f + i * 5000.f, 0.f)), 250.f);
			if (Team.IsValid() && Orgs->AttachOrg(Team, Platoon) == EMilOrgResult::Ok)
			{
				Teams.Add(Team);
			}
		}
		if (!TestEqual(TEXT("Drei Moersertrupps unterstellt"), Teams.Num(), 3))
		{
			return true;
		}
		Simulation->RunStepsImmediately(2);

		// Rohre der Trupps: der Moerserschuetze traegt die Steilfeuerwaffe
		FMilUnitStore& Store = Units->GetStoreMutable();
		TArray<int32> Tubes;
		for (const FMilOrgId Team : Teams)
		{
			TArray<FMilUnitId> Members;
			Orgs->GetModel().CollectUnitsRecursive(Team, Members);
			for (const FMilUnitId Member : Members)
			{
				const int32 Index = Store.IndexOf(Member);
				if (Index != INDEX_NONE && Store.GetSecondary()[Index].Weapon
					&& Store.GetSecondary()[Index].Weapon->Secondary.bIndirect)
				{
					Tubes.Add(Index);
				}
			}
		}
		if (!TestEqual(TEXT("Drei Rohre in der Batterie"), Tubes.Num(), 3))
		{
			return true;
		}
		const FMilSecondaryWeaponParams& P = Store.GetSecondary()[Tubes[0]].Weapon->Secondary;
		const FMilBatteryParams& B = GetDefault<UMilSimSettings>()->Battery;
		AddInfo(FString::Printf(TEXT("Batterie: %d Rohre, Auftrag %d Schuss je Rohr, Einschiessen %d Schuss / %.0f s, Versatz %.1f s"),
			Tubes.Num(), P.FireMissionRounds, B.SpotRounds, B.SpotSeconds, B.SalvoSpacingSeconds));

		// Feueranforderung: ein Ziel 700 m vor der Feuerstellung (Moerser: 80 m bis ~2,3 km)
		const FVector Target(40000.f, 0.f, 0.f);
		TArray<FMilUnitId> Requesters;
		Orgs->GetModel().CollectUnitsRecursive(Platoon, Requesters);
		const FString Chosen = Combat->RequestFireMission(Blue, Requesters, Target);
		if (!TestFalse(TEXT("Feueranforderung angenommen"), Chosen.IsEmpty()))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Uebernimmt: %s"), *Chosen));

		// Alle drei Rohre haben denselben Auftrag; eines schiesst sich ein, die anderen warten
		int32 Active = 0, Waiting = 0, SpotRounds = 0;
		for (const int32 Tube : Tubes)
		{
			const FMilFireMission& Mission = Store.GetSecondary()[Tube].Mission;
			Active += Mission.IsActive() ? 1 : 0;
			Waiting += Mission.IsWaiting() ? 1 : 0;
			if (Mission.IsActive() && !Mission.IsWaiting())
			{
				SpotRounds = Mission.RoundsLeft;
				TestTrue(TEXT("Einschiessendes Rohr zielt auf das angeforderte Ziel"),
					FVector::Dist2D(Mission.Target, Target) < 1.f);
			}
		}
		TestEqual(TEXT("Alle drei Rohre im Auftrag"), Active, 3);
		TestEqual(TEXT("Zwei Rohre warten auf die Korrektur"), Waiting, 2);
		TestEqual(TEXT("Das einschiessende Rohr hat den Zuschlag"), SpotRounds, P.FireMissionRounds + B.SpotRounds);

		// Ablauf: Aufbau (15 s) + Einschiessen; danach muessen alle Rohre geschossen haben
		const int32 Before = Combat->GetFactionStats(Blue).IndirectShots;
		Simulation->RunStepsImmediately(static_cast<int32>((P.SetupSeconds + B.SpotSeconds + 30.f) * 20.f));
		const int32 Fired = Combat->GetFactionStats(Blue).IndirectShots - Before;
		int32 Done = 0;
		for (const int32 Tube : Tubes)
		{
			Done += Store.GetSecondary()[Tube].Mission.IsWaiting() ? 0 : 1;
		}
		AddInfo(FString::Printf(TEXT("%d Steilfeuerschuss aus %d Rohren"), Fired, Done));
		TestEqual(TEXT("Kein Rohr wartet mehr"), Done, 3);
		// Ein einzelnes Rohr haette hoechstens FireMissionRounds Schuss abgegeben
		TestTrue(FString::Printf(TEXT("Mehr Schuss als ein Rohr allein (%d > %d)"), Fired, P.FireMissionRounds),
			Fired > P.FireMissionRounds);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); MilTest::SetCombatEnabled(true); return true; }));
	return true;
}

#endif
