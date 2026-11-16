#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilDefence.h"
#include "MilMarch.h"
#include "MilMissions.h"
#include "MilWithdraw.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UT, UT-M8: Die Gruppe baut ihre Stellung als Ganzes (Vorgabe des Benutzers 2026-11-02).
// Der Test geht den ganzen Weg: Welt, Gruppe, Befehl, Bauwerke, Baufortschritt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGroupPositionBuildTest, "MilSim.Game.Integration.GroupPosition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGroupPositionBuildTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	// Dieselbe Testkarte wie die uebrigen Bau-Tests: Ihr Navmesh ist fertig gebaut. Auf einer zur Laufzeit
	// erzeugten Welt faellt jeder Bauplatz als "ausserhalb des begehbaren Gelaendes" aus, weil das Navmesh
	// erst entsteht - das ist eine Eigenschaft des Tests, nicht des Stellungsbaus.
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilEngineeringSubsystem* Engineering = W ? W->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Engineering || !Orgs || !Units || !Simulation)
		{
			return false;
		}

		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector At(-3000.f, 5000.f, 0.f);	// freies Gelaende der Testkarte (wie im Pioniertest)
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, At), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Gruppe steht"), SquadUnits.Num() > 4))
		{
			return true;
		}

		// Aufgaben: Genau einer fuehrt, und es gibt nicht fuer jeden dieselbe Rolle
		int32 Leaders = 0, Gunners = 0;
		for (const FMilUnitId Unit : SquadUnits)
		{
			const EMilPositionRole Role = Engineering->RoleOfUnit(Unit);
			Leaders += Role == EMilPositionRole::Leader ? 1 : 0;
			Gunners += Role == EMilPositionRole::MachineGunner ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("Gruppe: %d Soldaten, davon %d Fuehrer und %d MG-Schuetzen"),
			SquadUnits.Num(), Leaders, Gunners));
		// Eine Gruppe mit Truppen hat mehrere Fuehrer (Gruppenfuehrer und Truppfuehrer) - das ist richtig so.
		// Entscheidend ist, dass sie erkannt werden und dass nicht alle dieselbe Aufgabe haben.
		TestTrue(FString::Printf(TEXT("Fuehrer werden erkannt (%d)"), Leaders), Leaders >= 1);
		TestTrue(TEXT("nicht jeder ist Fuehrer"), Leaders < SquadUnits.Num());

		// Die normale Gruppe traegt kein MG - das sitzt im MG-Trupp. Ohne ihn bliebe die Flankenregel in der
		// echten Welt ungeprueft (im Einheitentest ist sie es).
		if (const UMilOrgTemplate* MGTeam = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamMG.DA_Org_TeamMG")))
		{
			const FMilOrgId Team = Orgs->SpawnFromTemplate(*MGTeam, Blue,
				FTransform(FRotator::ZeroRotator, At + FVector(0.f, 3000.f, 0.f)), 250.f);
			Simulation->RunStepsImmediately(5);
			TArray<FMilUnitId> TeamUnits;
			Orgs->GetModel().CollectUnitsRecursive(Team, TeamUnits);
			int32 TeamGunners = 0;
			for (const FMilUnitId Unit : TeamUnits)
			{
				TeamGunners += Engineering->RoleOfUnit(Unit) == EMilPositionRole::MachineGunner ? 1 : 0;
			}
			AddInfo(FString::Printf(TEXT("MG-Trupp: %d Soldaten, davon %d MG-Schuetzen"), TeamUnits.Num(), TeamGunners));
			TestTrue(FString::Printf(TEXT("der MG-Schuetze wird an seiner Waffe erkannt (%d)"), TeamGunners), TeamGunners > 0);
		}

		const int32 StructuresBefore = Engineering->GetStructures().Num();
		FString FortifyReason;
		const int32 Started = Engineering->StartGroupPosition(SquadUnits, At + FVector(2000.f, 1000.f, 0.f), 0.f,
			Blue, EMilFortifyLevel::Foxhole, 0.f, &FortifyReason);
		AddInfo(FString::Printf(TEXT("Stellung: %d Bauwerke begonnen (%s)"), Started, *FortifyReason));
		if (!TestTrue(FString::Printf(TEXT("die Gruppe baut (%s)"), *FortifyReason), Started > 0))
		{
			return true;
		}
		// Je Soldat ein Bauwerk - nicht eines fuer alle
		TestTrue(FString::Printf(TEXT("je Soldat ein Platz (%d Bauwerke, %d Soldaten)"), Started, SquadUnits.Num()),
			Started >= SquadUnits.Num() - 2);
		const int32 Added = Engineering->GetStructures().Num() - StructuresBefore;
		TestEqual(TEXT("so viele Bauwerke sind angelegt"), Added, Started);

		// Die Bauwerke stehen auseinander und keines steht in einem anderen
		int32 Overlaps = 0;
		for (int32 A = StructuresBefore; A < Engineering->GetStructures().Num(); ++A)
		{
			const FMilStructureState& First = Engineering->GetStructures()[A];
			for (int32 B = A + 1; B < Engineering->GetStructures().Num(); ++B)
			{
				const FMilStructureState& Second = Engineering->GetStructures()[B];
				if (!First.Definition || !Second.Definition)
				{
					continue;
				}
				Overlaps += MilSim::Structure::OverlapDepth(FVector2D(First.Location.X, First.Location.Y), First.Yaw,
					First.Definition->HalfExtent, FVector2D(Second.Location.X, Second.Location.Y), Second.Yaw,
					Second.Definition->HalfExtent) > 20.f ? 1 : 0;
			}
		}
		TestEqual(TEXT("kein Loch steht im anderen"), Overlaps, 0);

		// Graben lassen: Nach einer Weile muss Fortschritt zu sehen sein
		for (int32 i = 0; i < 1200; ++i)	// 60 s
		{
			Simulation->RunStepsImmediately(1);
		}
		float Best = 0.f, Sum = 0.f;
		for (int32 S = StructuresBefore; S < Engineering->GetStructures().Num(); ++S)
		{
			const float Progress = Engineering->GetStructures()[S].BuildProgress;
			Best = FMath::Max(Best, Progress);
			Sum += Progress;
		}
		const float Average = Added > 0 ? Sum / Added : 0.f;
		AddInfo(FString::Printf(TEXT("Nach 60 s: Fortschritt im Mittel %.0f %%, bester %.0f %%"),
			Average * 100.f, Best * 100.f));
		TestTrue(FString::Printf(TEXT("an der Stellung wird gearbeitet (%.0f %%)"), Average * 100.f), Average > 0.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Haltebedingung in der Welt: Ein Verteidigungsauftrag mit Haltezeit endet von selbst - und zwar als erfuellt,
// nicht als Fehlschlag. Vorher musste der Spieler jede Stellung selbst wieder aufgeben.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilHoldTimeTest, "MilSim.Game.Integration.HoldTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilHoldTimeTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilOrderSubsystem* Orders = W ? W->GetSubsystem<UMilOrderSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Orgs || !Commands || !Orders || !Simulation)
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue,
			FTransform(FRotator::ZeroRotator, FVector(5000.f, 5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Gruppe steht"), SquadUnits.Num() > 4))
		{
			return true;
		}

		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Hold;
		Request.Units = SquadUnits;
		Request.TargetLocation = FVector(5000.f, 5000.f, 0.f);
		Request.bImmediate = true;
		Request.Options.Hold.HoldSeconds = 20.f;	// 20 s halten, dann aufgeben
		const FMilCommandResult Result = Commands->SubmitRequest(Request);
		if (!TestTrue(TEXT("Auftrag angenommen"), Result.IsAccepted()))
		{
			return true;
		}
		Simulation->RunStepsImmediately(10);
		const int32 Active = Orders->NumActiveOrders();
		TestTrue(FString::Printf(TEXT("der Auftrag laeuft (%d)"), Active), Active > 0);

		// 15 s: noch halten
		for (int32 i = 0; i < 300; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestTrue(TEXT("nach 15 s wird noch gehalten"), Orders->NumActiveOrders() > 0);

		// weitere 10 s: Haltezeit abgelaufen
		for (int32 i = 0; i < 200; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		const TArray<FMilOrder>& History = Orders->GetHistory();
		const FMilOrder* Finished = History.FindByPredicate([](const FMilOrder& O)
		{
			return O.Result == MilSimTags::OrderResult_PositionReleased;
		});
		if (!TestNotNull(TEXT("die Stellung wurde nach der Haltezeit aufgegeben"), Finished))
		{
			AddInfo(FString::Printf(TEXT("%d Auftraege in der Geschichte, %d laufen noch"),
				History.Num(), Orders->NumActiveOrders()));
			return true;
		}
		AddInfo(FString::Printf(TEXT("Auftrag nach %.0f s beendet: %s"), Finished->ElapsedSeconds, *Finished->Result.ToString()));
		TestTrue(TEXT("als erfuellt, nicht als Abbruch"), Finished->Status == EMilOrderStatus::Succeeded);
		TestTrue(TEXT("und erst nach der Haltezeit"), Finished->ElapsedSeconds >= 20.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// UT-M9: Gedecktes Ausweichen laesst einen Teil halten und feuern, waehrend der andere zurueckgeht.
// Geprueft wird, was man im Spiel sieht: Nach wenigen Sekunden ist ein Teil weg und ein Teil steht noch.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilShieldedWithdrawTest, "MilSim.Game.Integration.ShieldedWithdraw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilShieldedWithdrawTest::RunTest(const FString& Parameters)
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
		if (!Orgs || !Commands || !Units || !Simulation)
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector Start(-3000.f, 5000.f, 0.f);
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, Start), 400.f);
		Simulation->RunStepsImmediately(20);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Gruppe steht"), SquadUnits.Num() > 4))
		{
			return true;
		}
		TMap<FMilUnitId, FVector> Before;
		for (const FMilUnitId Unit : SquadUnits)
		{
			Before.Add(Unit, Units->GetStore().FindTransform(Unit)->Location);
		}

		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Withdraw;
		Request.Units = SquadUnits;
		Request.TargetLocation = Start - FVector(8000.f, 0.f, 0.f);
		Request.bImmediate = true;
		Request.Options.WithdrawVariant = EMilWithdrawVariant::Shielded;
		if (!TestTrue(TEXT("Rueckzug angenommen"), Commands->SubmitRequest(Request).IsAccepted()))
		{
			return true;
		}

		// Erst ein Blick darauf, ob die Teile ueberhaupt Wege bekommen haben
		Simulation->RunStepsImmediately(40);	// 2 s: die ersten Teilauftraege sind faellig
		int32 WithPath = 0, WithSpeed = 0, Detached = 0;
		for (const FMilUnitId Unit : SquadUnits)
		{
			const int32 Index = Units->GetStore().IndexOf(Unit);
			if (Index == INDEX_NONE)
			{
				continue;
			}
			WithPath += Units->GetStore().GetPaths()[Index].Waypoints.Num() > 0 ? 1 : 0;
			WithSpeed += Units->GetStore().GetMovements()[Index].DesiredSpeed > 1.f ? 1 : 0;
			Detached += Units->GetStore().GetFormationSlots()[Index].bDetached ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("Nach 2 s: %d mit Weg, %d mit Sollgeschwindigkeit, %d aus der Formation geloest"),
			WithPath, WithSpeed, Detached));

		// Nach 8 s: Die Deckenden warten 12 s - sie muessen noch stehen, die uebrigen schon unterwegs sein
		for (int32 i = 0; i < 120; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		int32 Moved = 0, Standing = 0;
		float Furthest = 0.f;
		for (const FMilUnitId Unit : SquadUnits)
		{
			const FVector Now = Units->GetStore().FindTransform(Unit)->Location;
			const float Distance = FVector::Dist2D(Now, Before[Unit]);
			Furthest = FMath::Max(Furthest, Distance);
			if (Distance > 300.f)
			{
				++Moved;
			}
			else
			{
				++Standing;
			}
		}
		AddInfo(FString::Printf(TEXT("Nach 8 s: %d Soldaten unterwegs, %d halten noch (weiteste Strecke %.0f m)"),
			Moved, Standing, Furthest / 100.f));
		TestTrue(FString::Printf(TEXT("ein Teil ist unterwegs (%d)"), Moved), Moved > 0);
		TestTrue(FString::Printf(TEXT("ein Teil haelt noch (%d)"), Standing), Standing > 0);

		// Nach weiteren 30 s ist auch der deckende Teil zurueck
		for (int32 i = 0; i < 600; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		int32 Back = 0;
		for (const FMilUnitId Unit : SquadUnits)
		{
			const FVector Now = Units->GetStore().FindTransform(Unit)->Location;
			Back += FVector::Dist2D(Now, Before[Unit]) > 2000.f ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("Nach 38 s: %d von %d Soldaten abgesetzt"), Back, SquadUnits.Num()));
		TestTrue(FString::Printf(TEXT("am Ende sind alle unterwegs oder zurueck (%d von %d)"), Back, SquadUnits.Num()),
			Back >= SquadUnits.Num() - 1);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// UT-M10: Im Gefechtsmarsch laeuft eine Vorausgruppe vor dem Verband. Geprueft wird, was man sieht:
// Nach einer Weile ist ein Teil deutlich weiter als der Rest - und zwar ungefaehr um den vorgesehenen Abstand.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMarchVanguardTest, "MilSim.Game.Integration.MarchVanguard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilMarchVanguardTest::RunTest(const FString& Parameters)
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
		if (!Orgs || !Commands || !Units || !Simulation)
		{
			return false;
		}
		// Eine Gruppe hat Truppen als Unterverbaende - einer davon wird die Vorausgruppe
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector Start(-3000.f, 5000.f, 0.f);
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, Start), 300.f);
		Simulation->RunStepsImmediately(20);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Squad);
		if (!TestTrue(TEXT("die Gruppe hat Unterverbaende"), Node && Node->Children.Num() >= 2))
		{
			return true;
		}

		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Move;
		Request.Units = SquadUnits;
		Request.TargetLocation = Start + FVector(12000.f, 0.f, 0.f);
		Request.bImmediate = true;
		Request.Options.MarchType = EMilMarchType::Combat;
		if (!TestTrue(TEXT("Marschbefehl angenommen"), Commands->SubmitRequest(Request).IsAccepted()))
		{
			return true;
		}

		// 40 s marschieren lassen und nachsehen, wie weit die Spitze vor dem Rest liegt
		for (int32 i = 0; i < 800; ++i)
		{
			Simulation->RunStepsImmediately(1);
			if (i == 500)	// 25 s: die Hauptgruppe ist seit 5 s unterwegs
			{
				for (const FMilUnitId Unit : SquadUnits)
				{
					const int32 Index = Units->GetStore().IndexOf(Unit);
					if (Index == INDEX_NONE)
					{
						continue;
					}
					AddInfo(FString::Printf(TEXT("  Soldat %s: x=%.0f m, %d Wegpunkte, Soll %.0f cm/s, %s"),
						*Unit.ToString(), Units->GetStore().GetTransforms()[Index].Location.X / 100.f,
						Units->GetStore().GetPaths()[Index].Waypoints.Num(),
						Units->GetStore().GetMovements()[Index].DesiredSpeed,
						Units->GetStore().GetFormationSlots()[Index].bDetached ? TEXT("geloest") : TEXT("in Formation")));
				}
			}
		}
		// Gemessen wird am Schwerpunkt der beiden Haelften, nicht am vordersten und hintersten Mann: Der
		// Gefechtsmarsch zieht die Formation auf 1,8-fache Abstaende, dadurch liegt das Schlusselement
		// zunaechst hinter dem Ausgangspunkt - das sagt nichts darueber, ob die Hauptgruppe marschiert.
		float Front = -TNumericLimits<float>::Max(), Rear = TNumericLimits<float>::Max();
		float Sum = 0.f;
		for (const FMilUnitId Unit : SquadUnits)
		{
			const float X = static_cast<float>(Units->GetStore().FindTransform(Unit)->Location.X);
			Front = FMath::Max(Front, X);
			Rear = FMath::Min(Rear, X);
			Sum += X;
		}
		const float Centre = Sum / SquadUnits.Num();
		const float Gap = Front - Rear;
		AddInfo(FString::Printf(TEXT("Nach 40 s: Spitze bei %.0f m, Schluss bei %.0f m, Mitte bei %.0f m (Tiefe %.0f m)"),
			Front / 100.f, Rear / 100.f, Centre / 100.f, Gap / 100.f));
		// Ohne Vorausgruppe marschiert die Gruppe geschlossen (wenige Meter Tiefe). Mit Vorausgruppe muss
		// deutlich mehr dazwischen liegen; der volle Sollabstand wird erst auf langer Strecke erreicht.
		TestTrue(FString::Printf(TEXT("die Spitze laeuft dem Rest voraus (%.0f m)"), Gap / 100.f), Gap > 3000.f);
		TestTrue(TEXT("die Spitze ist marschiert"), Front > Start.X + 2000.f);
		// Und der Rest steht nicht herum: Der Verband als Ganzes muss vorangekommen sein (das war der erste
		// Entwurf - die Hauptgruppe wartete fast zwei Minuten auf ihren Abstand und stand buchstaebllich still).
		TestTrue(FString::Printf(TEXT("der Verband ist vorangekommen (Mitte bei %.0f m statt %.0f m)"),
			Centre / 100.f, Start.X / 100.f), Centre > Start.X + 500.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// UT-M11: Eine Reserve mit Zeitausloeser wartet und greift dann von selbst ein. Geprueft wird, was man
// sieht: Sie steht erst, danach marschiert sie in den Einsatzraum - ohne dass der Spieler etwas tut.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReserveCommitTest, "MilSim.Game.Integration.ReserveCommit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilReserveCommitTest::RunTest(const FString& Parameters)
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
		if (!Orgs || !Commands || !Units || !Simulation)
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector Wait(-3000.f, 5000.f, 0.f);
		const FVector Area = Wait + FVector(10000.f, 0.f, 0.f);
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, Wait), 300.f);
		Simulation->RunStepsImmediately(20);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Reserve steht"), SquadUnits.Num() > 4))
		{
			return true;
		}

		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Reserve;
		Request.Units = SquadUnits;
		Request.TargetLocation = Area;	// Einsatzraum, nicht Warteraum
		Request.bImmediate = true;
		Request.Options.ReserveTrigger.AfterSeconds = 15.f;
		if (!TestTrue(TEXT("Reservebefehl angenommen"), Commands->SubmitRequest(Request).IsAccepted()))
		{
			return true;
		}

		// Nach 10 s wartet sie noch
		for (int32 i = 0; i < 200; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		FVector Centre;
		Units->GetStore().ComputeCentroid(SquadUnits, Centre);
		const float MovedEarly = static_cast<float>(FVector::Dist2D(Centre, Wait));
		AddInfo(FString::Printf(TEXT("Nach 10 s: %.0f m vom Warteraum entfernt"), MovedEarly / 100.f));
		TestTrue(FString::Printf(TEXT("die Reserve wartet noch (%.0f m)"), MovedEarly / 100.f), MovedEarly < 1500.f);

		// Nach weiteren 40 s ist sie unterwegs in den Einsatzraum
		for (int32 i = 0; i < 800; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		Units->GetStore().ComputeCentroid(SquadUnits, Centre);
		const float ToArea = static_cast<float>(FVector::Dist2D(Centre, Area));
		const float FromWait = static_cast<float>(FVector::Dist2D(Centre, Wait));
		AddInfo(FString::Printf(TEXT("Nach 50 s: %.0f m vom Warteraum, noch %.0f m bis zum Einsatzraum"),
			FromWait / 100.f, ToArea / 100.f));
		TestTrue(FString::Printf(TEXT("die Reserve ist eingegriffen (%.0f m marschiert)"), FromWait / 100.f),
			FromWait > 2000.f);
		TestTrue(TEXT("und zwar Richtung Einsatzraum"), ToArea < FVector::Dist2D(Wait, Area));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// UT-M11: Der Spaehtrupp geht in Spruengen und beobachtet dazwischen - er laeuft nicht in einem Zug durch.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReconJumpsTest, "MilSim.Game.Integration.ReconJumps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilReconJumpsTest::RunTest(const FString& Parameters)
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
		if (!Orgs || !Commands || !Units || !Simulation)
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Fireteam.DA_Org_Fireteam"));
		if (!TestNotNull(TEXT("Trupp geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		// AU-M4 (2026-11-16): Ein entdeckter Spaehtrupp weicht aus. Auf der Testkarte stehen gegnerische Einheiten -
		// gemessen werden hier nur die Spruenge, deshalb abseits und vom Gegner weg
		FVector RedCentre(0.f);
		int32 RedCount = 0;
		for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
		{
			if (Identity.Faction != Blue)
			{
				RedCentre += Units->GetStore().FindTransform(Identity.Id)->Location;
				++RedCount;
			}
		}
		// Die gegnerischen Soldaten der Karte fallen aus - sonst entdecken sie den Trupp, und er weicht aus
		TArray<FMilUnitId> Foes;
		for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
		{
			if (Identity.Faction != Blue)
			{
				Foes.Add(Identity.Id);
			}
		}
		for (const FMilUnitId Foe : Foes)
		{
			Units->ApplyDamage(Foe, 100000.f);
		}
		const FVector Base(-3000.f, 5000.f, 0.f);
		const FVector Away = RedCount > 0 ? (Base - RedCentre / RedCount).GetSafeNormal2D() : FVector(1.f, 0.f, 0.f);
		const FVector Start = Base + Away * 30000.f;
		const FVector Target = Start + Away * 40000.f;	// 400 m: mehrere Spruenge
		AddInfo(FString::Printf(TEXT("%d gegnerische Soldaten auf der Karte; Spaehtrupp von %s nach %s"), RedCount,
			*Start.ToCompactString(), *Target.ToCompactString()));
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(Away.Rotation(), Start), 300.f);
		Simulation->RunStepsImmediately(20);
		TArray<FMilUnitId> TeamUnits;
		Orgs->GetModel().CollectUnitsRecursive(Team, TeamUnits);
		if (!TestTrue(TEXT("der Spaehtrupp steht"), TeamUnits.Num() > 1))
		{
			return true;
		}

		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Recon;
		Request.Units = TeamUnits;
		Request.TargetLocation = Target;
		Request.bImmediate = true;
		if (!TestTrue(TEXT("Aufklaerungsbefehl angenommen"), Commands->SubmitRequest(Request).IsAccepted()))
		{
			return true;
		}

		// Strecke in Abschnitten verfolgen: Wer springt und beobachtet, kommt zeitweise nicht voran
		TArray<float> Progress;
		for (int32 Block = 0; Block < 10; ++Block)
		{
			for (int32 i = 0; i < 400; ++i)	// 20 s je Abschnitt
			{
				Simulation->RunStepsImmediately(1);
			}
			FVector Centre;
			Units->GetStore().ComputeCentroid(TeamUnits, Centre);
			Progress.Add(static_cast<float>(FVector::DotProduct(Centre - Start, Away)));
		}
		FString Line;
		for (const float Value : Progress)
		{
			Line += FString::Printf(TEXT("%.0f "), Value / 100.f);
		}
		AddInfo(FString::Printf(TEXT("Strecke je 20 s (m): %s"), *Line));

		TestTrue(TEXT("der Spaehtrupp ist vorgegangen"), Progress.Last() > 5000.f);
		// Mindestens ein Abschnitt ohne nennenswerten Fortschritt: das ist der Beobachtungshalt
		int32 Halts = 0;
		for (int32 Index = 1; Index < Progress.Num(); ++Index)
		{
			Halts += Progress[Index] - Progress[Index - 1] < 1000.f ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("er haelt zwischendurch und beobachtet (%d Abschnitte ohne Fortschritt)"), Halts),
			Halts > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
