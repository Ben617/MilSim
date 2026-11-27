#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilBattleContract.h"
#include "MilBattleGateway.h"
#include "MilBattleSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilStrategicBattleRequest.h"
#include "MilStrategicForces.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicOperations.h"
#include "MilStrategicPolitics.h"
#include "MilStrategicSimulation.h"
#include "MilStrategicUnitValues.h"
#include "MilTestHelpers.h"
#include "MilTraining.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldMapData.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel GS (GS-M3 bis GS-M6, docs/CONCEPT_BATTLE_INTERFACE.md §14): Ist-Staerke, Ergebnis, Georeferenz,
// Speichern/Laden und der Rundlauf Weltkarte -> Gefecht -> Weltkarte.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBattleStrengthRulesTest, "MilSim.Game.BattleGateway.Strength",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBattleStrengthRulesTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::BattleGateway;
	// Personal: Gruppe fuer Gruppe bis zur einsatzbereiten Zahl, nie mehr als uebergeben
	TArray<FMilBattlePersonnel> Personnel;
	Personnel.Add({ TEXT("personnel:infantry"), 5, 2 });
	Personnel.Add({ TEXT("personnel:crew"), 2, 0 });
	TArray<int32> Category;
	AssignPersonnel(10, Personnel, Category);
	TestEqual(TEXT("Soldat 0 Infanterie"), Category[0], 0);
	TestEqual(TEXT("Soldat 5 Besatzung"), Category[5], 1);
	TestEqual(TEXT("Soldat 7 tritt nicht an"), Category[7], INDEX_NONE);
	TestEqual(TEXT("sieben treten an"), Category.FilterByPredicate([](int32 C) { return C >= 0; }).Num(), 7);
	AssignPersonnel(3, Personnel, Category);
	TestEqual(TEXT("weniger Soldaten als Bestand: alle treten an"), Category.FilterByPredicate([](int32 C) { return C >= 0; }).Num(), 3);
	AssignPersonnel(4, {}, Category);
	TestEqual(TEXT("ohne Angabe volle Gliederung"), Category[3], -2);
	// Systeme: nach Namen, dann der Rest; beschaedigte zuerst; Ueberzaehlige nicht aufgestellt
	TArray<FMilBattleSystem> Systems;
	Systems.Add({ TEXT("system:puma"), 1, 1 });
	Systems.Add({ TEXT("system:truck"), 1, 0 });
	TArray<int32> SystemOf;
	TArray<bool> Damaged;
	AssignSystems({ TEXT("DA_Vehicle_MAN"), TEXT("DA_Vehicle_DEU_Puma"), TEXT("DA_Vehicle_DEU_Puma"), TEXT("DA_Vehicle_DEU_Puma") }, Systems, SystemOf, Damaged);
	TestEqual(TEXT("Puma 1 nach Namen"), SystemOf[1], 0);
	TestEqual(TEXT("Puma 2 nach Namen"), SystemOf[2], 0);
	TestTrue(TEXT("erster Puma beschaedigt, zweiter nicht"), Damaged[1] && !Damaged[2]);
	TestEqual(TEXT("MAN auf den freien Platz"), SystemOf[0], 1);
	TestEqual(TEXT("dritter Puma nicht aufgestellt"), SystemOf[3], INDEX_NONE);
	// Kraftstoff nach Tankgroesse, je Tank hoechstens voll
	TArray<float> Fuel;
	DistributeFuel(300.0, { 400.f, 200.f }, Fuel);
	TestTrue(TEXT("halb voll nach Tankgroesse"), FMath::IsNearlyEqual(Fuel[0], 200.f) && FMath::IsNearlyEqual(Fuel[1], 100.f));
	DistributeFuel(5000.0, { 400.f }, Fuel);
	TestTrue(TEXT("nie ueber voll"), FMath::IsNearlyEqual(Fuel[0], 400.f));
	TArray<FMilBattleSupply> Supply;
	Supply.Add({ TEXT("resource:fuel"), 1200.0, 600.0 });
	double Maximum = 0.0;
	TestEqual(TEXT("Vorrat gefunden"), FindSupply(Supply, TEXT("fuel"), &Maximum), 1200.0);
	TestEqual(TEXT("Freigabe gefunden"), Maximum, 600.0);
	TestTrue(TEXT("ohne Angabe < 0"), FindSupply(Supply, TEXT("ammo")) < 0.0);
	// Stufen
	TestEqual(TEXT("Anteil 1 = Elite"), LevelOfFraction(1.f, 5), 4);
	TestEqual(TEXT("Anteil 0,5 = mittlere Stufe"), LevelOfFraction(0.5f, 5), 2);
	TestEqual(TEXT("Vorgabe"), LevelOfFraction(-1.f, 5), INDEX_NONE);
	TestEqual(TEXT("Stufe 2 = 0,5"), FractionOfLevel(2, 5), 0.5f);
	TestEqual(TEXT("volle Bereitschaft = ausgeruht"), FatigueOfReadiness(1.f), 0.f);
	// Verschiebung und Abschlussgrund
	TestEqual(TEXT("1 km vorgerueckt"), DisplacementKm(FVector2D(0, 0), FVector2D(100000, 50000), FVector2D(1, 0)), 1.f);
	TestEqual(TEXT("Sieg"), static_cast<int32>(EndReasonOf(true, 1, false, false)), static_cast<int32>(EMilBattleEndReason::Victory));
	TestEqual(TEXT("Zeitlimit ohne Sieger"), static_cast<int32>(EndReasonOf(true, INDEX_NONE, true, false)), static_cast<int32>(EMilBattleEndReason::TimeLimit));
	TestEqual(TEXT("abgebrochen"), static_cast<int32>(EndReasonOf(false, INDEX_NONE, false, true)), static_cast<int32>(EMilBattleEndReason::Aborted));
	// Raum: gedrehter Raum, Punkt ausserhalb wird an den Rand gezogen
	FMilDeploymentZone Zone;
	Zone.Center = FVector2D(1000.f, 0.f);
	Zone.HalfExtent = FVector2D(500.f, 200.f);
	Zone.FacingYaw = 90.f;
	const FVector2D Clamped = ClampIntoZone(Zone, FVector2D(1000.f, 5000.f), 0.f);
	TestTrue(TEXT("in den Raum gezogen"), Clamped.Equals(FVector2D(1000.f, 500.f), 1.f));
	TestTrue(TEXT("Punkt im Raum bleibt"), ClampIntoZone(Zone, FVector2D(1100.f, 100.f), 0.f).Equals(FVector2D(1100.f, 100.f), 1.f));
	// Vertrag: Ausbildung hin und zurueck (additiv), Pruefung des Zuwachses
	FMilBattleResult Result;
	Result.ResultId = TEXT("r");
	Result.RequestId = TEXT("q");
	FMilBattleFormationResult& F = Result.Formations.AddDefaulted_GetRef();
	F.FormationId = TEXT("f");
	F.CraftDelta = 0.25f;
	FString Json;
	FMilBattleResult Back;
	TestTrue(TEXT("JSON mit Ausbildungszuwachs"), MilSim::BattleContract::ToJson(Result, Json) && MilSim::BattleContract::FromJson(Json, Back)
		&& Back.Formations.Num() == 1 && FMath::IsNearlyEqual(Back.Formations[0].CraftDelta, 0.25f));
	F.PhysicalDelta = 2.f;
	TArray<FString> Problems;
	TestFalse(TEXT("Zuwachs ueber 1 abgelehnt"), MilSim::BattleContract::Validate(Result, nullptr, Problems));
	return true;
}

