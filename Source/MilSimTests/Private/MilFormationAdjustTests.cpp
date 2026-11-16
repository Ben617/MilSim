#include "Misc/AutomationTest.h"
#include "MilFormationLayout.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilSimulationSubsystem.h"
#include "MilTacticalProfile.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UT, UT-M7: der Schwerpunkt als reine Geometrie. Die Form bleibt, die Reihe rueckt zur Seite.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationFocusTest, "MilSim.Core.FormationFocus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilFormationFocusTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	TArray<FExtent> Elements;
	for (int32 i = 0; i < 6; ++i)
	{
		FExtent E;
		E.Include(FVector2D::ZeroVector);
		Elements.Add(E);
	}
	FMilFormationParams Params;
	Params.Shape = EMilFormationShape::Line;
	Params.Spacing = 300.f;

	TArray<FVector2D> Center, Right;
	LayoutElements(Params, Elements, Center);
	Params.FocusOffset = 0.5f;
	LayoutElements(Params, Elements, Right);
	if (!TestEqual(TEXT("gleich viele Plaetze"), Right.Num(), Center.Num()) || Center.IsEmpty())
	{
		return false;
	}
	// Die Form bleibt: Die Abstaende zwischen den Plaetzen sind unveraendert
	bool bSameShape = true;
	float Shift = Right[0].Y - Center[0].Y;
	for (int32 i = 0; i < Center.Num(); ++i)
	{
		bSameShape &= FMath::IsNearlyEqual(Right[i].X, Center[i].X, 0.1f)
			&& FMath::IsNearlyEqual(Right[i].Y - Center[i].Y, Shift, 0.1f);
	}
	AddInfo(FString::Printf(TEXT("Schwerpunkt rechts verschiebt die Reihe um %.0f cm bei %d Plaetzen"), Shift, Center.Num()));
	TestTrue(TEXT("die Form bleibt, nur die Lage aendert sich"), bSameShape);
	TestTrue(TEXT("nach rechts verschoben"), Shift > 0.f);

	// Links verschiebt in die andere Richtung, mittig gar nicht
	TArray<FVector2D> Left;
	Params.FocusOffset = -0.5f;
	LayoutElements(Params, Elements, Left);
	TestTrue(TEXT("links verschiebt in die Gegenrichtung"), Left[0].Y - Center[0].Y < 0.f);
	TArray<FVector2D> Again;
	Params.FocusOffset = 0.f;
	LayoutElements(Params, Elements, Again);
	TestTrue(TEXT("mittig bleibt mittig"), FMath::IsNearlyEqual(Again[0].Y, Center[0].Y, 0.1f));

	// Formationstreue aus dem Profil
	TestTrue(TEXT("locker laesst mehr Spiel als normal"),
		MilSim::Tactical::FormationTolerance(EMilFormationDiscipline::Loose)
		> MilSim::Tactical::FormationTolerance(EMilFormationDiscipline::Normal));
	TestTrue(TEXT("strikt haelt den Platz genauer"),
		MilSim::Tactical::FormationTolerance(EMilFormationDiscipline::Strict)
		< MilSim::Tactical::FormationTolerance(EMilFormationDiscipline::Normal));
	return true;
}

