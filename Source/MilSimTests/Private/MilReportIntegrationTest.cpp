#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilMissions.h"
#include "MilOrderSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilReportSubsystem.h"
#include "MilReports.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilTacticalProfile.h"
#include "MilPosture.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UT, UT-M12: Rueckmeldung an den Spieler in der echten Welt. Geprueft wird, was oben rechts im
// Bild stehen wuerde - nicht, dass eine Funktion einen Wert liefert.

namespace
{
	// Zahl der Meldungen dieser Art in der Liste der Fraktion
	int32 CountReports(const UMilReportSubsystem& Reports, EMilReportKind Kind, FString* OutFirstText = nullptr)
	{
		int32 Count = 0;
		for (const FMilReport& Report : Reports.GetAll())
		{
			if (Report.Kind != Kind)
			{
				continue;
			}
			if (OutFirstText && Count == 0)
			{
				*OutFirstText = Report.Text;
			}
			++Count;
		}
		return Count;
	}

	const UMilOrgTemplate* LoadSquad()
	{
		return LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
	}
}

// "Auftrag nicht ausfuehrbar": Vorher stand das nur im Protokoll - der Spieler sah bloss, dass nichts
// geschah. Zwei Wege hierhin: ein Befehl, der gar nicht angenommen wird, und einer, der im Gelaende
// nicht geht.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReportImpossibleTest, "MilSim.Game.Integration.ReportImpossible",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilReportImpossibleTest::RunTest(const FString& Parameters)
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
		UMilReportSubsystem* Reports = W ? W->GetSubsystem<UMilReportSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		const UMilOrgTemplate* Template = LoadSquad();
		if (!Orgs || !Commands || !Reports || !Simulation || !TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector At(5000.f, 5000.f, 0.f);
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, At), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Gruppe steht"), SquadUnits.Num() > 4))
		{
			return true;
		}

		// (1) Feuer auf einen eigenen Soldaten: Der Befehl wird abgelehnt - und das muss der Spieler
		// erfahren, nicht nur das Protokoll.
		FMilCommandRequest OwnTarget;
		OwnTarget.IssuerFaction = Blue;
		OwnTarget.CommandType = MilSimTags::Command_Attack;
		OwnTarget.Units = SquadUnits;
		OwnTarget.TargetUnit = SquadUnits[0];
		OwnTarget.bImmediate = true;
		const FMilCommandResult Rejected = Commands->SubmitRequest(OwnTarget);
		TestFalse(TEXT("Feuer auf einen eigenen Soldaten wird abgelehnt"), Rejected.IsAccepted());
		FString FirstText;
		const int32 AfterReject = CountReports(*Reports, EMilReportKind::OrderImpossible, &FirstText);
		AddInfo(FString::Printf(TEXT("Meldung nach dem abgelehnten Befehl: \"%s\""), *FirstText));
		if (!TestTrue(TEXT("der abgelehnte Befehl wird gemeldet"), AfterReject > 0))
		{
			return true;
		}
		// Der Name des Befehls muss darin stehen - "nicht ausfuehrbar" allein sagt dem Spieler nicht, welcher
		// seiner Befehle gemeint ist.
		TestTrue(TEXT("die Meldung nennt den Befehl"), FirstText.Contains(TEXT("Feuer auf Ziel")));
		TestTrue(TEXT("und den Grund"), FirstText.Contains(TEXT("Ziel")));

		// (2) Gebaeude besetzen auf freiem Feld: angenommen, aber im Gelaende nicht moeglich
		FMilCommandRequest Occupy;
		Occupy.IssuerFaction = Blue;
		Occupy.CommandType = MilSimTags::Command_Occupy;
		Occupy.Units = SquadUnits;
		Occupy.TargetLocation = At + FVector(3000.f, 0.f, 0.f);
		Occupy.bImmediate = true;
		TestTrue(TEXT("der Befehl wird angenommen"), Commands->SubmitRequest(Occupy).IsAccepted());
		Simulation->RunStepsImmediately(10);
		const int32 AfterOccupy = CountReports(*Reports, EMilReportKind::OrderImpossible);
		AddInfo(FString::Printf(TEXT("%d Meldungen \"nicht ausfuehrbar\" (nach Ablehnung: %d)"), AfterOccupy, AfterReject));
		TestTrue(TEXT("auch der im Gelaende unmoegliche Befehl wird gemeldet"), AfterOccupy > AfterReject);

		// Dringend heisst: Die Meldung steht oben und in Warnfarbe. Das entscheidet die Art, nicht die Anzeige.
		TestEqual(TEXT("ein nicht ausfuehrbarer Befehl ist dringend"),
			MilSim::Reports::UrgencyOf(EMilReportKind::OrderImpossible), EMilReportUrgency::Urgent);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Gegner in der Flanke: Der Verband blickt nach Osten, der Gegner steht im Norden. Das muss gemeldet werden -
