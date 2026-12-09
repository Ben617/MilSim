#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MilForceCatalog.h"
#include "MilForceSelect.h"
#include "MilOrgTemplate.h"
#include "MilUnitDefinition.h"
#include "MilVehicleDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest 2026-11-16 ("teilweise vermischen sich Staaten in den Kategorien"): keine reale Gliederung fuehrt
// Fahrzeuge, Soldaten oder Untergliederungen eines anderen Staates. Dazu eine Uebersicht aller Eintraege je Staat,
// Gattung und Groesse mit den allgemeinen (staatenlosen) Fahrzeugen: Saved/Reports/ForceCatalog.md
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilForceSelectPurityTest, "MilSim.Game.ForceSelectPurity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace MilForceSelectPurityTest
{
	struct FFindings
	{
		TSet<FString> Foreign;
		TMap<FString, int32> GenericVehicles;
		int32 GenericSoldiers = 0;
		int32 Soldiers = 0;
	};

	void Walk(const UMilOrgTemplate& Template, const FGameplayTag& Nation, int32 Factor, FFindings& Out, int32 Depth = 0)
	{
		auto Foreign = [&Nation](const FMilRealIdentity& Real) { return Real.Nation.IsValid() && Real.Nation != Nation; };
		if (Depth > 0 && Foreign(Template.Real))
		{
			Out.Foreign.Add(FString::Printf(TEXT("Gliederung %s (%s)"), *Template.GetName(), *Template.Real.Nation.ToString()));
		}
		for (const FMilOrgTemplateVehicleSlot& Slot : Template.Vehicles)
		{
			if (!Slot.Vehicle)
			{
				continue;
			}
			if (Foreign(Slot.Vehicle->Real))
			{
				Out.Foreign.Add(FString::Printf(TEXT("Fahrzeug %s (%s) in %s"), *Slot.Vehicle->GetName(), *Slot.Vehicle->Real.Nation.ToString(), *Template.GetName()));
			}
			else if (!Slot.Vehicle->Real.Nation.IsValid())
			{
				Out.GenericVehicles.FindOrAdd(Slot.Vehicle->GetName()) += Slot.Count * Factor;
			}
		}
		for (const FMilOrgTemplateUnitSlot& Slot : Template.Units)
		{
			if (!Slot.Unit)
			{
				continue;
			}
			Out.Soldiers += Factor;
			if (Foreign(Slot.Unit->Real))
			{
				Out.Foreign.Add(FString::Printf(TEXT("Soldat %s (%s) in %s"), *Slot.Unit->GetName(), *Slot.Unit->Real.Nation.ToString(), *Template.GetName()));
			}
			Out.GenericSoldiers += Slot.Unit->Real.Nation.IsValid() ? 0 : Factor;
		}
		if (Depth > 10)
		{
			return;
		}
		for (const FMilOrgTemplateChild& Child : Template.Children)
		{
			if (Child.Template)
			{
				Walk(*Child.Template, Nation, Factor * FMath::Max(1, Child.Count), Out, Depth + 1);
			}
		}
	}
}

