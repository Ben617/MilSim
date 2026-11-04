#include "Misc/AutomationTest.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilSelectionStats.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UP (Einheitenpanel), UP-M1: die Werte hinter dem Panel. Geprueft wird ohne Oberflaeche, dass die
// Zahlen stimmen - Verluste, Mittel nur ueber die Handlungsfaehigen, leere Auswahl liefert nichts.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSelectionStatsTest, "MilSim.Game.Integration.SelectionStats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSelectionStatsTest::RunTest(const FString& Parameters)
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
		AMilPlayerController* PC = W ? Cast<AMilPlayerController>(W->GetFirstPlayerController()) : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!PC || !Units || !Orgs || !Simulation || !PC->GetSelectionComponent())
		{
			return false;
		}

		// Leere Auswahl liefert nichts
		PC->GetSelectionComponent()->ClearSelection();
		FMilSelectionStats Empty;
		PC->ComputeSelectionStats(Empty);
		TestFalse(TEXT("ohne Auswahl keine Werte"), Empty.bValid);

		// Eine Gruppe aufstellen und vollstaendig waehlen
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue,
			FTransform(FRotator::ZeroRotator, FVector(-5000.f, -5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> SquadUnits;
		Orgs->GetModel().CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("Gruppe hat Soldaten"), SquadUnits.Num() >= 6))
		{
			return true;
		}
		PC->GetSelectionComponent()->SetSelection(SquadUnits, EMilSelectionMode::Replace);

		FMilSelectionStats Stats;
		PC->ComputeSelectionStats(Stats);
		AddInfo(FString::Printf(TEXT("Auswahl \"%s\": %d/%d einsatzfaehig, Moral %.2f, Munition %.0f %%, %d Handgranaten"),
			*Stats.Name, Stats.Active, Stats.Target, Stats.Morale, Stats.AmmoFraction * 100.f, Stats.Grenades));
		TestTrue(TEXT("Werte vorhanden"), Stats.bValid);
		TestEqual(TEXT("alle einsatzfaehig"), Stats.Active, SquadUnits.Num());
		TestEqual(TEXT("Soll gleich Ist"), Stats.Target, SquadUnits.Num());
		TestEqual(TEXT("keine Verluste"), Stats.Losses(), 0);
		TestTrue(TEXT("volle Moral"), Stats.Morale > 0.9f);
		TestTrue(TEXT("Munition vorhanden"), Stats.AmmoFraction > 0.9f);
		TestTrue(TEXT("der Verbandsname steht im Kopf"), !Stats.Name.IsEmpty() && !Stats.Name.Contains(TEXT("Soldaten")));
		TestTrue(TEXT("Fraktion erkannt"), Stats.Faction == Blue);

		// UP-M4: die beiden Werte, auf die das Panel gewartet hat - Erschoepfung (UT-M4) und taktisches
		// Profil (UT-M1). Sie stehen jetzt in der Simulation, also muessen sie auch im Panel ankommen.
		AddInfo(FString::Printf(TEXT("Erschoepfung: %s, Profil: %s%s"),
			Stats.bHasFatigue ? *FString::Printf(TEXT("%.2f"), Stats.Fatigue) : TEXT("fehlt"),
			*Stats.ProfileName, Stats.bMixedProfile ? TEXT(" (gemischt)") : TEXT("")));
		TestTrue(TEXT("Erschoepfung liegt vor"), Stats.bHasFatigue);
		TestTrue(TEXT("ausgeruht zu Beginn"), Stats.Fatigue < 0.2f);
		TestFalse(TEXT("ein Verband hat kein gemischtes Profil"), Stats.bMixedProfile);
		TestTrue(TEXT("das taktische Profil steht im Panel"), !Stats.ProfileName.IsEmpty());

		// Zwei Soldaten ausser Gefecht: Verluste zaehlen, die Mittel bleiben bei den Handlungsfaehigen
		Units->ApplyDamage(SquadUnits[0], 1000.f);
		Units->ApplyDamage(SquadUnits[1], 1000.f);
		// Einem Dritten die Moral nehmen
		if (FMilUnitMorale* Morale = Units->GetStoreMutable().FindMoraleMutable(SquadUnits[2]))
		{
			Morale->Morale = 0.1f;
		}
		Simulation->RunStepsImmediately(5);

		FMilSelectionStats After;
		PC->ComputeSelectionStats(After);
		AddInfo(FString::Printf(TEXT("Nach den Ausfaellen: %d/%d einsatzfaehig, %d Verluste, Moral %.2f, %d gebrochen"),
			After.Active, After.Target, After.Losses(), After.Morale, After.Broken));
		TestEqual(TEXT("Soll bleibt gleich"), After.Target, Stats.Target);
		TestTrue(TEXT("weniger einsatzfaehig"), After.Active < Stats.Active);
		TestTrue(TEXT("Verluste gezaehlt"), After.Losses() > 0);
		TestTrue(TEXT("ein Soldat gilt als gebrochen"), After.Broken >= 1);
		// Der Mittelwert muss genau ueber die Handlungsfaehigen gehen - hier nachgerechnet. (Dass er niedriger
		// ausfaellt als vorher, liegt nicht an den Ausgefallenen selbst: Der Ausfall eines Kameraden kostet die
		// Ueberlebenden Moral, FMilMoraleParams::CasualtyMoraleLoss.)
		const FMilUnitStore& Store = Units->GetStore();
		float Expected = 0.f;
		int32 Able = 0;
		for (const FMilUnitId Unit : SquadUnits)
		{
			if (Store.CanAct(Unit))
			{
				Expected += Store.FindMorale(Unit)->Morale;
				++Able;
			}
		}
		Expected = Able > 0 ? Expected / Able : 0.f;
		AddInfo(FString::Printf(TEXT("Moral nachgerechnet ueber %d Handlungsfaehige: %.3f (Panel: %.3f)"), Able, Expected, After.Morale));
		TestEqual(TEXT("Anzahl Handlungsfaehiger stimmt"), After.Active, Able);
		TestTrue(TEXT("Moral ist das Mittel ueber die Handlungsfaehigen"), FMath::IsNearlyEqual(After.Morale, Expected, 0.01f));

		// Mehrfachauswahl: zweiter Verband, Zeile je Verband, schlechtester zuerst
		const FMilOrgId Second = Orgs->SpawnFromTemplate(*Template, Blue,
			FTransform(FRotator::ZeroRotator, FVector(-5000.f, 3000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> Both = SquadUnits;
		TArray<FMilUnitId> SecondUnits;
		Orgs->GetModel().CollectUnitsRecursive(Second, SecondUnits);
		Both.Append(SecondUnits);
		PC->GetSelectionComponent()->SetSelection(Both, EMilSelectionMode::Replace);

		FMilSelectionStats Many;
		PC->ComputeSelectionStats(Many);
		AddInfo(FString::Printf(TEXT("Mehrfachauswahl: \"%s\", %d Zeilen, erste \"%s\" (%s %.2f)"),
			*Many.Name, Many.Orgs.Num(), Many.Orgs.IsEmpty() ? TEXT("-") : *Many.Orgs[0].Name,
			Many.Orgs.IsEmpty() ? TEXT("-") : *Many.Orgs[0].WorstLabel, Many.Orgs.IsEmpty() ? 0.f : Many.Orgs[0].WorstValue));
		TestEqual(TEXT("zwei Verbaende in der Liste"), Many.Orgs.Num(), 2);
		TestTrue(TEXT("Kopf nennt die Zahl der Verbaende"), Many.Name.Contains(TEXT("2 Verbaende")));
		TestEqual(TEXT("Soll ist die Summe beider"), Many.Target, Stats.Target + SecondUnits.Num());
		if (Many.Orgs.Num() == 2)
		{
			TestTrue(TEXT("der schlechtere Verband steht oben"), Many.Orgs[0].WorstValue <= Many.Orgs[1].WorstValue);
			TestTrue(TEXT("die Zeile nennt, woran es liegt"), !Many.Orgs[0].WorstLabel.IsEmpty());
		}

		// Zwischenspeicher: gleiche Auswahl liefert denselben Stand, ohne neu zu rechnen
		const FMilSelectionStats& Cached = PC->GetSelectionStats();
		TestEqual(TEXT("Zwischenspeicher passt zur Auswahl"), Cached.Target, Many.Target);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
