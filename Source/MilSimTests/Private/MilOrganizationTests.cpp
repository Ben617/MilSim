#include "Misc/AutomationTest.h"
#include "MilSimSettings.h"
#include "MilForceCatalog.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilEchelonDefinition.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilReportSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel I Gliederungen (docs/CONCEPT_ORGANIZATIONS.md)

namespace MilOrgTest
{
	const UMilOrgTemplate* LoadTemplate(const FString& Name)
	{
		return LoadObject<UMilOrgTemplate>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), *Name, *Name));
	}

	// Soldaten und Fahrzeuge je Rolle (rekursiv)
	void Count(const UMilOrgTemplate& T, int32 Factor, int32& Soldiers, TMap<FGameplayTag, int32>& Vehicles)
	{
		for (const FMilOrgTemplateUnitSlot& Slot : T.Units) { Soldiers += Slot.Count * Factor; }
		for (const FMilOrgTemplateVehicleSlot& Slot : T.Vehicles)
		{
			if (Slot.Vehicle) { Vehicles.FindOrAdd(Slot.Vehicle->VehicleRole) += Slot.Count * Factor; }
		}
		for (const FMilOrgTemplateChild& Child : T.Children)
		{
			if (Child.Template) { Count(*Child.Template, Factor * Child.Count, Soldiers, Vehicles); }
		}
	}

	FMilEchelonRules LoadRules()
	{
		TArray<const UMilEchelonDefinition*> Definitions;
		for (const TCHAR* Name : { TEXT("Soldier"), TEXT("Fireteam"), TEXT("Squad"), TEXT("Platoon"), TEXT("Company"), TEXT("Battalion"), TEXT("Brigade"), TEXT("Division") })
		{
			if (const UMilEchelonDefinition* D = LoadObject<UMilEchelonDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Echelons/DA_Echelon_%s.DA_Echelon_%s"), Name, Name)))
			{
				Definitions.Add(D);
			}
		}
		return UMilEchelonDefinition::BuildRules(Definitions);
	}

	// Rekursiv: Kinder nach Ebenenregel erlaubt, jedes Template mit Kurzname und Gattung
	void CheckTree(FAutomationTestBase& Test, const UMilOrgTemplate& T, const FMilEchelonRules& Rules)
	{
		Test.TestFalse(FString::Printf(TEXT("%s: Kurzname"), *T.GetName()), T.ShortName.IsEmpty());
		Test.TestTrue(FString::Printf(TEXT("%s: Gattung"), *T.GetName()), T.Branch.IsValid());
		for (const FMilOrgTemplateChild& Child : T.Children)
		{
			if (!Test.TestNotNull(FString::Printf(TEXT("%s: Unterverband"), *T.GetName()), Child.Template.Get()))
			{
				continue;
			}
			const FGameplayTagContainer* Allowed = Rules.AllowedChildren.Find(T.Echelon);
			Test.TestTrue(FString::Printf(TEXT("%s (%s) darf %s (%s) fuehren"), *T.GetName(), *T.Echelon.ToString(), *Child.Template->GetName(),
				*Child.Template->Echelon.ToString()), Allowed && Allowed->HasTagExact(Child.Template->Echelon));
			CheckTree(Test, *Child.Template, Rules);
		}
	}
}

