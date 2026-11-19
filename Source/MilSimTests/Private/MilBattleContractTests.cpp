#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MilBattleContract.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel GS (GS-M1): Vertrag zwischen Weltkarte und Gefecht. Die Beispiele unter Data/Battle/Examples sind die
// gemeinsame Referenz beider Seiten - sie werden mit MilSimPerf.Contract.WriteExamples aus MilBattleContractExamples
// erzeugt und hier gelesen.
namespace MilBattleContractExamples
{
	FMilBattleGeoPoint At(double Lat, double Lon)
	{
		FMilBattleGeoPoint P;
		P.Latitude = Lat;
		P.Longitude = Lon;
		return P;
	}

	FMilBattleRequest Request()
	{
		FMilBattleRequest R;
		R.RequestId = TEXT("battlepkg:example-001");
		R.PackageId = TEXT("battlepkg:example-001");
		R.PackageHash = TEXT("0000000000000000000000000000000000000000");
		R.EngagementId = TEXT("engagement:example-001");
		R.OperationId = TEXT("battlepkg:example-001@1");
		R.SourceSessionRevision = 42;
		R.Seed = 7;
		R.Map.Seed = 7;
		R.Map.SizeMetersX = 2000.f;
		R.Map.SizeMetersY = 2000.f;
		R.Map.Terrain = TEXT("Hills");
		R.Map.SettlementsPerSqKm = 0.f;
		R.Map.bGeoReferenced = true;
		R.Map.Center = At(51.0, 10.0);
		R.Environment.HourOfDay = 9.f;
		R.Environment.Fog = 0.2f;
		FMilBattleSide A;
		A.ActorId = TEXT("actor:de");
		A.Faction = TEXT("MilSim.Faction.Blue");
		A.Nation = TEXT("state:de");
		A.Control = EMilBattleControl::AI;
		A.Order = EMilBattleOrder::Defend;
		A.KnownEnemyFormationIds = { TEXT("formation:ru-msk-1") };
		FMilBattleSide B;
		B.ActorId = TEXT("actor:ru");
		B.Faction = TEXT("MilSim.Faction.Red");
		B.Nation = TEXT("state:ru");
		B.Control = EMilBattleControl::Player;	// der Mensch fuehrt hier Seite B - das Gefecht stellt sie als Seite 0 auf
		B.Order = EMilBattleOrder::Attack;
		R.Sides = { A, B };
		FMilBattleFormation De;
		De.FormationId = TEXT("formation:de-pzgrenkp-1");
		De.TacticalTemplateId = TEXT("DA_Org_DEU_PzGrenKp");
		De.Side = 0;
		De.Position = At(51.004, 10.0);
		De.Personnel = { { TEXT("personnel:infantry"), 110, 4 } };
		FMilBattleSystem Puma;
		Puma.SystemId = TEXT("system:puma");
		Puma.Operational = 12;
		Puma.Damaged = 1;
		De.Systems = { Puma };
		FMilBattleSupply Fuel;
		Fuel.ResourceId = TEXT("resource:fuel");
		Fuel.Available = 12000.0;
		Fuel.MaximumConsumption = 6000.0;
		De.Supply = { Fuel };
		De.Readiness = 0.85f;
		FMilBattleFormation DeZug = De;	// Untergliederung: steckt in der Kompanie, wird nicht eigens aufgestellt
		DeZug.FormationId = TEXT("formation:de-pzgrenkp-1-zug-1");
		DeZug.ParentFormationId = De.FormationId;
		DeZug.TacticalTemplateId = TEXT("DA_Org_DEU_PlatoonIFV");
		DeZug.Systems.Reset();
		DeZug.Supply.Reset();
		FMilBattleFormation Ru;
		Ru.FormationId = TEXT("formation:ru-msk-1");
		Ru.TacticalTemplateId = TEXT("DA_Org_RUS_MotSchtzKp");
		Ru.Side = 1;
		Ru.Position = At(50.996, 10.0);
		Ru.Personnel = { { TEXT("personnel:infantry"), 95, 0 } };
		R.Formations = { De, DeZug, Ru };
		FMilBattleObjective Objective;
		Objective.ObjectiveId = TEXT("objective:hill-212");
		Objective.Position = At(51.0, 10.0);
		Objective.HeldBySide = 0;
		R.Objectives = { Objective };
		R.InfrastructureObjectIds = { TEXT("infrastructure:bridge-werra-1") };
		R.TimeLimitMinutes = 45.f;
		MilSim::BattleContract::Seal(R);
		return R;
	}

