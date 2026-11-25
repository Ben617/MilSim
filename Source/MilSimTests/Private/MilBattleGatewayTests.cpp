#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilBattleContract.h"
#include "MilBattleGateway.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilGameplayTags.h"
#include "MilSaveGame.h"
#include "MilControlMeasureSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel GS (GS-M2): Gefecht aus einer Gefechtsanfrage. Grundlage ist die gemeinsame Beispielanfrage
// Data/Battle/Examples/request_v1.json (der Mensch fuehrt dort Seite B).
namespace MilBattleGatewayTest
{
	bool LoadExample(FMilBattleRequest& Out, FString& OutError)
	{
		FString Json;
		return FFileHelper::LoadFileToString(Json, *(FPaths::ProjectDir() / TEXT("Data/Battle/Examples/request_v1.json")))
			&& MilSim::BattleContract::FromJson(Json, Out, &OutError);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBattleGatewaySetupTest, "MilSim.Game.BattleGateway.Setup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBattleGatewaySetupTest::RunTest(const FString& Parameters)
{
	FMilBattleRequest Request;
	FString Error;
	if (!TestTrue(*FString::Printf(TEXT("Beispielanfrage gelesen (%s)"), *Error), MilBattleGatewayTest::LoadExample(Request, Error)))
	{
		return false;
	}
	FMilScenarioSetup Setup;
	TArray<FString> Problems;
	int32 Sides[2] = { -1, -1 };
	const bool bOk = MilSim::BattleGateway::MakeSetup(Request, Setup, Problems, Sides);
	for (const FString& P : Problems) { AddError(P); }
	if (!TestTrue(TEXT("Aufstellung abgeleitet"), bOk))
	{
		return true;
	}
	TestTrue(TEXT("erzeugte Karte"), Setup.bGenerateWorld && Setup.World.Seed == 7 && FMath::IsNearlyEqual(Setup.World.SizeMetersX, 2000.f));
	TestEqual(TEXT("Mensch (Anfrage-Seite B) fuehrt Szenarioseite 0"), Sides[0], 1);
	TestEqual(TEXT("Spielerfraktion auf Seite 0"), Setup.Sides[0].Faction, GetDefault<UMilSimSettings>()->DefaultPlayerFaction);
	TestEqual(TEXT("Mensch ohne KI-Auftrag"), static_cast<int32>(Setup.Sides[0].AIOrder), static_cast<int32>(EMilScenarioAIOrder::None));
	TestEqual(TEXT("KI-Seite verteidigt"), static_cast<int32>(Setup.Sides[1].AIOrder), static_cast<int32>(EMilScenarioAIOrder::Defend));
	TestEqual(TEXT("Staat aus der Weltkarte (state:ru)"), Setup.Sides[0].Nation, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Russia")));
	TestEqual(TEXT("Staat aus der Weltkarte (state:de)"), Setup.Sides[1].Nation, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Germany")));
	TestEqual(TEXT("ein Verband je Seite (die Untergliederung steckt in der Kompanie)"), Setup.Sides[0].Forces.Num() + Setup.Sides[1].Forces.Num(), 2);
	if (Setup.Sides[1].Forces.Num() == 1)
	{
		TestEqual(TEXT("Herkunfts-ID am Verband"), Setup.Sides[1].Forces[0].OriginId, FName(TEXT("formation:de-pzgrenkp-1")));
		TestTrue(TEXT("Gliederung aus den Realdaten"), Setup.Sides[1].Forces[0].Template.Contains(TEXT("/Real/Organizations/DA_Org_DEU_PzGrenKp")));
	}
	TestEqual(TEXT("Zeitlimit"), static_cast<int32>(Setup.Options.Victory), static_cast<int32>(EMilVictoryCondition::TimeLimit));
	TestTrue(TEXT("Umwelt"), FMath::IsNearlyEqual(Setup.Options.HourOfDay, 9.f) && FMath::IsNearlyEqual(Setup.Options.Fog, 0.2f));

	// Fehlende Zuordnung: kein stiller Ersatz
	FMilBattleRequest Unknown = Request;
	Unknown.ContentHash.Reset();
	Unknown.Formations[2].TacticalTemplateId = TEXT("DA_Org_GibtEsNicht");
	Problems.Reset();
	TestFalse(TEXT("unbekannte Gliederung wird abgelehnt"), MilSim::BattleGateway::MakeSetup(Unknown, Setup, Problems));
	AddInfo(FString::Printf(TEXT("Befund: %s"), *FString::Join(Problems, TEXT("; "))));
	return true;
}

// Gefecht aufgebaut: die Verbaende tragen ihre Herkunfts-ID
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBattleGatewayBuildTest, "MilSim.Game.Integration.BattleGateway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBattleGatewayBuildTest::RunTest(const FString& Parameters)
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
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Scenario || !Instance)
		{
			return false;
		}
		FMilBattleRequest Request;
		FString Error;
		FMilScenarioSetup Setup;
		TArray<FString> Problems;
		int32 Sides[2] = { -1, -1 };
		if (!MilBattleGatewayTest::LoadExample(Request, Error))
		{
			AddError(FString::Printf(TEXT("Anfrage: %s"), *Error));
			return true;
		}
		// GS-M3: bewusst stark gekuerzter Ist-Bestand der deutschen Kompanie.
		FMilBattleFormation* German = Request.Formations.FindByPredicate(
			[](const FMilBattleFormation& F) { return F.FormationId == FName(TEXT("formation:de-pzgrenkp-1")); });
		if (German)
		{
			German->Personnel[0].Deployable = 8;
			German->Systems[0].Operational = 3;
			German->Systems[0].Damaged = 1;
			German->Supply[0].Available = 100.0;
			German->Supply[0].MaximumConsumption = 100.0;
			German->Morale = 0.4f;
			German->Experience = 1.f;
			German->Readiness = 0.5f;
			Request.ContentHash.Reset();
		}
		if (!MilSim::BattleGateway::MakeSetup(Request, Setup, Problems, Sides))
		{
			AddError(FString::Printf(TEXT("Anfrage: %s %s"), *Error, *FString::Join(Problems, TEXT("; "))));
			return true;
		}
		const FMilBattleFormation* GeoFormation = Request.Formations.FindByPredicate(
			[](const FMilBattleFormation& F) { return F.FormationId == FName(TEXT("formation:de-pzgrenkp-1")); });
		const FMilScenarioForce* GeoForce = Setup.Sides[Sides[0] == 0 ? 0 : 1].Forces.FindByPredicate(
			[](const FMilScenarioForce& F) { return F.OriginId == FName(TEXT("formation:de-pzgrenkp-1")); });
		if (GeoFormation && GeoForce)
		{
			const FVector2D Expected = MilSim::BattleContract::GeoToLocal(Request.Map.Center, GeoFormation->Position);
			TestTrue(TEXT("Geo-Anker unter einem Meter"), GeoForce->bHasBattlePosition
				&& FVector2D::Distance(Expected, GeoForce->BattlePosition) < 100.0);
		}
		TestEqual(TEXT("Geo-Ziel in die Aufstellung uebernommen"), Setup.BattleObjectives.Num(), Request.Objectives.Num());
		Instance->RestoreBattleContext(Request, Sides[0], Sides[1]);
		Instance->SetEditedWorld(nullptr);
		TestTrue(*FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), Scenario->BuildScenario(Setup, &Error));
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		TSet<FName> Origins;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (const FMilOrgId Org : Scenario->GetSideOrgs(Side))
			{
				if (const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Org))
				{
					Origins.Add(Node->OriginId);
				}
			}
		}
		AddInfo(FString::Printf(TEXT("Herkunfts-IDs im Gefecht: %s"), *FString::JoinBy(Origins, TEXT(", "), [](FName N) { return N.ToString(); })));
		TestTrue(TEXT("deutsche Kompanie mit Herkunft"), Origins.Contains(FName(TEXT("formation:de-pzgrenkp-1"))));
		TestTrue(TEXT("russische Kompanie mit Herkunft"), Origins.Contains(FName(TEXT("formation:ru-msk-1"))));
		if (const UMilControlMeasureSubsystem* Measures = W->GetSubsystem<UMilControlMeasureSubsystem>())
		{
			const FMilControlMeasure* Objective = Measures->GetAll().FindByPredicate(
				[](const FMilControlMeasure& M) { return M.Name == TEXT("objective:hill-212"); });
			TestTrue(TEXT("Geo-Ziel im Gefecht angelegt"), Objective && !Objective->Points.IsEmpty()
				&& FVector2D::Distance(Objective->Points[0], Setup.BattleObjectives[0].Position) < 1.0);
		}

		// GS-M4: bekannte taktische Aenderungen werden als gueltiges, auf die Anfrage begrenztes Ergebnis erfasst.
		UMilUnitSubsystem* Units = W->GetSubsystem<UMilUnitSubsystem>();
		UMilVehicleSubsystem* Vehicles = W->GetSubsystem<UMilVehicleSubsystem>();
		TArray<FMilUnitId> ChangedUnits;
		TArray<FMilVehicleId> ChangedVehicles;
		// Die deutsche Beispielkompanie (interne Seite 1) besitzt sowohl Personal- als auch Systembestand.
		const FMilOrgId ChangedRoot = Scenario->GetSideOrgs(1)[0];
		Orgs->GetModel().CollectUnitsRecursive(ChangedRoot, ChangedUnits);
		Orgs->GetModel().CollectVehiclesRecursive(ChangedRoot, ChangedVehicles);
		TestEqual(TEXT("Personal auf Request gekuerzt"), ChangedUnits.Num(), 8);
		TestEqual(TEXT("Systeme auf Request gekuerzt"), ChangedVehicles.Num(), 3);
		TestTrue(TEXT("Personalkategorie an taktischen Entitaeten"), !ChangedUnits.IsEmpty()
			&& Scenario->GetBattlePersonnelCategory(ChangedUnits[0]) == FName(TEXT("personnel:infantry")));
		TestTrue(TEXT("Systemkategorie an taktischen Entitaeten"), !ChangedVehicles.IsEmpty()
			&& Scenario->GetBattleSystemCategory(ChangedVehicles[0]) == FName(TEXT("system:puma")));
		if (!ChangedUnits.IsEmpty())
		{
			const FMilUnitMorale* Morale = Units->GetStore().FindMorale(ChangedUnits[0]);
			const FMilUnitFatigue* Fatigue = Units->GetStore().FindFatigue(ChangedUnits[0]);
			const FMilUnitExperience* Experience = Units->GetStore().FindExperience(ChangedUnits[0]);
			TestTrue(TEXT("Moral aus Request"), Morale && FMath::IsNearlyEqual(Morale->Morale, 0.4f));
			TestTrue(TEXT("Bereitschaft als Anfangsermuedung"), Fatigue && FMath::IsNearlyEqual(Fatigue->Value, 0.5f));
			TestTrue(TEXT("Erfahrung aus Request"), Experience && Experience->Level > 0);
		}
		double InitialFuel = 0.0;
		int32 InitialAmmo = 0;
		for (const FMilUnitId Unit : ChangedUnits)
		{
			if (const FMilUnitWeaponState* Weapon = Units->GetStore().FindWeaponState(Unit))
			{
				for (const int32 Rounds : Weapon->Magazines) { InitialAmmo += Rounds; }
			}
		}
		for (const FMilVehicleId Vehicle : ChangedVehicles)
		{
			InitialFuel += Vehicles->GetStore().FindState(Vehicle)->Fuel;
			for (const FMilWeaponStationState& Station : Vehicles->GetStore().FindRuntime(Vehicle)->Stations)
			{
				for (const int32 Rounds : Station.Rounds) { InitialAmmo += Rounds; }
			}
		}
		TestTrue(TEXT("Kraftstoff auf Request begrenzt"), FMath::IsNearlyEqual(InitialFuel, 100.0, 0.1));
		TestEqual(TEXT("nicht uebergebene Munition bleibt leer"), InitialAmmo, 0);
		TestTrue(TEXT("Vorschaden vorgemerkt"), !ChangedVehicles.IsEmpty() && Scenario->WasBattleSystemInitiallyDamaged(ChangedVehicles[0]));
		FMilBattleResult InitialResult;
		Problems.Reset();
		TestTrue(TEXT("unveraenderter Anfangszustand ergibt Ergebnis"), MilSim::BattleGateway::BuildResult(Request, *Scenario,
			Sides, EMilBattleEndReason::Victory, InitialResult, Problems, 0));
		const FMilBattleFormationResult* InitialGerman = InitialResult.Formations.FindByPredicate([](const FMilBattleFormationResult& F)
		{
			return F.FormationId == FName(TEXT("formation:de-pzgrenkp-1"));
		});
		TestTrue(TEXT("Anfangsfehlbestand ist kein Verbrauch oder neuer Schaden"), InitialGerman
			&& InitialGerman->Consumption.IsEmpty() && InitialGerman->SystemLosses.IsEmpty());
		if (ChangedUnits.Num() >= 3)
		{
			FMilUnitHealth* Dead = Units->GetStoreMutable().FindHealthMutable(ChangedUnits[0]);
			Dead->Health = 0.f;
			Dead->Condition = MilSimTags::Condition_Dead;
			Units->CaptureUnit(ChangedUnits[1]);
			FMilUnitHealth* Wounded = Units->GetStoreMutable().FindHealthMutable(ChangedUnits[2]);
			Wounded->Health = Wounded->MaxHealth * 0.5f;
			Wounded->Condition = MilSimTags::Condition_Wounded;
			if (FMilUnitWeaponState* Weapon = Units->GetStoreMutable().FindWeaponStateMutable(ChangedUnits[2]); Weapon && !Weapon->Magazines.IsEmpty())
			{
				Weapon->Magazines[0] = 0;
			}
		}
		for (const FMilUnitId Unit : ChangedUnits)
		{
			if (FMilUnitTransform* Transform = Units->GetStoreMutable().FindTransformMutable(Unit)) { Transform->Location.X += 1000.f; }
		}
		if (!ChangedVehicles.IsEmpty())
		{
			const int32 VehicleIndex = Vehicles->GetStore().IndexOf(ChangedVehicles[0]);
			Vehicles->GetStoreMutable().GetStatesMutable()[VehicleIndex].bDestroyed = true;
			Vehicles->GetStoreMutable().GetStatesMutable()[VehicleIndex].Fuel *= 0.5f;
		}
		UMilSaveSubsystem* Saves = W->GetSubsystem<UMilSaveSubsystem>();
		UMilSaveGame* MidBattleSave = Saves ? Saves->CreateSnapshot(TEXT("GS-M5 Rundlauf")) : nullptr;
		TestTrue(TEXT("Weltkartengefecht mitten im Gefecht gespeichert"), MidBattleSave
			&& !MidBattleSave->BattleRequestJson.IsEmpty()
			&& !MidBattleSave->Scenario.BattlePersonnelCategories.IsEmpty()
			&& !MidBattleSave->Scenario.BattleSupplyBaselines.IsEmpty());
		FMilBattleResult Result;
		Problems.Reset();
		const bool bResult = MilSim::BattleGateway::BuildResult(Request, *Scenario, Sides,
			EMilBattleEndReason::Victory, Result, Problems, 0);
		for (const FString& P : Problems) { AddError(P); }
		TestTrue(TEXT("Ergebnis aus dem Gefechtszustand gebaut"), bResult);
		TestEqual(TEXT("interne Siegerseite auf Anfrage zurueckgefuehrt"), Result.WinningSide, Sides[0]);
		TestEqual(TEXT("ein Ergebnis je aufgestelltem Oberverband"), Result.Formations.Num(), 2);
		const FMilBattleFormationResult* Changed = Result.Formations.FindByPredicate([&Request, &Orgs, ChangedRoot](const FMilBattleFormationResult& F)
		{
			const FMilOrgNode* Node = Orgs->GetModel().FindOrg(ChangedRoot);
			return Node && F.FormationId == Node->OriginId;
		});
		int32 Killed = 0, WoundedCount = 0, Captured = 0;
		if (Changed)
		{
			for (const FMilBattlePersonnelLoss& Loss : Changed->PersonnelLosses)
			{
				Killed += Loss.Killed;
				WoundedCount += Loss.Wounded;
				Captured += Loss.Captured;
			}
		}
		TestTrue(TEXT("bekannte Personalverluste enthalten"), Changed && Killed == 1 && WoundedCount == 1 && Captured == 1);
		TestTrue(TEXT("zerstoertes System enthalten"), Changed && !Changed->SystemLosses.IsEmpty() && Changed->SystemLosses[0].Destroyed == 1);
		TestTrue(TEXT("Kraftstoffverbrauch aus Laufzeitbestand enthalten"), Changed && !Changed->Consumption.IsEmpty()
			&& Changed->Consumption[0].Consumed > 0.0 && Changed->Consumption[0].Consumed <= 100.0);
		TestTrue(TEXT("Endposition aus Laufzeitzustand"), Changed && FMath::IsFinite(Changed->EndPosition.Latitude)
			&& FMath::IsFinite(Changed->EndPosition.Longitude));
		TestTrue(TEXT("versiegeltes Ergebnis bleibt gueltig"), !Result.ContentHash.IsEmpty()
			&& MilSim::BattleContract::Validate(Result, &Request, Problems));
		FString ResultJson;
		FMilBattleResult RoundTrip;
		TestTrue(TEXT("Ergebnis JSON-Rundlauf"), MilSim::BattleContract::ToJson(Result, ResultJson)
			&& MilSim::BattleContract::FromJson(ResultJson, RoundTrip, &Error) && RoundTrip.ContentHash == Result.ContentHash);
		if (MidBattleSave && !ChangedVehicles.IsEmpty())
		{
			const int32 VehicleIndex = Vehicles->GetStore().IndexOf(ChangedVehicles[0]);
			Vehicles->GetStoreMutable().GetStatesMutable()[VehicleIndex].Fuel = 0.f;
			TestTrue(*FString::Printf(TEXT("Spielstand angewendet (%s)"), *Error), Saves->ApplySnapshot(*MidBattleSave, &Error));
			FMilBattleResult LoadedResult;
			Problems.Reset();
			TestTrue(TEXT("Ergebnis nach Laden gebaut"), MilSim::BattleGateway::BuildResult(Instance->GetBattleRequest(), *Scenario,
				Sides, EMilBattleEndReason::Victory, LoadedResult, Problems, 0));
			TestEqual(TEXT("Laden ergibt bytegleich versiegeltes Result"), LoadedResult.ContentHash, Result.ContentHash);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