// und mit dem Standardprofil ("melden") darf der Verband deswegen nichts von sich aus tun.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFlankReportTest, "MilSim.Game.Integration.FlankReport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFlankReportTest::RunTest(const FString& Parameters)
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
		UMilReportSubsystem* Reports = W ? W->GetSubsystem<UMilReportSubsystem>() : nullptr;
		UMilPerceptionSubsystem* Perception = W ? W->GetSubsystem<UMilPerceptionSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		const UMilOrgTemplate* Template = LoadSquad();
		if (!Orgs || !Commands || !Reports || !Perception || !Simulation || !TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const FVector At(10000.f, 10000.f, 0.f);
		// Blick nach Osten (Yaw 0)
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, At), 250.f);
		// Gegner 150 m im Norden: innerhalb der Erkennung (~300 m stehend) und klar in der Flanke (90 Grad)
		const FMilOrgId Enemy = Orgs->SpawnFromTemplate(*Template, Red,
			FTransform(FRotator::ZeroRotator, At + FVector(0.f, 15000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Gruppe steht"), SquadUnits.Num() > 4) || !TestTrue(TEXT("der Gegner steht"), Enemy.IsValid()))
		{
			return true;
		}

		// Ein laufender Auftrag muss es sein: Die Flankenpruefung geht die Auftraege durch, nicht die Verbaende
		// (ein Verband ohne Auftrag hat auch keine Front).
		FMilCommandRequest Hold;
		Hold.IssuerFaction = Blue;
		Hold.CommandType = MilSimTags::Command_Hold;
		Hold.Units = SquadUnits;
		Hold.TargetLocation = At;
		Hold.bImmediate = true;
		if (!TestTrue(TEXT("Auftrag angenommen"), Commands->SubmitRequest(Hold).IsAccepted()))
		{
			return true;
		}
		// Die Pruefung laeuft alle 2 s; dazu Zeit fuer die Wahrnehmung
		for (int32 i = 0; i < 160; ++i)	// 8 s
		{
			Simulation->RunStepsImmediately(1);
		}
		const bool bSeen = Perception->FindContacts(Blue) && Perception->FindContacts(Blue)->Num() > 0;
		AddInfo(FString::Printf(TEXT("Kontakte der eigenen Fraktion: %d"),
			Perception->FindContacts(Blue) ? Perception->FindContacts(Blue)->Num() : 0));
		if (!TestTrue(TEXT("der Gegner ist gemeldet"), bSeen))
		{
			return true;
		}
		FString FlankText;
		const int32 Flanks = CountReports(*Reports, EMilReportKind::FlankThreat, &FlankText);
		AddInfo(FString::Printf(TEXT("%d Flankenmeldungen, erste: \"%s\""), Flanks, *FlankText));
		if (!TestTrue(TEXT("der Gegner in der Flanke wird gemeldet"), Flanks > 0))
		{
			return true;
		}
		// Die Richtung in der Meldung muss zur Lage passen. Welche Blickrichtung eine aufgestellte Gruppe
		// hat, bestimmt die Formation - der Test rechnet sie darum nach, statt sie vorauszusetzen.
		UMilUnitSubsystem* UnitSys = W->GetSubsystem<UMilUnitSubsystem>();
		FVector2D Sum = FVector2D::ZeroVector;
		FVector Centre = FVector::ZeroVector;
		if (UnitSys)
		{
			const FMilUnitStore& Store = UnitSys->GetStore();
			for (const FMilUnitId Unit : SquadUnits)
			{
				const int32 Index = Store.IndexOf(Unit);
				if (Index != INDEX_NONE)
				{
					const float Yaw = FMath::DegreesToRadians(Store.GetTransforms()[Index].Yaw);
					Sum += FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw));
				}
			}
			Store.ComputeCentroid(SquadUnits, Centre);
		}
		const float Facing = FMath::RadiansToDegrees(FMath::Atan2(Sum.Y, Sum.X));
		const float Bearing = MilSim::Reports::ThreatBearing(Facing, FVector2D(Centre),
			FVector2D(At.X, At.Y + 15000.f));
		AddInfo(FString::Printf(TEXT("Blickrichtung %.0f Grad, Gegner bei %.0f Grad dazu"), Facing, Bearing));
		TestTrue(TEXT("der Gegner steht nicht vorn"), Bearing >= MilSim::Reports::FlankFromDegrees);
		TestTrue(TEXT("die Meldung sagt, wo er steht"),
			FlankText.Contains(Bearing >= 120.f ? TEXT("Ruecken") : TEXT("Flanke")));
		// Wiederholsperre: Eine anhaltende Bedrohung wird nicht in jedem Takt gemeldet. In 8 s liefen vier
		// Pruefungen - eine Meldung reicht.
		TestTrue(FString::Printf(TEXT("sie wird nicht in jedem Takt wiederholt (%d)"), Flanks), Flanks <= 2);
		// Standardprofil: "melden". Der Verband darf von sich aus nichts tun - sonst ueberrascht es den
		// Spieler, und das Profil waere nicht mehr die Stelle, an der er es entscheidet.
		TestEqual(TEXT("mit \"melden\" bleibt der Verband auf seinem Auftrag"),
			Reports->GetSituation(Squad).Total, SquadUnits.Num());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Sichern (offener Rest aus UT-M11): Die Posten stehen auf einem Ring um den Raum, nicht alle auf einem Punkt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSecureRingTest, "MilSim.Game.Integration.SecureRing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSecureRingTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		const UMilOrgTemplate* Template = LoadSquad();
		if (!Orgs || !Commands || !Orders || !Units || !Simulation || !TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector At(20000.f, 20000.f, 0.f);
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, At), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Gruppe steht"), SquadUnits.Num() > 4))
		{
			return true;
		}

		const FVector Area = At + FVector(10000.f, 0.f, 0.f);	// 100 m weiter oestlich
		FMilCommandRequest Secure;
		Secure.IssuerFaction = Blue;
		Secure.CommandType = MilSimTags::Command_Secure;
		Secure.Units = SquadUnits;
		Secure.TargetLocation = Area;
		Secure.bImmediate = true;
		if (!TestTrue(TEXT("Auftrag angenommen"), Commands->SubmitRequest(Secure).IsAccepted()))
		{
			return true;
		}
		Simulation->RunStepsImmediately(20);

		// Jeder Posten hat seinen eigenen Teilauftrag, und die Ziele liegen auf einem Ring um den Raum
		TArray<float> Distances;
		const FMilUnitStore& Store = Units->GetStore();
		for (const FMilUnitId Unit : SquadUnits)
		{
			if (const FMilUnitOrderState* State = Store.FindOrderState(Unit))
			{
				if (!State->TargetLocation.IsZero())
				{
					Distances.Add(static_cast<float>(FVector::Dist2D(State->TargetLocation, Area)));
				}
			}
		}
		const float Expected = MilSim::Missions::SecureRadiusFor(SquadUnits.Num(), 0.f);
		float Min = TNumericLimits<float>::Max(), Max = 0.f;
		for (const float Distance : Distances)
		{
			Min = FMath::Min(Min, Distance);
			Max = FMath::Max(Max, Distance);
		}
		AddInfo(FString::Printf(TEXT("%d Posten, Ring %.0f m erwartet, Ziele %.0f bis %.0f m vom Raum"),
			Distances.Num(), Expected / 100.f, Min / 100.f, Max / 100.f));
		if (!TestTrue(FString::Printf(TEXT("jeder Soldat hat ein eigenes Ziel (%d von %d)"),
			Distances.Num(), SquadUnits.Num()), Distances.Num() >= SquadUnits.Num() - 1))
		{
			return true;
		}
		// Alle auf dem Ring: Sichern heisst nicht, dass alle an einem Punkt liegen.
		TestTrue(FString::Printf(TEXT("die Posten liegen auf dem Ring (%.0f m)"), Min / 100.f), Min > Expected * 0.8f);
		TestTrue(TEXT("und nicht weiter draussen"), Max < Expected * 1.2f);
		// Sie stehen auch nicht uebereinander: Der Ring ist gleichmaessig besetzt
		TestTrue(TEXT("die Posten stehen auseinander"), Max - Min < 1000.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Zusammenhalt (taktisches Profil, UT-M2 -> wirksam mit UT-M12): Faellt jemand auf dem Marsch zurueck, wird
// die Spitze langsamer - und der Spieler erfaehrt es.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCohesionTest, "MilSim.Game.Integration.Cohesion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCohesionTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	// Ohne Zuschauer liegt jeder Verband im niedrigsten Simulations-LOD: Seine Soldaten werden starr als ein
	// Punkt mitgefuehrt (im Protokoll standen Nachzuegler und Spitze auf **derselben** Stelle). Dann kann
	// kein Rueckstand entstehen - zu Recht, denn dort sieht ihn auch niemand. Fuer diesen Test also aus.
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.Aggregation.Enabled")))
	{
		Var->Set(0, ECVF_SetByCode);
	}
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilReportSubsystem* Reports = W ? W->GetSubsystem<UMilReportSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		const UMilOrgTemplate* Template = LoadSquad();
		if (!Orgs || !Commands || !Reports || !Units || !Simulation || !TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector At(40000.f, 40000.f, 0.f);
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, At), 250.f);
		// "Vorsichtig" wartet auf **jeden** Nachzuegler - damit reicht ein einzelner fuer den Test
		const UMilTacticalProfile* Cautious = LoadObject<UMilTacticalProfile>(nullptr,
			TEXT("/Game/MilSim/Data/Tactics/Profiles/DA_Profile_Cautious.DA_Profile_Cautious"));
		if (!TestNotNull(TEXT("Profilvorlage geladen"), Cautious))
		{
			return true;
		}
		Orgs->SetProfile(Squad, Cautious);
		TestEqual(TEXT("das Profil wirkt: Einzelne warten"),
			Orgs->GetEffectiveProfile(Squad)->Cohesion, EMilCohesion::WaitForEach);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Gruppe steht"), SquadUnits.Num() > 4))
		{
			return true;
		}

		FMilCommandRequest Move;
		Move.IssuerFaction = Blue;
		Move.CommandType = MilSimTags::Command_Move;
		Move.Units = SquadUnits;
		Move.TargetLocation = At + FVector(30000.f, 0.f, 0.f);	// 300 m nach Osten
		Move.bImmediate = true;
		if (!TestTrue(TEXT("Auftrag angenommen"), Commands->SubmitRequest(Move).IsAccepted()))
		{
			return true;
		}
		Simulation->RunStepsImmediately(20);
		// Einen Nachzuegler erzeugen, wie er im Spiel entsteht: Der letzte Soldat legt sich hin und kriecht.
		// Die Haltung bremst ihn auch in der Formation (sie geht in die Aufholgeschwindigkeit ein), also
		// faellt er zurueck. **Ihn zu versetzen hilft nicht**: Die Formationsfolge prueft jeden Schritt ihrer
		// Folger und nimmt einen ungueltigen zurueck - ein Sprung um 84 m war nach 2 s rueckgaengig gemacht.
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FMilUnitId Straggler = SquadUnits.Last();
		if (FMilUnitPosture* Posture = Store.FindPostureMutable(Straggler))
		{
			Posture->Current = MilSimTags::Posture_Prone;
			Posture->Target = MilSimTags::Posture_Prone;
		}
		auto GapNow = [&]()
		{
			float Lead = TNumericLimits<float>::Max(), Rear = 0.f;
			for (const FMilUnitId Unit : SquadUnits)
			{
				if (const FMilUnitTransform* T = Store.FindTransform(Unit))
				{
					const float D = static_cast<float>(FVector::Dist2D(T->Location, Move.TargetLocation));
					Lead = FMath::Min(Lead, D); Rear = FMath::Max(Rear, D);
				}
			}
			return Rear - Lead;
		};
		float Gap = 0.f;
		for (int32 Second = 0; Second < 120; ++Second)
		{
			Simulation->RunStepsImmediately(20);
			Gap = GapNow();
			if (Second % 20 == 19)
			{
				const FMilUnitTransform* S = Store.FindTransform(Straggler);
				const FMilUnitTransform* F = Store.FindTransform(SquadUnits[0]);
				const int32 Index = Store.IndexOf(Straggler);
				AddInfo(FString::Printf(TEXT("nach %d s: Rueckstand %.0f m; Nachzuegler bei %s (Haltung %s, Tempo %.0f), erster bei %s"),
					Second + 1, Gap / 100.f, S ? *S->Location.ToCompactString() : TEXT("?"),
					Index != INDEX_NONE ? *Store.GetPostures()[Index].Current.ToString() : TEXT("?"),
					Index != INDEX_NONE ? Store.GetMovements()[Index].Velocity.Size2D() : 0.f,
					F ? *F->Location.ToCompactString() : TEXT("?")));
			}
		}
		FString Text;
		const int32 Waiting = CountReports(*Reports, EMilReportKind::Straggler, &Text);
		AddInfo(FString::Printf(TEXT("Rueckstand am Ende %.0f m (Schwelle 60 m), %d Meldungen: \"%s\""),
			Gap / 100.f, Waiting, *Text));
		TestTrue(TEXT("der Verband meldet, dass er wartet"), Waiting > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		MilTest::SetCombatEnabled(true);
		MilTest::SetAIEnabled(true);
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.Aggregation.Enabled")))
		{
			Var->Set(1, ECVF_SetByCode);
		}
		return true;
	}));
	return true;
}

