#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilAirSupportSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilCommandBarLayout.h"
#include "MilCommandSubsystem.h"
#include "MilCommandTypes.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitStore.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// FU-M1: Befehle aus dem Panel Feuerunterstuetzung sind ohne Einheiten gueltig (der Spieler fordert selbst an);
// die Feueranforderung der Einheiten (KI) braucht weiter eigene Einheiten. Die Feuerschaltflaechen stehen nicht
// mehr in der Befehlsleiste.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFireSupportPanelTypesTest, "MilSim.Core.Commands.FireSupportPanel",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFireSupportPanelTypesTest::RunTest(const FString& Parameters)
{
	FMilUnitStore Store;
	FMilCommandRequest Request;
	Request.IssuerFaction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
	Request.TargetLocation = FVector(1000.f, 0.f, 0.f);
	TArray<FMilUnitId> Units;
	for (const FGameplayTag& Type : { MilSimTags::Command_FireSupport.GetTag(), MilSimTags::Command_CeaseFire.GetTag(), MilSimTags::Command_AirStrike.GetTag() })
	{
		Request.CommandType = Type;
		TestTrue(FString::Printf(TEXT("%s ist ein Panelbefehl"), *Type.ToString()), MilSim::Commands::IsPanelType(Type));
		TestEqual(FString::Printf(TEXT("%s ohne Einheiten gueltig"), *Type.ToString()), MilSim::Commands::Validate(Request, Store, Units),
			EMilCommandRejectReason::None);
	}
	TestTrue(TEXT("Steilfeuer braucht ein Ziel"), MilSim::Commands::RequiresTarget(MilSimTags::Command_FireSupport));
	TestTrue(TEXT("Luftunterstuetzung braucht ein Ziel"), MilSim::Commands::RequiresTarget(MilSimTags::Command_AirStrike));
	Request.CommandType = MilSimTags::Command_FireMission;
	TestFalse(TEXT("Feueranforderung der Einheiten ist kein Panelbefehl"), MilSim::Commands::IsPanelType(Request.CommandType));
	TestEqual(TEXT("Feueranforderung ohne Einheiten abgelehnt"), MilSim::Commands::Validate(Request, Store, Units), EMilCommandRejectReason::NoUnits);
	TestFalse(TEXT("Feueranforderung nicht mehr in der Befehlsleiste"), MilSim::CommandBar::HasEntry(MilSimTags::Command_FireMission));
	return true;
}

