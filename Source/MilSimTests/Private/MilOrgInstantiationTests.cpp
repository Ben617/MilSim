#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "UObject/Package.h"
#include "MilEchelonDefinition.h"
#include "MilOrgInstantiation.h"
#include "MilOrganizationModel.h"
#include "MilOrgTemplate.h"
#include "MilUnitDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilInstTest
{
	static FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name), true); }

	static UMilOrgTemplate* MakeTemplate(const TCHAR* Name, const TCHAR* Echelon)
	{
		UMilOrgTemplate* T = NewObject<UMilOrgTemplate>(GetTransientPackage(), FName(Name));
		T->Echelon = Tag(Echelon);
		T->DisplayName = FText::FromString(Name);
		return T;
	}

	static UMilEchelonDefinition* MakeEchelon(const TCHAR* Echelon, const TCHAR* Child)
	{
		UMilEchelonDefinition* E = NewObject<UMilEchelonDefinition>(GetTransientPackage());
		E->EchelonTag = Tag(Echelon);
		if (Child)
		{
			E->AllowedChildEchelons.AddTag(Tag(Child));
		}
		return E;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgInstantiateTest, "MilSim.Core.Organization.InstantiateTemplate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgInstantiateTest::RunTest(const FString& Parameters)
{
	using namespace MilInstTest;

	UMilUnitDefinition* Rifleman = NewObject<UMilUnitDefinition>(GetTransientPackage(), TEXT("TestRifleman"));
	const FGameplayTag Leader = Tag(TEXT("MilSim.Role.Leader"));
	const FGameplayTag RifleRole = Tag(TEXT("MilSim.Role.Rifleman"));

	// Trupp: 1 Truppfuehrer + 3 Schuetzen
	UMilOrgTemplate* Fireteam = MakeTemplate(TEXT("Trupp"), TEXT("MilSim.Echelon.Fireteam"));
	Fireteam->Units.Add({ Rifleman, Leader, 1, true });
	Fireteam->Units.Add({ Rifleman, RifleRole, 3, false });

	// Gruppe: Gruppenfuehrer + 2 Trupps
	UMilOrgTemplate* Squad = MakeTemplate(TEXT("Gruppe"), TEXT("MilSim.Echelon.Squad"));
	Squad->Units.Add({ Rifleman, Leader, 1, true });
	Squad->Children.Add({ Fireteam, 2 });

	// Zug: Zugfuehrer + 3 Gruppen
	UMilOrgTemplate* Platoon = MakeTemplate(TEXT("Zug"), TEXT("MilSim.Echelon.Platoon"));
	Platoon->Units.Add({ Rifleman, Leader, 1, true });
	Platoon->Children.Add({ Squad, 3 });

	const UMilEchelonDefinition* Echelons[] = {
		MakeEchelon(TEXT("MilSim.Echelon.Platoon"), TEXT("MilSim.Echelon.Squad")),
		MakeEchelon(TEXT("MilSim.Echelon.Squad"), TEXT("MilSim.Echelon.Fireteam")),
		MakeEchelon(TEXT("MilSim.Echelon.Fireteam"), nullptr),
	};

	FMilOrganizationModel Model;
	Model.SetEchelonRules(UMilEchelonDefinition::BuildRules(Echelons));

	FMilIdAllocator UnitIds;
	TArray<FGameplayTag> CreatedRoles;
	MilSim::FOrgInstantiationParams Params;
	Params.Faction = Tag(TEXT("MilSim.Faction.Blue"));

	const FMilOrgId Root = MilSim::InstantiateOrgTemplate(*Platoon, Model, Params,
		[&](const UMilUnitDefinition& Def, const FGameplayTag& Role, FMilOrgId Org)
		{
			CreatedRoles.Add(Role);
			return UnitIds.Allocate<FMilUnitId>();
		});

	if (!TestTrue(TEXT("Wurzel angelegt"), Root.IsValid())) return false;

	// 1 Zug + 3 Gruppen + 6 Trupps = 10; Einheiten: 1 + 3*(1 + 2*4) = 28
	TestEqual(TEXT("Anzahl Organisationen"), Model.NumOrgs(), 10);
	TestEqual(TEXT("Anzahl erzeugter Einheiten"), CreatedRoles.Num(), 28);

	TArray<FMilUnitId> AllUnits;
	Model.CollectUnitsRecursive(Root, AllUnits);
	TestEqual(TEXT("Alle Einheiten im Zug"), AllUnits.Num(), 28);

	const FMilOrgNode* RootNode = Model.FindOrg(Root);
	TestEqual(TEXT("Name der Wurzel"), RootNode->Name, FString(TEXT("Zug")));
	TestTrue(TEXT("Zugfuehrer gesetzt"), RootNode->Commander.IsValid());
	TestEqual(TEXT("Zugfuehrer direkt im Zug"), Model.GetOrgOfUnit(RootNode->Commander), Root);

	const FMilOrgNode* Sq2 = Model.FindOrg(RootNode->Children[1]);
	TestEqual(TEXT("Name Unterverband"), Sq2->Name, FString(TEXT("2. Gruppe")));
	TestEqual(TEXT("Fraktion vererbt"), Model.FindOrg(Sq2->Children[0])->Faction, Params.Faction);
	TestEqual(TEXT("Truppfuehrer gesetzt"), Model.FindOrg(Sq2->Children[0])->Commander.IsValid(), true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgInstantiateInvalidTest, "MilSim.Core.Organization.InstantiateInvalidTemplate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgInstantiateInvalidTest::RunTest(const FString& Parameters)
{
	using namespace MilInstTest;

	// Zyklisches Template: Gruppe enthaelt sich selbst
	UMilOrgTemplate* Cyclic = MakeTemplate(TEXT("Zyklisch"), TEXT("MilSim.Echelon.Squad"));
	Cyclic->Children.Add({ Cyclic, 1 });

	FMilOrganizationModel Model;
	MilSim::FOrgInstantiationParams Params;
	Params.MaxDepth = 3;

	AddExpectedMessage(TEXT("maximale Tiefe"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1);
	const FMilOrgId Root = MilSim::InstantiateOrgTemplate(*Cyclic, Model, Params,
		[](const UMilUnitDefinition&, const FGameplayTag&, FMilOrgId) { return FMilUnitId(); });
	TestFalse(TEXT("Zyklus liefert ungueltige Wurzel"), Root.IsValid());
	TestEqual(TEXT("Tiefe begrenzt (0..3)"), Model.NumOrgs(), 4);

	// Ebenenregel verletzt: Trupp-Template enthaelt einen Zug
	FMilEchelonRules Rules;
	Rules.AllowedChildren.Add(Tag(TEXT("MilSim.Echelon.Fireteam")), FGameplayTagContainer());
	FMilOrganizationModel StrictModel;
	StrictModel.SetEchelonRules(Rules);

	UMilOrgTemplate* Fireteam = MakeTemplate(TEXT("Trupp"), TEXT("MilSim.Echelon.Fireteam"));
	Fireteam->Children.Add({ MakeTemplate(TEXT("Zug"), TEXT("MilSim.Echelon.Platoon")), 1 });

	AddExpectedMessage(TEXT("EchelonNotAllowed"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1);
	const FMilOrgId Root2 = MilSim::InstantiateOrgTemplate(*Fireteam, StrictModel, MilSim::FOrgInstantiationParams(),
		[](const UMilUnitDefinition&, const FGameplayTag&, FMilOrgId) { return FMilUnitId(); });
	TestFalse(TEXT("Regelverstoss liefert ungueltige Wurzel"), Root2.IsValid());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
