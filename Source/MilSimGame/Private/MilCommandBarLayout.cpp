#include "MilCommandBarLayout.h"
#include "MilGameplayTags.h"

namespace MilSim::CommandBar
{
	EMilBarSection SectionOf(EMilBarGroup Group)
	{
		return Group <= EMilBarGroup::Organization ? EMilBarSection::General : EMilBarSection::Specific;
	}

	const TCHAR* GroupLabel(EMilBarGroup Group)
	{
		switch (Group)
		{
		case EMilBarGroup::Movement:		return TEXT("Bewegen:");
		case EMilBarGroup::Posture:			return TEXT("Haltung:");
		case EMilBarGroup::Readiness:		return TEXT("Bereitschaft:");
		case EMilBarGroup::Roe:				return TEXT("Einsatzregel [B]:");
		case EMilBarGroup::Organization:	return TEXT("Gliederung:");
		case EMilBarGroup::Combat:			return TEXT("Kampf:");
		case EMilBarGroup::Buildings:		return TEXT("Gebaeude:");
		case EMilBarGroup::Vehicles:		return TEXT("Fahrzeuge:");
		case EMilBarGroup::Engineering:		return TEXT("Pioniere:");
		case EMilBarGroup::Logistics:		return TEXT("Logistik:");
		default:							return TEXT("");
		}
	}

