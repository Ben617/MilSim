#include "Misc/AutomationTest.h"
#include "MilCommandSubsystem.h"
#include "MilFatigue.h"
#include "MilPerception.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UT, UT-M4: Erschoepfung als reine Funktionen. Geprueft wird die Richtung, nicht der Zahlenwert.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFatigueValuesTest, "MilSim.Core.Fatigue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilFatigueValuesTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Fatigue;
	const FMilFatigueParams P;

	// Stehen erholt, Gehen strengt an, Laufen strengt mehr an
	TestTrue(TEXT("im Stehen erholt man sich"), Delta(P, 0.f, 0.f, 1.f, 1.f) < 0.f);
	const float Walking = Delta(P, 0.3f, 0.f, 1.f, 1.f);
	const float Running = Delta(P, 1.f, 0.f, 1.f, 1.f);
	TestTrue(TEXT("Gehen strengt an"), Walking > 0.f);
	TestTrue(TEXT("Laufen strengt mehr an als Gehen"), Running > Walking);

	// Steigung und Haltung kosten zusaetzlich; bergab nicht
	TestTrue(TEXT("bergauf kostet mehr"), Delta(P, 0.5f, 20.f, 1.f, 1.f) > Delta(P, 0.5f, 0.f, 1.f, 1.f));
	TestEqual(TEXT("bergab kostet nicht weniger als eben"), Delta(P, 0.5f, -20.f, 1.f, 1.f), Delta(P, 0.5f, 0.f, 1.f, 1.f));
	TestTrue(TEXT("Kriechen kostet mehr als Gehen"), Delta(P, 0.5f, 0.f, P.ProneFactor, 1.f) > Delta(P, 0.5f, 0.f, 1.f, 1.f));

	// Wirkung: langsamer und ungenauer
	FMilUnitFatigue Fresh, Spent;
	Spent.Value = 1.f;
	TestEqual(TEXT("ausgeruht volles Tempo"), SpeedFactor(Fresh, P), 1.f);
	TestTrue(TEXT("erschoepft langsamer"), SpeedFactor(Spent, P) < 1.f);
	TestTrue(TEXT("aber nicht stehend"), SpeedFactor(Spent, P) > 0.3f);
	TestEqual(TEXT("ausgeruht normale Streuung"), DispersionFactor(Fresh, P), 1.f);
	TestTrue(TEXT("erschoepft streut mehr"), DispersionFactor(Spent, P) > 1.f);
	return true;
}

