#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "JsonObjectConverter.h"
#include "MilStrategicForces.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicPolitics.h"
#include "MilStrategicSimulation.h"
#include "MilStrategicUnitValues.h"
#include "MilWorldMapData.h"
#include "MilWorldMapTools.h"
#include "SMilWorldMap.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapDataTest, "MilSim.WorldMap.Core.Document",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapDataTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document = FMilWorldMapDocument::MakeMilestoneSample();
	TArray<FString> Errors;
	TestTrue(FString::Printf(TEXT("Testdatensatz gueltig: %s"), *FString::Join(Errors, TEXT("; "))), Document.Validate(Errors));
	TestEqual(TEXT("sechs administrative Regionen"), Document.Regions.Num(), 6);
	TestEqual(TEXT("drei Staaten"), Document.States.Num(), 3);
	const FMilWorldMapRegion* Region = Document.FindRegion(TEXT("Mittelbund.Sued"));
	TestNotNull(TEXT("stabile Regions-ID"), Region);
	if (Region)
	{
		TestEqual(TEXT("Staat getrennt gespeichert"), Region->StateId, FName(TEXT("Mittelbund")));
	}
	const FMilWorldMapRegion* At = Document.FindRegionAt(FMilGeoCoordinate(50.0, 11.0));
	TestTrue(TEXT("Punkt wird einer Verwaltungsregion zugeordnet"), At && At->Id == TEXT("Mittelbund.Sued"));
	TestNull(TEXT("Punkt ausserhalb bleibt frei"), Document.FindRegionAt(FMilGeoCoordinate(60.0, 20.0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapPackageMigrationTest, "MilSim.WorldMap.Core.PackageMigration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapPackageMigrationTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Legacy;
	FString Error;
	TestTrue(TEXT("WK-M1-bis-M9-JSON wird weiterhin geladen"), FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Legacy, &Error));
	TestEqual(TEXT("Legacy-Paket wird auf WK2-Format migriert"), Legacy.FormatVersion, FMilWorldMapDocument::LatestFormatVersion);
	TestTrue(TEXT("Migration vergibt stabile Paketidentitaet"), !Legacy.PackageId.IsNone() && !Legacy.PackageRevision.IsEmpty());
	TestTrue(TEXT("Migration erzeugt Herkunftsnachweis"), Legacy.Sources.Num() == 1 && !Legacy.Regions[0].SourceId.IsNone());
	TestTrue(TEXT("alte Einzelgrenze wird Polygon"), Legacy.Regions[0].Polygons.Num() == 1
		&& Legacy.Regions[0].Polygons[0].Outer.Points.Num() == Legacy.Regions[0].Boundary.Num());

	FMilWorldMapSession Session;
	Session.Initialize(Legacy, 2);
	Session.FormatVersion = 1;
	Session.MapPackageId = NAME_None;
	Session.MapPackageRevision.Reset();
	TestTrue(TEXT("alte Session wird auf Paketbindung migriert"), Session.MigrateToLatest(Legacy, &Error));
	TestTrue(TEXT("migrierte Session ist gueltig"), Session.FormatVersion == FMilWorldMapSession::LatestFormatVersion
		&& Session.MapPackageId == Legacy.PackageId && Session.MapPackageRevision == Legacy.PackageRevision);
	FMilWorldMapSession BoundSession;
	BoundSession.Initialize(Legacy, 0);
	BoundSession.FormatVersion = 2;
	BoundSession.MapPackageRevision = TEXT("falsche-revision");
	BoundSession.InfrastructureStates.Reset();
	TestTrue(TEXT("Sessionformat 2 erhaelt bei Migration seine Paketbindung"),
		BoundSession.MigrateToLatest(Legacy, &Error) && BoundSession.MapPackageRevision == TEXT("falsche-revision"));
	TArray<FString> MigrationErrors;
	TestFalse(TEXT("falsche alte Paketbindung wird nach Migration abgelehnt"), BoundSession.Validate(Legacy, MigrationErrors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapMultiPolygonTest, "MilSim.WorldMap.Core.MultiPolygon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapMultiPolygonTest::RunTest(const FString& Parameters)
{
	const FString Json = TEXT(R"json({
		"formatVersion":2,"packageId":"package:test","packageRevision":"r1","referenceDate":"2022-01-01","displayName":"Test",
		"sources":[{"id":"source:test","title":"Testquelle","license":"Testlizenz","url":"https://example.invalid","dataDate":"2022","sha256":"abc"}],
		"idAliases":[{"legacy":"region:old","current":"region:new"}],
		"states":[{"id":"state:test","name":"Teststaat","shortName":"TS","source":"source:test","sourceFeatureId":"S"}],
		"regions":[{"id":"region:new","name":"Inselregion","state":"state:test","parent":"","level":1,
			"source":"source:test","sourceFeatureId":"R","qualityLevel":2,
			"polygons":[
				{"outer":[[0,0],[0,4],[4,4],[4,0]],"holes":[[[1,1],[1,2],[2,2],[2,1]]]},
				{"outer":[[10,10],[10,11],[11,11],[11,10]],"holes":[]}
			]}]
	})json");
	FMilWorldMapDocument Document;
	FString Error;
	TestTrue(FString::Printf(TEXT("WK2-Paket wird geladen: %s"), *Error), FMilWorldMapDocument::FromJsonString(Json, Document, &Error));
	const FMilWorldMapRegion* Region = Document.FindRegion(TEXT("region:old"));
	TestTrue(TEXT("Alias loest auf stabile aktuelle ID auf"), Region && Region->Id == TEXT("region:new"));
	TestTrue(TEXT("Punkt im ersten Polygon"), Region && MilSim::WorldMap::PointInRegion(FMilGeoCoordinate(3, 3), *Region));
	TestFalse(TEXT("Punkt im Innenring ist ausserhalb"), Region && MilSim::WorldMap::PointInRegion(FMilGeoCoordinate(1.5, 1.5), *Region));
	TestTrue(TEXT("Punkt auf zweiter Insel"), Region && MilSim::WorldMap::PointInRegion(FMilGeoCoordinate(10.5, 10.5), *Region));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapImportTest, "MilSim.WorldMap.Core.TextImport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapImportTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	const FString Filename = FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json");
	if (!TestTrue(FString::Printf(TEXT("Textdaten geladen: %s"), *Error), FMilWorldMapDocument::LoadJsonFile(Filename, Document, &Error)))
	{
		return true;
	}
	TestEqual(TEXT("drei Staaten importiert"), Document.States.Num(), 3);
	TestEqual(TEXT("acht Verwaltungsregionen importiert"), Document.Regions.Num(), 8);
	TestEqual(TEXT("neun Infrastrukturpunkte importiert"), Document.InfrastructureNodes.Num(), 9);
	TestEqual(TEXT("elf Verkehrsverbindungen importiert"), Document.TransportLinks.Num(), 11);
	TestEqual(TEXT("eine dynamische Front importiert"), Document.FrontLines.Num(), 1);
	const FMilWorldMapRegion* District = Document.FindRegion(TEXT("Mittelbund.Sued.Nordkreis"));
	TestTrue(TEXT("zweite Verwaltungsebene mit Oberregion"), District && District->AdministrativeLevel == 2
		&& District->ParentRegionId == TEXT("Mittelbund.Sued") && District->StateId == TEXT("Mittelbund"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapPilotRegionsTest, "MilSim.WorldMap.WK2.PilotRegions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapPilotRegionsTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	const FString Filename = FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json");
	if (!TestTrue(FString::Printf(TEXT("Mitteleuropa-Paket geladen: %s"), *Error),
		FMilWorldMapDocument::LoadJsonFile(Filename, Document, &Error)))
	{
		return true;
	}
	TestEqual(TEXT("zehn Staaten im Pilotgebiet"), Document.States.Num(), 10);
	TestEqual(TEXT("neun dokumentierte Natural-Earth-Quellen"), Document.Sources.Num(), 9);
	TestEqual(TEXT("neun benannte Seegebiete"), Document.SeaAreas.Num(), 9);
	TestTrue(TEXT("Verwaltungsebene 0 und 1 importiert"), Document.Regions.Num() > 200);
	const int32 GermanStates = Document.Regions.FilterByPredicate([](const FMilWorldMapRegion& Region)
	{
		return Region.StateId == TEXT("state:de") && Region.AdministrativeLevel == 1;
	}).Num();
	TestEqual(TEXT("Deutschland hat 16 Bundeslaender"), GermanStates, 16);
	const FMilWorldMapRegion* Bavaria = Document.FindRegionAt(FMilGeoCoordinate(48.137, 11.575));
	TestTrue(TEXT("Muenchen liegt in Bayern"), Bavaria && Bavaria->Id == TEXT("region:de:de-by"));
	const FMilWorldMapSeaArea* NorthSea = Document.FindSeaAreaAt(FMilGeoCoordinate(56.0, 4.0));
	TestTrue(TEXT("Nordsee ist als Seegebiet abfragbar"), NorthSea && NorthSea->Id == TEXT("sea:north-sea"));
	const FMilWorldMapRegion* France = Document.FindRegion(TEXT("region:fr"));
	TestTrue(TEXT("Inseln bleiben als Multi-Polygon erhalten"), France && France->Polygons.Num() > 1);
	const FMilWorldMapSource* Admin0 = Document.FindSource(TEXT("source:natural-earth-admin0"));
	TestTrue(TEXT("Quellenrevision und Public-Domain-Lizenz dokumentiert"), Admin0
		&& Admin0->Sha256 == TEXT("C7C969A764055D98B041549E264F60285E07F7D5221265C517CBC22E16222464")
		&& Admin0->License.Contains(TEXT("Public Domain")));
	TestTrue(TEXT("Infrastruktur und Verkehrsgraph sind enthalten"), Document.InfrastructureNodes.Num() >= 100
		&& Document.TransportLinks.Num() >= 300);
	TestTrue(TEXT("anerkannte Landgrenzen sind eigener Layer"), Document.RecognizedBoundaries.Num() > 400
		&& Document.TerritorialClaims.IsEmpty() && Document.ControlAreas.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicInfrastructureTest, "MilSim.WorldMap.WK2.StrategicInfrastructure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicInfrastructureTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	TestEqual(TEXT("249 strategische Infrastrukturknoten"), Document.InfrastructureNodes.Num(), 249);
	TestEqual(TEXT("142 wichtige Orte"), Document.InfrastructureNodes.FilterByPredicate([](const FMilInfrastructureNode& Node)
	{
		return Node.Type == EMilInfrastructureType::City;
	}).Num(), 142);
	TestEqual(TEXT("38 Flugplaetze"), Document.InfrastructureNodes.FilterByPredicate([](const FMilInfrastructureNode& Node)
	{
		return Node.Type == EMilInfrastructureType::Airfield;
	}).Num(), 38);
	TestEqual(TEXT("69 Haefen"), Document.InfrastructureNodes.FilterByPredicate([](const FMilInfrastructureNode& Node)
	{
		return Node.Type == EMilInfrastructureType::Port;
	}).Num(), 69);
	TestTrue(TEXT("jeder Knoten hat stabile ID, Region und Herkunft"),
		Document.InfrastructureNodes.ContainsByPredicate([&Document](const FMilInfrastructureNode& Node)
		{
			return Node.Id.IsNone() || Node.RegionId.IsNone() || !Document.FindRegion(Node.RegionId)
				|| Node.SourceId.IsNone() || !Document.FindSource(Node.SourceId)
				|| Node.SourceFeatureId.IsEmpty() || Node.DataDate.IsEmpty();
		}) == false);
	const FMilWorldMapSource* Places = Document.FindSource(TEXT("source:natural-earth-places"));
	TestTrue(TEXT("Ortsquelle ist gepinnt und geprueft"), Places
		&& Places->Sha256 == TEXT("BB178EF3D5A1E8DB353C86ADA0C2D8E0DA17975BE963359538790EF1605836B1")
		&& Places->License.Contains(TEXT("Public Domain")));
	const FMilInfrastructureNode* Berlin = Document.InfrastructureNodes.FindByPredicate([](const FMilInfrastructureNode& Node)
	{
		return Node.DisplayName == TEXT("Berlin") && Node.Type == EMilInfrastructureType::City;
	});
	TestTrue(TEXT("Berlin besitzt Verwaltungseinheitenbezug und Quellen-ID"), Berlin
		&& Berlin->RegionId == TEXT("region:de:de-be") && !Berlin->SourceFeatureId.IsEmpty());
	TArray<FString> Errors;
	TestTrue(FString::Printf(TEXT("Entwicklerpruefung gruen: %s"), *FString::Join(Errors, TEXT("; "))),
		Document.Validate(Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapFrontTest, "MilSim.WorldMap.Core.DynamicFront",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapFrontTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	const FMilFrontLine* Front = Document.FindFrontLine(TEXT("Front.Sued"));
	if (!TestNotNull(TEXT("Front vorhanden"), Front)) return true;
	const FMilWorldMapRegion* CrossedRegion = Document.FindRegionAt(Front->Points[1]);
	TestNotNull(TEXT("Front durchschneidet eine Verwaltungsregion"), CrossedRegion);
	TestEqual(TEXT("Nordseite gehoert Seite A"), Document.EvaluateControl(*Front, FMilGeoCoordinate(50.0, 10.8)), EMilControlSide::SideA);
	TestEqual(TEXT("Suedseite gehoert Seite B"), Document.EvaluateControl(*Front, FMilGeoCoordinate(48.8, 10.8)), EMilControlSide::SideB);
	TestEqual(TEXT("Frontbereich ist umkaempft"), Document.EvaluateControl(*Front, Front->Points[1]), EMilControlSide::Contested);
	const FMilGeoCoordinate Before = Front->Points[1];
	TestTrue(TEXT("Frontpunkt dynamisch verschoben"), Document.MoveFrontPoint(Front->Id, 1,
		FMilGeoCoordinate(Before.Latitude + 0.1, Before.Longitude)));
	Front = Document.FindFrontLine(TEXT("Front.Sued"));
	TestTrue(TEXT("Revision und Ort fortgeschrieben"), Front && Front->Revision == 1
		&& FMath::IsNearlyEqual(Front->Points[1].Latitude, Before.Latitude + 0.1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapBoundaryLayersTest, "MilSim.WorldMap.WK2.BoundaryLayers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapBoundaryLayersTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	TestEqual(TEXT("anerkannte Szenariogrenze getrennt importiert"), Document.RecognizedBoundaries.Num(), 1);
	TestEqual(TEXT("zwei parallele Ansprueche"), Document.TerritorialClaims.Num(), 2);
	TestEqual(TEXT("zwei tatsaechliche Kontrollgebiete"), Document.ControlAreas.Num(), 2);
	TestTrue(TEXT("Testlayer sind ausdruecklich fiktiv"), Document.TerritorialClaims[0].bFictionalScenario
		&& Document.TerritorialClaims[1].bFictionalScenario && Document.ControlAreas[0].bFictionalScenario);

	FMilWorldMapSession Session;
	Session.Initialize(Document, 0);
	const TArray<const FMilTerritorialClaim*> Claims = Session.FindClaimsAt(FMilGeoCoordinate(49.6, 11.0));
	TestEqual(TEXT("dieselbe Stelle kann mehrere Ansprueche tragen"), Claims.Num(), 2);
	const FMilControlArea* NorthControl = Session.FindControlAt(FMilGeoCoordinate(50.0, 10.5));
	const FMilControlArea* SouthControl = Session.FindControlAt(FMilGeoCoordinate(49.0, 10.5));
	TestTrue(TEXT("Kontrolle ist unabhaengig von Verwaltungsbesitz"), NorthControl
		&& NorthControl->ControllerStateId == TEXT("Mittelbund") && SouthControl
		&& SouthControl->ControllerStateId == TEXT("Suedrepublik"));

	const FMilWorldMapRegion* Administrative = Document.FindRegion(TEXT("Mittelbund.Sued"));
	const FMilGeoCoordinate AdministrativeBefore = Administrative->Polygons[0].Outer.Points[0];
	const int32 RevisionCount = Session.BoundaryRevisions.Num();
	TestTrue(TEXT("Kontrollpunkt wird dynamisch verschoben"), Session.MoveControlPoint(TEXT("control:exercise:mittel"), 0, 0,
		FMilGeoCoordinate(49.7, 8.7), TEXT("Automationstest")));
	const FMilControlArea* Moved = Session.ControlAreas.FindByPredicate([](const FMilControlArea& Area)
	{
		return Area.Id == TEXT("control:exercise:mittel");
	});
	TestTrue(TEXT("Kontrollrevision und Historie werden fortgeschrieben"), Moved && Moved->Revision == 1
		&& Session.BoundaryRevisions.Num() == RevisionCount + 1
		&& Session.BoundaryRevisions.Last().Reason == TEXT("Automationstest"));
	TestTrue(TEXT("Verwaltungsgeometrie bleibt unveraendert"), Administrative
		&& Administrative->Polygons[0].Outer.Points[0].Latitude == AdministrativeBefore.Latitude
		&& Administrative->Polygons[0].Outer.Points[0].Longitude == AdministrativeBefore.Longitude);

	FString Json;
	FMilWorldMapSession Restored;
	TestTrue(TEXT("Layerzustand wird serialisiert"), Session.ToJsonString(Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Json, Document, Restored, &Error));
	TestEqual(TEXT("Kontrollrevision uebersteht Roundtrip"), Restored.BoundaryRevisions.Num(), Session.BoundaryRevisions.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapRouteTest, "MilSim.WorldMap.Core.TransportRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapRouteTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	TArray<FName> Route;
	double LengthKm = 0.0;
	TestTrue(TEXT("durchgehende Strassenroute"), Document.FindRoute(TEXT("HafenWest"), TEXT("FlugplatzOst"),
		EMilTransportMode::Road, Route, LengthKm));
	TestEqual(TEXT("gesperrte Abkuerzung wird gemieden"), Route.Num(), 9);
	TestTrue(FString::Printf(TEXT("Laenge 1228 km, ist %.0f"), LengthKm), FMath::IsNearlyEqual(LengthKm, 1228.0));
	TestTrue(TEXT("Bahnroute Weststadt-Oststadt"), Document.FindRoute(TEXT("Weststadt"), TEXT("Oststadt"),
		EMilTransportMode::Rail, Route, LengthKm));
	TestEqual(TEXT("Bahnroute ueber Knoten Mitte"), Route.Num(), 3);
	TestTrue(TEXT("Luftverbindung fehlt"), !Document.FindRoute(TEXT("HafenWest"), TEXT("FlugplatzOst"),
		EMilTransportMode::Air, Route, LengthKm));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapMultimodalNetworkTest, "MilSim.WorldMap.WK2.MultimodalNetwork",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapMultimodalNetworkTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilTransportLink* Shortcut = Document.TransportLinks.FindByPredicate([](const FMilTransportLink& Link)
	{
		return Link.Id == TEXT("R09");
	});
	if (!TestNotNull(TEXT("gerichtete Testabkuerzung vorhanden"), Shortcut)) return true;
	Shortcut->bBlocked = false;
	Shortcut->bBidirectional = false;
	Shortcut->SpeedKph = 80.0;

	FMilTransportLink& Water = Document.TransportLinks.AddDefaulted_GetRef();
	Water.Id = TEXT("W01");
	Water.FromNodeId = TEXT("HafenWest");
	Water.ToNodeId = TEXT("Weststadt");
	Water.Mode = EMilTransportMode::Water;
	Water.LengthKm = 20.0;
	Water.Capacity = 5000.0;
	Water.SpeedKph = 40.0;
	Water.CapacityClass = 4;
	Water.BottleneckNodeId = TEXT("HafenWest");
	Water.SourceId = TEXT("source:legacy-wk");
	Water.SourceFeatureId = TEXT("exercise-water-1");

	FMilWorldMapSession Session;
	Session.Initialize(Document, 0);
	FMilRouteRequest Request;
	Request.FromNodeId = TEXT("DepotSued");
	Request.ToNodeId = TEXT("Oststadt");
	Request.AllowedModes = {EMilTransportMode::Road};
	FMilRouteResult Direct;
	TestTrue(TEXT("intakte gerichtete Abkuerzung wird gewaehlt"),
		Document.FindRoute(Request, Session.InfrastructureStates, Direct));
	TestTrue(TEXT("direkte Route ist deterministisch R09"), Direct.LinkIds == TArray<FName>({TEXT("R09")}));

	TestTrue(TEXT("Schaden wird als dynamischer Sessionzustand gesetzt"), Session.SetInfrastructureCondition(
		Document, TEXT("R09"), true, EMilInfrastructureCondition::Restricted, 0.1, 24.0, TEXT("Testschaden")));
	FMilRouteResult Damaged;
	TestTrue(TEXT("Schaden fuehrt zur Umleitung"), Document.FindRoute(Request, Session.InfrastructureStates, Damaged));
	TestTrue(TEXT("Umleitung nutzt R06 und R07"), Damaged.LinkIds == TArray<FName>({TEXT("R06"), TEXT("R07")}));
	FMilRouteResult Repeated;
	TestTrue(TEXT("Wiederholung findet Route"), Document.FindRoute(Request, Session.InfrastructureStates, Repeated));
	TestTrue(TEXT("Umleitung ist deterministisch"), Repeated.LinkIds == Damaged.LinkIds
		&& FMath::IsNearlyEqual(Repeated.TravelHours, Damaged.TravelHours));

	TestTrue(TEXT("Sperre wird gesetzt"), Session.SetInfrastructureCondition(Document, TEXT("R09"), true,
		EMilInfrastructureCondition::Blocked, 0.0, 12.0, TEXT("Technische Sperre")));
	FMilRouteResult Blocked;
	TestTrue(TEXT("Sperre behaelt befahrbare Umleitung"), Document.FindRoute(Request, Session.InfrastructureStates, Blocked)
		&& Blocked.LinkIds == Damaged.LinkIds);
	Request.FromNodeId = TEXT("Oststadt");
	Request.ToNodeId = TEXT("DepotSued");
	FMilRouteResult Reverse;
	TestTrue(TEXT("gerichtete Kante ist rueckwaerts nicht befahrbar"),
		Document.FindRoute(Request, Session.InfrastructureStates, Reverse)
		&& Reverse.LinkIds == TArray<FName>({TEXT("R07"), TEXT("R06")}));

	Request.FromNodeId = TEXT("HafenWest");
	Request.ToNodeId = TEXT("Oststadt");
	Request.AllowedModes = {EMilTransportMode::Water, EMilTransportMode::Rail};
	Request.bAllowModeChanges = true;
	FMilRouteResult Multimodal;
	TestTrue(TEXT("Moduswechsel Wasser zu Bahn findet Route"),
		Document.FindRoute(Request, Session.InfrastructureStates, Multimodal));
	TestTrue(TEXT("Route enthaelt Wasser und Bahn"), Multimodal.Modes.Contains(EMilTransportMode::Water)
		&& Multimodal.Modes.Contains(EMilTransportMode::Rail));
	Request.FromNodeId = TEXT("Weststadt");
	Request.AllowedModes = {EMilTransportMode::Rail};
	Request.bAllowModeChanges = false;
	Request.RequiredGaugeMm = 1520;
	FMilRouteResult WrongGauge;
	TestFalse(TEXT("abweichende Spurweite sperrt Bahnroute"),
		Document.FindRoute(Request, Session.InfrastructureStates, WrongGauge));

	FString Json;
	FMilWorldMapSession Restored;
	TestTrue(TEXT("dynamische Infrastruktur wird gespeichert"), Session.ToJsonString(Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Json, Document, Restored, &Error));
	const FMilInfrastructureStatus* RestoredShortcut = Restored.FindInfrastructureStatus(TEXT("R09"), true);
	TestTrue(TEXT("Sperre und Wiederherstellungszeit ueberstehen Roundtrip"), RestoredShortcut
		&& RestoredShortcut->Condition == EMilInfrastructureCondition::Blocked
		&& FMath::IsNearlyEqual(RestoredShortcut->RestorationHours, 12.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapPilotTransportTest, "MilSim.WorldMap.WK2.PilotTransport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapPilotTransportTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	TestEqual(TEXT("482 strategische Verkehrsverbindungen"), Document.TransportLinks.Num(), 482);
	TestEqual(TEXT("199 Strassenkanten"), Document.TransportLinks.FilterByPredicate([](const FMilTransportLink& Link)
	{
		return Link.Mode == EMilTransportMode::Road;
	}).Num(), 199);
	TestEqual(TEXT("194 Bahnkanten"), Document.TransportLinks.FilterByPredicate([](const FMilTransportLink& Link)
	{
		return Link.Mode == EMilTransportMode::Rail;
	}).Num(), 194);
	TestEqual(TEXT("89 Wasserwegkanten"), Document.TransportLinks.FilterByPredicate([](const FMilTransportLink& Link)
	{
		return Link.Mode == EMilTransportMode::Water;
	}).Num(), 89);
	TestFalse(TEXT("jede Kante hat Kapazitaet, Geschwindigkeit, Herkunft und gueltige Engstelle"),
		Document.TransportLinks.ContainsByPredicate([&Document](const FMilTransportLink& Link)
		{
			return Link.Capacity <= 0.0 || Link.SpeedKph <= 0.0 || Link.CapacityClass < 1
				|| !Document.FindSource(Link.SourceId) || Link.SourceFeatureId.IsEmpty()
				|| (!Link.BottleneckNodeId.IsNone() && !Document.FindNode(Link.BottleneckNodeId));
		}));
	TArray<FString> Errors;
	TestTrue(FString::Printf(TEXT("Pilot-Verkehrsgraph validiert: %s"), *FString::Join(Errors, TEXT("; "))),
		Document.Validate(Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapProjectionTest, "MilSim.WorldMap.Core.Projection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapProjectionTest::RunTest(const FString& Parameters)
{
	MilSim::WorldMap::FViewTransform View;
	const FVector2D Size(1280.0, 720.0);
	const FMilGeoCoordinate Source(52.52, 13.405);
	const FVector2D Screen = View.GeoToScreen(Source, Size);
	const FMilGeoCoordinate Back = View.ScreenToGeo(Screen, Size);
	TestTrue(TEXT("Breitengrad vorwaerts/rueckwaerts"), FMath::IsNearlyEqual(Source.Latitude, Back.Latitude, 1.e-9));
	TestTrue(TEXT("Laengengrad vorwaerts/rueckwaerts"), FMath::IsNearlyEqual(Source.Longitude, Back.Longitude, 1.e-9));
	const FMilWorldMapDocument Document = FMilWorldMapDocument::MakeMilestoneSample();
	const TArray<FVector2D> Closed = View.ProjectClosedBoundary(Document.Regions[0].Boundary, Size);
	TestEqual(TEXT("Grenzlinie erhaelt genau einen Schlusspunkt"), Closed.Num(), Document.Regions[0].Boundary.Num() + 1);
	TestTrue(TEXT("Grenzlinie schliesst ohne TArray-Aliasing"), Closed.Num() > 1 && Closed[0].Equals(Closed.Last()));

	const FVector2D CenterBefore = View.CenterDegrees;
	View.PanPixels(FVector2D(72.0, 72.0));
	TestTrue(TEXT("Verschieben aendert Mittelpunkt"), !View.CenterDegrees.Equals(CenterBefore));
	View.ZoomBy(1000.0);
	TestEqual(TEXT("Zoom nach oben begrenzt"), View.Zoom, 16.0);
	View.ZoomBy(0.0001);
	TestEqual(TEXT("Zoom nach unten begrenzt"), View.Zoom, 0.25);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapValidationTest, "MilSim.WorldMap.Core.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapValidationTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document = FMilWorldMapDocument::MakeMilestoneSample();
	Document.Regions[1].Id = Document.Regions[0].Id;
	Document.Regions[2].Boundary.SetNum(2);
	Document.Regions[2].Polygons[0].Outer.Points.SetNum(2);
	Document.Regions[3].Boundary[0].Latitude = 120.0;
	Document.Regions[3].Polygons[0].Outer.Points[0].Latitude = 120.0;
	Document.Regions[4].ParentRegionId = Document.Regions[5].Id;
	Document.Regions[5].ParentRegionId = Document.Regions[4].Id;
	TArray<FString> Errors;
	TestFalse(TEXT("ungueltiger Datensatz abgelehnt"), Document.Validate(Errors));
	TestTrue(FString::Printf(TEXT("alle Fehler einschliesslich Hierarchie gemeldet (%d)"), Errors.Num()), Errors.Num() >= 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicMovementTest, "MilSim.WorldMap.Core.StrategicMovement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicMovementTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilWorldMapSession A;
	FMilWorldMapSession B;
	A.Initialize(Document, 12);
	B.Initialize(Document, 12);
	TArray<FString> Errors;
	TestTrue(TEXT("strategischer Ausgangszustand gueltig"), A.Validate(Document, Errors));
	TestTrue(TEXT("Marschauftrag findet Strassenroute"), A.IssueMove(Document, TEXT("Bn.001"), TEXT("FlugplatzOst"), EMilTransportMode::Road, &Error));
	TestTrue(TEXT("zweiter identischer Marschauftrag"), B.IssueMove(Document, TEXT("Bn.001"), TEXT("FlugplatzOst"), EMilTransportMode::Road, &Error));
	A.AdvanceHours(Document, 3.0);
	B.AdvanceHours(Document, 3.0);
	const FMilStrategicFormation* FormationA = A.FindFormation(TEXT("Bn.001"));
	const FMilStrategicFormation* FormationB = B.FindFormation(TEXT("Bn.001"));
	TestTrue(TEXT("Weltzeit wurde fortgeschrieben"), A.GetCurrentTime() == FDateTime(2022, 1, 1, 9, 0));
	TestTrue(TEXT("Verband hat Startpunkt verlassen"), FormationA && FormationA->Position.Longitude > Document.FindNode(TEXT("HafenWest"))->Position.Longitude);
	TestTrue(TEXT("Simulation ist deterministisch"), FormationA && FormationB
		&& FMath::IsNearlyEqual(FormationA->Position.Latitude, FormationB->Position.Latitude)
		&& FMath::IsNearlyEqual(FormationA->Position.Longitude, FormationB->Position.Longitude));
	A.AdvanceHours(Document, 48.0);
	FormationA = A.FindFormation(TEXT("Bn.001"));
	TestTrue(TEXT("Verband erreicht sein Ziel"), FormationA && FormationA->MovementState == EMilStrategicMovementState::Arrived
		&& FormationA->CurrentNodeId == TEXT("FlugplatzOst"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicContactTest, "MilSim.WorldMap.Core.StrategicContact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicContactTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilWorldMapSession Session;
	Session.Initialize(Document, 12);
	TestTrue(TEXT("Mittelbund-Verband erhaelt Marschauftrag"), Session.IssueMove(Document, TEXT("Bn.004"), TEXT("FlugplatzOst"), EMilTransportMode::Road, &Error));
	Session.AdvanceHours(Document, 48.0);
	const FMilStrategicFormation* Formation = Session.FindFormation(TEXT("Bn.004"));
	TestTrue(TEXT("Frontkontakt stoppt strategischen Marsch"), Formation && Formation->MovementState == EMilStrategicMovementState::Blocked);
	TestTrue(TEXT("Kontakt wird als Ereignis statt Gefecht gemeldet"), Session.Events.ContainsByPredicate([](const FMilStrategicEvent& Event)
	{
		return Event.FormationId == TEXT("Bn.004") && Event.EventType == TEXT("Contact");
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapSessionPersistenceTest, "MilSim.WorldMap.Core.SessionPersistence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapSessionPersistenceTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilWorldMapSession Source;
	Source.Initialize(Document, 12);
	Source.IssueMove(Document, TEXT("Bn.001"), TEXT("FlugplatzOst"), EMilTransportMode::Road, &Error);
	Source.AdvanceHours(Document, 2.75);
	FString Json;
	TestTrue(TEXT("Session wird als JSON serialisiert"), Source.ToJsonString(Json, &Error));
	TestTrue(TEXT("versioniertes, lesbares Format"), Json.Contains(TEXT("formatVersion")) && Json.Contains(TEXT("formations")));
	FMilWorldMapSession Loaded;
	TestTrue(FString::Printf(TEXT("Session wird geladen: %s"), *Error), FMilWorldMapSession::FromJsonString(Json, Document, Loaded, &Error));
	TestEqual(TEXT("Formatversion bleibt erhalten"), Loaded.FormatVersion, FMilWorldMapSession::LatestFormatVersion);
	TestEqual(TEXT("Weltzeit bleibt exakt erhalten"), Loaded.CurrentTime, Source.CurrentTime);
	TestEqual(TEXT("Verbaende bleiben erhalten"), Loaded.Formations.Num(), Source.Formations.Num());
	const FMilStrategicFormation* LoadedFormation = Loaded.FindFormation(TEXT("Bn.001"));
	const FMilStrategicFormation* SourceFormation = Source.FindFormation(TEXT("Bn.001"));
	TestTrue(TEXT("laufender Auftrag und Position bleiben erhalten"), LoadedFormation && SourceFormation
		&& LoadedFormation->MovementState == SourceFormation->MovementState
		&& LoadedFormation->Order.RouteNodeIds == SourceFormation->Order.RouteNodeIds
		&& FMath::IsNearlyEqual(LoadedFormation->Position.Latitude, SourceFormation->Position.Latitude)
		&& FMath::IsNearlyEqual(LoadedFormation->Position.Longitude, SourceFormation->Position.Longitude));

	const FString CurrentVersionField = FString::Printf(TEXT("\"formatVersion\":%d"),
		FMilWorldMapSession::LatestFormatVersion);
	FString InvalidJson = Json.Replace(*CurrentVersionField, TEXT("\"formatVersion\":99"));
	TestFalse(TEXT("unbekannte Formatversion wird abgelehnt"), FMilWorldMapSession::FromJsonString(InvalidJson, Document, Loaded, &Error));

	const FString SaveDirectory = FPaths::ProjectSavedDir() / TEXT("Automation");
	const FString SaveFile = SaveDirectory / TEXT("WorldMapSessionTest.json");
	IFileManager::Get().MakeDirectory(*SaveDirectory, true);
	TestTrue(TEXT("Session wird als Datei gespeichert"), Source.SaveJsonFile(SaveFile, &Error));
	FMilWorldMapSession FileLoaded;
	TestTrue(TEXT("Sessiondatei wird geladen und geprueft"), FMilWorldMapSession::LoadJsonFile(SaveFile, Document, FileLoaded, &Error));
	TestEqual(TEXT("Datei-Roundtrip behaelt Verbandzahl"), FileLoaded.Formations.Num(), Source.Formations.Num());
	IFileManager::Get().Delete(*SaveFile, false, true, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapForcePackageTest, "MilSim.WorldMap.WK3.ForcePackage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapForcePackageTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilStrategicForcePackage Package;
	TArray<FString> Errors;
	const double LoadStart = FPlatformTime::Seconds();
	const bool bLoaded = FMilStrategicForcePackage::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_TestForces.json"), Document, Package, Errors);
	const double LoadMilliseconds = (FPlatformTime::Seconds() - LoadStart) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK3-M1 Streitkraeftepaket laden und validieren: %.3f ms"), LoadMilliseconds));
	TestTrue(FString::Printf(TEXT("synthetisches Streitkraeftepaket wird geladen: %s"),
		*FString::Join(Errors, TEXT("; "))), bLoaded);
	if (!bLoaded) return true;
	TestTrue(FString::Printf(TEXT("Paketvalidierung bleibt interaktiv (%.3f ms)"), LoadMilliseconds),
		LoadMilliseconds < 1000.0);
	TestEqual(TEXT("zwei strategische Akteure"), Package.Actors.Num(), 2);
	TestEqual(TEXT("zwei Gliederungsdefinitionen"), Package.Structures.Num(), 2);
	TestEqual(TEXT("drei Formationsdefinitionen"), Package.Formations.Num(), 3);
	TestTrue(TEXT("stabile Aliasregel wird aufgeloest"),
		Package.ResolveAlias(TEXT("structure:exercise:legacy-battalion"))
			== TEXT("structure:exercise:mechanized-battalion"));

	FString Json;
	FMilStrategicForcePackage RoundTrip;
	TestTrue(TEXT("Streitkraeftepaket wird serialisiert"), Package.ToJsonString(Json, &Error));
	TestTrue(TEXT("Streitkraeftepaket besteht validierten JSON-Roundtrip"),
		FMilStrategicForcePackage::FromJsonString(Json, Document, RoundTrip, Errors));
	TestEqual(TEXT("Paket-ID bleibt erhalten"), RoundTrip.PackageId, Package.PackageId);

	FMilStrategicForcePackage Broken = Package;
	Broken.MapPackageId = TEXT("package:other-map");
	Broken.CompatibleMapRevisions.Reset();
	Broken.Actors[0].SourceId = NAME_None;
	Broken.Structures[0].Children.Add({TEXT("structure:missing"), 0, TEXT("Invalid")});
	Broken.Formations[0].ParentFormationId = Broken.Formations[0].Id;
	Errors.Reset();
	TestFalse(TEXT("inkonsistentes Paket wird abgelehnt"), Broken.Validate(Document, Errors));
	TestTrue(FString::Printf(TEXT("Validierung meldet alle Fehler gesammelt (%d): %s"), Errors.Num(),
		*FString::Join(Errors, TEXT("; "))), Errors.Num() >= 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapWK2SessionMigrationTest, "MilSim.WorldMap.WK3.SessionMigration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapWK2SessionMigrationTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FMilStrategicForcePackage Forces;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_TestForces.json"), Document, Forces, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}

	FMilWorldMapSession Legacy;
	Legacy.Initialize(Document, 12);
	TestTrue(TEXT("WK2-Spielstand besitzt laufenden Marschauftrag"),
		Legacy.IssueMove(Document, TEXT("Bn.001"), TEXT("FlugplatzOst"), EMilTransportMode::Road, &Error));
	Legacy.AdvanceHours(Document, 2.75);
	FMilStrategicEvent& Marker = Legacy.Events.AddDefaulted_GetRef();
	Marker.Time = Legacy.CurrentTime;
	Marker.FormationId = TEXT("Bn.001");
	Marker.EventType = TEXT("MigrationMarker");
	Marker.Message = TEXT("WK2-Migrationsmarker");
	Legacy.FormatVersion = 3;
	Legacy.ForcePackageId = NAME_None;
	Legacy.ForcePackageRevision.Reset();
	for (FMilStrategicFormation& Formation : Legacy.Formations) Formation.StructureDefinitionId = NAME_None;

	const FMilStrategicFormation* LegacyFormation = Legacy.FindFormation(TEXT("Bn.001"));
	FString LegacyJson;
	TestTrue(TEXT("WK2-Spielstand wird als Legacy-JSON erzeugt"), Legacy.ToJsonString(LegacyJson, &Error));
	FMilWorldMapSession Migrated;
	TestTrue(FString::Printf(TEXT("WK2-Spielstand wird mit Streitkraeftepaket migriert: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyJson, Document, Forces, Migrated, &Error));
	const FMilStrategicFormation* MigratedFormation = Migrated.FindFormation(TEXT("Bn.001"));
	TestEqual(TEXT("Migration hebt Session auf das aktuelle Format"), Migrated.FormatVersion,
		FMilWorldMapSession::LatestFormatVersion);
	TestTrue(TEXT("Migration bindet das ausgewaehlte Streitkraeftepaket"),
		Migrated.ForcePackageId == Forces.PackageId && Migrated.ForcePackageRevision == Forces.PackageRevision);
	TestTrue(TEXT("Migration vergibt explizite Gliederungsreferenzen"),
		Migrated.Formations.ContainsByPredicate([&Forces](const FMilStrategicFormation& Formation)
		{
			return Formation.StructureDefinitionId == Forces.Structures[0].Id;
		}) && !Migrated.Formations.ContainsByPredicate([](const FMilStrategicFormation& Formation)
		{
			return Formation.StructureDefinitionId.IsNone();
		}));
	TestTrue(TEXT("Zeit, Position und laufender Auftrag bleiben verlustfrei erhalten"),
		LegacyFormation && MigratedFormation && Migrated.CurrentTime == Legacy.CurrentTime
		&& MigratedFormation->MovementState == LegacyFormation->MovementState
		&& MigratedFormation->Order.RouteNodeIds == LegacyFormation->Order.RouteNodeIds
		&& MigratedFormation->Order.SegmentIndex == LegacyFormation->Order.SegmentIndex
		&& FMath::IsNearlyEqual(MigratedFormation->Order.SegmentProgressKm,
			LegacyFormation->Order.SegmentProgressKm)
		&& FMath::IsNearlyEqual(MigratedFormation->Position.Latitude, LegacyFormation->Position.Latitude)
		&& FMath::IsNearlyEqual(MigratedFormation->Position.Longitude, LegacyFormation->Position.Longitude));
	TestTrue(TEXT("Ereignisse bleiben verlustfrei erhalten"), Migrated.Events.Num() == Legacy.Events.Num()
		&& Migrated.Events.Last().EventType == TEXT("MigrationMarker")
		&& Migrated.Events.Last().Message == TEXT("WK2-Migrationsmarker"));

	FString MigratedJson;
	TestTrue(TEXT("migrierter Spielstand wird serialisiert"), Migrated.ToJsonString(MigratedJson, &Error));
	FMilStrategicForcePackage WrongRevision = Forces;
	WrongRevision.PackageRevision = TEXT("wrong-revision");
	FMilWorldMapSession Rejected;
	TestFalse(TEXT("Format-4-Spielstand mit falscher Paketrevision wird abgelehnt"),
		FMilWorldMapSession::FromJsonString(MigratedJson, Document, WrongRevision, Rejected, &Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicActorsTest, "MilSim.WorldMap.WK3.StrategicActors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicActorsTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("alle zehn Pilotstaaten sind strategische Akteure"),
		Forces.Actors.FilterByPredicate([](const FMilStrategicActorDefinition& Actor)
		{
			return Actor.Kind == EMilStrategicActorKind::State;
		}).Num(), 10);
	TSet<FName> ActorStateIds;
	for (const FMilStrategicActorDefinition& Actor : Forces.Actors)
	{
		if (Actor.Kind != EMilStrategicActorKind::State) continue;
		TestTrue(FString::Printf(TEXT("Akteur %s besitzt Staat, Hauptstadt, Fuehrung und Zielprofil"),
			*Actor.Id.ToString()), Actor.Kind == EMilStrategicActorKind::State && Map.FindState(Actor.StateId)
			&& Map.FindNode(Actor.CapitalNodeId) && !Actor.Leadership.IsEmpty()
			&& !Actor.StrategicGoalProfileIds.IsEmpty());
		ActorStateIds.Add(Actor.StateId);
	}
	TestEqual(TEXT("jeder Kartenstaat wird genau einmal abgebildet"), ActorStateIds.Num(), Map.States.Num());

	FMilWorldMapSession Session;
	Session.Initialize(Map, 0);
	Session.ForcePackageId = Forces.PackageId;
	Session.ForcePackageRevision = Forces.PackageRevision;
	Session.InitializeActorStates(Forces);
	TestEqual(TEXT("Session besitzt einen Zustand je Akteur"), Session.ActorStates.Num(), Forces.Actors.Num());
	TestTrue(TEXT("menschliche Steuerung ist eine gepruefte Zustandsaenderung"), Session.SetActorControlMode(
		Forces, TEXT("actor:state:de"), EMilStrategicControlMode::Human, TEXT("Automation"), &Error));
	const FMilStrategicActorState* Germany = Session.FindActorState(TEXT("actor:state:de"));
	TestTrue(TEXT("Steuerungsart und Aenderungsgrund werden persistiert"), Germany
		&& Germany->ControlMode == EMilStrategicControlMode::Human && Germany->ChangeReason == TEXT("Automation"));

	const TArray<FName> GermanNodesBefore = Session.GetControlledInfrastructureIds(
		Forces, TEXT("actor:state:de"), false);
	const TArray<FName> FrenchNodesBefore = Session.GetControlledInfrastructureIds(
		Forces, TEXT("actor:state:fr"), false);
	TestTrue(TEXT("Infrastrukturkontrolle wird aus Sessionzustaenden abgeleitet"), !GermanNodesBefore.IsEmpty()
		&& !FrenchNodesBefore.IsEmpty());
	FMilInfrastructureStatus* Reassigned = GermanNodesBefore.IsEmpty()
		? nullptr
		: Session.FindInfrastructureStatus(GermanNodesBefore[0], false);
	const FMilInfrastructureNode* StaticNode = Reassigned ? Map.FindNode(Reassigned->ObjectId) : nullptr;
	const FMilWorldMapRegion* StaticRegion = StaticNode ? Map.FindRegion(StaticNode->RegionId) : nullptr;
	if (Reassigned) Reassigned->ControllerStateId = TEXT("state:fr");
	TestTrue(TEXT("Kontrollwechsel verschiebt abgeleitete Infrastrukturmenge"),
		Session.GetControlledInfrastructureIds(Forces, TEXT("actor:state:de"), false).Num()
			== GermanNodesBefore.Num() - 1
		&& Session.GetControlledInfrastructureIds(Forces, TEXT("actor:state:fr"), false).Num()
			== FrenchNodesBefore.Num() + 1);
	TestTrue(TEXT("Kontrollwechsel veraendert kein anerkanntes Staatsgebiet"),
		StaticRegion && StaticRegion->StateId == TEXT("state:de"));

	TArray<FString> ValidationErrors;
	TestTrue(FString::Printf(TEXT("Akteurszustand ist gueltig: %s"),
		*FString::Join(ValidationErrors, TEXT("; "))), Session.Validate(Map, Forces, ValidationErrors));
	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("Akteurszustand wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(TEXT("Akteurszustand besteht den Session-Roundtrip"),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Loaded, &Error));
	TestTrue(TEXT("menschliche Steuerung bleibt im Roundtrip erhalten"),
		Loaded.FindActorState(TEXT("actor:state:de"))
		&& Loaded.FindActorState(TEXT("actor:state:de"))->ControlMode == EMilStrategicControlMode::Human);

	FMilStrategicForcePackage Restricted = Forces;
	Restricted.Actors[4].AllowedControlModes = {EMilStrategicControlMode::Observer};
	TestFalse(TEXT("nicht erlaubte Steuerungsart wird abgelehnt"), Loaded.SetActorControlMode(
		Restricted, TEXT("actor:state:de"), EMilStrategicControlMode::AI, TEXT("Unzulaessig"), &Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapForceStructuresTest, "MilSim.WorldMap.WK3.ForceStructures",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapForceStructuresTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("alle taktischen Organisationen wurden normalisiert"),
		Forces.Structures.FilterByPredicate([](const FMilForceStructureDefinition& Structure)
		{
			return Structure.SourceId == TEXT("source:project-organizations");
		}).Num(), 91);
	TSet<FName> TacticalTemplates;
	for (const FMilForceStructureDefinition& Structure : Forces.Structures)
	{
		TacticalTemplates.Add(Structure.TacticalTemplateId);
		TestTrue(FString::Printf(TEXT("Gliederung %s besitzt Gattung, Ebene und taktische Referenz"),
			*Structure.Id.ToString()), !Structure.Branch.IsNone() && !Structure.TacticalTemplateId.IsNone());
	}
	TestEqual(TEXT("jede Gliederung verweist auf genau eine taktische Vorlage"),
		TacticalTemplates.Num(), Forces.Structures.Num());
	const FMilForceStructureDefinition* Brigade = Forces.Structures.FindByPredicate(
		[](const FMilForceStructureDefinition& Structure)
		{
			return Structure.TacticalTemplateId == TEXT("DA_Org_PzGrenBrig");
		});
	const FMilForceStructureDefinition* Battalion = Forces.Structures.FindByPredicate(
		[](const FMilForceStructureDefinition& Structure)
		{
			return Structure.TacticalTemplateId == TEXT("DA_Org_PzGrenBtl");
		});
	TestTrue(TEXT("Brigade und Bataillon behalten ihre taktischen Template-Referenzen"), Brigade && Battalion
		&& Brigade->Echelon == EMilStrategicEchelon::Brigade
		&& Battalion->Echelon == EMilStrategicEchelon::Battalion
		&& Brigade->Children.ContainsByPredicate([Battalion](const FMilForceStructureChild& Child)
		{
			return Battalion && Child.StructureId == Battalion->Id && Child.Count == 2;
		}));

	FMilStrategicForcePackage Broken = Forces;
	FMilForceStructureDefinition* BrokenBrigade = Broken.Structures.FindByPredicate(
		[](const FMilForceStructureDefinition& Structure)
		{
			return Structure.TacticalTemplateId == TEXT("DA_Org_PzGrenBrig");
		});
	if (BrokenBrigade)
	{
		FMilForceStructureChild Cycle;
		Cycle.StructureId = BrokenBrigade->Id;
		Cycle.Count = 1;
		Cycle.Role = TEXT("Invalid");
		BrokenBrigade->Children.Add(Cycle);
	}
	Broken.Structures[1].TacticalTemplateId = Broken.Structures[0].TacticalTemplateId;
	Errors.Reset();
	TestFalse(TEXT("Zyklus und doppelte taktische Referenz werden abgelehnt"), Broken.Validate(Map, Errors));
	TestTrue(FString::Printf(TEXT("Strukturvalidator meldet Hierarchiefehler: %s"),
		*FString::Join(Errors, TEXT("; "))), Errors.ContainsByPredicate([](const FString& Message)
		{
			return Message.Contains(TEXT("Zyklische Gliederungsdefinition"));
		}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapForceHierarchyTest, "MilSim.WorldMap.WK3.ForceHierarchy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapForceHierarchyTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("zwei fiktive Hierarchien enthalten fuenfzig Bedienformationen"), Forces.Formations.Num(), 50);
	const TArray<const FMilStrategicFormationDefinition*> BlueRoots =
		Forces.GetRootFormations(TEXT("actor:exercise:blue"));
	const TArray<const FMilStrategicFormationDefinition*> RedRoots =
		Forces.GetRootFormations(TEXT("actor:exercise:red"));
	const TArray<FName> BlueTree = Forces.BuildFormationHierarchy(TEXT("actor:exercise:blue"));
	const TArray<FName> RedTree = Forces.BuildFormationHierarchy(TEXT("actor:exercise:red"));
	TestTrue(TEXT("jede Uebungsseite besitzt genau eine Division als Wurzel"),
		BlueRoots.Num() == 1 && RedRoots.Num() == 1
		&& BlueRoots[0]->Echelon == EMilStrategicEchelon::Division
		&& RedRoots[0]->Echelon == EMilStrategicEchelon::Division);
	TestTrue(TEXT("jede Hierarchie enthaelt Division, zwei Brigaden und zweiundzwanzig Bataillone"),
		BlueTree.Num() == 25 && RedTree.Num() == 25
		&& BlueTree[0] == TEXT("formation:exercise:blue:1-division")
		&& RedTree[0] == TEXT("formation:exercise:red:2-division"));
	TestTrue(TEXT("alte Formations-ID wird explizit aufgeloest"),
		Forces.ResolveAlias(TEXT("formation:exercise:blue:old-111-battalion"))
			== TEXT("formation:exercise:blue:111-battalion"));
	const FMilStrategicFormationDefinition* Revised =
		Forces.FindFormation(TEXT("formation:exercise:blue:111-battalion"));
	TestTrue(TEXT("Umbenennung und Standortwechsel besitzen Revisionsnachweis"),
		Revised && Revised->Revision == 2 && Revised->RevisionHistory.Num() == 1
		&& !Revised->RevisionHistory[0].Reason.IsEmpty());

	FMilWorldMapSession Session;
	Session.InitializeFormationsFromPackage(Map, Forces);
	TestEqual(TEXT("Karte materialisiert dieselben fuenfzig stabilen Formations-IDs"),
		Session.Formations.Num(), Forces.Formations.Num());
	TSet<FName> HierarchyIds;
	HierarchyIds.Append(BlueTree);
	HierarchyIds.Append(RedTree);
	TestTrue(TEXT("Karten- und Baumansicht verwenden exakt dieselben IDs"),
		Session.Formations.ContainsByPredicate([&HierarchyIds](const FMilStrategicFormation& Formation)
		{
			return HierarchyIds.Contains(Formation.Id) && Formation.FormationDefinitionId == Formation.Id;
		}) && !Session.Formations.ContainsByPredicate([&HierarchyIds](const FMilStrategicFormation& Formation)
		{
			return !HierarchyIds.Contains(Formation.Id);
		}));
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("materialisierte Hierarchie ist gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))), Session.Validate(Map, Forces, Errors));
	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("Hierarchiesession wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(TEXT("Hierarchiesession besteht den validierten Roundtrip"),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Loaded, &Error));
	TestTrue(TEXT("Formationsidentitaet bleibt im Roundtrip erhalten"),
		Loaded.FindFormation(TEXT("formation:exercise:blue:111-battalion"))
		&& Loaded.FindFormation(TEXT("formation:exercise:blue:111-battalion"))->FormationDefinitionId
			== TEXT("formation:exercise:blue:111-battalion"));

	FMilStrategicForcePackage Broken = Forces;
	FMilStrategicFormationDefinition* BrokenRoot =
		Broken.Formations.FindByPredicate([](const FMilStrategicFormationDefinition& Formation)
		{
			return Formation.Id == TEXT("formation:exercise:blue:1-division");
		});
	if (BrokenRoot) BrokenRoot->ParentFormationId = TEXT("formation:exercise:blue:11-brigade");
	Errors.Reset();
	TestFalse(TEXT("zyklische oder nicht reziproke Formationshierarchie wird abgelehnt"), Broken.Validate(Map, Errors));
	TestTrue(FString::Printf(TEXT("Hierarchiefehler wird vollstaendig gemeldet: %s"),
		*FString::Join(Errors, TEXT("; "))), Errors.ContainsByPredicate([](const FString& Message)
		{
			return Message.Contains(TEXT("Zyklische Formationshierarchie"));
		}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapFormationConditionTest, "MilSim.WorldMap.WK3.FormationCondition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapFormationConditionTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	Session.InitializeFormationsFromPackage(Map, Forces);
	const FName BattalionId(TEXT("formation:exercise:blue:111-battalion"));
	FMilStrategicFormation* Battalion = Session.FindFormation(BattalionId);
	TestTrue(TEXT("Ausgangszustand laesst unbekannte Werte explizit unbekannt"), Battalion
		&& !Battalion->Condition.Personnel.bKnown && !Battalion->Condition.bReadinessKnown);

	FMilStrategicFormationCondition Condition;
	Condition.Personnel.bKnown = true;
	Condition.Personnel.Authorized = 600;
	Condition.Personnel.Assigned = 550;
	Condition.Personnel.Deployable = 480;
	Condition.Personnel.Unavailable = 30;
	FMilStrategicEquipmentState& Equipment = Condition.Equipment.AddDefaulted_GetRef();
	Equipment.CategoryId = TEXT("equipment-category:ifv");
	Equipment.bKnown = true;
	Equipment.Authorized = 40;
	Equipment.Present = 36;
	Equipment.Operational = 30;
	Equipment.InMaintenance = 4;
	Condition.bReadinessKnown = true;
	Condition.Training = 0.72;
	Condition.Experience = 0.45;
	Condition.Morale = 0.81;
	Condition.Readiness = 0.68;
	Condition.Availability = EMilStrategicAvailability::Reserve;
	Condition.EarliestAvailability = Session.CurrentTime + FTimespan::FromHours(24.0);
	Condition.LogisticsCapacityClass = TEXT("logistics-capacity:medium");
	Condition.DataQuality = EMilStrategicDataQuality::Fictional;
	TestTrue(TEXT("konsistenter fiktiver Soll-/Istzustand wird uebernommen"),
		Session.UpdateFormationCondition(BattalionId, Condition, TEXT("Fiktiver WK3-M5-Testzustand"), &Error));
	Battalion = Session.FindFormation(BattalionId);
	TestTrue(TEXT("Personal, Ausruestung, Bereitschaft und Reserve sind revisioniert"), Battalion
		&& Battalion->Condition.Revision == 2 && Battalion->Condition.Personnel.Deployable == 480
		&& Battalion->Condition.Equipment[0].Operational == 30
		&& FMath::IsNearlyEqual(Battalion->Condition.Readiness, 0.68)
		&& Battalion->Condition.Availability == EMilStrategicAvailability::Reserve
		&& Battalion->Condition.DataQuality == EMilStrategicDataQuality::Fictional);

	FMilStrategicFormationCondition Invalid = Battalion->Condition;
	Invalid.Equipment[0].Present = 50;
	TestFalse(TEXT("Istwert ueber Soll wird abgelehnt"),
		Session.UpdateFormationCondition(BattalionId, Invalid, TEXT("Ungueltig"), &Error));
	TestEqual(TEXT("abgelehnte Aenderung erhoeht Revision nicht"),
		Session.FindFormation(BattalionId)->Condition.Revision, 2);

	const FName TemporaryParent(TEXT("formation:exercise:blue:12-brigade"));
	TestTrue(TEXT("zeitweilige Unterstellung unter andere Brigade wird angenommen"), Session.SetOperationalParent(
		Forces, BattalionId, TemporaryParent, TEXT("Fiktive Uebungsunterstellung"), &Error));
	const FMilStrategicFormationDefinition* StaticDefinition = Forces.FindFormation(BattalionId);
	TestTrue(TEXT("operative Unterstellung aendert organisatorischen Elternverband nicht"),
		StaticDefinition && StaticDefinition->ParentFormationId == TEXT("formation:exercise:blue:11-brigade")
		&& Session.FindFormation(BattalionId)->OperationalParentFormationId == TemporaryParent
		&& Session.SubordinationChanges.Num() == 1);
	TestFalse(TEXT("Unterstellung unter eigene niedrigere Ebene wird abgelehnt"), Session.SetOperationalParent(
		Forces, TemporaryParent, BattalionId, TEXT("Zyklus"), &Error));

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("Soll-/Istzustand und Unterstellung sind gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))), Session.Validate(Map, Forces, Errors));
	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("WK3-M5-Zustand wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(TEXT("WK3-M5-Zustand besteht validierten Roundtrip"),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Loaded, &Error));
	const FMilStrategicFormation* LoadedBattalion = Loaded.FindFormation(BattalionId);
	TestTrue(TEXT("Werte, Datenstatus und Unterstellung bleiben erhalten"), LoadedBattalion
		&& LoadedBattalion->Condition.Personnel.Authorized == 600
		&& LoadedBattalion->Condition.DataQuality == EMilStrategicDataQuality::Fictional
		&& LoadedBattalion->OperationalParentFormationId == TemporaryParent
		&& Loaded.SubordinationChanges.Num() == 1);

	FMilWorldMapSession Broken = Loaded;
	FMilStrategicFormation* BrokenBattalion = Broken.FindFormation(BattalionId);
	if (BrokenBattalion)
	{
		BrokenBattalion->Condition.Personnel.Assigned = 700;
		BrokenBattalion->OperationalParentFormationId = BattalionId;
	}
	Errors.Reset();
	TestFalse(TEXT("inkonsistenter Zustand und Unterstellungszyklus werden abgelehnt"),
		Broken.Validate(Map, Forces, Errors));
	TestTrue(FString::Printf(TEXT("Validator sammelt mehrere Zustandsfehler (%d): %s"), Errors.Num(),
		*FString::Join(Errors, TEXT("; "))), Errors.Num() >= 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapActorControllerTest, "MilSim.WorldMap.WK3.ActorController",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapActorControllerTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}

	const TArray<FMilStrategicFormationSearchResult> AliasResults = Forces.SearchFormations(
		TEXT("formation:exercise:blue:old-111-battalion"), TEXT("actor:exercise:blue"));
	TestTrue(TEXT("Suche loest alte ID auf dieselbe Karten- und Sessionidentitaet auf"),
		AliasResults.Num() == 1
		&& AliasResults[0].FormationId == TEXT("formation:exercise:blue:111-battalion"));
	const TArray<FMilStrategicFormationSearchResult> RedResults = Forces.SearchFormations(
		TEXT(""), TEXT("actor:exercise:red"));
	TestTrue(TEXT("Akteursfilter liefert nur Formationen der ausgewaehlten Seite"),
		!RedResults.IsEmpty() && !RedResults.ContainsByPredicate([](const FMilStrategicFormationSearchResult& Result)
		{
			return Result.ActorId != TEXT("actor:exercise:red");
		}));
	TestTrue(TEXT("taktische Ebenen besitzen eindeutige Kartenmodifikatoren"),
		MilStrategicSymbolModifier(EMilStrategicEchelon::Battalion) == TEXT("II")
		&& MilStrategicSymbolModifier(EMilStrategicEchelon::Brigade) == TEXT("X")
		&& MilStrategicSymbolModifier(EMilStrategicEchelon::Division) == TEXT("XX"));

	FMilWorldMapSession HumanSession;
	HumanSession.InitializeFormationsFromPackage(Map, Forces);
	TestTrue(TEXT("Blau kann menschlich gesteuert werden"), HumanSession.SetActorControlMode(
		Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, TEXT("Automation"), &Error));
	const FName BlueBattalionId(TEXT("formation:exercise:blue:111-battalion"));
	TestTrue(TEXT("menschliche Steuerung ist nur fuer die eigene aktive Formation erlaubt"),
		HumanSession.CanControlFormation(Forces, BlueBattalionId, EMilStrategicControlMode::Human)
		&& !HumanSession.CanControlFormation(Forces, BlueBattalionId, EMilStrategicControlMode::AI)
		&& !HumanSession.CanControlFormation(Forces, TEXT("formation:exercise:blue:122-battalion"),
			EMilStrategicControlMode::Human));
	bool bHumanOrderIssued = false;
	for (const FMilInfrastructureNode& Node : Map.InfrastructureNodes)
	{
		if (HumanSession.IssueControlledMove(Map, Forces, BlueBattalionId, Node.Id,
			EMilTransportMode::Road, EMilStrategicControlMode::Human))
		{
			bHumanOrderIssued = true;
			break;
		}
	}
	TestTrue(TEXT("berechtigter Mensch kann eine erreichbare Zielverlegung anordnen"), bHumanOrderIssued);
	TestFalse(TEXT("Beobachter darf keinen Auftrag ausloesen"), HumanSession.IssueControlledMove(
		Map, Forces, BlueBattalionId, Map.InfrastructureNodes[0].Id,
		EMilTransportMode::Road, EMilStrategicControlMode::Observer, &Error));

	TArray<FName> Goals;
	for (const FMilInfrastructureNode& Node : Map.InfrastructureNodes) Goals.Add(Node.Id);
	FMilWorldMapSession AI_A;
	FMilWorldMapSession AI_B;
	AI_A.InitializeFormationsFromPackage(Map, Forces);
	AI_B.InitializeFormationsFromPackage(Map, Forces);
	TestTrue(TEXT("Rot kann dem technischen KI-Controller zugewiesen werden"),
		AI_A.SetActorControlMode(Forces, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
			TEXT("Automation"), &Error)
		&& AI_B.SetActorControlMode(Forces, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
			TEXT("Automation"), &Error));
	const int32 IssuedA = AI_A.IssueTechnicalActorOrders(
		Map, Forces, TEXT("actor:exercise:red"), Goals, 4, 37);
	const int32 IssuedB = AI_B.IssueTechnicalActorOrders(
		Map, Forces, TEXT("actor:exercise:red"), Goals, 4, 37);
	TestTrue(TEXT("technischer Controller erzeugt begrenzte Zielverlegungen"), IssuedA > 0 && IssuedA <= 4);
	TestEqual(TEXT("gleicher Zustand und Seed erzeugen dieselbe Auftragszahl"), IssuedB, IssuedA);
	bool bDeterministic = AI_A.Formations.Num() == AI_B.Formations.Num();
	for (int32 Index = 0; bDeterministic && Index < AI_A.Formations.Num(); ++Index)
	{
		bDeterministic = AI_A.Formations[Index].Id == AI_B.Formations[Index].Id
			&& AI_A.Formations[Index].Order.DestinationNodeId == AI_B.Formations[Index].Order.DestinationNodeId
			&& AI_A.Formations[Index].Order.RouteNodeIds == AI_B.Formations[Index].Order.RouteNodeIds;
	}
	TestTrue(TEXT("technischer Controller bleibt deterministisch"), bDeterministic);
	TestTrue(TEXT("Reserve wird vom technischen Controller gehalten"),
		AI_A.FindFormation(TEXT("formation:exercise:red:222-battalion"))
		&& AI_A.FindFormation(TEXT("formation:exercise:red:222-battalion"))->MovementState
			== EMilStrategicMovementState::Idle);
	TestFalse(TEXT("Controller loest weder Diplomatie noch Gefecht aus"),
		AI_A.Events.ContainsByPredicate([](const FMilStrategicEvent& Event)
		{
			return Event.EventType == TEXT("Contact") || Event.EventType == TEXT("Diplomacy");
		}));
	TestTrue(TEXT("Controllerereignisse bleiben als technische Zielverlegung kenntlich"),
		AI_A.Events.FilterByPredicate([](const FMilStrategicEvent& Event)
		{
			return Event.EventType == TEXT("AIOrder");
		}).Num() == IssuedA);

	AI_A.SetActorControlMode(Forces, TEXT("actor:exercise:red"), EMilStrategicControlMode::Observer,
		TEXT("Automation"), &Error);
	TestEqual(TEXT("Observer-Controller bleibt inaktiv"), AI_A.IssueTechnicalActorOrders(
		Map, Forces, TEXT("actor:exercise:red"), Goals, 4, 37), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapRegionalForcesSliceTest, "MilSim.WorldMap.WK3.RegionalForcesSlice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapRegionalForcesSliceTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("regionaler Slice enthaelt zehn Staatsakteure"),
		Forces.Actors.FilterByPredicate([](const FMilStrategicActorDefinition& Actor)
		{
			return Actor.Kind == EMilStrategicActorKind::State;
		}).Num(), 10);
	TestEqual(TEXT("regionaler Slice enthaelt zwei ausdruecklich fiktive Uebungsakteure"),
		Forces.Actors.FilterByPredicate([](const FMilStrategicActorDefinition& Actor)
		{
			return Actor.Kind == EMilStrategicActorKind::ExerciseSide
				&& Actor.DataQuality == EMilStrategicDataQuality::Fictional;
		}).Num(), 2);
	TestEqual(TEXT("regionaler Slice enthaelt 50 bedienbare Formationen"), Forces.Formations.Num(), 50);

	const double SearchStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < 100; ++Iteration)
	{
		Forces.SearchFormations(TEXT("UebBtl"), TEXT("actor:exercise:blue"), NAME_None, 20);
	}
	const double AverageSearchMs = (FPlatformTime::Seconds() - SearchStart) * 10.0;
	AddInfo(FString::Printf(TEXT("WK3-M7 Formationssuche, Mittelwert: %.3f ms"), AverageSearchMs));
	TestTrue(FString::Printf(TEXT("Formationssuche bleibt unter 5 ms: %.3f ms"), AverageSearchMs),
		AverageSearchMs < 5.0);

	FMilWorldMapSession Session;
	Session.InitializeFormationsFromPackage(Map, Forces);
	TestTrue(TEXT("Spieler waehlt die fiktive blaue Seite"), Session.SetActorControlMode(
		Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, TEXT("M7 End-to-End"), &Error));
	const TArray<FMilStrategicFormationSearchResult> Found = Forces.SearchFormations(
		TEXT("formation:exercise:blue:old-111-battalion"), TEXT("actor:exercise:blue"));
	TestTrue(TEXT("Spieler findet Formation ueber stabile Aliasauflosung"),
		Found.Num() == 1 && Session.FindFormation(Found[0].FormationId));
	const FName FormationId = Found.IsEmpty() ? NAME_None : Found[0].FormationId;
	const FMilStrategicFormation* BeforeOrder = Session.FindFormation(FormationId);
	bool bMoved = false;
	for (const FMilInfrastructureNode& Node : Map.InfrastructureNodes)
	{
		if (BeforeOrder && Node.Id != BeforeOrder->CurrentNodeId && Session.IssueControlledMove(
			Map, Forces, FormationId, Node.Id, EMilTransportMode::Road, EMilStrategicControlMode::Human))
		{
			bMoved = true;
			break;
		}
	}
	TestTrue(TEXT("Spieler verlegt die gefundene Formation auf realem Verkehrsgraph"), bMoved);
	TestTrue(TEXT("Spieler unterstellt die Formation temporaer einer anderen Brigade"), Session.SetOperationalParent(
		Forces, FormationId, TEXT("formation:exercise:blue:12-brigade"), TEXT("M7 End-to-End"), &Error));

	FString Json;
	TestTrue(TEXT("regionaler Zustand wird gespeichert"), Session.ToJsonString(Json, &Error));
	TestTrue(TEXT("Session dupliziert keine statischen Akteurs- oder Strukturdefinitionen"),
		!Json.Contains(TEXT("\"actors\"")) && !Json.Contains(TEXT("\"structures\""))
		&& !Json.Contains(TEXT("\"formationDefinitions\"")));
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("regionaler Zustand wird streng gegen beide Pakete geladen"),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Loaded, &Error));
	const FMilStrategicFormation* LoadedFormation = Loaded.FindFormation(FormationId);
	TestTrue(TEXT("Auswahlidentitaet, Auftrag, Unterstellung und Steuerung ueberstehen den Roundtrip"),
		LoadedFormation && LoadedFormation->FormationDefinitionId == FormationId
		&& LoadedFormation->MovementState == EMilStrategicMovementState::Moving
		&& LoadedFormation->OperationalParentFormationId == TEXT("formation:exercise:blue:12-brigade")
		&& Loaded.FindActorState(TEXT("actor:exercise:blue"))
		&& Loaded.FindActorState(TEXT("actor:exercise:blue"))->ControlMode == EMilStrategicControlMode::Human);

	FMilStrategicForcePackage StressHierarchy;
	StressHierarchy.Formations.Reserve(2000);
	FMilStrategicFormationDefinition& Root = StressHierarchy.Formations.AddDefaulted_GetRef();
	Root.Id = TEXT("formation:stress:root");
	Root.ActorId = TEXT("actor:stress");
	for (int32 BrigadeIndex = 0; BrigadeIndex < 10; ++BrigadeIndex)
	{
		FMilStrategicFormationDefinition& Brigade = StressHierarchy.Formations.AddDefaulted_GetRef();
		Brigade.Id = FName(*FString::Printf(TEXT("formation:stress:brigade:%02d"), BrigadeIndex));
		Brigade.ActorId = Root.ActorId;
		Brigade.ParentFormationId = Root.Id;
		Root.ChildFormationIds.Add(Brigade.Id);
	}
	for (int32 BattalionIndex = 0; BattalionIndex < 1989; ++BattalionIndex)
	{
		const int32 ParentIndex = 1 + BattalionIndex % 10;
		FMilStrategicFormationDefinition& Battalion = StressHierarchy.Formations.AddDefaulted_GetRef();
		Battalion.Id = FName(*FString::Printf(TEXT("formation:stress:battalion:%04d"), BattalionIndex));
		Battalion.ActorId = Root.ActorId;
		Battalion.ParentFormationId = StressHierarchy.Formations[ParentIndex].Id;
		StressHierarchy.Formations[ParentIndex].ChildFormationIds.Add(Battalion.Id);
	}
	const double HierarchyStart = FPlatformTime::Seconds();
	TArray<FName> StressTree;
	for (int32 Iteration = 0; Iteration < 20; ++Iteration)
		StressTree = StressHierarchy.BuildFormationHierarchy(TEXT("actor:stress"));
	const double AverageHierarchyMs = (FPlatformTime::Seconds() - HierarchyStart) * 50.0;
	AddInfo(FString::Printf(TEXT("WK3-M7 Hierarchieaufbau, 2000 Formationen: %.3f ms"), AverageHierarchyMs));
	TestEqual(TEXT("Hierarchieaufbau erreicht alle 2000 Formationen"), StressTree.Num(), 2000);
	TestTrue(FString::Printf(TEXT("2000er Hierarchie bleibt unter 20 ms: %.3f ms"), AverageHierarchyMs),
		AverageHierarchyMs < 20.0);

	FMilWorldMapSession ScaleSession;
	const int32 IssuedOrders = ScaleSession.InitializeRegionalSlice(Map, 500, 500);
	TestEqual(TEXT("500 Lastformationen erhalten einen Pilotauftrag"), IssuedOrders, 500);
	const double TickStart = FPlatformTime::Seconds();
	for (int32 Step = 0; Step < 100; ++Step) ScaleSession.AdvanceHours(Map, 0.1);
	const double AverageTickMs = (FPlatformTime::Seconds() - TickStart) * 10.0;
	AddInfo(FString::Printf(TEXT("WK3-M7 strategischer Tick, 500 Formationen: %.3f ms"), AverageTickMs));
	TestTrue(FString::Printf(TEXT("500er Tick bleibt unter 2 ms: %.3f ms"), AverageTickMs), AverageTickMs < 2.0);
	const double PersistenceStart = FPlatformTime::Seconds();
	FString ScaleJson;
	FMilWorldMapSession ScaleLoaded;
	const bool bScaleRoundTrip = ScaleSession.ToJsonString(ScaleJson, &Error)
		&& FMilWorldMapSession::FromJsonString(ScaleJson, Map, ScaleLoaded, &Error);
	const double PersistenceMs = (FPlatformTime::Seconds() - PersistenceStart) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK3-M7 500er Session-Roundtrip: %.3f ms, %.2f MB JSON"),
		PersistenceMs, ScaleJson.Len() / (1024.0 * 1024.0)));
	TestTrue(TEXT("500er Session besteht den Roundtrip"), bScaleRoundTrip && ScaleLoaded.Formations.Num() == 500);
	TestTrue(FString::Printf(TEXT("500er Session-Roundtrip bleibt unter 1 s: %.3f ms"), PersistenceMs),
		PersistenceMs < 1000.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapPoliticsPackageTest, "MilSim.WorldMap.WK4.PoliticsPackage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapPoliticsPackageTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"),
			Forces, Politics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("zwoelf Akteure ergeben 66 kanonische Beziehungspaare"), Politics.RelationSeeds.Num(), 66);
	TestEqual(TEXT("sieben politische Vertragsvorlagen"), Politics.AgreementTemplates.Num(), 7);
	TestEqual(TEXT("ein fiktives politisches Zielprofil"), Politics.GoalProfiles.Num(), 1);
	const FName BlueRedId = FMilStrategicPoliticsPackage::MakeRelationId(
		TEXT("actor:exercise:red"), TEXT("actor:exercise:blue"));
	const FMilDiplomaticRelationSeed* BlueRed = Politics.FindRelation(BlueRedId);
	TestTrue(TEXT("Beziehungs-ID ist richtungsunabhaengig und Ausgangslage sichtbar fiktiv"), BlueRed
		&& BlueRed->ActorAId == TEXT("actor:exercise:blue")
		&& BlueRed->ActorBId == TEXT("actor:exercise:red")
		&& BlueRed->FormalState == EMilDiplomaticFormalState::Peace
		&& BlueRed->Attitude == EMilDiplomaticAttitude::Neutral
		&& !BlueRed->bMetricsKnown && BlueRed->DataQuality == EMilStrategicDataQuality::Fictional);

	FString PoliticsJson;
	FMilStrategicPoliticsPackage RoundTrip;
	TestTrue(TEXT("Politikpaket wird serialisiert"), Politics.ToJsonString(PoliticsJson, &Error));
	TestTrue(TEXT("Politikpaket besteht validierten Roundtrip"),
		FMilStrategicPoliticsPackage::FromJsonString(PoliticsJson, Forces, RoundTrip, Errors));
	TestEqual(TEXT("Paketbindung bleibt erhalten"), RoundTrip.ForcePackageId, Forces.PackageId);

	FMilStrategicPoliticsPackage Broken = Politics;
	Broken.ForcePackageId = TEXT("force-package:wrong");
	Broken.RelationSeeds[0].ActorBId = Broken.RelationSeeds[0].ActorAId;
	Broken.AgreementTemplates[0].SourceId = NAME_None;
	const EMilPoliticalGoalType DuplicateGoal = Broken.GoalProfiles[0].AllowedGoals[0];
	Broken.GoalProfiles[0].AllowedGoals.Add(DuplicateGoal);
	Errors.Reset();
	TestFalse(TEXT("inkonsistentes Politikpaket wird abgelehnt"), Broken.Validate(Forces, Errors));
	TestTrue(FString::Printf(TEXT("Politikvalidator sammelt mehrere Fehler (%d): %s"), Errors.Num(),
		*FString::Join(Errors, TEXT("; "))), Errors.Num() >= 4);

	FMilWorldMapSession Legacy;
	Legacy.InitializeFormationsFromPackage(Map, Forces);
	Legacy.FormatVersion = 7;
	Legacy.PoliticsPackageId = NAME_None;
	Legacy.PoliticsPackageRevision.Reset();
	Legacy.DiplomaticRelations.Reset();
	FString LegacyJson;
	TestTrue(TEXT("WK3-Sessionformat 7 wird erzeugt"), Legacy.ToJsonString(LegacyJson, &Error));
	FMilWorldMapSession Migrated;
	TestTrue(FString::Printf(TEXT("WK3-Session wird mit neutraler fiktiver Politik migriert: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyJson, Map, Forces, Politics, Migrated, &Error));
	TestEqual(TEXT("Migration hebt Session auf aktuelles Format"), Migrated.FormatVersion,
		FMilWorldMapSession::LatestFormatVersion);
	TestTrue(TEXT("Migration bindet Politikpaket und materialisiert jede Beziehung"),
		Migrated.PoliticsPackageId == Politics.PackageId
		&& Migrated.PoliticsPackageRevision == Politics.PackageRevision
		&& Migrated.DiplomaticRelations.Num() == Politics.RelationSeeds.Num());
	const FMilDiplomaticRelationState* MigratedBlueRed = Migrated.FindDiplomaticRelation(
		TEXT("actor:exercise:blue"), TEXT("actor:exercise:red"));
	TestTrue(TEXT("Migration erfindet keine bekannten politischen Kennzahlen"), MigratedBlueRed
		&& !MigratedBlueRed->bMetricsKnown
		&& MigratedBlueRed->DataQuality == EMilStrategicDataQuality::Fictional
		&& MigratedBlueRed->ChangeReason == TEXT("Aus Politikpaket initialisiert"));
	FString MigratedJson;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("migrierter politischer Zustand wird serialisiert"), Migrated.ToJsonString(MigratedJson, &Error));
	TestTrue(TEXT("aktuelles Sessionformat besteht strengen Politik-Roundtrip"),
		FMilWorldMapSession::FromJsonString(MigratedJson, Map, Forces, Politics, Loaded, &Error));
	TestEqual(TEXT("Beziehungsanzahl bleibt erhalten"), Loaded.DiplomaticRelations.Num(), 66);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapWorkspaceLayoutTest, "MilSim.WorldMap.WK4.WorkspaceLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapWorkspaceLayoutTest::RunTest(const FString& Parameters)
{
	const TArray<FName> LeftPanels = FMilWorldMapWorkspaceLayout::LeftPanelOrder();
	const TArray<FName> RightOverlays = FMilWorldMapWorkspaceLayout::RightOverlayOrder();
	TestTrue(TEXT("Politik, Militaer, Operationen und Logistik stehen im linken vertikalen Arbeitsdock"),
		LeftPanels.Num() == 4 && LeftPanels[0] == TEXT("Politics")
		&& LeftPanels[1] == TEXT("Military") && LeftPanels[2] == TEXT("Operations")
		&& LeftPanels[3] == TEXT("Logistics"));
	TestTrue(TEXT("linker Arbeitsdock ist breiter als die rechte reine Overlayleiste"),
		FMilWorldMapWorkspaceLayout::LeftWorkspaceWidth == 360.f
		&& FMilWorldMapWorkspaceLayout::RightOverlayWidth == 220.f
		&& FMilWorldMapWorkspaceLayout::LeftWorkspaceWidth
			> FMilWorldMapWorkspaceLayout::RightOverlayWidth);
	TestEqual(TEXT("rechte senkrechte Leiste besitzt alle siebenundzwanzig Kartenoverlays"), RightOverlays.Num(), 27);
	TestTrue(TEXT("politische und militaerische Overlays liegen ausschliesslich in der rechten Reihenfolge"),
		RightOverlays.Contains(TEXT("Relations")) && RightOverlays.Contains(TEXT("Alliances"))
		&& RightOverlays.Contains(TEXT("Access")) && RightOverlays.Contains(TEXT("Tension"))
		&& RightOverlays.Contains(TEXT("Forces")) && RightOverlays.Contains(TEXT("Fronts")));
	TestTrue(TEXT("alle drei Operationsoverlays liegen ausschliesslich in der rechten Reihenfolge"),
		RightOverlays.Contains(TEXT("OperationOrders")) && RightOverlays.Contains(TEXT("Engagements"))
		&& RightOverlays.Contains(TEXT("Reconnaissance")));
	TestTrue(TEXT("alle fuenf Logistikoverlays liegen ausschliesslich in der rechten Reihenfolge"),
		RightOverlays.Contains(TEXT("Supply")) && RightOverlays.Contains(TEXT("LogisticsRoutes"))
		&& RightOverlays.Contains(TEXT("Capacity")) && RightOverlays.Contains(TEXT("LogisticsSites"))
		&& RightOverlays.Contains(TEXT("LogisticsDisruptions")));
	TestTrue(TEXT("alle fuenf Einheitenwerteoverlays liegen ausschliesslich in der rechten Reihenfolge"),
		RightOverlays.Contains(TEXT("Readiness")) && RightOverlays.Contains(TEXT("Personnel"))
		&& RightOverlays.Contains(TEXT("Equipment")) && RightOverlays.Contains(TEXT("Mobility"))
		&& RightOverlays.Contains(TEXT("CapabilityGap")));
	TestFalse(TEXT("Overlaysteuerung ist laut Layoutvertrag reiner Darstellungszustand"),
		FMilWorldMapWorkspaceLayout::bOverlaysModifySimulation);
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	Session.InitializeFormationsFromPackage(Map, Forces);
	TestEqual(TEXT("Formationswahl synchronisiert politischen und militaerischen Akteur"),
		FMilWorldMapWorkspaceLayout::ResolveActorForSelection(Map, Forces, Session, NAME_None, NAME_None,
			TEXT("formation:exercise:red:211-battalion"), TEXT("actor:exercise:blue")),
		FName(TEXT("actor:exercise:red")));
	const FMilWorldMapRegion& Region = Map.Regions[0];
	const FMilStrategicActorDefinition* RegionActor = Forces.Actors.FindByPredicate([&Region](
		const FMilStrategicActorDefinition& Actor) { return Actor.StateId == Region.StateId; });
	TestTrue(TEXT("Regionswahl synchronisiert denselben Akteur in beiden linken Bereichen"), RegionActor
		&& FMilWorldMapWorkspaceLayout::ResolveActorForSelection(Map, Forces, Session, Region.Id, NAME_None,
			NAME_None, TEXT("actor:exercise:blue")) == RegionActor->Id);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapDiplomaticRelationsTest,
	"MilSim.WorldMap.WK4.RelationshipsAndTension",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapDiplomaticRelationsTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"),
			Forces, Politics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}

	FMilWorldMapSession Session;
	Session.InitializeFormationsFromPackage(Map, Forces);
	Session.InitializePoliticsFromPackage(Politics);
	const int32 RegionCount = Map.Regions.Num();
	const int32 FirstPolygonPoints = Map.Regions.IsEmpty() || Map.Regions[0].PolygonCount() == 0
		? 0 : Map.Regions[0].OuterRing(0)->Num();
	TestTrue(TEXT("Blau kann als Spieler gesteuert werden"), Session.SetActorControlMode(Forces,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, TEXT("WK4-M3 Test"), &Error));
	TestTrue(TEXT("Rot kann als KI gesteuert werden"), Session.SetActorControlMode(Forces,
		TEXT("actor:exercise:red"), EMilStrategicControlMode::AI, TEXT("WK4-M3 Test"), &Error));

	TestTrue(FString::Printf(TEXT("Frieden darf geprueft zu Konflikt werden: %s"), *Error),
		Session.UpdateDiplomaticRelation(Forces, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, TEXT("actor:exercise:red"),
			EMilDiplomaticFormalState::Conflict, EMilDiplomaticAttitude::Wary,
			true, 0.2, 0.8, 0.7, TEXT("Fiktive Uebungsspannung"), &Error));
	const FMilDiplomaticRelationState* Relation = Session.FindDiplomaticRelation(
		TEXT("actor:exercise:red"), TEXT("actor:exercise:blue"));
	TestTrue(TEXT("kanonische Matrix enthaelt die revisionierte Konfliktlage"), Relation
		&& Relation->FormalState == EMilDiplomaticFormalState::Conflict
		&& Relation->Attitude == EMilDiplomaticAttitude::Wary
		&& Relation->bMetricsKnown && Relation->Trust == 0.2 && Relation->Tension == 0.8
		&& Relation->Threat == 0.7 && Relation->Revision == 2);
	TestTrue(TEXT("unveraenderliche Historie enthaelt Ursache und alte/neue Lage"),
		Session.DiplomaticRelationChanges.Num() == 1
		&& Session.DiplomaticRelationChanges[0].PreviousFormalState == EMilDiplomaticFormalState::Peace
		&& Session.DiplomaticRelationChanges[0].NewFormalState == EMilDiplomaticFormalState::Conflict
		&& Session.DiplomaticRelationChanges[0].Reason == TEXT("Fiktive Uebungsspannung"));

	const int32 RevisionBeforeDenial = Relation ? Relation->Revision : 0;
	TestFalse(TEXT("Observer darf keine Beziehung aendern"), Session.UpdateDiplomaticRelation(Forces,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Observer, TEXT("actor:exercise:red"),
		EMilDiplomaticFormalState::Peace, EMilDiplomaticAttitude::Neutral,
		false, 0.0, 0.0, 0.0, TEXT("Nicht autorisiert"), &Error));
	TestFalse(TEXT("WK4-M3 greift Krieg und Waffenstillstand nicht vor"), Session.UpdateDiplomaticRelation(Forces,
		TEXT("actor:exercise:red"), EMilStrategicControlMode::AI, TEXT("actor:exercise:blue"),
		EMilDiplomaticFormalState::War, EMilDiplomaticAttitude::Hostile,
		true, 0.0, 1.0, 1.0, TEXT("Noch nicht in M3"), &Error));
	TestFalse(TEXT("Kennzahlen ausserhalb 0 bis 1 werden abgelehnt"), Session.UpdateDiplomaticRelation(Forces,
		TEXT("actor:exercise:red"), EMilStrategicControlMode::AI, TEXT("actor:exercise:blue"),
		EMilDiplomaticFormalState::Conflict, EMilDiplomaticAttitude::Hostile,
		true, 0.0, 1.1, 1.0, TEXT("Ungueltige Spannung"), &Error));
	Relation = Session.FindDiplomaticRelation(TEXT("actor:exercise:blue"), TEXT("actor:exercise:red"));
	TestTrue(TEXT("abgelehnte Anforderungen veraendern weder Revision noch Historie"), Relation
		&& Relation->Revision == RevisionBeforeDenial && Session.DiplomaticRelationChanges.Num() == 1);

	if (Relation)
	{
		const FLinearColor RelationColor = MilDiplomaticRelationColor(*Relation, false);
		const FLinearColor TensionColor = MilDiplomaticRelationColor(*Relation, true);
		TestTrue(TEXT("Beziehungsoverlay verwendet die formale Konfliktlage derselben Matrixrevision"),
			RelationColor.R > RelationColor.G && RelationColor.G > RelationColor.B);
		TestTrue(TEXT("Spannungsoverlay bildet den bekannten hohen Spannungswert derselben Matrixrevision ab"),
			TensionColor.R > TensionColor.B && TensionColor.A > 0.9f);
	}
	TestTrue(TEXT("politische Revisionen veraendern keine Verwaltungsgeometrie"),
		Map.Regions.Num() == RegionCount && !Map.Regions.IsEmpty()
		&& Map.Regions[0].OuterRing(0)->Num() == FirstPolygonPoints);

	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("revisionierte Beziehung wird gespeichert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("Beziehungsmatrix und Historie bestehen den strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Loaded, &Error));
	TestTrue(TEXT("Roundtrip erhaelt Revision und Historie"),
		Loaded.DiplomaticRelationChanges.Num() == 1
		&& Loaded.FindDiplomaticRelation(TEXT("actor:exercise:blue"), TEXT("actor:exercise:red"))
		&& Loaded.FindDiplomaticRelation(TEXT("actor:exercise:blue"), TEXT("actor:exercise:red"))->Revision == 2);

	FMilWorldMapSession Broken = Session;
	Broken.DiplomaticRelationChanges[0].Revision = 4;
	Errors.Reset();
	TestFalse(TEXT("gebrochene politische Revisionskette wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Errors));
	TestTrue(TEXT("Validator benennt die inkonsistente Revisionskette"), Errors.ContainsByPredicate(
		[](const FString& Entry) { return Entry.Contains(TEXT("Revisionskette")); }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapDiplomaticAgreementsTest,
	"MilSim.WorldMap.WK4.AgreementsAndAccess",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapDiplomaticAgreementsTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	Session.InitializeFormationsFromPackage(Map, Forces);
	Session.InitializePoliticsFromPackage(Politics);
	Session.SetActorControlMode(Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("WK4-M4 Test"), &Error);
	const TArray<FName> GermanNodes = Session.GetControlledInfrastructureIds(
		Forces, TEXT("actor:state:de"), false);
	if (GermanNodes.IsEmpty() || Map.TransportLinks.IsEmpty())
	{
		AddError(TEXT("M4-Test benoetigt deutschen Infrastrukturknoten und Verkehrsverbindung"));
		return true;
	}
	FMilStrategicAccessClause Access;
	Access.GrantingActorId = TEXT("actor:state:de");
	Access.BeneficiaryActorId = TEXT("actor:exercise:blue");
	Access.AllowedDomains.Add(EMilStrategicDomain::Land);
	Access.Purpose = TEXT("Fiktiver Testzugang");
	TestTrue(FString::Printf(TEXT("militaerischer Zugang wird revisioniert aktiviert: %s"), *Error),
		Session.ActivateDiplomaticAgreement(Map, Forces, Politics, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, TEXT("agreement:test:blue-de-access"),
			TEXT("agreement-template:military-access"),
			{TEXT("actor:exercise:blue"), TEXT("actor:state:de")}, {Access}, FDateTime(),
			TEXT("Beide Testakteure stimmen zu"), &Error));
	FName AuthorizingAgreement;
	TestTrue(TEXT("Zugang gilt fuer aktuell deutsch kontrollierten Knoten"),
		Session.CanActorAccessInfrastructure(Map, Forces, Politics, TEXT("actor:exercise:blue"),
			GermanNodes[0], false, EMilTransportMode::Road, &AuthorizingAgreement)
		&& AuthorizingAgreement == TEXT("agreement:test:blue-de-access"));
	const FMilInfrastructureStatus* GermanStatus = Session.FindInfrastructureStatus(GermanNodes[0], false);
	TestTrue(TEXT("Kontrollwechsel fuer Test wird gesetzt"), GermanStatus && Session.SetInfrastructureCondition(
		Map, GermanNodes[0], false, GermanStatus->Condition, GermanStatus->RemainingCapacityFactor,
		GermanStatus->RestorationHours, TEXT("WK4-M4 Kontrollwechsel"), TEXT("state:fr")));
	TestFalse(TEXT("Zugang folgt tatsaechlicher Kontrolle statt Verwaltungsgrenze"),
		Session.CanActorAccessInfrastructure(Map, Forces, Politics, TEXT("actor:exercise:blue"),
			GermanNodes[0], false, EMilTransportMode::Road));

	const FMilTransportLink& Link = Map.TransportLinks[0];
	TestTrue(TEXT("Verbindung erhaelt fiktive deutsche Kontrolle"), Session.SetInfrastructureCondition(
		Map, Link.Id, true, EMilInfrastructureCondition::Intact, 1.0, 0.0,
		TEXT("WK4-M4 Transitpruefung"), TEXT("state:de")));
	FMilStrategicAccessClause Transit = Access;
	Transit.AllowedTransportModes.Add(EMilTransportMode::Road);
	TestTrue(TEXT("Durchmarschvertrag wird aktiviert"), Session.ActivateDiplomaticAgreement(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("agreement:test:blue-de-transit"), TEXT("agreement-template:transit"),
		{TEXT("actor:exercise:blue"), TEXT("actor:state:de")}, {Transit}, FDateTime(),
		TEXT("Fiktiver Strassentransit"), &Error));
	TestTrue(TEXT("Strassentransit ist erlaubt"), Session.CanActorAccessInfrastructure(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), Link.Id, true, EMilTransportMode::Road));
	TestFalse(TEXT("nicht vereinbarter Bahntransit bleibt gesperrt"), Session.CanActorAccessInfrastructure(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), Link.Id, true, EMilTransportMode::Rail));
	TestFalse(TEXT("doppelter aktiver Vertrag wird abgelehnt"), Session.ActivateDiplomaticAgreement(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("agreement:test:duplicate"), TEXT("agreement-template:transit"),
		{TEXT("actor:exercise:blue"), TEXT("actor:state:de")}, {Transit}, FDateTime(),
		TEXT("Duplikat"), &Error));
	TestFalse(TEXT("Observer kann Vertrag nicht kuendigen"), Session.TerminateDiplomaticAgreement(
		Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Observer,
		TEXT("agreement:test:blue-de-transit"), TEXT("Nicht autorisiert"), &Error));
	TestTrue(TEXT("Human-Unterzeichner kann Vertrag revisioniert kuendigen"),
		Session.TerminateDiplomaticAgreement(Forces, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, TEXT("agreement:test:blue-de-transit"),
			TEXT("Fiktives Testende"), &Error));
	TestFalse(TEXT("beendeter Transit gewaehrt keinen Zugriff"), Session.CanActorAccessInfrastructure(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), Link.Id, true, EMilTransportMode::Road));
	TestTrue(TEXT("Vertragshistorie enthaelt Aktivierung und Kuendigung"),
		Session.DiplomaticAgreementChanges.Num() == 3
		&& Session.DiplomaticAgreementChanges.Last().Revision == 2
		&& !Session.DiplomaticAgreementChanges.Last().bActive);

	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("Vertraege werden serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("Vertraege und Zugang bestehen strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Loaded, &Error));
	FMilWorldMapSession Broken = Session;
	Broken.DiplomaticAgreements[0].AccessClauses[0].InfrastructureNodeIds.Add(TEXT("node:unknown"));
	Errors.Reset();
	TestFalse(TEXT("unbekannter Zugangsknoten wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapPoliticalGoalsProposalsTest,
	"MilSim.WorldMap.WK4.GoalsProposalsAndEvents",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapPoliticalGoalsProposalsTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	Session.InitializeFormationsFromPackage(Map, Forces);
	Session.InitializePoliticsFromPackage(Politics);
	Session.SetActorControlMode(Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("WK4-M5 Test"), &Error);
	Session.SetActorControlMode(Forces, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("WK4-M5 Test"), &Error);
	const FDateTime GoalDue = Session.CurrentTime + FTimespan::FromDays(20);
	TestTrue(TEXT("politisches Ziel wird erstellt"), Session.SetPoliticalGoal(Forces, Politics,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, TEXT("goal:test:blue-access"),
		EMilPoliticalGoalType::GainAccess, TEXT("actor:state:de"), 0.7, 0.1, GoalDue,
		TEXT("Fiktives Zugangsziel"), &Error));
	TestTrue(TEXT("politisches Ziel wird revisioniert"), Session.SetPoliticalGoal(Forces, Politics,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, TEXT("goal:test:blue-access"),
		EMilPoliticalGoalType::GainAccess, TEXT("actor:state:de"), 0.9, 0.4, GoalDue,
		TEXT("Prioritaet angehoben"), &Error));
	TestFalse(TEXT("Observer darf Ziel nicht veraendern"), Session.SetPoliticalGoal(Forces, Politics,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Observer, TEXT("goal:test:blue-access"),
		EMilPoliticalGoalType::GainAccess, TEXT("actor:state:de"), 1.0, 0.5, GoalDue,
		TEXT("Nicht autorisiert"), &Error));
	TestTrue(TEXT("Zielrevision und Akteursprioritaet stimmen ueberein"),
		Session.PoliticalGoals.Num() == 1 && Session.PoliticalGoals[0].Revision == 2
		&& Session.FindActorState(TEXT("actor:exercise:blue"))->PriorityGoalIds.Num() == 1);

	const FDateTime OfferDue = Session.CurrentTime + FTimespan::FromHours(24);
	TestTrue(TEXT("Nichtangriffsangebot wird offen erstellt"), Session.CreateDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("proposal:test:reject"), {TEXT("actor:exercise:red")},
		TEXT("agreement-template:non-aggression"), {}, OfferDue,
		TEXT("Fiktives Angebot"), &Error));
	TestFalse(TEXT("Nichtempfaenger darf Angebot nicht beantworten"), Session.RespondDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:state:de"), EMilStrategicControlMode::Observer,
		TEXT("proposal:test:reject"), true, TEXT("Nicht autorisiert"), &Error));
	TestTrue(TEXT("KI-Empfaenger kann Angebot ablehnen"), Session.RespondDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("proposal:test:reject"), false, TEXT("Fiktive Ablehnung"), &Error));
	TestTrue(TEXT("Ablehnung materialisiert keinen Vertrag"),
		Session.DiplomaticProposals[0].Status == EMilDiplomaticProposalStatus::Rejected
		&& Session.DiplomaticProposals[0].MaterializedAgreementId.IsNone()
		&& Session.DiplomaticAgreements.IsEmpty());

	TestTrue(TEXT("zweites Angebot wird erstellt"), Session.CreateDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("proposal:test:accept"), {TEXT("actor:exercise:red")},
		TEXT("agreement-template:non-aggression"), {}, OfferDue,
		TEXT("Fiktives zweites Angebot"), &Error));
	TestTrue(TEXT("Annahme materialisiert erst jetzt den Vertrag"), Session.RespondDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("proposal:test:accept"), true, TEXT("Fiktive Annahme"), &Error));
	TestTrue(TEXT("angenommenes Angebot referenziert aktiven Vertrag"),
		Session.DiplomaticProposals[1].Status == EMilDiplomaticProposalStatus::Accepted
		&& !Session.DiplomaticProposals[1].MaterializedAgreementId.IsNone()
		&& Session.DiplomaticAgreements.Num() == 1 && Session.DiplomaticAgreements[0].bActive);

	TestTrue(TEXT("kurzes Angebot wird erstellt"), Session.CreateDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("proposal:test:expire"), {TEXT("actor:exercise:red")},
		TEXT("agreement-template:neutrality"), {}, Session.CurrentTime + FTimespan::FromHours(1),
		TEXT("Fiktive kurze Frist"), &Error));
	Session.AdvanceHours(Map, 2.0);
	TestTrue(TEXT("offenes Angebot laeuft deterministisch ab"),
		Session.DiplomaticProposals[2].Status == EMilDiplomaticProposalStatus::Expired
		&& Session.DiplomaticProposals[2].Revision == 2);
	TestEqual(TEXT("jede Ziel-/Angebotsaktion erzeugt ein unveraenderliches Ereignis"),
		Session.PoliticalEvents.Num(), 8);
	TestTrue(TEXT("Ereignisse tragen stabile Referenzen, Revision und Ursache"),
		Session.PoliticalEvents[0].GoalId == TEXT("goal:test:blue-access")
		&& Session.PoliticalEvents.Last().ProposalId == TEXT("proposal:test:expire")
		&& Session.PoliticalEvents.Last().Revision == 2
		&& !Session.PoliticalEvents.Last().Reason.IsEmpty());

	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("Ziele, Angebote und Ereignisse werden serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("politischer M5-Zustand besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Loaded, &Error));
	TestTrue(TEXT("Roundtrip erhaelt alle M5-Objekte"), Loaded.PoliticalGoals.Num() == 1
		&& Loaded.DiplomaticProposals.Num() == 3 && Loaded.PoliticalEvents.Num() == 8);
	FMilWorldMapSession Broken = Session;
	Broken.DiplomaticProposals[0].ExpiresAt = Broken.DiplomaticProposals[0].CreatedAt;
	Broken.PoliticalEvents[0].Reason.Reset();
	Errors.Reset();
	TestFalse(TEXT("ungueltige Frist und ursachenloses Ereignis werden abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Errors));
	TestTrue(TEXT("Validator sammelt beide politischen Fehler"), Errors.Num() >= 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapWarPeaceFlowTest,
	"MilSim.WorldMap.WK4.WarCeasefireAndPeace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapWarPeaceFlowTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	Session.InitializeFormationsFromPackage(Map, Forces);
	Session.InitializePoliticsFromPackage(Politics);
	Session.SetActorControlMode(Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("WK4-M6 Test"), &Error);
	Session.SetActorControlMode(Forces, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("WK4-M6 Test"), &Error);
	TestTrue(TEXT("Frieden wird zunaechst zum Konflikt eskaliert"), Session.UpdateDiplomaticRelation(
		Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("actor:exercise:red"), EMilDiplomaticFormalState::Conflict,
		EMilDiplomaticAttitude::Hostile, true, 0.1, 0.95, 0.9,
		TEXT("Fiktive M6 Konfliktlage"), &Error));
	TestTrue(TEXT("Schutzvertrag wird fuer Konflikttest aktiviert"), Session.ActivateDiplomaticAgreement(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("agreement:test:m6-non-aggression"), TEXT("agreement-template:non-aggression"),
		{TEXT("actor:exercise:blue"), TEXT("actor:exercise:red")}, {}, FDateTime(),
		TEXT("Fiktiver M6 Schutzvertrag"), &Error));
	TestFalse(TEXT("aktiver Nichtangriffspakt verhindert Krieg"), Session.DeclareWar(
		Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("actor:exercise:red"), TEXT("Darf nicht durchgehen"), &Error));
	TestTrue(TEXT("Schutzvertrag wird explizit beendet"), Session.TerminateDiplomaticAgreement(
		Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("agreement:test:m6-non-aggression"), TEXT("Fiktive Vertragsbeendigung"), &Error));
	TestFalse(TEXT("generische M3-Aenderung darf Krieg nicht setzen"), Session.UpdateDiplomaticRelation(
		Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("actor:exercise:red"), EMilDiplomaticFormalState::War,
		EMilDiplomaticAttitude::Hostile, true, 0.0, 1.0, 1.0,
		TEXT("Falscher Befehlsweg"), &Error));

	const int32 FormationCount = Session.Formations.Num();
	const int32 FrontCount = Session.FrontLines.Num();
	const int32 StrategicEventCount = Session.Events.Num();
	TestTrue(FString::Printf(TEXT("explizite Kriegserklaerung wird angenommen: %s"), *Error),
		Session.DeclareWar(Forces, Politics, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, TEXT("actor:exercise:red"),
			TEXT("Fiktive formale Kriegserklaerung"), &Error));
	const FMilDiplomaticRelationState* Relation = Session.FindDiplomaticRelation(
		TEXT("actor:exercise:blue"), TEXT("actor:exercise:red"));
	TestTrue(TEXT("Beziehung steht revisioniert auf Krieg"), Relation
		&& Relation->FormalState == EMilDiplomaticFormalState::War && Relation->Revision == 3);
	TestTrue(TEXT("Kriegserklaerung erzeugt weder Gefecht, Formation noch Front"),
		Session.Formations.Num() == FormationCount && Session.FrontLines.Num() == FrontCount
		&& Session.Events.Num() == StrategicEventCount);

	const FDateTime OfferDue = Session.CurrentTime + FTimespan::FromHours(48);
	TestTrue(TEXT("Friedensangebot darf waehrend Krieg erstellt werden"), Session.CreateDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("proposal:test:m6-peace"), {TEXT("actor:exercise:red")},
		TEXT("agreement-template:peace"), {}, OfferDue, TEXT("Fiktives Friedensangebot"), &Error));
	TestFalse(TEXT("Frieden kann Krieg nicht ohne Waffenstillstand ueberspringen"),
		Session.RespondDiplomaticProposal(Map, Forces, Politics, TEXT("actor:exercise:red"),
			EMilStrategicControlMode::AI, TEXT("proposal:test:m6-peace"), true,
			TEXT("Zu fruehe Friedensannahme"), &Error));
	TestTrue(TEXT("Waffenstillstandsangebot wird erstellt"), Session.CreateDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("proposal:test:m6-ceasefire"), {TEXT("actor:exercise:red")},
		TEXT("agreement-template:ceasefire"), {}, OfferDue,
		TEXT("Fiktives Waffenstillstandsangebot"), &Error));
	TestTrue(TEXT("Annahme setzt Krieg auf Waffenstillstand"), Session.RespondDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("proposal:test:m6-ceasefire"), true, TEXT("Fiktiver Waffenstillstand"), &Error));
	Relation = Session.FindDiplomaticRelation(TEXT("actor:exercise:blue"), TEXT("actor:exercise:red"));
	TestTrue(TEXT("Waffenstillstand ist eigene formale Revision"), Relation
		&& Relation->FormalState == EMilDiplomaticFormalState::Ceasefire && Relation->Revision == 4);
	TestTrue(TEXT("Friedensangebot kann nun angenommen werden"), Session.RespondDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("proposal:test:m6-peace"), true, TEXT("Fiktiver Frieden"), &Error));
	Relation = Session.FindDiplomaticRelation(TEXT("actor:exercise:blue"), TEXT("actor:exercise:red"));
	TestTrue(TEXT("Friedensvertrag setzt Beziehung revisioniert auf Frieden"), Relation
		&& Relation->FormalState == EMilDiplomaticFormalState::Peace
		&& Relation->Attitude == EMilDiplomaticAttitude::Neutral && Relation->Revision == 5);
	const FMilDiplomaticAgreementState* CeasefireAgreement = Session.DiplomaticAgreements.FindByPredicate(
		[](const FMilDiplomaticAgreementState& Agreement)
		{
			return Agreement.TemplateId == TEXT("agreement-template:ceasefire");
		});
	TestTrue(TEXT("Frieden beendet den ersetzten Waffenstillstandsvertrag revisioniert"),
		CeasefireAgreement && !CeasefireAgreement->bActive && CeasefireAgreement->Revision == 2);
	TestTrue(TEXT("formale M6-Uebergaenge besitzen passende Ereignis-IDs"),
		Session.DiplomaticRelationChanges.Num() == 4
		&& !Session.DiplomaticRelationChanges[1].PoliticalEventId.IsNone()
		&& !Session.DiplomaticRelationChanges[2].PoliticalEventId.IsNone()
		&& !Session.DiplomaticRelationChanges[3].PoliticalEventId.IsNone());
	TestTrue(TEXT("gesamter Politikfluss bleibt ohne taktische Ausloesung"),
		Session.Formations.Num() == FormationCount && Session.FrontLines.Num() == FrontCount
		&& Session.Events.Num() == StrategicEventCount);

	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("Krieg-Frieden-Fluss wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M6-Fluss besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Loaded, &Error));
	FMilWorldMapSession Broken = Session;
	Broken.DiplomaticRelationChanges[1].PoliticalEventId = NAME_None;
	Errors.Reset();
	TestFalse(TEXT("formaler Uebergang ohne Ereignis wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapPoliticalAITest,
	"MilSim.WorldMap.WK4.DeterministicPoliticalAI",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapPoliticalAITest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Base;
	Base.InitializeFormationsFromPackage(Map, Forces);
	Base.InitializePoliticsFromPackage(Politics);
	Base.SetActorControlMode(Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("WK4-M7 Test"), &Error);
	Base.SetActorControlMode(Forces, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("WK4-M7 Test"), &Error);
	TestTrue(TEXT("KI erhaelt priorisiertes Friedensziel"), Base.SetPoliticalGoal(
		Forces, Politics, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("goal:test:red-peace"), EMilPoliticalGoalType::PreservePeace,
		TEXT("actor:exercise:blue"), 1.0, 0.0, Base.CurrentTime + FTimespan::FromDays(10),
		TEXT("Deterministisches Testziel"), &Error));
	TestTrue(TEXT("Spieler erstellt bewertbares Nichtangriffsangebot"), Base.CreateDiplomaticProposal(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("proposal:test:m7-non-aggression"), {TEXT("actor:exercise:red")},
		TEXT("agreement-template:non-aggression"), {}, Base.CurrentTime + FTimespan::FromHours(24),
		TEXT("Deterministisches Testangebot"), &Error));

	FMilPoliticalAIDecision DecisionA;
	FMilPoliticalAIDecision DecisionB;
	FMilWorldMapSession Identical = Base;
	TestTrue(TEXT("erste identische Planung gelingt"), Base.PlanPoliticalAIDecision(
		Forces, Politics, TEXT("actor:exercise:red"), 37, DecisionA, &Error));
	TestTrue(TEXT("zweite identische Planung gelingt"), Identical.PlanPoliticalAIDecision(
		Forces, Politics, TEXT("actor:exercise:red"), 37, DecisionB, &Error));
	TestTrue(TEXT("identischer Zustand, Zeitpunkt und Seed erzeugen identische Entscheidung"),
		DecisionA.Id == DecisionB.Id && DecisionA.Type == DecisionB.Type
		&& DecisionA.TargetActorId == DecisionB.TargetActorId && DecisionA.ProposalId == DecisionB.ProposalId
		&& DecisionA.Score == DecisionB.Score && DecisionA.Explanation == DecisionB.Explanation
		&& DecisionA.Factors.Num() == DecisionB.Factors.Num());
	TestTrue(TEXT("Friedensziel hebt Angebot nachvollziehbar ueber Annahmeschwelle"),
		DecisionA.Type == EMilPoliticalAIDecisionType::AcceptProposal && DecisionA.Score >= 0.55
		&& DecisionA.Factors.ContainsByPredicate([](const FMilPoliticalAIFactor& Factor)
		{
			return Factor.Id == TEXT("goal_priority") && !Factor.Explanation.IsEmpty();
		}));
	const int32 FormationCount = Base.Formations.Num();
	const int32 FrontCount = Base.FrontLines.Num();
	const int32 StrategicEventCount = Base.Events.Num();
	TestEqual(TEXT("faellige KI fuehrt genau eine begrenzte Entscheidung aus"),
		Base.RunPoliticalAI(Map, Forces, Politics, 37, 12), 1);
	TestTrue(TEXT("KI-Annahme materialisiert Vertrag ueber denselben Befehlsweg"),
		Base.DiplomaticProposals[0].Status == EMilDiplomaticProposalStatus::Accepted
		&& Base.DiplomaticAgreements.Num() == 1 && Base.PoliticalAIDecisions.Num() == 1
		&& Base.PoliticalAIDecisions[0].bExecuted);
	TestEqual(TEXT("gestaffelte KI plant nicht zweimal im selben Zeitpunkt"),
		Base.RunPoliticalAI(Map, Forces, Politics, 37, 12), 0);
	TestTrue(TEXT("politische KI erzeugt keine versteckte Kampfhandlung"),
		Base.Formations.Num() == FormationCount && Base.FrontLines.Num() == FrontCount
		&& Base.Events.Num() == StrategicEventCount);

	FMilWorldMapSession AccessSession;
	AccessSession.InitializeFormationsFromPackage(Map, Forces);
	AccessSession.InitializePoliticsFromPackage(Politics);
	AccessSession.SetActorControlMode(Forces, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("WK4-M7 Zielplanung"), &Error);
	TestTrue(TEXT("KI-Zugangsziel wird gesetzt"), AccessSession.SetPoliticalGoal(
		Forces, Politics, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		TEXT("goal:test:red-access"), EMilPoliticalGoalType::GainAccess,
		TEXT("actor:state:de"), 1.0, 0.0, AccessSession.CurrentTime + FTimespan::FromDays(10),
		TEXT("Deterministisches Zugangsziel"), &Error));
	TestEqual(TEXT("Zielplanung erzeugt genau eine Zugangsanfrage"),
		AccessSession.RunPoliticalAI(Map, Forces, Politics, 11, 12), 1);
	TestTrue(TEXT("Zugangsanfrage besitzt erklaerbare Faktoren und gepruefte Klausel"),
		AccessSession.DiplomaticProposals.Num() == 1
		&& AccessSession.DiplomaticProposals[0].AgreementTemplateId == TEXT("agreement-template:military-access")
		&& AccessSession.DiplomaticProposals[0].AccessClauses.Num() == 1
		&& AccessSession.PoliticalAIDecisions[0].Factors.Num() >= 2);

	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("KI-Entscheidung wird serialisiert"), Base.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("KI-Entscheidung besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Loaded, &Error));
	FMilWorldMapSession Broken = Base;
	Broken.PoliticalAIDecisions[0].Factors[0].Explanation.Reset();
	Errors.Reset();
	TestFalse(TEXT("nicht erklaerbare KI-Entscheidung wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapRegionalPoliticsSliceTest,
	"MilSim.WorldMap.WK4.RegionalPoliticsSlice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapRegionalPoliticsSliceTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FString Error;
	TArray<FString> Errors;
	const double LoadStart = FPlatformTime::Seconds();
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors);
	const double LoadMs = (FPlatformTime::Seconds() - LoadStart) * 1000.0;
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	AddInfo(FString::Printf(TEXT("WK4-M8 drei Pakete laden/validieren: %.3f ms"), LoadMs));
	TestTrue(FString::Printf(TEXT("Paketladen bleibt unter 1 s: %.3f ms"), LoadMs), LoadMs < 1000.0);

	FMilWorldMapSession Slice;
	TestTrue(FString::Printf(TEXT("regionaler Politik-Slice initialisiert: %s"), *Error),
		Slice.InitializeRegionalPoliticalSlice(Map, Forces, Politics, &Error));
	TestEqual(TEXT("Slice besitzt alle zwoelf Akteure"), Slice.ActorStates.Num(), 12);
	TestEqual(TEXT("Slice besitzt alle 66 bilateralen Beziehungen"), Slice.DiplomaticRelations.Num(), 66);
	TestEqual(TEXT("Slice besitzt 50 bedienbare Formationen"), Slice.Formations.Num(), 50);
	TestTrue(TEXT("Slice verbindet Beziehungen, Vertraege, Ziele, Angebote, Ereignisse und KI"),
		Slice.DiplomaticAgreements.Num() >= 2 && Slice.PoliticalGoals.Num() == 2
		&& Slice.DiplomaticProposals.Num() == 2 && !Slice.PoliticalEvents.IsEmpty()
		&& Slice.PoliticalAIDecisions.Num() == 1 && Slice.PoliticalAIDecisions[0].bExecuted);
	const FMilDiplomaticRelationState* WarRelation = Slice.FindDiplomaticRelation(
		TEXT("actor:exercise:blue"), TEXT("actor:state:pl"));
	TestTrue(TEXT("fiktive sichtbare Kriegslage bleibt rein politisch"), WarRelation
		&& WarRelation->FormalState == EMilDiplomaticFormalState::War
		&& Slice.DiplomaticProposals.ContainsByPredicate([](const FMilDiplomaticProposal& Proposal)
		{
			return Proposal.AgreementTemplateId == TEXT("agreement-template:ceasefire")
				&& Proposal.Status == EMilDiplomaticProposalStatus::Open;
		}));
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("vollstaendiger Slice ist streng gueltig: %s"), *FString::Join(Errors, TEXT("; "))),
		Slice.Validate(Map, Forces, Politics, Errors));

	volatile int32 MatrixChecksum = 0;
	const int32 MatrixIterations = 2000;
	const double MatrixStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < MatrixIterations; ++Iteration)
	{
		for (const FMilStrategicActorDefinition& Actor : Forces.Actors)
		{
			for (const FMilDiplomaticRelationState& Relation : Slice.DiplomaticRelations)
				if (Relation.ActorAId == Actor.Id || Relation.ActorBId == Actor.Id) ++MatrixChecksum;
		}
	}
	const double MatrixMs = (FPlatformTime::Seconds() - MatrixStart) * 1000.0 / MatrixIterations;
	AddInfo(FString::Printf(TEXT("WK4-M8 Beziehungsmatrix fuer 12 Akteure: %.4f ms"), MatrixMs));
	TestTrue(FString::Printf(TEXT("Beziehungsmatrix bleibt unter 1 ms: %.4f ms"), MatrixMs), MatrixMs < 1.0);

	volatile int32 OverlayChecksum = 0;
	const int32 OverlayIterations = 1000;
	const double OverlayStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < OverlayIterations; ++Iteration)
	{
		for (const FMilWorldMapRegion& Region : Map.Regions)
		{
			const FMilStrategicActorDefinition* Actor = Forces.Actors.FindByPredicate([&Region](
				const FMilStrategicActorDefinition& Candidate) { return Candidate.StateId == Region.StateId; });
			if (!Actor) continue;
			const FMilDiplomaticRelationState* Relation = Slice.FindDiplomaticRelation(
				TEXT("actor:exercise:blue"), Actor->Id);
			if (Relation) OverlayChecksum += FMath::RoundToInt(Relation->Tension * 100.0);
		}
	}
	const double OverlayMs = (FPlatformTime::Seconds() - OverlayStart) * 1000.0 / OverlayIterations;
	AddInfo(FString::Printf(TEXT("WK4-M8 politische Overlaydaten: %.4f ms"), OverlayMs));
	TestTrue(FString::Printf(TEXT("Overlaydaten bleiben unter 4 ms: %.4f ms"), OverlayMs), OverlayMs < 4.0);

	const TArray<FName> GermanNodes = Slice.GetControlledInfrastructureIds(Forces, TEXT("actor:state:de"), false);
	if (GermanNodes.IsEmpty())
	{
		AddError(TEXT("M8-Zugangsbudget benoetigt deutschen Knoten"));
		return true;
	}
	const int32 AccessIterations = 10000;
	const double AccessStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < AccessIterations; ++Iteration)
		Slice.CanActorAccessInfrastructure(Map, Forces, Politics, TEXT("actor:exercise:blue"),
			GermanNodes[0], false, EMilTransportMode::Road);
	const double AccessMs = (FPlatformTime::Seconds() - AccessStart) * 1000.0 / AccessIterations;
	AddInfo(FString::Printf(TEXT("WK4-M8 Zugangspruefung: %.5f ms"), AccessMs));
	TestTrue(FString::Printf(TEXT("Zugangspruefung bleibt unter 0,05 ms: %.5f ms"), AccessMs), AccessMs < 0.05);

	FMilWorldMapSession AIScale = Slice;
	for (FMilStrategicActorState& State : AIScale.ActorStates) State.ControlMode = EMilStrategicControlMode::AI;
	const int32 AIIterations = 200;
	const double AIStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < AIIterations; ++Iteration)
	{
		for (const FMilStrategicActorState& State : AIScale.ActorStates)
		{
			FMilPoliticalAIDecision Decision;
			AIScale.PlanPoliticalAIDecision(Forces, Politics, State.ActorId, 37, Decision, &Error);
		}
	}
	const double AICycleMs = (FPlatformTime::Seconds() - AIStart) * 1000.0 / AIIterations;
	AddInfo(FString::Printf(TEXT("WK4-M8 politische KI fuer 12 Akteure: %.4f ms"), AICycleMs));
	TestTrue(FString::Printf(TEXT("politische KI bleibt unter 2 ms im Mittel: %.4f ms"), AICycleMs),
		AICycleMs < 2.0);

	FMilWorldMapSession Stress = Slice;
	for (int32 Index = 0; Index < 1000; ++Index)
	{
		FMilDiplomaticAgreementState& Agreement = Stress.DiplomaticAgreements.AddDefaulted_GetRef();
		Agreement.Id = FName(*FString::Printf(TEXT("agreement:stress:%04d"), Index));
		Agreement.TemplateId = TEXT("agreement-template:non-aggression");
		Agreement.SignatoryActorIds = {TEXT("actor:exercise:blue"), TEXT("actor:exercise:red")};
		Agreement.StartsAt = Stress.CurrentTime;
		Agreement.EndsAt = Stress.CurrentTime;
		Agreement.bActive = false;
		Agreement.Revision = 2;
		Agreement.ChangedAt = Stress.CurrentTime;
		Agreement.ChangeReason = TEXT("M8 Lastfall beendet");
		for (int32 Revision = 1; Revision <= 2; ++Revision)
		{
			FMilDiplomaticAgreementChange& Change = Stress.DiplomaticAgreementChanges.AddDefaulted_GetRef();
			Change.AgreementId = Agreement.Id;
			Change.Revision = Revision;
			Change.RequestingActorId = TEXT("actor:exercise:blue");
			Change.bActive = Revision == 1;
			Change.ChangedAt = Stress.CurrentTime;
			Change.Reason = Revision == 1 ? TEXT("M8 Lastfall aktiviert") : TEXT("M8 Lastfall beendet");
		}
	}
	const double PersistenceStart = FPlatformTime::Seconds();
	FString Json;
	FMilWorldMapSession Loaded;
	const bool bRoundTrip = Stress.ToJsonString(Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Loaded, &Error);
	const double PersistenceMs = (FPlatformTime::Seconds() - PersistenceStart) * 1000.0;
	const double JsonMb = Json.Len() / (1024.0 * 1024.0);
	AddInfo(FString::Printf(TEXT("WK4-M8 1000 Vertraege Roundtrip: %.3f ms, %.2f MB JSON"),
		PersistenceMs, JsonMb));
	TestTrue(FString::Printf(TEXT("1000er Politikzustand besteht Roundtrip: %s"), *Error), bRoundTrip);
	TestTrue(FString::Printf(TEXT("1000er Roundtrip bleibt unter 1 s: %.3f ms"), PersistenceMs),
		PersistenceMs < 1000.0);
	TestTrue(FString::Printf(TEXT("politischer Sessionzustand bleibt unter 10 MB: %.2f MB"), JsonMb),
		JsonMb < 10.0);
	TestFalse(TEXT("Session dupliziert keine statischen Beziehungsausgangslagen"), Json.Contains(TEXT("relationSeeds")));
	TestFalse(TEXT("Session dupliziert keine Vertragsvorlagen"), Json.Contains(TEXT("agreementTemplates")));
	TestFalse(TEXT("Session dupliziert keine Zielprofile"), Json.Contains(TEXT("goalProfiles")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapLogisticsPackageTest,
	"MilSim.WorldMap.WK5.LogisticsPackage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapLogisticsPackageTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		|| !FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("acht strategische Ressourcen"), Logistics.ResourceDefinitions.Num(), 8);
	TestEqual(TEXT("drei fiktive Ebenenprofile"), Logistics.LogisticsProfiles.Num(), 3);
	TestEqual(TEXT("vier modale Kapazitaetsprofile"), Logistics.CapacityProfiles.Num(), 4);
	TestEqual(TEXT("acht akteursgebundene Transportpools"), Logistics.TransportPoolSeeds.Num(), 8);
	TestEqual(TEXT("zwei ortsgebundene Zentrallager"), Logistics.StockpileSeeds.Num(), 2);
	TestEqual(TEXT("alle 50 Formationen besitzen einen Versorgungsseed"),
		Logistics.FormationSupplySeeds.Num(), 50);
	const FMilStrategicResourceDefinition* Fuel = Logistics.FindResource(TEXT("resource:fuel"));
	TestTrue(TEXT("Treibstoff bindet stabil an den taktischen Supply-Tag"), Fuel
		&& Fuel->Category == EMilStrategicResourceCategory::Fuel
		&& Fuel->TacticalSupplyTag == TEXT("MilSim.Supply.Fuel"));

	FString PackageJson;
	FMilStrategicLogisticsPackage RoundTrip;
	TestTrue(TEXT("Logistikpaket wird serialisiert"), Logistics.ToJsonString(PackageJson, &Error));
	TestTrue(TEXT("Logistikpaket besteht validierten Roundtrip"),
		FMilStrategicLogisticsPackage::FromJsonString(PackageJson, Map, Forces, RoundTrip, Errors));
	TestEqual(TEXT("Kartenbindung bleibt erhalten"), RoundTrip.MapPackageId, Map.PackageId);
	TestEqual(TEXT("Streitkraeftebindung bleibt erhalten"), RoundTrip.ForcePackageId, Forces.PackageId);

	FMilStrategicLogisticsPackage Broken = Logistics;
	Broken.ResourceDefinitions[0].Id = Broken.ResourceDefinitions[1].Id;
	Broken.LogisticsProfiles[0].Resources[0].MinimumQuantity =
		Broken.LogisticsProfiles[0].Resources[0].TargetQuantity + 1;
	Broken.StockpileSeeds[0].NodeId = TEXT("node:missing");
	Broken.FormationSupplySeeds[0].ProfileId = TEXT("logistics-profile:missing");
	Errors.Reset();
	TestFalse(TEXT("inkonsistentes Logistikpaket wird abgelehnt"), Broken.Validate(Map, Forces, Errors));
	TestTrue(FString::Printf(TEXT("Logistikvalidator sammelt mehrere Fehler (%d): %s"), Errors.Num(),
		*FString::Join(Errors, TEXT("; "))), Errors.Num() >= 4);

	FMilWorldMapSession Legacy;
	TestTrue(TEXT("politischer Slice initialisiert"),
		Legacy.InitializeRegionalPoliticalSlice(Map, Forces, Politics, &Error));
	Legacy.FormatVersion = 8;
	Legacy.LogisticsPackageId = NAME_None;
	Legacy.LogisticsPackageRevision.Reset();
	FString LegacyJson;
	TestTrue(TEXT("WK4-Sessionformat 8 wird erzeugt"), Legacy.ToJsonString(LegacyJson, &Error));
	FMilWorldMapSession Migrated;
	TestTrue(FString::Printf(TEXT("WK4-Session wird mit Logistikbindung migriert: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyJson, Map, Forces, Politics, Logistics, Migrated, &Error));
	TestEqual(TEXT("Migration hebt Session auf Format 9"), Migrated.FormatVersion,
		FMilWorldMapSession::LatestFormatVersion);
	TestTrue(TEXT("Migration bindet das Logistikpaket und materialisiert nur ausdrueckliche Seeds"),
		Migrated.LogisticsPackageId == Logistics.PackageId
		&& Migrated.LogisticsPackageRevision == Logistics.PackageRevision
		&& Migrated.StrategicStockpiles.Num() == Logistics.StockpileSeeds.Num()
		&& Migrated.FormationSupplyStates.Num() == Logistics.FormationSupplySeeds.Num()
		&& Migrated.ResourceTransactions.IsEmpty());
	FString SessionJson;
	TestTrue(TEXT("Format-9-Session wird serialisiert"), Migrated.ToJsonString(SessionJson, &Error));
	TestFalse(TEXT("Session dupliziert keine Ressourcendefinitionen"),
		SessionJson.Contains(TEXT("resourceDefinitions")));
	TestFalse(TEXT("Session dupliziert keine Logistikprofile"),
		SessionJson.Contains(TEXT("logisticsProfiles")));
	TestFalse(TEXT("Session dupliziert keine Ausgangslager"), SessionJson.Contains(TEXT("stockpileSeeds")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicInventoryTest,
	"MilSim.WorldMap.WK5.InventoryReservationsAndLedger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicInventoryTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		|| !FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	TestTrue(TEXT("politischer Slice initialisiert"),
		Session.InitializeRegionalPoliticalSlice(Map, Forces, Politics, &Error));
	Session.InitializeLogisticsFromPackage(Logistics);
	TestEqual(TEXT("zwei Lager werden materialisiert"), Session.StrategicStockpiles.Num(), 2);
	TestEqual(TEXT("50 Formationsinventare werden materialisiert"), Session.FormationSupplyStates.Num(), 50);
	TestEqual(TEXT("Seeds erzeugen keine vorgetaeuschten Aenderungsbuchungen"),
		Session.ResourceTransactions.Num(), 0);

	const FName BlueStockpile = TEXT("stockpile:exercise:blue:central");
	const FName BlueFormation = TEXT("formation:exercise:blue:111-battalion");
	const FName Fuel = TEXT("resource:fuel");
	const int64 InitialDepotFuel = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueStockpile, Fuel);
	const int64 InitialFormationFuel = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel);
	TestTrue(TEXT("1000 Liter werden reserviert"), Session.ReserveResource(Forces, Logistics,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Stockpile, BlueStockpile, Fuel, 1000,
		TEXT("M2 Testreservierung"), &Error));
	TestEqual(TEXT("Reservierung aendert Gesamtbestand nicht"), Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueStockpile, Fuel), InitialDepotFuel);
	TestEqual(TEXT("Reservierung vermindert verfuegbaren Bestand"), Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueStockpile, Fuel, true), InitialDepotFuel - 1000);
	const int32 BeforeRejected = Session.ResourceTransactions.Num();
	TestFalse(TEXT("Ueberreservierung wird ohne Buchung abgelehnt"), Session.ReserveResource(Forces, Logistics,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Stockpile, BlueStockpile, Fuel, InitialDepotFuel,
		TEXT("M2 Ueberreservierung"), &Error));
	TestEqual(TEXT("Ablehnung veraendert Historie nicht"), Session.ResourceTransactions.Num(), BeforeRejected);
	TestTrue(TEXT("400 Liter Reservierung werden freigegeben"), Session.ReleaseResourceReservation(
		Forces, Logistics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Stockpile, BlueStockpile, Fuel, 400,
		TEXT("M2 Teilfreigabe"), &Error));
	TestTrue(TEXT("5000 freie Liter werden atomar zur Formation gebucht"), Session.TransferResource(
		Forces, Logistics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Stockpile, BlueStockpile,
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel, 5000,
		TEXT("M2 direkter Testtransfer"), &Error));
	TestEqual(TEXT("Quelle wurde exakt belastet"), Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueStockpile, Fuel), InitialDepotFuel - 5000);
	TestEqual(TEXT("Ziel wurde exakt gutgeschrieben"), Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel), InitialFormationFuel + 5000);
	TestFalse(TEXT("fremder Akteur darf blauen Bestand nicht veraendern"), Session.CorrectResourceAmount(
		Forces, Logistics, TEXT("actor:exercise:red"), EMilStrategicControlMode::AI,
		EMilStrategicResourceContainerType::Stockpile, BlueStockpile, Fuel, InitialDepotFuel,
		TEXT("M2 unberechtigte Korrektur"), &Error));
	TestTrue(TEXT("autorisierte Korrektur ist explizit gebucht"), Session.CorrectResourceAmount(
		Forces, Logistics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel,
		InitialFormationFuel + 5200, TEXT("M2 Inventurkorrektur"), &Error));
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("Bestand und Buchungshistorie sind streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))), Session.Validate(Map, Forces, Politics, Logistics, Errors));

	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("M2-Session wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M2-Session besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Logistics, Loaded, &Error));
	TestEqual(TEXT("Buchungshistorie bleibt erhalten"), Loaded.ResourceTransactions.Num(),
		Session.ResourceTransactions.Num());
	FMilWorldMapSession Broken = Session;
	Broken.ResourceTransactions.Last().NewQuantity += 1;
	Errors.Reset();
	TestFalse(TEXT("manipulierte Buchung wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Logistics, Errors));
	Broken = Session;
	FMilStrategicStockpileState* BrokenStockpile = Broken.FindStrategicStockpile(BlueStockpile);
	if (BrokenStockpile)
	{
		FMilStrategicResourceAmount* Reserved = BrokenStockpile->Inventory.ReservedAmounts.FindByPredicate(
			[Fuel](const FMilStrategicResourceAmount& Amount) { return Amount.ResourceId == Fuel; });
		if (Reserved) Reserved->Quantity = InitialDepotFuel + 1;
	}
	Errors.Reset();
	TestFalse(TEXT("Reservierung ueber Gesamtbestand wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Logistics, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicDemandConsumptionTest,
	"MilSim.WorldMap.WK5.DemandConsumptionAndFuelMovement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicDemandConsumptionTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		|| !FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	TestTrue(TEXT("politischer Slice initialisiert"),
		Session.InitializeRegionalPoliticalSlice(Map, Forces, Politics, &Error));
	Session.InitializeLogisticsFromPackage(Logistics);
	const FName BlueActor = TEXT("actor:exercise:blue");
	const FName BlueFormation = TEXT("formation:exercise:blue:111-battalion");
	const FName LowFuelFormation = TEXT("formation:exercise:blue:112-battalion");
	const FName Fuel = TEXT("resource:fuel");
	const FName GeneralSupply = TEXT("resource:general-supply");
	const FMilStrategicFormationSupplyState* InitialSupply = Session.FindFormationSupply(BlueFormation);
	TestTrue(TEXT("M3 leitet Bedarfe aus den 80-Prozent-Seeds ab"), !Session.SupplyDemands.IsEmpty());
	TestTrue(TEXT("Versorgungsstatus und Reichweite werden materialisiert"), InitialSupply
		&& InitialSupply->SupplyLevel == EMilStrategicSupplyLevel::Sufficient
		&& FMath::IsNearlyEqual(InitialSupply->LogisticalReadiness, 0.8, 0.001)
		&& InitialSupply->EnduranceHours > 0.0);

	const int64 FuelBeforeIdle = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel);
	const int64 GeneralBeforeIdle = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueFormation, GeneralSupply);
	Session.AdvanceHours(Map, Logistics, 2.0);
	TestEqual(TEXT("zwei Stunden Stand verbrauchen exakt 160 Liter"), Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel), FuelBeforeIdle - 160);
	TestEqual(TEXT("zwei Stunden Stand verbrauchen exakt 200 Versorgungseinheiten"), Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueFormation, GeneralSupply), GeneralBeforeIdle - 200);
	TestTrue(TEXT("Grundverbrauch wird append-only gebucht"), Session.ResourceTransactions.ContainsByPredicate(
		[](const FMilStrategicResourceTransaction& Transaction)
		{
			return Transaction.Type == EMilStrategicResourceTransactionType::Consumption;
		}));

	auto FindDirectDestination = [&Map, &Session](FName FormationId, FName& OutDestination,
		EMilTransportMode& OutMode)
	{
		const FMilStrategicFormation* Formation = Session.FindFormation(FormationId);
		if (!Formation) return false;
		for (const FMilTransportLink& Link : Map.TransportLinks)
		{
			if (Link.FromNodeId == Formation->CurrentNodeId)
			{
				OutDestination = Link.ToNodeId;
				OutMode = Link.Mode;
				return true;
			}
			if (Link.ToNodeId == Formation->CurrentNodeId)
			{
				OutDestination = Link.FromNodeId;
				OutMode = Link.Mode;
				return true;
			}
		}
		return false;
	};

	FName Destination;
	EMilTransportMode Mode = EMilTransportMode::Road;
	TestTrue(TEXT("Testformation besitzt eine direkte Verkehrsverbindung"),
		FindDirectDestination(BlueFormation, Destination, Mode));
	TestTrue(TEXT("ausreichender Testbestand wird autorisiert korrigiert"), Session.CorrectResourceAmount(
		Forces, Logistics, BlueActor, EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel, 5000000,
		TEXT("M3 Reichweitentest vorbereitet"), &Error));
	TestTrue(TEXT("separate Kraftstoffreserve wird vor dem Marsch angelegt"), Session.ReserveResource(
		Forces, Logistics, BlueActor, EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel, 123,
		TEXT("M3 unabhaengige Testreserve"), &Error));
	TestTrue(FString::Printf(TEXT("Marsch reserviert den berechneten Treibstoff: %s"), *Error),
		Session.IssueControlledMove(Map, Forces, Logistics, BlueFormation, Destination, Mode,
			EMilStrategicControlMode::Human, &Error));
	const FMilStrategicFormation* Moving = Session.FindFormation(BlueFormation);
	const int64 FuelBeforeMove = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel);
	const int64 ReservedBeforeMove = Moving ? Moving->Order.ReservedFuelQuantity : 0;
	TestTrue(TEXT("Marschauftrag traegt eine Kraftstoffreservierung"), Moving
		&& Moving->MovementState == EMilStrategicMovementState::Moving
		&& Moving->Order.ReservedFuelResourceId == Fuel && ReservedBeforeMove > 0);
	Session.AdvanceHours(Map, Logistics, 1.0);
	Moving = Session.FindFormation(BlueFormation);
	TestTrue(TEXT("Marsch verbraucht Gesamtbestand und Reservierung"), Moving
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
			BlueFormation, Fuel) < FuelBeforeMove
		&& Moving->Order.ReservedFuelQuantity < ReservedBeforeMove);
	const int64 TotalFuelAfterMove = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel);
	const int64 AvailableFuelAfterMove = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueFormation, Fuel, true);
	TestTrue(TEXT("Marschverbrauch und Restfreigabe lassen fremde Reservierung unangetastet"), Moving
		&& TotalFuelAfterMove - AvailableFuelAfterMove == Moving->Order.ReservedFuelQuantity + 123);

	FName RejectedDestination;
	EMilTransportMode RejectedMode = EMilTransportMode::Road;
	TestTrue(TEXT("Mangelformation besitzt eine direkte Verkehrsverbindung"),
		FindDirectDestination(LowFuelFormation, RejectedDestination, RejectedMode));
	TestTrue(TEXT("Mangellage wird explizit hergestellt"), Session.CorrectResourceAmount(
		Forces, Logistics, BlueActor, EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Formation, LowFuelFormation, Fuel, 1,
		TEXT("M3 Treibstoffmangeltest"), &Error));
	TestFalse(TEXT("Marsch ohne ausreichenden Treibstoff wird abgelehnt"), Session.IssueControlledMove(
		Map, Forces, Logistics, LowFuelFormation, RejectedDestination, RejectedMode,
		EMilStrategicControlMode::Human, &Error));
	const FMilStrategicFormation* Rejected = Session.FindFormation(LowFuelFormation);
	TestTrue(TEXT("abgelehnter Marsch hinterlaesst weder Auftrag noch Reservierung"), Rejected
		&& Rejected->MovementState != EMilStrategicMovementState::Moving
		&& Rejected->Order.ReservedFuelQuantity == 0);

	TestTrue(TEXT("Versorgungsmangel wird autorisiert hergestellt"), Session.CorrectResourceAmount(
		Forces, Logistics, BlueActor, EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Formation, LowFuelFormation, GeneralSupply, 0,
		TEXT("M3 Bedarfstest"), &Error));
	const FMilStrategicSupplyDemandState* DepletedDemand = Session.SupplyDemands.FindByPredicate(
		[LowFuelFormation, GeneralSupply](const FMilStrategicSupplyDemandState& Demand)
		{
			return Demand.FormationId == LowFuelFormation && Demand.ResourceId == GeneralSupply;
		});
	TestTrue(TEXT("Nullbestand erzeugt einen erschoepften Bedarf bis zur Sollmenge"), DepletedDemand
		&& DepletedDemand->SupplyLevel == EMilStrategicSupplyLevel::Depleted
		&& DepletedDemand->RequiredQuantity == 30000);

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M3-Zustand und Buchungshistorie sind streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))), Session.Validate(Map, Forces, Politics, Logistics, Errors));
	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("M3-Session wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M3-Session besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Logistics, Loaded, &Error));
	FMilWorldMapSession PreM3Format9 = Session;
	PreM3Format9.FormatVersion = 9;
	PreM3Format9.LogisticsPackageRevision = TEXT("wk5-m1-8219b8141848");
	PreM3Format9.TransportPools.Reset();
	PreM3Format9.CapacityReservations.Reset();
	PreM3Format9.SupplyDemands.Reset();
	for (FMilStrategicFormationSupplyState& Supply : PreM3Format9.FormationSupplyStates)
	{
		Supply.SupplyLevel = EMilStrategicSupplyLevel::Unknown;
		Supply.LogisticalReadiness = 0.0;
		Supply.EnduranceHours = -1.0;
		Supply.SupplyStatusUpdatedAt = FDateTime();
	}
	FString PreM3Json;
	TestTrue(TEXT("vor M3 erzeugter Format-9-Spielstand wird nachgebildet"),
		PreM3Format9.ToJsonString(PreM3Json, &Error));
	TestTrue(FString::Printf(TEXT("M1/M2-Format-9-Spielstand wird mit M3-Ableitungen geladen: %s"), *Error),
		FMilWorldMapSession::FromJsonString(PreM3Json, Map, Forces, Politics, Logistics, Loaded, &Error));
	TestTrue(TEXT("M3-Ableitungen werden beim kompatiblen Laden rekonstruiert"),
		!Loaded.SupplyDemands.IsEmpty() && Loaded.FormationSupplyStates[0].SupplyStatusUpdatedAt.GetTicks() > 0);
	FMilWorldMapSession Broken = Session;
	if (!Broken.SupplyDemands.IsEmpty()) ++Broken.SupplyDemands[0].RequiredQuantity;
	Errors.Reset();
	TestFalse(TEXT("manipulierter abgeleiteter Bedarf wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Logistics, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicCapacityRouteTest,
	"MilSim.WorldMap.WK5.RoutesAndTransportCapacity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicCapacityRouteTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		|| !FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	TestTrue(TEXT("regionaler Slice initialisiert"),
		Session.InitializeRegionalPoliticalSlice(Map, Forces, Politics, &Error));
	FMilStrategicAccessClause TransitClause;
	TransitClause.GrantingActorId = TEXT("actor:state:de");
	TransitClause.BeneficiaryActorId = TEXT("actor:exercise:blue");
	TransitClause.AllowedDomains.Add(EMilStrategicDomain::Land);
	TransitClause.Purpose = TEXT("WK5-M4 fiktiver Logistiktransit");
	TestTrue(FString::Printf(TEXT("Logistiktransit wird fuer den Routentest aktiviert: %s"), *Error),
		Session.ActivateDiplomaticAgreement(Map, Forces, Politics,
			TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
			TEXT("agreement:fictional:blue-de-logistics-transit"),
			TEXT("agreement-template:transit"),
			{TEXT("actor:exercise:blue"), TEXT("actor:state:de")}, {TransitClause}, FDateTime(),
			TEXT("Fiktiver Logistiktransit fuer WK5-M4"), &Error));
	Session.InitializeLogisticsFromPackage(Logistics);
	TestEqual(TEXT("acht Transportpools werden materialisiert"), Session.TransportPools.Num(), 8);

	const FMilStrategicStockpileState* BlueDepot =
		Session.FindStrategicStockpile(TEXT("stockpile:exercise:blue:central"));
	const FMilStrategicActorDefinition* BlueActor = Forces.FindActor(TEXT("actor:exercise:blue"));
	if (!BlueDepot || !BlueActor)
	{
		AddError(TEXT("Blaues Testdepot oder Akteur fehlt"));
		return true;
	}
	const FMilInfrastructureNode* DepotNode = Map.FindNode(BlueDepot->NodeId);
	const FMilWorldMapRegion* DepotRegion = DepotNode ? Map.FindRegion(DepotNode->RegionId) : nullptr;
	if (!DepotRegion)
	{
		AddError(TEXT("Region des blauen Testdepots fehlt"));
		return true;
	}
	TArray<FName> BlueNodes;
	for (const FMilInfrastructureNode& Node : Map.InfrastructureNodes)
	{
		const FMilWorldMapRegion* Region = Map.FindRegion(Node.RegionId);
		if (Region && Region->StateId == DepotRegion->StateId && Node.Id != BlueDepot->NodeId)
			BlueNodes.Add(Node.Id);
	}
	if (BlueNodes.Num() < 2)
	{
		AddError(TEXT("Zu wenige Knoten im blauen Teststaat"));
		return true;
	}
	BlueNodes.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	const FName MiddleNode = BlueNodes[0];
	const FName DestinationNode = BlueNodes[1];
	FMilWorldMapDocument RouteMap = Map;
	FMilTransportLink RoadLeg;
	RoadLeg.Id = TEXT("link:test:wk5-m4:road");
	RoadLeg.FromNodeId = BlueDepot->NodeId;
	RoadLeg.ToNodeId = MiddleNode;
	RoadLeg.Mode = EMilTransportMode::Road;
	RoadLeg.LengthKm = 1.0;
	RoadLeg.SpeedKph = 60.0;
	RoadLeg.Capacity = 1.0;
	RoadLeg.CapacityClass = 1;
	RoadLeg.SourceId = RouteMap.Sources[0].Id;
	RoadLeg.SourceFeatureId = TEXT("wk5-m4-road");
	RouteMap.TransportLinks.Add(RoadLeg);
	FMilTransportLink RailLeg;
	RailLeg.Id = TEXT("link:test:wk5-m4:rail");
	RailLeg.FromNodeId = MiddleNode;
	RailLeg.ToNodeId = DestinationNode;
	RailLeg.Mode = EMilTransportMode::Rail;
	RailLeg.LengthKm = 1.0;
	RailLeg.SpeedKph = 90.0;
	RailLeg.Capacity = 1.0;
	RailLeg.CapacityClass = 1;
	RailLeg.GaugeMm = 1435;
	RailLeg.SourceId = RouteMap.Sources[0].Id;
	RailLeg.SourceFeatureId = TEXT("wk5-m4-rail");
	RouteMap.TransportLinks.Add(RailLeg);
	for (const FMilTransportLink* Link : {&RoadLeg, &RailLeg})
	{
		FMilInfrastructureStatus& Status = Session.InfrastructureStates.AddDefaulted_GetRef();
		Status.ObjectId = Link->Id;
		Status.bTransportLink = true;
		Status.Condition = EMilInfrastructureCondition::Intact;
		Status.ControllerStateId = DepotRegion->StateId;
		Status.RemainingCapacityFactor = 1.0;
		Status.ChangedAt = Session.CurrentTime;
		Status.Reason = TEXT("WK5-M4 synthetische Testkante");
	}

	FMilWorldMapDocument MultiMap = RouteMap;
	MultiMap.TransportLinks = {RoadLeg, RailLeg};
	FMilStrategicLogisticsRouteRequest MultiRequest;
	MultiRequest.RequestId = TEXT("route-request:test:m4:multi");
	MultiRequest.ActorId = BlueActor->Id;
	MultiRequest.FromNodeId = BlueDepot->NodeId;
	MultiRequest.ToNodeId = DestinationNode;
	MultiRequest.AllowedModes = {EMilTransportMode::Road, EMilTransportMode::Rail};
	MultiRequest.CargoKilograms = 800;
	MultiRequest.CargoCubicMeters = 1;
	MultiRequest.DepartureTime = Session.CurrentTime;
	MultiRequest.RequestedAt = Session.CurrentTime;
	MultiRequest.MaximumTransfers = 1;
	MultiRequest.Priority = 0.8;
	FMilStrategicLogisticsRouteResult MultiRoute;
	TestTrue(FString::Printf(TEXT("multimodale Route wird geplant: %s"), *Error),
		Session.ReserveLogisticsRoute(MultiMap, Forces, Politics, Logistics,
			MultiRequest, MultiRoute, &Error));
	TestTrue(TEXT("Route besitzt zwei Legs und genau einen Umschlag"),
		MultiRoute.Legs.Num() == 2 && MultiRoute.TransferCount == 1
		&& MultiRoute.Legs[0].Mode == EMilTransportMode::Road
		&& MultiRoute.Legs[1].Mode == EMilTransportMode::Rail);
	TestTrue(TEXT("Kapazitaet wird in Stundenfenstern auf Kante und Pool reserviert"),
		!Session.CapacityReservations.IsEmpty()
		&& Session.CapacityReservations[0].WindowEnd - Session.CapacityReservations[0].WindowStart
			== FTimespan::FromHours(1.0));
	TestTrue(TEXT("multimodale Testreservierung wird freigegeben"),
		Session.ReleaseCapacityReservations(MultiRequest.RequestId, TEXT("M4 Test abgeschlossen")));

	FMilStrategicLogisticsRouteRequest NoTransfer = MultiRequest;
	NoTransfer.RequestId = TEXT("route-request:test:m4:no-transfer");
	NoTransfer.MaximumTransfers = 0;
	TestFalse(TEXT("Route ohne erlaubten Umschlag wird abgelehnt"),
		Session.PlanLogisticsRoute(MultiMap, Forces, Politics, Logistics, NoTransfer, MultiRoute, &Error));
	FMilStrategicLogisticsRouteRequest WrongGauge = MultiRequest;
	WrongGauge.RequestId = TEXT("route-request:test:m4:gauge");
	WrongGauge.FromNodeId = MiddleNode;
	WrongGauge.AllowedModes = {EMilTransportMode::Rail};
	WrongGauge.RequiredGaugeMm = 1520;
	TestFalse(TEXT("unpassende Spurweite wird abgelehnt"),
		Session.PlanLogisticsRoute(MultiMap, Forces, Politics, Logistics, WrongGauge, MultiRoute, &Error));

	FMilWorldMapDocument RoadOnlyMap = RouteMap;
	RoadOnlyMap.TransportLinks = {RoadLeg};
	FMilInfrastructureStatus* RoadStatus = Session.FindInfrastructureStatus(RoadLeg.Id, true);
	if (RoadStatus) RoadStatus->Condition = EMilInfrastructureCondition::Blocked;
	FMilStrategicLogisticsRouteRequest RoadRequest = MultiRequest;
	RoadRequest.RequestId = TEXT("route-request:test:m4:blocked");
	RoadRequest.ToNodeId = MiddleNode;
	RoadRequest.AllowedModes = {EMilTransportMode::Road};
	RoadRequest.MaximumTransfers = 0;
	TestFalse(TEXT("gesperrte Kante wird abgelehnt"),
		Session.PlanLogisticsRoute(RoadOnlyMap, Forces, Politics, Logistics, RoadRequest, MultiRoute, &Error));
	if (RoadStatus)
	{
		RoadStatus->Condition = EMilInfrastructureCondition::Intact;
		const FMilWorldMapState* ForeignState = Map.FindState(TEXT("state:pl"));
		if (ForeignState) RoadStatus->ControllerStateId = ForeignState->Id;
	}
	RoadRequest.RequestId = TEXT("route-request:test:m4:control");
	TestFalse(TEXT("Kontrollwechsel ohne Transitvertrag sperrt die Route"),
		Session.PlanLogisticsRoute(RoadOnlyMap, Forces, Politics, Logistics, RoadRequest, MultiRoute, &Error));
	if (RoadStatus) RoadStatus->ControllerStateId = DepotRegion->StateId;

	FMilStrategicLogisticsRouteRequest Low = RoadRequest;
	Low.RequestId = TEXT("route-request:test:m4:low");
	Low.Priority = 0.1;
	FMilStrategicLogisticsRouteRequest High = RoadRequest;
	High.RequestId = TEXT("route-request:test:m4:high");
	High.Priority = 0.9;
	TArray<FMilStrategicLogisticsRouteResult> Routes;
	TArray<FString> RouteErrors;
	TestEqual(TEXT("nur die priorisierte konkurrierende Fracht erhaelt die knappe Kapazitaet"),
		Session.ReserveLogisticsRoutes(RoadOnlyMap, Forces, Politics, Logistics,
			{Low, High}, Routes, RouteErrors), 1);
	TestTrue(TEXT("stabile Sortierung vergibt zuerst an hohe Prioritaet"), Routes.Num() == 2
		&& Routes[0].IsValid() && !Routes[1].IsValid());
	TestTrue(TEXT("Freigabe macht das Zeitfenster erneut nutzbar"),
		Session.ReleaseCapacityReservations(High.RequestId, TEXT("M4 Konkurrenztest freigegeben"))
		&& Session.ReserveLogisticsRoute(RoadOnlyMap, Forces, Politics, Logistics, Low, MultiRoute, &Error));

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M4-Kapazitaetszustand ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(RouteMap, Forces, Politics, Logistics, Errors));
	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("M4-Session wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M4-Session besteht Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, RouteMap, Forces, Politics, Logistics, Loaded, &Error));
	FMilWorldMapSession Broken = Session;
	if (!Broken.CapacityReservations.IsEmpty())
		Broken.CapacityReservations.Last().ReservedKilograms = 2000;
	Errors.Reset();
	TestFalse(TEXT("ueberbuchtes Kapazitaetsfenster wird abgelehnt"),
		Broken.Validate(RouteMap, Forces, Politics, Logistics, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicShipmentLifecycleTest,
	"MilSim.WorldMap.WK5.ShipmentsAndDisruptions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicShipmentLifecycleTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		|| !FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	TestTrue(TEXT("regionaler Slice initialisiert"),
		Session.InitializeRegionalPoliticalSlice(Map, Forces, Politics, &Error));
	FMilStrategicAccessClause TransitClause;
	TransitClause.GrantingActorId = TEXT("actor:state:de");
	TransitClause.BeneficiaryActorId = TEXT("actor:exercise:blue");
	TransitClause.AllowedDomains.Add(EMilStrategicDomain::Land);
	TransitClause.AllowedTransportModes.Add(EMilTransportMode::Road);
	TransitClause.Purpose = TEXT("WK5-M5 fiktiver Logistiktransit");
	TestTrue(TEXT("Transitvertrag fuer M5 wird aktiviert"), Session.ActivateDiplomaticAgreement(
		Map, Forces, Politics, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human,
		TEXT("agreement:fictional:blue-de-m5-transit"), TEXT("agreement-template:transit"),
		{TEXT("actor:exercise:blue"), TEXT("actor:state:de")}, {TransitClause}, FDateTime(),
		TEXT("Fiktiver Logistiktransit fuer WK5-M5"), &Error));
	Session.InitializeLogisticsFromPackage(Logistics);

	FMilWorldMapSession LegacyM4 = Session;
	LegacyM4.FormatVersion = 10;
	FString LegacyJson;
	FMilWorldMapSession Migrated;
	TestTrue(TEXT("Format-10-Spielstand wird erzeugt"), LegacyM4.ToJsonString(LegacyJson, &Error));
	TestTrue(FString::Printf(TEXT("Format 10 wird ohne erfundene Transporte ins aktuelle Format migriert: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyJson, Map, Forces, Politics, Logistics, Migrated, &Error));
	TestTrue(TEXT("M5-Migration erzeugt keine Auftraege, Transporte oder Stoerungen"),
		Migrated.FormatVersion == FMilWorldMapSession::LatestFormatVersion
		&& Migrated.SupplyOrders.IsEmpty() && Migrated.Shipments.IsEmpty()
		&& Migrated.LogisticsDisruptions.IsEmpty());

	const FName BlueActor = TEXT("actor:exercise:blue");
	const FName BlueDepotId = TEXT("stockpile:exercise:blue:central");
	const FName DestinationFormationId = TEXT("formation:exercise:blue:111-battalion");
	const FMilStrategicStockpileState* Depot = Session.FindStrategicStockpile(BlueDepotId);
	const FMilStrategicFormation* DestinationFormation = Session.FindFormation(DestinationFormationId);
	const FMilInfrastructureNode* DepotNode = Depot ? Map.FindNode(Depot->NodeId) : nullptr;
	const FMilWorldMapRegion* DepotRegion = DepotNode ? Map.FindRegion(DepotNode->RegionId) : nullptr;
	if (!Depot || !DestinationFormation || !DepotRegion
		|| Depot->NodeId == DestinationFormation->CurrentNodeId)
	{
		AddError(TEXT("M5-Testquelle oder -ziel fehlt beziehungsweise liegt am selben Knoten"));
		return true;
	}
	FMilWorldMapDocument RouteMap = Map;
	FMilTransportLink DirectLink;
	DirectLink.Id = TEXT("link:test:wk5-m5:direct");
	DirectLink.FromNodeId = Depot->NodeId;
	DirectLink.ToNodeId = DestinationFormation->CurrentNodeId;
	DirectLink.Mode = EMilTransportMode::Road;
	DirectLink.LengthKm = 60.0;
	DirectLink.SpeedKph = 60.0;
	DirectLink.Capacity = 100.0;
	DirectLink.CapacityClass = 4;
	DirectLink.SourceId = RouteMap.Sources[0].Id;
	DirectLink.SourceFeatureId = TEXT("wk5-m5-direct");
	RouteMap.TransportLinks.Add(DirectLink);
	FMilInfrastructureStatus& DirectStatus = Session.InfrastructureStates.AddDefaulted_GetRef();
	DirectStatus.ObjectId = DirectLink.Id;
	DirectStatus.bTransportLink = true;
	DirectStatus.Condition = EMilInfrastructureCondition::Intact;
	DirectStatus.ControllerStateId = DepotRegion->StateId;
	DirectStatus.RemainingCapacityFactor = 1.0;
	DirectStatus.ChangedAt = Session.CurrentTime;
	DirectStatus.Reason = TEXT("WK5-M5 synthetische Direktkante");
	FMilWorldMapDocument DirectMap = RouteMap;
	DirectMap.TransportLinks = {DirectLink};

	const FName GeneralSupply = TEXT("resource:general-supply");
	const int64 DepotBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueDepotId, GeneralSupply);
	const int64 DestinationBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, DestinationFormationId, GeneralSupply);
	FMilStrategicResourceAmount DeliveryAmount;
	DeliveryAmount.ResourceId = GeneralSupply;
	DeliveryAmount.Quantity = 1000;
	TestTrue(FString::Printf(TEXT("Versorgungsauftrag wird reserviert: %s"), *Error), Session.CreateSupplyOrder(
		DirectMap, Forces, Politics, Logistics, BlueActor, EMilStrategicControlMode::Human,
		TEXT("supply-order:test:m5:delivery"), EMilStrategicResourceContainerType::Stockpile,
		BlueDepotId, EMilStrategicResourceContainerType::Formation, DestinationFormationId,
		{DeliveryAmount}, {EMilTransportMode::Road}, 0.8,
		Session.CurrentTime + FTimespan::FromHours(6.0), 0, 0,
		TEXT("M5 End-to-End-Lieferung"), &Error));
	TestEqual(TEXT("Reservierung laesst Gesamtbestand bis zur Abfahrt unveraendert"),
		Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepotId, GeneralSupply), DepotBefore);
	TestEqual(TEXT("Reservierung mindert nur frei verfuegbaren Quellbestand"),
		Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepotId, GeneralSupply, true), DepotBefore - 1000);
	const FMilStrategicSupplyOrder* DeliveryOrder =
		Session.FindSupplyOrder(TEXT("supply-order:test:m5:delivery"));
	const FMilStrategicShipmentState* DeliveryShipment = DeliveryOrder
		? Session.FindShipment(DeliveryOrder->ShipmentId) : nullptr;
	TestTrue(TEXT("Auftrag materialisiert reservierten Transport mit ETA"), DeliveryShipment
		&& DeliveryShipment->Status == EMilStrategicShipmentStatus::Reserved
		&& DeliveryShipment->EstimatedArrival > Session.CurrentTime
		&& DeliveryShipment->Cargo.Amounts.IsEmpty());

	TestTrue(TEXT("explizite Verluststoerung wird angelegt"), Session.ApplyLogisticsDisruption(
		DirectMap, Forces, BlueActor, EMilStrategicControlMode::Human,
		TEXT("disruption:test:m5:loss"), DirectLink.Id, Session.CurrentTime,
		Session.CurrentTime + FTimespan::FromHours(4.0), 1.0, 1.0, 0.1,
		TEXT("Fiktiver zehnprozentiger Ladungsverlust"), &Error));
	Session.AdvanceHours(DirectMap, Forces, Politics, Logistics, 1.0);
	DeliveryOrder = Session.FindSupplyOrder(TEXT("supply-order:test:m5:delivery"));
	DeliveryShipment = DeliveryOrder ? Session.FindShipment(DeliveryOrder->ShipmentId) : nullptr;
	TestTrue(TEXT("Direkttransport wird mit explizitem Verlust zugestellt"), DeliveryOrder && DeliveryShipment
		&& DeliveryOrder->Status == EMilStrategicSupplyOrderStatus::Delivered
		&& DeliveryShipment->Status == EMilStrategicShipmentStatus::Delivered
		&& DeliveryShipment->CurrentNodeId == DestinationFormation->CurrentNodeId
		&& DeliveryShipment->Cargo.Amounts.ContainsByPredicate(
			[GeneralSupply](const FMilStrategicResourceAmount& Amount)
			{ return Amount.ResourceId == GeneralSupply && Amount.Quantity == 0; }));
	TestEqual(TEXT("Quelle wird bei Abfahrt exakt um das Manifest belastet"),
		Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepotId, GeneralSupply), DepotBefore - 1000);
	TestEqual(TEXT("Ziel erhaelt nach Grundverbrauch genau die Restladung"),
		Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
			DestinationFormationId, GeneralSupply), DestinationBefore - 100 + 900);
	TestTrue(TEXT("Ladungsverlust besitzt Ereignis und Loss-Buchung"),
		Session.LogisticsEvents.ContainsByPredicate([](const FMilStrategicLogisticsEvent& Event)
		{ return Event.EventType == TEXT("CargoLost"); })
		&& Session.ResourceTransactions.ContainsByPredicate([](const FMilStrategicResourceTransaction& Transaction)
		{ return Transaction.Type == EMilStrategicResourceTransactionType::Loss; }));
	TestTrue(TEXT("Verluststoerung wird beendet"), Session.SetLogisticsDisruptionActive(
		Forces, BlueActor, EMilStrategicControlMode::Human,
		TEXT("disruption:test:m5:loss"), false, TEXT("Verlusttest abgeschlossen"), &Error));

	FMilStrategicResourceAmount MedicalAmount;
	MedicalAmount.ResourceId = TEXT("resource:medical");
	MedicalAmount.Quantity = 100;
	TestTrue(TEXT("zweiter Auftrag wird vor Blockade reserviert"), Session.CreateSupplyOrder(
		DirectMap, Forces, Politics, Logistics, BlueActor, EMilStrategicControlMode::Human,
		TEXT("supply-order:test:m5:suspend"), EMilStrategicResourceContainerType::Stockpile,
		BlueDepotId, EMilStrategicResourceContainerType::Formation, DestinationFormationId,
		{MedicalAmount}, {EMilTransportMode::Road}, 0.7,
		Session.CurrentTime + FTimespan::FromHours(6.0), 0, 0,
		TEXT("M5 Blockade- und Wiederaufnahmetest"), &Error));
	TestTrue(TEXT("vollstaendige Kantenblockade wird aktiviert"), Session.ApplyLogisticsDisruption(
		DirectMap, Forces, BlueActor, EMilStrategicControlMode::Human,
		TEXT("disruption:test:m5:block"), DirectLink.Id, Session.CurrentTime,
		Session.CurrentTime + FTimespan::FromHours(8.0), 0.0, 1.0, 0.0,
		TEXT("Fiktive vollstaendige Streckenblockade"), &Error));
	Session.AdvanceHours(DirectMap, Forces, Politics, Logistics, 1.0);
	const FMilStrategicSupplyOrder* SuspendedOrder =
		Session.FindSupplyOrder(TEXT("supply-order:test:m5:suspend"));
	const FMilStrategicShipmentState* SuspendedShipment = SuspendedOrder
		? Session.FindShipment(SuspendedOrder->ShipmentId) : nullptr;
	TestTrue(TEXT("Blockade suspendiert am letzten Knoten ohne Zeit- oder Ladungsreset"),
		SuspendedOrder && SuspendedShipment
		&& SuspendedOrder->Status == EMilStrategicSupplyOrderStatus::Suspended
		&& SuspendedShipment->Status == EMilStrategicShipmentStatus::Suspended
		&& SuspendedShipment->CurrentNodeId == Depot->NodeId
		&& SuspendedShipment->LegProgressHours == 0.0
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Shipment,
			SuspendedShipment->Id, MedicalAmount.ResourceId) == 100);
	TestTrue(TEXT("Blockade wird explizit aufgehoben"), Session.SetLogisticsDisruptionActive(
		Forces, BlueActor, EMilStrategicControlMode::Human,
		TEXT("disruption:test:m5:block"), false, TEXT("Strecke wieder freigegeben"), &Error));
	Session.AdvanceHours(DirectMap, Forces, Politics, Logistics, 1.0);
	SuspendedOrder = Session.FindSupplyOrder(TEXT("supply-order:test:m5:suspend"));
	SuspendedShipment = SuspendedOrder ? Session.FindShipment(SuspendedOrder->ShipmentId) : nullptr;
	TestTrue(TEXT("Transport wird neu reserviert, fortgesetzt und zugestellt"), SuspendedOrder && SuspendedShipment
		&& SuspendedOrder->Status == EMilStrategicSupplyOrderStatus::Delivered
		&& SuspendedShipment->Status == EMilStrategicShipmentStatus::Delivered
		&& Session.LogisticsEvents.ContainsByPredicate([](const FMilStrategicLogisticsEvent& Event)
		{ return Event.EventType == TEXT("ShipmentRerouted"); }));

	FMilStrategicResourceAmount CancelAmount;
	CancelAmount.ResourceId = TEXT("resource:spare-parts");
	CancelAmount.Quantity = 50;
	const int64 CancelBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueDepotId, CancelAmount.ResourceId, true);
	TestTrue(TEXT("stornierbarer Auftrag wird reserviert"), Session.CreateSupplyOrder(
		DirectMap, Forces, Politics, Logistics, BlueActor, EMilStrategicControlMode::Human,
		TEXT("supply-order:test:m5:cancel"), EMilStrategicResourceContainerType::Stockpile,
		BlueDepotId, EMilStrategicResourceContainerType::Formation, DestinationFormationId,
		{CancelAmount}, {EMilTransportMode::Road}, 0.5,
		Session.CurrentTime + FTimespan::FromHours(6.0), 0, 0,
		TEXT("M5 Stornotest"), &Error));
	TestTrue(TEXT("Storno gibt Bestand und Kapazitaet vor Abfahrt frei"), Session.CancelSupplyOrder(
		Forces, Logistics, BlueActor, EMilStrategicControlMode::Human,
		TEXT("supply-order:test:m5:cancel"), TEXT("M5 Auftrag bewusst storniert"), &Error));
	TestEqual(TEXT("stornierter Auftrag veraendert freien Bestand nicht"), Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueDepotId, CancelAmount.ResourceId, true), CancelBefore);

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M5-Lebenszyklus und Bilanz sind streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(RouteMap, Forces, Politics, Logistics, Errors));
	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("M5-Session wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M5-Session besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, RouteMap, Forces, Politics, Logistics, Loaded, &Error));
	FMilWorldMapSession Broken = Session;
	if (!Broken.Shipments.IsEmpty()) Broken.Shipments[0].CurrentLegIndex = 999;
	Errors.Reset();
	TestFalse(TEXT("manipulierter Transportfortschritt wird abgelehnt"),
		Broken.Validate(RouteMap, Forces, Politics, Logistics, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicFacilitiesTest,
	"MilSim.WorldMap.WK5.ProductionAndRestoration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicFacilitiesTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		|| !FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("M6-Paket enthaelt zwei fiktive Logistikstandorte"), Logistics.SiteDefinitions.Num(), 2);
	TestEqual(TEXT("M6-Paket enthaelt zwei begrenzte Produktionsrezepte"), Logistics.ProductionRecipes.Num(), 2);
	FMilStrategicLogisticsPackage BrokenPackage = Logistics;
	BrokenPackage.SiteDefinitions[0].NodeId = TEXT("node:missing");
	BrokenPackage.ProductionRecipes[0].Outputs[0].Quantity = 0;
	Errors.Reset();
	TestFalse(TEXT("ungueltige Standorte und Rezepte werden abgelehnt"),
		BrokenPackage.Validate(Map, Forces, Errors));

	FMilWorldMapSession Session;
	TestTrue(TEXT("regionaler Slice fuer M6 initialisiert"),
		Session.InitializeRegionalPoliticalSlice(Map, Forces, Politics, &Error));
	Session.InitializeLogisticsFromPackage(Logistics);
	FMilWorldMapSession LegacyM5 = Session;
	LegacyM5.FormatVersion = 11;
	FString LegacyJson;
	FMilWorldMapSession Migrated;
	TestTrue(TEXT("Format-11-Spielstand wird erzeugt"), LegacyM5.ToJsonString(LegacyJson, &Error));
	TestTrue(FString::Printf(TEXT("Format 11 wird ohne erfundene Produktion oder Reparatur migriert: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyJson, Map, Forces, Politics, Logistics, Migrated, &Error));
	TestTrue(TEXT("M6-Migration erhaelt M5 und erzeugt keine neuen Auftraege"),
		Migrated.FormatVersion == FMilWorldMapSession::LatestFormatVersion
		&& Migrated.ProductionOrders.IsEmpty() && Migrated.RestorationTasks.IsEmpty());

	const FName BlueActor = TEXT("actor:exercise:blue");
	const FName BlueSite = TEXT("logistics-site:exercise:blue:central");
	const FName BlueDepot = TEXT("stockpile:exercise:blue:central");
	const FName MedicalRecipe = TEXT("production-recipe:exercise:medical-kits");
	const FName GeneralSupply = TEXT("resource:general-supply");
	const FName Medical = TEXT("resource:medical");
	const int64 GeneralBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueDepot, GeneralSupply);
	const int64 MedicalBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueDepot, Medical);
	TestTrue(FString::Printf(TEXT("Produktionsauftrag wird autorisiert: %s"), *Error),
		Session.CreateProductionOrder(Map, Forces, Logistics, BlueActor,
			EMilStrategicControlMode::Human, TEXT("production-order:test:m6:medical"),
			BlueSite, MedicalRecipe, 1, TEXT("M6 fiktive medizinische Charge"), &Error));
	Session.AdvanceHours(Map, Forces, Politics, Logistics, 1.0);
	const FMilStrategicProductionOrder* Production =
		Session.FindProductionOrder(TEXT("production-order:test:m6:medical"));
	TestTrue(TEXT("erster Zyklusschritt reserviert Eingang ohne Gratisproduktion"), Production
		&& Production->Status == EMilStrategicProductionOrderStatus::Active
		&& Production->bInputsReservedForCurrentBatch
		&& FMath::IsNearlyEqual(Production->ProgressHours, 1.0)
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepot, GeneralSupply) == GeneralBefore
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepot, GeneralSupply, true) == GeneralBefore - 400
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepot, Medical) == MedicalBefore);
	Session.AdvanceHours(Map, Forces, Politics, Logistics, 1.0);
	Production = Session.FindProductionOrder(TEXT("production-order:test:m6:medical"));
	TestTrue(TEXT("zweiter Zyklusschritt bilanziert Eingang und Ausgang"), Production
		&& Production->Status == EMilStrategicProductionOrderStatus::Completed
		&& Production->CompletedBatches == 1 && !Production->bInputsReservedForCurrentBatch
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepot, GeneralSupply) == GeneralBefore - 400
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepot, Medical) == MedicalBefore + 100
		&& Session.ResourceTransactions.ContainsByPredicate([](const FMilStrategicResourceTransaction& Transaction)
		{ return Transaction.Type == EMilStrategicResourceTransactionType::Production; }));

	const FMilStrategicLogisticsSiteDefinition* Site = Logistics.FindSite(BlueSite);
	const FMilInfrastructureNode* SiteNode = Site ? Map.FindNode(Site->NodeId) : nullptr;
	const FMilTransportLink* RepairLink = SiteNode ? Map.TransportLinks.FindByPredicate(
		[SiteNode](const FMilTransportLink& Link)
		{
			return Link.FromNodeId == SiteNode->Id || Link.ToNodeId == SiteNode->Id;
		}) : nullptr;
	FMilInfrastructureStatus* RepairStatus = RepairLink
		? Session.FindInfrastructureStatus(RepairLink->Id, true) : nullptr;
	if (!Site || !RepairLink || !RepairStatus)
	{
		AddError(TEXT("M6-Reparaturstandort oder angeschlossene Testkante fehlt"));
		return true;
	}
	const FName ControllerStateId = RepairStatus->ControllerStateId;
	TestTrue(TEXT("Testkante wird explizit beschaedigt"), Session.SetInfrastructureCondition(
		Map, RepairLink->Id, true, EMilInfrastructureCondition::Restricted, 0.25, 3.0,
		TEXT("M6 synthetischer Reparaturschaden"), ControllerStateId));
	const FName Construction = TEXT("resource:construction");
	const FName SpareParts = TEXT("resource:spare-parts");
	const int64 ConstructionOriginal = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueDepot, Construction);
	const int64 SparePartsBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Stockpile, BlueDepot, SpareParts);
	TestTrue(TEXT("Materialmangel wird explizit fuer den Test gesetzt"), Session.CorrectResourceAmount(
		Forces, Logistics, BlueActor, EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Stockpile, BlueDepot, Construction, 0,
		TEXT("M6 Test: Baumaterial voruebergehend nicht verfuegbar"), &Error));
	TestTrue(FString::Printf(TEXT("Reparaturauftrag wird autorisiert: %s"), *Error),
		Session.CreateRestorationTask(Map, Forces, Logistics, BlueActor,
			EMilStrategicControlMode::Human, TEXT("restoration-task:test:m6:link"), BlueSite,
			RepairLink->Id, true, 1.0, 3, TEXT("M6 materialgestuetzte Testreparatur"), &Error));
	Session.AdvanceHours(Map, Forces, Politics, Logistics, 1.0);
	const FMilStrategicRestorationTask* Restoration =
		Session.FindRestorationTask(TEXT("restoration-task:test:m6:link"));
	RepairStatus = Session.FindInfrastructureStatus(RepairLink->Id, true);
	TestTrue(TEXT("Reparatur pausiert ohne Material und veraendert Kapazitaet nicht"), Restoration && RepairStatus
		&& Restoration->Status == EMilStrategicRestorationTaskStatus::Paused
		&& Restoration->CompletedWorkHours == 0
		&& FMath::IsNearlyEqual(RepairStatus->RemainingCapacityFactor, 0.25));
	TestTrue(TEXT("Baumaterial wird nachvollziehbar wieder bereitgestellt"), Session.CorrectResourceAmount(
		Forces, Logistics, BlueActor, EMilStrategicControlMode::Human,
		EMilStrategicResourceContainerType::Stockpile, BlueDepot, Construction, ConstructionOriginal,
		TEXT("M6 Test: Baumaterial wieder angeliefert"), &Error));
	Session.AdvanceHours(Map, Forces, Politics, Logistics, 1.0);
	Restoration = Session.FindRestorationTask(TEXT("restoration-task:test:m6:link"));
	RepairStatus = Session.FindInfrastructureStatus(RepairLink->Id, true);
	TestTrue(TEXT("Reparatur nimmt automatisch wieder auf und stellt Teilkapazitaet her"), Restoration && RepairStatus
		&& Restoration->Status == EMilStrategicRestorationTaskStatus::Active
		&& Restoration->CompletedWorkHours == 1
		&& RepairStatus->Condition == EMilInfrastructureCondition::Repairing
		&& FMath::IsNearlyEqual(RepairStatus->RemainingCapacityFactor, 0.5));
	Session.AdvanceHours(Map, Forces, Politics, Logistics, 2.0);
	Restoration = Session.FindRestorationTask(TEXT("restoration-task:test:m6:link"));
	RepairStatus = Session.FindInfrastructureStatus(RepairLink->Id, true);
	TestTrue(TEXT("materialgestuetzte Reparatur schliesst mit voller Kapazitaet ab"), Restoration && RepairStatus
		&& Restoration->Status == EMilStrategicRestorationTaskStatus::Completed
		&& Restoration->CompletedWorkHours == 3
		&& RepairStatus->Condition == EMilInfrastructureCondition::Intact
		&& FMath::IsNearlyEqual(RepairStatus->RemainingCapacityFactor, 1.0)
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepot, Construction) == ConstructionOriginal - 600
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
			BlueDepot, SpareParts) == SparePartsBefore - 75);

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M6-Produktion und Reparatur sind streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, Errors));
	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("M6-Session wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestFalse(TEXT("Session dupliziert keine statischen Standortdefinitionen"),
		Json.Contains(TEXT("siteDefinitions")));
	TestFalse(TEXT("Session dupliziert keine statischen Produktionsrezepte"),
		Json.Contains(TEXT("productionRecipes")));
	TestTrue(FString::Printf(TEXT("M6-Session besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Logistics, Loaded, &Error));
	FMilWorldMapSession Broken = Session;
	if (!Broken.ProductionOrders.IsEmpty()) Broken.ProductionOrders[0].CompletedBatches = 99;
	Errors.Reset();
	TestFalse(TEXT("manipulierter Produktionsfortschritt wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Logistics, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapLogisticsPlannerTest,
	"MilSim.WorldMap.WK5.LogisticsUIAndDeterministicPlanner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapLogisticsPlannerTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FString Error;
	TArray<FString> Errors;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		|| !FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		|| !FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		|| !FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors))
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	TestTrue(TEXT("regionaler Slice fuer M7 initialisiert"),
		Session.InitializeRegionalPoliticalSlice(Map, Forces, Politics, &Error));
	Session.InitializeLogisticsFromPackage(Logistics);
	FMilWorldMapSession LegacyM6 = Session;
	LegacyM6.FormatVersion = 12;
	FString LegacyJson;
	FMilWorldMapSession Migrated;
	TestTrue(TEXT("Format-12-Spielstand wird erzeugt"), LegacyM6.ToJsonString(LegacyJson, &Error));
	TestTrue(FString::Printf(TEXT("Format 12 wird ohne erfundene KI-Entscheidungen migriert: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyJson, Map, Forces, Politics, Logistics, Migrated, &Error));
	const FMilStrategicActorState* MigratedBlue = Migrated.FindActorState(TEXT("actor:exercise:blue"));
	TestTrue(TEXT("M7-Migration erzeugt keine Planung und setzt naechsten Planzeitpunkt"),
		Migrated.FormatVersion == FMilWorldMapSession::LatestFormatVersion
		&& Migrated.LogisticsAIDecisions.IsEmpty() && MigratedBlue
		&& MigratedBlue->NextLogisticsPlanningAt == Migrated.CurrentTime);

	const FName BlueActor = TEXT("actor:exercise:blue");
	const FName BlueDepot = TEXT("stockpile:exercise:blue:central");
	const FName BlueSite = TEXT("logistics-site:exercise:blue:central");
	const FName DestinationFormation = TEXT("formation:exercise:blue:111-battalion");
	const FMilStrategicStockpileState* Depot = Session.FindStrategicStockpile(BlueDepot);
	const FMilStrategicFormation* Destination = Session.FindFormation(DestinationFormation);
	const FMilInfrastructureNode* DepotNode = Depot ? Map.FindNode(Depot->NodeId) : nullptr;
	const FMilWorldMapRegion* DepotRegion = DepotNode ? Map.FindRegion(DepotNode->RegionId) : nullptr;
	if (!Depot || !Destination || !DepotRegion || Depot->NodeId == Destination->CurrentNodeId)
	{
		AddError(TEXT("M7-Testquelle oder -ziel fehlt"));
		return true;
	}
	FMilStrategicAccessClause TransitClause;
	TransitClause.GrantingActorId = TEXT("actor:state:de");
	TransitClause.BeneficiaryActorId = BlueActor;
	TransitClause.AllowedDomains.Add(EMilStrategicDomain::Land);
	TransitClause.AllowedTransportModes.Add(EMilTransportMode::Road);
	TransitClause.Purpose = TEXT("WK5-M7 fiktiver Logistiktransit");
	TestTrue(TEXT("Transitvertrag fuer M7 wird aktiviert"), Session.ActivateDiplomaticAgreement(
		Map, Forces, Politics, BlueActor, EMilStrategicControlMode::Human,
		TEXT("agreement:fictional:blue-de-m7-transit"), TEXT("agreement-template:transit"),
		{BlueActor, TEXT("actor:state:de")}, {TransitClause}, FDateTime(),
		TEXT("Fiktiver Logistiktransit fuer WK5-M7"), &Error));
	TestTrue(TEXT("blauer Akteur wird fuer den Planertest auf AI gesetzt"), Session.SetActorControlMode(
		Forces, BlueActor, EMilStrategicControlMode::AI, TEXT("M7 deterministischer Planertest"), &Error));

	FMilWorldMapDocument RouteMap = Map;
	FMilTransportLink DirectLink;
	DirectLink.Id = TEXT("link:test:wk5-m7:direct");
	DirectLink.FromNodeId = Depot->NodeId;
	DirectLink.ToNodeId = Destination->CurrentNodeId;
	DirectLink.Mode = EMilTransportMode::Road;
	DirectLink.LengthKm = 60.0;
	DirectLink.SpeedKph = 60.0;
	DirectLink.Capacity = 100.0;
	DirectLink.CapacityClass = 4;
	DirectLink.SourceId = RouteMap.Sources[0].Id;
	DirectLink.SourceFeatureId = TEXT("wk5-m7-direct");
	RouteMap.TransportLinks.Add(DirectLink);
	FMilInfrastructureStatus& DirectStatus = Session.InfrastructureStates.AddDefaulted_GetRef();
	DirectStatus.ObjectId = DirectLink.Id;
	DirectStatus.bTransportLink = true;
	DirectStatus.Condition = EMilInfrastructureCondition::Intact;
	DirectStatus.ControllerStateId = DepotRegion->StateId;
	DirectStatus.RemainingCapacityFactor = 1.0;
	DirectStatus.ChangedAt = Session.CurrentTime;
	DirectStatus.Reason = TEXT("WK5-M7 synthetische Direktkante");

	FMilStrategicSupplyDemandState Demand;
	Demand.Id = TEXT("demand:test:m7:general-supply");
	Demand.FormationId = DestinationFormation;
	Demand.ResourceId = TEXT("resource:general-supply");
	Demand.RequiredQuantity = 1000;
	Demand.Priority = 0.9;
	Demand.SupplyLevel = EMilStrategicSupplyLevel::Critical;
	Demand.HoursOfSupply = 2.0;
	Demand.UpdatedAt = Session.CurrentTime;
	Session.SupplyDemands = {Demand};
	FMilStrategicLogisticsAIDecision FirstPlan;
	FMilStrategicLogisticsAIDecision RepeatedPlan;
	TestTrue(FString::Printf(TEXT("Logistik-KI plant gepruefte Lieferung: %s"), *Error),
		Session.PlanLogisticsAIDecision(RouteMap, Forces, Politics, Logistics,
			BlueActor, 73, FirstPlan, &Error));
	TestTrue(TEXT("identischer Zustand erzeugt identische Entscheidung und Faktoren"),
		Session.PlanLogisticsAIDecision(RouteMap, Forces, Politics, Logistics,
			BlueActor, 73, RepeatedPlan, &Error)
		&& FirstPlan.Type == EMilStrategicLogisticsAIDecisionType::SupplyOrder
		&& FirstPlan.Type == RepeatedPlan.Type && FirstPlan.DemandId == RepeatedPlan.DemandId
		&& FirstPlan.SourceStockpileId == RepeatedPlan.SourceStockpileId
		&& FirstPlan.DestinationFormationId == RepeatedPlan.DestinationFormationId
		&& FirstPlan.Quantity == RepeatedPlan.Quantity
		&& FMath::IsNearlyEqual(FirstPlan.Score, RepeatedPlan.Score)
		&& FirstPlan.Factors.Num() == RepeatedPlan.Factors.Num());
	TestTrue(TEXT("Entscheidung erklaert alle benannten M7-Faktoren"),
		FirstPlan.Factors.ContainsByPredicate([](const FMilStrategicLogisticsAIFactor& Factor)
		{ return Factor.Id == TEXT("criticality"); })
		&& FirstPlan.Factors.ContainsByPredicate([](const FMilStrategicLogisticsAIFactor& Factor)
		{ return Factor.Id == TEXT("target_priority"); })
		&& FirstPlan.Factors.ContainsByPredicate([](const FMilStrategicLogisticsAIFactor& Factor)
		{ return Factor.Id == TEXT("endurance"); })
		&& FirstPlan.Factors.ContainsByPredicate([](const FMilStrategicLogisticsAIFactor& Factor)
		{ return Factor.Id == TEXT("availability"); })
		&& FirstPlan.Factors.ContainsByPredicate([](const FMilStrategicLogisticsAIFactor& Factor)
		{ return Factor.Id == TEXT("eta"); })
		&& FirstPlan.Factors.ContainsByPredicate([](const FMilStrategicLogisticsAIFactor& Factor)
		{ return Factor.Id == TEXT("route_safety"); }));

	FMilWorldMapSession HumanSession = Session;
	TestTrue(TEXT("Testkopie wird auf Human gesetzt"), HumanSession.SetActorControlMode(
		Forces, BlueActor, EMilStrategicControlMode::Human, TEXT("M7 Nicht-AI-Abnahme"), &Error));
	FMilStrategicLogisticsAIDecision RejectedHumanPlan;
	TestFalse(TEXT("Planer bearbeitet keinen menschlich gesteuerten Akteur"),
		HumanSession.PlanLogisticsAIDecision(RouteMap, Forces, Politics, Logistics,
			BlueActor, 73, RejectedHumanPlan, &Error));

	FMilWorldMapDocument NoRouteMap = RouteMap;
	NoRouteMap.TransportLinks.Reset();
	FMilStrategicLogisticsAIDecision NoRoutePlan;
	TestTrue(TEXT("nicht erfuellbarer Bedarf wird als erklaerte Nichtaktion persistierbar"),
		Session.PlanLogisticsAIDecision(NoRouteMap, Forces, Politics, Logistics,
			BlueActor, 73, NoRoutePlan, &Error)
		&& NoRoutePlan.Type == EMilStrategicLogisticsAIDecisionType::NoAction
		&& !NoRoutePlan.bExecutable && !NoRoutePlan.FailureReason.IsEmpty());

	FMilWorldMapSession ProductionSession = Session;
	Demand.Id = TEXT("demand:test:m7:medical");
	Demand.ResourceId = TEXT("resource:medical");
	ProductionSession.SupplyDemands = {Demand};
	TestTrue(TEXT("medizinischer Depotbestand wird fuer Produktionskandidat geleert"),
		ProductionSession.CorrectResourceAmount(Forces, Logistics, BlueActor,
			EMilStrategicControlMode::AI, EMilStrategicResourceContainerType::Stockpile,
			BlueDepot, Demand.ResourceId, 0, TEXT("M7 Produktionsplanertest"), &Error));
	FMilStrategicLogisticsAIDecision ProductionPlan;
	TestTrue(TEXT("Planer waehlt bei fehlendem Ausgangsbestand dasselbe Produktionskommando"),
		ProductionSession.PlanLogisticsAIDecision(RouteMap, Forces, Politics, Logistics,
			BlueActor, 73, ProductionPlan, &Error)
		&& ProductionPlan.Type == EMilStrategicLogisticsAIDecisionType::ProductionOrder
		&& ProductionPlan.SiteId == BlueSite
		&& ProductionPlan.RecipeId == TEXT("production-recipe:exercise:medical-kits"));

	FMilWorldMapSession RestorationSession = Session;
	RestorationSession.SupplyDemands.Reset();
	TestTrue(TEXT("Planertestkante wird kontrolliert beschaedigt"), RestorationSession.SetInfrastructureCondition(
		RouteMap, DirectLink.Id, true, EMilInfrastructureCondition::Restricted, 0.25, 4.0,
		TEXT("M7 Reparaturplanertest"), DepotRegion->StateId));
	FMilStrategicLogisticsAIDecision RestorationPlan;
	TestTrue(TEXT("Planer waehlt materialgedeckte Reparatur ueber dieselbe Befehlsgrenze"),
		RestorationSession.PlanLogisticsAIDecision(RouteMap, Forces, Politics, Logistics,
			BlueActor, 73, RestorationPlan, &Error)
		&& RestorationPlan.Type == EMilStrategicLogisticsAIDecisionType::RestorationTask
		&& RestorationPlan.InfrastructureObjectId == DirectLink.Id
		&& RestorationPlan.SiteId == BlueSite);

	const int32 Executed = Session.RunLogisticsAI(RouteMap, Forces, Politics, Logistics, 73, 12);
	const FMilStrategicLogisticsAIDecision* ExecutedBlue = Session.LogisticsAIDecisions.FindByPredicate(
		[BlueActor](const FMilStrategicLogisticsAIDecision& Decision) { return Decision.ActorId == BlueActor; });
	TestTrue(TEXT("Ausfuehrung persistiert Planung und nutzt CreateSupplyOrder"), Executed >= 1
		&& ExecutedBlue && ExecutedBlue->bExecuted
		&& Session.SupplyOrders.ContainsByPredicate([BlueActor](const FMilStrategicSupplyOrder& Order)
		{ return Order.ActorId == BlueActor && Order.Id.ToString().StartsWith(TEXT("supply-order:ai:")); }));
	Session.RefreshSupplyDemands(Logistics);
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M7-Planung, Ausfuehrung und Layoutzustand sind streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(RouteMap, Forces, Politics, Logistics, Errors));
	FString Json;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("M7-Session wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M7-Session besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, RouteMap, Forces, Politics, Logistics, Loaded, &Error));
	FMilWorldMapSession Broken = Session;
	if (!Broken.LogisticsAIDecisions.IsEmpty())
	{
		const FMilStrategicLogisticsAIFactor DuplicateFactor = Broken.LogisticsAIDecisions[0].Factors[0];
		Broken.LogisticsAIDecisions[0].Factors.Add(DuplicateFactor);
	}
	Errors.Reset();
	TestFalse(TEXT("doppelter KI-Faktor wird abgelehnt"),
		Broken.Validate(RouteMap, Forces, Politics, Logistics, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapRegionalLogisticsSliceTest,
	"MilSim.WorldMap.WK5.RegionalLogisticsSlice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapRegionalLogisticsSliceTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FString Error;
	TArray<FString> Errors;
	const double LoadStart = FPlatformTime::Seconds();
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors);
	const double LoadMs = (FPlatformTime::Seconds() - LoadStart) * 1000.0;
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	AddInfo(FString::Printf(TEXT("WK5-M8 vier Pakete laden/validieren: %.3f ms"), LoadMs));
	TestTrue(FString::Printf(TEXT("vier Pakete bleiben unter 1 s: %.3f ms"), LoadMs), LoadMs < 1000.0);

	FMilWorldMapSession Slice;
	if (!Slice.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(FString::Printf(TEXT("regionaler Logistik-Slice konnte nicht initialisiert werden: %s"), *Error));
		return true;
	}
	TestTrue(TEXT("regionaler Logistik-Slice initialisiert"), true);
	TestEqual(TEXT("Slice besitzt zwoelf Akteure"), Slice.ActorStates.Num(), 12);
	TestEqual(TEXT("Slice besitzt 50 Formationen"), Slice.Formations.Num(), 50);
	TestEqual(TEXT("Slice besitzt zwei fiktive Zentrallager"), Slice.StrategicStockpiles.Num(), 2);
	TestTrue(TEXT("Bedienfluss verbindet Lieferung, Produktion, Reparatur und Stoerung"),
		Slice.SupplyOrders.Num() == 1 && Slice.Shipments.Num() == 1
		&& Slice.ProductionOrders.Num() == 1 && Slice.RestorationTasks.Num() == 1
		&& Slice.LogisticsDisruptions.Num() == 1);
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M8-Ausgangsslice ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))), Slice.Validate(Map, Forces, Politics, Logistics, Errors));
	FMilWorldMapSession LegacyM7 = Slice;
	LegacyM7.FormatVersion = 13;
	for (FMilInfrastructureStatus& Status : LegacyM7.InfrastructureStates)
		if (Status.bTransportLink) Status.ControllerStateId = NAME_None;
	FString LegacyJson;
	FMilWorldMapSession MigratedM8;
	TestTrue(TEXT("Format-13-Spielstand wird erzeugt"), LegacyM7.ToJsonString(LegacyJson, &Error));
	TestTrue(FString::Printf(TEXT("Format 13 ergaenzt reale Kantenkontrolle verlustfrei: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyJson, Map, Forces, Politics,
			Logistics, MigratedM8, &Error));
	const FName MigratedRouteLinkId = Slice.Shipments[0].RouteLegs[0].LinkId;
	const FMilInfrastructureStatus* MigratedRouteStatus =
		MigratedM8.FindInfrastructureStatus(MigratedRouteLinkId, true);
	TestTrue(TEXT("M8-Migration bindet Verkehrsverbindungen an den Staat des Startknotens"),
		MigratedRouteStatus && !MigratedRouteStatus->ControllerStateId.IsNone());
	FString LegacyObjectJson;
	FMilWorldMapSession MigratedObjectHistory;
	TestTrue(TEXT("alte objektbasierte Buchungshistorie wird erzeugt"),
		FJsonObjectConverter::UStructToJsonObjectString(
			LegacyM7, LegacyObjectJson, 0, 0, 0, nullptr, false));
	TestTrue(FString::Printf(TEXT("objektbasierte Format-13-Historie bleibt ladbar: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyObjectJson, Map, Forces, Politics,
			Logistics, MigratedObjectHistory, &Error));
	TestEqual(TEXT("alte Buchungen bleiben bei kompakter Migration erhalten"),
		MigratedObjectHistory.ResourceTransactions.Num(), LegacyM7.ResourceTransactions.Num());

	const FName InitialShipmentId = Slice.Shipments[0].Id;
	const FMilStrategicStockpileState* Source = Slice.FindStrategicStockpile(
		TEXT("stockpile:exercise:blue:central"));
	const FMilStrategicFormation* Destination = Slice.FindFormation(Slice.SupplyOrders[0].DestinationId);
	FMilStrategicLogisticsRouteRequest RouteRequest;
	RouteRequest.RequestId = TEXT("route:test:wk5-m8:budget");
	RouteRequest.ActorId = TEXT("actor:exercise:blue");
	RouteRequest.FromNodeId = Source ? Source->NodeId : NAME_None;
	RouteRequest.ToNodeId = Destination ? Destination->CurrentNodeId : NAME_None;
	RouteRequest.AllowedModes = {EMilTransportMode::Road, EMilTransportMode::Rail,
		EMilTransportMode::Water, EMilTransportMode::Air};
	RouteRequest.CargoKilograms = 1;
	RouteRequest.CargoCubicMeters = 1;
	RouteRequest.DepartureTime = Slice.CurrentTime + FTimespan::FromHours(24.0);
	RouteRequest.MaximumTransfers = 2;
	RouteRequest.Priority = 0.5;
	RouteRequest.RequestedAt = Slice.CurrentTime;
	FMilStrategicLogisticsRouteResult Route;
	const double RouteStart = FPlatformTime::Seconds();
	const bool bRoute = Slice.PlanLogisticsRoute(Map, Forces, Politics, Logistics,
		RouteRequest, Route, &Error);
	const double RouteMs = (FPlatformTime::Seconds() - RouteStart) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK5-M8 regionale Logistikroute: %.4f ms"), RouteMs));
	TestTrue(FString::Printf(TEXT("regionale Route wird gefunden: %s"), *Error), bRoute);
	TestTrue(FString::Printf(TEXT("regionale Route bleibt unter 5 ms: %.4f ms"), RouteMs), RouteMs < 5.0);

	const int32 ViewIterations = 1000;
	volatile int32 ViewChecksum = 0;
	const double ViewStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < ViewIterations; ++Iteration)
	{
		for (const FMilStrategicFormationSupplyState& Supply : Slice.FormationSupplyStates)
			ViewChecksum += static_cast<int32>(Supply.SupplyLevel);
		for (const FMilStrategicShipmentState& Shipment : Slice.Shipments)
			ViewChecksum += Shipment.RouteLegs.Num();
		for (const FMilStrategicCapacityReservation& Reservation : Slice.CapacityReservations)
			ViewChecksum += Reservation.bActive ? 1 : 0;
		for (const FMilStrategicLogisticsDisruption& Disruption : Slice.LogisticsDisruptions)
			ViewChecksum += Disruption.bActive ? 1 : 0;
		ViewChecksum += Logistics.SiteDefinitions.Num();
	}
	const double ViewMs = (FPlatformTime::Seconds() - ViewStart) * 1000.0 / ViewIterations;
	AddInfo(FString::Printf(TEXT("WK5-M8 UI-/Overlayableitung: %.4f ms"), ViewMs));
	TestTrue(FString::Printf(TEXT("UI-/Overlayableitung bleibt unter 4 ms: %.4f ms"), ViewMs), ViewMs < 4.0);

	FMilWorldMapSession Planning = Slice;
	for (FMilStrategicActorState& State : Planning.ActorStates)
	{
		State.ControlMode = EMilStrategicControlMode::AI;
		State.NextLogisticsPlanningAt = Planning.CurrentTime;
	}
	const int32 PlanningIterations = 50;
	const double PlanningStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < PlanningIterations; ++Iteration)
	{
		Planning.RefreshSupplyDemands(Logistics);
		for (const FMilStrategicActorState& State : Planning.ActorStates)
		{
			FMilStrategicLogisticsAIDecision Decision;
			Planning.PlanLogisticsAIDecision(Map, Forces, Politics, Logistics,
				State.ActorId, 73, Decision, &Error);
		}
	}
	const double PlanningMs = (FPlatformTime::Seconds() - PlanningStart) * 1000.0 / PlanningIterations;
	AddInfo(FString::Printf(TEXT("WK5-M8 Planung fuer 50 Formationen: %.4f ms"), PlanningMs));
	TestTrue(FString::Printf(TEXT("Planung bleibt unter 20 ms je Stunde: %.4f ms"), PlanningMs),
		PlanningMs < 20.0);

	const FName DestinationId = Slice.SupplyOrders[0].DestinationId;
	const int64 DestinationBefore = Slice.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, DestinationId,
		TEXT("resource:general-supply"));
	Slice.AdvanceHours(Map, Forces, Politics, Logistics, 168.0);
	const FMilStrategicShipmentState* Delivered = Slice.FindShipment(InitialShipmentId);
	const int64 DestinationAfter = Slice.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, DestinationId,
		TEXT("resource:general-supply"));
	TestTrue(TEXT("End-to-End-Lieferung erreicht den Zielverband"), Delivered
		&& Delivered->Status == EMilStrategicShipmentStatus::Delivered
		&& DestinationAfter > DestinationBefore);
	TestTrue(TEXT("Regionalproduktion wird abgeschlossen"),
		Slice.ProductionOrders[0].Status == EMilStrategicProductionOrderStatus::Completed);
	TestTrue(TEXT("Infrastruktur wird materialgebunden wiederhergestellt"),
		Slice.RestorationTasks[0].Status == EMilStrategicRestorationTaskStatus::Completed);
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("fortgeschrittener M8-Slice bleibt streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))), Slice.Validate(Map, Forces, Politics, Logistics, Errors));
	FString SliceJson;
	FMilWorldMapSession LoadedSlice;
	TestTrue(TEXT("M8-Slice wird serialisiert"), Slice.ToJsonString(SliceJson, &Error));
	TestTrue(FString::Printf(TEXT("M8-Slice besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(SliceJson, Map, Forces, Politics,
			Logistics, LoadedSlice, &Error));

	FMilWorldMapSession Scale = Slice;
	while (Scale.Formations.Num() < 500)
	{
		FMilStrategicFormation Copy = Scale.Formations[Scale.Formations.Num() % Slice.Formations.Num()];
		Copy.Id = FName(*FString::Printf(TEXT("formation:stress:%04d"), Scale.Formations.Num()));
		Scale.Formations.Add(MoveTemp(Copy));
	}
	while (Scale.StrategicStockpiles.Num() < 1000)
	{
		FMilStrategicStockpileState Copy = Scale.StrategicStockpiles[0];
		Copy.Id = FName(*FString::Printf(TEXT("stockpile:stress:%04d"), Scale.StrategicStockpiles.Num()));
		Scale.StrategicStockpiles.Add(MoveTemp(Copy));
	}
	const FMilStrategicSupplyOrder OrderTemplate = Slice.SupplyOrders[0];
	FMilStrategicShipmentState ShipmentTemplate = Slice.Shipments[0];
	ShipmentTemplate.Status = EMilStrategicShipmentStatus::InTransit;
	ShipmentTemplate.CurrentLegIndex = 0;
	ShipmentTemplate.LegProgressHours = 0.0;
	ShipmentTemplate.RouteLegs[0].TravelHours = 10000.0;
	Scale.SupplyOrders.Reset(5000);
	Scale.Shipments.Reset(5000);
	Scale.LogisticsDisruptions.Reset();
	for (int32 Index = 0; Index < 5000; ++Index)
	{
		FMilStrategicSupplyOrder Order = OrderTemplate;
		Order.Id = FName(*FString::Printf(TEXT("supply-order:stress:%04d"), Index));
		Order.ShipmentId = FName(*FString::Printf(TEXT("shipment:stress:%04d"), Index));
		Order.Status = EMilStrategicSupplyOrderStatus::InTransit;
		Scale.SupplyOrders.Add(MoveTemp(Order));
		FMilStrategicShipmentState Shipment = ShipmentTemplate;
		Shipment.Id = FName(*FString::Printf(TEXT("shipment:stress:%04d"), Index));
		Shipment.OrderId = FName(*FString::Printf(TEXT("supply-order:stress:%04d"), Index));
		Scale.Shipments.Add(MoveTemp(Shipment));
	}
	const double ScaleStart = FPlatformTime::Seconds();
	Scale.AdvanceShipments(Map, Forces, Politics, Logistics, 1.0);
	const double ScaleMs = (FPlatformTime::Seconds() - ScaleStart) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK5-M8 500 Formationen, 1000 Lager, 5000 Transporte: %.3f ms"), ScaleMs));
	TestTrue(FString::Printf(TEXT("5000er Transportstunde bleibt unter 50 ms: %.3f ms"), ScaleMs),
		ScaleMs < 50.0);

	FMilWorldMapSession Persistence = LoadedSlice;
	const FMilStrategicActorState* BlueState = Persistence.FindActorState(TEXT("actor:exercise:blue"));
	for (int32 Index = 0; Index < 10000; ++Index)
	{
		const int64 Quantity = 250000 + (Index % 2);
		if (!Persistence.CorrectResourceAmount(Forces, Logistics, TEXT("actor:exercise:blue"),
			BlueState ? BlueState->ControlMode : EMilStrategicControlMode::Human,
			EMilStrategicResourceContainerType::Stockpile,
			TEXT("stockpile:exercise:blue:central"), TEXT("resource:medical"), Quantity,
			TEXT("WK5-M8 10000er Persistenzlast"), &Error))
		{
			AddError(FString::Printf(TEXT("Persistenzbuchung %d fehlgeschlagen: %s"), Index, *Error));
			return true;
		}
	}
	const double PersistenceStart = FPlatformTime::Seconds();
	FString Json;
	FMilWorldMapSession PersistenceLoaded;
	const bool bRoundTrip = Persistence.ToJsonString(Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics,
			Logistics, PersistenceLoaded, &Error);
	const double PersistenceMs = (FPlatformTime::Seconds() - PersistenceStart) * 1000.0;
	const double JsonMb = Json.Len() / (1024.0 * 1024.0);
	AddInfo(FString::Printf(TEXT("WK5-M8 10000 Buchungen Roundtrip: %.3f ms, %.2f MB JSON"),
		PersistenceMs, JsonMb));
	TestTrue(FString::Printf(TEXT("10000er Logistikzustand besteht Roundtrip: %s"), *Error), bRoundTrip);
	TestTrue(FString::Printf(TEXT("10000er Roundtrip bleibt unter 1 s: %.3f ms"), PersistenceMs),
		PersistenceMs < 1000.0);
	TestTrue(FString::Printf(TEXT("10000er Session bleibt unter 15 MB: %.2f MB"), JsonMb), JsonMb < 15.0);
	TestFalse(TEXT("Session dupliziert keine Ressourcendefinitionen"), Json.Contains(TEXT("resourceDefinitions")));
	TestFalse(TEXT("Session dupliziert keine Standortdefinitionen"), Json.Contains(TEXT("siteDefinitions")));
	TestFalse(TEXT("Session dupliziert keine Produktionsrezepte"), Json.Contains(TEXT("productionRecipes")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapUnitValuesPackageTest,
	"MilSim.WorldMap.WK6.UnitValuesPackageAndMigration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapUnitValuesPackageTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("Einheitenwertepaket besitzt Format 1"), UnitValues.FormatVersion,
		FMilStrategicUnitValuesPackage::LatestFormatVersion);
	TestEqual(TEXT("Einheitenwertepaket bindet die Logistikrevision"), UnitValues.LogisticsPackageId,
		Logistics.PackageId);
	TestEqual(TEXT("M1-Paket besitzt eine klar fiktive Quelle"), UnitValues.Sources.Num(), 1);

	FString PackageJson;
	FMilStrategicUnitValuesPackage RoundTrip;
	TestTrue(TEXT("Einheitenwertepaket wird serialisiert"), UnitValues.ToJsonString(PackageJson, &Error));
	TestTrue(TEXT("Einheitenwertepaket besteht validierten Roundtrip"),
		FMilStrategicUnitValuesPackage::FromJsonString(
			PackageJson, Map, Forces, Logistics, RoundTrip, Errors));
	FMilStrategicUnitValuesPackage Broken = UnitValues;
	Broken.MapPackageId = TEXT("package:missing");
	const FMilWorldMapSource DuplicateSource = Broken.Sources[0];
	Broken.Sources.Add(DuplicateSource);
	Errors.Reset();
	TestFalse(TEXT("inkompatibles Paket und doppelte Quelle werden abgelehnt"),
		Broken.Validate(Map, Forces, Logistics, Errors));
	TestTrue(TEXT("Paketvalidator sammelt mehrere Fehler"), Errors.Num() >= 2);

	TSet<FName> SourceIds = {UnitValues.Sources[0].Id};
	FMilStrategicFactMetadata UnknownFact;
	UnknownFact.SourceId = UnitValues.Sources[0].Id;
	UnknownFact.AsOfDate = TEXT("2022-01-01");
	TestTrue(TEXT("unbekannter Fakt ohne erfundene Zahl ist gueltig"), UnknownFact.Validate(SourceIds, &Error));
	UnknownFact.BestEstimate = 1.0;
	TestFalse(TEXT("unbekannter Fakt darf keine Zahl tragen"), UnknownFact.Validate(SourceIds, &Error));
	FMilStrategicFactMetadata DerivedFact;
	DerivedFact.SourceId = UnitValues.Sources[0].Id;
	DerivedFact.AsOfDate = TEXT("2022-01-01");
	DerivedFact.DataQuality = EMilStrategicDataQuality::Derived;
	DerivedFact.bValueKnown = true;
	DerivedFact.Minimum = 1.0;
	DerivedFact.BestEstimate = 2.0;
	DerivedFact.Maximum = 3.0;
	TestFalse(TEXT("abgeleiteter Fakt braucht eine Herleitungsnotiz"),
		DerivedFact.Validate(SourceIds, &Error));

	FMilWorldMapSession Legacy;
	if (!Legacy.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(FString::Printf(TEXT("Format-14-Ausgangsslice fehlt: %s"), *Error));
		return true;
	}
	Legacy.FormatVersion = 14;
	Legacy.UnitValuesPackageId = NAME_None;
	Legacy.UnitValuesPackageRevision.Reset();
	FString LegacyJson;
	FMilWorldMapSession Migrated;
	TestTrue(TEXT("Format-14-Spielstand wird erzeugt"), Legacy.ToJsonString(LegacyJson, &Error));
	TestTrue(FString::Printf(TEXT("Format 14 migriert mit Einheitenwertebindung: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyJson, Map, Forces, Politics,
			Logistics, UnitValues, Migrated, &Error));
	TestTrue(TEXT("Format-15-Session bindet nur ID und Revision des statischen Pakets"),
		Migrated.FormatVersion == FMilWorldMapSession::LatestFormatVersion
		&& Migrated.UnitValuesPackageId == UnitValues.PackageId
		&& Migrated.UnitValuesPackageRevision == UnitValues.PackageRevision);
	const FMilStrategicFormation& MigratedFormation = Migrated.Formations[0];
	const FMilStrategicFormationPersonnelSeed* MigratedPersonnelSeed =
		UnitValues.FormationPersonnelSeeds.FindByPredicate([&MigratedFormation](const auto& Seed)
		{
			return Seed.FormationId == MigratedFormation.Id;
		});
	const FMilStrategicFormationEquipmentSeed* MigratedEquipmentSeed =
		UnitValues.FormationEquipmentSeeds.FindByPredicate([&MigratedFormation](const auto& Seed)
		{
			return Seed.FormationId == MigratedFormation.Id;
		});
	TestTrue(TEXT("Migration materialisiert ausschließlich ausdrückliche M8-Seeds"),
		MigratedPersonnelSeed && MigratedEquipmentSeed
		&& MigratedFormation.Condition.PersonnelCategories.Num() == MigratedPersonnelSeed->Categories.Num()
		&& MigratedFormation.Condition.EquipmentSystems.Num() == MigratedEquipmentSeed->Systems.Num());
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("Format-15-Session ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Migrated.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	FString SessionJson;
	TestTrue(TEXT("Format-15-Session wird serialisiert"), Migrated.ToJsonString(SessionJson, &Error));
	TestFalse(TEXT("Session dupliziert keine Einheitenwertequellen"),
		SessionJson.Contains(TEXT("\"sources\":")));
	TestFalse(TEXT("Session dupliziert keine statischen Einheitenwertedefinitionen"),
		SessionJson.Contains(TEXT("personnelCategoryDefinitions")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapPersonnelAndHierarchyTest,
	"MilSim.WorldMap.WK6.PersonnelAndHierarchy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapPersonnelAndHierarchyTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("sechs strategische Personalkategorien"),
		UnitValues.PersonnelCategoryDefinitions.Num(), 6);
	TestEqual(TEXT("fuenfzig ausdrueckliche fiktive Personal-Seeds"),
		UnitValues.FormationPersonnelSeeds.Num(), 50);

	FMilWorldMapSession M1Session;
	if (!M1Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(FString::Printf(TEXT("M1-Ausgangssession fehlt: %s"), *Error));
		return true;
	}
	M1Session.UnitValuesPackageId = UnitValues.PackageId;
	M1Session.UnitValuesPackageRevision = TEXT("wk6-m1-6b13db7343fa");
	for (FMilStrategicFormation& Formation : M1Session.Formations)
		Formation.Condition.PersonnelCategories.Reset();
	M1Session.PersonnelChanges.Reset();
	FString M1Json;
	FMilWorldMapSession Session;
	TestTrue(TEXT("WK6-M1-Session wird serialisiert"), M1Session.ToJsonString(M1Json, &Error));
	TestTrue(FString::Printf(TEXT("kompatible M1-Paketrevision wird auf M2 angehoben: %s"), *Error),
		FMilWorldMapSession::FromJsonString(M1Json, Map, Forces, Politics,
			Logistics, UnitValues, Session, &Error));
	TestEqual(TEXT("M2 bindet die aktuelle Einheitenwerterevision"),
		Session.UnitValuesPackageRevision, UnitValues.PackageRevision);

	const FName BattalionId(TEXT("formation:exercise:blue:111-battalion"));
	const FName CombatId(TEXT("personnel-category:combat"));
	const FMilStrategicPersonnelCategoryState* Initial =
		Session.FindPersonnelCategoryState(BattalionId, CombatId);
	TestTrue(TEXT("expliziter Seed materialisiert bekannten Personalzustand"), Initial
		&& Initial->bKnown && Initial->Authorized == 500 && Initial->Assigned == 460
		&& Initial->Deployable == 420 && Initial->Revision == 1);
	const FMilStrategicFormation* RegionalFormation = Session.FindFormation(
		TEXT("formation:exercise:blue:121-battalion"));
	TestTrue(TEXT("M8-Regionalslice materialisiert Personal für jeden Verband"), RegionalFormation
		&& RegionalFormation->Condition.PersonnelCategories.Num() == 6
		&& RegionalFormation->Condition.Personnel.bKnown);

	const FMilStrategicActorState* Blue = Session.FindActorState(TEXT("actor:exercise:blue"));
	if (!Initial || !Blue)
	{
		AddError(TEXT("Personalzustand oder blauer Akteur fehlt"));
		return true;
	}
	FMilStrategicPersonnelCategoryState Desired = *Initial;
	Desired.Assigned -= 1;
	Desired.Deployable -= 1;
	TestTrue(FString::Printf(TEXT("autorisierte Personalaenderung wird angewendet: %s"), *Error),
		Session.UpdatePersonnelCategory(Forces, UnitValues, TEXT("actor:exercise:blue"),
			Blue->ControlMode, BattalionId, Desired, 1, TEXT("Fiktiver M2-Ausfall"), &Error));
	const FMilStrategicPersonnelCategoryState* Updated =
		Session.FindPersonnelCategoryState(BattalionId, CombatId);
	TestTrue(TEXT("Personalaenderung ist revisioniert und rekonstruierbar"), Updated
		&& Updated->Assigned == 459 && Updated->Deployable == 419 && Updated->Revision == 2
		&& Session.PersonnelChanges.Num() == 1
		&& Session.PersonnelChanges[0].PreviousState.Assigned == 460
		&& Session.PersonnelChanges[0].NewState.Assigned == 459);
	TestFalse(TEXT("veraltete erwartete Revision wird abgewiesen"),
		Session.UpdatePersonnelCategory(Forces, UnitValues, TEXT("actor:exercise:blue"),
			Blue->ControlMode, BattalionId, Desired, 1, TEXT("Veraltete Wiederholung"), &Error));
	FMilStrategicPersonnelCategoryState Invalid = *Updated;
	Invalid.Assigned = Invalid.Authorized + 1;
	TestFalse(TEXT("inkonsistente Personalzaehler werden abgewiesen"),
		Session.UpdatePersonnelCategory(Forces, UnitValues, TEXT("actor:exercise:blue"),
			Blue->ControlMode, BattalionId, Invalid, 2, TEXT("Ungueltiger Testwert"), &Error));
	TestEqual(TEXT("abgewiesene Anforderungen erzeugen keine Historie"), Session.PersonnelChanges.Num(), 1);

	const FMilStrategicPersonnelAggregate BrigadeOnly = Session.BuildPersonnelAggregate(Forces, UnitValues,
		TEXT("formation:exercise:blue:11-brigade"),
		EMilStrategicPersonnelAggregationMode::SelectedOnly);
	const FMilStrategicPersonnelCategoryState* BrigadeCombat = BrigadeOnly.Categories.FindByPredicate(
		[CombatId](const FMilStrategicPersonnelCategoryState& State) { return State.CategoryId == CombatId; });
	TestTrue(TEXT("ausgewaehlter Brigadezustand bleibt separat"), BrigadeCombat
		&& BrigadeOnly.IncludedFormationCount == 1 && BrigadeCombat->Authorized == 1400);
	const FMilStrategicPersonnelAggregate Leaves = Session.BuildPersonnelAggregate(Forces, UnitValues,
		TEXT("formation:exercise:blue:11-brigade"),
		EMilStrategicPersonnelAggregationMode::LeafDescendants);
	const FMilStrategicPersonnelCategoryState* LeafCombat = Leaves.Categories.FindByPredicate(
		[CombatId](const FMilStrategicPersonnelCategoryState& State) { return State.CategoryId == CombatId; });
	int32 ExpectedLeafCount = 0;
	int32 ExpectedLeafAuthorized = 0;
	int32 ExpectedLeafAssigned = 0;
	for (const FMilStrategicFormation& Formation : Session.Formations)
	{
		const FMilStrategicFormationDefinition* Definition = Forces.FindFormation(Formation.FormationDefinitionId);
		if (!Definition || Definition->ParentFormationId != TEXT("formation:exercise:blue:11-brigade")) continue;
		++ExpectedLeafCount;
		if (const FMilStrategicPersonnelCategoryState* State =
			Formation.Condition.PersonnelCategories.FindByPredicate(
				[CombatId](const auto& Candidate) { return Candidate.CategoryId == CombatId; }))
		{
			ExpectedLeafAuthorized += State->Authorized;
			ExpectedLeafAssigned += State->Assigned;
		}
	}
	TestTrue(TEXT("Blattaggregation zaehlt Brigade nicht zusaetzlich zu Bataillonen"), LeafCombat
		&& Leaves.IncludedFormationCount == ExpectedLeafCount
		&& LeafCombat->Authorized == ExpectedLeafAuthorized
		&& LeafCombat->Assigned == ExpectedLeafAssigned && !Leaves.bComplete);

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M2-Personalzustand ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	FString Json;
	FMilWorldMapSession RoundTrip;
	TestTrue(TEXT("M2-Personalzustand wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M2-Personalzustand besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics,
			Logistics, UnitValues, RoundTrip, &Error));
	TestEqual(TEXT("Personalhistorie bleibt im Roundtrip erhalten"), RoundTrip.PersonnelChanges.Num(), 1);

	FMilWorldMapSession Broken = Session;
	Broken.PersonnelChanges[0].NewState.Assigned += 1;
	Errors.Reset();
	TestFalse(TEXT("manipulierte Personalhistorie wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapEquipmentSystemsTest,
	"MilSim.WorldMap.WK6.EquipmentSystems",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapEquipmentSystemsTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("sieben strategische Ausruestungskategorien"),
		UnitValues.EquipmentCategoryDefinitions.Num(), 7);
	TestEqual(TEXT("acht fiktive Systemvarianten"), UnitValues.EquipmentSystemDefinitions.Num(), 8);
	TestEqual(TEXT("fuenfzig ausdrueckliche Ausruestungs-Seeds"), UnitValues.FormationEquipmentSeeds.Num(), 50);
	const FMilStrategicEquipmentSystemDefinition* TankDefinition =
		UnitValues.FindEquipmentSystem(TEXT("equipment-system:exercise:blue-tank-a"));
	TestTrue(TEXT("Systemvariante bindet Kategorie, Ersatzressource und Besatzungsbedarf"), TankDefinition
		&& TankDefinition->CategoryId == TEXT("equipment-category:main-battle-tank")
		&& TankDefinition->ReplacementResourceId == TEXT("resource:equipment:general")
		&& TankDefinition->CrewRequired == 4
		&& TankDefinition->DataQuality == EMilStrategicDataQuality::Fictional);

	FMilStrategicUnitValuesPackage BrokenPackage = UnitValues;
	BrokenPackage.EquipmentSystemDefinitions[0].CategoryId = TEXT("equipment-category:missing");
	BrokenPackage.FormationEquipmentSeeds[0].Systems[0].SystemId = TEXT("equipment-system:missing");
	Errors.Reset();
	TestFalse(TEXT("unbekannte Kategorie und Systemvariante werden abgelehnt"),
		BrokenPackage.Validate(Map, Forces, Logistics, Errors));
	TestTrue(TEXT("Ausruestungsvalidator sammelt mehrere Fehler"), Errors.Num() >= 2);

	FMilWorldMapSession M2Session;
	if (!M2Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(FString::Printf(TEXT("M2-Ausgangssession fehlt: %s"), *Error));
		return true;
	}
	M2Session.InitializePersonnelFromPackage(UnitValues);
	M2Session.UnitValuesPackageRevision = TEXT("wk6-m2-53d1c9a6e802");
	for (FMilStrategicFormation& Formation : M2Session.Formations)
	{
		Formation.Condition.EquipmentSystems.Reset();
		Formation.Condition.Equipment.Reset();
	}
	M2Session.EquipmentChanges.Reset();
	FString M2Json;
	FMilWorldMapSession Session;
	TestTrue(TEXT("WK6-M2-Session wird serialisiert"), M2Session.ToJsonString(M2Json, &Error));
	TestTrue(FString::Printf(TEXT("kompatible M2-Paketrevision wird auf M3 angehoben: %s"), *Error),
		FMilWorldMapSession::FromJsonString(M2Json, Map, Forces, Politics,
			Logistics, UnitValues, Session, &Error));
	TestEqual(TEXT("M3 bindet die aktuelle Einheitenwerterevision"),
		Session.UnitValuesPackageRevision, UnitValues.PackageRevision);

	const FName BattalionId(TEXT("formation:exercise:blue:111-battalion"));
	const FName TankId(TEXT("equipment-system:exercise:blue-tank-a"));
	const FMilStrategicEquipmentSystemState* Initial = Session.FindEquipmentSystemState(BattalionId, TankId);
	TestTrue(TEXT("expliziter Seed materialisiert die fiktive Systemvariante"), Initial
		&& Initial->bKnown && Initial->Authorized == 44 && Initial->Present == 42
		&& Initial->Operational == 36 && Initial->Damaged == 2
		&& Initial->InMaintenance == 3 && Initial->AwaitingParts == 1 && Initial->Revision == 1);
	const FMilStrategicFormation* Battalion = Session.FindFormation(BattalionId);
	const FMilStrategicEquipmentState* CategoryState = Battalion
		? Battalion->Condition.Equipment.FindByPredicate([](const FMilStrategicEquipmentState& State)
		{
			return State.CategoryId == TEXT("equipment-category:main-battle-tank");
		}) : nullptr;
	TestTrue(TEXT("Kategorieansicht wird ohne zweiten Bestand aus Varianten abgeleitet"), CategoryState
		&& CategoryState->bKnown && CategoryState->Authorized == 44 && CategoryState->Present == 42
		&& CategoryState->Operational == 36 && CategoryState->InMaintenance == 6);
	const FMilStrategicFormation* RegionalFormation = Session.FindFormation(
		TEXT("formation:exercise:blue:121-battalion"));
	TestTrue(TEXT("M8-Regionalslice materialisiert Ausrüstung für jeden Verband"), RegionalFormation
		&& !RegionalFormation->Condition.EquipmentSystems.IsEmpty()
		&& !RegionalFormation->Condition.Equipment.IsEmpty());

	const FMilStrategicActorState* Blue = Session.FindActorState(TEXT("actor:exercise:blue"));
	if (!Initial || !Blue)
	{
		AddError(TEXT("Ausruestungszustand oder blauer Akteur fehlt"));
		return true;
	}
	FMilStrategicEquipmentSystemState Desired = *Initial;
	Desired.Operational -= 1;
	Desired.Damaged += 1;
	TestTrue(FString::Printf(TEXT("autorisierter Systemschaden wird angewendet: %s"), *Error),
		Session.UpdateEquipmentSystem(Forces, UnitValues, TEXT("actor:exercise:blue"),
			Blue->ControlMode, BattalionId, Desired, 1, TEXT("Fiktiver M3-Schaden"), &Error));
	const FMilStrategicEquipmentSystemState* Updated = Session.FindEquipmentSystemState(BattalionId, TankId);
	TestTrue(TEXT("Systemaenderung ist revisioniert und rekonstruierbar"), Updated
		&& Updated->Operational == 35 && Updated->Damaged == 3 && Updated->Revision == 2
		&& Session.EquipmentChanges.Num() == 1
		&& Session.EquipmentChanges[0].PreviousState.Operational == 36
		&& Session.EquipmentChanges[0].NewState.Operational == 35);
	TestFalse(TEXT("veraltete Ausruestungsrevision wird abgewiesen"),
		Session.UpdateEquipmentSystem(Forces, UnitValues, TEXT("actor:exercise:blue"),
			Blue->ControlMode, BattalionId, Desired, 1, TEXT("Veraltete Wiederholung"), &Error));
	FMilStrategicEquipmentSystemState Invalid = *Updated;
	Invalid.Operational += 1;
	TestFalse(TEXT("doppelt klassifizierter Istbestand wird abgewiesen"),
		Session.UpdateEquipmentSystem(Forces, UnitValues, TEXT("actor:exercise:blue"),
			Blue->ControlMode, BattalionId, Invalid, 2, TEXT("Ungueltiger Testwert"), &Error));
	TestEqual(TEXT("abgewiesene Anforderungen erzeugen keine Ausruestungshistorie"),
		Session.EquipmentChanges.Num(), 1);

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M3-Ausruestungszustand ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	FString Json;
	FMilWorldMapSession RoundTrip;
	TestTrue(TEXT("M3-Ausruestungszustand wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M3-Ausruestungszustand besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics,
			Logistics, UnitValues, RoundTrip, &Error));
	TestEqual(TEXT("Ausruestungshistorie bleibt im Roundtrip erhalten"), RoundTrip.EquipmentChanges.Num(), 1);
	TestFalse(TEXT("Session dupliziert keine Systemdefinitionen"),
		Json.Contains(TEXT("\"equipmentSystemDefinitions\":")));

	FMilWorldMapSession Broken = Session;
	Broken.EquipmentChanges[0].NewState.Operational += 1;
	Errors.Reset();
	TestFalse(TEXT("manipulierte Ausruestungshistorie wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapCapabilityDerivationTest,
	"MilSim.WorldMap.WK6.CapabilityDerivation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapCapabilityDerivationTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}

	TestEqual(TEXT("M4 definiert elf feste Faehigkeitsdimensionen"),
		static_cast<int32>(EMilStrategicCapabilityDimension::CommandAndControl) + 1, 11);
	const FMilStrategicEquipmentSystemDefinition* TankDefinition =
		UnitValues.FindEquipmentSystem(TEXT("equipment-system:exercise:blue-tank-a"));
	TestTrue(TEXT("fiktives System besitzt dokumentierte Beitraege"), TankDefinition
		&& TankDefinition->CapabilityContributions.Num() == 4
		&& !TankDefinition->CapabilityContributions[0].Explanation.IsEmpty());

	FMilStrategicUnitValuesPackage BrokenPackage = UnitValues;
	const FMilStrategicCapabilityContribution DuplicateContribution =
		BrokenPackage.PersonnelCategoryDefinitions[0].CapabilityContributions[0];
	BrokenPackage.PersonnelCategoryDefinitions[0].CapabilityContributions.Add(DuplicateContribution);
	BrokenPackage.EquipmentSystemDefinitions[0].CapabilityContributions[0].ValuePerUnit = -1.0;
	Errors.Reset();
	TestFalse(TEXT("doppelte Dimension und negativer Beitrag werden abgelehnt"),
		BrokenPackage.Validate(Map, Forces, Logistics, Errors));
	TestTrue(TEXT("M4-Validator sammelt mehrere Profilfehler"), Errors.Num() >= 2);

	FMilWorldMapSession M3Session;
	if (!M3Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(FString::Printf(TEXT("M3-Ausgangssession fehlt: %s"), *Error));
		return true;
	}
	M3Session.InitializePersonnelFromPackage(UnitValues);
	M3Session.InitializeEquipmentFromPackage(UnitValues);
	M3Session.UnitValuesPackageRevision = TEXT("wk6-m3-a94e2c781d65");
	FString M3Json;
	FMilWorldMapSession Session;
	TestTrue(TEXT("WK6-M3-Session wird serialisiert"), M3Session.ToJsonString(M3Json, &Error));
	TestTrue(FString::Printf(TEXT("kompatible M3-Paketrevision wird auf M4 angehoben: %s"), *Error),
		FMilWorldMapSession::FromJsonString(M3Json, Map, Forces, Politics,
			Logistics, UnitValues, Session, &Error));
	TestEqual(TEXT("M4 bindet die aktuelle Einheitenwerterevision"),
		Session.UnitValuesPackageRevision, UnitValues.PackageRevision);

	const FName BattalionId(TEXT("formation:exercise:blue:111-battalion"));
	FMilStrategicCapabilityResult First;
	FMilStrategicCapabilityResult Second;
	TestTrue(FString::Printf(TEXT("Faehigkeitsvektor wird abgeleitet: %s"), *Error),
		Session.DeriveCapabilities(UnitValues, BattalionId, First, &Error));
	TestTrue(TEXT("Wiederholte Ableitung gelingt"),
		Session.DeriveCapabilities(UnitValues, BattalionId, Second, &Error));
	TestTrue(TEXT("vollstaendige Seed-Fakten ergeben vollstaendigen Vektor"), First.bComplete);
	TestEqual(TEXT("Vektor besitzt feste Reihenfolge mit elf Dimensionen"), First.Values.Num(), 11);
	TestEqual(TEXT("jede Herleitung bleibt als Einzelfaktor sichtbar"), First.Factors.Num(), 9);
	TestEqual(TEXT("wiederholte Ableitung besitzt gleiche Faktorzahl"),
		Second.Factors.Num(), First.Factors.Num());
	for (int32 Index = 0; Index < First.Values.Num() && Index < Second.Values.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("Dimension %d bleibt stabil"), Index),
			First.Values[Index].Dimension, Second.Values[Index].Dimension);
		TestEqual(FString::Printf(TEXT("Wert %d bleibt deterministisch"), Index),
			First.Values[Index].Value, Second.Values[Index].Value);
	}
	for (int32 Index = 0; Index < First.Factors.Num() && Index < Second.Factors.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("Faktor-ID %d bleibt stabil"), Index),
			First.Factors[Index].Id, Second.Factors[Index].Id);
		TestFalse(FString::Printf(TEXT("Faktor %d ist erklaert"), Index),
			First.Factors[Index].Explanation.IsEmpty());
	}

	auto ValueFor = [&First](EMilStrategicCapabilityDimension Dimension)
	{
		const FMilStrategicCapabilityValue* Value = First.Values.FindByPredicate(
			[Dimension](const FMilStrategicCapabilityValue& Candidate)
			{
				return Candidate.Dimension == Dimension;
			});
		return Value ? Value->Value : -1.0;
	};
	TestEqual(TEXT("Mobilitaet folgt 36 operativen Systemen"),
		ValueFor(EMilStrategicCapabilityDimension::Mobility), 25.2);
	TestEqual(TEXT("Wirkung gegen weiche Ziele kombiniert Personal und Systeme"),
		ValueFor(EMilStrategicCapabilityDimension::DirectFireSoft), 40.2);
	TestEqual(TEXT("Wirkung gegen harte Ziele bleibt systembasiert"),
		ValueFor(EMilStrategicCapabilityDimension::DirectFireHard), 50.4);
	TestEqual(TEXT("indirektes Feuer folgt einsetzbarer Kampfunterstuetzung"),
		ValueFor(EMilStrategicCapabilityDimension::IndirectFire), 0.99);
	TestEqual(TEXT("Schutz kombiniert Personal und Systeme"),
		ValueFor(EMilStrategicCapabilityDimension::Protection), 44.04);
	TestEqual(TEXT("Pionierfaehigkeit folgt einsetzbarer Kampfunterstuetzung"),
		ValueFor(EMilStrategicCapabilityDimension::Engineering), 0.66);

	FMilWorldMapSession Damaged = Session;
	FMilStrategicEquipmentSystemState* DamagedTank = Damaged.FindEquipmentSystemState(
		BattalionId, TEXT("equipment-system:exercise:blue-tank-a"));
	if (DamagedTank)
	{
		DamagedTank->Operational -= 1;
		DamagedTank->Damaged += 1;
	}
	FMilStrategicCapabilityResult AfterDamage;
	TestTrue(TEXT("geanderter operativer Bestand wird neu abgeleitet"),
		Damaged.DeriveCapabilities(UnitValues, BattalionId, AfterDamage, &Error));
	TestEqual(TEXT("ein ausgefallenes System senkt Mobilitaet exakt um Profilbeitrag"),
		AfterDamage.Values[0].Value, 24.5);

	FMilWorldMapSession Unknown = Session;
	FMilStrategicEquipmentSystemState* UnknownTank = Unknown.FindEquipmentSystemState(
		BattalionId, TEXT("equipment-system:exercise:blue-tank-a"));
	if (UnknownTank) UnknownTank->bKnown = false;
	FMilStrategicCapabilityResult UnknownResult;
	TestTrue(TEXT("unbekannter Fakt verhindert die Ableitung nicht"),
		Unknown.DeriveCapabilities(UnitValues, BattalionId, UnknownResult, &Error));
	TestFalse(TEXT("unbekannter Bestand wird nicht als Null ausgegeben"), UnknownResult.bComplete);
	TestEqual(TEXT("unbekanntes System erzeugt keine erfundenen Systemfaktoren"),
		UnknownResult.Factors.Num(), 5);

	FString SessionJson;
	TestTrue(TEXT("M4-Session wird serialisiert"), Session.ToJsonString(SessionJson, &Error));
	TestFalse(TEXT("abgeleiteter Vektor wird nicht als zweite Wahrheit persistiert"),
		SessionJson.Contains(TEXT("capabilityFactors")) || SessionJson.Contains(TEXT("rawValue")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapReadinessDerivationTest,
	"MilSim.WorldMap.WK6.ReadinessDerivation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapReadinessDerivationTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("M5 definiert acht getrennte Bereitschaftsfaktoren"),
		UnitValues.ReadinessFactorDefinitions.Num(), 8);
	TestEqual(TEXT("fuenfzig fiktive Grundwert-Seeds"), UnitValues.FormationReadinessSeeds.Num(), 50);
	FMilStrategicUnitValuesPackage BrokenPackage = UnitValues;
	BrokenPackage.ReadinessFactorDefinitions[0].OverallWeight = -1.0;
	BrokenPackage.FormationReadinessSeeds[0].Training = 1.1;
	Errors.Reset();
	TestFalse(TEXT("negative Gewichte und Grundwerte ausserhalb 0 bis 1 werden abgelehnt"),
		BrokenPackage.Validate(Map, Forces, Logistics, Errors));
	TestTrue(TEXT("M5-Validator sammelt mehrere Profilfehler"), Errors.Num() >= 2);

	FMilWorldMapSession M4Session;
	if (!M4Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(FString::Printf(TEXT("M4-Ausgangssession fehlt: %s"), *Error));
		return true;
	}
	M4Session.InitializePersonnelFromPackage(UnitValues);
	M4Session.InitializeEquipmentFromPackage(UnitValues);
	M4Session.UnitValuesPackageRevision = TEXT("wk6-m4-7c04c91e58b2");
	FString M4Json;
	FMilWorldMapSession Session;
	TestTrue(TEXT("WK6-M4-Session wird serialisiert"), M4Session.ToJsonString(M4Json, &Error));
	TestTrue(FString::Printf(TEXT("kompatible M4-Paketrevision wird auf M5 angehoben: %s"), *Error),
		FMilWorldMapSession::FromJsonString(M4Json, Map, Forces, Politics,
			Logistics, UnitValues, Session, &Error));
	TestEqual(TEXT("M5 bindet die aktuelle Einheitenwerterevision"),
		Session.UnitValuesPackageRevision, UnitValues.PackageRevision);

	const FName BattalionId(TEXT("formation:exercise:blue:111-battalion"));
	const FMilStrategicFormation* Battalion = Session.FindFormation(BattalionId);
	TestTrue(TEXT("M5 materialisiert getrennte fiktive Grundwerte"), Battalion
		&& Battalion->Condition.ReadinessBase.Revision == 1
		&& Battalion->Condition.ReadinessBase.bTrainingKnown
		&& FMath::IsNearlyEqual(Battalion->Condition.ReadinessBase.Training, 0.82)
		&& Battalion->Condition.ReadinessBase.bCohesionKnown);

	FMilStrategicReadinessResult Initial;
	TestTrue(FString::Printf(TEXT("Bereitschaft wird abgeleitet: %s"), *Error),
		Session.DeriveReadiness(Logistics, UnitValues, BattalionId, Initial, &Error));
	TestTrue(TEXT("vollstaendige Fakten ergeben vollstaendige Bereitschaft"),
		Initial.bValueKnown && Initial.bComplete && Initial.Value > 0.0 && Initial.Value <= 1.0);
	TestEqual(TEXT("alle acht Faktoren bleiben erklaerbar"), Initial.Factors.Num(), 8);
	TestEqual(TEXT("jede Faehigkeitsdimension erhaelt einen getrennten Modifikator"),
		Initial.AdjustedCapabilities.Num(), 11);
	for (const FMilStrategicReadinessFactor& Factor : Initial.Factors)
		TestFalse(TEXT("Bereitschaftsfaktor besitzt Erklaerung"), Factor.Explanation.IsEmpty());

	const FMilStrategicActorState* Blue = Session.FindActorState(TEXT("actor:exercise:blue"));
	if (!Battalion || !Blue)
	{
		AddError(TEXT("Bereitschaftsverband oder Akteur fehlt"));
		return true;
	}
	FMilStrategicReadinessBaseState LessExperienced = Battalion->Condition.ReadinessBase;
	LessExperienced.Experience = 0.20;
	TestTrue(FString::Printf(TEXT("autorisierte Grundwertaenderung wird angewendet: %s"), *Error),
		Session.UpdateReadinessBase(Forces, UnitValues, TEXT("actor:exercise:blue"),
			Blue->ControlMode, BattalionId, LessExperienced, 1,
			TEXT("Fiktive Erfahrungsanpassung"), &Error));
	TestEqual(TEXT("Bereitschaftsaenderung ist revisioniert"), Session.ReadinessChanges.Num(), 1);
	TestFalse(TEXT("veraltete Bereitschaftsrevision wird abgewiesen"),
		Session.UpdateReadinessBase(Forces, UnitValues, TEXT("actor:exercise:blue"),
			Blue->ControlMode, BattalionId, LessExperienced, 1,
			TEXT("Veraltete Wiederholung"), &Error));
	FMilStrategicReadinessBaseState Invalid = LessExperienced;
	Invalid.Morale = 1.1;
	TestFalse(TEXT("Grundwert ausserhalb 0 bis 1 wird abgewiesen"),
		Session.UpdateReadinessBase(Forces, UnitValues, TEXT("actor:exercise:blue"),
			Blue->ControlMode, BattalionId, Invalid, 2, TEXT("Ungueltiger Testwert"), &Error));

	FMilStrategicReadinessResult Changed;
	TestTrue(TEXT("geaenderte Bereitschaft wird neu abgeleitet"),
		Session.DeriveReadiness(Logistics, UnitValues, BattalionId, Changed, &Error));
	TestTrue(TEXT("geringere Erfahrung senkt den Gesamtwert"), Changed.Value < Initial.Value);
	auto AdjustedFor = [](const FMilStrategicReadinessResult& Result,
		EMilStrategicCapabilityDimension Dimension)
	{
		const FMilStrategicAdjustedCapabilityValue* Value = Result.AdjustedCapabilities.FindByPredicate(
			[Dimension](const FMilStrategicAdjustedCapabilityValue& Candidate)
			{
				return Candidate.Dimension == Dimension;
			});
		return Value ? Value->Modifier : -1.0;
	};
	TestEqual(TEXT("Erfahrung wirkt nicht auf Mobilitaet"),
		AdjustedFor(Initial, EMilStrategicCapabilityDimension::Mobility),
		AdjustedFor(Changed, EMilStrategicCapabilityDimension::Mobility));
	TestTrue(TEXT("Erfahrung wirkt auf direkte Wirkung"),
		AdjustedFor(Changed, EMilStrategicCapabilityDimension::DirectFireHard)
		< AdjustedFor(Initial, EMilStrategicCapabilityDimension::DirectFireHard));

	FMilStrategicReadinessResult Partial;
	TestTrue(TEXT("teilweise bekannte Bereitschaft wird abgeleitet"), Session.DeriveReadiness(
		Logistics, UnitValues, TEXT("formation:exercise:blue:112-battalion"), Partial, &Error));
	TestTrue(TEXT("bekannte Faktoren ergeben einen markierten Teilwert"),
		Partial.bValueKnown && !Partial.bComplete && Partial.Value > 0.0);

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M5-Bereitschaftszustand ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	FString Json;
	FMilWorldMapSession RoundTrip;
	TestTrue(TEXT("M5-Zustand wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M5-Zustand besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics,
			Logistics, UnitValues, RoundTrip, &Error));
	TestEqual(TEXT("Bereitschaftshistorie bleibt erhalten"), RoundTrip.ReadinessChanges.Num(), 1);
	TestFalse(TEXT("abgeleitete Faktoren werden nicht als zweite Wahrheit persistiert"),
		Json.Contains(TEXT("adjustedCapabilities")) || Json.Contains(TEXT("readinessFactors")));

	FMilWorldMapSession Broken = Session;
	Broken.ReadinessChanges[0].NewState.Experience += 0.01;
	Errors.Reset();
	TestFalse(TEXT("manipulierte Bereitschaftshistorie wird abgelehnt"),
		Broken.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapAtomicUnitValueOperationsTest,
	"MilSim.WorldMap.WK6.AtomicUnitValueOperations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapAtomicUnitValueOperationsTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	if (!Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Session.InitializePersonnelFromPackage(UnitValues);
	Session.InitializeEquipmentFromPackage(UnitValues);
	Session.InitializeReadinessFromPackage(UnitValues);
	const FName ActorId(TEXT("actor:exercise:blue"));
	const FName FormationId(TEXT("formation:exercise:blue:111-battalion"));
	const FName StockpileId(TEXT("stockpile:exercise:blue:central"));
	const FMilStrategicActorState* Blue = Session.FindActorState(ActorId);
	if (!Blue)
	{
		AddError(TEXT("Blauer Akteur fehlt"));
		return true;
	}
	TestTrue(TEXT("gelieferter Personalersatz erreicht den Verband"), Session.TransferResource(
		Forces, Logistics, ActorId, Blue->ControlMode, EMilStrategicResourceContainerType::Stockpile,
		StockpileId, EMilStrategicResourceContainerType::Formation, FormationId,
		TEXT("resource:personnel"), 10, TEXT("Fiktive M6-Lieferung"), &Error));
	TestTrue(TEXT("gelieferter Systemersatz erreicht den Verband"), Session.TransferResource(
		Forces, Logistics, ActorId, Blue->ControlMode, EMilStrategicResourceContainerType::Stockpile,
		StockpileId, EMilStrategicResourceContainerType::Formation, FormationId,
		TEXT("resource:equipment:general"), 2, TEXT("Fiktive M6-Lieferung"), &Error));

	const int64 PersonnelBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, FormationId, TEXT("resource:personnel"));
	TestTrue(FString::Printf(TEXT("Personalersatz wird atomar eingegliedert: %s"), *Error),
		Session.IntegratePersonnelReplacement(Forces, Logistics, UnitValues,
			TEXT("unit-operation:test:personnel-1"), ActorId, Blue->ControlMode, FormationId,
			TEXT("personnel-category:combat"), 5, 1, TEXT("Fiktive Eingliederung"), &Error));
	const FMilStrategicPersonnelCategoryState* Personnel = Session.FindPersonnelCategoryState(
		FormationId, TEXT("personnel-category:combat"));
	TestTrue(TEXT("Ressource und Personalzustand aendern sich gemeinsam"), Personnel
		&& Personnel->Assigned == 465 && Personnel->Deployable == 425
		&& Personnel->ReplacementPending == 35 && Personnel->Revision == 2
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
			FormationId, TEXT("resource:personnel")) == PersonnelBefore - 5);

	const int64 EquipmentBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, FormationId, TEXT("resource:equipment:general"));
	TestTrue(FString::Printf(TEXT("Systemersatz wird atomar eingegliedert: %s"), *Error),
		Session.IntegrateEquipmentReplacement(Forces, Logistics, UnitValues,
			TEXT("unit-operation:test:equipment-1"), ActorId, Blue->ControlMode, FormationId,
			TEXT("equipment-system:exercise:blue-tank-a"), 1, 1,
			TEXT("Fiktive Systemeingliederung"), &Error));
	const FMilStrategicEquipmentSystemState* Equipment = Session.FindEquipmentSystemState(
		FormationId, TEXT("equipment-system:exercise:blue-tank-a"));
	TestTrue(TEXT("Ressource und Systembestand aendern sich gemeinsam"), Equipment
		&& Equipment->Present == 43 && Equipment->Operational == 37
		&& Equipment->ReplacementPending == 1 && Equipment->Revision == 2
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
			FormationId, TEXT("resource:equipment:general")) == EquipmentBefore - 1);

	const int64 PartsBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, FormationId, TEXT("resource:spare-parts"));
	TestTrue(FString::Printf(TEXT("Reparatur verbraucht definierte Ersatzteile atomar: %s"), *Error),
		Session.RepairEquipmentSystems(Forces, Logistics, UnitValues,
			TEXT("unit-operation:test:repair-1"), ActorId, Blue->ControlMode, FormationId,
			TEXT("equipment-system:exercise:blue-tank-a"), 1, 2,
			TEXT("Fiktive Reparatur"), &Error));
	Equipment = Session.FindEquipmentSystemState(FormationId,
		TEXT("equipment-system:exercise:blue-tank-a"));
	TestTrue(TEXT("repariertes System wechselt aus Schaden in operativ"), Equipment
		&& Equipment->Operational == 38 && Equipment->Damaged == 1 && Equipment->Revision == 3
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
			FormationId, TEXT("resource:spare-parts")) == PartsBefore - 120);

	const int64 PartsAfter = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, FormationId, TEXT("resource:spare-parts"));
	const int32 EquipmentRevisionAfter = Equipment ? Equipment->Revision : 0;
	TestFalse(TEXT("unmoegliche Reparatur wird vollstaendig verworfen"),
		Session.RepairEquipmentSystems(Forces, Logistics, UnitValues,
			TEXT("unit-operation:test:repair-invalid"), ActorId, Blue->ControlMode, FormationId,
			TEXT("equipment-system:exercise:blue-tank-a"), 99, EquipmentRevisionAfter,
			TEXT("Ungueltiger Reparaturversuch"), &Error));
	TestTrue(TEXT("Fehlschlag veraendert weder Ressource noch Revision"),
		Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
			FormationId, TEXT("resource:spare-parts")) == PartsAfter
		&& Session.FindEquipmentSystemState(FormationId,
			TEXT("equipment-system:exercise:blue-tank-a"))->Revision == EquipmentRevisionAfter);
	TestFalse(TEXT("doppelte externe Vorgangs-ID wird idempotent abgewiesen"),
		Session.RepairEquipmentSystems(Forces, Logistics, UnitValues,
			TEXT("unit-operation:test:repair-1"), ActorId, Blue->ControlMode, FormationId,
			TEXT("equipment-system:exercise:blue-tank-a"), 1, EquipmentRevisionAfter,
			TEXT("Doppelte Wiederholung"), &Error));
	TestEqual(TEXT("nur drei erfolgreiche atomare Vorgaenge werden protokolliert"),
		Session.UnitValueOperations.Num(), 3);

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M6-Zustand ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	FString Json;
	FMilWorldMapSession RoundTrip;
	TestTrue(TEXT("M6-Zustand wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M6-Zustand besteht strengen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics,
			Logistics, UnitValues, RoundTrip, &Error));
	TestEqual(TEXT("atomare Vorgangshistorie bleibt erhalten"), RoundTrip.UnitValueOperations.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapUnitValueViewModelTest,
	"MilSim.WorldMap.WK6.UnitValueViewModel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapUnitValueViewModelTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	if (!Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Session.InitializePersonnelFromPackage(UnitValues);
	Session.InitializeEquipmentFromPackage(UnitValues);
	Session.InitializeReadinessFromPackage(UnitValues);
	FString BeforeJson;
	TestTrue(TEXT("Ausgangssession wird serialisiert"), Session.ToJsonString(BeforeJson, &Error));
	const TArray<FName> OverlayIds = {TEXT("Readiness"), TEXT("Personnel"), TEXT("Equipment"),
		TEXT("Mobility"), TEXT("CapabilityGap")};
	for (FName OverlayId : OverlayIds)
	{
		const TMap<FName, double> Values = FMilWorldMapWorkspaceLayout::BuildUnitValueOverlayValues(
			Session, Logistics, UnitValues, OverlayId);
		TestTrue(FString::Printf(TEXT("Overlay %s besitzt bekannte Formationswerte"),
			*OverlayId.ToString()), Values.Contains(TEXT("formation:exercise:blue:111-battalion")));
		for (const TPair<FName, double>& Pair : Values)
			TestTrue(TEXT("Overlaywert bleibt normiert"), Pair.Value >= 0.0 && Pair.Value <= 1.0);
	}
	const FString Detail = FMilWorldMapWorkspaceLayout::BuildUnitValueDetailText(
		Session, Logistics, UnitValues, TEXT("formation:exercise:blue:111-battalion"));
	TestTrue(TEXT("Detailansicht nennt Bereitschaft und Quellenfaktoren"),
		Detail.Contains(TEXT("Bereitschaft")) && Detail.Contains(TEXT("Quellenfaktoren"))
		&& Detail.Contains(TEXT("Mobility")));
	const FString Comparison = FMilWorldMapWorkspaceLayout::BuildUnitValueComparisonText(
		Session, Logistics, UnitValues, TEXT("formation:exercise:blue:111-battalion"),
		TEXT("formation:exercise:blue:112-battalion"));
	TestTrue(TEXT("Vergleich nennt beide stabile IDs und Differenz"),
		Comparison.Contains(TEXT("blue:111-battalion"))
		&& Comparison.Contains(TEXT("blue:112-battalion"))
		&& Comparison.Contains(TEXT("Differenz")));
	FString AfterJson;
	TestTrue(TEXT("Session bleibt nach View-Ableitung serialisierbar"), Session.ToJsonString(AfterJson, &Error));
	TestEqual(TEXT("Detail, Vergleich und Overlays veraendern keine Simulation"), AfterJson, BeforeJson);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapUnitValuesRegionalSliceTest,
	"MilSim.WorldMap.WK6.RegionalSliceAndScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapUnitValuesRegionalSliceTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FString Error;
	TArray<FString> Errors;
	const double LoadStart = FPlatformTime::Seconds();
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors);
	const double LoadMs = (FPlatformTime::Seconds() - LoadStart) * 1000.0;
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	AddInfo(FString::Printf(TEXT("WK6-M8 fünf Pakete: %.3f ms"), LoadMs));
	TestTrue(FString::Printf(TEXT("fünf Pakete bleiben unter 1000 ms: %.3f ms"), LoadMs), LoadMs < 1000.0);
	TestEqual(TEXT("regionaler Slice besitzt zwölf Akteure"), Forces.Actors.Num(), 12);
	TestEqual(TEXT("regionaler Slice besitzt fünfzig Formationen"), Forces.Formations.Num(), 50);
	TestEqual(TEXT("jede Formation besitzt Personalwerte"), UnitValues.FormationPersonnelSeeds.Num(), 50);
	TestEqual(TEXT("jede Formation besitzt Systemwerte"), UnitValues.FormationEquipmentSeeds.Num(), 50);
	TestEqual(TEXT("jede Formation besitzt Bereitschaftsgrundwerte"), UnitValues.FormationReadinessSeeds.Num(), 50);

	FMilWorldMapSession Slice;
	if (!Slice.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Slice.InitializePersonnelFromPackage(UnitValues);
	Slice.InitializeEquipmentFromPackage(UnitValues);
	Slice.InitializeReadinessFromPackage(UnitValues);
	const double FiftyStart = FPlatformTime::Seconds();
	int32 KnownReadiness = 0;
	for (const FMilStrategicFormation& Formation : Slice.Formations)
	{
		FMilStrategicCapabilityResult Capability;
		FMilStrategicReadinessResult Readiness;
		if (!Slice.DeriveCapabilities(UnitValues, Formation.Id, Capability, &Error)
			|| !Slice.DeriveReadiness(Logistics, UnitValues, Formation.Id, Readiness, &Error))
		{
			AddError(Error);
			return true;
		}
		KnownReadiness += Readiness.bValueKnown;
	}
	const double FiftyMs = (FPlatformTime::Seconds() - FiftyStart) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK6-M8 50 Ableitungen: %.3f ms"), FiftyMs));
	TestEqual(TEXT("alle fünfzig Formationen liefern einen Bereitschaftswert"), KnownReadiness, 50);
	TestTrue(FString::Printf(TEXT("50 Ableitungen bleiben unter 10 ms: %.3f ms"), FiftyMs), FiftyMs < 10.0);

	FMilWorldMapSession Scale = Slice;
	const TArray<FMilStrategicFormation> FormationTemplates = Slice.Formations;
	const TArray<FMilStrategicFormationSupplyState> SupplyTemplates = Slice.FormationSupplyStates;
	while (Scale.Formations.Num() < 500)
	{
		const int32 Index = Scale.Formations.Num();
		FMilStrategicFormation Copy = FormationTemplates[Index % FormationTemplates.Num()];
		Copy.Id = FName(*FString::Printf(TEXT("formation:wk6-scale:%04d"), Index));
		Scale.Formations.Add(Copy);
		if (!SupplyTemplates.IsEmpty())
		{
			FMilStrategicFormationSupplyState Supply = SupplyTemplates[Index % SupplyTemplates.Num()];
			Supply.FormationId = Copy.Id;
			Scale.FormationSupplyStates.Add(MoveTemp(Supply));
		}
	}
	const double ScaleStart = FPlatformTime::Seconds();
	for (const FMilStrategicFormation& Formation : Scale.Formations)
	{
		FMilStrategicReadinessResult Readiness;
		if (!Scale.DeriveReadiness(Logistics, UnitValues, Formation.Id, Readiness, &Error))
		{
			AddError(Error);
			return true;
		}
	}
	const double ScaleMs = (FPlatformTime::Seconds() - ScaleStart) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK6-M8 500 Ableitungen: %.3f ms"), ScaleMs));
	TestTrue(FString::Printf(TEXT("500 Ableitungen bleiben unter 50 ms: %.3f ms"), ScaleMs), ScaleMs < 50.0);

	FMilWorldMapSession Hierarchy = Slice;
	FMilStrategicForcePackage HierarchyForces = Forces;
	const FMilStrategicFormation* TemplateFormation = Slice.FindFormation(
		TEXT("formation:exercise:blue:111-battalion"));
	const FMilStrategicFormationDefinition* TemplateDefinition = Forces.FindFormation(
		TEXT("formation:exercise:blue:111-battalion"));
	if (!TemplateFormation || !TemplateDefinition)
	{
		AddError(TEXT("Hierarchievorlage fehlt"));
		return true;
	}
	while (Hierarchy.Formations.Num() < 2000)
	{
		const int32 Index = Hierarchy.Formations.Num();
		const FName Id(*FString::Printf(TEXT("formation:wk6-hierarchy:%04d"), Index));
		FMilStrategicFormation Copy = *TemplateFormation;
		Copy.Id = Id;
		Copy.FormationDefinitionId = Id;
		Copy.OperationalParentFormationId = NAME_None;
		Hierarchy.Formations.Add(MoveTemp(Copy));
		FMilStrategicFormationDefinition Definition = *TemplateDefinition;
		Definition.Id = Id;
		Definition.ParentFormationId = TEXT("formation:exercise:blue:1-division");
		HierarchyForces.Formations.Add(MoveTemp(Definition));
	}
	const double HierarchyStart = FPlatformTime::Seconds();
	const FMilStrategicPersonnelAggregate Aggregate = Hierarchy.BuildPersonnelAggregate(
		HierarchyForces, UnitValues, TEXT("formation:exercise:blue:1-division"),
		EMilStrategicPersonnelAggregationMode::LeafDescendants);
	const double HierarchyMs = (FPlatformTime::Seconds() - HierarchyStart) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK6-M8 2000er Hierarchie: %.3f ms"), HierarchyMs));
	TestTrue(TEXT("2000er Hierarchie bezieht synthetische Blätter ein"), Aggregate.IncludedFormationCount > 1900);
	TestTrue(FString::Printf(TEXT("2000er Aggregation bleibt unter 100 ms: %.3f ms"), HierarchyMs),
		HierarchyMs < 100.0);

	const double ViewStart = FPlatformTime::Seconds();
	const FString Detail = FMilWorldMapWorkspaceLayout::BuildUnitValueDetailText(Slice, Logistics, UnitValues,
		TEXT("formation:exercise:blue:111-battalion"));
	const FString Comparison = FMilWorldMapWorkspaceLayout::BuildUnitValueComparisonText(
		Slice, Logistics, UnitValues, TEXT("formation:exercise:blue:111-battalion"),
		TEXT("formation:exercise:blue:112-battalion"));
	const double ViewMs = (FPlatformTime::Seconds() - ViewStart) * 1000.0;
	TestFalse(TEXT("M8-Detail ist vorhanden"), Detail.IsEmpty());
	TestFalse(TEXT("M8-Vergleich ist vorhanden"), Comparison.IsEmpty());
	TestTrue(FString::Printf(TEXT("Detail und Vergleich bleiben unter 4 ms: %.3f ms"), ViewMs), ViewMs < 4.0);

	const double RoundTripStart = FPlatformTime::Seconds();
	FString Json;
	FMilWorldMapSession Loaded;
	const bool bRoundTrip = Slice.ToJsonString(Json, &Error)
		&& FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics,
			Logistics, UnitValues, Loaded, &Error);
	const double RoundTripMs = (FPlatformTime::Seconds() - RoundTripStart) * 1000.0;
	const double JsonMb = Json.Len() / (1024.0 * 1024.0);
	AddInfo(FString::Printf(TEXT("WK6-M8 Roundtrip: %.3f ms, %.2f MB"), RoundTripMs, JsonMb));
	TestTrue(FString::Printf(TEXT("M8-Slice besteht strengen Roundtrip: %s"), *Error), bRoundTrip);
	TestTrue(FString::Printf(TEXT("M8-Roundtrip bleibt unter 1000 ms: %.3f ms"), RoundTripMs),
		RoundTripMs < 1000.0);
	TestTrue(FString::Printf(TEXT("M8-Session bleibt unter 15 MB: %.2f MB"), JsonMb), JsonMb < 15.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapOperationsContractTest,
	"MilSim.WorldMap.WK7.OperationsContractAndMigration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapOperationsContractTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("Operationspaket verwendet Format 1"), Operations.FormatVersion,
		FMilStrategicOperationsPackage::LatestFormatVersion);
	TestEqual(TEXT("neun datengetriebene Operationsaufträge"), Operations.OrderDefinitions.Num(), 9);
	TestEqual(TEXT("drei gemeinsame Auflösungsverträge"), Operations.ResolutionProfiles.Num(), 3);
	TestEqual(TEXT("eine klar fiktive Pilot-Gefechtskarte"), Operations.BattleMapDefinitions.Num(), 1);
	TestTrue(TEXT("stabile Aliasregel wird aufgelöst"),
		Operations.ResolveAlias(TEXT("operation-order:hold")) == TEXT("operation-order-type:hold-front"));
	TestNotNull(TEXT("Angriffsauftrag ist datengetrieben auffindbar"),
		Operations.FindOrderDefinition(TEXT("operation-order-type:attack")));

	FString PackageJson;
	FMilStrategicOperationsPackage PackageRoundTrip;
	TestTrue(TEXT("Operationspaket wird serialisiert"), Operations.ToJsonString(PackageJson, &Error));
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("Operationspaket besteht strengen Roundtrip: %s"),
		*FString::Join(Errors, TEXT("; "))),
		FMilStrategicOperationsPackage::FromJsonString(PackageJson, Map, Forces, Politics,
			Logistics, UnitValues, PackageRoundTrip, Errors));
	TestEqual(TEXT("Roundtrip erhält Auftragsdefinitionen"), PackageRoundTrip.OrderDefinitions.Num(), 9);

	FMilStrategicOperationsPackage BrokenBinding = Operations;
	BrokenBinding.CompatibleUnitValuesRevisions.Reset();
	Errors.Reset();
	TestFalse(TEXT("fehlende Einheitenwertebindung wird abgewiesen"),
		BrokenBinding.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	FMilStrategicOperationsPackage BrokenOrders = Operations;
	BrokenOrders.OrderDefinitions[1].Type = BrokenOrders.OrderDefinitions[0].Type;
	Errors.Reset();
	TestFalse(TEXT("doppelter Auftragstyp wird abgewiesen"),
		BrokenOrders.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));
	FMilStrategicOperationsPackage BrokenAlias = Operations;
	BrokenAlias.IdAliases[0].CurrentId = TEXT("operation-order-type:missing");
	Errors.Reset();
	TestFalse(TEXT("Alias auf unbekannte Definition wird abgewiesen"),
		BrokenAlias.Validate(Map, Forces, Politics, Logistics, UnitValues, Errors));

	FMilWorldMapSession Legacy;
	if (!Legacy.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(FString::Printf(TEXT("Format-15-Ausgangsslice fehlt: %s"), *Error));
		return true;
	}
	Legacy.InitializePersonnelFromPackage(UnitValues);
	Legacy.InitializeEquipmentFromPackage(UnitValues);
	Legacy.InitializeReadinessFromPackage(UnitValues);
	Legacy.FormatVersion = 15;
	Legacy.OperationsPackageId = NAME_None;
	Legacy.OperationsPackageRevision.Reset();
	const int32 FrontCountBefore = Legacy.FrontLines.Num();
	const int32 ControlCountBefore = Legacy.ControlAreas.Num();
	FString LegacyJson;
	FMilWorldMapSession Migrated;
	TestTrue(TEXT("Format-15-Spielstand wird erzeugt"), Legacy.ToJsonString(LegacyJson, &Error));
	TestTrue(FString::Printf(TEXT("Format 15 migriert mit Operationsbindung: %s"), *Error),
		FMilWorldMapSession::FromJsonString(LegacyJson, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Migrated, &Error));
	TestTrue(TEXT("Format 16 bindet ID und Revision des Operationspakets"),
		Migrated.FormatVersion == FMilWorldMapSession::LatestFormatVersion
		&& Migrated.OperationsPackageId == Operations.PackageId
		&& Migrated.OperationsPackageRevision == Operations.PackageRevision);
	TestTrue(TEXT("Migration erhält vorhandene freie Front- und Kontrollgeometrie"),
		Migrated.FrontLines.Num() == FrontCountBefore && Migrated.ControlAreas.Num() == ControlCountBefore);
	TestTrue(TEXT("Migration erfindet keine Frontabschnitte, Aufträge oder Gefechte"),
		Migrated.FrontSections.IsEmpty() && Migrated.FrontSectionRevisions.IsEmpty()
		&& Migrated.FrontAssignments.IsEmpty()
		&& Migrated.OperationOrders.IsEmpty() && Migrated.Engagements.IsEmpty()
		&& Migrated.BattlePackages.IsEmpty() && Migrated.BattleReports.IsEmpty());
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("Format-16-Session ist streng gültig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Migrated.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	FString SessionJson;
	TestTrue(TEXT("Format-16-Session wird serialisiert"), Migrated.ToJsonString(SessionJson, &Error));
	TestFalse(TEXT("Session dupliziert keine Operationsdefinitionen"),
		SessionJson.Contains(TEXT("orderDefinitions")) || SessionJson.Contains(TEXT("resolutionProfiles")));

	FMilWorldMapSession WrongRevision = Migrated;
	WrongRevision.OperationsPackageRevision = TEXT("wk7-m1-incompatible");
	FString WrongJson;
	FMilWorldMapSession Rejected;
	TestTrue(TEXT("inkompatible Session wird serialisiert"), WrongRevision.ToJsonString(WrongJson, &Error));
	TestFalse(TEXT("inkompatible Operationsrevision wird beim Laden abgewiesen"),
		FMilWorldMapSession::FromJsonString(WrongJson, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Rejected, &Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapDynamicFrontSectionsTest,
	"MilSim.WorldMap.WK7.DynamicFrontSections",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapDynamicFrontSectionsTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}

	FMilWorldMapSession Session;
	if (!Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Session.InitializePersonnelFromPackage(UnitValues);
	Session.InitializeEquipmentFromPackage(UnitValues);
	Session.InitializeReadinessFromPackage(UnitValues);
	Session.OperationsPackageId = Operations.PackageId;
	Session.OperationsPackageRevision = Operations.PackageRevision;
	const int32 InitialChanges = Session.RebuildFrontSections(Map, Forces, Operations,
		TEXT("Fiktive WK7-M2-Erstbildung"), &Error);
	TestTrue(FString::Printf(TEXT("freie Pilotfront wird in Abschnitte gegliedert: %s"), *Error),
		InitialChanges > 0 && Session.FrontSections.Num() >= 3);
	TestEqual(TEXT("jede Erstbildung besitzt eine Historienrevision"),
		Session.FrontSectionRevisions.Num(), Session.FrontSections.Num());
	for (int32 Index = 0; Index < Session.FrontSections.Num(); ++Index)
	{
		const FMilStrategicFrontSection& Section = Session.FrontSections[Index];
		TestTrue(TEXT("Abschnitt ist ein Entfernungsintervall statt eines Polygons"),
			Section.EndDistanceKm > Section.StartDistanceKm
			&& Section.EndDistanceKm - Section.StartDistanceKm <= Operations.MaximumSectionLengthKm + 0.001);
		if (Index > 0 && Session.FrontSections[Index - 1].FrontId == Section.FrontId)
			TestTrue(TEXT("Abschnitte schließen lückenlos aneinander an"),
				FMath::IsNearlyEqual(Session.FrontSections[Index - 1].EndDistanceKm,
					Section.StartDistanceKm, 0.001));
	}
	const TArray<FMilStrategicFrontSection> InitialSections = Session.FrontSections;
	const int32 InitialHistoryCount = Session.FrontSectionRevisions.Num();
	TestEqual(TEXT("unveränderte Neuberechnung ist idempotent"),
		Session.RebuildFrontSections(Map, Forces, Operations, TEXT("Unveränderte WK7-M2-Neuberechnung"), &Error), 0);
	TestEqual(TEXT("idempotente Neuberechnung erzeugt keine Historie"),
		Session.FrontSectionRevisions.Num(), InitialHistoryCount);
	for (int32 Index = 0; Index < InitialSections.Num(); ++Index)
		TestTrue(TEXT("unveränderte Neuberechnung erhält ID und Revision"),
			Session.FrontSections[Index].Id == InitialSections[Index].Id
			&& Session.FrontSections[Index].Revision == InitialSections[Index].Revision);

	FMilFrontLine* Front = Session.FrontLines.IsEmpty() ? nullptr : &Session.FrontLines[0];
	if (!Front || Front->Points.Num() < 3)
	{
		AddError(TEXT("Fiktive Frontvorlage fehlt"));
		return true;
	}
	const FMilGeoCoordinate ShiftedMiddle(Front->Points[1].Latitude + 0.12,
		Front->Points[1].Longitude + 0.08);
	TestTrue(TEXT("freie Frontlinie kann innerhalb einer Verwaltungsregion verschoben werden"),
		Session.MoveFrontPoint(Front->Id, 1, ShiftedMiddle, TEXT("Fiktive WK7-M2-Frontverschiebung")));
	const int32 ShiftChanges = Session.RebuildFrontSections(Map, Forces, Operations,
		TEXT("Abschnitte nach Frontverschiebung aktualisiert"), &Error);
	TestTrue(TEXT("Frontverschiebung revisioniert betroffene Abschnitte"), ShiftChanges > 0);
	int32 RetainedIds = 0;
	for (const FMilStrategicFrontSection& Section : Session.FrontSections)
		RetainedIds += InitialSections.ContainsByPredicate([&Section](const auto& Initial)
		{
			return Initial.Id == Section.Id;
		});
	TestTrue(TEXT("räumliche Überlappung erhält stabile Abschnitts-IDs"), RetainedIds > 0);

	const int32 BeforeSplitCount = Session.FrontSections.Num();
	FMilStrategicOperationsPackage SplitRules = Operations;
	SplitRules.MaximumSectionLengthKm = 25.0;
	const int32 SplitChanges = Session.RebuildFrontSections(Map, Forces, SplitRules,
		TEXT("Fiktive WK7-M2-Abschnittsteilung"), &Error);
	TestTrue(TEXT("kleinere Maximallänge teilt Abschnitte"),
		SplitChanges > 0 && Session.FrontSections.Num() > BeforeSplitCount);
	TestTrue(TEXT("Teilung wird ausdrücklich historisiert"),
		Session.FrontSectionRevisions.ContainsByPredicate([](const auto& Revision)
		{
			return Revision.Type == EMilStrategicFrontSectionChangeType::Split;
		}));

	FMilStrategicOperationsPackage MergeRules = Operations;
	MergeRules.MaximumSectionLengthKm = 500.0;
	const int32 MergeChanges = Session.RebuildFrontSections(Map, Forces, MergeRules,
		TEXT("Fiktive WK7-M2-Abschnittsvereinigung"), &Error);
	TestTrue(TEXT("größere Maximallänge vereinigt Abschnitte"),
		MergeChanges > 0 && Session.FrontSections.Num() == 1);
	TestTrue(TEXT("Vereinigung wird ausdrücklich historisiert"),
		Session.FrontSectionRevisions.ContainsByPredicate([](const auto& Revision)
		{
			return Revision.Type == EMilStrategicFrontSectionChangeType::Merged;
		}));
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("vereinigter Frontzustand ist streng gültig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, MergeRules, Errors));
	FMilWorldMapSession AtomicFailure = Session;
	FMilFrontLine InvalidFront = AtomicFailure.FrontLines[0];
	InvalidFront.Id = TEXT("front:fictional:wk7-invalid");
	InvalidFront.SideBStateId = TEXT("state:missing");
	AtomicFailure.FrontLines.Add(MoveTemp(InvalidFront));
	const TArray<FMilStrategicFrontSection> SectionsBeforeFailure = AtomicFailure.FrontSections;
	const int32 HistoryBeforeFailure = AtomicFailure.FrontSectionRevisions.Num();
	TestEqual(TEXT("ungültige zweite Front bricht die gesamte Neuberechnung ab"),
		AtomicFailure.RebuildFrontSections(Map, Forces, Operations,
			TEXT("Absichtlich ungültiger Atomaritätstest"), &Error), INDEX_NONE);
	bool bSectionsUnchanged = AtomicFailure.FrontSections.Num() == SectionsBeforeFailure.Num();
	for (int32 Index = 0; bSectionsUnchanged && Index < SectionsBeforeFailure.Num(); ++Index)
	{
		bSectionsUnchanged = AtomicFailure.FrontSections[Index].Id == SectionsBeforeFailure[Index].Id
			&& AtomicFailure.FrontSections[Index].Revision == SectionsBeforeFailure[Index].Revision
			&& FMath::IsNearlyEqual(AtomicFailure.FrontSections[Index].StartDistanceKm,
				SectionsBeforeFailure[Index].StartDistanceKm)
			&& FMath::IsNearlyEqual(AtomicFailure.FrontSections[Index].EndDistanceKm,
				SectionsBeforeFailure[Index].EndDistanceKm);
	}
	TestTrue(TEXT("Fehlschlag lässt Abschnitte und Historie unverändert"), bSectionsUnchanged
		&& AtomicFailure.FrontSectionRevisions.Num() == HistoryBeforeFailure);

	const FMilWorldMapRegion* Bavaria = Map.FindRegion(TEXT("region:de:de-by"));
	const FMilWorldMapRegion* Saxony = Map.FindRegion(TEXT("region:de:de-sn"));
	if (!Bavaria || !Saxony)
	{
		AddError(TEXT("Regionen für den Durchquerungstest fehlen"));
		return true;
	}
	FMilWorldMapSession Crossing = Session;
	Crossing.FrontSections.Reset();
	Crossing.FrontSectionRevisions.Reset();
	Crossing.FrontLines.SetNum(1);
	Crossing.FrontLines[0].Id = TEXT("front:fictional:wk7-cross-region");
	Crossing.FrontLines[0].SideAStateId = TEXT("state:de");
	Crossing.FrontLines[0].SideBStateId = TEXT("state:at");
	Crossing.FrontLines[0].Points = {Bavaria->LabelPosition(), Saxony->LabelPosition()};
	Crossing.FrontLines[0].ContestedWidthKm = 12.0;
	Crossing.FrontLines[0].Revision = 1;
	TestTrue(TEXT("Frontabschnitte werden über Verwaltungsgrenzen hinweg gebildet"),
		Crossing.RebuildFrontSections(Map, Forces, Operations,
			TEXT("Fiktive WK7-M2-Regionsdurchquerung"), &Error) > 0);
	TSet<FName> CrossedRegions;
	for (const FMilStrategicFrontSection& Section : Crossing.FrontSections)
		for (FName RegionId : Section.RegionIds) CrossedRegions.Add(RegionId);
	TestTrue(TEXT("freie Front referenziert beide Verwaltungsregionen ohne Kartenzerlegung"),
		CrossedRegions.Contains(Bavaria->Id) && CrossedRegions.Contains(Saxony->Id));

	FMilWorldMapSession Compatible = Crossing;
	Compatible.OperationsPackageRevision = TEXT("wk7-m1-7d5568a5b831");
	FString CompatibleJson;
	FMilWorldMapSession Upgraded;
	TestTrue(TEXT("M1-Session wird serialisiert"), Compatible.ToJsonString(CompatibleJson, &Error));
	TestTrue(FString::Printf(TEXT("kompatible M1-Operationsbindung wird auf M2 angehoben: %s"), *Error),
		FMilWorldMapSession::FromJsonString(CompatibleJson, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Upgraded, &Error));
	TestEqual(TEXT("M2-Session bindet aktuelle Operationsrevision"),
		Upgraded.OperationsPackageRevision, Operations.PackageRevision);

	FMilWorldMapSession Broken = Crossing;
	Broken.FrontSectionRevisions.Last().EndDistanceKm += 1.0;
	Errors.Reset();
	TestFalse(TEXT("manipulierte Abschnittshistorie wird abgewiesen"),
		Broken.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapOperationsOrdersTest,
	"MilSim.WorldMap.WK7.AssignmentsAndOperationOrders",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapOperationsOrdersTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}

	FMilWorldMapSession Session;
	if (!Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Session.InitializePersonnelFromPackage(UnitValues);
	Session.InitializeEquipmentFromPackage(UnitValues);
	Session.InitializeReadinessFromPackage(UnitValues);
	Session.OperationsPackageId = Operations.PackageId;
	Session.OperationsPackageRevision = Operations.PackageRevision;
	TestTrue(TEXT("M3 bildet Frontabschnitte fuer die fiktiven Operationsseiten"),
		Session.RebuildFrontSections(Map, Forces, Operations, TEXT("WK7-M3 Testfront"), &Error) > 0);
	const FMilStrategicFrontSection* Section = Session.FrontSections.FindByPredicate([](const auto& Candidate)
	{
		return Candidate.SideAActorId == TEXT("actor:exercise:blue")
			|| Candidate.SideBActorId == TEXT("actor:exercise:blue");
	});
	const FMilStrategicFormation* Formation = Session.Formations.FindByPredicate([](const auto& Candidate)
	{
		return Candidate.ActorId == TEXT("actor:exercise:blue")
			&& Candidate.Condition.Availability == EMilStrategicAvailability::Active;
	});
	if (!Section || !Formation)
	{
		AddError(TEXT("Fiktiver blauer Frontabschnitt oder Verband fehlt"));
		return true;
	}
	const FName FormationId = Formation->Id;
	const FName SectionId = Section->Id;
	const FDateTime ReadyAt = Session.CurrentTime + FTimespan::FromHours(6.0);
	const FDateTime ReleaseAt = Session.CurrentTime + FTimespan::FromDays(5.0);
	TestTrue(FString::Printf(TEXT("autorisierte Zuweisung wird angelegt: %s"), *Error),
		Session.SetFrontAssignment(Forces, Operations, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, TEXT("front-assignment:test:blue-main"), SectionId,
			FormationId, EMilStrategicFrontAssignmentRole::MainEffort, 0.6, ReadyAt, ReleaseAt, 0,
			TEXT("WK7-M3 fiktive Schwerpunktzuweisung"), &Error));
	TestEqual(TEXT("Zuweisung beginnt mit Revision eins"), Session.FrontAssignments[0].Revision, 1);
	TestEqual(TEXT("Zuweisung besitzt eine unveraenderliche Historienzeile"),
		Session.FrontAssignmentRevisions.Num(), 1);
	TestFalse(TEXT("Doppelbelegung ueber hundert Prozent wird abgewiesen"),
		Session.SetFrontAssignment(Forces, Operations, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, TEXT("front-assignment:test:blue-duplicate"), SectionId,
			FormationId, EMilStrategicFrontAssignmentRole::Supporting, 0.5, ReadyAt, ReleaseAt, 0,
			TEXT("Absichtlicher Doppelbelegungstest"), &Error));
	TestFalse(TEXT("fremder Akteur darf blauen Verband nicht zuweisen"),
		Session.SetFrontAssignment(Forces, Operations, TEXT("actor:exercise:red"),
			EMilStrategicControlMode::AI, TEXT("front-assignment:test:unauthorized"), SectionId,
			FormationId, EMilStrategicFrontAssignmentRole::Supporting, 0.1, ReadyAt, ReleaseAt, 0,
			TEXT("Absichtlicher Autorisierungstest"), &Error));

	FMilStrategicOperationOrder Order;
	Order.Id = TEXT("operation-order:test:blue-hold");
	Order.DefinitionId = TEXT("operation-order-type:hold-front");
	Order.RequestingActorId = TEXT("actor:exercise:blue");
	Order.SectionId = SectionId;
	Order.FormationIds = {FormationId};
	Order.AssemblyNodeId = Formation->CurrentNodeId;
	Order.EarliestStart = ReadyAt;
	Order.ExpectedEnd = ReleaseAt;
	Order.MainEffort = 0.75;
	Order.RulesOfEngagementId = TEXT("roe:test:defensive");
	Order.AbortConditions.MinimumReadiness = 0.25;
	Order.AbortConditions.MinimumSupply = 0.20;
	Order.AbortConditions.LatestEnd = ReleaseAt;
	Order.Status = EMilStrategicOperationOrderStatus::Issued;
	TestTrue(FString::Printf(TEXT("autorisierter Halteauftrag wird ausgegeben: %s"), *Error),
		Session.SetOperationOrder(Map, Forces, Operations, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, Order, 0, TEXT("WK7-M3 fiktiver Halteauftrag"), &Error));
	TestFalse(TEXT("veraltete Sollrevision verhindert verlorenes Update"),
		Session.TransitionOperationOrder(Forces, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, Order.Id, EMilStrategicOperationOrderStatus::Preparing,
			0, TEXT("Absichtlich veraltete Revision"), &Error));
	TestTrue(TEXT("Auftrag wechselt autorisiert in Vorbereitung"),
		Session.TransitionOperationOrder(Forces, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, Order.Id, EMilStrategicOperationOrderStatus::Preparing,
			1, TEXT("Vorbereitung begonnen"), &Error));
	TestTrue(TEXT("Auftrag wechselt autorisiert auf aktiv"),
		Session.TransitionOperationOrder(Forces, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, Order.Id, EMilStrategicOperationOrderStatus::Active,
			2, TEXT("Frontauftrag aktiviert"), &Error));
	TestEqual(TEXT("Statuswechsel sind vollstaendig historisiert"),
		Session.OperationOrderRevisions.Num(), 3);
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M3-Session ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));

	FString Json;
	FMilWorldMapSession RoundTrip;
	TestTrue(TEXT("M3-Session wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("M3-Zuweisungen, Auftrag und Historie bestehen Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Logistics,
			UnitValues, Operations, RoundTrip, &Error));
	TestTrue(TEXT("Roundtrip erhaelt aktuellen Auftrag und alle Revisionen"),
		RoundTrip.OperationOrders.Num() == 1 && RoundTrip.OperationOrders[0].Revision == 3
		&& RoundTrip.FrontAssignmentRevisions.Num() == 1
		&& RoundTrip.OperationOrderRevisions.Num() == 3);
	FMilWorldMapSession Tampered = Session;
	Tampered.OperationOrderRevisions.Last().State.Status = EMilStrategicOperationOrderStatus::Cancelled;
	Errors.Reset();
	TestFalse(TEXT("manipulierte Auftragshistorie wird abgewiesen"),
		Tampered.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapEngagementCandidatesTest,
	"MilSim.WorldMap.WK7.ContactAndEngagementCandidates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapEngagementCandidatesTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	if (!Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Session.InitializePersonnelFromPackage(UnitValues);
	Session.InitializeEquipmentFromPackage(UnitValues);
	Session.InitializeReadinessFromPackage(UnitValues);
	Session.OperationsPackageId = Operations.PackageId;
	Session.OperationsPackageRevision = Operations.PackageRevision;
	if (Session.RebuildFrontSections(Map, Forces, Operations, TEXT("WK7-M4 Testfront"), &Error) <= 0)
	{
		AddError(Error.IsEmpty() ? TEXT("WK7-M4 Frontabschnitte fehlen") : Error);
		return true;
	}
	const FMilStrategicFrontSection* Section = Session.FrontSections.FindByPredicate([](const auto& Candidate)
	{
		return Candidate.SideAActorId == TEXT("actor:exercise:blue")
			&& Candidate.SideBActorId == TEXT("actor:exercise:red");
	});
	TArray<FMilStrategicFormation*> Blue;
	FMilStrategicFormation* Red = nullptr;
	for (FMilStrategicFormation& Formation : Session.Formations)
	{
		if (Formation.Condition.Availability != EMilStrategicAvailability::Active) continue;
		if (Formation.ActorId == TEXT("actor:exercise:blue") && Blue.Num() < 2) Blue.Add(&Formation);
		if (!Red && Formation.ActorId == TEXT("actor:exercise:red")) Red = &Formation;
	}
	if (!Section || Blue.Num() < 2 || !Red)
	{
		AddError(TEXT("WK7-M4 benoetigt Abschnitt, zwei blaue und einen roten Verband"));
		return true;
	}
	const FName SectionId = Section->Id;
	const FName BlueAId = Blue[0]->Id;
	const FName BlueBId = Blue[1]->Id;
	const FName RedId = Red->Id;
	const FName RedNodeId = Red->CurrentNodeId;
	const FMilGeoCoordinate Center = Session.FrontLines[0].Points[0];
	Blue[0]->Condition.EarliestAvailability = Session.CurrentTime;
	Blue[1]->Condition.EarliestAvailability = Session.CurrentTime;
	Red->Condition.EarliestAvailability = Session.CurrentTime;
	Blue[0]->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude - 0.01);
	Blue[1]->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude - 0.005);
	Red->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude + 0.01);
	const FDateTime ReleaseAt = Session.CurrentTime + FTimespan::FromDays(5.0);
	auto Assign = [&](FName Id, FName ActorId, EMilStrategicControlMode Mode, FName FormationId, double Fraction)
	{
		return Session.SetFrontAssignment(Forces, Operations, ActorId, Mode, Id, SectionId, FormationId,
			EMilStrategicFrontAssignmentRole::MainEffort, Fraction, Session.CurrentTime, ReleaseAt, 0,
			TEXT("WK7-M4 Kontaktzuweisung"), &Error);
	};
	TestTrue(TEXT("erster blauer Kontaktverband wird zugewiesen"), Assign(TEXT("front-assignment:m4:blue-a"),
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, BlueAId, 0.5));
	TestTrue(TEXT("zweiter blauer Kontaktverband wird zugewiesen"), Assign(TEXT("front-assignment:m4:blue-b"),
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, BlueBId, 0.4));
	TestTrue(TEXT("roter Kontaktverband wird durch dieselbe KI-Befehlsgrenze zugewiesen"),
		Assign(TEXT("front-assignment:m4:red"), TEXT("actor:exercise:red"),
			EMilStrategicControlMode::AI, RedId, 0.6));

	TestEqual(TEXT("raeumlicher Kontakt erzeugt im Frieden kein Gefecht"),
		Session.RebuildEngagementCandidates(Forces, Operations,
			TEXT("WK7-M4 Friedenskontrolle"), &Error), 0);
	TestTrue(TEXT("Friedenskontrolle laesst Gefechtsliste leer"), Session.Engagements.IsEmpty());
	const FMilDiplomaticRelationState* InitialRelation =
		Session.FindDiplomaticRelation(TEXT("actor:exercise:blue"), TEXT("actor:exercise:red"));
	if (InitialRelation && InitialRelation->FormalState == EMilDiplomaticFormalState::Peace)
	{
		TestTrue(TEXT("fiktive Uebungsbeziehung wird in Konflikt gesetzt"),
			Session.UpdateDiplomaticRelation(Forces, TEXT("actor:exercise:blue"),
				EMilStrategicControlMode::Human, TEXT("actor:exercise:red"),
				EMilDiplomaticFormalState::Conflict, EMilDiplomaticAttitude::Hostile,
				true, 0.0, 1.0, 1.0, TEXT("WK7-M4 fiktiver Konflikt"), &Error));
	}
	TArray<FName> BlockingAgreementIds;
	for (const FMilDiplomaticAgreementState& Agreement : Session.DiplomaticAgreements)
	{
		if (!Agreement.bActive || !Agreement.SignatoryActorIds.Contains(TEXT("actor:exercise:blue"))
			|| !Agreement.SignatoryActorIds.Contains(TEXT("actor:exercise:red"))) continue;
		const FMilPoliticalAgreementTemplate* AgreementTemplate = Politics.AgreementTemplates.FindByPredicate(
			[&Agreement](const FMilPoliticalAgreementTemplate& Candidate)
			{
				return Candidate.Id == Agreement.TemplateId;
			});
		if (AgreementTemplate && (AgreementTemplate->Type == EMilPoliticalAgreementType::Alliance
			|| AgreementTemplate->Type == EMilPoliticalAgreementType::NonAggression
			|| AgreementTemplate->Type == EMilPoliticalAgreementType::Neutrality))
			BlockingAgreementIds.Add(Agreement.Id);
	}
	for (FName AgreementId : BlockingAgreementIds)
	{
		TestTrue(TEXT("fiktiver Schutzvertrag wird vor dem Krieg autorisiert beendet"),
			Session.TerminateDiplomaticAgreement(Forces, TEXT("actor:exercise:blue"),
				EMilStrategicControlMode::Human, AgreementId,
				TEXT("WK7-M4 fiktiver Test beendet Schutzvertrag"), &Error));
	}
	const bool bWarDeclared = Session.DeclareWar(Forces, Politics, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, TEXT("actor:exercise:red"),
			TEXT("WK7-M4 fiktiver Kontaktkrieg"), &Error);
	TestTrue(FString::Printf(TEXT("fiktiver Krieg wird formal erklaert: %s"), *Error), bWarDeclared);
	if (!bWarDeclared) return true;
	FMilWorldMapSession OrderDriven = Session;

	const int32 InitialCandidates = Session.RebuildEngagementCandidates(Forces, Operations,
		TEXT("WK7-M4 raeumlicher Kontakt"), &Error);
	TestEqual(TEXT("zwei benachbarte Kontakte werden zu einem Kandidaten gebuendelt"), InitialCandidates, 1);
	TestTrue(TEXT("gebuendelter Kandidat enthaelt beide Seiten und drei Verbaende"),
		Session.Engagements.Num() == 1 && Session.Engagements[0].FormationIds.Num() == 3
		&& Session.Engagements[0].Status == EMilStrategicEngagementStatus::AwaitingDecision
		&& Session.Engagements[0].Trigger == EMilStrategicEngagementTrigger::SpatialContact);
	if (Session.Engagements.IsEmpty())
	{
		AddError(FString::Printf(TEXT("Kein Kandidat nach Kontaktpruefung: %s"), *Error));
		return true;
	}
	TestEqual(TEXT("unveraenderte Kontaktpruefung ist idempotent"),
		Session.RebuildEngagementCandidates(Forces, Operations,
			TEXT("WK7-M4 idempotente Kontaktpruefung"), &Error), 0);
	const FName EngagementId = Session.Engagements[0].Id;
	Red = Session.FindFormation(RedId);
	Red->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude + 2.0);
	TestEqual(TEXT("Kontaktabbruch storniert offenen Kandidaten genau einmal"),
		Session.RebuildEngagementCandidates(Forces, Operations,
			TEXT("WK7-M4 Kontakt verloren"), &Error), 1);
	TestTrue(TEXT("verlorener Kontakt ist storniert"),
		Session.FindEngagement(EngagementId)->Status == EMilStrategicEngagementStatus::Cancelled);
	Session.FindFormation(BlueAId)->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude + 3.0);
	Session.FindFormation(BlueBId)->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude + 3.005);
	Red->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude + 3.01);
	TestEqual(TEXT("nahe Gegner ausserhalb des Abschnittskorridors erzeugen kein Gefecht"),
		Session.RebuildEngagementCandidates(Forces, Operations,
			TEXT("WK7-M4 ausserhalb des Frontkorridors"), &Error), 0);
	Session.FindFormation(BlueAId)->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude - 0.01);
	Session.FindFormation(BlueBId)->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude - 0.005);
	Red->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude + 0.01);
	TestEqual(TEXT("erneuter Kontakt reaktiviert dieselbe stabile ID"),
		Session.RebuildEngagementCandidates(Forces, Operations,
			TEXT("WK7-M4 Kontakt wiederhergestellt"), &Error), 1);
	FMilStrategicEngagement* Reopened = Session.FindEngagement(EngagementId);
	TestTrue(TEXT("reaktivierter Kandidat wartet wieder auf Entscheidung"), Reopened
		&& Reopened->Status == EMilStrategicEngagementStatus::AwaitingDecision && Reopened->Revision == 3);
	TestFalse(TEXT("veraltete Sollrevision kann keinen Aufloesungsmodus waehlen"),
		Session.DecideEngagementResolution(Forces, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, EngagementId, EMilStrategicBattleResolutionMode::Aggregated,
			1, TEXT("Absichtlich veraltete Entscheidung"), &Error));
	TestTrue(TEXT("autorisierte Seite waehlt aggregierte Aufloesung"),
		Session.DecideEngagementResolution(Forces, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, EngagementId, EMilStrategicBattleResolutionMode::Aggregated,
			3, TEXT("WK7-M4 aggregierte Entscheidung"), &Error));
	TestEqual(TEXT("laufendes Gefecht wird nicht doppelt neu erzeugt"),
		Session.RebuildEngagementCandidates(Forces, Operations,
			TEXT("WK7-M4 Schutz vor Doppelaufloesung"), &Error), 0);

	FMilStrategicFormation* OrderBlue = OrderDriven.FindFormation(BlueAId);
	FMilStrategicFormation* OrderRed = OrderDriven.FindFormation(RedId);
	OrderBlue->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude - 1.0);
	OrderRed->Position = FMilGeoCoordinate(Center.Latitude, Center.Longitude + 0.01);
	FMilStrategicOperationOrder Attack;
	Attack.Id = TEXT("operation-order:m4:attack-contact");
	Attack.DefinitionId = TEXT("operation-order-type:attack");
	Attack.RequestingActorId = TEXT("actor:exercise:blue");
	Attack.SectionId = SectionId;
	Attack.FormationIds = {BlueAId};
	Attack.Axis = {OrderBlue->Position, OrderRed->Position};
	Attack.ObjectiveId = RedNodeId;
	Attack.AssemblyNodeId = OrderBlue->CurrentNodeId;
	Attack.EarliestStart = OrderDriven.CurrentTime;
	Attack.ExpectedEnd = ReleaseAt;
	Attack.MainEffort = 1.0;
	Attack.RulesOfEngagementId = TEXT("roe:test:attack");
	Attack.AbortConditions.LatestEnd = ReleaseAt;
	Attack.Status = EMilStrategicOperationOrderStatus::Issued;
	TestTrue(TEXT("Angriffsauftrag fuer achsengetriebenen Kontakt wird ausgegeben"),
		OrderDriven.SetOperationOrder(Map, Forces, Operations, TEXT("actor:exercise:blue"),
			EMilStrategicControlMode::Human, Attack, 0, TEXT("WK7-M4 Testangriff"), &Error));
	TestTrue(TEXT("Angriffsauftrag geht in Vorbereitung"), OrderDriven.TransitionOperationOrder(
		Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, Attack.Id,
		EMilStrategicOperationOrderStatus::Preparing, 1, TEXT("Testangriff vorbereiten"), &Error));
	TestTrue(TEXT("Angriffsauftrag wird aktiv"), OrderDriven.TransitionOperationOrder(
		Forces, TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, Attack.Id,
		EMilStrategicOperationOrderStatus::Active, 2, TEXT("Testangriff aktivieren"), &Error));
	TestEqual(TEXT("Angriffsachse am verteidigten Raum erzeugt Kontakt trotz grosser Ausgangsdistanz"),
		OrderDriven.RebuildEngagementCandidates(Forces, Operations,
			TEXT("WK7-M4 auftragsgetriebener Kontakt"), &Error), 1);
	TestTrue(TEXT("Kandidat nennt Auftrag und erklaert auftragsgetriebenen Ausloeser"),
		OrderDriven.Engagements.Num() == 1
		&& OrderDriven.Engagements[0].Trigger == EMilStrategicEngagementTrigger::OrderReachedDefendedArea
		&& OrderDriven.Engagements[0].SourceOrderIds.Contains(Attack.Id)
		&& !OrderDriven.Engagements[0].TriggerExplanation.IsEmpty());

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M4-Session ist streng gueltig: %s"), *FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	FString Json;
	FMilWorldMapSession RoundTrip;
	TestTrue(TEXT("M4-Session wird serialisiert"), Session.ToJsonString(Json, &Error));
	TestTrue(FString::Printf(TEXT("offenes/aufzuloesendes Gefecht besteht Roundtrip: %s"), *Error),
		FMilWorldMapSession::FromJsonString(Json, Map, Forces, Politics, Logistics,
			UnitValues, Operations, RoundTrip, &Error));
	FMilWorldMapSession Tampered = Session;
	Tampered.EngagementRevisions.Last().State.Status = EMilStrategicEngagementStatus::Cancelled;
	Errors.Reset();
	TestFalse(TEXT("manipulierte Gefechtshistorie wird abgewiesen"),
		Tampered.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapBattlePackageTest,
	"MilSim.WorldMap.WK7.BattlePackageAndTacticalTransition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapBattlePackageTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	FMilWorldMapSession Session;
	if (!Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Session.InitializePersonnelFromPackage(UnitValues);
	Session.InitializeEquipmentFromPackage(UnitValues);
	Session.InitializeReadinessFromPackage(UnitValues);
	Session.OperationsPackageId = Operations.PackageId;
	Session.OperationsPackageRevision = Operations.PackageRevision;
	if (Session.RebuildFrontSections(Map, Forces, Operations, TEXT("WK7-M5 Testfront"), &Error) <= 0)
	{
		AddError(Error.IsEmpty() ? TEXT("WK7-M5 Frontabschnitte fehlen") : Error);
		return true;
	}
	const FMilStrategicFrontSection* Section = Session.FrontSections.FindByPredicate([](const auto& Candidate)
	{
		return Candidate.SideAActorId == TEXT("actor:exercise:blue")
			&& Candidate.SideBActorId == TEXT("actor:exercise:red")
			&& Candidate.RegionIds.Contains(TEXT("region:de"));
	});
	const FMilStrategicFormation* Blue = Session.Formations.FindByPredicate([](const auto& Formation)
	{
		return Formation.ActorId == TEXT("actor:exercise:blue")
			&& Formation.Condition.Availability == EMilStrategicAvailability::Active;
	});
	const FMilStrategicFormation* Red = Session.Formations.FindByPredicate([](const auto& Formation)
	{
		return Formation.ActorId == TEXT("actor:exercise:red")
			&& Formation.Condition.Availability == EMilStrategicAvailability::Active;
	});
	if (!Section || !Blue || !Red)
	{
		AddError(TEXT("WK7-M5 benoetigt deutschen Frontabschnitt sowie blauen und roten Verband"));
		return true;
	}
	const FName SectionId = Section->Id;
	const FName BlueId = Blue->Id;
	const FName RedId = Red->Id;

	FMilStrategicEngagement Engagement;
	Engagement.Id = TEXT("engagement:test:wk7-m5");
	Engagement.SectionId = SectionId;
	Engagement.SideAActorId = TEXT("actor:exercise:blue");
	Engagement.SideBActorId = TEXT("actor:exercise:red");
	Engagement.FormationIds = {BlueId, RedId};
	Engagement.InitiatorActorId = Engagement.SideAActorId;
	Engagement.Center = Session.FrontLines[0].Points[0];
	Engagement.RadiusKm = Operations.ContactDistanceKm;
	Engagement.WindowStart = Session.CurrentTime;
	Engagement.WindowEnd = Session.CurrentTime + FTimespan::FromHours(12.0);
	Engagement.SourceSectionRevision = Section->Revision;
	Engagement.SourceRelationRevision = 1;
	Engagement.ClosestDistanceKm = 1.0;
	Engagement.TriggerExplanation = TEXT("Fiktiver WK7-M5 materialisierbarer Kontakt");
	Engagement.Status = EMilStrategicEngagementStatus::Resolving;
	Engagement.ResolutionMode = EMilStrategicBattleResolutionMode::Aggregated;
	Engagement.Revision = 1;
	Engagement.ChangedAt = Session.CurrentTime;
	Engagement.ChangeReason = TEXT("WK7-M5 aggregierte Testentscheidung");
	Session.Engagements.Add(Engagement);
	FMilStrategicEngagementRevision EngagementRevision;
	EngagementRevision.EngagementId = Engagement.Id;
	EngagementRevision.Revision = Engagement.Revision;
	EngagementRevision.Type = EMilStrategicOperationsChangeType::Created;
	EngagementRevision.State = Engagement;
	EngagementRevision.RequestingActorId = Engagement.SideAActorId;
	EngagementRevision.ChangedAt = Engagement.ChangedAt;
	EngagementRevision.Reason = Engagement.ChangeReason;
	Session.EngagementRevisions.Add(EngagementRevision);
	FMilWorldMapSession TacticalSession = Session;

	const FMilStrategicFormationSupplyState* InitialBlueSupply = Session.FindFormationSupply(BlueId);
	if (!InitialBlueSupply || InitialBlueSupply->Inventory.Amounts.IsEmpty())
	{
		AddError(TEXT("WK7-M5 Testverband besitzt keinen Ausgangsbestand"));
		return true;
	}
	const FName CheckedResource = InitialBlueSupply->Inventory.Amounts[0].ResourceId;
	const int64 AvailableBefore = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueId, CheckedResource, true);
	const double StartSeconds = FPlatformTime::Seconds();
	FMilStrategicBattlePackageRecord Package;
	TestTrue(FString::Printf(TEXT("Battle-Package wird atomar materialisiert: %s"), *Error),
		Session.MaterializeBattlePackage(Map, Forces, Politics, Logistics, UnitValues, Operations,
			Engagement.Id, 1, TEXT("WK7-M5 Ressourcen fuer Gefecht binden"), Package, &Error));
	const double MaterializeMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK7-M5 Battle-Package materialisiert in %.3f ms"), MaterializeMs));
	TestTrue(FString::Printf(TEXT("Battle-Package bleibt unter 100 ms: %.3f ms"), MaterializeMs),
		MaterializeMs < 100.0);
	TestTrue(TEXT("Paket bindet Gefecht, Karte, Profil und beide Verbaende"),
		Package.EngagementId == Engagement.Id && Package.ContentHash.Len() == 64
		&& Package.BattleMapId == TEXT("battle-map:fictional:central-europe-brigade")
		&& Package.ResolutionProfileId == TEXT("resolution-profile:aggregated-default")
		&& Package.Formations.Num() == 2 && !Package.ResourceReservations.IsEmpty());
	TestTrue(TEXT("Feindbilder sind je Seite getrennt und nur kontaktbestaetigt"),
		Package.SideAKnownEnemyFormationIds == TArray<FName>({RedId})
		&& Package.SideBKnownEnemyFormationIds == TArray<FName>({BlueId}));
	const FMilStrategicBattleResourceReservation* CheckedReservation =
		Package.ResourceReservations.FindByPredicate([BlueId, CheckedResource](const auto& Reservation)
		{
			return Reservation.FormationId == BlueId && Reservation.ResourceId == CheckedResource;
		});
	TestTrue(TEXT("Verbrauchsobergrenze ueberschreitet keinen freien Ausgangsbestand"),
		CheckedReservation && CheckedReservation->MaximumConsumption > 0
		&& CheckedReservation->MaximumConsumption <= AvailableBefore
		&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
			BlueId, CheckedResource, true) == AvailableBefore - CheckedReservation->MaximumConsumption);

	FString PackageJson;
	FMilStrategicBattlePackageRecord PackageRoundTrip;
	TestTrue(TEXT("Battle-Package wird als eigenes JSON serialisiert"), Package.ToJsonString(PackageJson, &Error));
	TestTrue(FString::Printf(TEXT("Battle-Package besteht Hash-geprueften JSON-Roundtrip: %s"), *Error),
		FMilStrategicBattlePackageRecord::FromJsonString(PackageJson, PackageRoundTrip, &Error));
	TestEqual(TEXT("eigenstaendiger Roundtrip erhaelt Inhaltshash"),
		PackageRoundTrip.ContentHash, Package.ContentHash);
	FMilStrategicBattleTransitionRequest AggregatedTransition;
	TestTrue(FString::Printf(TEXT("aggregierter Uebergabe-Request entsteht: %s"), *Error),
		Session.BuildBattleTransitionRequest(Package.Id, AggregatedTransition, &Error));
	TestFalse(TEXT("aggregierte Aufloesung laedt kein taktisches Level"),
		AggregatedTransition.bRequiresLevelLoad);

	const int64 AvailableAfterFirst = Session.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueId, CheckedResource, true);
	FMilStrategicBattlePackageRecord Repeated;
	TestTrue(TEXT("wiederholte Materialisierung liefert idempotent dasselbe Paket"),
		Session.MaterializeBattlePackage(Map, Forces, Politics, Logistics, UnitValues, Operations,
			Engagement.Id, 1, TEXT("WK7-M5 Wiederholung"), Repeated, &Error)
		&& Repeated.ContentHash == Package.ContentHash && Session.BattlePackages.Num() == 1);
	TestEqual(TEXT("idempotente Wiederholung reserviert Ressourcen nicht doppelt"),
		Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
			BlueId, CheckedResource, true), AvailableAfterFirst);
	TestFalse(TEXT("veraltete Gefechtsrevision kann kein Paket erzeugen"),
		Session.MaterializeBattlePackage(Map, Forces, Politics, Logistics, UnitValues, Operations,
			Engagement.Id, 0, TEXT("WK7-M5 veraltet"), Repeated, &Error));

	TacticalSession.Engagements[0].ResolutionMode = EMilStrategicBattleResolutionMode::TacticalPlayer;
	TacticalSession.EngagementRevisions[0].State.ResolutionMode = EMilStrategicBattleResolutionMode::TacticalPlayer;
	FMilStrategicBattlePackageRecord TacticalPackage;
	TestTrue(TEXT("taktischer Modus materialisiert denselben Manifesttyp"),
		TacticalSession.MaterializeBattlePackage(Map, Forces, Politics, Logistics, UnitValues, Operations,
			Engagement.Id, 1, TEXT("WK7-M5 taktischer Uebergang"), TacticalPackage, &Error));
	FMilStrategicBattleTransitionRequest TacticalTransition;
	TestTrue(TEXT("taktischer Request besteht den Paket-Roundtrip"),
		TacticalSession.BuildBattleTransitionRequest(TacticalPackage.Id, TacticalTransition, &Error));
	TestTrue(TEXT("taktischer Request fordert Levelwechsel auf die datengetriebene Karte"),
		TacticalTransition.bRequiresLevelLoad
		&& TacticalTransition.MapAssetPath == TEXT("/Game/MilSim/Maps/L_World_Brigade"));

	FMilWorldMapSession NoMapSession = TacticalSession;
	NoMapSession.BattlePackages.Reset();
	FMilStrategicOperationsPackage NoMapOperations = Operations;
	NoMapOperations.BattleMapDefinitions.Reset();
	const int64 NoMapAvailableBefore = NoMapSession.GetResourceQuantity(
		EMilStrategicResourceContainerType::Formation, BlueId, CheckedResource, true);
	TestFalse(TEXT("fehlende taktische Kartenzuordnung wird sichtbar abgewiesen"),
		NoMapSession.MaterializeBattlePackage(Map, Forces, Politics, Logistics, UnitValues,
			NoMapOperations, Engagement.Id, 1, TEXT("WK7-M5 ohne Karte"), Repeated, &Error));
	TestTrue(TEXT("fehlgeschlagene Materialisierung bleibt atomar"),
		NoMapSession.BattlePackages.IsEmpty()
		&& NoMapSession.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
			BlueId, CheckedResource, true) == NoMapAvailableBefore);

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M5-Session ist streng gueltig: %s"), *FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	FString SessionJson;
	FMilWorldMapSession LoadedSession;
	TestTrue(TEXT("M5-Session wird serialisiert"), Session.ToJsonString(SessionJson, &Error));
	TestTrue(FString::Printf(TEXT("Paket und Reservierungen bestehen Save/Load: %s"), *Error),
		FMilWorldMapSession::FromJsonString(SessionJson, Map, Forces, Politics, Logistics,
			UnitValues, Operations, LoadedSession, &Error));
	TestTrue(TEXT("Save/Load erhaelt Paket und dessen Hash"), LoadedSession.BattlePackages.Num() == 1
		&& LoadedSession.BattlePackages[0].ContentHash == Package.ContentHash);
	FMilWorldMapSession Tampered = Session;
	Tampered.BattlePackages[0].RandomSeed++;
	FMilStrategicBattleTransitionRequest RejectedTransition;
	TestFalse(TEXT("manipuliertes Paket darf keinen Uebergabe-Request erzeugen"),
		Tampered.BuildBattleTransitionRequest(Package.Id, RejectedTransition, &Error));
	Errors.Reset();
	TestFalse(TEXT("manipuliertes Paket wird auch beim Laden streng abgewiesen"),
		Tampered.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapBattleResolutionTest,
	"MilSim.WorldMap.WK7.AIAndAggregatedBattleResolution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapBattleResolutionTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestEqual(TEXT("M6 definiert genau sechs datengetriebene Gefechtsphasen"),
		Operations.BattlePhaseDefinitions.Num(), 6);
	FMilWorldMapSession Base;
	if (!Base.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Base.InitializePersonnelFromPackage(UnitValues);
	Base.InitializeEquipmentFromPackage(UnitValues);
	Base.InitializeReadinessFromPackage(UnitValues);
	Base.OperationsPackageId = Operations.PackageId;
	Base.OperationsPackageRevision = Operations.PackageRevision;
	if (Base.RebuildFrontSections(Map, Forces, Operations, TEXT("WK7-M6 Testfront"), &Error) <= 0)
	{
		AddError(Error.IsEmpty() ? TEXT("WK7-M6 Frontabschnitte fehlen") : Error);
		return true;
	}
	const FMilStrategicFrontSection* Section = Base.FrontSections.FindByPredicate([](const auto& Candidate)
	{
		return Candidate.SideAActorId == TEXT("actor:exercise:blue")
			&& Candidate.SideBActorId == TEXT("actor:exercise:red")
			&& Candidate.RegionIds.Contains(TEXT("region:de"));
	});
	const FMilStrategicFormation* Blue = Base.Formations.FindByPredicate([](const auto& Formation)
	{
		return Formation.ActorId == TEXT("actor:exercise:blue")
			&& Formation.Condition.Availability == EMilStrategicAvailability::Active;
	});
	const FMilStrategicFormation* Red = Base.Formations.FindByPredicate([](const auto& Formation)
	{
		return Formation.ActorId == TEXT("actor:exercise:red")
			&& Formation.Condition.Availability == EMilStrategicAvailability::Active;
	});
	if (!Section || !Blue || !Red)
	{
		AddError(TEXT("WK7-M6 benoetigt deutschen Frontabschnitt sowie blauen und roten Verband"));
		return true;
	}
	const FName BlueId = Blue->Id;
	const FName RedId = Red->Id;
	FMilStrategicEngagement Engagement;
	Engagement.Id = TEXT("engagement:test:wk7-m6");
	Engagement.SectionId = Section->Id;
	Engagement.SideAActorId = TEXT("actor:exercise:blue");
	Engagement.SideBActorId = TEXT("actor:exercise:red");
	Engagement.FormationIds = {BlueId, RedId};
	Engagement.InitiatorActorId = Engagement.SideAActorId;
	Engagement.Center = Base.FrontLines[0].Points[0];
	Engagement.RadiusKm = Operations.ContactDistanceKm;
	Engagement.WindowStart = Base.CurrentTime;
	Engagement.WindowEnd = Base.CurrentTime + FTimespan::FromHours(12.0);
	Engagement.SourceSectionRevision = Section->Revision;
	Engagement.SourceRelationRevision = 1;
	Engagement.ClosestDistanceKm = 1.0;
	Engagement.TriggerExplanation = TEXT("Fiktiver WK7-M6 aufloesbarer Kontakt");
	Engagement.Status = EMilStrategicEngagementStatus::Resolving;
	Engagement.ResolutionMode = EMilStrategicBattleResolutionMode::Aggregated;
	Engagement.Revision = 1;
	Engagement.ChangedAt = Base.CurrentTime;
	Engagement.ChangeReason = TEXT("WK7-M6 aggregierte Testentscheidung");
	Base.Engagements.Add(Engagement);
	FMilStrategicEngagementRevision Revision;
	Revision.EngagementId = Engagement.Id;
	Revision.Revision = 1;
	Revision.Type = EMilStrategicOperationsChangeType::Created;
	Revision.State = Engagement;
	Revision.RequestingActorId = Engagement.SideAActorId;
	Revision.ChangedAt = Engagement.ChangedAt;
	Revision.Reason = Engagement.ChangeReason;
	Base.EngagementRevisions.Add(Revision);

	auto MaterializeForMode = [&](EMilStrategicBattleResolutionMode Mode, FMilWorldMapSession& OutSession,
		FMilStrategicBattlePackageRecord& OutPackage)
	{
		OutSession = Base;
		OutSession.Engagements[0].ResolutionMode = Mode;
		OutSession.EngagementRevisions[0].State.ResolutionMode = Mode;
		return OutSession.MaterializeBattlePackage(Map, Forces, Politics, Logistics, UnitValues, Operations,
			Engagement.Id, 1, TEXT("WK7-M6 Battle-Package materialisieren"), OutPackage, &Error);
	};
	FMilWorldMapSession Aggregated;
	FMilStrategicBattlePackageRecord AggregatedPackage;
	if (!MaterializeForMode(EMilStrategicBattleResolutionMode::Aggregated,
		Aggregated, AggregatedPackage))
	{
		AddError(Error);
		return true;
	}
	FMilWorldMapSession RepeatedRun = Aggregated;
	const double StartSeconds = FPlatformTime::Seconds();
	FMilStrategicBattleReportRecord Report;
	TestTrue(FString::Printf(TEXT("aggregiertes Gefecht wird aufgeloest: %s"), *Error),
		Aggregated.ResolveBattlePackage(Operations, AggregatedPackage.Id, Report, &Error));
	const double ResolveMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK7-M6 aggregiertes Bataillonsgefecht in %.3f ms"), ResolveMs));
	TestTrue(FString::Printf(TEXT("aggregierte Aufloesung bleibt unter 50 ms: %.3f ms"), ResolveMs),
		ResolveMs < 50.0);
	TestTrue(TEXT("Bericht nutzt sechs geordnete erklaerte Phasen"), Report.Phases.Num() == 6
		&& Report.Phases[0].Phase == EMilStrategicBattlePhase::Reconnaissance
		&& Report.Phases[1].Phase == EMilStrategicBattlePhase::Approach
		&& Report.Phases[2].Phase == EMilStrategicBattlePhase::Fire
		&& Report.Phases[3].Phase == EMilStrategicBattlePhase::Maneuver
		&& Report.Phases[4].Phase == EMilStrategicBattlePhase::Endurance
		&& Report.Phases[5].Phase == EMilStrategicBattlePhase::Withdrawal
		&& Report.Phases.ContainsByPredicate([](const auto& Phase)
		{ return Phase.Dimensions.Num() >= 3 && !Phase.Explanation.IsEmpty(); }));
	TestTrue(TEXT("Bericht bindet Paket, Modus, Seed und Inhaltshash"),
		Report.BattlePackageId == AggregatedPackage.Id
		&& Report.BattlePackageHash == AggregatedPackage.ContentHash
		&& Report.ResolutionMode == EMilStrategicBattleResolutionMode::Aggregated
		&& Report.RandomSeed == AggregatedPackage.RandomSeed && Report.ContentHash.Len() == 64);

	FMilStrategicBattleReportRecord RepeatedReport;
	TestTrue(TEXT("gleicher Seed und Zustand erzeugen bitgleichen Bericht"),
		RepeatedRun.ResolveBattlePackage(Operations, AggregatedPackage.Id, RepeatedReport, &Error)
		&& RepeatedReport.ContentHash == Report.ContentHash);
	const int32 ReportCount = Aggregated.BattleReports.Num();
	TestTrue(TEXT("erneute Aufloesung ist idempotent"),
		Aggregated.ResolveBattlePackage(Operations, AggregatedPackage.Id, RepeatedReport, &Error)
		&& RepeatedReport.ContentHash == Report.ContentHash
		&& Aggregated.BattleReports.Num() == ReportCount);

	bool bEffectsBounded = Report.FormationOutcomes.Num() == AggregatedPackage.Formations.Num();
	int32 TotalPersonnelEffects = 0;
	int64 TotalResourceUse = 0;
	for (const FMilStrategicBattleFormationOutcome& Outcome : Report.FormationOutcomes)
	{
		const FMilStrategicBattleFormationSnapshot* Snapshot = AggregatedPackage.Formations.FindByPredicate(
			[&Outcome](const auto& Candidate) { return Candidate.FormationId == Outcome.FormationId; });
		bEffectsBounded &= Snapshot != nullptr;
		for (const FMilStrategicBattlePersonnelEffect& Effect : Outcome.Personnel)
		{
			const FMilStrategicBattlePersonnelSnapshot* Source = Snapshot
				? Snapshot->Personnel.FindByPredicate([&Effect](const auto& Candidate)
				{ return Candidate.CategoryId == Effect.CategoryId; }) : nullptr;
			bEffectsBounded &= Source && Effect.Killed + Effect.Wounded + Effect.Missing + Effect.Captured
				<= Source->Deployable;
			TotalPersonnelEffects += Effect.Killed + Effect.Wounded + Effect.Missing + Effect.Captured;
		}
		for (const FMilStrategicBattleSystemEffect& Effect : Outcome.Systems)
		{
			const FMilStrategicBattleSystemSnapshot* Source = Snapshot
				? Snapshot->Systems.FindByPredicate([&Effect](const auto& Candidate)
				{ return Candidate.SystemId == Effect.SystemId; }) : nullptr;
			bEffectsBounded &= Source && Effect.Destroyed + Effect.Damaged <= Source->Operational;
		}
		for (const FMilStrategicBattleResourceEffect& Effect : Outcome.Resources)
		{
			const FMilStrategicBattleResourceReservation* Reservation =
				AggregatedPackage.ResourceReservations.FindByPredicate([&Outcome, &Effect](const auto& Candidate)
				{ return Candidate.FormationId == Outcome.FormationId
					&& Candidate.ResourceId == Effect.ResourceId; });
			bEffectsBounded &= Reservation && Effect.Consumed <= Reservation->MaximumConsumption;
			TotalResourceUse += Effect.Consumed;
		}
	}
	TestTrue(TEXT("Personal-, System- und Ressourcenwirkungen bleiben innerhalb des Manifests"),
		bEffectsBounded);
	TestTrue(TEXT("Resolver erzeugt im fiktiven Bataillonsgefecht tatsaechliche begrenzte Wirkungen"),
		TotalPersonnelEffects > 0 && TotalResourceUse > 0);

	FString ReportJson;
	FMilStrategicBattleReportRecord ReportRoundTrip;
	TestTrue(TEXT("gemeinsamer Gefechtsbericht wird als JSON serialisiert"), Report.ToJsonString(ReportJson, &Error));
	TestTrue(FString::Printf(TEXT("Gefechtsbericht besteht Hash-geprueften Roundtrip: %s"), *Error),
		FMilStrategicBattleReportRecord::FromJsonString(ReportJson, ReportRoundTrip, &Error));
	TestEqual(TEXT("Berichtsroundtrip bleibt bitgleich"), ReportRoundTrip.ContentHash, Report.ContentHash);
	FMilStrategicBattleReportRecord AppliedView = Report;
	AppliedView.bApplied = true;
	AppliedView.AppliedAt = Report.CreatedAt + FTimespan::FromHours(1.0);
	TestEqual(TEXT("spaeterer Importstatus veraendert den unveraenderlichen Ergebnis-Hash nicht"),
		AppliedView.ComputeContentHash(), Report.ContentHash);

	FMilWorldMapSession TacticalAI;
	FMilStrategicBattlePackageRecord TacticalAIPackage;
	TestTrue(TEXT("taktische KI nutzt denselben Battle-Package-Vertrag"),
		MaterializeForMode(EMilStrategicBattleResolutionMode::TacticalAI, TacticalAI, TacticalAIPackage));
	FMilStrategicBattleReportRecord TacticalAIReport;
	TestTrue(TEXT("taktische KI liefert denselben Berichtvertrag mit sechs Phasen"),
		TacticalAI.ResolveBattlePackage(Operations, TacticalAIPackage.Id, TacticalAIReport, &Error)
		&& TacticalAIReport.ResolutionMode == EMilStrategicBattleResolutionMode::TacticalAI
		&& TacticalAIReport.Phases.Num() == Report.Phases.Num()
		&& TacticalAIReport.FormationOutcomes.Num() == Report.FormationOutcomes.Num());
	FMilWorldMapSession TacticalPlayer;
	FMilStrategicBattlePackageRecord TacticalPlayerPackage;
	TestTrue(TEXT("interaktiver Modus materialisiert weiterhin denselben Manifesttyp"),
		MaterializeForMode(EMilStrategicBattleResolutionMode::TacticalPlayer,
			TacticalPlayer, TacticalPlayerPackage));
	TestFalse(TEXT("strategischer Resolver simuliert kein interaktives Spiel automatisch"),
		TacticalPlayer.ResolveBattlePackage(Operations, TacticalPlayerPackage.Id,
			RepeatedReport, &Error));

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("M6-Session ist streng gueltig: %s"), *FString::Join(Errors, TEXT("; "))),
		Aggregated.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	FString SessionJson;
	FMilWorldMapSession LoadedSession;
	TestTrue(TEXT("M6-Session wird serialisiert"), Aggregated.ToJsonString(SessionJson, &Error));
	TestTrue(FString::Printf(TEXT("offener Bericht besteht Save/Load: %s"), *Error),
		FMilWorldMapSession::FromJsonString(SessionJson, Map, Forces, Politics, Logistics,
			UnitValues, Operations, LoadedSession, &Error));
	FMilWorldMapSession Tampered = Aggregated;
	FMilStrategicBattleFormationOutcome& TamperedOutcome = Tampered.BattleReports[0].FormationOutcomes[0];
	if (!TamperedOutcome.Resources.IsEmpty())
	{
		TamperedOutcome.Resources[0].Consumed = MAX_int64;
		Tampered.BattleReports[0].ContentHash = Tampered.BattleReports[0].ComputeContentHash();
	}
	Errors.Reset();
	TestFalse(TEXT("auch neu gehashte Wirkung ueber Reservierungsgrenze wird abgewiesen"),
		Tampered.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	FMilStrategicBattleReportRecord HashTampered = Report;
	HashTampered.RandomSeed++;
	TestFalse(TEXT("ungehashte Berichtsmanipulation scheitert beim JSON-Import"),
		FMilStrategicBattleReportRecord::FromJsonString(
			[&HashTampered]() { FString Json; HashTampered.ToJsonString(Json); return Json; }(),
			ReportRoundTrip, &Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapBattleReportApplicationTest,
	"MilSim.WorldMap.WK7.AtomicBattleReportReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapBattleReportApplicationTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FString Error;
	TArray<FString> Errors;
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors);
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}

	FMilWorldMapSession Session;
	if (!Session.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Session.InitializePersonnelFromPackage(UnitValues);
	Session.InitializeEquipmentFromPackage(UnitValues);
	Session.InitializeReadinessFromPackage(UnitValues);
	Session.OperationsPackageId = Operations.PackageId;
	Session.OperationsPackageRevision = Operations.PackageRevision;
	if (Session.RebuildFrontSections(Map, Forces, Operations, TEXT("WK7-M7 Testfront"), &Error) <= 0)
	{
		AddError(Error);
		return true;
	}
	const FMilStrategicFrontSection* Section = Session.FrontSections.FindByPredicate([](const auto& Candidate)
	{
		return Candidate.SideAActorId == TEXT("actor:exercise:blue")
			&& Candidate.SideBActorId == TEXT("actor:exercise:red")
			&& Candidate.RegionIds.Contains(TEXT("region:de"));
	});
	const FMilStrategicFormation* Blue = Session.Formations.FindByPredicate([](const auto& Formation)
	{
		return Formation.ActorId == TEXT("actor:exercise:blue")
			&& Formation.Condition.Availability == EMilStrategicAvailability::Active;
	});
	const FMilStrategicFormation* Red = Session.Formations.FindByPredicate([](const auto& Formation)
	{
		return Formation.ActorId == TEXT("actor:exercise:red")
			&& Formation.Condition.Availability == EMilStrategicAvailability::Active;
	});
	if (!Section || !Blue || !Red)
	{
		AddError(TEXT("WK7-M7 benoetigt deutschen Frontabschnitt sowie blauen und roten Verband"));
		return true;
	}
	const FName SectionId = Section->Id;
	const FName FrontId = Section->FrontId;
	const FName BlueId = Blue->Id;
	const FName RedId = Red->Id;
	FMilStrategicEngagement Engagement;
	Engagement.Id = TEXT("engagement:test:wk7-m7");
	Engagement.SectionId = SectionId;
	Engagement.SideAActorId = TEXT("actor:exercise:blue");
	Engagement.SideBActorId = TEXT("actor:exercise:red");
	Engagement.FormationIds = {BlueId, RedId};
	Engagement.InitiatorActorId = Engagement.SideAActorId;
	const FMilFrontLine* Front = Session.FrontLines.FindByPredicate(
		[FrontId](const auto& Candidate) { return Candidate.Id == FrontId; });
	Engagement.Center = Front->Points[0];
	Engagement.RadiusKm = Operations.ContactDistanceKm;
	Engagement.WindowStart = Session.CurrentTime;
	Engagement.WindowEnd = Session.CurrentTime + FTimespan::FromHours(12.0);
	Engagement.SourceSectionRevision = Section->Revision;
	Engagement.SourceRelationRevision = 1;
	Engagement.ClosestDistanceKm = 1.0;
	Engagement.TriggerExplanation = TEXT("Fiktiver WK7-M7 Ruecklauftest");
	Engagement.Status = EMilStrategicEngagementStatus::Resolving;
	Engagement.ResolutionMode = EMilStrategicBattleResolutionMode::Aggregated;
	Engagement.Revision = 1;
	Engagement.ChangedAt = Session.CurrentTime;
	Engagement.ChangeReason = TEXT("WK7-M7 Testentscheidung");
	Session.Engagements.Add(Engagement);
	FMilStrategicEngagementRevision& EngagementRevision =
		Session.EngagementRevisions.AddDefaulted_GetRef();
	EngagementRevision.EngagementId = Engagement.Id;
	EngagementRevision.Revision = 1;
	EngagementRevision.Type = EMilStrategicOperationsChangeType::Created;
	EngagementRevision.State = Engagement;
	EngagementRevision.RequestingActorId = Engagement.SideAActorId;
	EngagementRevision.ChangedAt = Engagement.ChangedAt;
	EngagementRevision.Reason = Engagement.ChangeReason;

	FMilStrategicBattlePackageRecord Package;
	FMilStrategicBattleReportRecord Report;
	if (!Session.MaterializeBattlePackage(Map, Forces, Politics, Logistics, UnitValues, Operations,
		Engagement.Id, 1, TEXT("WK7-M7 Manifest"), Package, &Error)
		|| !Session.ResolveBattlePackage(Operations, Package.Id, Report, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilWorldMapSession BeforeApply = Session;
	const FMilWorldMapRegion* RegionBefore = Map.FindRegion(TEXT("region:de"));
	const int32 RegionPointCount = RegionBefore && RegionBefore->OuterRing(0)
		? RegionBefore->OuterRing(0)->Num() : 0;
	TMap<FString, int64> QuantitiesBefore;
	TMap<FString, int64> ReservedBefore;
	for (const FMilStrategicBattleResourceReservation& Reservation : Package.ResourceReservations)
	{
		const FString Key = Reservation.FormationId.ToString() + TEXT("|") + Reservation.ResourceId.ToString();
		QuantitiesBefore.Add(Key, Session.GetResourceQuantity(
			EMilStrategicResourceContainerType::Formation, Reservation.FormationId,
			Reservation.ResourceId, false));
		const FMilStrategicFormationSupplyState* Supply = Session.FindFormationSupply(Reservation.FormationId);
		const FMilStrategicResourceAmount* Reserved = Supply ? Supply->Inventory.ReservedAmounts.FindByPredicate(
			[&Reservation](const auto& Amount) { return Amount.ResourceId == Reservation.ResourceId; }) : nullptr;
		ReservedBefore.Add(Key, Reserved ? Reserved->Quantity : 0);
	}

	const double StartSeconds = FPlatformTime::Seconds();
	FMilStrategicBattleReportApplication Application;
	TestTrue(FString::Printf(TEXT("Gefechtsbericht wird atomar zurueckgefuehrt: %s"), *Error),
		Session.ApplyBattleReport(Map, Forces, Politics, Logistics, UnitValues, Operations,
			TEXT("battle-application:test:wk7-m7"), Report.Id,
			TEXT("WK7-M7 atomarer Testimport"), Application, &Error));
	const double ApplyMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
	AddInfo(FString::Printf(TEXT("WK7-M7 atomarer Gefechtsruecklauf in %.3f ms"), ApplyMs));
	TestTrue(FString::Printf(TEXT("atomarer Ruecklauf bleibt unter 250 ms: %.3f ms"), ApplyMs),
		ApplyMs < 250.0);
	const FMilStrategicBattleReportRecord* AppliedReport = Session.FindBattleReport(Report.Id);
	const FMilStrategicBattlePackageRecord* AppliedPackage = Session.FindBattlePackage(Package.Id);
	const FMilStrategicEngagement* Completed = Session.FindEngagement(Engagement.Id);
	TestTrue(TEXT("Bericht, Paket, Gefecht und append-only Ruecklauf sind abgeschlossen"),
		AppliedReport && AppliedReport->bApplied && AppliedReport->AppliedAt.GetTicks() > 0
		&& AppliedPackage && !AppliedPackage->bActive && Completed
		&& Completed->Status == EMilStrategicEngagementStatus::Completed
		&& Session.BattleReportApplications.Num() == 1
		&& Application.BattleReportHash == Report.ContentHash);

	bool bPersonnelExact = true;
	bool bSystemsExact = true;
	bool bResourcesExact = true;
	bool bPositionsChanged = false;
	bool bHasDisplacement = false;
	for (const FMilStrategicBattleFormationOutcome& Outcome : Report.FormationOutcomes)
	{
		const FMilStrategicBattleFormationSnapshot* Snapshot = Package.Formations.FindByPredicate(
			[&Outcome](const auto& Candidate) { return Candidate.FormationId == Outcome.FormationId; });
		const FMilStrategicFormation* CurrentFormation = Session.FindFormation(Outcome.FormationId);
		bPositionsChanged |= Snapshot && CurrentFormation
			&& (Snapshot->Position.Latitude != CurrentFormation->Position.Latitude
				|| Snapshot->Position.Longitude != CurrentFormation->Position.Longitude);
		bHasDisplacement |= !FMath::IsNearlyZero(Outcome.DisplacementKm);
		for (const FMilStrategicBattlePersonnelEffect& Effect : Outcome.Personnel)
		{
			const FMilStrategicBattlePersonnelSnapshot* Source = Snapshot ? Snapshot->Personnel.FindByPredicate(
				[&Effect](const auto& Candidate) { return Candidate.CategoryId == Effect.CategoryId; }) : nullptr;
			const FMilStrategicPersonnelCategoryState* Current =
				Session.FindPersonnelCategoryState(Outcome.FormationId, Effect.CategoryId);
			bPersonnelExact &= Source && Current
				&& Current->Assigned == Source->Assigned - Effect.Killed - Effect.Missing - Effect.Captured
				&& Current->Deployable == Source->Deployable - Effect.Killed - Effect.Wounded
					- Effect.Missing - Effect.Captured
				&& Current->Wounded == Source->Wounded + Effect.Wounded;
		}
		for (const FMilStrategicBattleSystemEffect& Effect : Outcome.Systems)
		{
			const FMilStrategicBattleSystemSnapshot* Source = Snapshot ? Snapshot->Systems.FindByPredicate(
				[&Effect](const auto& Candidate) { return Candidate.SystemId == Effect.SystemId; }) : nullptr;
			const FMilStrategicEquipmentSystemState* Current =
				Session.FindEquipmentSystemState(Outcome.FormationId, Effect.SystemId);
			bSystemsExact &= Source && Current && Current->Present == Source->Present - Effect.Destroyed
				&& Current->Operational == Source->Operational - Effect.Destroyed - Effect.Damaged
				&& Current->Damaged == Source->Damaged + Effect.Damaged;
		}
		for (const FMilStrategicBattleResourceEffect& Effect : Outcome.Resources)
		{
			const FString Key = Outcome.FormationId.ToString() + TEXT("|") + Effect.ResourceId.ToString();
			const FMilStrategicBattleResourceReservation* Reservation = Package.ResourceReservations.FindByPredicate(
				[&Outcome, &Effect](const auto& Candidate) { return Candidate.FormationId == Outcome.FormationId
					&& Candidate.ResourceId == Effect.ResourceId; });
			const FMilStrategicFormationSupplyState* Supply = Session.FindFormationSupply(Outcome.FormationId);
			const FMilStrategicResourceAmount* Reserved = Supply ? Supply->Inventory.ReservedAmounts.FindByPredicate(
				[&Effect](const auto& Amount) { return Amount.ResourceId == Effect.ResourceId; }) : nullptr;
			bResourcesExact &= Reservation && QuantitiesBefore.Contains(Key) && ReservedBefore.Contains(Key)
				&& Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
					Outcome.FormationId, Effect.ResourceId, false) == QuantitiesBefore[Key] - Effect.Consumed
				&& (Reserved ? Reserved->Quantity : 0) == ReservedBefore[Key] - Reservation->MaximumConsumption;
		}
	}
	TestTrue(TEXT("Personal- und Systemverluste werden exakt und erhaltend gebucht"),
		bPersonnelExact && bSystemsExact);
	TestTrue(TEXT("Verbrauch wird exakt gebucht und ungenutzte Reservierung freigegeben"), bResourcesExact);
	TestTrue(TEXT("Verbaende erhalten die berichtete georeferenzierte Verschiebung"),
		!bHasDisplacement || bPositionsChanged);
	const FMilFrontLine* FrontAfter = Session.FrontLines.FindByPredicate(
		[FrontId](const auto& Candidate) { return Candidate.Id == FrontId; });
	TestTrue(TEXT("freie Kontrollfront wird bei Raumgewinn revisioniert statt Verwaltungsgrenze zu aendern"),
		FrontAfter && (FMath::IsNearlyZero(Report.TerritorialShiftKm)
			? FrontAfter->Revision == Package.SourceFrontRevision
			: FrontAfter->Revision == Package.SourceFrontRevision + 1)
		&& RegionBefore && RegionBefore->OuterRing(0)
		&& RegionBefore->OuterRing(0)->Num() == RegionPointCount);

	FString AfterFirstJson;
	FString AfterRepeatJson;
	Session.ToJsonString(AfterFirstJson, &Error);
	FMilStrategicBattleReportApplication RepeatedApplication;
	TestTrue(TEXT("dieselbe externe Vorgangs-ID ist idempotent"),
		Session.ApplyBattleReport(Map, Forces, Politics, Logistics, UnitValues, Operations,
			Application.Id, Report.Id, TEXT("WK7-M7 Wiederholung"), RepeatedApplication, &Error));
	Session.ToJsonString(AfterRepeatJson, &Error);
	TestEqual(TEXT("idempotente Wiederholung veraendert kein Byte des Session-JSON"),
		AfterRepeatJson, AfterFirstJson);
	TestFalse(TEXT("derselbe Bericht kann nicht unter neuer Vorgangs-ID doppelt angewendet werden"),
		Session.ApplyBattleReport(Map, Forces, Politics, Logistics, UnitValues, Operations,
			TEXT("battle-application:test:wk7-m7:duplicate"), Report.Id,
			TEXT("verbotene Doppelanwendung"), RepeatedApplication, &Error));

	FMilWorldMapSession RevisionConflict = BeforeApply;
	RevisionConflict.Formations.FindByPredicate([BlueId](const auto& Candidate)
		{ return Candidate.Id == BlueId; })->Condition.Revision++;
	FString ConflictBefore;
	FString ConflictAfter;
	RevisionConflict.ToJsonString(ConflictBefore, &Error);
	TestFalse(TEXT("veraltete Formationsrevision lehnt den gesamten Ruecklauf ab"),
		RevisionConflict.ApplyBattleReport(Map, Forces, Politics, Logistics, UnitValues, Operations,
			TEXT("battle-application:test:wk7-m7:conflict"), Report.Id,
			TEXT("Revisionskonflikt"), RepeatedApplication, &Error));
	RevisionConflict.ToJsonString(ConflictAfter, &Error);
	TestEqual(TEXT("Revisionskonflikt hinterlaesst keine Teilwirkung"), ConflictAfter, ConflictBefore);

	FMilWorldMapSession ReservationConflict = BeforeApply;
	const FMilStrategicBattleResourceReservation& FirstReservation = Package.ResourceReservations[0];
	FMilStrategicFormationSupplyState* BrokenSupply =
		ReservationConflict.FindFormationSupply(FirstReservation.FormationId);
	FMilStrategicResourceAmount* BrokenReserved = BrokenSupply->Inventory.ReservedAmounts.FindByPredicate(
		[&FirstReservation](const auto& Amount) { return Amount.ResourceId == FirstReservation.ResourceId; });
	BrokenReserved->Quantity = FirstReservation.MaximumConsumption - 1;
	FString ReservationBefore;
	FString ReservationAfter;
	ReservationConflict.ToJsonString(ReservationBefore, &Error);
	TestFalse(TEXT("fehlende Reservierung bricht den Ruecklauf vor dem Commit ab"),
		ReservationConflict.ApplyBattleReport(Map, Forces, Politics, Logistics, UnitValues, Operations,
			TEXT("battle-application:test:wk7-m7:rollback"), Report.Id,
			TEXT("Rollback-Test"), RepeatedApplication, &Error));
	ReservationConflict.ToJsonString(ReservationAfter, &Error);
	TestEqual(TEXT("fehlgeschlagener Ressourcenruecklauf rollt vollstaendig zurueck"),
		ReservationAfter, ReservationBefore);

	Errors.Reset();
	TestTrue(FString::Printf(TEXT("angewendete M7-Session ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	FString SessionJson;
	FMilWorldMapSession Loaded;
	TestTrue(TEXT("M7-Session wird serialisiert"), Session.ToJsonString(SessionJson, &Error));
	TestTrue(FString::Printf(TEXT("angewendeter Bericht und Ruecklaufhistorie bestehen Save/Load: %s"), *Error),
		FMilWorldMapSession::FromJsonString(SessionJson, Map, Forces, Politics, Logistics,
			UnitValues, Operations, Loaded, &Error));
	TestTrue(TEXT("Save/Load erhaelt genau eine Anwendung und inaktives Paket"),
		Loaded.BattleReportApplications.Num() == 1 && Loaded.BattleReports[0].bApplied
		&& !Loaded.BattlePackages[0].bActive);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapOperationsEndToEndTest,
	"MilSim.WorldMap.WK7.OperationsEndToEndSlice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapOperationsEndToEndTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FString Error;
	TArray<FString> Errors;
	const double LoadStart = FPlatformTime::Seconds();
	const bool bLoaded = FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir()
		/ TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
			Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(FPaths::ProjectContentDir()
			/ TEXT("MilSim/WorldMap/WK7_CentralEuropeOperations.json"),
			Map, Forces, Politics, Logistics, UnitValues, Operations, Errors);
	const double LoadMs = (FPlatformTime::Seconds() - LoadStart) * 1000.0;
	if (!bLoaded)
	{
		AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
		return true;
	}
	TestTrue(FString::Printf(TEXT("sechs verkettete Weltkartenpakete laden unter 1250 ms: %.2f ms"), LoadMs),
		LoadMs < 1250.0);

	FMilWorldMapSession Base;
	if (!Base.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
	{
		AddError(Error);
		return true;
	}
	Base.InitializePersonnelFromPackage(UnitValues);
	Base.InitializeEquipmentFromPackage(UnitValues);
	Base.InitializeReadinessFromPackage(UnitValues);
	Base.OperationsPackageId = Operations.PackageId;
	Base.OperationsPackageRevision = Operations.PackageRevision;
	if (Base.RebuildFrontSections(Map, Forces, Operations, TEXT("WK7-M8 regionale Operationslage"), &Error) <= 0)
	{
		AddError(Error.IsEmpty() ? TEXT("WK7-M8 Frontabschnitte fehlen") : Error);
		return true;
	}
	const FMilStrategicFrontSection* Section = Base.FrontSections.FindByPredicate([](const auto& Candidate)
	{
		return Candidate.SideAActorId == TEXT("actor:exercise:blue")
			&& Candidate.SideBActorId == TEXT("actor:exercise:red")
			&& Candidate.RegionIds.Contains(TEXT("region:de"));
	});
	const FMilStrategicFormation* Blue = Base.Formations.FindByPredicate([](const auto& Formation)
	{
		return Formation.ActorId == TEXT("actor:exercise:blue")
			&& Formation.Condition.Availability == EMilStrategicAvailability::Active;
	});
	const FMilStrategicFormation* Red = Base.Formations.FindByPredicate([](const auto& Formation)
	{
		return Formation.ActorId == TEXT("actor:exercise:red")
			&& Formation.Condition.Availability == EMilStrategicAvailability::Active;
	});
	if (!Section || !Blue || !Red)
	{
		AddError(TEXT("WK7-M8 benoetigt deutschen Frontabschnitt sowie blauen und roten Verband"));
		return true;
	}
	FMilStrategicEngagement Engagement;
	Engagement.Id = TEXT("engagement:test:wk7-m8");
	Engagement.SectionId = Section->Id;
	Engagement.SideAActorId = TEXT("actor:exercise:blue");
	Engagement.SideBActorId = TEXT("actor:exercise:red");
	Engagement.FormationIds = {Blue->Id, Red->Id};
	Engagement.InitiatorActorId = Engagement.SideAActorId;
	Engagement.Center = Base.FrontLines[0].Points[0];
	Engagement.RadiusKm = Operations.ContactDistanceKm;
	Engagement.WindowStart = Base.CurrentTime;
	Engagement.WindowEnd = Base.CurrentTime + FTimespan::FromHours(12.0);
	Engagement.SourceSectionRevision = Section->Revision;
	Engagement.SourceRelationRevision = 1;
	Engagement.ClosestDistanceKm = 1.0;
	Engagement.TriggerExplanation = TEXT("Fiktiver regionaler WK7-M8 End-to-End-Kontakt");
	Engagement.Status = EMilStrategicEngagementStatus::AwaitingDecision;
	Engagement.Revision = 1;
	Engagement.ChangedAt = Base.CurrentTime;
	Engagement.ChangeReason = TEXT("WK7-M8 Operationsoberflaeche meldet Kontakt");
	Base.Engagements.Add(Engagement);
	FMilStrategicEngagementRevision InitialRevision;
	InitialRevision.EngagementId = Engagement.Id;
	InitialRevision.Revision = 1;
	InitialRevision.Type = EMilStrategicOperationsChangeType::Created;
	InitialRevision.State = Engagement;
	InitialRevision.RequestingActorId = Engagement.SideAActorId;
	InitialRevision.ChangedAt = Engagement.ChangedAt;
	InitialRevision.Reason = Engagement.ChangeReason;
	Base.EngagementRevisions.Add(InitialRevision);

	// Der KI-Bericht dient als syntaktisch und fachlich gueltiger externer Ruecklauf fuer den Spielermodus.
	FMilWorldMapSession Donor = Base;
	TestTrue(TEXT("KI-Spenderweg wird entschieden"), Donor.DecideEngagementResolution(Forces,
		TEXT("actor:exercise:blue"), EMilStrategicControlMode::Human, Engagement.Id,
		EMilStrategicBattleResolutionMode::TacticalAI, 1, TEXT("WK7-M8 KI-Spender"), &Error));
	FMilStrategicBattlePackageRecord DonorPackage;
	TestTrue(TEXT("KI-Spenderpaket wird materialisiert"), Donor.MaterializeBattlePackage(Map, Forces,
		Politics, Logistics, UnitValues, Operations, Engagement.Id, 2,
		TEXT("WK7-M8 KI-Spenderpaket"), DonorPackage, &Error));
	FMilStrategicBattleReportRecord DonorReport;
	TestTrue(TEXT("KI-Spenderbericht wird erzeugt"),
		Donor.ResolveBattlePackage(Operations, DonorPackage.Id, DonorReport, &Error));

	const TArray<EMilStrategicBattleResolutionMode> Modes = {
		EMilStrategicBattleResolutionMode::Aggregated,
		EMilStrategicBattleResolutionMode::TacticalAI,
		EMilStrategicBattleResolutionMode::TacticalPlayer};
	FMilWorldMapSession CompletedAggregated;
	for (int32 ModeIndex = 0; ModeIndex < Modes.Num(); ++ModeIndex)
	{
		const EMilStrategicBattleResolutionMode Mode = Modes[ModeIndex];
		FMilWorldMapSession Session = Base;
		TestTrue(FString::Printf(TEXT("Aufloesungsweg %d wird aus der Operationsoberflaeche entschieden"), ModeIndex),
			Session.DecideEngagementResolution(Forces, TEXT("actor:exercise:blue"),
				EMilStrategicControlMode::Human, Engagement.Id, Mode, 1,
				TEXT("WK7-M8 Bedienentscheidung"), &Error));
		FMilStrategicBattlePackageRecord Package;
		const double PackageStart = FPlatformTime::Seconds();
		const bool bMaterialized = Session.MaterializeBattlePackage(Map, Forces, Politics, Logistics,
			UnitValues, Operations, Engagement.Id, 2, TEXT("WK7-M8 regionales Battle-Package"),
			Package, &Error);
		const double PackageMs = (FPlatformTime::Seconds() - PackageStart) * 1000.0;
		TestTrue(FString::Printf(TEXT("Battle-Package %d wird unter 100 ms erzeugt: %.3f ms"),
			ModeIndex, PackageMs), bMaterialized && PackageMs < 100.0);
		if (!bMaterialized) continue;

		if (Mode == EMilStrategicBattleResolutionMode::TacticalPlayer)
		{
			FString OpenJson;
			FMilWorldMapSession OpenLoaded;
			TestTrue(TEXT("offenes Spielerpaket wird gespeichert"), Session.ToJsonString(OpenJson, &Error));
			TestTrue(FString::Printf(TEXT("offenes Spielerpaket besteht Save/Load: %s"), *Error),
				FMilWorldMapSession::FromJsonString(OpenJson, Map, Forces, Politics, Logistics,
					UnitValues, Operations, OpenLoaded, &Error));
		}

		FMilStrategicBattleReportRecord Report;
		if (Mode == EMilStrategicBattleResolutionMode::TacticalPlayer)
		{
			Report = DonorReport;
			Report.Id = TEXT("battle-report:external:wk7-m8-player");
			Report.BattlePackageId = Package.Id;
			Report.BattlePackageHash = Package.ContentHash;
			Report.ResolutionMode = Mode;
			Report.RandomSeed = Package.RandomSeed;
			Report.bApplied = false;
			Report.AppliedAt = FDateTime();
			Report.ContentHash = Report.ComputeContentHash();
			const double ImportStart = FPlatformTime::Seconds();
			const bool bImported = Session.ImportBattleReport(Map, Forces, Politics, Logistics,
				UnitValues, Operations, Report, &Error);
			const double ImportMs = (FPlatformTime::Seconds() - ImportStart) * 1000.0;
			TestTrue(FString::Printf(TEXT("externer Spielerbericht wird atomar unter 100 ms importiert: %.3f ms"),
				ImportMs), bImported && ImportMs < 100.0);
		}
		else
		{
			const double ResolveStart = FPlatformTime::Seconds();
			const bool bResolved = Session.ResolveBattlePackage(Operations, Package.Id, Report, &Error);
			const double ResolveMs = (FPlatformTime::Seconds() - ResolveStart) * 1000.0;
			TestTrue(FString::Printf(TEXT("interne Aufloesung %d bleibt unter 50 ms: %.3f ms"),
				ModeIndex, ResolveMs), bResolved && ResolveMs < 50.0);
		}
		FMilStrategicBattleReportApplication Application;
		const FName ApplicationId(*FString::Printf(TEXT("battle-application:wk7-m8:%d"), ModeIndex));
		TestTrue(FString::Printf(TEXT("Bericht aus Aufloesungsweg %d wird atomar angewendet"), ModeIndex),
			Session.ApplyBattleReport(Map, Forces, Politics, Logistics, UnitValues, Operations,
				ApplicationId, Report.Id, TEXT("WK7-M8 regionaler Ruecklauf"), Application, &Error));
		TestTrue(TEXT("Weg endet mit abgeschlossenem Gefecht, Paket, Bericht und Ruecklauf"),
			Session.Engagements[0].Status == EMilStrategicEngagementStatus::Completed
			&& !Session.BattlePackages[0].bActive && Session.BattleReports[0].bApplied
			&& Session.BattleReportApplications.Num() == 1);
		Errors.Reset();
		TestTrue(FString::Printf(TEXT("Aufloesungsweg %d bleibt streng gueltig: %s"), ModeIndex,
			*FString::Join(Errors, TEXT("; "))),
			Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
		if (Mode == EMilStrategicBattleResolutionMode::Aggregated) CompletedAggregated = Session;
	}

	FMilWorldMapSession Scale = CompletedAggregated;
	const FMilStrategicBattlePackageRecord SourcePackage = Scale.BattlePackages[0];
	const FMilStrategicBattleReportRecord SourceReport = Scale.BattleReports[0];
	const FMilStrategicBattleReportApplication SourceApplication = Scale.BattleReportApplications[0];
	for (int32 Index = 1; Index < 25; ++Index)
	{
		FMilStrategicBattlePackageRecord Package = SourcePackage;
		Package.Id = FName(*FString::Printf(TEXT("battle-package:scale:wk7-m8:%02d"), Index));
		Package.ContentHash = Package.ComputeContentHash();
		Scale.BattlePackages.Add(Package);
		FMilStrategicBattleReportRecord Report = SourceReport;
		Report.Id = FName(*FString::Printf(TEXT("battle-report:scale:wk7-m8:%02d"), Index));
		Report.BattlePackageId = Package.Id;
		Report.BattlePackageHash = Package.ContentHash;
		Report.ContentHash = Report.ComputeContentHash();
		Scale.BattleReports.Add(Report);
		FMilStrategicBattleReportApplication Application = SourceApplication;
		Application.Id = FName(*FString::Printf(TEXT("battle-application:scale:wk7-m8:%02d"), Index));
		Application.BattlePackageId = Package.Id;
		Application.BattleReportId = Report.Id;
		Application.BattleReportHash = Report.ContentHash;
		Scale.BattleReportApplications.Add(Application);
	}
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("Lastsession mit 25 Berichten ist streng gueltig: %s"),
		*FString::Join(Errors, TEXT("; "))),
		Scale.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	FString ScaleJson;
	FMilWorldMapSession ScaleLoaded;
	const double PersistenceStart = FPlatformTime::Seconds();
	const bool bScaleSaved = Scale.ToJsonString(ScaleJson, &Error);
	const bool bScaleLoaded = bScaleSaved && FMilWorldMapSession::FromJsonString(ScaleJson, Map, Forces,
		Politics, Logistics, UnitValues, Operations, ScaleLoaded, &Error);
	const double PersistenceMs = (FPlatformTime::Seconds() - PersistenceStart) * 1000.0;
	FTCHARToUTF8 ScaleUtf8(*ScaleJson);
	const double ScaleMegabytes = static_cast<double>(ScaleUtf8.Length()) / (1024.0 * 1024.0);
	TestTrue(FString::Printf(TEXT("25-Berichte-Session speichert und laedt unter 1250 ms: %.2f ms"),
		PersistenceMs), bScaleLoaded && PersistenceMs < 1250.0);
	TestTrue(FString::Printf(TEXT("25-Berichte-Session bleibt unter 25 MB: %.3f MB"), ScaleMegabytes),
		ScaleMegabytes < 25.0 && ScaleLoaded.BattleReports.Num() == 25);

	const double OverlayStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < 50; ++Iteration)
	{
		FMilWorldMapWorkspaceLayout::BuildUnitValueOverlayValues(
			Scale, Logistics, UnitValues, TEXT("Readiness"));
	}
	const double OverlayAverageMs = (FPlatformTime::Seconds() - OverlayStart) * 1000.0 / 50.0;
	TestTrue(FString::Printf(TEXT("Detail-/Overlay-Ableitung bleibt unter 4 ms: %.3f ms"),
		OverlayAverageMs), OverlayAverageMs < 4.0);
	AddInfo(FString::Printf(TEXT("WK7-M8 Budgets: Paketladen %.2f ms, Persistenz %.2f ms / %.3f MB, Overlay %.3f ms"),
		LoadMs, PersistenceMs, ScaleMegabytes, OverlayAverageMs));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapVerticalSliceTest, "MilSim.WorldMap.Core.VerticalSlice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapVerticalSliceTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilWorldMapSession Session;
	Session.Initialize(Document, 50);
	TestEqual(TEXT("regionaler Schnitt enthaelt 50 Verbaende"), Session.Formations.Num(), 50);
	TestTrue(TEXT("Nordmark-Verband marschiert"), Session.IssueMove(Document, TEXT("Bn.001"), TEXT("FlugplatzOst"), EMilTransportMode::Road, &Error));
	TestTrue(TEXT("Mittelbund-Verband marschiert zur Front"), Session.IssueMove(Document, TEXT("Bn.004"), TEXT("FlugplatzOst"), EMilTransportMode::Road, &Error));
	Session.AdvanceHours(Document, 48.0);
	const FMilStrategicFormation* Arrived = Session.FindFormation(TEXT("Bn.001"));
	const FMilStrategicFormation* Contact = Session.FindFormation(TEXT("Bn.004"));
	TestTrue(TEXT("freundlicher Marsch erreicht Ziel"), Arrived && Arrived->MovementState == EMilStrategicMovementState::Arrived);
	TestTrue(TEXT("gegnerischer Frontuebergang wird angehalten"), Contact && Contact->MovementState == EMilStrategicMovementState::Blocked);
	FString Json;
	FMilWorldMapSession Restored;
	TestTrue(TEXT("Vertical Slice wird gespeichert"), Session.ToJsonString(Json, &Error));
	TestTrue(TEXT("Vertical Slice wird validiert geladen"), FMilWorldMapSession::FromJsonString(Json, Document, Restored, &Error));
	TestEqual(TEXT("50 Verbaende ueberstehen Roundtrip"), Restored.Formations.Num(), 50);
	TestEqual(TEXT("Ereignisse ueberstehen Roundtrip"), Restored.Events.Num(), Session.Events.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapStrategicScaleTest, "MilSim.WorldMap.Core.StrategicScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapStrategicScaleTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK_TestRegion.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilWorldMapSession Session;
	Session.Initialize(Document, 500);
	for (int32 Index = 0; Index < Session.Formations.Num(); ++Index)
	{
		const FName Destination = Document.InfrastructureNodes[(Index + 4) % Document.InfrastructureNodes.Num()].Id;
		Session.IssueMove(Document, Session.Formations[Index].Id, Destination, EMilTransportMode::Road);
	}
	const double Start = FPlatformTime::Seconds();
	for (int32 Step = 0; Step < 100; ++Step) Session.AdvanceHours(Document, 0.1);
	const double AverageTickMs = (FPlatformTime::Seconds() - Start) * 1000.0 / 100.0;
	AddInfo(FString::Printf(TEXT("WK-M9 strategic tick: 500 formations, average %.3f ms"), AverageTickMs));
	TestTrue(FString::Printf(TEXT("500 Verbaende unter 2 ms je strategischem Tick: %.3f ms"), AverageTickMs), AverageTickMs < 2.0);
	TArray<FString> Errors;
	TestTrue(TEXT("Lastzustand bleibt gueltig"), Session.Validate(Document, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapSpatialIndexLodTest, "MilSim.WorldMap.WK2.SpatialIndexLOD",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapSpatialIndexLodTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	const FString Filename = FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json");
	const double LoadStart = FPlatformTime::Seconds();
	if (!FMilWorldMapDocument::LoadJsonFile(Filename, Document, &Error))
	{
		AddError(Error);
		return true;
	}
	const double LoadMilliseconds = (FPlatformTime::Seconds() - LoadStart) * 1000.0;
	TestTrue(FString::Printf(TEXT("Pilotpaket unter 2 s geladen: %.2f ms"), LoadMilliseconds), LoadMilliseconds < 2000.0);

	FMilWorldMapSpatialIndex FineIndex(1.0);
	FMilWorldMapSpatialIndex CoarseIndex(5.0);
	FineIndex.Build(Document);
	CoarseIndex.Build(Document);
	TestTrue(TEXT("technischer Index enthaelt Zellen"), FineIndex.GetCellCount() > 0 && CoarseIndex.GetCellCount() > 0);
	FMilGeoBounds PilotBounds;
	PilotBounds.MinLatitude = 41.0;
	PilotBounds.MaxLatitude = 58.5;
	PilotBounds.MinLongitude = -6.0;
	PilotBounds.MaxLongitude = 25.0;
	const TArray<FMilSpatialFeatureRef> FineFeatures = FineIndex.Query(PilotBounds);
	const TArray<FMilSpatialFeatureRef> CoarseFeatures = CoarseIndex.Query(PilotBounds);
	TestTrue(TEXT("Zellgroesse aendert fachliche Ergebnismenge nicht"), FineFeatures == CoarseFeatures);
	const FMilGeoCoordinate Munich(48.137, 11.575);
	const FMilWorldMapRegion* IndexedRegion = FineIndex.FindRegionAt(Document, Munich);
	const FMilWorldMapRegion* DirectRegion = Document.FindRegionAt(Munich);
	TestTrue(TEXT("Index und fachliche Punktabfrage liefern dieselbe Region"), IndexedRegion && DirectRegion
		&& IndexedRegion->Id == DirectRegion->Id && IndexedRegion->Id == TEXT("region:de:de-by"));

	const double QueryStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < 200; ++Iteration) FineIndex.Query(FMilGeoBounds::Around(Munich, 0.5));
	const double QueryAverageMs = (FPlatformTime::Seconds() - QueryStart) * 1000.0 / 200.0;
	TestTrue(FString::Printf(TEXT("raeumliche Abfrage unter 1 ms: %.4f ms"), QueryAverageMs), QueryAverageMs < 1.0);

	const FMilWorldMapViewMetrics World = MilSim::WorldMap::Tools::MeasureView(Document, FineIndex, PilotBounds, 0.5);
	const FMilWorldMapViewMetrics Regional = MilSim::WorldMap::Tools::MeasureView(Document, FineIndex, PilotBounds, 1.0);
	const FMilWorldMapViewMetrics Near = MilSim::WorldMap::Tools::MeasureView(Document, FineIndex, PilotBounds, 3.0);
	const FMilWorldMapViewMetrics Repeated = MilSim::WorldMap::Tools::MeasureView(Document, FineIndex, PilotBounds, 1.0);
	TestTrue(TEXT("LOD blendet mit zunehmender Naehe nur Details ein"), World.RegionCount <= Regional.RegionCount
		&& Regional.RegionCount <= Near.RegionCount && World.NodeCount <= Regional.NodeCount
		&& Regional.NodeCount <= Near.NodeCount && World.LinkCount <= Regional.LinkCount
		&& Regional.LinkCount <= Near.LinkCount);
	TestTrue(TEXT("LOD-Kennzahlen sind reproduzierbar"), Regional.Fingerprint == Repeated.Fingerprint
		&& Regional.RegionCount == Repeated.RegionCount && Regional.NodeCount == Repeated.NodeCount
		&& Regional.LinkCount == Repeated.LinkCount);
	AddInfo(FString::Printf(TEXT("WK2-M6 LOD World/Regional/Near: Regionen %d/%d/%d, Knoten %d/%d/%d, Links %d/%d/%d"),
		World.RegionCount, Regional.RegionCount, Near.RegionCount, World.NodeCount, Regional.NodeCount, Near.NodeCount,
		World.LinkCount, Regional.LinkCount, Near.LinkCount));
	const double ViewStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < 200; ++Iteration)
		MilSim::WorldMap::Tools::MeasureView(Document, FineIndex, PilotBounds, 1.0);
	const double ViewAverageMs = (FPlatformTime::Seconds() - ViewStart) * 1000.0 / 200.0;
	TestTrue(FString::Printf(TEXT("Sichtbarkeits- und LOD-Planung unter 4 ms: %.4f ms"), ViewAverageMs), ViewAverageMs < 4.0);
	FMilRouteRequest RouteRequest;
	RouteRequest.FromNodeId = Document.TransportLinks[0].FromNodeId;
	RouteRequest.ToNodeId = Document.TransportLinks[0].ToNodeId;
	RouteRequest.AllowedModes.Add(Document.TransportLinks[0].Mode);
	RouteRequest.bAllowModeChanges = false;
	const double RouteStart = FPlatformTime::Seconds();
	for (int32 Iteration = 0; Iteration < 100; ++Iteration)
	{
		FMilRouteResult RouteResult;
		Document.FindRoute(RouteRequest, TArray<FMilInfrastructureStatus>(), RouteResult);
	}
	const double RouteAverageMs = (FPlatformTime::Seconds() - RouteStart) * 1000.0 / 100.0;
	TestTrue(FString::Printf(TEXT("strategische Route unter 5 ms: %.4f ms"), RouteAverageMs), RouteAverageMs < 5.0);
	AddInfo(FString::Printf(TEXT("WK2-M6 Budgets: Laden %.2f ms, Indexabfrage %.4f ms, LOD-Planung %.4f ms, Route %.4f ms"),
		LoadMilliseconds, QueryAverageMs, ViewAverageMs, RouteAverageMs));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapSearchTest, "MilSim.WorldMap.WK2.Search",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapSearchTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	const TArray<FMilWorldMapSearchResult> Berlin = MilSim::WorldMap::Tools::Search(Document, TEXT("Berlin"));
	const FMilWorldMapSearchResult* BerlinNode = Berlin.FindByPredicate([](const FMilWorldMapSearchResult& Result)
	{
		return Result.Kind == EMilWorldMapFeatureKind::InfrastructureNode && Result.DisplayName == TEXT("Berlin");
	});
	TestNotNull(TEXT("Namenssuche findet Berliner Infrastruktur neben der Verwaltungsregion"), BerlinNode);
	const FName BerlinId = BerlinNode ? BerlinNode->Id : NAME_None;
	const TArray<FMilWorldMapSearchResult> StableId = MilSim::WorldMap::Tools::Search(Document, BerlinId.ToString());
	TestTrue(TEXT("Suche nach stabiler ID ist exakt"), !StableId.IsEmpty() && StableId[0].Id == BerlinId);
	const TArray<FMilWorldMapSearchResult> SourceId = MilSim::WorldMap::Tools::Search(Document, TEXT("source:natural-earth-airports"), 5);
	TestTrue(TEXT("Suche nach Quellen-ID liefert begrenzte Treffer"), SourceId.Num() == 5
		&& SourceId.ContainsByPredicate([](const FMilWorldMapSearchResult& Result)
		{
			return Result.Kind == EMilWorldMapFeatureKind::InfrastructureNode;
		}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapPackageDiffTest, "MilSim.WorldMap.WK2.PackageDiff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapPackageDiffTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Before;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Before, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilWorldMapDocument After = Before;
	After.PackageRevision = TEXT("wk2-m6-diff-test");
	After.Regions[0].Polygons[0].Outer.Points[0].Latitude += 0.01;
	const FName LegacyRegionId = After.Regions[1].Id;
	const FName CurrentRegionId(*FString::Printf(TEXT("%s:migrated"), *LegacyRegionId.ToString()));
	After.Regions[1].Id = CurrentRegionId;
	FMilWorldMapIdAlias& Alias = After.IdAliases.AddDefaulted_GetRef();
	Alias.LegacyId = LegacyRegionId;
	Alias.CurrentId = CurrentRegionId;
	After.InfrastructureNodes[0].DisplayName += TEXT(" Test");
	FMilInfrastructureNode AddedNode = After.InfrastructureNodes[0];
	AddedNode.Id = TEXT("node:test:added");
	After.InfrastructureNodes.Add(AddedNode);
	After.TransportLinks.RemoveAt(After.TransportLinks.Num() - 1);
	const FMilWorldMapPackageDiff Diff = MilSim::WorldMap::Tools::ComparePackages(Before, After);
	TestEqual(TEXT("ein Objekt hinzugefuegt"), Diff.Added, 1);
	TestEqual(TEXT("ein Objekt entfernt"), Diff.Removed, 1);
	TestEqual(TEXT("eine Geometrie geaendert"), Diff.GeometryChanged, 1);
	TestEqual(TEXT("ein Metadatensatz geaendert"), Diff.MetadataChanged, 1);
	TestEqual(TEXT("eine ID explizit migriert"), Diff.IdMigrated, 1);
	TestTrue(TEXT("Migrationsziel wird berichtet"), Diff.Changes.ContainsByPredicate([LegacyRegionId, CurrentRegionId](const FMilWorldMapPackageChange& Change)
	{
		return Change.ChangeType == EMilWorldMapChangeType::IdMigrated && Change.Id == LegacyRegionId && Change.NewId == CurrentRegionId;
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapImportReportTest, "MilSim.WorldMap.WK2.ImportReport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapImportReportTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FMilWorldMapImportReport Report;
	FString Error;
	TestTrue(TEXT("Pilotpaket geladen"), FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Document, &Error));
	TestTrue(TEXT("maschinenlesbarer Importbericht geladen"), FMilWorldMapImportReport::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.import.json"), Report, &Error));
	TArray<FString> Errors;
	TestTrue(FString::Printf(TEXT("Importbericht stimmt mit Paket ueberein: %s"), *FString::Join(Errors, TEXT("; "))),
		Report.ValidateAgainst(Document, Errors));
	TestTrue(TEXT("Bericht enthaelt Quellenuebersicht, Warnungen und explizite Fehlerliste"),
		Report.SourceFiles.Num() == 9 && Report.Warnings.Num() >= 2 && Report.Errors.IsEmpty());
	Report.Counts[TEXT("transportLinks")] += 1;
	TestFalse(TEXT("abweichende Objektzahl wird erkannt"), Report.ValidateAgainst(Document, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapRegionalVerticalSliceTest, "MilSim.WorldMap.WK2.RegionalVerticalSlice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapRegionalVerticalSliceTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	TestTrue(TEXT("reales Pilotpaket bringt Verwaltung, See, anerkannte Grenzen, Infrastruktur und Verkehr zusammen"),
		Document.States.Num() == 10 && Document.Regions.Num() == 218 && Document.SeaAreas.Num() == 9
		&& Document.RecognizedBoundaries.Num() == 434 && Document.InfrastructureNodes.Num() == 249
		&& Document.TransportLinks.Num() == 482);

	const FMilWorldMapRegion* TrainingRegion = Document.FindRegion(TEXT("region:de:de-by"));
	TestNotNull(TEXT("stabile Pilotregion fuer die fiktive Uebungslage vorhanden"), TrainingRegion);
	const int32 OriginalRegionPointCount = TrainingRegion && TrainingRegion->OuterRing(0)
		? TrainingRegion->OuterRing(0)->Num() : 0;
	const FMilGeoCoordinate OriginalRegionPoint = TrainingRegion && TrainingRegion->OuterRing(0)
		&& !TrainingRegion->OuterRing(0)->IsEmpty() ? (*TrainingRegion->OuterRing(0))[0] : FMilGeoCoordinate();

	FMilWorldMapSession Session;
	const int32 IssuedOrders = Session.InitializeRegionalSlice(Document, 50, 16);
	TestEqual(TEXT("regionaler Schnitt enthaelt 50 bedienbare Verbaende"), Session.Formations.Num(), 50);
	TestEqual(TEXT("16 reproduzierbare Auftraege verwenden reale Pilotkanten"), IssuedOrders, 16);
	TestEqual(TEXT("Session enthaelt Zustand fuer alle Anlagen und Kanten"), Session.InfrastructureStates.Num(),
		Document.InfrastructureNodes.Num() + Document.TransportLinks.Num());
	TestTrue(TEXT("Anspruch, Kontrolle und Front sind ausschliesslich als fiktiver Session-Overlay vorhanden"),
		Session.TerritorialClaims.Num() == 1 && Session.TerritorialClaims[0].bFictionalScenario
		&& Session.ControlAreas.Num() == 1 && Session.ControlAreas[0].bFictionalScenario
		&& Session.FrontLines.Num() == 1 && Document.TerritorialClaims.IsEmpty()
		&& Document.ControlAreas.IsEmpty() && Document.FrontLines.IsEmpty());
	TestTrue(TEXT("ein Verkehrskorridor beginnt als dynamisch eingeschraenkt"),
		Session.FindInfrastructureStatus(Document.TransportLinks[0].Id, true)
		&& Session.FindInfrastructureStatus(Document.TransportLinks[0].Id, true)->Condition == EMilInfrastructureCondition::Restricted);

	int32 Moving = 0;
	TSet<FName> RepresentedStates;
	for (const FMilStrategicFormation& Formation : Session.Formations)
	{
		Moving += Formation.MovementState == EMilStrategicMovementState::Moving;
		RepresentedStates.Add(Formation.StateId);
	}
	TestEqual(TEXT("alle ausgegebenen Auftraege sind aktiv"), Moving, IssuedOrders);
	TestTrue(TEXT("Verbaende sind ueber mehrere Staaten des Pilotgebiets verteilt"), RepresentedStates.Num() >= 3);

	FMilFrontLine& Front = Session.FrontLines[0];
	FMilGeoCoordinate ShiftedPoint = Front.Points[1];
	ShiftedPoint.Longitude += 0.1;
	TestTrue(TEXT("freie Frontlinie wird im Sessionzustand revisioniert verschoben"),
		Session.MoveFrontPoint(Front.Id, 1, ShiftedPoint, TEXT("M7-End-to-End-Test")));
	TestEqual(TEXT("Frontrevision erhoeht"), Session.FrontLines[0].Revision, 2);
	TestEqual(TEXT("Verwaltungsbreite bleibt unveraendert"),
		Document.FindRegion(TEXT("region:de:de-by"))->OuterRing(0)->Num(), OriginalRegionPointCount);
	TestTrue(TEXT("Verwaltungskoordinate bleibt unveraendert"),
		(*Document.FindRegion(TEXT("region:de:de-by"))->OuterRing(0))[0].Latitude == OriginalRegionPoint.Latitude
		&& (*Document.FindRegion(TEXT("region:de:de-by"))->OuterRing(0))[0].Longitude == OriginalRegionPoint.Longitude);

	Session.AdvanceHours(Document, 0.25);
	TArray<FString> ValidationErrors;
	const bool bSessionValid = Session.Validate(Document, ValidationErrors);
	TestTrue(FString::Printf(TEXT("kombinierter Sessionzustand bleibt gueltig: %s"),
		*FString::Join(ValidationErrors, TEXT("; "))), bSessionValid);

	FString Json;
	FMilWorldMapSession Restored;
	const double PersistenceStart = FPlatformTime::Seconds();
	const bool bSaved = Session.ToJsonString(Json, &Error);
	const bool bLoaded = bSaved && FMilWorldMapSession::FromJsonString(Json, Document, Restored, &Error);
	const double PersistenceMs = (FPlatformTime::Seconds() - PersistenceStart) * 1000.0;
	TestTrue(FString::Printf(TEXT("Session-Roundtrip erfolgreich: %s"), *Error), bLoaded);
	TestTrue(FString::Printf(TEXT("Session-Speichern/Laden unter 1 s: %.2f ms"), PersistenceMs), PersistenceMs < 1000.0);
	TestTrue(TEXT("Session dupliziert keine statischen Regionen, Knoten, Verkehrswege oder anerkannten Grenzen"),
		!Json.Contains(TEXT("\"regions\"")) && !Json.Contains(TEXT("\"infrastructureNodes\""))
		&& !Json.Contains(TEXT("\"transportLinks\"")) && !Json.Contains(TEXT("\"recognizedBoundaries\"")));
	TestTrue(TEXT("50 Verbaende und alle dynamischen Layer ueberstehen den Roundtrip"),
		Restored.Formations.Num() == 50 && Restored.TerritorialClaims.Num() == 1
		&& Restored.ControlAreas.Num() == 1 && Restored.FrontLines.Num() == 1
		&& Restored.InfrastructureStates.Num() == Session.InfrastructureStates.Num());
	AddInfo(FString::Printf(TEXT("WK2-M7 Vertical Slice: 50 formations, %d orders, persistence %.2f ms"),
		IssuedOrders, PersistenceMs));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapRegionalScaleTest, "MilSim.WorldMap.WK2.RegionalScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapRegionalScaleTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Document;
	FString Error;
	if (!FMilWorldMapDocument::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json"), Document, &Error))
	{
		AddError(Error);
		return true;
	}
	FMilWorldMapSession Session;
	const int32 IssuedOrders = Session.InitializeRegionalSlice(Document, 500, 500);
	TestEqual(TEXT("500 Lastverbaende erhalten reale Pilotauftraege"), IssuedOrders, 500);
	const double Start = FPlatformTime::Seconds();
	for (int32 Step = 0; Step < 100; ++Step) Session.AdvanceHours(Document, 0.001);
	const double AverageTickMs = (FPlatformTime::Seconds() - Start) * 1000.0 / 100.0;
	AddInfo(FString::Printf(TEXT("WK2-M7 regional tick: 500 formations on pilot network, average %.3f ms"), AverageTickMs));
	TestTrue(FString::Printf(TEXT("500 Verbaende unter 2 ms je regionalem Tick: %.3f ms"), AverageTickMs),
		AverageTickMs < 2.0);
	TArray<FString> Errors;
	TestTrue(TEXT("regionaler Lastzustand bleibt gueltig"), Session.Validate(Document, Errors));
	return true;
}

#endif