	const TArray<FMilBarEntry>& GetEntries()
	{
		using G = EMilBarGroup;
		using A = EMilBarAction;
		static const TArray<FMilBarEntry> Entries = []()
		{
			TArray<FMilBarEntry> E;
			auto Add = [&E](const FGameplayTag& Command, const TCHAR* Label, G Group, A Action, const FGameplayTag& Parameter = FGameplayTag(), bool bAP = false)
			{
				FMilBarEntry Entry;
				Entry.Command = Command;
				Entry.Parameter = Parameter;
				Entry.Label = Label;
				Entry.Group = Group;
				Entry.Action = Action;
				Entry.bNeedsAntiPersonnelMines = bAP;
				E.Add(Entry);
			};
			// ---- Allgemein: Bewegen (auch per Rechtsklick: Shift schnell, Strg angreifen, Alt verteidigen)
			Add(MilSimTags::Command_Move, TEXT("Bewegen"), G::Movement, A::Arm);
			Add(MilSimTags::Command_MoveFast, TEXT("Schnell"), G::Movement, A::Arm);
			Add(MilSimTags::Command_MoveSlow, TEXT("Langsam"), G::Movement, A::Arm);
			Add(MilSimTags::Command_Attack, TEXT("Angreifen"), G::Movement, A::Arm);
			Add(MilSimTags::Command_Defend, TEXT("Verteidigen"), G::Movement, A::Arm);
			// ---- Allgemein: Haltung
			Add(MilSimTags::Command_SetPosture, TEXT("Stehen [Y]"), G::Posture, A::Submit, MilSimTags::Posture_Standing);
			Add(MilSimTags::Command_SetPosture, TEXT("Knien [X]"), G::Posture, A::Submit, MilSimTags::Posture_Kneeling);
			Add(MilSimTags::Command_SetPosture, TEXT("Liegen [C]"), G::Posture, A::Submit, MilSimTags::Posture_Prone);
			// ---- Allgemein: Bereitschaft
			Add(MilSimTags::Command_Stop, TEXT("Halt [H]"), G::Readiness, A::Submit);
			Add(MilSimTags::Command_Hold, TEXT("Halten [G]"), G::Readiness, A::Submit);
			Add(MilSimTags::Command_Observe, TEXT("Beobachten [O]"), G::Readiness, A::Submit);
			Add(MilSimTags::Command_Withdraw, TEXT("Rueckzug [U]"), G::Readiness, A::Submit);
			Add(MilSimTags::Command_Reload, TEXT("Nachladen [N]"), G::Readiness, A::Submit);
			Add(MilSimTags::Command_Rally, TEXT("Sammeln"), G::Readiness, A::Arm);
			Add(MilSimTags::Command_Assembly, TEXT("Bereitstellen"), G::Readiness, A::Arm);
			Add(MilSimTags::Command_Secure, TEXT("Sichern"), G::Readiness, A::Arm);
			Add(MilSimTags::Command_Reserve, TEXT("Reserve"), G::Readiness, A::Arm);
			// ---- Allgemein: Einsatzregel
			Add(MilSimTags::Command_SetROE, TEXT("Feuer frei"), G::Roe, A::Submit, MilSimTags::ROE_FireAtWill);
			Add(MilSimTags::Command_SetROE, TEXT("Feuer halten"), G::Roe, A::Submit, MilSimTags::ROE_HoldFire);
			Add(MilSimTags::Command_SetROE, TEXT("Uebernehmen"), G::Roe, A::Submit, MilSimTags::ROE_Inherit);
			// ---- Allgemein: Gliederung
			Add(MilSimTags::Command_FormTeam, TEXT("Trupp bilden [T]"), G::Organization, A::Submit);
			Add(MilSimTags::Command_FormTaskForce, TEXT("Kampfgruppe bilden"), G::Organization, A::Submit);
			Add(MilSimTags::Command_RestoreOrg, TEXT("Rueckfuehren"), G::Organization, A::Submit);
			Add(MilSimTags::Command_AttachOrg, TEXT("Unterstellen"), G::Organization, A::Arm);

			// ---- Speziell: Kampf
			Add(MilSimTags::Command_Suppress, TEXT("Niederhalten"), G::Combat, A::Arm);
			Add(MilSimTags::Command_Neutralize, TEXT("Unterdruecken"), G::Combat, A::Arm);
			Add(MilSimTags::Command_Grenade, TEXT("Handgranate"), G::Combat, A::Arm);
			Add(MilSimTags::Command_Smoke, TEXT("Nebelgranate"), G::Combat, A::Arm);
			Add(MilSimTags::Command_CloseCombat, TEXT("Nahkampf"), G::Combat, A::Arm);
			Add(MilSimTags::Command_Delay, TEXT("Verzoegern"), G::Combat, A::Arm);
			Add(MilSimTags::Command_Recon, TEXT("Aufklaeren"), G::Combat, A::Arm);
			// Feueranforderung und Feuer Nebel: seit FU-M1 im Panel Feuerunterstuetzung (Taste J), nicht mehr in der Leiste
			// ---- Speziell: Gebaeude
			Add(MilSimTags::Command_Occupy, TEXT("Gebaeude besetzen"), G::Buildings, A::Arm);
			Add(MilSimTags::Command_ClearBuilding, TEXT("Gebaeude raeumen"), G::Buildings, A::Arm);
			// GK-M2/GK-M3: nur fuer Soldaten auf Grabenplaetzen
			Add(MilSimTags::Command_TrenchCover, TEXT("In Deckung"), G::Buildings, A::Submit);
			Add(MilSimTags::Command_TrenchReady, TEXT("Feuerbereit"), G::Buildings, A::Submit);
			Add(MilSimTags::Command_TrenchReverse, TEXT("Front umkehren"), G::Buildings, A::Submit);
			Add(MilSimTags::Command_TrenchBlock, TEXT("Abriegeln"), G::Buildings, A::Submit);
			// ---- Speziell: Fahrzeuge
			Add(MilSimTags::Command_Mount, TEXT("Aufsitzen [I]"), G::Vehicles, A::Submit);
			Add(MilSimTags::Command_Dismount, TEXT("Absitzen [K]"), G::Vehicles, A::Submit);
			Add(MilSimTags::Command_SwitchSeat, TEXT("Sitz wechseln [Shift+I]"), G::Vehicles, A::Submit);
			Add(MilSimTags::Command_Tow, TEXT("Anhaengen"), G::Vehicles, A::Arm);
			Add(MilSimTags::Command_Unhitch, TEXT("Abkoppeln"), G::Vehicles, A::Submit);
			Add(MilSimTags::Command_ToggleRelocate, TEXT("Stellungswechsel an/aus"), G::Vehicles, A::Submit);
			Add(MilSimTags::Command_Camouflage, TEXT("Tarnen"), G::Vehicles, A::Submit);	// TA-M2
			Add(MilSimTags::Command_Lights, TEXT("Licht an/aus"), G::Vehicles, A::Submit);	// NA-M4
			// ---- Speziell: Pioniere (Bauwerke kommen dynamisch dazu)
			Add(MilSimTags::Command_Fortify, TEXT("Stellung ausbauen"), G::Engineering, A::Arm);
			Add(MilSimTags::Command_LayMines, TEXT("Panzerminen"), G::Engineering, A::Arm, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Mines.AntiTank")));
			Add(MilSimTags::Command_LayMines, TEXT("Schuetzenminen"), G::Engineering, A::Arm, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Mines.AntiPersonnel")), true);
			Add(MilSimTags::Command_PlaceIED, TEXT("Sprengfalle (Druck)"), G::Engineering, A::Arm, MilSimTags::IEDTrigger_Pressure);
			Add(MilSimTags::Command_PlaceIED, TEXT("Sprengfalle (Annaeherung)"), G::Engineering, A::Arm, MilSimTags::IEDTrigger_Proximity);
			Add(MilSimTags::Command_PlaceIED, TEXT("Sprengfalle (Fern)"), G::Engineering, A::Arm, MilSimTags::IEDTrigger_Remote);
			Add(MilSimTags::Command_Detonate, TEXT("Zuenden"), G::Engineering, A::Arm);
			Add(MilSimTags::Command_ClearLane, TEXT("Gasse raeumen"), G::Engineering, A::Arm);
			Add(MilSimTags::Command_Defuse, TEXT("Entschaerfen"), G::Engineering, A::Arm);
			Add(MilSimTags::Command_Extinguish, TEXT("Loeschen"), G::Engineering, A::Arm);
			Add(MilSimTags::Command_DemolishBridge, TEXT("Bruecke sprengen"), G::Engineering, A::Arm);
			Add(MilSimTags::Command_RepairBridge, TEXT("Bruecke instand setzen"), G::Engineering, A::Arm);
			Add(MilSimTags::Command_LayBridge, TEXT("Bruecke legen"), G::Engineering, A::Arm);
			Add(MilSimTags::Command_RecoverBridge, TEXT("Bruecke aufnehmen"), G::Engineering, A::Submit);
			// ---- Speziell: Logistik
			Add(MilSimTags::Command_Load, TEXT("Laden (Depot)"), G::Logistics, A::Submit);
			Add(MilSimTags::Command_Unload, TEXT("Entladen (Depot)"), G::Logistics, A::Submit);
			Add(MilSimTags::Command_Resupply, TEXT("Versorgen"), G::Logistics, A::Arm);
			Add(MilSimTags::Command_Repair, TEXT("Instandsetzen"), G::Logistics, A::Arm);
			// Stabil nach Gruppe ordnen (die Reihenfolge innerhalb der Gruppe bleibt die der Tabelle)
			E.StableSort([](const FMilBarEntry& X, const FMilBarEntry& Y) { return X.Group < Y.Group; });
			return E;
		}();
		return Entries;
	}

	void CollectEntries(EMilBarSection Section, const FGameplayTagContainer& Available, bool bAntiPersonnelMinesAllowed,
		TArray<const FMilBarEntry*>& OutEntries)
	{
		OutEntries.Reset();
		for (const FMilBarEntry& Entry : GetEntries())
		{
			if (SectionOf(Entry.Group) == Section && Available.HasTagExact(Entry.Command)
				&& (!Entry.bNeedsAntiPersonnelMines || bAntiPersonnelMinesAllowed))
			{
				OutEntries.Add(&Entry);
			}
		}
	}

	bool HasEntry(const FGameplayTag& Command)
	{
		return GetEntries().ContainsByPredicate([&Command](const FMilBarEntry& Entry) { return Entry.Command == Command; });
	}
}