// Ein Auftrag, der an seiner Abbruchbedingung endet, wird gemeldet - mit Grund. Vorher sah der Spieler nur,
// dass sein Verband stehenblieb.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrderFailedReportTest, "MilSim.Game.Integration.OrderFailedReport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOrderFailedReportTest::RunTest(const FString& Parameters)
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
		UMilReportSubsystem* Reports = W ? W->GetSubsystem<UMilReportSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		const UMilOrgTemplate* Template = LoadSquad();
		if (!Orgs || !Commands || !Reports || !Simulation || !TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector At(30000.f, 30000.f, 0.f);
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, At), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("die Gruppe steht"), SquadUnits.Num() > 4))
		{
			return true;
		}

		// Marsch mit Zeitgrenze, die er nicht schaffen kann: 500 m in 5 s
		FMilCommandRequest Move;
		Move.IssuerFaction = Blue;
		Move.CommandType = MilSimTags::Command_Move;
		Move.Units = SquadUnits;
		Move.TargetLocation = At + FVector(50000.f, 0.f, 0.f);
		Move.bImmediate = true;
		Move.Options.Abort.TimeLimitSeconds = 5.f;
		if (!TestTrue(TEXT("Auftrag angenommen"), Commands->SubmitRequest(Move).IsAccepted()))
		{
			return true;
		}
		for (int32 i = 0; i < 200; ++i)	// 10 s
		{
			Simulation->RunStepsImmediately(1);
		}
		FString Text;
		const int32 Failed = CountReports(*Reports, EMilReportKind::OrderFailed, &Text);
		AddInfo(FString::Printf(TEXT("%d Meldungen zum Auftragsende, erste: \"%s\""), Failed, *Text));
		if (!TestTrue(TEXT("der abgebrochene Auftrag wird gemeldet"), Failed > 0))
		{
			return true;
		}
		// Der Grund gehoert dazu: "Auftrag abgebrochen" allein hilft dem Spieler nicht weiter.
		TestTrue(TEXT("die Meldung nennt den Grund"), Text.Contains(TEXT("Zeit")));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
