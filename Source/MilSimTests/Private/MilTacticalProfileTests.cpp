#include "Misc/AutomationTest.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgAI.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTacticalProfile.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilProfileTest
{
	const UMilTacticalProfile* Load(const TCHAR* Name)
	{
		return LoadObject<UMilTacticalProfile>(nullptr, *FString::Printf(
			TEXT("/Game/MilSim/Data/Tactics/Profiles/%s.%s"), Name, Name));
	}
}

// Kapitel UT, UT-M1: die reinen Funktionen hinter dem Profil. Ohne Welt pruefbar - die Werte stehen an einer
// Stelle und muessen in der erwarteten Richtung auseinanderliegen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticalProfileValuesTest, "MilSim.Core.TacticalProfileValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilTacticalProfileValuesTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Tactical;
	// Aggressivitaet: vorsichtig langsamer als ausgewogen, aggressiv zuegiger
	TestTrue(TEXT("vorsichtig ist langsamer"), SpeedFactor(EMilAggression::Cautious) < SpeedFactor(EMilAggression::Balanced));
	TestTrue(TEXT("aggressiv ist zuegiger"), SpeedFactor(EMilAggression::Aggressive) > SpeedFactor(EMilAggression::Balanced));
	TestTrue(TEXT("keiner bleibt stehen"), SpeedFactor(EMilAggression::Cautious) > 0.5f);

	// Deckungsprioritaet: hoeher = frueher in Deckung (niedrigere Schwelle)
	TestTrue(TEXT("hohe Prioritaet sucht frueher Deckung"),
		CoverSuppressionThreshold(EMilCoverPriority::High) < CoverSuppressionThreshold(EMilCoverPriority::Normal));
	TestTrue(TEXT("geringe Prioritaet sucht spaeter"),
		CoverSuppressionThreshold(EMilCoverPriority::Low) > CoverSuppressionThreshold(EMilCoverPriority::Normal));
	TestTrue(TEXT("nur sehr hohe Prioritaet sucht ohne Feindkontakt"),
		SeeksCoverWithoutContact(EMilCoverPriority::VeryHigh) && !SeeksCoverWithoutContact(EMilCoverPriority::High));

	// Verlusttoleranz: gering bricht frueher ab
	TestTrue(TEXT("geringe Toleranz bricht frueher ab"),
		AbortLossFraction(EMilLossTolerance::Low) < AbortLossFraction(EMilLossTolerance::Normal));
	TestTrue(TEXT("hohe Toleranz haelt laenger durch"),
		AbortLossFraction(EMilLossTolerance::High) > AbortLossFraction(EMilLossTolerance::Normal));

	// Feuerdisziplin
	TestTrue(TEXT("Feuer halten ergibt HoldFire"), ROEFor(EMilFireDiscipline::HoldFire) == MilSimTags::ROE_HoldFire);
	TestTrue(TEXT("Feuer frei ergibt FireAtWill"), ROEFor(EMilFireDiscipline::FireAtWill) == MilSimTags::ROE_FireAtWill);

	// UT-M2: Wirkung auf die Entscheidungen der Verbands-KI. Geprueft wird die Richtung, nicht der Zahlenwert.
	UMilTacticalProfile* Cautious = NewObject<UMilTacticalProfile>();
	Cautious->Aggression = EMilAggression::Cautious;
	Cautious->LossTolerance = EMilLossTolerance::Low;
	Cautious->AmmoDiscipline = EMilAmmoDiscipline::Sparing;
	Cautious->ContactBehavior = EMilContactBehavior::Avoid;
	Cautious->Autonomy = EMilAutonomy::Strict;

	UMilTacticalProfile* Bold = NewObject<UMilTacticalProfile>();
	Bold->Aggression = EMilAggression::Aggressive;
	Bold->LossTolerance = EMilLossTolerance::High;
	Bold->AmmoDiscipline = EMilAmmoDiscipline::Heavy;
	Bold->ContactBehavior = EMilContactBehavior::Attack;
	Bold->Autonomy = EMilAutonomy::Independent;

	FMilOrgAIParams Base, Slow = FMilOrgAIParams(), Fast = FMilOrgAIParams();
	ApplyToOrgAI(*Cautious, Slow);
	ApplyToOrgAI(*Bold, Fast);

	TestTrue(TEXT("der vorsichtige Verband verlangt mehr Ueberlegenheit"), Slow.AttackStrengthRatio > Fast.AttackStrengthRatio);
	TestTrue(TEXT("er weicht frueher aus"), Slow.WithdrawLossFraction < Fast.WithdrawLossFraction);
	TestTrue(TEXT("er geht sparsamer mit Munition um"), Slow.WithdrawAmmoFraction > Fast.WithdrawAmmoFraction);
	TestTrue(TEXT("er greift nicht von sich aus an"), !Slow.bCanAttack && Fast.bCanAttack);
	// Das Profil darf nur einschraenken: Verbietet das Szenario den Angriff, hilft auch ein angriffslustiges
	// Profil nicht darueber hinweg.
	{
		FMilOrgAIParams NoAttack;
		NoAttack.bCanAttack = false;
		ApplyToOrgAI(*Bold, NoAttack);
		TestFalse(TEXT("das Profil setzt sich nicht ueber das Szenario hinweg"), NoAttack.bCanAttack);
	}
	TestTrue(TEXT("er entscheidet traeger"), Slow.DecisionInterval > Fast.DecisionInterval);
	TestTrue(TEXT("er fordert keine Feuerunterstuetzung an"), !Slow.bRequestFireSupport && Fast.bRequestFireSupport);
	TestTrue(TEXT("er loest sich frueher aus dem Gefecht"), Slow.DisengageSeconds < Fast.DisengageSeconds);

	// Das Standardprofil laesst die Grundwerte, wo es nichts zu sagen hat
	UMilTacticalProfile* Standard = NewObject<UMilTacticalProfile>();
	FMilOrgAIParams Normal;
	ApplyToOrgAI(*Standard, Normal);
	TestEqual(TEXT("Standard laesst das Angriffsverhaeltnis unberuehrt"), Normal.AttackStrengthRatio, Base.AttackStrengthRatio);
	TestEqual(TEXT("Standard laesst den Entscheidungstakt unberuehrt"), Normal.DecisionInterval, Base.DecisionInterval);
	return true;
}

