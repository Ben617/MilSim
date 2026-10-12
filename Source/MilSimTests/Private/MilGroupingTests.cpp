#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilOrderSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTactics.h"
#include "MilTestHelpers.h"
#include "MilUnitDefinition.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Gruppierungen (E-M9): Doktrin waehlt Unterverbaende nach Rolle
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGroupingCoreTest, "MilSim.Core.Equipment.DoctrineRoles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilGroupingCoreTest::RunTest(const FString& Parameters)
{
	const FGameplayTag FireSupport = FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.FireSupport"));
	const FGameplayTag Indirect = FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.IndirectFire"));
	// Vier Unterverbaende: drei Gruppen vorn, MG-Trupp seitlich, Moerser hinten (am weitesten vom Ziel)
	TArray<FMilTacticalChild> Children = {
		{ FMilOrgId(1), FVector(0.f, -2000.f, 0.f) }, { FMilOrgId(2), FVector(0.f, 0.f, 0.f) }, { FMilOrgId(3), FVector(0.f, 2000.f, 0.f) },
		{ FMilOrgId(4), FVector(500.f, 4000.f, 0.f), FireSupport }, { FMilOrgId(5), FVector(-8000.f, 0.f, 0.f), Indirect } };
	FMilDoctrineTask Support;
	Support.Role = EMilTaskRole::SupportByFire;
	Support.Count = 1;
	Support.PreferredRoles.AddTag(FireSupport);
	FMilDoctrineTask Maneuver;
	Maneuver.Role = EMilTaskRole::Maneuver;
	Maneuver.Count = -1;
	Maneuver.ExcludedRoles.AddTag(FireSupport);
	Maneuver.ExcludedRoles.AddTag(Indirect);
	TArray<FMilTacticalTask> Tasks;
	MilSim::Tactics::Decompose(Children, FVector::ZeroVector, FVector(20000.f, 0.f, 0.f), { Support, Maneuver }, 2500.f, Tasks);
	auto RoleOf = [&Tasks](uint32 Org) { const FMilTacticalTask* T = Tasks.FindByPredicate([Org](const FMilTacticalTask& X) { return X.Org == FMilOrgId(Org); }); return T ? static_cast<int32>(T->Role) : -1; };
	TestEqual(TEXT("MG-Trupp unterstuetzt mit Feuer (statt des entferntesten Moersers)"), RoleOf(4), static_cast<int32>(EMilTaskRole::SupportByFire));
	TestTrue(TEXT("Drei Gruppen gehen vor"), RoleOf(1) == static_cast<int32>(EMilTaskRole::Maneuver) && RoleOf(2) == static_cast<int32>(EMilTaskRole::Maneuver)
		&& RoleOf(3) == static_cast<int32>(EMilTaskRole::Maneuver));
	TestEqual(TEXT("Moerser geht nicht mit vor (kein Teilauftrag)"), RoleOf(5), -1);
	// Ohne Rollen wie bisher: entferntester unterstuetzt
	for (FMilTacticalChild& Child : Children) { Child.Role = FGameplayTag(); }
	MilSim::Tactics::Decompose(Children, FVector::ZeroVector, FVector(20000.f, 0.f, 0.f), { Support, Maneuver }, 2500.f, Tasks);
	TestEqual(TEXT("Ohne Rollen: entferntester unterstuetzt"), RoleOf(5), static_cast<int32>(EMilTaskRole::SupportByFire));
	return true;
}

