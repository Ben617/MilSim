#include "MilForceSelect.h"
#include "MilOrgTemplate.h"
#include "MilVehicleDefinition.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace MilSim::ForceSelect
{
	namespace
	{
		struct FEchelonInfo { const TCHAR* Tag; const TCHAR* Name; };
		// Aufsteigend; Regiment zwischen Bataillon und Brigade (EA-M1)
		const FEchelonInfo GEchelons[] = {
			{ TEXT("MilSim.Echelon.Soldier"), TEXT("Soldat") },
			{ TEXT("MilSim.Echelon.Fireteam"), TEXT("Trupp") },
			{ TEXT("MilSim.Echelon.Squad"), TEXT("Gruppe") },
			{ TEXT("MilSim.Echelon.Platoon"), TEXT("Zug") },
			{ TEXT("MilSim.Echelon.Company"), TEXT("Kompanie") },
			{ TEXT("MilSim.Echelon.Battalion"), TEXT("Bataillon") },
			{ TEXT("MilSim.Echelon.Regiment"), TEXT("Regiment") },
			{ TEXT("MilSim.Echelon.Brigade"), TEXT("Brigade") },
			{ TEXT("MilSim.Echelon.Division"), TEXT("Division") },
			{ TEXT("MilSim.Echelon.Army"), TEXT("Armee") },
		};

		FGameplayTag Tag(const TCHAR* Name)
		{
			return FGameplayTag::RequestGameplayTag(FName(Name), false);
		}

		// Rekursiv: Fenster aus den Fahrzeugen. Navy vor AirForce vor Army (ein Schiff mit Bordhubschrauber ist See).
		void Collect(const UMilOrgTemplate& Template, bool& bAir, bool& bNavy, int32 Depth)
		{
			static const FGameplayTag TroopDrones[] = {
				Tag(TEXT("MilSim.VehicleRole.SmallUAV")), Tag(TEXT("MilSim.VehicleRole.ReconUAV")),
				Tag(TEXT("MilSim.VehicleRole.FPV")), Tag(TEXT("MilSim.VehicleRole.LoiteringMunition")) };
			static const FGameplayTag Boat = Tag(TEXT("MilSim.VehicleRole.Boat"));
			static const FGameplayTag NavalHelo = Tag(TEXT("MilSim.VehicleRole.NavalHelo"));
			for (const FMilOrgTemplateVehicleSlot& Slot : Template.Vehicles)
			{
				const UMilVehicleDefinition* Vehicle = Slot.Vehicle;
				if (!Vehicle)
				{
					continue;
				}
				if (Vehicle->Category == EMilVehicleCategory::Water && !Vehicle->VehicleRole.MatchesTagExact(Boat))
				{
					bNavy = true;
				}
				else if (Vehicle->Category == EMilVehicleCategory::Air)
				{
					bool bTroopDrone = false;
					for (const FGameplayTag& Drone : TroopDrones)
					{
						bTroopDrone |= Drone.IsValid() && Vehicle->VehicleRole.MatchesTagExact(Drone);
					}
					bNavy |= Vehicle->VehicleRole.MatchesTagExact(NavalHelo);
					bAir |= !bTroopDrone;
				}
			}
			if (Depth > 12)
			{
				return;
			}
			for (const FMilOrgTemplateChild& Child : Template.Children)
			{
				if (Child.Template)
				{
					Collect(*Child.Template, bAir, bNavy, Depth + 1);
				}
			}
		}

		FString Trimmed(const FString& Text)
		{
			FString Out = Text;
			Out.TrimStartAndEndInline();
			Out.RemoveFromStart(TEXT("\""));
			Out.RemoveFromEnd(TEXT("\""));
			return Out;
		}
	}

	int32 EchelonOrder(const FGameplayTag& Echelon)
	{
		for (int32 k = 0; k < UE_ARRAY_COUNT(GEchelons); ++k)
		{
			if (Echelon.IsValid() && Echelon == Tag(GEchelons[k].Tag))
			{
				return k + 1;
			}
		}
		return 0;
	}

	FString EchelonName(const FGameplayTag& Echelon)
	{
		const int32 Order = EchelonOrder(Echelon);
		return Order > 0 ? FString(GEchelons[Order - 1].Name) : Echelon.ToString();
	}

	TArray<FGameplayTag> AllServices()
	{
		return { Tag(TEXT("MilSim.Service.Army")), Tag(TEXT("MilSim.Service.AirForce")), Tag(TEXT("MilSim.Service.Navy")),
			Tag(TEXT("MilSim.Service.MarineCorps")), Tag(TEXT("MilSim.Service.Space")) };
	}

	int32 WindowOfService(const FGameplayTag& Service)
	{
		static const TCHAR* Windows[] = { TEXT("MilSim.Service.Army"), TEXT("MilSim.Service.AirForce"), TEXT("MilSim.Service.Navy"), TEXT("MilSim.Service.Space") };
		for (int32 w = 0; w < NumWindows; ++w)
		{
			if (Service == Tag(Windows[w]))
			{
				return w;
			}
		}
		return 0;	// Marine Corps und Unbekanntes: Land
	}

	FString ServiceName(const FGameplayTag& Service)
	{
		const TArray<FGameplayTag> All = AllServices();
		static const TCHAR* Names[] = { TEXT("Heer"), TEXT("Luftwaffe"), TEXT("Marine"), TEXT("Marine Corps"), TEXT("Weltraum") };
		const int32 Index = All.IndexOfByKey(Service);
		return Index != INDEX_NONE ? FString(Names[Index]) : Service.ToString();
	}

	FGameplayTag ServiceOf(const UMilOrgTemplate& Template)
	{
		// NU-M5: Das Marine Corps ist eine eigene Teilstreitkraft der Gattungstabelle; seine Gliederungen stammen von
		// allgemeinen Vorlagen der Marine (Seebataillon) und erben deren Fenster - die Gattung geht deshalb vor.
		static const FGameplayTag MarineCorps = Tag(TEXT("MilSim.Service.MarineCorps"));
		if (Template.Branch.IsValid() && ServiceOfBranch(Template.Branch) == MarineCorps)
		{
			return MarineCorps;
		}
		if (Template.Service.IsValid())
		{
			return Template.Service;
		}
		bool bAir = false, bNavy = false;
		Collect(Template, bAir, bNavy, 0);
		const TArray<FGameplayTag> All = AllServices();
		return bNavy ? All[2] : bAir ? All[1] : All[0];
	}

	const FBranchRow* FBranchTable::Find(const FGameplayTag& Nation, const FGameplayTag& Branch) const
	{
		return Rows.FindByPredicate([&](const FBranchRow& Row) { return Row.Nation == Nation && Row.Branch == Branch; });
	}

	bool FBranchTable::Allows(const FGameplayTag& Nation, const FGameplayTag& Branch, const FGameplayTag& Echelon) const
	{
		const FBranchRow* Row = Find(Nation, Branch);
		return Row && Row->Echelons.Contains(Echelon);
	}

	FString RoleName(const FString& Role)
	{
		return Role.Replace(TEXT("ue"), TEXT("\u00FC")).Replace(TEXT("ae"), TEXT("\u00E4")).Replace(TEXT("oe"), TEXT("\u00F6"));
	}

	bool ParseBranchTable(const FString& Csv, FBranchTable& Out, TArray<FString>& OutErrors)
	{
		Out.Rows.Reset();
		const int32 ErrorsBefore = OutErrors.Num();
		TArray<FString> Lines;
		Csv.ParseIntoArrayLines(Lines, true);
		if (Lines.IsEmpty())
		{
			OutErrors.Add(TEXT("Gattungstabelle leer"));
			return false;
		}
		TArray<FString> Header;
		Lines[0].ParseIntoArray(Header, TEXT(","), false);
		auto Column = [&Header](const TCHAR* Name) { return Header.IndexOfByPredicate([Name](const FString& H) { return Trimmed(H) == Name; }); };
		const int32 CNation = Column(TEXT("nation")), CService = Column(TEXT("service")), CBranch = Column(TEXT("branch")),
			CName = Column(TEXT("name")), CNative = Column(TEXT("native")), CEchelons = Column(TEXT("echelons")), COrder = Column(TEXT("order")),
			CSource = Column(TEXT("source")), CRole = Column(TEXT("role"));
		if (CNation < 0 || CService < 0 || CBranch < 0 || CName < 0 || CEchelons < 0)
		{
			OutErrors.Add(TEXT("Gattungstabelle: Spalten nation, service, branch, name, echelons noetig"));
			return false;
		}
		for (int32 l = 1; l < Lines.Num(); ++l)
		{
			// Die Quelle (letzte Spalte) darf Kommas enthalten: alles ab CSource zusammenfuehren
			TArray<FString> Cells;
			Lines[l].ParseIntoArray(Cells, TEXT(","), false);
			if (Cells.Num() < Header.Num())
			{
				OutErrors.Add(FString::Printf(TEXT("Zeile %d: zu wenige Spalten"), l + 1));
				continue;
			}
			auto Cell = [&Cells](int32 C) { return C >= 0 && Cells.IsValidIndex(C) ? Trimmed(Cells[C]) : FString(); };
			FBranchRow Row;
			const FString NationText = Cell(CNation);
			if (NationText != TEXT("*"))
			{
				Row.Nation = Tag(*NationText);
				if (!Row.Nation.IsValid())
				{
					OutErrors.Add(FString::Printf(TEXT("Zeile %d: unbekannter Staat %s"), l + 1, *NationText));
					continue;
				}
			}
			Row.Service = Tag(*(TEXT("MilSim.Service.") + Cell(CService)));
			Row.Branch = Tag(*(TEXT("MilSim.Branch.") + Cell(CBranch)));
			if (!Row.Service.IsValid() || !Row.Branch.IsValid())
			{
				OutErrors.Add(FString::Printf(TEXT("Zeile %d: unbekannte Teilstreitkraft %s bzw. Gattung %s"), l + 1, *Cell(CService), *Cell(CBranch)));
				continue;
			}
			Row.Name = Cell(CName);
			Row.Native = Cell(CNative);
			Row.Order = COrder >= 0 ? FCString::Atoi(*Cell(COrder)) : 0;
			Row.Role = Cell(CRole);
			if (CSource >= 0 && Cells.IsValidIndex(CSource))
			{
				TArray<FString> Rest(Cells.GetData() + CSource, Cells.Num() - CSource);
				Row.Source = Trimmed(FString::Join(Rest, TEXT(",")));
			}
			TArray<FString> Echelons;
			Cell(CEchelons).ParseIntoArray(Echelons, TEXT(";"), true);
			for (const FString& Name : Echelons)
			{
				const FGameplayTag Echelon = Tag(*(TEXT("MilSim.Echelon.") + Trimmed(Name)));
				if (EchelonOrder(Echelon) == 0)
				{
					OutErrors.Add(FString::Printf(TEXT("Zeile %d: unbekannte Groesse %s"), l + 1, *Name));
					continue;
				}
				Row.Echelons.AddUnique(Echelon);
			}
			if (Row.Echelons.IsEmpty())
			{
				OutErrors.Add(FString::Printf(TEXT("Zeile %d: keine Groesse"), l + 1));
				continue;
			}
			Row.Echelons.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return EchelonOrder(A) < EchelonOrder(B); });
			if (Out.Find(Row.Nation, Row.Branch))
			{
				OutErrors.Add(FString::Printf(TEXT("Zeile %d: Gattung %s fuer %s doppelt"), l + 1, *Cell(CBranch), *NationText));
				continue;
			}
			Out.Rows.Add(MoveTemp(Row));
		}
		return OutErrors.Num() == ErrorsBefore;
	}

	const FBranchTable& GetBranchTable(TArray<FString>* OutErrors)
	{
		static FBranchTable Table;
		static TArray<FString> Errors;
		static bool bLoaded = false;
		if (!bLoaded)
		{
			bLoaded = true;
			FString Csv;
			const FString Path = FPaths::ProjectDir() / TEXT("Data/Real/branches.csv");
			if (FFileHelper::LoadFileToString(Csv, *Path))
			{
				ParseBranchTable(Csv, Table, Errors);
			}
			else
			{
				Errors.Add(FString::Printf(TEXT("Gattungstabelle fehlt: %s"), *Path));
			}
		}
		if (OutErrors)
		{
			*OutErrors = Errors;
		}
		return Table;
	}

	FGameplayTag ServiceOfBranch(const FGameplayTag& Branch)
	{
		if (!Branch.IsValid())
		{
			return FGameplayTag();
		}
		const FBranchTable& Table = GetBranchTable();
		const FBranchRow* Row = Table.Find(FGameplayTag(), Branch);
		Row = Row ? Row : Table.Rows.FindByPredicate([&Branch](const FBranchRow& Candidate) { return Candidate.Branch == Branch; });
		return Row ? Row->Service : FGameplayTag();
	}

	bool MatchesNation(const FEntry& Entry, const FGameplayTag& Nation)
	{
		return Nation.IsValid() ? Entry.Nation == Nation : !Entry.Nation.IsValid();
	}

	void Services(const FBranchTable& Table, const FGameplayTag& Nation, TArray<FGameplayTag>& Out)
	{
		Out.Reset();
		for (const FGameplayTag& Service : AllServices())
		{
			const bool bHas = Table.Rows.ContainsByPredicate([&](const FBranchRow& Row) { return Row.Nation == Nation && Row.Service == Service; });
			if (bHas || Service == AllServices().Last())
			{
				Out.Add(Service);	// Weltraum immer (vorerst leer)
			}
		}
	}

	void Branches(const FBranchTable& Table, const FGameplayTag& Nation, const FGameplayTag& Service, TArray<const FBranchRow*>& Out)
	{
		Out.Reset();
		for (const FBranchRow& Row : Table.Rows)
		{
			if (Row.Nation == Nation && Row.Service == Service)
			{
				Out.Add(&Row);
			}
		}
		Out.StableSort([](const FBranchRow& A, const FBranchRow& B) { return A.Order < B.Order; });
	}

	void Echelons(const FBranchTable& Table, const FGameplayTag& Nation, const FGameplayTag& Branch, TConstArrayView<FEntry> Entries,
		TConstArrayView<FGameplayTag> Disabled, TArray<FEchelonChoice>& Out)
	{
		Out.Reset();
		const FBranchRow* Row = Table.Find(Nation, Branch);
		if (!Row)
		{
			return;
		}
		for (const FGameplayTag& Echelon : Row->Echelons)
		{
			FEchelonChoice& Choice = Out.AddDefaulted_GetRef();
			Choice.Echelon = Echelon;
			for (const FEntry& Entry : Entries)
			{
				Choice.Count += MatchesNation(Entry, Nation) && Entry.Branch == Branch && Entry.Echelon == Echelon ? 1 : 0;
			}
			Choice.State = Disabled.Contains(Echelon) ? EEchelonState::Disabled
				: Choice.Count > 0 ? EEchelonState::Available : EEchelonState::NoOrganization;
		}
	}

	void EntriesFor(const FGameplayTag& Nation, const FGameplayTag& Branch, const FGameplayTag& Echelon, TConstArrayView<FEntry> Entries, TArray<int32>& Out)
	{
		Out.Reset();
		for (int32 k = 0; k < Entries.Num(); ++k)
		{
			if (MatchesNation(Entries[k], Nation) && Entries[k].Branch == Branch && Entries[k].Echelon == Echelon)
			{
				Out.Add(k);
			}
		}
		Out.StableSort([&Entries](int32 A, int32 B)
		{
			// eigene Zusammenstellungen nach den Katalog-Gliederungen
			if (Entries[A].bCustom != Entries[B].bCustom)
			{
				return !Entries[A].bCustom;
			}
			return Entries[A].Label < Entries[B].Label;
		});
	}

	void CheckEntries(const FBranchTable& Table, TConstArrayView<FEntry> Entries, TArray<FString>& OutProblems)
	{
		for (const FEntry& Entry : Entries)
		{
			if (Entry.bCustom)
			{
				continue;
			}
			const FBranchRow* Row = Table.Find(Entry.Nation, Entry.Branch);
			if (!Row)
			{
				OutProblems.Add(FString::Printf(TEXT("%s: Gattung %s fehlt in der Tabelle (%s)"), *Entry.Label, *Entry.Branch.ToString(),
					Entry.Nation.IsValid() ? *Entry.Nation.ToString() : TEXT("benutzerdefiniert")));
			}
			else if (!Row->Echelons.Contains(Entry.Echelon))
			{
				OutProblems.Add(FString::Printf(TEXT("%s: Groesse %s gibt es in %s nicht"), *Entry.Label, *EchelonName(Entry.Echelon), *Row->Name));
			}
		}
	}
}