// I-M1: Katalogfelder, Ebenenregeln, Sollstaerke des Panzerbataillons
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgCatalogTest, "MilSim.Core.Organizations.Catalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOrgCatalogTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgTest;
	const FMilEchelonRules Rules = LoadRules();
	const UMilOrgTemplate* PzBtl = LoadTemplate(TEXT("DA_Org_PzBtl"));
	if (!TestNotNull(TEXT("PzBtl"), PzBtl))
	{
		return true;
	}
	TestTrue(TEXT("PzBtl im Katalog"), PzBtl->bCatalog && PzBtl->ShortName == TEXT("PzBtl"));
	CheckTree(*this, *PzBtl, Rules);
	int32 Soldiers = 0;
	TMap<FGameplayTag, int32> Vehicles;
	Count(*PzBtl, 1, Soldiers, Vehicles);
	TestEqual(TEXT("PzBtl: 44 Kampfpanzer"), Vehicles.FindRef(FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleRole.MBT"))), 44);
	TestTrue(FString::Printf(TEXT("PzBtl: rund 220 Soldaten (%d)"), Soldiers), Soldiers >= 200 && Soldiers <= 260);
	TestTrue(TEXT("PzBtl: Gefechtsstand"), Vehicles.FindRef(FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleRole.Command"))) >= 2);
	TestTrue(TEXT("PzBtl: Sanitaet"), Vehicles.FindRef(FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleRole.Medical"))) >= 2);
	TestTrue(TEXT("PzBtl: Bergepanzer"), Vehicles.FindRef(FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleRole.Recovery"))) >= 1);
	return true;
}

namespace MilOrgTest
{
	struct FContext
	{
		UWorld* World = nullptr;
		UMilSimulationSubsystem* Simulation = nullptr;
		UMilOrganizationSubsystem* Orgs = nullptr;
		UMilCommandSubsystem* Commands = nullptr;
		UMilUnitSubsystem* Units = nullptr;
		FGameplayTag Blue;

		bool Init()
		{
			World = AutomationCommon::GetAnyGameWorld();
			Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
			if (!Units || Units->GetStore().Num() == 0)
			{
				return false;
			}
			Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
			Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
			Commands = World->GetSubsystem<UMilCommandSubsystem>();
			Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
			FMilUnitStore& Store = Units->GetStoreMutable();
			for (int32 i = 0; i < Store.Num(); ++i)
			{
				Store.GetTransformsMutable()[i].Location = FVector(-300000.f - i * 300.f, 300000.f, 0.f);
				Store.GetPathsMutable()[i].Reset();
			}
			Store.CapturePreviousTransforms();
			return true;
		}

		FMilOrgId Spawn(const TCHAR* Name, const FVector& At, bool bMount = true)
		{
			const UMilOrgTemplate* Template = LoadTemplate(Name);
			const FMilOrgId Org = Template ? Orgs->SpawnFromTemplate(*Template, Blue, FTransform(At), 250.f) : FMilOrgId();
			if (bMount && Org.IsValid())
			{
				World->GetSubsystem<UMilCrewSubsystem>()->MountImmediately(Org);
			}
			Simulation->RunStepsImmediately(2);
			return Org;
		}

		TArray<FMilUnitId> UnitsOf(FMilOrgId Org) const
		{
			TArray<FMilUnitId> Result;
			Orgs->GetModel().CollectUnitsRecursive(Org, Result);
			return Result;
		}
	};

	bool OpenMap(FAutomationTestBase& Test)
	{
		MilTest::SetCombatEnabled(false);
		MilTest::SetAIEnabled(false);
		return Test.TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test")));
	}

	void Finish()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	}
}

// I-M1: Panzerbataillon im Spiel - Gattung/Kurzname im Baum, 44 Kampfpanzer, Gattungszeichen Panzer; Angriff nach Doktrin:
// zwei Panzerkompanien greifen an, eine folgt als Reserve, Fuehrung und StVersKp nehmen nicht teil
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPzBtlIntegrationTest, "MilSim.Game.Integration.PzBtl",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPzBtlIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FMilOrgId Btl = C.Spawn(TEXT("DA_Org_PzBtl"), FVector(-8000.f, 0.f, 0.f));
		const FMilOrganizationModel& Model = C.Orgs->GetModel();
		const FMilOrgNode* Node = Model.FindOrg(Btl);
		if (!TestTrue(TEXT("PzBtl erzeugt"), Node != nullptr))
		{
			return true;
		}
		TestEqual(TEXT("Kurzname"), Node->ShortName, FString(TEXT("PzBtl")));
		TestEqual(TEXT("Gattung"), Node->Branch, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Branch.Armor")));
		TArray<FMilVehicleId> Vehicles;
		Model.CollectVehiclesRecursive(Btl, Vehicles);
		int32 Tanks = 0;
		const FGameplayTag MBT = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleRole.MBT"));
		for (const FMilVehicleId V : Vehicles)
		{
			Tanks += C.World->GetSubsystem<UMilVehicleSubsystem>()->GetStore().FindDefinition(V)->VehicleRole == MBT ? 1 : 0;
		}
		TestEqual(TEXT("44 Kampfpanzer"), Tanks, 44);
		TestEqual(TEXT("Gattungszeichen Panzer"), C.World->GetSubsystem<UMilReportSubsystem>()->GetBranch(Btl), EMilBranch::Armor);
		// StVersKp: Gattung Fuehrung, Rolle Unterstuetzung
		FMilOrgId StVers;
		for (const FMilOrgId Child : Node->Children)
		{
			if (Model.FindOrg(Child)->ShortName == TEXT("StVersKp")) { StVers = Child; }
		}
		TestTrue(TEXT("StVersKp mit Rolle Unterstuetzung"), StVers.IsValid()
			&& Model.FindOrg(StVers)->DoctrineRole == FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.Support")));
		TestEqual(TEXT("Gattungszeichen Fuehrung"), C.World->GetSubsystem<UMilReportSubsystem>()->GetBranch(StVers), EMilBranch::Command);

		// Angriff des Bataillons (Befehlskette nach Doktrin)
		FMilCommandRequest Request;
		Request.IssuerFaction = C.Blue;
		Request.CommandType = MilSimTags::Command_Assault;
		Request.Units = C.UnitsOf(Btl);
		FVector Center;
		C.Units->GetStore().ComputeCentroid(Request.Units, Center);
		Request.TargetLocation = Center + FVector(14000.f, 0.f, 0.f);
		TestTrue(TEXT("Angriff angenommen"), C.Commands->SubmitRequest(Request).IsAccepted());
		C.Simulation->RunStepsImmediately(200);
		const UMilOrderSubsystem* Orders = C.World->GetSubsystem<UMilOrderSubsystem>();
		int32 Assaulting = 0, Reserve = 0, Support = 0;
		for (const FMilOrgId Child : Node->Children)
		{
			const FMilOrgNode* ChildNode = Model.FindOrg(Child);
			const FMilOrder* O = Orders->FindOrder(ChildNode->CurrentCommand);
			if (ChildNode->ShortName == TEXT("PzKp"))
			{
				Assaulting += O && O->Type == MilSimTags::Command_Assault ? 1 : 0;
				Reserve += O && O->Type == MilSimTags::Command_Move ? 1 : 0;
			}
			else
			{
				Support += O && (O->Type == MilSimTags::Command_Assault) ? 1 : 0;
			}
		}
		TestEqual(TEXT("zwei Panzerkompanien greifen an"), Assaulting, 2);
		TestEqual(TEXT("eine Panzerkompanie in Reserve"), Reserve, 1);
		TestEqual(TEXT("Fuehrung und StVersKp nicht im Angriff"), Support, 0);
		return true;
	}));
	Finish();
	return true;
}

// I-M2: Kampftruppen - Sollstaerken und Ebenenregeln (Panzergrenadiere, Jaeger), Panzergrenadierkompanie greift aufgesessen nach Doktrin an
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgCombatTroopsTest, "MilSim.Core.Organizations.CombatTroops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOrgCombatTroopsTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgTest;
	const FMilEchelonRules Rules = LoadRules();
	auto Role = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("MilSim.VehicleRole.%s"), Name)); };
	struct FExpect { const TCHAR* Template; const TCHAR* Vehicle; int32 Min; int32 Max; };
	const FExpect Expectations[] = {
		{ TEXT("DA_Org_PzGrenKp"), TEXT("IFV"), 14, 14 }, { TEXT("DA_Org_PzGrenBtl"), TEXT("IFV"), 44, 44 }, { TEXT("DA_Org_PzGrenBtl"), TEXT("Mortar"), 4, 4 },
		{ TEXT("DA_Org_PzGrenBtl"), TEXT("ATGM"), 3, 3 }, { TEXT("DA_Org_JgZg"), TEXT("ProtectedUtility"), 7, 7 }, { TEXT("DA_Org_JgBtl"), TEXT("ProtectedUtility"), 63, 63 },
		{ TEXT("DA_Org_JgBtl"), TEXT("Command"), 6, 12 } };
	for (const FExpect& E : Expectations)
	{
		const UMilOrgTemplate* T = LoadTemplate(E.Template);
		if (!TestNotNull(E.Template, T))
		{
			continue;
		}
		CheckTree(*this, *T, Rules);
		int32 Soldiers = 0;
		TMap<FGameplayTag, int32> Vehicles;
		Count(*T, 1, Soldiers, Vehicles);
		const int32 N = Vehicles.FindRef(Role(E.Vehicle));
		TestTrue(FString::Printf(TEXT("%s: %s %d (Soll %d..%d)"), E.Template, E.Vehicle, N, E.Min, E.Max), N >= E.Min && N <= E.Max);
	}
	for (const TCHAR* Name : { TEXT("DA_Org_PzGrenBtl"), TEXT("DA_Org_JgBtl"), TEXT("DA_Org_PzGrenKp"), TEXT("DA_Org_JgKp"), TEXT("DA_Org_JgZg"), TEXT("DA_Org_PlatoonIFV") })
	{
		const UMilOrgTemplate* T = LoadTemplate(Name);
		TestTrue(FString::Printf(TEXT("%s im Katalog"), Name), T && T->bCatalog);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPzGrenKpIntegrationTest, "MilSim.Game.Integration.PzGrenKp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPzGrenKpIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FMilOrgId Kp = C.Spawn(TEXT("DA_Org_PzGrenKp"), FVector(-8000.f, 0.f, 0.f));
		const FMilOrganizationModel& Model = C.Orgs->GetModel();
		if (!TestTrue(TEXT("PzGrenKp erzeugt"), Model.FindOrg(Kp) != nullptr))
		{
			return true;
		}
		TArray<FMilVehicleId> Vehicles;
		Model.CollectVehiclesRecursive(Kp, Vehicles);
		TestEqual(TEXT("14 Schuetzenpanzer"), Vehicles.Num(), 14);
		FMilCommandRequest Request;
		Request.IssuerFaction = C.Blue;
		Request.CommandType = MilSimTags::Command_Assault;
		Request.Units = C.UnitsOf(Kp);
		FVector Center;
		C.Units->GetStore().ComputeCentroid(Request.Units, Center);
		Request.TargetLocation = Center + FVector(12000.f, 0.f, 0.f);
		TestTrue(TEXT("Angriff angenommen"), C.Commands->SubmitRequest(Request).IsAccepted());
		C.Simulation->RunStepsImmediately(300);
		const UMilOrderSubsystem* Orders = C.World->GetSubsystem<UMilOrderSubsystem>();
		int32 Assaulting = 0;
		for (const FMilOrgId Child : Model.FindOrg(Kp)->Children)
		{
			const FMilOrder* O = Orders->FindOrder(Model.FindOrg(Child)->CurrentCommand);
			Assaulting += O && O->Type == MilSimTags::Command_Assault && Model.FindOrg(Child)->ShortName == TEXT("PzGrenZg") ? 1 : 0;
		}
		TestEqual(TEXT("zwei Zuege greifen an"), Assaulting, 2);
		// Fahrzeuge fahren nach vorn
		float Moved = 0.f;
		const FMilVehicleStore& VStore = C.World->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		for (const FMilVehicleId V : Vehicles) { Moved += static_cast<float>(VStore.FindTransform(V)->Location.X - Center.X); }
		TestTrue(FString::Printf(TEXT("Schuetzenpanzer fahren vor (%.0f)"), Moved / Vehicles.Num()), Moved / Vehicles.Num() > 500.f);
		return true;
	}));
	Finish();
	return true;
}

