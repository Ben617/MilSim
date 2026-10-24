#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilFormationLayout.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FGameplayTag FormationTag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(FString(TEXT("MilSim.Formation.")) + Name)); }
}

// Formationskapitel im PIE (F-M1 bis F-M3): Katalog je Ebene (Ablehnung), Gruppe in Schuetzenreihe (aufgeloest), Zug-Kolonne 3 x n,
// Gruppe in 360 Grad (Ring, Blick nach aussen), in Bewegung Ersatzform Schuetzenreihe, nach Ankunft wieder 360 Grad.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationChapterIntegrationTest, "MilSim.Game.Integration.FormationsChapter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFormationChapterIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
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
		const UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = UnitSys->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag SquadEchelon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Squad"));

		FMilOrgId Platoon, Squad;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; }
		}
		for (const FMilOrgId Child : Model.FindOrg(Platoon) ? Model.FindOrg(Platoon)->Children : TArray<FMilOrgId>())
		{
			if (!Squad.IsValid() && Model.FindOrg(Child)->Echelon == SquadEchelon) { Squad = Child; }
		}
		TArray<FMilUnitId> PlatoonUnits, SquadUnits;
		Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
		Model.CollectUnitsRecursive(Squad, SquadUnits);
		if (!TestTrue(TEXT("Blauer Zug mit Gruppe"), PlatoonUnits.Num() > 9 && SquadUnits.Num() >= 4))
		{
			return true;
		}
		auto Submit = [&](const FGameplayTag& Type, const TArray<FMilUnitId>& Units, const FVector& Target, const FGameplayTag& Param)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			return Commands->SubmitRequest(Request);
		};
		auto AnchorOf = [&](FMilUnitId Unit) { return Store.FindFormationSlot(Unit)->Anchor; };

		// (1) Katalog: Keil ist fuer den Zug nicht erlaubt
		const FMilCommandResult Rejected = Submit(MilSimTags::Command_SetFormation, PlatoonUnits, FVector::ZeroVector, FormationTag(TEXT("Wedge")));
		TestTrue(TEXT("Keil fuer den Zug abgelehnt (FormationNotAllowed)"), !Rejected.IsAccepted() && Rejected.RejectReason == EMilCommandRejectReason::FormationNotAllowed);
		TestEqual(TEXT("Zug: 3 Formationen im Katalog"), Formations->GetAllowedFormations(Platoon, false).Num(), 3);
		TestEqual(TEXT("Gruppe: 7 Formationen im Katalog"), Formations->GetAllowedFormations(Squad, false).Num(), 7); // + Verbaende neben-/hintereinander (Truppen bleiben beisammen)

		// (2) Standard der Gruppe: Schuetzenreihe, Soldaten beider Trupps folgen direkt dem Gruppenfuehrer
		Simulation->RunStepsImmediately(5);
		TestTrue(TEXT("Gruppe: Standard Schuetzenreihe"), Formations->GetEffectiveFormationTag(Squad) == FormationTag(TEXT("File")));
		const FMilUnitId SquadAnchor = MilSim::Formation::FindAnchorUnit(Model, Squad, [&](FMilUnitId U) { return Store.CanAct(U); });
		int32 Direct = 0;
		for (const FMilUnitId Unit : SquadUnits)
		{
			Direct += Unit != SquadAnchor && AnchorOf(Unit) == SquadAnchor ? 1 : 0;
		}
		TestEqual(TEXT("Gruppe aufgeloest: alle folgen dem Gruppenfuehrer"), Direct, SquadUnits.Num() - 1);

		// (3) Zug-Kolonne 3 x n: alle Soldaten folgen direkt dem Zugfuehrer, drei Reihen
		TestTrue(TEXT("Kolonne 3 x n angenommen"), Submit(MilSimTags::Command_SetFormation, PlatoonUnits, FVector::ZeroVector, FormationTag(TEXT("FileBlock"))).IsAccepted());
		Simulation->RunStepsImmediately(3);
		const FMilUnitId PlatoonAnchor = MilSim::Formation::FindAnchorUnit(Model, Platoon, [&](FMilUnitId U) { return Store.CanAct(U); });
		TSet<int32> Columns;
		int32 Behind = 0, Following = 0;
		for (const FMilUnitId Unit : PlatoonUnits)
		{
			if (Unit == PlatoonAnchor)
			{
				continue;
			}
			const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
			Following += Slot->Anchor == PlatoonAnchor ? 1 : 0;
			Behind += Slot->Offset.X < 0.f ? 1 : 0;
			Columns.Add(FMath::RoundToInt(Slot->Offset.Y / 10.f));
		}
		TestEqual(TEXT("Kolonne 3 x n: alle folgen dem Zugfuehrer"), Following, PlatoonUnits.Num() - 1);
		TestEqual(TEXT("Kolonne 3 x n: alle hinter dem Zugfuehrer"), Behind, PlatoonUnits.Num() - 1);
		TestTrue(FString::Printf(TEXT("Kolonne 3 x n: hoechstens 3 Reihen nebeneinander (%d)"), Columns.Num()), Columns.Num() <= 3);

		// (4) Gruppe selbststaendig in 360 Grad: Ring um den Fuehrer, Blick nach aussen
		FVector Center;
		Store.ComputeCentroid(SquadUnits, Center);
		Submit(MilSimTags::Command_Move, SquadUnits, Center + FVector(0.f, -3000.f, 0.f), FGameplayTag());
		Simulation->RunStepsImmediately(400);
		TestTrue(TEXT("360 Grad fuer die Gruppe angenommen"), Submit(MilSimTags::Command_SetFormation, SquadUnits, FVector::ZeroVector, FormationTag(TEXT("Perimeter"))).IsAccepted());
		Simulation->RunStepsImmediately(300);
		const FMilUnitId RingAnchor = MilSim::Formation::FindAnchorUnit(Model, Squad, [&](FMilUnitId U) { return Store.CanAct(U); });
		const FMilUnitTransform* Leader = Store.FindTransform(RingAnchor);
		float MinR = TNumericLimits<float>::Max(), MaxR = 0.f, WorstFacing = 0.f;
		for (const FMilUnitId Unit : SquadUnits)
		{
			if (Unit == RingAnchor)
			{
				continue;
			}
			const FMilUnitTransform* T = Store.FindTransform(Unit);
			const FVector Delta = (T->Location - Leader->Location) * FVector(1.f, 1.f, 0.f);
			MinR = FMath::Min(MinR, static_cast<float>(Delta.Size()));
			MaxR = FMath::Max(MaxR, static_cast<float>(Delta.Size()));
			WorstFacing = FMath::Max(WorstFacing, FMath::Abs(FMath::FindDeltaAngleDegrees(T->Yaw, Delta.Rotation().Yaw)));
		}
		TestTrue(FString::Printf(TEXT("360 Grad: Ring um den Fuehrer (%.0f - %.0f cm)"), MinR, MaxR), MinR > 300.f && MaxR - MinR < 250.f);
		TestTrue(FString::Printf(TEXT("360 Grad: Blick nach aussen (max. %.0f Grad Abweichung)"), WorstFacing), WorstFacing < 25.f);

		// (5) Bewegung: Ersatzform Schuetzenreihe, nach Ankunft wieder 360 Grad
		Store.ComputeCentroid(SquadUnits, Center);
		const FMilCommandId Move = Submit(MilSimTags::Command_Move, SquadUnits, Center + FVector(3000.f, 0.f, 0.f), FGameplayTag()).CommandId;
		Simulation->RunStepsImmediately(12);
		TestTrue(TEXT("In Bewegung: Ersatzform Schuetzenreihe"), Formations->GetActiveFormationTag(Squad) == FormationTag(TEXT("File")));
		TestTrue(TEXT("Gewaehlt bleibt 360 Grad"), Formations->GetEffectiveFormationTag(Squad) == FormationTag(TEXT("Perimeter")));
		for (int32 i = 0; i < 2000 && Orders->FindOrder(Move); ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		Simulation->RunStepsImmediately(20);
		TestTrue(TEXT("Nach Ankunft wieder 360 Grad"), Formations->GetActiveFormationTag(Squad) == FormationTag(TEXT("Perimeter")));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Fahrzeugformationen im PIE (F-M4): Zug (mot.) mit 3 Jeeps faehrt in Kolonne (Spur, Abstand), stellt sich im Stand in 360 Grad auf
// (Front nach aussen), faehrt mit 360 Grad als Kolonne und bildet am Ziel wieder den Ring, verteilt (Mindestabstand), Gefechtsgliederung.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleFormationIntegrationTest, "MilSim.Game.Integration.VehicleFormations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleFormationIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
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
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
		const UMilVehicleMovementSubsystem* VehicleMovement = World->GetSubsystem<UMilVehicleMovementSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		const FMilVehicleStore& VStore = World->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_PlatoonMot.DA_Org_PlatoonMot"));
		if (!TestNotNull(TEXT("Template Zug (mot.)"), Template))
		{
			return true;
		}
		const FMilOrgId Platoon = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-6000.f, -4000.f, 0.f)), 250.f);
		Crew->MountImmediately(Platoon);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Units;
		TArray<FMilVehicleId> Jeeps;
		Orgs->GetModel().CollectUnitsRecursive(Platoon, Units);
		Orgs->GetModel().CollectVehiclesRecursive(Platoon, Jeeps);
		if (!TestEqual(TEXT("Drei Jeeps"), Jeeps.Num(), 3))
		{
			return true;
		}
		auto Submit = [&](const FGameplayTag& Type, const FVector& Target, const FGameplayTag& Param)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			const bool bAccepted = Commands->SubmitRequest(Request).IsAccepted();
			Simulation->RunStepsImmediately(1);
			return bAccepted;
		};
		auto AnyMoving = [&]()
		{
			for (const FMilVehicleId V : Jeeps) { if (VehicleMovement->IsMoving(V)) { return true; } }
			return VehicleMovement->NumPendingPlacements() > 0;
		};
		auto WaitStill = [&](int32 MaxSteps)
		{
			int32 Steps = 0;
			while (AnyMoving() && Steps < MaxSteps) { Simulation->RunStepsImmediately(1); ++Steps; }
			Simulation->RunStepsImmediately(200); // Ausrichten am Platz
			return Steps;
		};
		auto Loc = [&](FMilVehicleId V) { return VStore.FindTransform(V)->Location; };

		// (1) Kolonne (Standard): hintereinander in der Spur, Abstand ~25 m
		const FVector Target(4000.f, -4000.f, 0.f);
		Submit(MilSimTags::Command_Move, Target, FGameplayTag());
		float MinGap = TNumericLimits<float>::Max();
		for (int32 i = 0; i < 1500 && AnyMoving(); ++i)
		{
			Simulation->RunStepsImmediately(1);
			if (i < 200)
			{
				continue; // Einscheren aus der Ausgangsaufstellung (nebeneinander, ~6 m)
			}
			for (int32 a = 0; a < Jeeps.Num(); ++a)
			{
				for (int32 b = a + 1; b < Jeeps.Num(); ++b)
				{
					MinGap = FMath::Min(MinGap, static_cast<float>(FVector::Dist2D(Loc(Jeeps[a]), Loc(Jeeps[b]))));
				}
			}
		}
		TArray<float> Distances;
		for (const FMilVehicleId V : Jeeps) { Distances.Add(FVector::Dist2D(Loc(V), Target)); }
		Distances.Sort();
		TestTrue(FString::Printf(TEXT("Kolonne: Erster am Ziel (%.0f cm)"), Distances[0]), Distances[0] < 1500.f);
		TestTrue(FString::Printf(TEXT("Kolonne: Abstand ~25 m (%.0f / %.0f / %.0f cm)"), Distances[0], Distances[1], Distances[2]),
			FMath::IsNearlyEqual(Distances[1] - Distances[0], 2500.f, 900.f) && FMath::IsNearlyEqual(Distances[2] - Distances[1], 2500.f, 900.f));
		TestTrue(FString::Printf(TEXT("Kolonne: Abstand unterwegs gehalten (min. %.0f cm)"), MinGap), MinGap > 1000.f);

		// (2) 360 Grad im Stand: Ring, Front nach aussen
		TestTrue(TEXT("Fz-360 Grad angenommen"), Submit(MilSimTags::Command_SetFormation, FVector::ZeroVector, FormationTag(TEXT("Vehicle.Perimeter"))));
		WaitStill(1500);
		auto CheckRing = [&](const TCHAR* Label)
		{
			FVector Center = FVector::ZeroVector;
			for (const FMilVehicleId V : Jeeps) { Center += Loc(V); }
			Center /= Jeeps.Num();
			float MinR = TNumericLimits<float>::Max(), MaxR = 0.f, WorstYaw = 0.f;
			FString Detail;
			for (const FMilVehicleId V : Jeeps)
			{
				const FVector Delta = (Loc(V) - Center) * FVector(1.f, 1.f, 0.f);
				MinR = FMath::Min(MinR, static_cast<float>(Delta.Size()));
				MaxR = FMath::Max(MaxR, static_cast<float>(Delta.Size()));
				const float YawError = FMath::Abs(FMath::FindDeltaAngleDegrees(VStore.FindTransform(V)->Yaw, Delta.Rotation().Yaw));
				WorstYaw = FMath::Max(WorstYaw, YawError);
				Detail += FString::Printf(TEXT(" [%s r=%.0f yaw=%.0f soll=%.0f final=%d/%.0f]"), *Loc(V).ToCompactString(), Delta.Size(), VStore.FindTransform(V)->Yaw,
					Delta.Rotation().Yaw, VStore.FindMotion(V)->bHasFinalYaw, VStore.FindMotion(V)->FinalYaw);
			}
			AddInfo(FString(Label) + Detail);
			TestTrue(FString::Printf(TEXT("%s: Ring (%.0f - %.0f cm)"), Label, MinR, MaxR), MinR > 1500.f && MaxR - MinR < 1200.f);
			TestTrue(FString::Printf(TEXT("%s: Front nach aussen (max. %.0f Grad)"), Label, WorstYaw), WorstYaw < 30.f);
		};
		CheckRing(TEXT("360 Grad im Stand"));

		// (3) Fahrt mit 360 Grad: unterwegs Kolonne, am Ziel wieder Ring
		const FVector Target2(-3000.f, 3000.f, 0.f);
		Submit(MilSimTags::Command_Move, Target2, FGameplayTag());
		TestTrue(TEXT("Aufstellung am Ziel vorgemerkt"), VehicleMovement->NumPendingPlacements() == 1);
		Simulation->RunStepsImmediately(60);
		bool bFollowing = false;
		for (const FMilVehicleId V : Jeeps) { bFollowing |= VStore.FindMotion(V)->FollowVehicle.IsValid(); }
		TestTrue(TEXT("Unterwegs Kolonne (Abstand zum Vorderfahrzeug)"), bFollowing);
		WaitStill(2000);
		CheckRing(TEXT("360 Grad nach der Fahrt"));

		// (4) Verteilt: Mindestabstand 50 m
		TestTrue(TEXT("Fz-verteilt angenommen"), Submit(MilSimTags::Command_SetFormation, FVector::ZeroVector, FormationTag(TEXT("Vehicle.Dispersed"))));
		WaitStill(2000);
		float MinDistance = TNumericLimits<float>::Max();
		for (int32 a = 0; a < Jeeps.Num(); ++a)
		{
			for (int32 b = a + 1; b < Jeeps.Num(); ++b)
			{
				MinDistance = FMath::Min(MinDistance, static_cast<float>(FVector::Dist2D(Loc(Jeeps[a]), Loc(Jeeps[b]))));
			}
		}
		TestTrue(FString::Printf(TEXT("Verteilt: Mindestabstand (%.0f cm)"), MinDistance), MinDistance > 4000.f);

		// (5) Gefechtsgliederung: nebeneinander quer zur Fahrtrichtung
		TestTrue(TEXT("Gefechtsgliederung angenommen"), Submit(MilSimTags::Command_SetFormation, FVector::ZeroVector, FormationTag(TEXT("Vehicle.Line"))));
		const FVector Target3(3000.f, 3000.f, 0.f);
		Submit(MilSimTags::Command_Move, Target3, FGameplayTag());
		WaitStill(2000);
		FVector Mean = FVector::ZeroVector;
		for (const FMilVehicleId V : Jeeps) { Mean += Loc(V); }
		Mean /= Jeeps.Num();
		TestTrue(FString::Printf(TEXT("Gefechtsgliederung: Mitte am Ziel (%.0f cm)"), FVector::Dist2D(Mean, Target3)), FVector::Dist2D(Mean, Target3) < 2000.f);
		float MinSide = TNumericLimits<float>::Max();
		for (int32 a = 0; a < Jeeps.Num(); ++a)
		{
			for (int32 b = a + 1; b < Jeeps.Num(); ++b)
			{
				MinSide = FMath::Min(MinSide, static_cast<float>(FVector::Dist2D(Loc(Jeeps[a]), Loc(Jeeps[b]))));
			}
		}
		TestTrue(FString::Printf(TEXT("Gefechtsgliederung: ~50 m Abstand (%.0f cm)"), MinSide), MinSide > 3500.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