// UT-M1: das Profil am Verband - Vererbung nach unten, Ueberschreiben je Unterverband, und die vier Parameter
// wirken tatsaechlich. Dieselbe Lage zweimal: der vorsichtige Verband kommt spaeter an als der draufgaengerische.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticalProfileTest, "MilSim.Game.Integration.TacticalProfile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTacticalProfileTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		using namespace MilProfileTest;
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilOrderSubsystem* Orders = W ? W->GetSubsystem<UMilOrderSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Orgs || !Units || !Commands || !Orders || !Simulation)
		{
			return false;
		}
		const UMilTacticalProfile* Cautious = Load(TEXT("DA_Profile_Cautious"));
		const UMilTacticalProfile* Bold = Load(TEXT("DA_Profile_Bold"));
		const UMilTacticalProfile* Standard = Load(TEXT("DA_Profile_Standard"));
		if (!TestTrue(TEXT("Profilvorlagen geladen"), Cautious && Bold && Standard))
		{
			return true;
		}
		// Das Standardprofil darf das bisherige Verhalten nicht veraendern - sonst stellt ein Verband ohne
		// eigene Wahl sich unbemerkt um (das ist beim Bauen von UT-M2 genau passiert: "binden" als Grundwert
		// hat der KI das Angreifen abgewoehnt).
		{
			FMilOrgAIParams Base, FromStandard;
			MilSim::Tactical::ApplyToOrgAI(*Standard, FromStandard);
			TestEqual(TEXT("Standard laesst die KI angreifen wie bisher"), FromStandard.bCanAttack, Base.bCanAttack);
			TestEqual(TEXT("Standard laesst das Angriffsverhaeltnis"), FromStandard.AttackStrengthRatio, Base.AttackStrengthRatio);
			TestEqual(TEXT("Standard laesst den Entscheidungstakt"), FromStandard.DecisionInterval, Base.DecisionInterval);
			TestEqual(TEXT("Standard laesst die Ausweichschwelle"), FromStandard.WithdrawLossFraction, Base.WithdrawLossFraction);
		}
		AddInfo(FString::Printf(TEXT("Vorsichtig: Tempo %.2f, Deckung ab %.2f, Abbruch bei %.0f %% Verlusten"),
			MilSim::Tactical::SpeedFactor(Cautious->Aggression),
			MilSim::Tactical::CoverSuppressionThreshold(Cautious->CoverPriority),
			MilSim::Tactical::AbortLossFraction(Cautious->LossTolerance) * 100.f));
		AddInfo(FString::Printf(TEXT("Draufgaenger: Tempo %.2f, Deckung ab %.2f, Abbruch bei %.0f %% Verlusten"),
			MilSim::Tactical::SpeedFactor(Bold->Aggression),
			MilSim::Tactical::CoverSuppressionThreshold(Bold->CoverPriority),
			MilSim::Tactical::AbortLossFraction(Bold->LossTolerance) * 100.f));

		// Zwei gleiche Zuege, gleicher Start, gleiches Ziel - nur das Profil unterscheidet sie
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Platoon.DA_Org_Platoon"));
		if (!TestNotNull(TEXT("Zug-Gliederung geladen"), Template))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		// Bezug sind die Einheiten, die schon auf der Karte stehen - sonst landen die Zuege leicht ausserhalb
		// des begehbaren Bereichs und marschieren nirgendwohin.
		FVector Center = FVector::ZeroVector;
		{
			TArray<FMilUnitId> Existing;
			for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
			{
				Existing.Add(Identity.Id);
			}
			Units->GetStore().ComputeCentroid(Existing, Center);
		}
		const FVector StartA = Center + FVector(0.f, -6000.f, 0.f);
		const FVector StartB = Center + FVector(0.f, 6000.f, 0.f);
		const FMilOrgId Slow = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, StartA), 250.f);
		const FMilOrgId Fast = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, StartB), 250.f);
		if (!TestTrue(TEXT("beide Zuege aufgestellt"), Slow.IsValid() && Fast.IsValid()))
		{
			return true;
		}

		// Standardprofil, solange nichts gesetzt ist
		TestTrue(TEXT("ohne eigenes Profil gilt das Standardprofil"), Orgs->GetEffectiveProfile(Slow) == Standard);

		Orgs->SetProfile(Slow, Cautious);
		Orgs->SetProfile(Fast, Bold);
		TestTrue(TEXT("Profil gesetzt"), Orgs->GetEffectiveProfile(Slow) == Cautious);

		// Vererbung: ein Unterverband ohne eigenes Profil bekommt das des Vorgesetzten
		const FMilOrgNode* SlowNode = Orgs->GetModel().FindOrg(Slow);
		if (TestTrue(TEXT("der Zug hat Unterverbaende"), SlowNode && !SlowNode->Children.IsEmpty()))
		{
			const FMilOrgId Child = SlowNode->Children[0];
			TestTrue(TEXT("der Unterverband erbt das Profil"), Orgs->GetEffectiveProfile(Child) == Cautious);
			// und kann es ueberschreiben
			Orgs->SetProfile(Child, Bold);
			TestTrue(TEXT("der Unterverband kann es ueberschreiben"), Orgs->GetEffectiveProfile(Child) == Bold);
			Orgs->SetProfile(Child, nullptr);
			TestTrue(TEXT("und wieder erben"), Orgs->GetEffectiveProfile(Child) == Cautious);
		}

		// Auch ueber die Einheit erreichbar
		TArray<FMilUnitId> SlowUnits, FastUnits;
		Orgs->GetModel().CollectUnitsRecursive(Slow, SlowUnits);
		Orgs->GetModel().CollectUnitsRecursive(Fast, FastUnits);
		if (!TestTrue(TEXT("beide Zuege haben Soldaten"), SlowUnits.Num() > 10 && FastUnits.Num() > 10))
		{
			return true;
		}
		TestTrue(TEXT("das Profil ist ueber die Einheit erreichbar"), Orgs->GetProfileOfUnit(SlowUnits[0]) == Cautious);

		// Verlusttoleranz: der Auftrag uebernimmt sie, wenn der Befehl keine Verlustgrenze mitbringt
		auto Order = [&](const TArray<FMilUnitId>& InUnits, const FVector& Target)
		{
			FMilCommandRequest Request;
			Request.CommandType = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Command.Move"));
			Request.IssuerFaction = Blue;
			Request.Units = InUnits;
			Request.TargetLocation = Target;
			return Commands->SubmitRequest(Request);
		};
		const FVector TargetA = StartA + FVector(8000.f, 0.f, 0.f);
		const FVector TargetB = StartB + FVector(8000.f, 0.f, 0.f);
		const FMilCommandResult SlowOrder = Order(SlowUnits, TargetA);
		const FMilCommandResult FastOrder = Order(FastUnits, TargetB);
		Simulation->RunStepsImmediately(10);

		const FMilOrder* SlowActive = Orders->FindOrder(SlowOrder.CommandId);
		const FMilOrder* FastActive = Orders->FindOrder(FastOrder.CommandId);
		if (TestTrue(TEXT("beide Auftraege laufen"), SlowActive && FastActive))
		{
			AddInfo(FString::Printf(TEXT("Abbruchgrenze: vorsichtig %.2f, draufgaengerisch %.2f"),
				SlowActive->Options.Abort.MaxLossFraction, FastActive->Options.Abort.MaxLossFraction));
			TestTrue(TEXT("der vorsichtige Verband bricht frueher ab"),
				SlowActive->Options.Abort.MaxLossFraction < FastActive->Options.Abort.MaxLossFraction);
		}

		// Aggressivitaet: nach gleicher Zeit ist der draufgaengerische Zug weiter gekommen
		const auto Progress = [&](const TArray<FMilUnitId>& InUnits, const FVector& From)
		{
			FVector Centroid;
			return Units->GetStore().ComputeCentroid(InUnits, Centroid) ? (Centroid - From).Size() : 0.f;
		};
		for (int32 i = 0; i < 200; ++i)	// 10 s, Schritt fuer Schritt wie in den anderen Marschtests
		{
			Simulation->RunStepsImmediately(1);
		}
		const float SlowDistance = Progress(SlowUnits, StartA);
		const float FastDistance = Progress(FastUnits, StartB);
		AddInfo(FString::Printf(TEXT("Nach 10 s zurueckgelegt: vorsichtig %.0f m, draufgaengerisch %.0f m"),
			SlowDistance / 100.f, FastDistance / 100.f));
		TestTrue(TEXT("beide sind losmarschiert"), SlowDistance > 500.f && FastDistance > 500.f);
		TestTrue(TEXT("der draufgaengerische Zug ist weiter gekommen"), FastDistance > SlowDistance * 1.05f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// UT-M3: Varianten des Angriffs. Dieselbe Lage, derselbe Befehl - nur die Variante unterscheidet sich.
// Geprueft wird, dass die Variante das Profil schlaegt (vorsichtiger Angriff bleibt vorsichtig, auch fuer
// einen draufgaengerischen Verband), dass "breit" und "Schwerpunkt" die Front veraendern und dass nach
// "angreifen und halten" ein Folgeauftrag entsteht.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAttackVariantTest, "MilSim.Game.Integration.AttackVariant",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAttackVariantTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Tactical;
	// Die reinen Funktionen zuerst
	bool bOverrides = false;
	TestTrue(TEXT("die vorsichtige Variante bestimmt das Tempo"),
		(VariantSpeedFactor(EMilAttackVariant::Cautious, bOverrides), bOverrides));
	VariantSpeedFactor(EMilAttackVariant::Direct, bOverrides);
	TestFalse(TEXT("die direkte Variante ueberlaesst das Tempo dem Profil"), bOverrides);
	TestTrue(TEXT("breit macht die Front breiter"), VariantFrontageFactor(EMilAttackVariant::Wide) > 1.f);
	TestTrue(TEXT("Schwerpunkt macht sie schmaler"), VariantFrontageFactor(EMilAttackVariant::Focused) < 1.f);
	TestTrue(TEXT("angreifen und halten endet im Verteidigen"),
		VariantFollowUpCommand(EMilAttackVariant::AndHold) == MilSimTags::Command_Defend);
	TestTrue(TEXT("bis Linie endet im Halten"),
		VariantFollowUpCommand(EMilAttackVariant::ToLine) == MilSimTags::Command_Hold);
	TestFalse(TEXT("die direkte Variante hat keinen Folgebefehl"),
		VariantFollowUpCommand(EMilAttackVariant::Direct).IsValid());

	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		using namespace MilProfileTest;
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilOrderSubsystem* Orders = W ? W->GetSubsystem<UMilOrderSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Orgs || !Units || !Commands || !Orders || !Simulation)
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Platoon.DA_Org_Platoon"));
		const UMilTacticalProfile* Bold = Load(TEXT("DA_Profile_Bold"));
		if (!TestTrue(TEXT("Gliederung und Profil geladen"), Template && Bold))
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

		// Zwei draufgaengerische Zuege - der eine greift ausdruecklich vorsichtig an
		const FVector StartA = Center + FVector(0.f, -6000.f, 0.f);
		const FVector StartB = Center + FVector(0.f, 6000.f, 0.f);
		const FMilOrgId OrgA = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, StartA), 250.f);
		const FMilOrgId OrgB = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, StartB), 250.f);
		Orgs->SetProfile(OrgA, Bold);
		Orgs->SetProfile(OrgB, Bold);
		TArray<FMilUnitId> UnitsA, UnitsB;
		Orgs->GetModel().CollectUnitsRecursive(OrgA, UnitsA);
		Orgs->GetModel().CollectUnitsRecursive(OrgB, UnitsB);
		if (!TestTrue(TEXT("beide Zuege stehen"), UnitsA.Num() > 10 && UnitsB.Num() > 10))
		{
			return true;
		}

		auto Attack = [&](const TArray<FMilUnitId>& InUnits, const FVector& Target, EMilAttackVariant Variant)
		{
			FMilCommandRequest Request;
			Request.CommandType = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Command.Move"));
			Request.IssuerFaction = Blue;
			Request.Units = InUnits;
			Request.TargetLocation = Target;
			Request.Options.AttackVariant = Variant;
			return Commands->SubmitRequest(Request);
		};
		Attack(UnitsA, StartA + FVector(8000.f, 0.f, 0.f), EMilAttackVariant::Cautious);
		Attack(UnitsB, StartB + FVector(8000.f, 0.f, 0.f), EMilAttackVariant::Direct);
		for (int32 i = 0; i < 200; ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		const auto Travelled = [&](const TArray<FMilUnitId>& InUnits, const FVector& From)
		{
			FVector Now;
			return Units->GetStore().ComputeCentroid(InUnits, Now) ? (Now - From).Size() : 0.f;
		};
		const float CautiousDistance = Travelled(UnitsA, StartA);
		const float DirectDistance = Travelled(UnitsB, StartB);
		AddInfo(FString::Printf(TEXT("Nach 10 s: vorsichtiger Angriff %.0f m, direkter Angriff %.0f m (beide Zuege draufgaengerisch)"),
			CautiousDistance / 100.f, DirectDistance / 100.f));
		TestTrue(TEXT("beide marschieren"), CautiousDistance > 500.f && DirectDistance > 500.f);
		TestTrue(TEXT("die Variante schlaegt das Profil: vorsichtig ist langsamer"),
			CautiousDistance < DirectDistance * 0.95f);

		// Die Variante steht im laufenden Auftrag - die Formation liest sie dort
		if (const FMilOrder* OrderA = Orders->FindLastOrderOfOrg(OrgA))
		{
			TestTrue(TEXT("die Variante steht im Auftrag"), OrderA->Options.AttackVariant == EMilAttackVariant::Cautious);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