	FMilBattleResult Result(const FMilBattleRequest& R)
	{
		FMilBattleResult Out;
		Out.ResultId = TEXT("battleresult:example-001");
		Out.RequestId = R.RequestId;
		Out.PackageId = R.PackageId;
		Out.PackageHash = R.PackageHash;
		Out.OperationId = R.OperationId;
		Out.EndReason = EMilBattleEndReason::Victory;
		Out.WinningSide = 1;
		Out.PlayedMinutes = 38.5f;
		FMilBattleFormationResult De;
		De.FormationId = TEXT("formation:de-pzgrenkp-1");
		De.PersonnelLosses = { { TEXT("personnel:infantry"), 7, 15, 2, 0 } };
		FMilBattleSystemLoss Puma;
		Puma.SystemId = TEXT("system:puma");
		Puma.Destroyed = 3;
		Puma.Damaged = 2;
		De.SystemLosses = { Puma };
		De.Consumption = { { TEXT("resource:fuel"), 2400.0 } };
		De.MoraleDelta = -0.3f;
		De.ExperienceDelta = 0.05f;
		De.DisplacementKm = -0.6f;	// Seite 0 weicht zurueck
		De.EndPosition = At(51.009, 10.001);
		De.bWithdrew = true;
		FMilBattleFormationResult Ru;
		Ru.FormationId = TEXT("formation:ru-msk-1");
		Ru.PersonnelLosses = { { TEXT("personnel:infantry"), 11, 20, 0, 0 } };
		Ru.MoraleDelta = -0.1f;
		Ru.ExperienceDelta = 0.05f;
		Ru.DisplacementKm = 0.6f;	// Seite 1 rueckt nach
		Ru.EndPosition = At(51.0, 10.0);
		Out.Formations = { De, Ru };
		FMilBattleObjective Objective = R.Objectives[0];
		Objective.HeldBySide = 1;
		Out.Objectives = { Objective };
		Out.TerritorialShiftKm = -0.6f;	// Seite 1 hat Raum gewonnen
		FMilBattleInfrastructureEffect Bridge;
		Bridge.ObjectId = TEXT("infrastructure:bridge-werra-1");
		Bridge.DamageFraction = 0.2f;
		Bridge.Explanation = TEXT("Artilleriefeuer auf den Uebergang");
		Out.Infrastructure = { Bridge };
		Out.Summary = TEXT("Die Mot.-Schuetzenkompanie nimmt Hoehe 212; die PzGrenKp weicht 600 m zurueck.");
		MilSim::BattleContract::Seal(Out);
		return Out;
	}