// I-M3: Unterstuetzung - Sollstaerken und Ebenenregeln (Aufklaerung, Artillerie, Pioniere, Flugabwehr)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgSupportTroopsTest, "MilSim.Core.Organizations.SupportTroops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOrgSupportTroopsTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgTest;
	const FMilEchelonRules Rules = LoadRules();
	auto Role = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("MilSim.VehicleRole.%s"), Name)); };
	struct FExpect { const TCHAR* Template; const TCHAR* Vehicle; int32 Min; int32 Max; };
	const FExpect Expectations[] = {
		{ TEXT("DA_Org_AufklKp"), TEXT("Recon"), 6, 6 }, { TEXT("DA_Org_AufklBtl"), TEXT("Recon"), 15, 15 },
		{ TEXT("DA_Org_PzArtBttr"), TEXT("SPG"), 6, 6 }, { TEXT("DA_Org_ArtBtl"), TEXT("SPG"), 12, 12 }, { TEXT("DA_Org_ArtBtl"), TEXT("MLRS"), 2, 2 },
		{ TEXT("DA_Org_ArtBtl"), TEXT("Radar"), 1, 2 },
		{ TEXT("DA_Org_PiKp"), TEXT("Engineer"), 1, 1 }, { TEXT("DA_Org_PiKp"), TEXT("MineClearing"), 1, 1 }, { TEXT("DA_Org_PiKp"), TEXT("Bridge"), 1, 1 },
		{ TEXT("DA_Org_PiBtl"), TEXT("Truck"), 12, 12 },
		{ TEXT("DA_Org_FlaBttr"), TEXT("SAMLauncher"), 4, 4 }, { TEXT("DA_Org_FlaBttr"), TEXT("SAM"), 1, 1 }, { TEXT("DA_Org_FlaBttr"), TEXT("AAGun"), 2, 2 } };
	for (const FExpect& E : Expectations)
	{
		const UMilOrgTemplate* T = LoadTemplate(E.Template);
		if (!TestNotNull(E.Template, T))
		{
			continue;
		}
		CheckTree(*this, *T, Rules);
		int32 Soldiers = 0;
		TMap<FGameplayTag, int32> Vehicles;
		Count(*T, 1, Soldiers, Vehicles);
		const int32 N = Vehicles.FindRef(Role(E.Vehicle));
		TestTrue(FString::Printf(TEXT("%s: %s %d (Soll %d..%d)"), E.Template, E.Vehicle, N, E.Min, E.Max), N >= E.Min && N <= E.Max);
		TestTrue(FString::Printf(TEXT("%s im Katalog"), E.Template), T->bCatalog);
	}
	return true;
}

