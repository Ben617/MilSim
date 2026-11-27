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
	FString FirstJson;
	FString RepeatedJson;
	TestTrue(TEXT("reproduzierbare Starts sind bytegleich serialisierbar"),
		FirstStart.ToJsonString(FirstJson, &Error) && RepeatedStart.ToJsonString(RepeatedJson, &Error)
		&& FirstJson == RepeatedJson);
	FMilWorldMapSession Untouched = FirstStart;
	Selection.PlayerActorId = TEXT("actor:state:de");
	TestFalse(TEXT("ungueltige Auswahl wird atomar abgelehnt"),
		MilSim::WorldMap::StartFreePlaySession(Map, Forces, Politics, Logistics, UnitValues, Operations,
			FreePlay, Selection, Untouched, &Error));
	TestEqual(TEXT("abgelehnter Start ersetzt bestehende Ausgabe nicht"),
		Untouched.FreePlay.SessionId, FirstStart.FreePlay.SessionId);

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
	TestEqual(TEXT("Sessionformat ist 17"), Loaded.FormatVersion, FMilWorldMapSession::LatestFormatVersion);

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