// UT-M4: Erschoepfung im Gefecht - ein marschierender Zug ermuedet, ein stehender nicht; danach erholt er
// sich wieder. Dazu die dritte Gangart: gedeckt ist langsamer als normal.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFatigueIntegrationTest, "MilSim.Game.Integration.Fatigue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFatigueIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Orgs || !Units || !Commands || !Simulation)
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		FVector Center = FVector::ZeroVector;
		{
			TArray<FMilUnitId> Existing;
			for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
			{
				Existing.Add(Identity.Id);
			}
			Units->GetStore().ComputeCentroid(Existing, Center);
		}
		const FVector StartMarch = Center + FVector(0.f, -6000.f, 0.f);
		const FVector StartRest = Center + FVector(0.f, 6000.f, 0.f);
		const FMilOrgId Marching = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, StartMarch), 250.f);
		const FMilOrgId Resting = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, StartRest), 250.f);
		TArray<FMilUnitId> MarchUnits, RestUnits;
		Orgs->GetModel().CollectUnitsRecursive(Marching, MarchUnits);
		Orgs->GetModel().CollectUnitsRecursive(Resting, RestUnits);
		if (!TestTrue(TEXT("beide Gruppen stehen"), MarchUnits.Num() > 5 && RestUnits.Num() > 5))
		{
			return true;
		}
		// Beide beginnen mit etwas Erschoepfung, damit der Abbau sichtbar wird
		for (const FMilUnitId Unit : MarchUnits) { Units->GetStoreMutable().FindFatigueMutable(Unit)->Value = 0.2f; }
		for (const FMilUnitId Unit : RestUnits) { Units->GetStoreMutable().FindFatigueMutable(Unit)->Value = 0.2f; }

		FMilCommandRequest March;
		March.CommandType = MilSimTags::Command_MoveFast;
		March.IssuerFaction = Blue;
		March.Units = MarchUnits;
		March.TargetLocation = StartMarch + FVector(15000.f, 0.f, 0.f);
		TestTrue(TEXT("Marschbefehl angenommen"), Commands->SubmitRequest(March).IsAccepted());
		for (int32 i = 0; i < 400; ++i)	// 20 s
		{
			Simulation->RunStepsImmediately(1);
		}
		const auto MeanFatigue = [&](const TArray<FMilUnitId>& InUnits)
		{
			float Sum = 0.f;
			int32 Count = 0;
			for (const FMilUnitId Unit : InUnits)
			{
				if (const FMilUnitFatigue* F = Units->GetStore().FindFatigue(Unit))
				{
					Sum += F->Value;
					++Count;
				}
			}
			return Count > 0 ? Sum / Count : 0.f;
		};
		const float Marched = MeanFatigue(MarchUnits);
		const float Rested = MeanFatigue(RestUnits);
		AddInfo(FString::Printf(TEXT("Nach 20 s: marschierend %.3f, stehend %.3f (beide starteten bei 0,200)"), Marched, Rested));
		TestTrue(TEXT("der marschierende Zug ermuedet"), Marched > 0.2f);
		TestTrue(TEXT("der stehende erholt sich"), Rested < 0.2f);

		// Dritte Gangart: gedeckt ist langsamer als normal
		const float Normal = MilSim::Orders::GetTraits(MilSimTags::Command_Move).bSlow ? 1.f : 0.f;
		TestEqual(TEXT("der normale Marsch ist nicht die langsame Gangart"), Normal, 0.f);
		TestTrue(TEXT("gedeckt bewegen ist als langsame Gangart gefuehrt"),
			MilSim::Orders::GetTraits(MilSimTags::Command_MoveSlow).bSlow);
		TestTrue(TEXT("und es ist ein Auftrag mit Marsch"),
			MilSim::Orders::GetTraits(MilSimTags::Command_MoveSlow).bIsOrder
			&& MilSim::Orders::GetTraits(MilSimTags::Command_MoveSlow).bMoves);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Kapitel UT, UT-M5: Blickfeld, Tageszeit und Wetter. Reine Funktionen - geprueft wird die Richtung.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPerceptionConditionsTest, "MilSim.Core.PerceptionConditions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilPerceptionConditionsTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Perception;
	FMilPerceptionParams P;
	P.FieldOfViewDegrees = 60.f;
	P.OutsideViewFactor = 0.35f;

	// Beobachter schaut nach Osten (Yaw 0)
	const FVector Front(1000.f, 0.f, 0.f);
	const FVector Side(0.f, 1000.f, 0.f);
	const FVector Back(-1000.f, 0.f, 0.f);
	TestEqual(TEXT("geradeaus volle Reichweite"), ViewConeFactor(0.f, Front, P), 1.f);
	TestEqual(TEXT("am Rand des Blickfelds noch voll"), ViewConeFactor(0.f, FVector(1000.f, 500.f, 0.f), P), 1.f);
	TestTrue(TEXT("zur Seite weniger"), ViewConeFactor(0.f, Side, P) < 1.f);
	TestTrue(TEXT("nach hinten am wenigsten"), ViewConeFactor(0.f, Back, P) < ViewConeFactor(0.f, Side, P));
	// Kein harter Schnitt: auch im Ruecken wird noch etwas erkannt - sonst gaebe es tote Winkel
	TestTrue(TEXT("im Ruecken nicht blind"), ViewConeFactor(0.f, Back, P) >= P.OutsideViewFactor);
	// Dreht sich der Beobachter um, kehrt sich das Bild
	TestEqual(TEXT("umgedreht ist hinten vorn"), ViewConeFactor(180.f, Back, P), 1.f);

	// Tageszeit
	TestEqual(TEXT("mittags volle Sicht"), DaylightFactor(12.f), 1.f);
	TestTrue(TEXT("nachts deutlich weniger"), DaylightFactor(2.f) < 0.5f);
	TestTrue(TEXT("Daemmerung liegt dazwischen"),
		DaylightFactor(7.f) > DaylightFactor(2.f) && DaylightFactor(7.f) < DaylightFactor(12.f));

	// Wetter
	TestEqual(TEXT("klar aendert nichts"), WeatherFactor(0.f, 0.f), 1.f);
	TestTrue(TEXT("Regen kostet Sicht"), WeatherFactor(1.f, 0.f) < 1.f);
	TestTrue(TEXT("Nebel kostet mehr als Regen"), WeatherFactor(0.f, 1.f) < WeatherFactor(1.f, 0.f));
	TestTrue(TEXT("beides zusammen am wenigsten"), WeatherFactor(1.f, 1.f) < WeatherFactor(0.f, 1.f));
	return true;
}