bool FMilForceSelectPurityTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::ForceSelect;
	const UMilForceCatalog* Catalog = LoadObject<UMilForceCatalog>(nullptr, TEXT("/Game/MilSim/Data/DA_ForceCatalog.DA_ForceCatalog"));
	if (!TestNotNull(TEXT("Katalog"), Catalog))
	{
		return false;
	}
	TArray<FString> Lines;
	for (const UMilOrgTemplate* Template : Catalog->RealEntries)
	{
		if (!Template)
		{
			continue;
		}
		MilForceSelectPurityTest::FFindings Found;
		MilForceSelectPurityTest::Walk(*Template, Template->Real.Nation, 1, Found);
		FString Generic;
		for (const TPair<FString, int32>& Pair : Found.GenericVehicles)
		{
			Generic += FString::Printf(TEXT("%s%dx %s"), Generic.IsEmpty() ? TEXT("") : TEXT(", "), Pair.Value, *Pair.Key);
		}
		Lines.Add(FString::Printf(TEXT("| %s | %s | %s | %s (%s) | %d/%d | %s | %s |"), *Template->Real.Nation.ToString(),
			*Template->Branch.ToString(), *EchelonName(Template->Echelon), *Template->DisplayName.ToString(), *Template->GetName(),
			Found.GenericSoldiers, Found.Soldiers, Generic.IsEmpty() ? TEXT("-") : *Generic,
			Found.Foreign.IsEmpty() ? TEXT("-") : *FString::Join(Found.Foreign.Array(), TEXT("; "))));
		// ND-M2/NU-M1: Ersetzung durch alle Ebenen - die Gliederungen eines Staates fuehren nur seine Soldaten (auch Stab,
		// Versorgung); seit NU-M1 auch fuer USA und Russland
		if (Template->Real.Nation.IsValid() && Found.GenericSoldiers > 0)
		{
			AddError(FString::Printf(TEXT("%s: %d allgemeine Soldaten trotz Ersetzung durch alle Ebenen"), *Template->GetName(), Found.GenericSoldiers));
		}
		// NV-M3 bis NV-M5: Fuehrung, Fernmelde, EloKa, Kleindrohnen, Pioniere, Artillerieortung, Werkstatt, leichte Fahrzeuge sind in jedem Staat national (nation_replace.csv)
		if (Template->Real.Nation.IsValid())
		{
			for (const TCHAR* Role : { TEXT("DA_Vehicle_CommandTruck"), TEXT("DA_Vehicle_CommsMast"), TEXT("DA_Vehicle_Satcom"),
				TEXT("DA_Vehicle_EW"), TEXT("DA_Vehicle_SmallUAV"), TEXT("DA_Vehicle_BridgeLayer"), TEXT("DA_Vehicle_EngineerTank"),
				TEXT("DA_Vehicle_MineClearer"), TEXT("DA_Vehicle_EngineerTruck"), TEXT("DA_Vehicle_RadarTruck"),
				TEXT("DA_Vehicle_Workshop"), TEXT("DA_Vehicle_Jeep"), TEXT("DA_Vehicle_SpecialForces"), TEXT("DA_Vehicle_MLRS"),
				TEXT("DA_Vehicle_MortarCarrier"), TEXT("DA_Vehicle_ATGMCarrier"), TEXT("DA_Vehicle_FieldGun") })
			{
				// NV-M5: die Bundeswehr hat kein gezogenes Geschuetz (allgemeine Vorlage begruendet)
				if (FCString::Strcmp(Role, TEXT("DA_Vehicle_FieldGun")) == 0
					&& Template->Real.Nation == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Germany")))
				{
					continue;
				}
				if (const int32* Count = Found.GenericVehicles.Find(Role))
				{
					AddError(FString::Printf(TEXT("%s: %dx allgemeines %s (Kapitel NV)"), *Template->GetName(), *Count, Role));
				}
			}
		}
		for (const FString& Entry : Found.Foreign)
		{
			AddError(FString::Printf(TEXT("%s (%s): fremder Staat - %s"), *Template->DisplayName.ToString(), *Template->Real.Nation.ToString(), *Entry));
		}
	}
	// ND-M3: deutsche Fernspaeher (Trupp bis Kompanie) und Heeresflugabwehr bis zur Batterie im Katalog
	auto HasDeu = [Catalog](const TCHAR* Branch, const TCHAR* Echelon)
	{
		return Catalog->RealEntries.ContainsByPredicate([&](const UMilOrgTemplate* T)
		{
			return T && T->Real.Nation == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Germany"))
				&& T->Branch == FGameplayTag::RequestGameplayTag(Branch) && T->Echelon == FGameplayTag::RequestGameplayTag(Echelon);
		});
	};
	TestTrue(TEXT("DEU Fernspaehtrupp"), HasDeu(TEXT("MilSim.Branch.LongRangeRecon"), TEXT("MilSim.Echelon.Fireteam")));
	TestTrue(TEXT("DEU Fernspaehkompanie"), HasDeu(TEXT("MilSim.Branch.LongRangeRecon"), TEXT("MilSim.Echelon.Company")));
	TestTrue(TEXT("DEU Flugabwehrbatterie"), HasDeu(TEXT("MilSim.Branch.AirDefense"), TEXT("MilSim.Echelon.Company")));
	// ND-M4: Fuehrungsunterstuetzung und Basis
	TestTrue(TEXT("DEU Fernmeldekompanie"), HasDeu(TEXT("MilSim.Branch.Signals"), TEXT("MilSim.Echelon.Company")));
	TestTrue(TEXT("DEU Stabskompanie"), HasDeu(TEXT("MilSim.Branch.Command"), TEXT("MilSim.Echelon.Company")));
	TestTrue(TEXT("DEU Versorgungsbataillon"), HasDeu(TEXT("MilSim.Branch.Logistics"), TEXT("MilSim.Echelon.Battalion")));
	TestTrue(TEXT("DEU Instandsetzungskompanie"), HasDeu(TEXT("MilSim.Branch.Maintenance"), TEXT("MilSim.Echelon.Company")));
	TestTrue(TEXT("DEU Sanitaetskompanie"), HasDeu(TEXT("MilSim.Branch.Medical"), TEXT("MilSim.Echelon.Company")));
	// ND-M5: Spezialkraefte und sonstige (ABC, PsyOps, EloKa als PLATZHALTER)
	TestTrue(TEXT("DEU KSK-Kompanie"), HasDeu(TEXT("MilSim.Branch.SpecialForces"), TEXT("MilSim.Echelon.Company")));
	TestTrue(TEXT("DEU EGB-Kompanie"), HasDeu(TEXT("MilSim.Branch.EGB"), TEXT("MilSim.Echelon.Company")));
	TestTrue(TEXT("DEU ABC-Abwehrkompanie"), HasDeu(TEXT("MilSim.Branch.CBRN"), TEXT("MilSim.Echelon.Company")));
	TestTrue(TEXT("DEU PsyOps-Zug"), HasDeu(TEXT("MilSim.Branch.PsyOps"), TEXT("MilSim.Echelon.Platoon")));
	TestTrue(TEXT("DEU EloKa-Zug"), HasDeu(TEXT("MilSim.Branch.ElectronicWarfare"), TEXT("MilSim.Echelon.Platoon")));
	// NU-M3: Heer USA nach der Rollentabelle (CONCEPT_NATIONAL_USA_RUS.md §2)
	auto HasUsa = [Catalog](const TCHAR* Branch, const TCHAR* Echelon)
	{
		return Catalog->RealEntries.ContainsByPredicate([&](const UMilOrgTemplate* T)
		{
			return T && T->Real.Nation == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.USA"))
				&& T->Branch == FGameplayTag::RequestGameplayTag(Branch) && T->Echelon == FGameplayTag::RequestGameplayTag(Echelon);
		});
	};
	const TCHAR* UsaExpected[][2] = {
		{ TEXT("MilSim.Branch.Airborne"), TEXT("MilSim.Echelon.Company") }, { TEXT("MilSim.Branch.AirDefense"), TEXT("MilSim.Echelon.Company") },
		{ TEXT("MilSim.Branch.Signals"), TEXT("MilSim.Echelon.Company") }, { TEXT("MilSim.Branch.Command"), TEXT("MilSim.Echelon.Company") },
		{ TEXT("MilSim.Branch.Logistics"), TEXT("MilSim.Echelon.Battalion") }, { TEXT("MilSim.Branch.Maintenance"), TEXT("MilSim.Echelon.Company") },
		{ TEXT("MilSim.Branch.Medical"), TEXT("MilSim.Echelon.Company") }, { TEXT("MilSim.Branch.SpecialForces"), TEXT("MilSim.Echelon.Company") },
		{ TEXT("MilSim.Branch.CBRN"), TEXT("MilSim.Echelon.Company") }, { TEXT("MilSim.Branch.PsyOps"), TEXT("MilSim.Echelon.Platoon") },
		{ TEXT("MilSim.Branch.ElectronicWarfare"), TEXT("MilSim.Echelon.Platoon") }, { TEXT("MilSim.Branch.Infantry"), TEXT("MilSim.Echelon.Brigade") },
		{ TEXT("MilSim.Branch.Recon"), TEXT("MilSim.Echelon.Battalion") },
	};
	for (const auto& Expected : UsaExpected)
	{
		TestTrue(FString::Printf(TEXT("USA %s / %s"), Expected[0], Expected[1]), HasUsa(Expected[0], Expected[1]));
	}
	// NU-M4: Heer Russland nach der Rollentabelle
	auto HasRus = [Catalog](const TCHAR* Branch, const TCHAR* Echelon)
	{
		return Catalog->RealEntries.ContainsByPredicate([&](const UMilOrgTemplate* T)
		{
			return T && T->Real.Nation == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Russia"))
				&& T->Branch == FGameplayTag::RequestGameplayTag(Branch) && T->Echelon == FGameplayTag::RequestGameplayTag(Echelon);
		});
	};
	const TCHAR* RusExpected[][2] = {
		{ TEXT("MilSim.Branch.Airborne"), TEXT("MilSim.Echelon.Regiment") }, { TEXT("MilSim.Branch.AirDefense"), TEXT("MilSim.Echelon.Company") },
		{ TEXT("MilSim.Branch.Signals"), TEXT("MilSim.Echelon.Company") }, { TEXT("MilSim.Branch.Command"), TEXT("MilSim.Echelon.Company") },
		{ TEXT("MilSim.Branch.Logistics"), TEXT("MilSim.Echelon.Battalion") }, { TEXT("MilSim.Branch.Maintenance"), TEXT("MilSim.Echelon.Company") },
		{ TEXT("MilSim.Branch.Medical"), TEXT("MilSim.Echelon.Company") }, { TEXT("MilSim.Branch.SpecialForces"), TEXT("MilSim.Echelon.Company") },
		{ TEXT("MilSim.Branch.CBRN"), TEXT("MilSim.Echelon.Company") }, { TEXT("MilSim.Branch.PsyOps"), TEXT("MilSim.Echelon.Platoon") },
		{ TEXT("MilSim.Branch.ElectronicWarfare"), TEXT("MilSim.Echelon.Platoon") }, { TEXT("MilSim.Branch.Recon"), TEXT("MilSim.Echelon.Battalion") },
	};
	for (const auto& Expected : RusExpected)
	{
		TestTrue(FString::Printf(TEXT("RUS %s / %s"), Expected[0], Expected[1]), HasRus(Expected[0], Expected[1]));
	}
	// NU-M5: Marine beider Staaten, Marine Corps als eigene Teilstreitkraft
	TestTrue(TEXT("USA Zerstoerer"), HasUsa(TEXT("MilSim.Branch.Destroyer"), TEXT("MilSim.Echelon.Fireteam")));
	TestTrue(TEXT("USA Fregatte"), HasUsa(TEXT("MilSim.Branch.Frigate"), TEXT("MilSim.Echelon.Fireteam")));
	TestTrue(TEXT("USA Zerstoerergeschwader"), HasUsa(TEXT("MilSim.Branch.Flotilla"), TEXT("MilSim.Echelon.Regiment")));
	TestTrue(TEXT("USA Marine Infantry Battalion"), HasUsa(TEXT("MilSim.Branch.MarineInfantry"), TEXT("MilSim.Echelon.Battalion")));
	TestTrue(TEXT("RUS Fregatte"), HasRus(TEXT("MilSim.Branch.Frigate"), TEXT("MilSim.Echelon.Fireteam")));
	TestTrue(TEXT("RUS Korvette"), HasRus(TEXT("MilSim.Branch.Corvette"), TEXT("MilSim.Echelon.Fireteam")));
	TestTrue(TEXT("RUS Flottille"), HasRus(TEXT("MilSim.Branch.Flotilla"), TEXT("MilSim.Echelon.Regiment")));
	TestTrue(TEXT("RUS Marineinfanteriebataillon"), HasRus(TEXT("MilSim.Branch.NavalInfantry"), TEXT("MilSim.Echelon.Battalion")));
	// NU-M6: Luftwaffe beider Staaten (Staffeln mit Luftvorrat), Security Forces
	for (const TCHAR* Branch : { TEXT("MilSim.Branch.Fighter"), TEXT("MilSim.Branch.Bomber"), TEXT("MilSim.Branch.GroundAttack") })
	{
		TestTrue(FString::Printf(TEXT("USA Staffel %s"), Branch), HasUsa(Branch, TEXT("MilSim.Echelon.Company")));
		TestTrue(FString::Printf(TEXT("RUS Staffel %s"), Branch), HasRus(Branch, TEXT("MilSim.Echelon.Company")));
	}
	TestTrue(TEXT("USA Security Forces"), HasUsa(TEXT("MilSim.Branch.AirBaseDefense"), TEXT("MilSim.Echelon.Company")));
	for (const UMilOrgTemplate* T : Catalog->RealEntries)
	{
		if (T && T->Branch == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Branch.MarineInfantry")))
		{
			TestEqual(FString::Printf(TEXT("%s im Reiter Marine Corps"), *T->GetName()), ServiceOf(*T),
				FGameplayTag::RequestGameplayTag(TEXT("MilSim.Service.MarineCorps")));
		}
	}
	// NV-M6: fehlende Gliederungen - Panzerbrigade, Luftlandebataillon/-brigade, Panzerregiment, Kampfhubschrauberstaffel
	auto HasNation = [Catalog](const TCHAR* Nation, const TCHAR* Branch, const TCHAR* Echelon)
	{
		return Catalog->RealEntries.ContainsByPredicate([&](const UMilOrgTemplate* T)
		{
			return T && T->Real.Nation == FGameplayTag::RequestGameplayTag(Nation)
				&& T->Branch == FGameplayTag::RequestGameplayTag(Branch) && T->Echelon == FGameplayTag::RequestGameplayTag(Echelon);
		});
	};
	const TCHAR* Nv6Expected[][3] = {
		{ TEXT("MilSim.Nation.USA"), TEXT("MilSim.Branch.Armor"), TEXT("MilSim.Echelon.Brigade") },
		{ TEXT("MilSim.Nation.UnitedKingdom"), TEXT("MilSim.Branch.Armor"), TEXT("MilSim.Echelon.Brigade") },
		{ TEXT("MilSim.Nation.China"), TEXT("MilSim.Branch.Armor"), TEXT("MilSim.Echelon.Brigade") },
		{ TEXT("MilSim.Nation.France"), TEXT("MilSim.Branch.Armor"), TEXT("MilSim.Echelon.Brigade") },
		{ TEXT("MilSim.Nation.Russia"), TEXT("MilSim.Branch.Armor"), TEXT("MilSim.Echelon.Regiment") },
		{ TEXT("MilSim.Nation.Russia"), TEXT("MilSim.Branch.Airborne"), TEXT("MilSim.Echelon.Battalion") },
		{ TEXT("MilSim.Nation.Russia"), TEXT("MilSim.Branch.AirForceAviation"), TEXT("MilSim.Echelon.Company") },
		{ TEXT("MilSim.Nation.Germany"), TEXT("MilSim.Branch.Aviation"), TEXT("MilSim.Echelon.Company") },
	};
	for (const auto& Expected : Nv6Expected)
	{
		TestTrue(FString::Printf(TEXT("NV-M6 %s %s / %s"), Expected[0], Expected[1], Expected[2]), HasNation(Expected[0], Expected[1], Expected[2]));
	}
	for (const TCHAR* Nation : { TEXT("MilSim.Nation.USA"), TEXT("MilSim.Nation.UnitedKingdom"), TEXT("MilSim.Nation.China"), TEXT("MilSim.Nation.France") })
	{
		TestTrue(FString::Printf(TEXT("NV-M6 %s Luftlandebataillon"), Nation), HasNation(Nation, TEXT("MilSim.Branch.Airborne"), TEXT("MilSim.Echelon.Battalion")));
		TestTrue(FString::Printf(TEXT("NV-M6 %s Luftlandebrigade"), Nation), HasNation(Nation, TEXT("MilSim.Branch.Airborne"), TEXT("MilSim.Echelon.Brigade")));
		TestTrue(FString::Printf(TEXT("NV-M6 %s Kampfhubschrauberstaffel"), Nation), HasNation(Nation, TEXT("MilSim.Branch.Aviation"), TEXT("MilSim.Echelon.Company")));
	}
	// Kapitel NP: Ukraine und Polen vollstaendig - Kampftruppen bis zur Brigade, Flugabwehr kurz bis lang, Heeresflieger, Luftwaffe
	for (const TCHAR* Nation : { TEXT("MilSim.Nation.Ukraine"), TEXT("MilSim.Nation.Poland") })
	{
		const TCHAR* NpExpected[][2] = {
			{ TEXT("MilSim.Branch.Armor"), TEXT("MilSim.Echelon.Brigade") }, { TEXT("MilSim.Branch.Mechanized"), TEXT("MilSim.Echelon.Brigade") },
			{ TEXT("MilSim.Branch.Infantry"), TEXT("MilSim.Echelon.Brigade") }, { TEXT("MilSim.Branch.Airborne"), TEXT("MilSim.Echelon.Brigade") },
			{ TEXT("MilSim.Branch.Artillery"), TEXT("MilSim.Echelon.Battalion") }, { TEXT("MilSim.Branch.Recon"), TEXT("MilSim.Echelon.Battalion") },
			{ TEXT("MilSim.Branch.Engineer"), TEXT("MilSim.Echelon.Battalion") }, { TEXT("MilSim.Branch.AirDefense"), TEXT("MilSim.Echelon.Battalion") },
			{ TEXT("MilSim.Branch.AirForceAirDefense"), TEXT("MilSim.Echelon.Battalion") }, { TEXT("MilSim.Branch.Aviation"), TEXT("MilSim.Echelon.Company") },
			{ TEXT("MilSim.Branch.Fighter"), TEXT("MilSim.Echelon.Company") }, { TEXT("MilSim.Branch.GroundAttack"), TEXT("MilSim.Echelon.Company") },
			{ TEXT("MilSim.Branch.Logistics"), TEXT("MilSim.Echelon.Battalion") }, { TEXT("MilSim.Branch.SpecialForces"), TEXT("MilSim.Echelon.Company") },
		};
		for (const auto& Expected : NpExpected)
		{
			TestTrue(FString::Printf(TEXT("NP %s %s / %s"), Nation, Expected[0], Expected[1]), HasNation(Nation, Expected[0], Expected[1]));
		}
	}
	TestTrue(TEXT("NP UKR Marineinfanteriebataillon"), HasNation(TEXT("MilSim.Nation.Ukraine"), TEXT("MilSim.Branch.MarineInfantry"), TEXT("MilSim.Echelon.Battalion")));
	TestTrue(TEXT("NP POL Fregatte"), HasNation(TEXT("MilSim.Nation.Poland"), TEXT("MilSim.Branch.Frigate"), TEXT("MilSim.Echelon.Fireteam")));
	Lines.Sort();
	Lines.Insert(TEXT("| Staat | Gattung | Groesse | Eintrag | allg. Soldaten | allg. Fahrzeuge | fremd |\n|---|---|---|---|---|---|---|"), 0);
	Lines.Insert(TEXT("# Kraeftekatalog je Staat (MilSim.Game.ForceSelectPurity)\n"), 0);
	// Allgemeine Vorlagen: unmittelbarer Inhalt (Grundlage fuer die Ersetzung in organizations.csv)
	Lines.Add(TEXT("\n## Allgemeine Vorlagen (unmittelbarer Inhalt)\n\n| Gattung | Groesse | Vorlage | Soldaten | Fahrzeuge | Untergliederungen |\n|---|---|---|---|---|---|"));
	TArray<FString> GenericLines;
	// alle erreichbaren allgemeinen Vorlagen (auch Gruppen und Trupps, die nicht selbst im Katalog stehen)
	TArray<const UMilOrgTemplate*> All;
	for (const UMilOrgTemplate* Template : Catalog->Entries)
	{
		All.AddUnique(Template);
	}
	for (int32 k = 0; k < All.Num(); ++k)
	{
		for (const FMilOrgTemplateChild& Child : All[k] ? All[k]->Children : TArray<FMilOrgTemplateChild>())
		{
			if (Child.Template && !Child.Template->Real.Nation.IsValid())
			{
				All.AddUnique(Child.Template);
			}
		}
	}
	for (const UMilOrgTemplate* Template : All)
	{
		if (!Template)
		{
			continue;
		}
		TMap<FString, int32> Units, Vehicles, Children;
		for (const FMilOrgTemplateUnitSlot& Slot : Template->Units)
		{
			Units.FindOrAdd(Slot.Unit ? Slot.Unit->GetName() : TEXT("?"))++;
		}
		for (const FMilOrgTemplateVehicleSlot& Slot : Template->Vehicles)
		{
			Vehicles.FindOrAdd(Slot.Vehicle ? Slot.Vehicle->GetName() : TEXT("?")) += Slot.Count;
		}
		for (const FMilOrgTemplateChild& Child : Template->Children)
		{
			Children.FindOrAdd(Child.Template ? Child.Template->GetName() : TEXT("?")) += Child.Count;
		}
		auto Join = [](const TMap<FString, int32>& Map)
		{
			FString Out;
			for (const TPair<FString, int32>& Pair : Map)
			{
				Out += FString::Printf(TEXT("%s%dx %s"), Out.IsEmpty() ? TEXT("") : TEXT(", "), Pair.Value, *Pair.Key);
			}
			return Out.IsEmpty() ? FString(TEXT("-")) : Out;
		};
		GenericLines.Add(FString::Printf(TEXT("| %s | %s | %s | %s | %s | %s |"), *Template->Branch.ToString(), *EchelonName(Template->Echelon),
			*Template->GetName(), *Join(Units), *Join(Vehicles), *Join(Children)));
	}
	GenericLines.Sort();
	Lines.Append(GenericLines);
	const FString Path = FPaths::ProjectSavedDir() / TEXT("Reports") / TEXT("ForceCatalog.md");
	FFileHelper::SaveStringToFile(FString::Join(Lines, TEXT("\n")), *Path);
	AddInfo(FString::Printf(TEXT("Uebersicht: %s (%d Eintraege)"), *Path, Lines.Num() - 2));
	return true;
}

#endif