// I-M4: Fuehrung und Versorgung - jede Kompanie/Batterie hat eine Fuehrung (Fuehrer bzw. Kompanietrupp), jedes Bataillon Gefechtsstand
// (Kommando-Lkw), Versorgung, Instandsetzung und Sanitaet; Versorgungsbataillon vollstaendig
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgCommandSupplyTest, "MilSim.Core.Organizations.CommandSupply",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOrgCommandSupplyTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgTest;
	const FMilEchelonRules Rules = LoadRules();
	auto Role = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("MilSim.VehicleRole.%s"), Name)); };
	const FGameplayTag Company = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Company"));
	const FGameplayTag Battalion = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Battalion"));
	const FGameplayTag Support = FGameplayTag::RequestGameplayTag(TEXT("MilSim.OrgRole.Support"));
	TArray<FString> Names;
	for (const TCHAR* N : { TEXT("DA_Org_PzKp"), TEXT("DA_Org_PzGrenKp"), TEXT("DA_Org_JgKp"), TEXT("DA_Org_SchwPzGrenKp"), TEXT("DA_Org_SchwJgKp"), TEXT("DA_Org_AufklKp"),
		TEXT("DA_Org_PzArtBttr"), TEXT("DA_Org_RakArtBttr"), TEXT("DA_Org_PiKp"), TEXT("DA_Org_FlaBttr"), TEXT("DA_Org_StVersKp"), TEXT("DA_Org_LogKp"), TEXT("DA_Org_InstKp"),
		TEXT("DA_Org_SanKp"), TEXT("DA_Org_PzBtl"), TEXT("DA_Org_PzGrenBtl"), TEXT("DA_Org_JgBtl"), TEXT("DA_Org_AufklBtl"), TEXT("DA_Org_ArtBtl"), TEXT("DA_Org_PiBtl"),
		TEXT("DA_Org_VersBtl") })
	{
		Names.Add(N);
	}
	for (const FString& Name : Names)
	{
		const UMilOrgTemplate* T = LoadTemplate(Name);
		if (!TestNotNull(*Name, T))
		{
			continue;
		}
		CheckTree(*this, *T, Rules);
		// Fuehrung: eigener Befehlshaber oder ein Unterverband als Fuehrungsteil (Kompanietrupp, Gefechtsstandtrupp, Rolle Unterstuetzung)
		const bool bLeader = T->Units.ContainsByPredicate([](const FMilOrgTemplateUnitSlot& S) { return S.bIsCommander; })
			|| T->Children.ContainsByPredicate([&](const FMilOrgTemplateChild& C)
				{ return C.Template && (C.DoctrineRole == Support || C.Template->ShortName == TEXT("KpTrp") || C.Template->ShortName == TEXT("GefStdTrp")
					|| C.Template->ShortName == TEXT("BtlFue")); });
		TestTrue(FString::Printf(TEXT("%s: Fuehrung"), *Name), bLeader);
		if (T->Echelon == Battalion)
		{
			int32 Soldiers = 0;
			TMap<FGameplayTag, int32> Vehicles;
			Count(*T, 1, Soldiers, Vehicles);
			TestTrue(FString::Printf(TEXT("%s: Gefechtsstand"), *Name), Vehicles.FindRef(Role(TEXT("Command"))) >= 1);
			TestTrue(FString::Printf(TEXT("%s: Versorgung"), *Name), Vehicles.FindRef(Role(TEXT("Supply"))) >= 2);
			TestTrue(FString::Printf(TEXT("%s: Instandsetzung"), *Name), Vehicles.FindRef(Role(TEXT("Workshop"))) >= 1);
			TestTrue(FString::Printf(TEXT("%s: Sanitaet"), *Name), Vehicles.FindRef(Role(TEXT("Medical"))) >= 2);
		}
		TestTrue(FString::Printf(TEXT("%s im Katalog"), *Name), T->bCatalog || T->Echelon == Company);
	}
	const UMilOrgTemplate* Vers = LoadTemplate(TEXT("DA_Org_VersBtl"));
	if (TestNotNull(TEXT("VersBtl"), Vers))
	{
		int32 Soldiers = 0;
		TMap<FGameplayTag, int32> Vehicles;
		Count(*Vers, 1, Soldiers, Vehicles);
		TestTrue(TEXT("VersBtl: ELOKA und Fernmelde"), Vehicles.FindRef(Role(TEXT("EW"))) >= 1 && Vehicles.FindRef(Role(TEXT("Comms"))) >= 2);
		TestTrue(TEXT("VersBtl: 4 Sanitaetsfahrzeuge"), Vehicles.FindRef(Role(TEXT("Medical"))) >= 4);
	}
	return true;
}

