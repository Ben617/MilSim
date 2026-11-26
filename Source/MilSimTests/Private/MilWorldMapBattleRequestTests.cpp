#include "Misc/AutomationTest.h"
#include "MilBattleContract.h"
#include "MilBattleGateway.h"
#include "MilStrategicBattleRequest.h"
#include "MilStrategicForces.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicOperations.h"
#include "MilStrategicPolitics.h"
#include "MilStrategicSimulation.h"
#include "MilStrategicUnitValues.h"
#include "MilWorldMapData.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel GS: Bruecke Weltkarte -> Gefecht ueber den gemeinsamen Vertrag. Ein Gefechtspaket der Weltkarte (WK7-M5)
// wird zur Gefechtsanfrage (Adapter in MilSimWorldMap), und genau diese Anfrage nimmt das Gefecht an
// (MilSim::BattleGateway::MakeSetup). Damit ist die Schnittstelle von beiden Seiten in einem Test festgehalten.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapBattleRequestTest, "MilSim.WorldMap.BattleRequest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapBattleRequestTest::RunTest(const FString& Parameters)
{
	// Weltkartendaten: zwei Akteure, zwei Strukturen mit Gliederung des Gefechts, ein Angriffsauftrag
	FMilStrategicForcePackage Forces;
	FMilStrategicActorDefinition De;
	De.Id = TEXT("actor:de");
	De.StateId = TEXT("state:de");
	FMilStrategicActorDefinition Ru;
	Ru.Id = TEXT("actor:ru");
	Ru.StateId = TEXT("state:ru");
	Forces.Actors = { De, Ru };
	FMilForceStructureDefinition DeKp;
	DeKp.Id = TEXT("structure:de-pzgrenkp");
	DeKp.TacticalTemplateId = TEXT("DA_Org_DEU_PzGrenKp");
	FMilForceStructureDefinition RuKp;
	RuKp.Id = TEXT("structure:ru-msk");
	RuKp.TacticalTemplateId = TEXT("DA_Org_RUS_MotSchtzKp");
	Forces.Structures = { DeKp, RuKp };

	FMilStrategicOperationsPackage Operations;
	FMilStrategicOperationOrderDefinition AttackDef;
	AttackDef.Id = TEXT("order:attack");
	AttackDef.Type = EMilStrategicOperationOrderType::Attack;
	Operations.OrderDefinitions = { AttackDef };

	FMilStrategicEngagement Engagement;
	Engagement.Id = TEXT("engagement:test");
	Engagement.SideAActorId = De.Id;
	Engagement.SideBActorId = Ru.Id;
	Engagement.ObjectiveId = TEXT("objective:test");
	Engagement.Center.Latitude = 51.0;
	Engagement.Center.Longitude = 10.0;

	FMilStrategicBattlePackageRecord Package;
	Package.Id = TEXT("battlepkg:test");
	Package.EngagementId = Engagement.Id;
	Package.ContentHash = TEXT("abc123");
	Package.ResolutionMode = EMilStrategicBattleResolutionMode::TacticalPlayer;
	Package.Center = Engagement.Center;
	Package.RadiusKm = 1.5;
	Package.RandomSeed = 11;
	Package.SourceSessionRevision = 5;
	FMilStrategicBattleFormationSnapshot DeSnap;
	DeSnap.FormationId = TEXT("formation:de-1");
	DeSnap.ActorId = De.Id;
	DeSnap.StructureDefinitionId = DeKp.Id;
	DeSnap.Position.Latitude = 51.005;
	DeSnap.Position.Longitude = 10.0;
	FMilStrategicBattlePersonnelSnapshot Infantry;
	Infantry.CategoryId = TEXT("personnel:infantry");
	Infantry.Deployable = 100;
	Infantry.Wounded = 3;
	DeSnap.Personnel = { Infantry };
	FMilStrategicResourceAmount Fuel;
	Fuel.ResourceId = TEXT("resource:fuel");
	Fuel.Quantity = 8000;
	DeSnap.Supply.Inventory.Amounts = { Fuel };
	DeSnap.bReadinessKnown = true;
	DeSnap.DerivedReadiness = 0.8;
	FMilStrategicBattleFormationSnapshot RuSnap;
	RuSnap.FormationId = TEXT("formation:ru-1");
	RuSnap.ActorId = Ru.Id;
	RuSnap.StructureDefinitionId = RuKp.Id;
	Package.Formations = { DeSnap, RuSnap };
	FMilStrategicBattleResourceReservation Reservation;
	Reservation.FormationId = DeSnap.FormationId;
	Reservation.ResourceId = Fuel.ResourceId;
	Reservation.MaximumConsumption = 3000;
	Package.ResourceReservations = { Reservation };
	FMilStrategicOperationOrder Attack;
	Attack.Id = TEXT("order:ru-attack");
	Attack.DefinitionId = AttackDef.Id;
	Attack.FormationIds = { RuSnap.FormationId };
	Package.SourceOrders = { Attack };
	Package.SideAKnownEnemyFormationIds = { RuSnap.FormationId };

	// Weltkarte -> Anfrage (Mensch fuehrt Deutschland)
	FMilBattleRequest Request;
	TArray<FString> Problems;
	const bool bMade = MilSim::WorldMap::MakeBattleRequest(Package, Engagement, Forces, Operations, De.Id, Request, Problems);
	for (const FString& P : Problems) { AddError(P); }
	TestTrue(TEXT("Anfrage aus dem Gefechtspaket"), bMade);
	TestEqual(TEXT("Paket und Pruefsumme mitgenommen"), Request.PackageHash, FString(TEXT("abc123")));
	TestEqual(TEXT("Seite A vom Menschen gefuehrt"), static_cast<int32>(Request.Sides[0].Control), static_cast<int32>(EMilBattleControl::Player));
	TestEqual(TEXT("Seite B greift an (Quellauftrag)"), static_cast<int32>(Request.Sides[1].Order), static_cast<int32>(EMilBattleOrder::Attack));
	TestEqual(TEXT("Gliederung aus der Strukturdefinition"), Request.Formations[0].TacticalTemplateId, FName(TEXT("DA_Org_DEU_PzGrenKp")));
	TestTrue(TEXT("Vorrat mit Reservierung"), Request.Formations[0].Supply.Num() == 1 && Request.Formations[0].Supply[0].MaximumConsumption == 3000.0);
	TestTrue(TEXT("Bereitschaft"), FMath::IsNearlyEqual(Request.Formations[0].Readiness, 0.8f));
	TestTrue(TEXT("versiegelt"), !Request.ContentHash.IsEmpty() && Request.ContentHash == MilSim::BattleContract::ComputeHash(Request));

	// JSON-Rundlauf (so reist die Anfrage) und Annahme durch das Gefecht
	FString Json;
	FMilBattleRequest Back;
	FString Error;
	TestTrue(TEXT("als JSON hin und zurueck"), MilSim::BattleContract::ToJson(Request, Json) && MilSim::BattleContract::FromJson(Json, Back, &Error));
	FMilScenarioSetup Setup;
	Problems.Reset();
	const bool bAccepted = MilSim::BattleGateway::MakeSetup(Back, Setup, Problems);
	for (const FString& P : Problems) { AddError(P); }
	TestTrue(TEXT("das Gefecht nimmt die Anfrage der Weltkarte an"), bAccepted);
	TestTrue(TEXT("erzeugte Karte aus dem Gefechtsraum (3 km)"), Setup.bGenerateWorld && FMath::IsNearlyEqual(Setup.World.SizeMetersX, 3000.f));
	TestEqual(TEXT("Verband mit Herkunft auf Seite 0"), Setup.Sides[0].Forces.Num() == 1 ? Setup.Sides[0].Forces[0].OriginId : NAME_None, FName(TEXT("formation:de-1")));
	TestEqual(TEXT("KI-Seite greift an"), static_cast<int32>(Setup.Sides[1].AIOrder), static_cast<int32>(EMilScenarioAIOrder::Attack));
	return true;
}