namespace MilBattleInterfaceTest
{
	bool LoadExample(FMilBattleRequest& Out)
	{
		FString Json;
		return FFileHelper::LoadFileToString(Json, *(FPaths::ProjectDir() / TEXT("Data/Battle/Examples/request_v1.json")))
			&& MilSim::BattleContract::FromJson(Json, Out);
	}

	FMilBattleFormation* FindFormation(FMilBattleRequest& Request, const TCHAR* Id)
	{
		return Request.Formations.FindByPredicate([Id](const FMilBattleFormation& F) { return F.FormationId == FName(Id); });
	}

	const FMilBattleTrackedFormation* FindTracked(const UMilBattleSubsystem& Battle, const TCHAR* Id)
	{
		return Battle.GetTracking().Formations.FindByPredicate([Id](const FMilBattleTrackedFormation& F) { return F.FormationId == FName(Id); });
	}

	const FMilBattleFormationResult* FindResult(const FMilBattleResult& Result, const TCHAR* Id)
	{
		return Result.Formations.FindByPredicate([Id](const FMilBattleFormationResult& F) { return F.FormationId == FName(Id); });
	}

	// Anfrage -> Gefecht in der geoeffneten Karte (ueber das Gefechtssubsystem, ohne Levelwechsel)
	bool Build(FAutomationTestBase& Test, UWorld* W, const FMilBattleRequest& Request)
	{
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		UMilBattleSubsystem* Battle = W->GetSubsystem<UMilBattleSubsystem>();
		FMilScenarioSetup Setup;
		TArray<FString> Problems;
		int32 Sides[2] = { 0, 1 };
		if (!Test.TestTrue(*FString::Printf(TEXT("Anfrage angenommen (%s)"), *FString::Join(Problems, TEXT("; "))),
			MilSim::BattleGateway::MakeSetup(Request, Setup, Problems, Sides)))
		{
			return false;
		}
		if (UMilGameInstance* Instance = Cast<UMilGameInstance>(W->GetGameInstance()))
		{
			Instance->SetEditedWorld(nullptr);
		}
		Battle->SetRequest(Request, Sides);
		FString Error;
		return Test.TestTrue(*FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), Scenario->BuildScenario(Setup, &Error));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBattleInterfaceTest, "MilSim.Game.Integration.BattleInterface",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBattleInterfaceTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		using namespace MilBattleInterfaceTest;
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilBattleSubsystem* Battle = W ? W->GetSubsystem<UMilBattleSubsystem>() : nullptr;
		if (!Battle)
		{
			return false;
		}
		FMilBattleRequest Request;
		if (!TestTrue(TEXT("Beispielanfrage"), LoadExample(Request)))
		{
			return true;
		}
		// deutsche Kompanie mit halber Staerke: 20 Soldaten, 2 Puma (einer beschaedigt), 300 l, Elite in Erfahrung und
		// Handwerk, Moral 0,6, Bereitschaft 0,5
		FMilBattleFormation* De = FindFormation(Request, TEXT("formation:de-pzgrenkp-1"));
		if (!TestNotNull(TEXT("deutsche Kompanie"), De))
		{
			return true;
		}
		De->Personnel = { { TEXT("personnel:infantry"), 16, 0 }, { TEXT("personnel:crew"), 4, 0 } };
		De->Systems = { { TEXT("system:puma"), 1, 1 } };
		De->Supply = { { TEXT("resource:fuel"), 300.0, 200.0 } };
		De->Experience = 1.f;
		De->CraftTraining = 1.f;
		De->Morale = 0.6f;
		De->Readiness = 0.5f;
		MilSim::BattleContract::Seal(Request);	// geaenderte Anfrage neu versiegeln
		if (!Build(*this, W, Request))
		{
			return true;
		}
		const UMilUnitSubsystem* Units = W->GetSubsystem<UMilUnitSubsystem>();
		UMilVehicleSubsystem* Vehicles = W->GetSubsystem<UMilVehicleSubsystem>();
		const UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const FMilBattleTrackedFormation* Tracked = FindTracked(*Battle, TEXT("formation:de-pzgrenkp-1"));
		if (!TestNotNull(TEXT("Kompanie verfolgt"), Tracked))
		{
			return true;
		}
		TArray<FMilUnitId> OrgUnits;
		Orgs->GetModel().CollectUnitsRecursive(Tracked->Org, OrgUnits);
		TArray<FMilVehicleId> OrgVehicles;
		Orgs->GetModel().CollectVehiclesRecursive(Tracked->Org, OrgVehicles);
		AddInfo(FString::Printf(TEXT("Kompanie: %d Soldaten, %d Fahrzeuge"), OrgUnits.Num(), OrgVehicles.Num()));
		TestTrue(TEXT("hoechstens 20 Soldaten"), OrgUnits.Num() <= 20 && OrgUnits.Num() > 0);
		TestEqual(TEXT("verfolgte Soldaten = aufgestellte"), Tracked->Units.Num(), OrgUnits.Num());
		TestTrue(TEXT("hoechstens 2 Fahrzeuge"), OrgVehicles.Num() <= 2 && OrgVehicles.Num() > 0);
		float FuelSum = 0.f;
		int32 DamagedAtStart = 0;
		for (const FMilBattleTrackedVehicle& Entry : Tracked->Vehicles)
		{
			FuelSum += Vehicles->GetStore().FindState(Entry.Vehicle)->Fuel;
			DamagedAtStart += Entry.bStartDamaged ? 1 : 0;
		}
		TestTrue(TEXT("Kraftstoff hoechstens der Vorrat"), FuelSum <= 300.f + 0.1f && FuelSum > 0.f);
		TestEqual(TEXT("ein Fahrzeug beschaedigt vorbelegt"), DamagedAtStart, 1);
		const FMilUnitStore& Store = Units->GetStore();
		const FMilUnitId First = Tracked->Units[0].Unit;
		TestTrue(TEXT("Moral 0,6"), FMath::IsNearlyEqual(Store.FindMorale(First)->Morale, 0.6f, 0.01f));
		TestEqual(TEXT("Handwerk Elite"), Store.FindTraining(First)->CraftLevel, 4);
		TestTrue(TEXT("Bereitschaft 0,5 -> erschoepft 0,25"), FMath::IsNearlyEqual(Store.FindFatigue(First)->Value, 0.25f, 0.01f));
		// GS-M5: Speichern/Laden der Verfolgung ergibt dasselbe Ergebnis
		FString RequestJson, TrackingJson;
		Battle->CaptureState(RequestJson, TrackingJson);
		// Verluste: drei Soldaten fallen, ein Fahrzeug wird zerstoert
		int32 Killed = 0;
		for (const FMilBattleTrackedUnit& Entry : Tracked->Units)
		{
			if (Killed < 3 && Entry.Category == 0)
			{
				W->GetSubsystem<UMilUnitSubsystem>()->ApplyDamage(Entry.Unit, 10000.f);
				++Killed;
			}
		}
		Vehicles->GetStoreMutable().FindStateMutable(Tracked->Vehicles[0].Vehicle)->bDestroyed = true;
		const FMilBattleResult Before = Battle->BuildResult(true);
		Battle->RestoreState(RequestJson, TrackingJson);
		FMilBattleResult Result;
		TestTrue(TEXT("Ergebnis einmal gebildet"), Battle->FinishBattle(true, &Result));
		TestFalse(TEXT("kein zweites Ergebnis"), Battle->FinishBattle(true));
		const FMilBattleFormationResult* Out = FindResult(Result, TEXT("formation:de-pzgrenkp-1"));
		const FMilBattleFormationResult* OutBefore = FindResult(Before, TEXT("formation:de-pzgrenkp-1"));
		if (!TestNotNull(TEXT("Ergebnis der Kompanie"), Out) || !TestNotNull(TEXT("Ergebnis vor dem Laden"), OutBefore))
		{
			return true;
		}
		TestEqual(TEXT("abgebrochen"), static_cast<int32>(Result.EndReason), static_cast<int32>(EMilBattleEndReason::Aborted));
		TestEqual(TEXT("drei Gefallene Infanterie"), Out->PersonnelLosses[0].Killed, 3);
		TestEqual(TEXT("ein Puma zerstoert"), Out->SystemLosses[0].Destroyed, 1);
		TestEqual(TEXT("nach dem Laden dasselbe"), OutBefore->PersonnelLosses[0].Killed, Out->PersonnelLosses[0].Killed);
		TestTrue(TEXT("Verbrauch hoechstens die Freigabe"), Out->Consumption.Num() == 1 && Out->Consumption[0].Consumed <= 200.0);
		TArray<FString> Problems;
		TestTrue(*FString::Printf(TEXT("Ergebnis gueltig: %s"), *FString::Join(Problems, TEXT("; "))),
			MilSim::BattleContract::Validate(Result, &Request, Problems));
		TestTrue(TEXT("Ergebnis versiegelt"), !Result.ContentHash.IsEmpty());
		FString Json;
		TestTrue(TEXT("Ergebnisdatei geschrieben"), FFileHelper::LoadFileToString(Json, *UMilBattleSubsystem::ResultFilePath(Request.RequestId)));
		FMilBattleResult FromFile;
		TestTrue(TEXT("Datei lesbar"), MilSim::BattleContract::FromJson(Json, FromFile) && FromFile.ContentHash == Result.ContentHash);
		const UMilGameInstance* Instance = Cast<UMilGameInstance>(W->GetGameInstance());
		TestTrue(TEXT("Ergebnis in der Spielinstanz"), Instance && Instance->GetBattleResult() && Instance->GetBattleResult()->ResultId == Result.ResultId);
		TestTrue(TEXT("Endposition georeferenziert"), Out->EndPosition.Latitude > 50.f && Out->EndPosition.Latitude < 52.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		if (UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr)
		{
			Instance->ClearBattle();	// die Anfrage darf nicht in spaetere Tests wandern
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// GS-M6: Rundlauf mit echter Weltkartensitzung (WK2..WK7-Pakete) - Paket -> Anfrage -> gespieltes Gefecht ->
// Ergebnis -> Bericht -> Import -> Anwendung, genau einmal
namespace MilBattleInterfaceTest
{
	struct FWorldMapState
	{
		FMilWorldMapDocument Map;
		FMilStrategicForcePackage Forces;
		FMilStrategicPoliticsPackage Politics;
		FMilStrategicLogisticsPackage Logistics;
		FMilStrategicUnitValuesPackage UnitValues;
		FMilStrategicOperationsPackage Operations;
		FMilWorldMapSession Session;
		FMilStrategicBattlePackageRecord Package;
		FMilBattleRequest Request;
		FName EngagementId;
	};

	bool PrepareWorldMap(FAutomationTestBase& Test, FWorldMapState& S)
	{
		FString Error;
		TArray<FString> Errors;
		const FString Dir = FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap");
		if (!(FMilWorldMapDocument::LoadJsonFile(Dir / TEXT("WK2_CentralEurope.json"), S.Map, &Error)
			&& FMilStrategicForcePackage::LoadJsonFile(Dir / TEXT("WK3_CentralEuropeForces.json"), S.Map, S.Forces, Errors)
			&& FMilStrategicPoliticsPackage::LoadJsonFile(Dir / TEXT("WK4_CentralEuropePolitics.json"), S.Forces, S.Politics, Errors)
			&& FMilStrategicLogisticsPackage::LoadJsonFile(Dir / TEXT("WK5_CentralEuropeLogistics.json"), S.Map, S.Forces, S.Logistics, Errors)
			&& FMilStrategicUnitValuesPackage::LoadJsonFile(Dir / TEXT("WK6_CentralEuropeUnitValues.json"), S.Map, S.Forces, S.Logistics, S.UnitValues, Errors)
			&& FMilStrategicOperationsPackage::LoadJsonFile(Dir / TEXT("WK7_CentralEuropeOperations.json"), S.Map, S.Forces, S.Politics, S.Logistics,
				S.UnitValues, S.Operations, Errors)))
		{
			Test.AddError(Error.IsEmpty() ? FString::Join(Errors, TEXT("; ")) : Error);
			return false;
		}
		FMilWorldMapSession& Session = S.Session;
		if (!Session.InitializeRegionalLogisticsSlice(S.Map, S.Forces, S.Politics, S.Logistics, &Error))
		{
			Test.AddError(Error);
			return false;
		}
		Session.InitializePersonnelFromPackage(S.UnitValues);
		Session.InitializeEquipmentFromPackage(S.UnitValues);
		Session.InitializeReadinessFromPackage(S.UnitValues);
		Session.OperationsPackageId = S.Operations.PackageId;
		Session.OperationsPackageRevision = S.Operations.PackageRevision;
		if (Session.RebuildFrontSections(S.Map, S.Forces, S.Operations, TEXT("GS-M6"), &Error) <= 0)
		{
			Test.AddError(Error.IsEmpty() ? TEXT("Frontabschnitte fehlen") : Error);
			return false;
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
			Test.AddError(TEXT("Rundlauf benoetigt deutschen Frontabschnitt sowie blauen und roten Verband"));
			return false;
		}
		FMilStrategicEngagement Engagement;
		Engagement.Id = TEXT("engagement:test:gs-m6");
		Engagement.SectionId = Section->Id;
		Engagement.SideAActorId = BlueId;
		Engagement.SideBActorId = RedId;
		Engagement.FormationIds = { Blue->Id, Red->Id };
		Engagement.InitiatorActorId = BlueId;
		Engagement.Center = Session.FrontLines[0].Points[0];
		Engagement.RadiusKm = S.Operations.ContactDistanceKm;
		Engagement.WindowStart = Session.CurrentTime;
		Engagement.WindowEnd = Session.CurrentTime + FTimespan::FromHours(12.0);
		Engagement.SourceSectionRevision = Section->Revision;
		Engagement.SourceRelationRevision = 1;
		Engagement.ClosestDistanceKm = 1.0;
		Engagement.TriggerExplanation = TEXT("GS-M6: fiktiver Kontakt");
		Engagement.Status = EMilStrategicEngagementStatus::AwaitingDecision;
		Engagement.Revision = 1;
		Engagement.ChangedAt = Session.CurrentTime;
		Engagement.ChangeReason = TEXT("GS-M6");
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
		S.EngagementId = Engagement.Id;
		if (!Test.TestTrue(*FString::Printf(TEXT("Spielerpaket entschieden und materialisiert (%s)"), *Error),
			Session.DecideEngagementResolution(S.Forces, BlueId, EMilStrategicControlMode::Human, Engagement.Id,
				EMilStrategicBattleResolutionMode::TacticalPlayer, 1, TEXT("GS-M6"), &Error)
			&& Session.MaterializeBattlePackage(S.Map, S.Forces, S.Politics, S.Logistics, S.UnitValues, S.Operations, Engagement.Id, 2,
				TEXT("GS-M6 Paket"), S.Package, &Error)))
		{
			return false;
		}
		TArray<FString> Problems;
		if (!Test.TestTrue(*FString::Printf(TEXT("Anfrage aus dem Paket (%s)"), *FString::Join(Problems, TEXT("; "))),
			MilSim::WorldMap::MakeBattleRequest(S.Package, *Session.FindEngagement(Engagement.Id), S.Forces, S.Operations, BlueId, S.Request, Problems)))
		{
			return false;
		}
		// Testvereinfachung: Die Uebungsdaten der Weltkarte (WK3) nennen keine Gefechtsgliederungen -
		// jeder Verband bekommt hier eine allgemeine Gliederung (oberste: Zug, darunter: Gruppe)
		for (FMilBattleFormation& Formation : S.Request.Formations)
		{
			Formation.TacticalTemplateId = Formation.ParentFormationId.IsNone() ? FName(TEXT("DA_Org_Platoon")) : FName(TEXT("DA_Org_Squad"));
		}
		// Testvereinfachung: kleine erzeugte Karte statt des Kartenpakets (Georeferenz bleibt)
		S.Request.Map.MapAssetPath.Reset();
		S.Request.Map.MapInfo.Reset();
		S.Request.Map.SizeMetersX = 2000.f;
		S.Request.Map.SizeMetersY = 2000.f;
		S.Request.Map.SettlementsPerSqKm = 0.f;
		if (!S.Request.ContentHash.IsEmpty())
		{
			MilSim::BattleContract::Seal(S.Request);
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBattleRoundTripTest, "MilSim.Game.Integration.BattleRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBattleRoundTripTest::RunTest(const FString& Parameters)
{
	TSharedRef<MilBattleInterfaceTest::FWorldMapState> State = MakeShared<MilBattleInterfaceTest::FWorldMapState>();
	if (!MilBattleInterfaceTest::PrepareWorldMap(*this, *State))
	{
		return true;
	}
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilBattleSubsystem* Battle = W ? W->GetSubsystem<UMilBattleSubsystem>() : nullptr;
		if (!Battle)
		{
			return false;
		}
		if (!MilBattleInterfaceTest::Build(*this, W, State->Request))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Gefecht: %d Verbaende verfolgt"), Battle->GetTracking().Formations.Num()));
		TestTrue(TEXT("Verbaende verfolgt"), Battle->GetTracking().Formations.Num() > 0);
		// ein paar Verluste auf beiden Seiten
		int32 Killed = 0;
		for (const FMilBattleTrackedFormation& Formation : Battle->GetTracking().Formations)
		{
			for (int32 k = 0; k < Formation.Units.Num() && k < 2; ++k)
			{
				if (Formation.Units[k].Category >= 0)
				{
					W->GetSubsystem<UMilUnitSubsystem>()->ApplyDamage(Formation.Units[k].Unit, 10000.f);
					++Killed;
				}
			}
		}
		FMilBattleResult Result;
		TestTrue(TEXT("Ergebnis gebildet"), Battle->FinishBattle(true, &Result));
		FString Json;
		FMilBattleResult Back;
		if (!TestTrue(TEXT("Ergebnis als JSON"), MilSim::BattleContract::ToJson(Result, Json) && MilSim::BattleContract::FromJson(Json, Back)))
		{
			return true;
		}
		MilBattleInterfaceTest::FWorldMapState& S = *State;
		FMilStrategicBattleReportRecord Report;
		TArray<FString> Problems;
		const bool bReport = MilSim::WorldMap::MakeBattleReport(Back, S.Request, S.Package, S.Operations, Report, Problems);
		for (const FString& P : Problems) { AddError(P); }
		if (!TestTrue(TEXT("Bericht aus dem gespielten Gefecht"), bReport))
		{
			return true;
		}
		int32 ReportKilled = 0;
		for (const FMilStrategicBattleFormationOutcome& O : Report.FormationOutcomes)
		{
			for (const FMilStrategicBattlePersonnelEffect& E : O.Personnel) { ReportKilled += E.Killed; }
		}
		TestEqual(TEXT("Gefallene im Bericht"), ReportKilled, Killed);
		FString Error;
		TestTrue(*FString::Printf(TEXT("Bericht importiert (%s)"), *Error),
			S.Session.ImportBattleReport(S.Map, S.Forces, S.Politics, S.Logistics, S.UnitValues, S.Operations, Report, &Error));
		FMilStrategicBattleReportApplication Application;
		TestTrue(*FString::Printf(TEXT("Bericht angewendet (%s)"), *Error),
			S.Session.ApplyBattleReport(S.Map, S.Forces, S.Politics, S.Logistics, S.UnitValues, S.Operations, TEXT("battle-application:gs-m6"),
				Report.Id, TEXT("GS-M6"), Application, &Error));
		FMilStrategicBattleReportApplication Again;
		TestFalse(TEXT("genau einmal uebernommen"),
			S.Session.ApplyBattleReport(S.Map, S.Forces, S.Politics, S.Logistics, S.UnitValues, S.Operations, TEXT("battle-application:gs-m6-2"),
				Report.Id, TEXT("GS-M6 zweimal"), Again, &Error));
		const FMilStrategicEngagement* Done = S.Session.FindEngagement(S.EngagementId);
		TestTrue(TEXT("Gefecht auf der Weltkarte abgeschlossen"), Done && Done->Status == EMilStrategicEngagementStatus::Completed);
		TArray<FString> Errors;
		TestTrue(*FString::Printf(TEXT("Sitzung gueltig: %s"), *FString::Join(Errors, TEXT("; "))),
			S.Session.Validate(S.Map, S.Forces, S.Politics, S.Logistics, S.UnitValues, S.Operations, Errors));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		if (UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr)
		{
			Instance->ClearBattle();	// die Anfrage darf nicht in spaetere Tests wandern
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
