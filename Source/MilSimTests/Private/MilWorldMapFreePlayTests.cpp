#include "Misc/AutomationTest.h"

#include "MilStrategicForces.h"
#include "MilStrategicFreePlay.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicOperations.h"
#include "MilStrategicPolitics.h"
#include "MilStrategicSimulation.h"
#include "MilStrategicUnitValues.h"
#include "MilWorldMapData.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapFreePlayContractTest,
	"MilSim.WorldMap.WK8.FreePlayContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapFreePlayContractTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap");
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FMilFreePlayScenarioPackage FreePlay;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(Dir / TEXT("WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(Dir / TEXT("WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(Dir / TEXT("WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(Dir / TEXT("WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(Dir / TEXT("WK6_CentralEuropeUnitValues.json"), Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(Dir / TEXT("WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors)
		&& FMilFreePlayScenarioPackage::LoadJsonFile(Dir / TEXT("WK8_CentralEuropeFreePlay.json"), FreePlay, &Error);
	if (!TestTrue(*FString::Printf(TEXT("WK2-WK8-Pakete geladen: %s %s"), *Error, *FString::Join(Errors, TEXT("; "))), bLoaded))
		return true;

	Errors.Reset();
	TestTrue(*FString::Printf(TEXT("Freies-Spiel-Paket ist vollstaendig gebunden: %s"), *FString::Join(Errors, TEXT("; "))),
		FreePlay.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	TestEqual(TEXT("drei datengetriebene Schwierigkeitsstufen"), FreePlay.Difficulties.Num(), 3);
	TestEqual(TEXT("regionaler Szenariovertrag vorhanden"), FreePlay.Scenarios.Num(), 1);
	TestEqual(TEXT("sechs datengetriebene Szenarioereignisse"), FreePlay.Scenarios[0].Events.Num(), 6);

	FMilFreePlaySessionContract Contract;
	TestTrue(*FString::Printf(TEXT("bewusste Auswahl erzeugt Sessionvertrag: %s"), *Error),
		MilSim::WorldMap::BuildFreePlaySessionContract(FreePlay,
			TEXT("scenario:regional-exercise-2022"), TEXT("freeplay-session:test:1"),
			TEXT("actor:exercise:blue"), NAME_None, 8128, Contract, &Error));
	TestTrue(TEXT("Vertrag aktiviert laufendes Freies Spiel"), Contract.bEnabled
		&& Contract.Lifecycle == EMilFreePlayLifecycle::Running);
	TestEqual(TEXT("Standardschwierigkeit wird aufgeloest"), Contract.DifficultyId, FName(TEXT("difficulty:normal")));
	TestEqual(TEXT("reproduzierbarer Startwert bleibt erhalten"), Contract.RandomSeed, 8128);
	TestFalse(TEXT("nicht spielbarer Akteur wird abgelehnt"),
		MilSim::WorldMap::BuildFreePlaySessionContract(FreePlay,
			TEXT("scenario:regional-exercise-2022"), TEXT("freeplay-session:test:bad"),
			TEXT("actor:de"), TEXT("difficulty:normal"), 1, Contract, &Error));

	FMilFreePlayNewGameSelection Selection;
	Selection.ScenarioId = TEXT("scenario:regional-exercise-2022");
	Selection.PlayerActorId = TEXT("actor:exercise:red");
	Selection.DifficultyId = TEXT("difficulty:hard");
	Selection.RandomSeed = 4242;
	FMilWorldMapSession FirstStart;
	FMilWorldMapSession RepeatedStart;
	TestTrue(*FString::Printf(TEXT("vollstaendiger roter Spielstart: %s"), *Error),
		MilSim::WorldMap::StartFreePlaySession(Map, Forces, Politics, Logistics, UnitValues, Operations,
			FreePlay, Selection, FirstStart, &Error));
	TestTrue(TEXT("identische Auswahl startet reproduzierbar"),
		MilSim::WorldMap::StartFreePlaySession(Map, Forces, Politics, Logistics, UnitValues, Operations,
			FreePlay, Selection, RepeatedStart, &Error));
	const FMilStrategicActorState* RedState = FirstStart.FindActorState(TEXT("actor:exercise:red"));
	const FMilStrategicActorState* BlueState = FirstStart.FindActorState(TEXT("actor:exercise:blue"));
	TestTrue(TEXT("gewaehltes Rot ist Human und Gegenseite Blau ist AI"),
		RedState && RedState->ControlMode == EMilStrategicControlMode::Human
		&& BlueState && BlueState->ControlMode == EMilStrategicControlMode::AI);
	TestEqual(TEXT("Spielstart verwendet Szenariobeginn"), FirstStart.GetCurrentTime(),
		FDateTime(2022, 1, 1, 6, 0));
	TestEqual(TEXT("Spielstart wertet alle acht Ziele aus"), FirstStart.FreePlay.VictoryConditionStates.Num(), 8);
	TestEqual(TEXT("erste Zielauswertung besitzt Revision eins"), FirstStart.FreePlay.EvaluationRevision, 1);
	TestNotNull(TEXT("Infrastrukturziel besitzt erklaerbaren Zustand"),
		FirstStart.FreePlay.VictoryConditionStates.FindByPredicate([](const auto& State)
			{ return State.ConditionId == TEXT("victory:red:infrastructure") && !State.Explanation.IsEmpty(); }));
	TestNotNull(TEXT("Bereitschaftsziel besitzt erklaerbaren Zustand"),
		FirstStart.FreePlay.VictoryConditionStates.FindByPredicate([](const auto& State)
			{ return State.ConditionId == TEXT("victory:red:readiness") && !State.Explanation.IsEmpty(); }));
	FString FirstJson;
	FString RepeatedJson;
	TestTrue(TEXT("reproduzierbare Starts sind bytegleich serialisierbar"),
		FirstStart.ToJsonString(FirstJson, &Error) && RepeatedStart.ToJsonString(RepeatedJson, &Error)
		&& FirstJson == RepeatedJson);
	FMilWorldMapSession StepA = FirstStart;
	FMilWorldMapSession StepB = RepeatedStart;
	FMilStrategicStepRecord RecordA;
	FMilStrategicStepRecord RecordB;
	TestTrue(*FString::Printf(TEXT("gemeinsamer strategischer Schritt A: %s"), *Error),
		MilSim::WorldMap::AdvanceFreePlayStrategicStep(Map, Forces, Politics, Logistics, UnitValues,
			Operations, FreePlay, 6.0, StepA, RecordA, &Error));
	TestTrue(TEXT("gemeinsamer strategischer Schritt B"),
		MilSim::WorldMap::AdvanceFreePlayStrategicStep(Map, Forces, Politics, Logistics, UnitValues,
			Operations, FreePlay, 6.0, StepB, RecordB, &Error));
	TestTrue(TEXT("sieben Phasen laufen in fester Reihenfolge"), RecordA.Phases.Num() == 7
		&& RecordA.Phases[0].Phase == EMilStrategicStepPhase::TimeAndMovement
		&& RecordA.Phases[1].Phase == EMilStrategicStepPhase::Politics
		&& RecordA.Phases[2].Phase == EMilStrategicStepPhase::Logistics
		&& RecordA.Phases[3].Phase == EMilStrategicStepPhase::UnitValues
		&& RecordA.Phases[4].Phase == EMilStrategicStepPhase::Fronts
		&& RecordA.Phases[5].Phase == EMilStrategicStepPhase::Engagements
		&& RecordA.Phases[6].Phase == EMilStrategicStepPhase::Victory);
	TestEqual(TEXT("Schritt schreibt sechs Stunden fort"), StepA.GetCurrentTime(),
		FirstStart.GetCurrentTime() + FTimespan::FromHours(6.0));
	TestEqual(TEXT("Schritthistorie besitzt Revision eins"), StepA.StrategicStepRevision, 1);
	TestEqual(TEXT("erster Schritt mobilisiert beide Reserven genau einmal"),
		StepA.FreePlay.EventApplications.Num(), 2);
	const FMilStrategicFormation* MobilizingBlue = StepA.FindFormation(TEXT("formation:exercise:blue:122-battalion"));
	const FMilStrategicFormation* MobilizingRed = StepA.FindFormation(TEXT("formation:exercise:red:222-battalion"));
	TestTrue(TEXT("beide Reserveverbaende befinden sich in Mobilisierung"),
		MobilizingBlue && MobilizingBlue->Condition.Availability == EMilStrategicAvailability::Mobilizing
		&& MobilizingRed && MobilizingRed->Condition.Availability == EMilStrategicAvailability::Mobilizing);
	TestEqual(TEXT("nur der KI-Akteur erhaelt eine strategische Entscheidung"),
		StepA.FreePlayStrategicAIDecisions.Num(), 1);
	if (!StepA.FreePlayStrategicAIDecisions.IsEmpty())
	{
		const FMilFreePlayStrategicAIDecision& StrategicDecision = StepA.FreePlayStrategicAIDecisions[0];
		TestEqual(TEXT("strategische Entscheidung gehoert konfigurierter KI Blau"), StrategicDecision.ActorId,
			FName(TEXT("actor:exercise:blue")));
		TestEqual(TEXT("fuenf eigene erklaerbare Prioritaetsfaktoren"), StrategicDecision.Factors.Num(), 5);
		TestTrue(TEXT("strategische KI nutzt autorisierte Operationsgrenzen"), StrategicDecision.bExecuted
			&& StrategicDecision.Type == EMilFreePlayStrategicAIDecisionType::ReinforceFront
			&& StepA.FrontAssignments.ContainsByPredicate([&StrategicDecision](const auto& Assignment)
				{ return Assignment.FormationId == StrategicDecision.FormationId && Assignment.bActive; })
			&& StepA.OperationOrders.ContainsByPredicate([&StrategicDecision](const auto& Order)
				{ return Order.RequestingActorId == StrategicDecision.ActorId
					&& Order.FormationIds.Contains(StrategicDecision.FormationId); }));
		TestFalse(TEXT("strategische Faktoren enthalten keine gegnerischen Detaildaten"),
			StrategicDecision.Factors.ContainsByPredicate([](const auto& Factor)
				{ return Factor.Id.ToString().Contains(TEXT("enemy")); }));
	}
	FString StepAJson;
	FString StepBJson;
	TestTrue(TEXT("identischer Zustand und Seed ergeben bytegleichen Folgezustand"),
		StepA.ToJsonString(StepAJson, &Error) && StepB.ToJsonString(StepBJson, &Error)
		&& StepAJson == StepBJson && RecordA.Seed == RecordB.Seed);
	FString BeforeRepeatedEvents;
	FString AfterRepeatedEvents;
	StepA.ToJsonString(BeforeRepeatedEvents, &Error);
	TestTrue(TEXT("bereits angewendete Ereignisse sind idempotent"),
		MilSim::WorldMap::ApplyDueFreePlayEvents(Map, Forces, Logistics, FreePlay, StepA, &Error) == 0
		&& StepA.ToJsonString(AfterRepeatedEvents, &Error) && AfterRepeatedEvents == BeforeRepeatedEvents);
	FMilWorldMapSession EventProgression = StepA;
	FMilStrategicStepRecord ProductionStep;
	FMilStrategicStepRecord ReinforcementStep;
	TestTrue(TEXT("zweiter Schritt wendet beide Produktionsereignisse an"),
		MilSim::WorldMap::AdvanceFreePlayStrategicStep(Map, Forces, Politics, Logistics, UnitValues,
			Operations, FreePlay, 6.0, EventProgression, ProductionStep, &Error)
		&& EventProgression.FreePlay.EventApplications.Num() == 4
		&& EventProgression.FindProductionOrder(TEXT("production-order:freeplay:event:blue:production-medical"))
		&& EventProgression.FindProductionOrder(TEXT("production-order:freeplay:event:red:production-spares")));
	TestTrue(TEXT("dritter Schritt aktiviert beide Verstaerkungen"),
		MilSim::WorldMap::AdvanceFreePlayStrategicStep(Map, Forces, Politics, Logistics, UnitValues,
			Operations, FreePlay, 12.0, EventProgression, ReinforcementStep, &Error)
		&& EventProgression.FreePlay.EventApplications.Num() == 6
		&& EventProgression.FindFormation(TEXT("formation:exercise:blue:122-battalion"))->Condition.Availability
			== EMilStrategicAvailability::Active
		&& EventProgression.FindFormation(TEXT("formation:exercise:red:222-battalion"))->Condition.Availability
			== EMilStrategicAvailability::Active);

	FMilWorldMapSession Campaign = FirstStart;
	const double CampaignStarted = FPlatformTime::Seconds();
	bool bCampaignValid = true;
	bool bMidCampaignLoaded = false;
	while (Campaign.FreePlay.Lifecycle == EMilFreePlayLifecycle::Running
		&& Campaign.StrategicStepRevision < 40)
	{
		FMilStrategicStepRecord CampaignStep;
		if (!MilSim::WorldMap::AdvanceFreePlayStrategicStep(Map, Forces, Politics, Logistics, UnitValues,
			Operations, FreePlay, 24.0, Campaign, CampaignStep, &Error))
		{
			bCampaignValid = false;
			break;
		}
		if (Campaign.StrategicStepRevision == 10)
		{
			FString MidJson;
			FMilWorldMapSession MidLoaded;
			bMidCampaignLoaded = Campaign.ToJsonString(MidJson, &Error)
				&& FMilWorldMapSession::FromJsonString(MidJson, Map, Forces, Politics, Logistics,
					UnitValues, Operations, MidLoaded, &Error);
			if (!bMidCampaignLoaded)
			{
				bCampaignValid = false;
				break;
			}
			Campaign = MoveTemp(MidLoaded);
		}
	}
	const double CampaignMs = (FPlatformTime::Seconds() - CampaignStarted) * 1000.0;
	FString CampaignJson;
	FMilWorldMapSession LoadedCampaign;
	const bool bCampaignRoundTrip = Campaign.ToJsonString(CampaignJson, &Error)
		&& FMilWorldMapSession::FromJsonString(CampaignJson, Map, Forces, Politics, Logistics,
			UnitValues, Operations, LoadedCampaign, &Error);
	TestTrue(*FString::Printf(TEXT("regionaler End-to-End-Lauf schliesst gueltig ab: %s"), *Error),
		bCampaignValid && bMidCampaignLoaded && bCampaignRoundTrip
		&& Campaign.FreePlay.Lifecycle == EMilFreePlayLifecycle::Completed
		&& Campaign.FreePlay.PlayerOutcome != EMilFreePlayOutcome::None
		&& Campaign.FreePlay.EventApplications.Num() == 6
		&& Campaign.StrategicStepRevision == 30
		&& LoadedCampaign.FreePlay.PlayerOutcome == Campaign.FreePlay.PlayerOutcome);
	TestTrue(FString::Printf(TEXT("30-Tage-Sandbox bleibt unter 10000 ms: %.2f ms"), CampaignMs),
		CampaignMs < 10000.0);
	const double CampaignMegabytes = static_cast<double>(CampaignJson.Len() * sizeof(TCHAR)) / (1024.0 * 1024.0);
	const double InitialMegabytes = static_cast<double>(FirstJson.Len() * sizeof(TCHAR)) / (1024.0 * 1024.0);
	const double GrowthMegabytes = CampaignMegabytes - InitialMegabytes;
	TestTrue(FString::Printf(TEXT("abgeschlossene Sandbox bleibt unter 64 MiB: %.3f MiB"), CampaignMegabytes),
		CampaignMegabytes < 64.0);
	TestTrue(FString::Printf(TEXT("30 Tage Historie wachsen um weniger als 4 MiB: %.3f MiB"), GrowthMegabytes),
		GrowthMegabytes < 4.0);
	AddInfo(FString::Printf(TEXT("WK8-M8 Sandbox: %.2f ms, %.3f MiB (Start %.3f, Wachstum %.3f), %d Schritte, %d Ereignisse"),
		CampaignMs, CampaignMegabytes, InitialMegabytes, GrowthMegabytes, Campaign.StrategicStepRevision,
		Campaign.FreePlay.EventApplications.Num()));
	AddInfo(FString::Printf(TEXT("WK8-M8 Historien: E=%d PE=%d LE=%d PAI=%d LAI=%d SAI=%d FR=%d FA=%d OR=%d ER=%d BP=%d BR=%d"),
		Campaign.Events.Num(), Campaign.PoliticalEvents.Num(), Campaign.LogisticsEvents.Num(),
		Campaign.PoliticalAIDecisions.Num(), Campaign.LogisticsAIDecisions.Num(),
		Campaign.FreePlayStrategicAIDecisions.Num(), Campaign.FrontSectionRevisions.Num(),
		Campaign.FrontAssignmentRevisions.Num(), Campaign.OperationOrderRevisions.Num(),
		Campaign.EngagementRevisions.Num(), Campaign.BattlePackages.Num(), Campaign.BattleReports.Num()));
	AddInfo(FString::Printf(TEXT("WK8-M8 Logistik/Einheiten: RT=%d SD=%d CR=%d SO=%d SH=%d PO=%d PC=%d EC=%d RC=%d UO=%d DR=%d DA=%d"),
		Campaign.ResourceTransactions.Num(), Campaign.SupplyDemands.Num(), Campaign.CapacityReservations.Num(),
		Campaign.SupplyOrders.Num(), Campaign.Shipments.Num(), Campaign.ProductionOrders.Num(),
		Campaign.PersonnelChanges.Num(), Campaign.EquipmentChanges.Num(), Campaign.ReadinessChanges.Num(),
		Campaign.UnitValueOperations.Num(), Campaign.DiplomaticRelationChanges.Num(),
		Campaign.DiplomaticAgreementChanges.Num()));
	FMilWorldMapSession LoadedStep;
	TestTrue(TEXT("gemeinsamer Schritt besteht Save/Load"), FMilWorldMapSession::FromJsonString(
		StepAJson, Map, Forces, Politics, Logistics, UnitValues, Operations, LoadedStep, &Error)
		&& LoadedStep.StrategicStepHistory.Num() == 1
		&& LoadedStep.StrategicStepHistory[0].Phases.Num() == 7);
	FMilWorldMapSession PausedStep = StepA;
	PausedStep.bPaused = true;
	FString PausedBefore;
	FString PausedAfter;
	PausedStep.ToJsonString(PausedBefore, &Error);
	FMilStrategicStepRecord RejectedRecord;
	TestFalse(TEXT("pausierter Schritt wird atomar abgelehnt"),
		MilSim::WorldMap::AdvanceFreePlayStrategicStep(Map, Forces, Politics, Logistics, UnitValues,
			Operations, FreePlay, 6.0, PausedStep, RejectedRecord, &Error));
	TestTrue(TEXT("abgelehnter Schritt veraendert Session nicht"),
		PausedStep.ToJsonString(PausedAfter, &Error) && PausedAfter == PausedBefore);
	FMilWorldMapSession Untouched = FirstStart;
	Selection.PlayerActorId = TEXT("actor:state:de");
	TestFalse(TEXT("ungueltige Auswahl wird atomar abgelehnt"),
		MilSim::WorldMap::StartFreePlaySession(Map, Forces, Politics, Logistics, UnitValues, Operations,
			FreePlay, Selection, Untouched, &Error));
	TestEqual(TEXT("abgelehnter Start ersetzt bestehende Ausgabe nicht"),
		Untouched.FreePlay.SessionId, FirstStart.FreePlay.SessionId);
	FMilWorldMapSession TimedSession = FirstStart;
	TimedSession.CurrentTime = TimedSession.FreePlay.EndsAt;
	TestTrue(TEXT("Zeitende schliesst laufendes Szenario ab"),
		MilSim::WorldMap::EvaluateFreePlayVictoryConditions(Map, Forces, Logistics, UnitValues,
			Operations, FreePlay, TimedSession, &Error)
		&& TimedSession.FreePlay.Lifecycle == EMilFreePlayLifecycle::Completed
		&& TimedSession.FreePlay.PlayerOutcome != EMilFreePlayOutcome::None);
	const FMilFreePlayVictoryConditionState* TimedSurvival =
		TimedSession.FreePlay.VictoryConditionStates.FindByPredicate([](const auto& State)
			{ return State.ConditionId == TEXT("victory:red:survive"); });
	TestTrue(TEXT("Zeitbedingung ist am Szenarioende erfuellt"), TimedSurvival && TimedSurvival->bSatisfied);

	Selection.PlayerActorId = TEXT("actor:exercise:blue");
	FMilWorldMapSession VictorySession;
	TestTrue(TEXT("blauer Zielslice startet"),
		MilSim::WorldMap::StartFreePlaySession(Map, Forces, Politics, Logistics, UnitValues, Operations,
			FreePlay, Selection, VictorySession, &Error));
	const FMilWorldMapRegion* TargetRegion = Map.FindRegion(TEXT("region:de"));
	TestTrue(TEXT("Zielregion und dynamische Kontrollflaeche vorhanden"),
		TargetRegion && !TargetRegion->Polygons.IsEmpty() && !VictorySession.ControlAreas.IsEmpty()
		&& !VictorySession.FrontLines.IsEmpty());
	if (TargetRegion && !TargetRegion->Polygons.IsEmpty() && !VictorySession.ControlAreas.IsEmpty()
		&& !VictorySession.FrontLines.IsEmpty())
	{
		VictorySession.ControlAreas[0].Polygons = TargetRegion->Polygons;
		VictorySession.ControlAreas[0].ControllerStateId = VictorySession.FrontLines[0].SideAStateId;
		VictorySession.CurrentTime += FTimespan::FromSeconds(1.0);
		TestTrue(*FString::Printf(TEXT("dynamische Kontrolle loest Zielauswertung aus: %s"), *Error),
			MilSim::WorldMap::EvaluateFreePlayVictoryConditions(Map, Forces, Logistics, UnitValues,
				Operations, FreePlay, VictorySession, &Error));
		TestTrue(TEXT("Pflichtziel schliesst genau einmal mit Spielersieg ab"),
			VictorySession.FreePlay.Lifecycle == EMilFreePlayLifecycle::Completed
			&& VictorySession.FreePlay.PlayerOutcome == EMilFreePlayOutcome::Victory
			&& VictorySession.FreePlay.WinnerActorIds.Num() == 1
			&& VictorySession.FreePlay.WinnerActorIds[0] == TEXT("actor:exercise:blue"));
		FString CompletedJson;
		FString RepeatedCompletedJson;
		TestTrue(TEXT("abgeschlossener Zustand serialisierbar"), VictorySession.ToJsonString(CompletedJson, &Error));
		TestTrue(TEXT("erneute Auswertung ist idempotent"),
			MilSim::WorldMap::EvaluateFreePlayVictoryConditions(Map, Forces, Logistics, UnitValues,
				Operations, FreePlay, VictorySession, &Error)
			&& VictorySession.ToJsonString(RepeatedCompletedJson, &Error)
			&& RepeatedCompletedJson == CompletedJson);
		FMilWorldMapSession LoadedCompleted;
		TestTrue(TEXT("Abschluss besteht Save/Load"), FMilWorldMapSession::FromJsonString(
			CompletedJson, Map, Forces, Politics, Logistics, UnitValues, Operations, LoadedCompleted, &Error));
		TestEqual(TEXT("Spielerausgang bleibt Sieg"), LoadedCompleted.FreePlay.PlayerOutcome,
			EMilFreePlayOutcome::Victory);
	}

	FMilWorldMapSession Session;
	if (!Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilFreePlaySessionContract ActiveContract;
	MilSim::WorldMap::BuildFreePlaySessionContract(FreePlay,
		TEXT("scenario:regional-exercise-2022"), TEXT("freeplay-session:test:roundtrip"),
		TEXT("actor:exercise:blue"), TEXT("difficulty:hard"), 77, ActiveContract, &Error);
	Session.FreePlay = ActiveContract;
	TestTrue(TEXT("Spielerakteur wird als Mensch gebunden"), Session.SetActorControlMode(Forces,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, TEXT("WK8-M1 Test"), &Error));
	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(*FString::Printf(TEXT("Format-17-Rundlauf: %s"), *Error), Session.ToJsonString(Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Json, Map, Forces, Loaded, &Error));
	TestEqual(TEXT("Session-ID bleibt stabil"), Loaded.FreePlay.SessionId, ActiveContract.SessionId);
	TestEqual(TEXT("Szenario-ID bleibt stabil"), Loaded.FreePlay.ScenarioId, ActiveContract.ScenarioId);
	TestEqual(TEXT("Schwierigkeit bleibt stabil"), Loaded.FreePlay.DifficultyId, ActiveContract.DifficultyId);
	TestEqual(TEXT("Sessionformat ist 21"), Loaded.FormatVersion, FMilWorldMapSession::LatestFormatVersion);

	FMilWorldMapSession Format20 = EventProgression;
	Format20.FormatVersion = 20;
	FString Format20Json;
	FMilWorldMapSession Migrated20;
	TestTrue(TEXT("Format 20 migriert ohne erfundene Ereignisanwendungshistorie"),
		Format20.ToJsonString(Format20Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Format20Json, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Migrated20, &Error)
		&& Migrated20.FreePlay.EventApplications.IsEmpty()
		&& Migrated20.FreePlayStrategicAIDecisions.Num()
			== EventProgression.FreePlayStrategicAIDecisions.Num());

	FMilWorldMapSession Format19 = StepA;
	Format19.FormatVersion = 19;
	FString Format19Json;
	FMilWorldMapSession Migrated19;
	TestTrue(TEXT("Format 19 migriert ohne erfundene strategische KI-Historie"),
		Format19.ToJsonString(Format19Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Format19Json, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Migrated19, &Error)
		&& Migrated19.FreePlayStrategicAIDecisions.IsEmpty()
		&& Migrated19.StrategicStepHistory.Num() == StepA.StrategicStepHistory.Num());

	FMilWorldMapSession Format18 = StepA;
	Format18.FormatVersion = 18;
	FString Format18Json;
	FMilWorldMapSession Migrated18;
	TestTrue(TEXT("Format 18 migriert ohne erfundene Schritthistorie"),
		Format18.ToJsonString(Format18Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Format18Json, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Migrated18, &Error)
		&& Migrated18.StrategicStepRevision == 0 && Migrated18.StrategicStepHistory.IsEmpty());

	FMilWorldMapSession Format17 = FirstStart;
	Format17.FormatVersion = 17;
	FString Format17Json;
	FMilWorldMapSession Migrated17;
	TestTrue(TEXT("Format 17 bewahrt Auswahl und migriert ohne erfundenen Zielfortschritt"),
		Format17.ToJsonString(Format17Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Format17Json, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Migrated17, &Error)
		&& Migrated17.FreePlay.bEnabled && Migrated17.FreePlay.PlayerActorId == FirstStart.FreePlay.PlayerActorId
		&& Migrated17.FreePlay.VictoryConditionStates.IsEmpty()
		&& Migrated17.FreePlay.Lifecycle == EMilFreePlayLifecycle::Running);

	FMilWorldMapSession Legacy = Session;
	Legacy.FormatVersion = 16;
	FString LegacyJson;
	FMilWorldMapSession Migrated;
	TestTrue(TEXT("Format 16 wird geladen und migriert"), Legacy.ToJsonString(LegacyJson, &Error)
		&& FMilWorldMapSession::FromJsonString(LegacyJson, Map, Forces, Migrated, &Error));
	TestTrue(TEXT("Migration erfindet kein Freies Spiel"), !Migrated.FreePlay.bEnabled
		&& Migrated.FreePlay.Lifecycle == EMilFreePlayLifecycle::LegacySandbox
		&& Migrated.FreePlay.PlayerActorId.IsNone());

	FString PackageJson;
	FMilFreePlayScenarioPackage PackageRoundTrip;
	TestTrue(TEXT("Szenariopaket JSON-Rundlauf"), FreePlay.ToJsonString(PackageJson, &Error)
		&& FMilFreePlayScenarioPackage::FromJsonString(PackageJson, PackageRoundTrip, &Error));
	TestEqual(TEXT("Paketrevision bleibt erhalten"), PackageRoundTrip.PackageRevision, FreePlay.PackageRevision);
	FMilFreePlayScenarioPackage WrongRevision = FreePlay;
	WrongRevision.OperationsPackageRevision = TEXT("falsch");
	Errors.Reset();
	TestFalse(TEXT("falsche Paketbindung wird abgelehnt"),
		WrongRevision.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	return true;
}

#endif