// I-M5: Brigade und Gegner - Sollstaerken der Panzergrenadierbrigade und der roten Gliederungen, Kraeftekatalog je Fraktion
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgBrigadeCatalogTest, "MilSim.Core.Organizations.BrigadeCatalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOrgBrigadeCatalogTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgTest;
	const FMilEchelonRules Rules = LoadRules();
	auto Role = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("MilSim.VehicleRole.%s"), Name)); };
	struct FExpect { const TCHAR* Template; const TCHAR* Vehicle; int32 Min; int32 Max; };
	const FExpect Expectations[] = {
		{ TEXT("DA_Org_PzGrenBrig"), TEXT("IFV"), 88, 88 }, { TEXT("DA_Org_PzGrenBrig"), TEXT("MBT"), 44, 44 }, { TEXT("DA_Org_PzGrenBrig"), TEXT("SPG"), 12, 12 },
		{ TEXT("DA_Org_PzGrenBrig"), TEXT("SAMLauncher"), 4, 4 }, { TEXT("DA_Org_RedPzBtl"), TEXT("MBT"), 31, 31 }, { TEXT("DA_Org_RedMotSchtzBtl"), TEXT("IFV"), 31, 31 },
		{ TEXT("DA_Org_RedMotSchtzBtl"), TEXT("Mortar"), 8, 8 }, { TEXT("DA_Org_RedArtBtl"), TEXT("SPG"), 18, 18 } };
	for (const FExpect& E : Expectations)
	{
		const UMilOrgTemplate* T = LoadTemplate(E.Template);
		if (!TestNotNull(E.Template, T))
		{
			continue;
		}
		CheckTree(*this, *T, Rules);
		int32 Soldiers = 0;
		TMap<FGameplayTag, int32> Vehicles;
		Count(*T, 1, Soldiers, Vehicles);
		const int32 N = Vehicles.FindRef(Role(E.Vehicle));
		TestTrue(FString::Printf(TEXT("%s: %s %d (Soll %d..%d)"), E.Template, E.Vehicle, N, E.Min, E.Max), N >= E.Min && N <= E.Max);
		if (FCString::Strcmp(E.Template, TEXT("DA_Org_PzGrenBrig")) == 0)
		{
			TestTrue(FString::Printf(TEXT("Brigade: rund 1 400 Soldaten (%d)"), Soldiers), Soldiers >= 1200 && Soldiers <= 1600);
		}
	}
	// Kraeftekatalog
	const UMilForceCatalog* Catalog = GetDefault<UMilSimSettings>()->ForceCatalog.LoadSynchronous();
	if (TestNotNull(TEXT("Kraeftekatalog"), Catalog))
	{
		TestTrue(FString::Printf(TEXT("Katalog umfangreich (%d)"), Catalog->Entries.Num()), Catalog->Entries.Num() >= 30);
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")), Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		TArray<const UMilOrgTemplate*> ForBlue, ForRed;
		Catalog->GetEntriesFor(Blue, ForBlue);
		Catalog->GetEntriesFor(Red, ForRed);
		// Beide Seiten haben dieselbe Auswahl (Benutzer 2026-10-24); die eigene Seite steht vorn
		TestEqual(TEXT("beide Seiten haben dieselbe Zahl Gliederungen"), ForBlue.Num(), ForRed.Num());
		TestEqual(TEXT("alle Katalogeintraege waehlbar"), ForBlue.Num(), Catalog->Entries.Num());
		TestTrue(TEXT("Blau kann auch rote Gliederungen nehmen"), ForBlue.ContainsByPredicate([&](const UMilOrgTemplate* T) { return T->CatalogFaction == Red; }));
		TestTrue(TEXT("Rot mit eigenen Gliederungen"), ForRed.ContainsByPredicate([&](const UMilOrgTemplate* T) { return T->GetName() == TEXT("DA_Org_RedMotSchtzBtl"); }));
		TestTrue(TEXT("die eigene Seite steht vorn"), !ForRed.IsEmpty() && ForRed[0]->CatalogFaction != Blue);
		for (const UMilOrgTemplate* T : Catalog->Entries)
		{
			TestTrue(FString::Printf(TEXT("%s: Katalogeintrag vollstaendig"), *GetNameSafe(T)), T && T->bCatalog && !T->ShortName.IsEmpty() && T->Branch.IsValid()
				&& !T->Description.IsEmpty());
		}
	}
	return true;
}

