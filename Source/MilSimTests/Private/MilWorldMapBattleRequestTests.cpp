#include "Misc/AutomationTest.h"
#include "MilBattleContract.h"
#include "MilBattleGateway.h"
#include "MilStrategicBattleRequest.h"
#include "MilStrategicForces.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicOperations.h"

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

#endif
