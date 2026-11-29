#include "Misc/AutomationTest.h"

#include "MilStrategicCampaign.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapCampaignContractTest,
	"MilSim.WorldMap.WK9.CampaignContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapCampaignContractTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap");
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FMilFreePlayScenarioPackage FreePlay;
	FMilCampaignPackage CampaignPackage;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(Dir / TEXT("WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(Dir / TEXT("WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(Dir / TEXT("WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(Dir / TEXT("WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(Dir / TEXT("WK6_CentralEuropeUnitValues.json"), Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(Dir / TEXT("WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors)
		&& FMilFreePlayScenarioPackage::LoadJsonFile(Dir / TEXT("WK8_CentralEuropeFreePlay.json"), FreePlay, &Error)
		&& FMilCampaignPackage::LoadJsonFile(Dir / TEXT("WK9_CentralEuropeCampaign.json"), CampaignPackage, &Error);
	if (!TestTrue(*FString::Printf(TEXT("WK2-WK9-Pakete geladen: %s %s"), *Error,
		*FString::Join(Errors, TEXT("; "))), bLoaded)) return true;

	Errors.Reset();
	TestTrue(*FString::Printf(TEXT("Kampagnenpaket bindet WK2-WK8: %s"), *FString::Join(Errors, TEXT("; "))),
		CampaignPackage.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, FreePlay, Errors));
	TestEqual(TEXT("fiktiver regionaler Kampagnenpilot vorhanden"), CampaignPackage.Campaigns.Num(), 1);
	TestEqual(TEXT("Kampagnendaten sind als fiktiv gekennzeichnet"), CampaignPackage.Campaigns[0].DataQuality,
		EMilStrategicDataQuality::Fictional);

	FString PackageJson;
	FMilCampaignPackage LoadedPackage;
	TestTrue(TEXT("Kampagnenpaket besteht JSON-Rundlauf"), CampaignPackage.ToJsonString(PackageJson, &Error)
		&& FMilCampaignPackage::FromJsonString(PackageJson, LoadedPackage, &Error)
		&& LoadedPackage.PackageId == CampaignPackage.PackageId
		&& LoadedPackage.PackageRevision == CampaignPackage.PackageRevision);
	FMilCampaignPackage WrongBinding = CampaignPackage;
	WrongBinding.MapPackageRevision = TEXT("manipuliert");
	Errors.Reset();
	TestFalse(TEXT("manipulierte Paketbindung wird abgelehnt"),
		WrongBinding.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, FreePlay, Errors));

	FMilCampaignSessionContract Contract;
	TestTrue(*FString::Printf(TEXT("bewusste Kampagnenauswahl erzeugt Vertrag: %s"), *Error),
		MilSim::WorldMap::BuildCampaignSessionContract(CampaignPackage,
			TEXT("campaign:regional-exercise-2022"), TEXT("campaign-session:test:1"),
			TEXT("actor:exercise:red"), NAME_None, 9173, Contract, &Error));
	TestTrue(TEXT("M1-Vertrag ist konfiguriert, aber noch nicht gestartet"), Contract.bEnabled
		&& Contract.Lifecycle == EMilCampaignLifecycle::Configured
		&& Contract.ActiveChapterId.IsNone() && Contract.ChapterRevision == 0);
	TestEqual(TEXT("Standardschwierigkeit wird aufgeloest"), Contract.DifficultyId,
		FName(TEXT("difficulty:normal")));
	TestEqual(TEXT("Kampagnen-Seed bleibt erhalten"), Contract.RandomSeed, 9173);
	const FMilCampaignSessionContract Unchanged = Contract;
	TestFalse(TEXT("nicht spielbarer Kampagnenakteur wird abgelehnt"),
		MilSim::WorldMap::BuildCampaignSessionContract(CampaignPackage,
			TEXT("campaign:regional-exercise-2022"), TEXT("campaign-session:test:bad"),
			TEXT("actor:state:de"), TEXT("difficulty:normal"), 1, Contract, &Error));
	TestEqual(TEXT("abgelehnte Auswahl ersetzt den vorhandenen Vertrag nicht"), Contract.SessionId,
		Unchanged.SessionId);

	FMilFreePlayNewGameSelection Selection;
	Selection.ScenarioId = TEXT("scenario:regional-exercise-2022");
	Selection.PlayerActorId = TEXT("actor:exercise:red");
	Selection.DifficultyId = TEXT("difficulty:normal");
	Selection.RandomSeed = 9173;
	FMilWorldMapSession Session;
	TestTrue(TEXT("WK8-Ausgangssession fuer Kampagnenvertrag startet"),
		MilSim::WorldMap::StartFreePlaySession(Map, Forces, Politics, Logistics, UnitValues, Operations,
			FreePlay, Selection, Session, &Error));
	Session.Campaign = Unchanged;
	FString SessionJson;
	FMilWorldMapSession LoadedSession;
	TestTrue(*FString::Printf(TEXT("Format-22-Kampagnenvertrag besteht Save/Load: %s"), *Error),
		Session.ToJsonString(SessionJson, &Error)
		&& FMilWorldMapSession::FromJsonString(SessionJson, Map, Forces, Politics, Logistics,
			UnitValues, Operations, LoadedSession, &Error)
		&& LoadedSession.FormatVersion == FMilWorldMapSession::LatestFormatVersion
		&& LoadedSession.Campaign.SessionId == Unchanged.SessionId
		&& LoadedSession.Campaign.Lifecycle == EMilCampaignLifecycle::Configured);

	FMilWorldMapSession Format21 = Session;
	Format21.FormatVersion = 21;
	FString Format21Json;
	FMilWorldMapSession Migrated21;
	TestTrue(TEXT("Format 21 migriert ohne erfundene Kampagne"),
		Format21.ToJsonString(Format21Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Format21Json, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Migrated21, &Error)
		&& Migrated21.FormatVersion == FMilWorldMapSession::LatestFormatVersion
		&& !Migrated21.Campaign.bEnabled
		&& Migrated21.Campaign.Lifecycle == EMilCampaignLifecycle::Inactive
		&& Migrated21.FreePlay.bEnabled);

	FMilWorldMapSession Format22 = Session;
	Format22.FormatVersion = 22;
	FString Format22Json;
	FMilWorldMapSession Migrated22;
	TestTrue(TEXT("Format 22 bewahrt konfigurierte Kampagnenauswahl"),
		Format22.ToJsonString(Format22Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Format22Json, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Migrated22, &Error)
		&& Migrated22.FormatVersion == FMilWorldMapSession::LatestFormatVersion
		&& Migrated22.Campaign.SessionId == Unchanged.SessionId
		&& Migrated22.Campaign.Lifecycle == EMilCampaignLifecycle::Configured);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapCampaignStartTest,
	"MilSim.WorldMap.WK9.CampaignStartAndPrologue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapCampaignStartTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap");
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FMilFreePlayScenarioPackage FreePlay;
	FMilCampaignPackage Campaigns;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(Dir / TEXT("WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(Dir / TEXT("WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(Dir / TEXT("WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(Dir / TEXT("WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(Dir / TEXT("WK6_CentralEuropeUnitValues.json"), Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(Dir / TEXT("WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors)
		&& FMilFreePlayScenarioPackage::LoadJsonFile(Dir / TEXT("WK8_CentralEuropeFreePlay.json"), FreePlay, &Error)
		&& FMilCampaignPackage::LoadJsonFile(Dir / TEXT("WK9_CentralEuropeCampaign.json"), Campaigns, &Error);
	if (!TestTrue(*FString::Printf(TEXT("WK2-WK9-Pakete fuer Kampagnenstart geladen: %s %s"),
		*Error, *FString::Join(Errors, TEXT("; "))), bLoaded)) return true;

	FMilCampaignNewGameSelection Selection;
	Selection.CampaignId = TEXT("campaign:regional-exercise-2022");
	Selection.PlayerActorId = TEXT("actor:exercise:red");
	Selection.DifficultyId = TEXT("difficulty:hard");
	Selection.RandomSeed = 4242;
	FMilWorldMapSession FirstStart;
	FMilWorldMapSession RepeatedStart;
	FMilCampaignPrologueView FirstPrologue;
	FMilCampaignPrologueView RepeatedPrologue;
	TestTrue(*FString::Printf(TEXT("atomarer Kampagnenstart A: %s"), *Error),
		MilSim::WorldMap::StartCampaignSession(Map, Forces, Politics, Logistics, UnitValues,
			Operations, FreePlay, Campaigns, Selection, FirstStart, FirstPrologue, &Error));
	TestTrue(*FString::Printf(TEXT("atomarer Kampagnenstart B: %s"), *Error),
		MilSim::WorldMap::StartCampaignSession(Map, Forces, Politics, Logistics, UnitValues,
			Operations, FreePlay, Campaigns, Selection, RepeatedStart, RepeatedPrologue, &Error));
	TestTrue(TEXT("Kampagne und zugrunde liegende Sandbox laufen gemeinsam"),
		FirstStart.Campaign.bEnabled
		&& FirstStart.Campaign.Lifecycle == EMilCampaignLifecycle::Running
		&& FirstStart.FreePlay.bEnabled
		&& FirstStart.FreePlay.Lifecycle == EMilFreePlayLifecycle::Running);
	TestEqual(TEXT("Prolog aktiviert erstes Kapitel"), FirstStart.Campaign.ActiveChapterId,
		FName(TEXT("chapter:regional-exercise:prologue")));
	TestEqual(TEXT("erster Kapiteleintritt besitzt Revision eins"), FirstStart.Campaign.ChapterRevision, 1);
	TestEqual(TEXT("Kampagnenstart verwendet Szenariobeginn"), FirstStart.GetCurrentTime(),
		FDateTime(2022, 1, 1, 6, 0));
	TestTrue(TEXT("Prolog ist datengetrieben und erklaert die Auswahl"),
		FirstPrologue.PrologueId == FName(TEXT("prologue:regional-exercise-2022"))
		&& !FirstPrologue.Title.IsEmpty() && !FirstPrologue.Summary.IsEmpty()
		&& FirstPrologue.BriefingLines.Num() == 3 && FirstPrologue.SelectionFacts.Num() == 5
		&& FirstPrologue.SelectionFacts == RepeatedPrologue.SelectionFacts);

	FString FirstJson;
	FString RepeatedJson;
	TestTrue(TEXT("identische Kampagnenauswahl erzeugt bytegleichen Start"),
		FirstStart.ToJsonString(FirstJson, &Error)
		&& RepeatedStart.ToJsonString(RepeatedJson, &Error)
		&& FirstJson == RepeatedJson);
	FMilWorldMapSession LoadedStart;
	FMilCampaignPrologueView RebuiltPrologue;
	TestTrue(TEXT("laufende Kampagne besteht Save/Load und rekonstruiert den Prolog"),
		FMilWorldMapSession::FromJsonString(FirstJson, Map, Forces, Politics, Logistics,
			UnitValues, Operations, LoadedStart, &Error)
		&& MilSim::WorldMap::BuildCampaignPrologueView(Campaigns, Forces, FreePlay,
			LoadedStart.Campaign, RebuiltPrologue, &Error)
		&& RebuiltPrologue.Title == FirstPrologue.Title
		&& RebuiltPrologue.SelectionFacts == FirstPrologue.SelectionFacts);

	const FString BeforeInvalidJson = FirstJson;
	const FName BeforeInvalidPrologue = FirstPrologue.PrologueId;
	FMilCampaignPackage InvalidPackage = Campaigns;
	InvalidPackage.MapPackageRevision = TEXT("manipuliert");
	TestFalse(TEXT("ungueltige Paketbindung verhindert Kampagnenstart"),
		MilSim::WorldMap::StartCampaignSession(Map, Forces, Politics, Logistics, UnitValues,
			Operations, FreePlay, InvalidPackage, Selection, FirstStart, FirstPrologue, &Error));
	FString AfterInvalidJson;
	TestTrue(TEXT("abgelehnter Start veraendert weder Spielstand noch Prolog"),
		FirstStart.ToJsonString(AfterInvalidJson, &Error)
		&& AfterInvalidJson == BeforeInvalidJson
		&& FirstPrologue.PrologueId == BeforeInvalidPrologue);
	return true;
}

#endif