	FString Folder() { return FPaths::ProjectDir() / TEXT("Data/Battle/Examples"); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBattleContractWriteExamples, "MilSimPerf.Contract.WriteExamples",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilBattleContractWriteExamples::RunTest(const FString& Parameters)
{
	const FMilBattleRequest Request = MilBattleContractExamples::Request();
	FString Json;
	TestTrue(TEXT("Anfrage geschrieben"), MilSim::BattleContract::ToJson(Request, Json)
		&& FFileHelper::SaveStringToFile(Json, *(MilBattleContractExamples::Folder() / TEXT("request_v1.json"))));
	TestTrue(TEXT("Ergebnis geschrieben"), MilSim::BattleContract::ToJson(MilBattleContractExamples::Result(Request), Json)
		&& FFileHelper::SaveStringToFile(Json, *(MilBattleContractExamples::Folder() / TEXT("result_v1.json"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBattleContractTest, "MilSim.Core.BattleContract",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilBattleContractTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::BattleContract;
	const FMilBattleRequest Request = MilBattleContractExamples::Request();
	TArray<FString> Problems;
	TestTrue(TEXT("Beispielanfrage gueltig"), Validate(Request, Problems));
	for (const FString& P : Problems) { AddError(P); }

	// JSON-Rundlauf: gleicher Inhalt, gleiche Pruefsumme
	FString Json;
	TestTrue(TEXT("geschrieben"), ToJson(Request, Json));
	FMilBattleRequest Back;
	FString Error;
	TestTrue(*FString::Printf(TEXT("gelesen (%s)"), *Error), FromJson(Json, Back, &Error));
	TestEqual(TEXT("Pruefsumme nach dem Rundlauf"), ComputeHash(Back), Request.ContentHash);
	TestEqual(TEXT("Verbaende"), Back.Formations.Num(), 3);
	TestEqual(TEXT("Herkunfts-ID"), Back.Formations[0].FormationId, FName(TEXT("formation:de-pzgrenkp-1")));
	TestTrue(TEXT("Aufzaehlung als Name"), Json.Contains(TEXT("\"Player\"")) && Json.Contains(TEXT("\"Attack\"")));

	// Manipulation, neuere Version, fehlende Angaben
	FMilBattleRequest Tampered = Request;
	Tampered.Formations[0].Personnel[0].Deployable += 100;
	Problems.Reset();
	TestFalse(TEXT("veraenderter Inhalt faellt auf"), Validate(Tampered, Problems));
	FString Newer = Json.Replace(TEXT("\"schema\": 1"), TEXT("\"schema\": 2"));
	TestTrue(TEXT("Schemafeld im JSON"), Newer != Json);
	TestFalse(TEXT("neuere Schemaversion wird abgelehnt"), FromJson(Newer, Back, &Error));
	AddInfo(FString::Printf(TEXT("Ablehnung: %s"), *Error));
	FMilBattleRequest Broken = Request;
	Broken.ContentHash.Reset();
	Broken.Formations[2].TacticalTemplateId = NAME_None;
	Broken.Sides.SetNum(1);
	Problems.Reset();
	TestFalse(TEXT("unvollstaendige Anfrage"), Validate(Broken, Problems));
	AddInfo(FString::Printf(TEXT("Befunde: %s"), *FString::Join(Problems, TEXT("; "))));
	TestTrue(TEXT("alle Befunde, nicht nur der erste"), Problems.Num() >= 2);

	// Oberste Verbaende: die Untergliederung mit Eltern im Paket wird nicht eigens aufgestellt
	TArray<int32> Top;
	TopLevelFormations(Request, Top);
	TestEqual(TEXT("zwei oberste Verbaende"), Top.Num(), 2);

	// Georeferenz: Hin- und Rueckweg unter 1 m bei 20 km Abstand; Norden = +X, Osten = +Y
	const FMilBattleGeoPoint Center = Request.Map.Center;
	const FMilBattleGeoPoint Far = MilBattleContractExamples::At(51.12, 10.2);
	const FVector2D Local = GeoToLocal(Center, Far);
	const FMilBattleGeoPoint Again = LocalToGeo(Center, Local);
	const double ErrorM = FVector2D::Distance(GeoToLocal(Center, Again), Local) / 100.0;
	AddInfo(FString::Printf(TEXT("Georeferenz: %.0f m Nord, %.0f m Ost, Rundlauf %.4f m"), Local.X / 100.0, Local.Y / 100.0, ErrorM));
	TestTrue(TEXT("Norden = +X, Osten = +Y"), Local.X > 0.0 && Local.Y > 0.0);
	TestTrue(TEXT("Rundlauf unter 1 m"), ErrorM < 1.0);

	// Ergebnis: gehoert zur Anfrage, fremde Verbaende fallen auf
	FMilBattleResult Result = MilBattleContractExamples::Result(Request);
	Problems.Reset();
	TestTrue(TEXT("Beispielergebnis gueltig"), Validate(Result, &Request, Problems));
	Result.Formations[0].FormationId = TEXT("formation:unbekannt");
	Result.ContentHash.Reset();
	Problems.Reset();
	TestFalse(TEXT("Verband, der nicht in der Anfrage war"), Validate(Result, &Request, Problems));

	// Gemeinsame Beispieldateien (Referenz fuer Weltkarte und Gefecht)
	for (const TCHAR* Name : { TEXT("request_v1.json"), TEXT("result_v1.json") })
	{
		FString File;
		if (!TestTrue(*FString::Printf(TEXT("Beispiel %s vorhanden"), Name), FFileHelper::LoadFileToString(File, *(MilBattleContractExamples::Folder() / Name))))
		{
			continue;
		}
		Problems.Reset();
		if (FString(Name).StartsWith(TEXT("request")))
		{
			FMilBattleRequest FromFile;
			TestTrue(TEXT("Beispielanfrage lesbar und gueltig"), FromJson(File, FromFile, &Error) && Validate(FromFile, Problems));
		}
		else
		{
			FMilBattleResult FromFile;
			TestTrue(TEXT("Beispielergebnis lesbar und gueltig"), FromJson(File, FromFile, &Error) && Validate(FromFile, &Request, Problems));
		}
		for (const FString& P : Problems) { AddError(FString::Printf(TEXT("%s: %s"), Name, *P)); }
	}
	return true;
}

#endif