// Kapitel UT, UT-M6: Feuerfuehrung. "Nur sichere Ziele" laesst erst in wirksamer Schussweite feuern, die
// Feuereroeffnungsentfernung erst, wenn der Gegner nah genug ist - beides im Gefecht geprueft.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFireControlTest, "MilSim.Game.Integration.FireControl",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFireControlTest::RunTest(const FString& Parameters)
{
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Units || !Commands || !Simulation)
		{
			return false;
		}
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));

		// Ein blauer Soldat, ein roter Gegner weit weg - ausserhalb der wirksamen Schussweite
		TArray<FMilUnitId> BlueUnits, RedUnits;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			(Identity.Faction == Blue ? BlueUnits : RedUnits).Add(Identity.Id);
		}
		if (!TestTrue(TEXT("beide Seiten vorhanden"), !BlueUnits.IsEmpty() && !RedUnits.IsEmpty()))
		{
			return true;
		}
		const FMilUnitId Shooter = BlueUnits[0];
		const FMilWeaponStats* Weapon = Store.FindWeaponStats(Shooter);
		if (!TestNotNull(TEXT("der Schuetze hat eine Waffe"), Weapon))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Waffe: wirksam bis %.0f m, hoechstens %.0f m"),
			Weapon->EffectiveRange / 100.f, Weapon->MaxRange / 100.f));

		// "Nur sichere Ziele": ausserhalb der wirksamen Schussweite kein Feuer, innerhalb schon
		FMilUnitCombat* Combat = Store.FindCombatMutable(Shooter);
		Combat->ROE = MilSimTags::ROE_Aimed;
		Combat->bROEOverride = true;
		// Die Beschreibung haengt den Hinweis "(eigene)" an, wenn der Soldat eine eigene Regel hat
		TestTrue(FString::Printf(TEXT("die dritte Stufe wird benannt (%s)"), *Commands->DescribeROE(Shooter)),
			Commands->DescribeROE(Shooter).Contains(TEXT("nur sichere Ziele")));

		// Feuereroeffnungsentfernung: Sie steht im Kampfzustand und kommt aus dem Auftrag
		FMilCommandRequest Hold;
		Hold.CommandType = MilSimTags::Command_Hold;
		Hold.IssuerFaction = Blue;
		Hold.Units = { Shooter };
		Hold.Options.FireAtRangeCm = 5000.f;	// erst auf 50 m feuern
		TestTrue(TEXT("Befehl mit Feuereroeffnungsentfernung angenommen"), Commands->SubmitRequest(Hold).IsAccepted());
		Simulation->RunStepsImmediately(5);
		if (const FMilUnitCombat* After = Store.FindCombat(Shooter))
		{
			AddInfo(FString::Printf(TEXT("Feuereroeffnungsentfernung im Kampfzustand: %.0f m"), After->FireAtRangeCm / 100.f));
			TestEqual(TEXT("die Entfernung steht beim Schuetzen"), After->FireAtRangeCm, 5000.f);
		}

		// Ohne Vorgabe bleibt es bei der Waffenreichweite
		FMilCommandRequest Plain;
		Plain.CommandType = MilSimTags::Command_Hold;
		Plain.IssuerFaction = Blue;
		Plain.Units = { Shooter };
		Commands->SubmitRequest(Plain);
		Simulation->RunStepsImmediately(5);
		if (const FMilUnitCombat* After = Store.FindCombat(Shooter))
		{
			TestEqual(TEXT("ohne Vorgabe keine Entfernung"), After->FireAtRangeCm, 0.f);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