// UT-M7 im Gefecht: Die Einstellungen des Spielers wirken auf die Formation, und die Vorschau zeigt, wo die
// Soldaten stehen werden.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationAdjustTest, "MilSim.Game.Integration.FormationAdjust",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFormationAdjustTest::RunTest(const FString& Parameters)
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
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilFormationSubsystem* Formations = W ? W->GetSubsystem<UMilFormationSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!PC || !Orgs || !Units || !Formations || !Simulation || !PC->GetSelectionComponent())
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Platoon.DA_Org_Platoon"));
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
		const FMilOrgId Platoon = Orgs->SpawnFromTemplate(*Template, Blue,
			FTransform(FRotator::ZeroRotator, Center + FVector(0.f, -8000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(5);
		TArray<FMilUnitId> PlatoonUnits;
		Orgs->GetModel().CollectUnitsRecursive(Platoon, PlatoonUnits);
		if (!TestTrue(TEXT("der Zug steht"), PlatoonUnits.Num() > 10))
		{
			return true;
		}
		PC->GetSelectionComponent()->SetSelection(PlatoonUnits, EMilSelectionMode::Replace);

		// Grundzustand: keine Abweichung
		TestTrue(TEXT("anfangs keine Einstellung"), PC->DescribeFormationAdjust().IsEmpty());
		const FMilFormationParams Before = Formations->GetParamsForOrg(Platoon);
		// Spieltest 2026-11-16: der Abstand wirkt auch in den Teileinheiten (erste Gruppe des Zuges)
		const FMilOrgNode* PlatoonNode = Orgs->GetModel().FindOrg(Platoon);
		const FMilOrgId Squad = PlatoonNode && !PlatoonNode->Children.IsEmpty() ? PlatoonNode->Children[0] : FMilOrgId();
		const FMilFormationParams SquadBefore = Formations->GetParamsForOrg(Squad);

		// Breiter und weiter auseinander
		PC->AdjustFormationWidth(1.5f);
		PC->AdjustFormationSpacing(2.f);
		PC->CycleFormationFocus();	// mittig -> links
		const FString Described = PC->DescribeFormationAdjust();
		AddInfo(FString::Printf(TEXT("Nach dem Einstellen: %s"), *Described));
		TestTrue(TEXT("die Einstellung wird beschrieben"), Described.Contains(TEXT("Breite"))
			&& Described.Contains(TEXT("Abstand")) && Described.Contains(TEXT("Schwerpunkt")));

		const FMilFormationParams After = Formations->GetParamsForOrg(Platoon);
		AddInfo(FString::Printf(TEXT("Abstand vorher %.0f cm, nachher %.0f cm; Schwerpunkt %.2f"),
			Before.Spacing, After.Spacing, After.FocusOffset));
		TestTrue(TEXT("der Abstand ist groesser"), After.Spacing > Before.Spacing * 1.5f);
		const FMilFormationParams SquadAfter = Formations->GetParamsForOrg(Squad);
		AddInfo(FString::Printf(TEXT("Gruppe: Abstand vorher %.0f cm, nachher %.0f cm"), SquadBefore.Spacing, SquadAfter.Spacing));
		TestTrue(TEXT("auch in der Gruppe ist der Abstand groesser"), Squad.IsValid() && SquadAfter.Spacing > SquadBefore.Spacing * 1.5f);
		TestTrue(TEXT("der Schwerpunkt liegt links"), After.FocusOffset < 0.f);

		// Die Einstellung haengt am Verband und ueberlebt einen Blick auf einen anderen
		const FMilFormationAdjust Stored = Orgs->GetModel().GetOrgFormationAdjust(Platoon);
		TestTrue(TEXT("am Verband gespeichert"), Stored.SpacingScale > 1.f && !Stored.IsDefault());

		// Und sie kommt auch bei den Soldaten an: Die Sollplaetze muessen weiter auseinanderliegen.
		// (Zuerst geprueft wurden nur die Parameter - die Zuordnung blieb aber zwischengespeichert, und im
		// Spiel aenderte sich nichts. Deshalb hier die tatsaechliche Aufstellung messen, Spieltest 2026-10-27.)
		const auto SpreadOf = [&]()
		{
			const FMilUnitStore& Store = Units->GetStore();
			float MinY = TNumericLimits<float>::Max(), MaxY = TNumericLimits<float>::Lowest();
			int32 Counted = 0;
			for (const FMilUnitId Unit : PlatoonUnits)
			{
				if (const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit); Slot && Slot->Anchor.IsValid())
				{
					MinY = FMath::Min(MinY, static_cast<float>(Slot->Offset.Y));
					MaxY = FMath::Max(MaxY, static_cast<float>(Slot->Offset.Y));
					++Counted;
				}
			}
			return Counted > 1 ? MaxY - MinY : 0.f;
		};
		Simulation->RunStepsImmediately(5);
		const float SpreadWide = SpreadOf();
		PC->ResetFormationAdjust();
		Simulation->RunStepsImmediately(5);
		const float SpreadNormal = SpreadOf();
		AddInfo(FString::Printf(TEXT("Breite der Sollplaetze: eingestellt %.0f cm, zurueckgesetzt %.0f cm"), SpreadWide, SpreadNormal));
		TestTrue(TEXT("die Plaetze liegen ueberhaupt auseinander"), SpreadNormal > 100.f);
		TestTrue(TEXT("mit groesserem Abstand liegen sie weiter auseinander"), SpreadWide > SpreadNormal * 1.2f);

		// Nach dem Zuruecksetzen noch einmal einstellen, damit die folgenden Pruefungen den Zustand sehen
		PC->AdjustFormationSpacing(2.f);
		PC->CycleFormationFocus();

		// Zuruecksetzen
		PC->ResetFormationAdjust();
		TestTrue(TEXT("zurueckgesetzt"), PC->DescribeFormationAdjust().IsEmpty());
		TestTrue(TEXT("und der Abstand ist wieder der alte"),
			FMath::IsNearlyEqual(Formations->GetParamsForOrg(Platoon).Spacing, Before.Spacing, 1.f));
		TestTrue(TEXT("und die Formation ist wieder so breit wie am Anfang"),
			FMath::IsNearlyEqual(SpreadOf(), SpreadNormal, FMath::Max(SpreadNormal * 0.1f, 50.f)));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
