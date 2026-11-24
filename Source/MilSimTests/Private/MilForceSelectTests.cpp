#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "MilForceCatalog.h"
#include "MilForceSelect.h"
#include "MilOrgTemplate.h"
#include "MilRealData.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilForceSelectTest
{
	FGameplayTag T(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	// Eintraege des Kraeftekatalogs wie im Menue: allgemeine Gliederungen ohne Staat, reale mit ihrem Staat
	void CatalogEntries(TArray<MilSim::ForceSelect::FEntry>& Out)
	{
		const UMilForceCatalog* Catalog = LoadObject<UMilForceCatalog>(nullptr, TEXT("/Game/MilSim/Data/DA_ForceCatalog.DA_ForceCatalog"));
		if (!Catalog)
		{
			return;
		}
		auto Add = [&Out](const UMilOrgTemplate* Template, bool bReal)
		{
			if (!Template)
			{
				return;
			}
			MilSim::ForceSelect::FEntry& Entry = Out.AddDefaulted_GetRef();
			Entry.Key = Template->GetPathName();
			Entry.Label = Template->DisplayName.ToString();
			Entry.Nation = bReal ? Template->Real.Nation : FGameplayTag();
			Entry.Branch = Template->Branch;
			Entry.Echelon = Template->Echelon;
			Entry.Service = MilSim::ForceSelect::ServiceOf(*Template);
		};
		for (const UMilOrgTemplate* Template : Catalog->Entries)
		{
			Add(Template, false);
		}
		for (const UMilOrgTemplate* Template : Catalog->RealEntries)
		{
			Add(Template, true);
		}
	}
}

// EA-M1: Gattungstabelle (Data/Real/branches.csv) gelesen und geprueft; unzulaessige Groesse abgewiesen (keine
// Fernmelde-Division); jede Gliederung des Katalogs hat ein Fenster (Teilstreitkraft) und passt in die Tabelle.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilForceSelectTableTest, "MilSim.Core.ForceSelect.Table",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilForceSelectTableTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::ForceSelect;
	using MilForceSelectTest::T;
	TArray<FString> Errors;
	const FBranchTable& Table = GetBranchTable(&Errors);
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	TestTrue(TEXT("Tabelle hat Zeilen"), Table.Rows.Num() >= 40);
	const FGameplayTag DEU = T(TEXT("MilSim.Nation.Germany")), RUS = T(TEXT("MilSim.Nation.Russia")), USA = T(TEXT("MilSim.Nation.USA"));
	TestTrue(TEXT("DEU Panzertruppe: Kompanie"), Table.Allows(DEU, T(TEXT("MilSim.Branch.Armor")), T(TEXT("MilSim.Echelon.Company"))));
	// ND-M1 (Vorgabe des Benutzers 2026-11-19): Panzertruppe bis Brigade, Aufklaerer bis Kompanie
	TestTrue(TEXT("DEU Panzertruppe: Brigade"), Table.Allows(DEU, T(TEXT("MilSim.Branch.Armor")), T(TEXT("MilSim.Echelon.Brigade"))));
	TestFalse(TEXT("DEU Panzertruppe: keine Division"), Table.Allows(DEU, T(TEXT("MilSim.Branch.Armor")), T(TEXT("MilSim.Echelon.Division"))));
	TestFalse(TEXT("DEU Aufklaerer: kein Bataillon"), Table.Allows(DEU, T(TEXT("MilSim.Branch.Recon")), T(TEXT("MilSim.Echelon.Battalion"))));
	// Rollen: jede Zeile hat eine; DEU nach der Tabelle des Benutzers
	TestFalse(TEXT("jede Zeile mit Rolle"), Table.Rows.ContainsByPredicate([](const FBranchRow& R) { return R.Role.IsEmpty(); }));
	const FBranchRow* DeArmor = Table.Find(DEU, T(TEXT("MilSim.Branch.Armor")));
	TestTrue(TEXT("DEU Panzertruppe: Kampftruppen"), DeArmor && DeArmor->Role == TEXT("Kampftruppen"));
	const FBranchRow* DeKsk = Table.Find(DEU, T(TEXT("MilSim.Branch.SpecialForces")));
	TestTrue(TEXT("DEU KSK: Spezialkraefte"), DeKsk && DeKsk->Role == TEXT("Spezialkraefte"));
	const FBranchRow* DeSeeBtl = Table.Find(DEU, T(TEXT("MilSim.Branch.NavalInfantry")));
	TestTrue(TEXT("DEU Seebataillon: Marine, Infanterie"), DeSeeBtl && DeSeeBtl->Service == T(TEXT("MilSim.Service.Navy")) && DeSeeBtl->Role == TEXT("Infanterie"));
	const FBranchRow* DeTornado = Table.Find(DEU, T(TEXT("MilSim.Branch.Bomber")));
	TestTrue(TEXT("DEU Bomber: Luftwaffe"), DeTornado && DeTornado->Service == T(TEXT("MilSim.Service.AirForce")));
	TestEqual(TEXT("Rollenanzeige mit Umlaut"), RoleName(TEXT("Kampfunterstuetzer")), FString(TEXT("Kampfunterst\u00FCtzer")));
	TestFalse(TEXT("DEU Fernmelder: keine Division"), Table.Allows(DEU, T(TEXT("MilSim.Branch.Signals")), T(TEXT("MilSim.Echelon.Division"))));
	TestFalse(TEXT("DEU Panzertruppe: kein Regiment"), Table.Allows(DEU, T(TEXT("MilSim.Branch.Armor")), T(TEXT("MilSim.Echelon.Regiment"))));
	TestTrue(TEXT("RUS Panzertruppen: Regiment"), Table.Allows(RUS, T(TEXT("MilSim.Branch.Armor")), T(TEXT("MilSim.Echelon.Regiment"))));
	TestTrue(TEXT("RUS Luftlande (VDV)"), Table.Find(RUS, T(TEXT("MilSim.Branch.Airborne"))) != nullptr);
	// NU-M1 (Vorschlag CONCEPT_NATIONAL_USA_RUS.md §2, freigegeben 2026-11-24)
	TestTrue(TEXT("USA Airborne bis Brigade"), Table.Allows(USA, T(TEXT("MilSim.Branch.Airborne")), T(TEXT("MilSim.Echelon.Brigade"))));
	TestTrue(TEXT("USA Kavallerie bis Squadron (Bataillon)"), Table.Allows(USA, T(TEXT("MilSim.Branch.Recon")), T(TEXT("MilSim.Echelon.Battalion"))));
	TestFalse(TEXT("USA Panzertruppe: keine Division"), Table.Allows(USA, T(TEXT("MilSim.Branch.Armor")), T(TEXT("MilSim.Echelon.Division"))));
	const FBranchRow* UsMarines = Table.Find(USA, T(TEXT("MilSim.Branch.MarineInfantry")));
	TestTrue(TEXT("USA Marine Corps als eigene Teilstreitkraft"), UsMarines && UsMarines->Service == T(TEXT("MilSim.Service.MarineCorps")));
	TestTrue(TEXT("Marine Corps ist ein Reiter"), AllServices().Contains(T(TEXT("MilSim.Service.MarineCorps"))));
	TestEqual(TEXT("Weltraum bleibt der letzte Reiter"), AllServices().Last(), T(TEXT("MilSim.Service.Space")));
	TestEqual(TEXT("Marine Corps im Fenster Land"), WindowOfService(T(TEXT("MilSim.Service.MarineCorps"))), 0);
	TestEqual(TEXT("Weltraum im Fenster 3"), WindowOfService(T(TEXT("MilSim.Service.Space"))), 3);
	TestTrue(TEXT("USA Zerstoerer bei der Marine"), Table.Find(USA, T(TEXT("MilSim.Branch.Destroyer"))) != nullptr);
	TestTrue(TEXT("RUS Marineinfanterie"), Table.Find(RUS, T(TEXT("MilSim.Branch.NavalInfantry"))) != nullptr);
	TestTrue(TEXT("RUS Speznas bis Kompanie"), Table.Allows(RUS, T(TEXT("MilSim.Branch.SpecialForces")), T(TEXT("MilSim.Echelon.Company"))));
	const FBranchRow* RuHeli = Table.Find(RUS, T(TEXT("MilSim.Branch.AirForceAviation")));
	TestTrue(TEXT("RUS Hubschrauber bei den Luft- und Weltraumkraeften"), RuHeli && RuHeli->Service == T(TEXT("MilSim.Service.AirForce")));
	TestEqual(TEXT("Hubschraubergattung der VKS -> Luftwaffe"), ServiceOfBranch(T(TEXT("MilSim.Branch.AirForceAviation"))), T(TEXT("MilSim.Service.AirForce")));
	TestTrue(TEXT("Groessenfolge: Bataillon < Regiment < Brigade"),
		EchelonOrder(T(TEXT("MilSim.Echelon.Battalion"))) < EchelonOrder(T(TEXT("MilSim.Echelon.Regiment")))
		&& EchelonOrder(T(TEXT("MilSim.Echelon.Regiment"))) < EchelonOrder(T(TEXT("MilSim.Echelon.Brigade"))));

	// Fehlerhafte Tabelle: unbekannte Groesse, doppelte Zeile, unbekannter Staat werden gemeldet
	FBranchTable Bad;
	TArray<FString> BadErrors;
	const bool bOk = ParseBranchTable(TEXT("nation,service,branch,name,native,echelons,order,source\n")
		TEXT("MilSim.Nation.Germany,Army,Armor,A,,Platoon;Korps,1,x\n")
		TEXT("MilSim.Nation.Germany,Army,Armor,B,,Platoon,2,x\n")
		TEXT("MilSim.Nation.Atlantis,Army,Armor,C,,Platoon,3,x\n"), Bad, BadErrors);
	TestFalse(TEXT("fehlerhafte Tabelle erkannt"), bOk);
	TestEqual(TEXT("drei Meldungen"), BadErrors.Num(), 3);
	TestEqual(TEXT("eine gueltige Zeile"), Bad.Rows.Num(), 1);

	// Katalog: jede Gliederung hat ein Fenster, und Gattung/Groesse passen zur Tabelle
	TArray<FEntry> Entries;
	MilForceSelectTest::CatalogEntries(Entries);
	TestTrue(TEXT("Katalog geladen"), Entries.Num() > 30);
	int32 Windows[4] = { 0, 0, 0, 0 };
	for (const FEntry& Entry : Entries)
	{
		TestTrue(*FString::Printf(TEXT("%s hat ein Fenster"), *Entry.Label), AllServices().Contains(Entry.Service));
		Windows[WindowOfService(Entry.Service)]++;
	}
	AddInfo(FString::Printf(TEXT("EA-M1: %d Eintraege - Land %d, Luft %d, See %d, Weltraum %d"), Entries.Num(), Windows[0], Windows[1], Windows[2], Windows[3]));
	TestTrue(TEXT("Luft-Eintraege vorhanden (Hubschrauber)"), Windows[1] > 0);
	TArray<FString> Problems;
	CheckEntries(Table, Entries, Problems);
	for (const FString& Problem : Problems)
	{
		AddError(TEXT("Katalog passt nicht zur Gattungstabelle: ") + Problem);
	}
	return true;
}