// Rueckweg mit echter Weltkartensitzung (WK2..WK7-Pakete): Gefechtspaket -> Anfrage -> Gefechtsergebnis -> Bericht ->
// ImportBattleReport -> ApplyBattleReport. Das Ergebnis ist hier von Hand gebaut, wie es das Gefecht liefern soll (GS-M4).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldMapBattleReturnTest, "MilSim.WorldMap.BattleReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldMapBattleReturnTest::RunTest(const FString& Parameters)
{
	FMilWorldMapDocument Map;
	FMilStrategicForcePackage Forces;
	FMilStrategicPoliticsPackage Politics;
	FMilStrategicLogisticsPackage Logistics;
	FMilStrategicUnitValuesPackage UnitValues;
	FMilStrategicOperationsPackage Operations;
	FString Error;
	TArray<FString> Errors;
	const FString Dir = FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap");
	if (!(FMilWorldMapDocument::LoadJsonFile(Dir / TEXT("WK2_CentralEurope.json"), Map, &Error)
		&& FMilStrategicForcePackage::LoadJsonFile(Dir / TEXT("WK3_CentralEuropeForces.json"), Map, Forces, Errors)
		&& FMilStrategicPoliticsPackage::LoadJsonFile(Dir / TEXT("WK4_CentralEuropePolitics.json"), Forces, Politics, Errors)
		&& FMilStrategicLogisticsPackage::LoadJsonFile(Dir / TEXT("WK5_CentralEuropeLogistics.json"), Map, Forces, Logistics, Errors)
		&& FMilStrategicUnitValuesPackage::LoadJsonFile(Dir / TEXT("WK6_CentralEuropeUnitValues.json"), Map, Forces, Logistics, UnitValues, Errors)
		&& FMilStrategicOperationsPackage::LoadJsonFile(Dir / TEXT("WK7_CentralEuropeOperations.json"), Map, Forces, Politics, Logistics, UnitValues, Operations, Errors)))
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
	if (Session.RebuildFrontSections(Map, Forces, Operations, TEXT("GS Rueckweg"), &Error) <= 0)
	{
		AddError(Error.IsEmpty() ? TEXT("Frontabschnitte fehlen") : Error);
		return true;
	}
	const FName BlueId(TEXT("actor:exercise:blue"));
	const FName RedId(TEXT("actor:exercise:red"));
	const FMilStrategicFrontSection* Section = Session.FrontSections.FindByPredicate([&](const FMilStrategicFrontSection& C)
	{
		return C.SideAActorId == BlueId && C.SideBActorId == RedId && C.RegionIds.Contains(TEXT("region:de"));
	});
	const FMilStrategicFormation* Blue = Session.Formations.FindByPredicate([&](const FMilStrategicFormation& F)
	{
		return F.ActorId == BlueId && F.Condition.Availability == EMilStrategicAvailability::Active;
	});
	const FMilStrategicFormation* Red = Session.Formations.FindByPredicate([&](const FMilStrategicFormation& F)
	{
		return F.ActorId == RedId && F.Condition.Availability == EMilStrategicAvailability::Active;
	});
	if (!Section || !Blue || !Red)
	{
		AddError(TEXT("Rueckweg benoetigt deutschen Frontabschnitt sowie blauen und roten Verband"));
		return true;
	}
	FMilStrategicEngagement Engagement;
	Engagement.Id = TEXT("engagement:test:gs-return");
	Engagement.SectionId = Section->Id;
	Engagement.SideAActorId = BlueId;
	Engagement.SideBActorId = RedId;
	Engagement.FormationIds = { Blue->Id, Red->Id };
	Engagement.InitiatorActorId = BlueId;
	Engagement.Center = Session.FrontLines[0].Points[0];
	Engagement.RadiusKm = Operations.ContactDistanceKm;
	Engagement.WindowStart = Session.CurrentTime;
	Engagement.WindowEnd = Session.CurrentTime + FTimespan::FromHours(12.0);
	Engagement.SourceSectionRevision = Section->Revision;
	Engagement.SourceRelationRevision = 1;
	Engagement.ClosestDistanceKm = 1.0;
	Engagement.TriggerExplanation = TEXT("GS Rueckweg: fiktiver Kontakt");
	Engagement.Status = EMilStrategicEngagementStatus::AwaitingDecision;
	Engagement.Revision = 1;
	Engagement.ChangedAt = Session.CurrentTime;
	Engagement.ChangeReason = TEXT("GS Rueckweg");
	Session.Engagements.Add(Engagement);
	FMilStrategicEngagementRevision Initial;
	Initial.EngagementId = Engagement.Id;
	Initial.Revision = 1;
	Initial.Type = EMilStrategicOperationsChangeType::Created;
	Initial.State = Engagement;
	Initial.RequestingActorId = BlueId;
	Initial.ChangedAt = Engagement.ChangedAt;
	Initial.Reason = Engagement.ChangeReason;
	Session.EngagementRevisions.Add(Initial);

	FMilStrategicBattlePackageRecord Package;
	if (!TestTrue(*FString::Printf(TEXT("Spielerpaket entschieden und materialisiert (%s)"), *Error),
		Session.DecideEngagementResolution(Forces, BlueId, EMilStrategicControlMode::Human, Engagement.Id,
			EMilStrategicBattleResolutionMode::TacticalPlayer, 1, TEXT("GS Rueckweg"), &Error)
		&& Session.MaterializeBattlePackage(Map, Forces, Politics, Logistics, UnitValues, Operations, Engagement.Id, 2,
			TEXT("GS Rueckweg Paket"), Package, &Error)))
	{
		return true;
	}

	// Paket -> Anfrage
	FMilBattleRequest Request;
	TArray<FString> Problems;
	const bool bRequest = MilSim::WorldMap::MakeBattleRequest(Package, *Session.FindEngagement(Engagement.Id), Forces, Operations, BlueId, Request, Problems);
	AddInfo(FString::Printf(TEXT("Anfrage: %d Verbaende, %d Infrastrukturobjekte; Befunde: %s"), Request.Formations.Num(),
		Request.InfrastructureObjectIds.Num(), *FString::Join(Problems, TEXT("; "))));
	TestTrue(TEXT("Anfrage aus dem echten Paket"), bRequest);
	TestEqual(TEXT("Infrastruktur des Pakets mitgegeben"), Request.InfrastructureObjectIds.Num(), Package.InfrastructureNodeIds.Num());

	// Gefechtsergebnis, wie es das Gefecht liefern soll: Seite A (Blau, Mensch, Initiator) gewinnt 0,4 km
	FMilBattleResult Result;
	Result.ResultId = TEXT("battleresult:gs-return");
	Result.RequestId = Request.RequestId;
	Result.PackageId = Request.PackageId;
	Result.PackageHash = Request.PackageHash;
	Result.OperationId = Request.OperationId;
	Result.EndReason = EMilBattleEndReason::Victory;
	Result.WinningSide = 0;
	Result.PlayedMinutes = 42.f;
	Result.TerritorialShiftKm = 0.4f;
	int32 ExpectedKilled = 0;
	for (const FMilBattleFormation& F : Request.Formations)
	{
		FMilBattleFormationResult& Out = Result.Formations.AddDefaulted_GetRef();
		Out.FormationId = F.FormationId;
		for (const FMilBattlePersonnel& P : F.Personnel)
		{
			FMilBattlePersonnelLoss& L = Out.PersonnelLosses.AddDefaulted_GetRef();
			L.CategoryId = P.CategoryId;
			L.Killed = P.Deployable / 20;
			L.Wounded = P.Deployable / 10;
			ExpectedKilled += L.Killed;
		}
		for (const FMilBattleSystem& S : F.Systems)
		{
			FMilBattleSystemLoss& L = Out.SystemLosses.AddDefaulted_GetRef();
			L.SystemId = S.SystemId;
			L.Destroyed = S.Operational / 10;
			L.Abandoned = S.Operational > 10 ? 1 : 0;
		}
		for (const FMilBattleSupply& S : F.Supply)
		{
			if (S.MaximumConsumption >= 0.0)
			{
				Out.Consumption.Add({ S.ResourceId, FMath::Min(S.Available, S.MaximumConsumption) * 0.5 });
			}
		}
		const bool bA = F.Side == 0;
		Out.MoraleDelta = bA ? 0.05f : -0.2f;
		Out.ExperienceDelta = 0.05f;
		Out.DisplacementKm = bA ? 0.4f : -0.4f;
	}
	if (Request.InfrastructureObjectIds.Num() > 0)
	{
		FMilBattleInfrastructureEffect Hit;
		Hit.ObjectId = Request.InfrastructureObjectIds[0];
		Hit.DamageFraction = 0.1f;
		Hit.Explanation = TEXT("Treffer im Gefecht");
		Result.Infrastructure.Add(Hit);
	}
	Result.Summary = TEXT("Blau nimmt den Uebergang und drueckt Rot 400 m zurueck.");
	MilSim::BattleContract::Seal(Result);

	// Ergebnis reist als JSON zurueck
	FString Json;
	FMilBattleResult Back;
	TestTrue(TEXT("Ergebnis als JSON hin und zurueck"), MilSim::BattleContract::ToJson(Result, Json) && MilSim::BattleContract::FromJson(Json, Back, &Error));

	// Ergebnis -> Bericht -> Import -> Anwendung als eine atomare GS-M6-Grenze
	FMilStrategicBattleReportRecord Report;
	FMilStrategicBattleReportApplication Application;
	Problems.Reset();
	const FName ApplicationId(TEXT("battle-application:gs-return"));
	const bool bReport = MilSim::WorldMap::ApplyBattleResult(Back, Request, Package, Map, Forces, Politics,
		Logistics, UnitValues, Operations, ApplicationId, TEXT("GS Rueckweg"), Session,
		Report, Application, Problems, &Error);
	for (const FString& P : Problems) { AddError(P); }
	if (!TestTrue(TEXT("Ergebnis atomar bis in die Weltkarte angewendet"), bReport))
	{
		return true;
	}
	TestEqual(TEXT("Initiator siegt = Ziel genommen"), static_cast<int32>(Report.EndReason), static_cast<int32>(EMilStrategicBattleEndReason::ObjectiveSecured));
	TestEqual(TEXT("ein Ausgang je Verband des Pakets"), Report.FormationOutcomes.Num(), Package.Formations.Num());
	int32 ReportKilled = 0;
	for (const FMilStrategicBattleFormationOutcome& O : Report.FormationOutcomes)
	{
		for (const FMilStrategicBattlePersonnelEffect& E : O.Personnel) { ReportKilled += E.Killed; }
	}
	TestEqual(TEXT("Gefallene vollstaendig uebernommen"), ReportKilled, ExpectedKilled);
	const FMilStrategicEngagement* Done = Session.FindEngagement(Engagement.Id);
	TestTrue(TEXT("Gefecht abgeschlossen, Paket inaktiv"), Done && Done->Status == EMilStrategicEngagementStatus::Completed && !Session.BattlePackages[0].bActive);
	Errors.Reset();
	TestTrue(*FString::Printf(TEXT("Sitzung bleibt gueltig: %s"), *FString::Join(Errors, TEXT("; "))),
		Session.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors));
	const int32 ApplicationsAfterFirstReturn = Session.BattleReportApplications.Num();
	FMilStrategicBattleReportRecord RetryReport;
	FMilStrategicBattleReportApplication RetryApplication;
	Problems.Reset();
	TestTrue(TEXT("derselbe Ruecklauf ist idempotent"), MilSim::WorldMap::ApplyBattleResult(Back, Request,
		Package, Map, Forces, Politics, Logistics, UnitValues, Operations, ApplicationId, TEXT("GS Rueckweg Retry"),
		Session, RetryReport, RetryApplication, Problems, &Error));
	TestEqual(TEXT("Retry erzeugt keine zweite Anwendung"), Session.BattleReportApplications.Num(), ApplicationsAfterFirstReturn);
	TestEqual(TEXT("Retry quittiert dieselbe Anwendung"), RetryApplication.Id, Application.Id);

	// Fremdes Ergebnis wird abgelehnt und darf die Session nicht teilweise veraendern.
	FMilBattleResult Foreign = Back;
	Foreign.PackageHash = TEXT("falsch");
	Foreign.ContentHash.Reset();
	MilSim::BattleContract::Seal(Foreign);
	FString BeforeForeign;
	Session.ToJsonString(BeforeForeign, &Error);
	Problems.Reset();
	TestFalse(TEXT("Ergebnis zu anderem Paket wird abgelehnt"), MilSim::WorldMap::ApplyBattleResult(Foreign,
		Request, Package, Map, Forces, Politics, Logistics, UnitValues, Operations,
		TEXT("battle-application:gs-return:foreign"), TEXT("ungueltig"), Session,
		RetryReport, RetryApplication, Problems, &Error));
	FString AfterForeign;
	Session.ToJsonString(AfterForeign, &Error);
	TestEqual(TEXT("abgelehnter Ruecklauf veraendert keinen Teilzustand"), AfterForeign, BeforeForeign);
	return true;
}

#endif
