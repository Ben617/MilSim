#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilFormationLayout.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Formationen im PIE (P4-M3), direkte Schritte:
// (1) Feindkontakt -> Abstaende gespreizt (~1,5x), nach Kontaktende + Haltezeit wieder normal;
// (2) Formationswechsel waehrend des Marsches (nebeneinander -> hintereinander, Formationskapitel) -> Auftrag erfuellt, alle auf ihrem Platz;
// (3) Ziel am Navmesh-Rand (Plaetze teils ausserhalb) -> Auftrag wird trotzdem erfuellt, alle auf dem Navmesh.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationP4IntegrationTest, "MilSim.Game.Integration.FormationsP4",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFormationP4IntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false); // Ziele bleiben gesetzt (keine Zielsuche), kein Feuergefecht
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!UnitSys || UnitSys->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		FMilUnitStore& Store = UnitSys->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		FMilOrgId Platoon;
		FMilUnitId RedUnit;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; }
		}
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			if (Identity.Faction == Red) { RedUnit = Identity.Id; }
		}
		TArray<FMilUnitId> Units;
		Model.CollectUnitsRecursive(Platoon, Units);
		if (!TestTrue(TEXT("Blauer Zug und roter Soldat"), Units.Num() > 0 && RedUnit.IsValid()))
		{
			return true;
		}
		auto MaxOffset = [&]()
		{
			double Max = 0.0;
			for (const FMilUnitId Unit : Units)
			{
				Max = FMath::Max(Max, Store.FindFormationSlot(Unit)->Offset.Size());
			}
			return Max;
		};
		auto Submit = [&](const FGameplayTag& Type, const FVector& Target, const FGameplayTag& Param)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			return Commands->SubmitRequest(Request).CommandId;
		};
		auto WaitOrder = [&](FMilCommandId Id, int32 MaxSteps) -> const FMilOrder*
		{
			// Erster Schritt fuehrt den eingereihten Befehl aus (vorher ist der Auftrag noch nicht aktiv)
			Simulation->RunStepsImmediately(1);
			for (int32 i = 1; i < MaxSteps && Orders->FindOrder(Id); ++i)
			{
				Simulation->RunStepsImmediately(1);
			}
			return Orders->GetHistory().FindByPredicate([Id](const FMilOrder& O) { return O.Id == Id; });
		};
		auto WorstSlotError = [&]()
		{
			double Worst = 0.0;
			for (const FMilUnitId Unit : Units)
			{
				const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
				const FMilUnitTransform* Anchor = Slot->Anchor.IsValid() ? Store.FindTransform(Slot->Anchor) : nullptr;
				if (Anchor)
				{
					Worst = FMath::Max(Worst, FVector::Dist2D(Store.FindTransform(Unit)->Location, Anchor->Location + MilSim::Formation::RotateOffset(Slot->Offset, Anchor->Yaw)));
				}
			}
			return Worst;
		};

		// (1) Spreizung im Gefecht
		Simulation->RunStepsImmediately(5);
		const double Normal = MaxOffset();
		Store.FindCombatMutable(Units.Last())->Target = RedUnit; // Feindkontakt
		Simulation->RunStepsImmediately(30); // Pruefung je Sekunde + gebuendelte Neuberechnung
		const double Spread = MaxOffset();
		TestTrue(FString::Printf(TEXT("Im Gefecht gespreizt (%.0f -> %.0f cm)"), Normal, Spread), Spread > Normal * 1.35 && Spread < Normal * 1.65);
		Store.FindCombatMutable(Units.Last())->Target = FMilUnitId();
		Simulation->RunStepsImmediately(100);
		TestTrue(TEXT("Waehrend der Haltezeit noch gespreizt"), MaxOffset() > Normal * 1.35);
		Simulation->RunStepsImmediately(150);
		TestTrue(FString::Printf(TEXT("Nach Haltezeit wieder normal (%.0f cm)"), MaxOffset()), FMath::IsNearlyEqual(MaxOffset(), Normal, 1.0));

		// (2) Formationswechsel waehrend des Marsches
		FVector Center;
		Store.ComputeCentroid(Units, Center);
		const FMilCommandId March = Submit(MilSimTags::Command_Move, Center + FVector(-5000.f, 2000.f, 0.f), FGameplayTag());
		Simulation->RunStepsImmediately(40);
		Submit(MilSimTags::Command_SetFormation, FVector::ZeroVector, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.ColumnOfUnits")));
		const FMilOrder* MarchOrder = WaitOrder(March, 2000);
		TestTrue(TEXT("Marsch mit Formationswechsel erfuellt"), MarchOrder && MarchOrder->Status == EMilOrderStatus::Succeeded);
		// Seit S4-4 dreht sich der Anker am Ziel noch in die befohlene Blickrichtung; die Folger ruecken dabei
		// in ihre mitgedrehten Plaetze nach. Darum wird gewartet, bis die Aufstellung steht (hoechstens 10 s).
		int32 Settle = 0;
		for (; Settle < 200 && WorstSlotError() >= 60.0; ++Settle)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Aufstellung steht nach %.1f s (Abweichung %.0f cm)"), Settle / 20.f, WorstSlotError()));
		if (WorstSlotError() >= 60.0)
		{
			for (const FMilUnitId Unit : Units)
			{
				const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
				const FMilUnitTransform* Anchor = Slot->Anchor.IsValid() ? Store.FindTransform(Slot->Anchor) : nullptr;
				const double Error = Anchor ? FVector::Dist2D(Store.FindTransform(Unit)->Location, Anchor->Location + MilSim::Formation::RotateOffset(Slot->Offset, Anchor->Yaw)) : 0.0;
				if (Error >= 60.0)
				{
					const FMilUnitPath* Path = Store.FindPath(Unit);
					AddInfo(FString::Printf(TEXT("Diagnose %s@%s Anker %s@%s Versatz %s Fehler %.0f state=%s wp=%d/%d route=%d detached=%d"), *Unit.ToString(),
						*Store.FindTransform(Unit)->Location.ToCompactString(), *Slot->Anchor.ToString(), *Anchor->Location.ToCompactString(), *Slot->Offset.ToString(), Error,
						*Store.FindOrderState(Unit)->State.ToString(), Path->NextWaypoint, Path->Waypoints.Num(), Path->bFormationRoute ? 1 : 0, Slot->bDetached ? 1 : 0));
				}
			}
		}
		TestTrue(FString::Printf(TEXT("Hintereinander eingenommen (max. Abweichung %.0f cm)"), WorstSlotError()), WorstSlotError() < 60.0);

		// (3) Ziel am Navmesh-Rand (Volumen +-100 m): vordere Plaetze ausserhalb
		Submit(MilSimTags::Command_SetFormation, FVector::ZeroVector, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.LineOfUnits")));
		const FMilCommandId Edge = Submit(MilSimTags::Command_Move, FVector(0.f, 9900.f, 0.f), FGameplayTag());
		const FMilOrder* EdgeOrder = WaitOrder(Edge, 3000);
		if (const FMilOrder* Running = Orders->FindOrder(Edge))
		{
			FString Report;
			for (int32 i = 0; i < Running->RemainingUnits.Num() && i < 6; ++i)
			{
				const FMilUnitId U = Running->RemainingUnits[i];
				const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(U);
				const FMilUnitPath* Path = Store.FindPath(U);
				Report += FString::Printf(TEXT(" %s@%s state=%s anchor=%s wp=%d/%d route=%d target=%s;"), *U.ToString(), *Store.FindTransform(U)->Location.ToCompactString(),
					*Store.FindOrderState(U)->State.ToString(), *Slot->Anchor.ToString(), Path->NextWaypoint, Path->Waypoints.Num(), Path->bFormationRoute ? 1 : 0,
					*Store.FindOrderState(U)->TargetLocation.ToCompactString());
			}
			AddInfo(FString::Printf(TEXT("Diagnose Rand: %d von %d verblieben:%s"), Running->RemainingUnits.Num(), Running->Units.Num(), *Report));
		}
		TestTrue(FString::Printf(TEXT("Marsch an den Rand erfuellt (%s)"), EdgeOrder ? LexToString(EdgeOrder->Status) : TEXT("laeuft noch")),
			EdgeOrder && EdgeOrder->Status == EMilOrderStatus::Succeeded);
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		int32 Off = 0;
		for (const FMilUnitId Unit : Units)
		{
			FNavLocation Projected;
			if (!Navigation->ProjectPointToNavigation(Store.FindTransform(Unit)->Location, Projected, FVector(50.f, 50.f, 300.f)))
			{
				++Off;
				const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
				AddInfo(FString::Printf(TEXT("Diagnose: %s ausserhalb bei %s (Anker %s, Ziel %s)"), *Unit.ToString(),
					*Store.FindTransform(Unit)->Location.ToCompactString(), *Slot->Anchor.ToString(), *Store.FindOrderState(Unit)->TargetLocation.ToCompactString()));
			}
		}
		TestEqual(TEXT("Alle Soldaten auf dem Navmesh"), Off, 0);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