// I-M5: Panzergrenadierbrigade im Spiel erzeugen (Dauer, Umfang)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBrigadeSpawnTest, "MilSim.Game.Integration.BrigadeSpawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBrigadeSpawnTest::RunTest(const FString& Parameters)
{
	using namespace MilOrgTest;
	if (!OpenMap(*this))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const double Start = FPlatformTime::Seconds();
		const FMilOrgId Brig = C.Spawn(TEXT("DA_Org_PzGrenBrig"), FVector(-20000.f, 0.f, 0.f));
		const double Seconds = FPlatformTime::Seconds() - Start;
		const TArray<FMilUnitId> Units = C.UnitsOf(Brig);
		TArray<FMilVehicleId> Vehicles;
		C.Orgs->GetModel().CollectVehiclesRecursive(Brig, Vehicles);
		AddInfo(FString::Printf(TEXT("Brigade: %d Soldaten, %d Fahrzeuge in %.2f s erzeugt"), Units.Num(), Vehicles.Num(), Seconds));
		TestTrue(FString::Printf(TEXT("Brigade erzeugt (%d Soldaten)"), Units.Num()), Units.Num() >= 1200);
		TestTrue(FString::Printf(TEXT("Fahrzeuge (%d)"), Vehicles.Num()), Vehicles.Num() >= 250);
		TestTrue(FString::Printf(TEXT("Erzeugen unter 10 s (%.2f s)"), Seconds), Seconds < 10.0);
		C.Simulation->RunStepsImmediately(40);
		return true;
	}));
	Finish();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