// EA-M2: Auswahl-Logik mit einem Testkatalog - nur zulaessige Kombinationen, Reihenfolge, Ausgrauen, benutzerdefiniert
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilForceSelectLogicTest, "MilSim.Core.ForceSelect.Logic",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilForceSelectLogicTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::ForceSelect;
	using MilForceSelectTest::T;
	FBranchTable Table;
	TArray<FString> Errors;
	TestTrue(TEXT("Testtabelle"), ParseBranchTable(TEXT("nation,service,branch,name,native,echelons,order,source\n")
		TEXT("*,Army,Armor,Panzer allgemein,,Platoon;Company;Battalion,10,x\n")
		TEXT("MilSim.Nation.Germany,Army,Signals,Fernmeldetruppe,,Platoon;Company;Battalion,90,x\n")
		TEXT("MilSim.Nation.Germany,Army,Armor,Panzertruppe,,Platoon;Company;Battalion;Brigade;Division,10,x\n")
		TEXT("MilSim.Nation.Germany,AirForce,CombatAviation,Fliegende Verbaende,,Platoon,10,x\n"), Table, Errors));
	const FGameplayTag DEU = T(TEXT("MilSim.Nation.Germany")), USA = T(TEXT("MilSim.Nation.USA"));
	const FGameplayTag Armor = T(TEXT("MilSim.Branch.Armor")), Signals = T(TEXT("MilSim.Branch.Signals"));
	const FGameplayTag Platoon = T(TEXT("MilSim.Echelon.Platoon")), Company = T(TEXT("MilSim.Echelon.Company")),
		Brigade = T(TEXT("MilSim.Echelon.Brigade")), Division = T(TEXT("MilSim.Echelon.Division"));
	auto Make = [](const TCHAR* Label, const FGameplayTag& Nation, const FGameplayTag& Branch, const FGameplayTag& Echelon, bool bCustom = false)
	{
		FEntry Entry;
		Entry.Key = Label;
		Entry.Label = Label;
		Entry.Nation = Nation;
		Entry.Branch = Branch;
		Entry.Echelon = Echelon;
		Entry.bCustom = bCustom;
		return Entry;
	};
	const TArray<FEntry> Entries = {
		Make(TEXT("PzZg Leopard"), DEU, Armor, Platoon),
		Make(TEXT("PzKp Leopard"), DEU, Armor, Company),
		Make(TEXT("Armor Platoon Abrams"), USA, Armor, Platoon),
		Make(TEXT("Panzerzug allgemein"), FGameplayTag(), Armor, Platoon),
		Make(TEXT("Aaa eigener Zug"), FGameplayTag(), Armor, Platoon, true),
		Make(TEXT("FmZg"), DEU, Signals, Platoon),
	};
	// Teilstreitkraefte: DEU hat Heer und Luftwaffe, keine Marine; Weltraum immer
	TArray<FGameplayTag> Services;
	MilSim::ForceSelect::Services(Table, DEU, Services);
	TestEqual(TEXT("DEU: Heer, Luftwaffe, Weltraum"), Services.Num(), 3);
	TestFalse(TEXT("DEU ohne Marine (Testtabelle)"), Services.Contains(T(TEXT("MilSim.Service.Navy"))));
	TestTrue(TEXT("Weltraum immer"), Services.Contains(T(TEXT("MilSim.Service.Space"))));
	// Gattungen nach Reihenfolge
	TArray<const FBranchRow*> Rows;
	Branches(Table, DEU, T(TEXT("MilSim.Service.Army")), Rows);
	TestTrue(TEXT("DEU Heer: Panzer vor Fernmelde"), Rows.Num() == 2 && Rows[0]->Branch == Armor && Rows[1]->Branch == Signals);
	// Groessen: nur zulaessige; Division ausgegraut; Brigade ohne Gliederung
	TArray<FEchelonChoice> Choices;
	Echelons(Table, DEU, Armor, Entries, { Division }, Choices);
	TestEqual(TEXT("DEU Panzer: 5 Groessen"), Choices.Num(), 5);
	auto StateOf = [&Choices](const FGameplayTag& Echelon)
	{
		const FEchelonChoice* Found = Choices.FindByPredicate([&](const FEchelonChoice& C) { return C.Echelon == Echelon; });
		return Found ? Found->State : EEchelonState::NoOrganization;
	};
	TestTrue(TEXT("Zug vorhanden"), StateOf(Platoon) == EEchelonState::Available);
	TestTrue(TEXT("Brigade ohne Gliederung"), StateOf(Brigade) == EEchelonState::NoOrganization);
	TestTrue(TEXT("Division ausgegraut"), StateOf(Division) == EEchelonState::Disabled);
	Echelons(Table, DEU, Signals, Entries, { Division }, Choices);
	TestFalse(TEXT("keine Fernmelde-Division angeboten"), Choices.ContainsByPredicate([&](const FEchelonChoice& C) { return C.Echelon == Division; }));
	// Eintraege: nur der Staat; USA ohne Tabellenzeile bekommt keine Gattung
	TArray<int32> Found;
	EntriesFor(DEU, Armor, Platoon, Entries, Found);
	TestTrue(TEXT("DEU Panzerzug: nur der deutsche"), Found.Num() == 1 && Entries[Found[0]].Label == TEXT("PzZg Leopard"));
	Branches(Table, USA, T(TEXT("MilSim.Service.Army")), Rows);
	TestEqual(TEXT("USA ohne Zeilen: keine Gattung"), Rows.Num(), 0);
	// Benutzerdefiniert: allgemeine und eigene, Katalog zuerst
	EntriesFor(FGameplayTag(), Armor, Platoon, Entries, Found);
	TestTrue(TEXT("benutzerdefiniert: allgemein vor eigen"), Found.Num() == 2 && !Entries[Found[0]].bCustom && Entries[Found[1]].bCustom);
	return true;
}

#endif