// Zug mit MG-Trupp greift an: MG-Trupp bleibt und haelt nieder, die Gruppen gehen vor; gemischte Gruppe hat die Spezialisten
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGroupingIntegrationTest, "MilSim.Game.Integration.Groupings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGroupingIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		TArray<FMilUnitId> MapBlue, RedUnits;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { (Identity.Faction == Red ? RedUnits : MapBlue).Add(Identity.Id); }
		auto Submit = [&](const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FVector& Target, const FGameplayTag& Param)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			const FMilCommandResult Result = Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
			return Result;
		};
		auto Place = [&](const TArray<FMilUnitId>& InUnits, const FVector& Location)
		{
			Formations->SetDetached(InUnits, true);
			for (int32 i = 0; i < InUnits.Num(); ++i)
			{
				FMilUnitTransform* T = Store.FindTransformMutable(InUnits[i]);
				T->Location = FVector(Location.X + (i / 3) * 250.f, Location.Y + (i % 3) * 250.f, T->Location.Z);
				Store.FindPathMutable(InUnits[i])->Reset();
			}
			Store.CapturePreviousTransforms();
		};
		auto Load = [](const TCHAR* Name) { return LoadObject<UMilOrgTemplate>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), Name, Name)); };

		// Gemischte Gruppe: 9 Soldaten mit MG-Schuetze, Panzerabwehr-, Granatpistolenschuetze und Pionier
		const UMilOrgTemplate* Mixed = Load(TEXT("DA_Org_SquadMixed"));
		const UMilOrgTemplate* PlatoonTemplate = Load(TEXT("DA_Org_PlatoonSupport"));
		if (!TestTrue(TEXT("Templates vorhanden"), Mixed && PlatoonTemplate))
		{
			return true;
		}
		const FMilOrgId MixedSquad = Orgs->SpawnFromTemplate(*Mixed, Blue, FTransform(FVector(-60000.f, 30000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> MixedUnits;
		Orgs->GetModel().CollectUnitsRecursive(MixedSquad, MixedUnits);
		TSet<FString> Kinds;
		for (const FMilUnitId U : MixedUnits) { if (const UMilUnitDefinition* D = Units->FindDefinition(U)) { Kinds.Add(D->GetName()); } }
		TestEqual(TEXT("Gemischte Gruppe: 9 Soldaten"), MixedUnits.Num(), 9);
		TestTrue(TEXT("Gemischte Gruppe: MG, Panzerabwehr, Granatpistole, Pionier"), Kinds.Contains(TEXT("DA_Unit_MachineGunner")) && Kinds.Contains(TEXT("DA_Unit_AntiTank"))
			&& Kinds.Contains(TEXT("DA_Unit_Grenadier")) && Kinds.Contains(TEXT("DA_Unit_Pioneer")));
		Place(MixedUnits, FVector(-150000.f, 30000.f, 0.f));

		// Zug mit MG-Trupp 200 m westlich der (knienden, zaehen) roten Gruppe
		const FMilOrgId Platoon = Orgs->SpawnFromTemplate(*PlatoonTemplate, Blue, FTransform(FVector(-3000.f, 0.f, 0.f)), 300.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> PlatoonUnits;
		if (!TestNotNull(TEXT("Zug mit MG-Trupp angelegt"), Orgs->GetModel().FindOrg(Platoon)))
		{
			return true;
		}
		Orgs->GetModel().CollectUnitsRecursive(Platoon, PlatoonUnits);
		const FGameplayTag FireSupport = FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.FireSupport"));
		FMilOrgId MgTeam;
		TArray<FMilUnitId> SquadUnits;
		for (const FMilOrgId Child : Orgs->GetModel().FindOrg(Platoon)->Children)
		{
			if (Orgs->GetModel().FindOrg(Child)->DoctrineRole == FireSupport)
			{
				MgTeam = Child;
			}
			else
			{
				Orgs->GetModel().CollectUnitsRecursive(Child, SquadUnits);
			}
		}
		if (!TestTrue(TEXT("MG-Trupp mit Rolle Feuerunterstuetzung"), MgTeam.IsValid() && SquadUnits.Num() == 27))
		{
			return true;
		}
		TArray<FMilUnitId> MgUnits;
		Orgs->GetModel().CollectUnitsRecursive(MgTeam, MgUnits);
		Place(MapBlue, FVector(-150000.f, 0.f, 0.f));
		Place(RedUnits, FVector(15000.f, -300.f, 0.f));
		for (const FMilUnitId U : RedUnits)
		{
			Store.FindHealthMutable(U)->Health = Store.FindHealthMutable(U)->MaxHealth = 100000.f;
			FMilUnitPosture* Posture = Store.FindPostureMutable(U);
			Posture->Current = Posture->Target = MilSimTags::Posture_Kneeling;
		}
		Submit(Red, MilSimTags::Command_SetROE, RedUnits, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		Submit(Blue, MilSimTags::Command_SetROE, MapBlue, FVector::ZeroVector, MilSimTags::ROE_HoldFire);
		Submit(Blue, MilSimTags::Command_SetROE, PlatoonUnits, FVector::ZeroVector, MilSimTags::ROE_FireAtWill);
		FVector MgStart, SquadStart, RedCenter;
		Store.ComputeCentroid(MgUnits, MgStart);
		Store.ComputeCentroid(SquadUnits, SquadStart);
		Store.ComputeCentroid(RedUnits, RedCenter);
		// Teilauftraege (ohne Kampf): MG-Trupp unterstuetzt (Verteidigen an eigener Stelle), die Gruppen greifen an und gehen vor
		const FMilCommandResult Assault = Submit(Blue, MilSimTags::Command_Assault, PlatoonUnits, RedCenter, FGameplayTag());
		TestTrue(TEXT("Angriff angenommen"), Assault.IsAccepted());
		const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
		auto FindAny = [Orders](FMilCommandId Id) -> const FMilOrder*
		{
			if (const FMilOrder* Active = Orders->FindOrder(Id)) { return Active; }
			return Orders->GetHistory().FindByPredicate([Id](const FMilOrder& O) { return O.Id == Id; });
		};
		const FMilOrder* Chain = FindAny(Assault.CommandId);
		int32 SquadAssaults = 0;
		bool bMgSupports = false;
		for (const FMilCommandId ChildId : Chain ? Chain->Children : TArray<FMilCommandId>())
		{
			const FMilOrder* Child = FindAny(ChildId);
			if (!Child || Child->Units.IsEmpty())
			{
				continue;
			}
			const bool bMg = MgUnits.Contains(Child->Units[0]);
			AddInfo(FString::Printf(TEXT("Teilauftrag %s: %s, %d Einheiten, %s"), bMg ? TEXT("MG-Trupp") : TEXT("Gruppe"), *Child->Type.ToString(), Child->Units.Num(), LexToString(Child->Status)));
			bMgSupports |= bMg && Child->Type == MilSimTags::Command_Defend;
			SquadAssaults += !bMg && Child->Type == MilSimTags::Command_Assault ? 1 : 0;
		}
		TestTrue(TEXT("MG-Trupp: Feuerunterstuetzung"), bMgSupports);
		TestEqual(TEXT("Drei Gruppen greifen an"), SquadAssaults, 3);
		Simulation->RunStepsImmediately(300);
		FVector MgEnd, SquadEnd;
		Store.ComputeCentroid(MgUnits, MgEnd);
		Store.ComputeCentroid(SquadUnits, SquadEnd);
		const float MgMoved = static_cast<float>(FVector::Dist2D(MgStart, MgEnd));
		const float SquadsCloser = static_cast<float>(FVector::Dist2D(SquadStart, RedCenter) - FVector::Dist2D(SquadEnd, RedCenter));
		TestTrue(FString::Printf(TEXT("MG-Trupp bleibt in Stellung (%.0f m bewegt)"), MgMoved / 100.f), MgMoved < 1500.f);
		TestTrue(FString::Printf(TEXT("Gruppen gehen vor (%.0f m naeher)"), SquadsCloser / 100.f), SquadsCloser > 1000.f);

		// Mit Kampf: der MG-Trupp haelt den Gegner nieder
		MilTest::SetCombatEnabled(true);
		double Suppression = 0.0;
		bool bMgEngaged = false;
		const FMilUnitId* MgGunner = MgUnits.FindByPredicate([&](FMilUnitId U) { return Units->FindDefinition(U) && Units->FindDefinition(U)->GetName() == TEXT("DA_Unit_MachineGunner"); });
		for (int32 Step = 0; Step < 300; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			for (const FMilUnitId U : RedUnits) { Suppression += Store.FindMorale(U)->Suppression; }
			bMgEngaged |= MgGunner && Store.FindCombat(*MgGunner)->Target.IsValid();
		}
		TestTrue(TEXT("MG bekaempft den Gegner"), bMgEngaged);
		TestTrue(FString::Printf(TEXT("Gegner niedergehalten (mittlere Unterdrueckung %.2f)"), Suppression / (300.0 * RedUnits.Num())), Suppression > 0.0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