// FU-M1 im PIE: Moersertrupp weit weg von jedem eigenen Soldaten. Die KI-Anforderung aus 1,5 km ohne Funker geht
// nicht durch, die Anforderung aus dem Panel schon (gewaehlte Waffe, Schusszahl). Feuer einstellen beendet den
// Auftrag, ein Ziel ausser Reichweite wird abgelehnt. Luftunterstuetzung aus dem Vorgabevorrat der Einstellungen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFireSupportPanelIntegrationTest, "MilSim.Game.Integration.FireSupportPanel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFireSupportPanelIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		UMilAirSupportSubsystem* Air = World->GetSubsystem<UMilAirSupportSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		auto Submit = [&](const FGameplayTag& Type, const FVector& Target, FMilUnitId Weapon = FMilUnitId(), int32 Rounds = 0)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.TargetLocation = Target;
			Request.TargetUnit = Weapon;
			Request.FireRounds = Rounds;
			const FMilCommandResult Result = Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
			return Result;
		};

		// Moersertrupp 2,5 km westlich, Ziel 2 km oestlich davon - kein eigener Soldat in Rufweite des Moersers
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamMortar.DA_Org_TeamMortar"));
		if (!TestNotNull(TEXT("Moersertrupp"), Template))
		{
			return true;
		}
		const FVector MortarAt(-250000.f, 0.f, 0.f);
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, MortarAt), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Members;
		Orgs->GetModel().CollectUnitsRecursive(Team, Members);
		Formations->SetDetached(Members, true);
		const FMilUnitId* Gunner = Members.FindByPredicate([&](FMilUnitId U) { const FMilUnitSecondary* S = Store.FindSecondary(U); return S && S->Weapon && S->Weapon->Secondary.bIndirect; });
		if (!TestNotNull(TEXT("Moerserschuetze"), Gunner))
		{
			return true;
		}
		const FVector Location = Store.FindTransform(*Gunner)->Location;
		const FVector Target = Location + FVector(FMath::Min(200000.f, Store.FindSecondary(*Gunner)->Weapon->Stats.MaxRange * 0.6f), 0.f, 0.f);

		// Panel: alle Steilfeuerwaffen der Seite, unabhaengig von der Auswahl
		TArray<UMilCombatSubsystem::FFireSupportStatus> All;
		Combat->GetAllFireSupport(Blue, All);
		const UMilCombatSubsystem::FFireSupportStatus* Line = All.FindByPredicate([&](const UMilCombatSubsystem::FFireSupportStatus& L) { return L.Unit == *Gunner; });
		if (TestNotNull(TEXT("Moerser in der Liste des Panels"), Line))
		{
			TestTrue(TEXT("feuerbereit"), Line->bReady);
			TestTrue(TEXT("Reichweite bekannt"), Line->MaxRange > Line->MinRange);
		}

		// KI-Weg unveraendert: ein Soldat am Ursprung (2,5 km entfernt, ohne Funker) erreicht den Moerser nicht
		TArray<FMilUnitId> Others;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			if (Identity.Faction == Blue && !Members.Contains(Identity.Id))
			{
				Others.Add(Identity.Id);
			}
		}
		FGameplayTagContainer Radio;
		Radio.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Radio")));
		const FMilUnitId* Caller = Others.FindByPredicate([&](FMilUnitId U) { return !Units->HasAnyAbility(U, Radio); });
		if (Caller)
		{
			TestTrue(TEXT("Anforderung einer Einheit ausser Rufweite: keine Waffe"),
				Combat->RequestFireMission(Blue, { *Caller }, Target, 0, *Gunner).IsEmpty());
		}

		// Panel: gewaehlte Waffe, drei Schuss
		TestTrue(TEXT("Steilfeuer aus dem Panel angenommen"), Submit(MilSimTags::Command_FireSupport, Target, *Gunner, 3).IsAccepted());
		TestEqual(TEXT("Auftrag beim Moerserschuetzen: drei Schuss"), Store.FindSecondary(*Gunner)->Mission.RoundsLeft, 3);
		TestTrue(TEXT("Rueckmeldung: angenommen"), Commands->GetLastPanelReport().bAccepted);
		Combat->GetAllFireSupport(Blue, All);
		Line = All.FindByPredicate([&](const UMilCombatSubsystem::FFireSupportStatus& L) { return L.Unit == *Gunner; });
		TestTrue(TEXT("Panel zeigt den laufenden Auftrag"), Line && Line->bActive && Line->RoundsTotal == 3);

		// Feuer einstellen
		TestTrue(TEXT("Feuer einstellen angenommen"), Submit(MilSimTags::Command_CeaseFire, FVector::ZeroVector, *Gunner).IsAccepted());
		TestFalse(TEXT("Auftrag beendet"), Store.FindSecondary(*Gunner)->Mission.IsActive());

		// Ziel ausser Reichweite (60 km): abgelehnt, mit Meldung
		Submit(MilSimTags::Command_FireSupport, Location + FVector(6000000.f, 0.f, 0.f), *Gunner);
		TestFalse(TEXT("Ziel ausser Reichweite abgelehnt"), Commands->GetLastPanelReport().bAccepted);
		TestFalse(TEXT("kein Auftrag"), Store.FindSecondary(*Gunner)->Mission.IsActive());

		// Automatisch (ohne gewaehlte Waffe): naechste freie Waffe mit Reichweite
		TestTrue(TEXT("Steilfeuer automatisch angenommen"), Submit(MilSimTags::Command_FireSupport, Target).IsAccepted() && Commands->GetLastPanelReport().bAccepted);

		// Luftunterstuetzung aus dem Vorgabevorrat (DefaultGame.ini: zwei Einsaetze)
		const FMilAirSupportStock* Stock = Air ? Air->FindStock(Blue) : nullptr;
		if (TestNotNull(TEXT("Vorgabevorrat Luftunterstuetzung"), Stock))
		{
			const int32 Before = Stock->Missions;
			TestTrue(TEXT("mindestens ein Einsatz"), Before > 0);
			TestTrue(TEXT("Luftunterstuetzung angefordert"), Submit(MilSimTags::Command_AirStrike, Target).IsAccepted() && Commands->GetLastPanelReport().bAccepted);
			TestEqual(TEXT("ein Einsatz verbraucht"), Air->GetMissionsLeft(Blue), Before - 1);
			const FMilAirMission* Mission = Air->GetMissions().FindByPredicate([&](const FMilAirMission& M) { return M.Faction == Blue; });
			if (TestNotNull(TEXT("Einsatz laeuft"), Mission))
			{
				FMilCommandRequest Retarget;
				Retarget.IssuerFaction = Blue;
				Retarget.CommandType = MilSimTags::Command_AirStrike;
				Retarget.TargetLocation = Target + FVector(0.f, 5000.f, 0.f);
				Retarget.SupportMissionId = Mission->Id;
				Commands->SubmitRequest(Retarget);
				Simulation->RunStepsImmediately(1);
				TestTrue(TEXT("neues Ziel fuer den Einsatz"), Commands->GetLastPanelReport().bAccepted);
				TestEqual(TEXT("dafuer kein weiterer Einsatz"), Air->GetMissionsLeft(Blue), Before - 1);
			}
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
