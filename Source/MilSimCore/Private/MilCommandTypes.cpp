#include "MilCommandTypes.h"
#include "MilGameplayTags.h"
#include "MilUnitStore.h"

const TCHAR* LexToString(EMilCommandRejectReason Reason)
{
	switch (Reason)
	{
	case EMilCommandRejectReason::None:          return TEXT("None");
	case EMilCommandRejectReason::NoUnits:       return TEXT("NoUnits");
	case EMilCommandRejectReason::UnknownType:   return TEXT("UnknownType");
	case EMilCommandRejectReason::InvalidTarget: return TEXT("InvalidTarget");
	case EMilCommandRejectReason::NotOwnGroup:   return TEXT("NotOwnGroup");
	case EMilCommandRejectReason::NoSeat:        return TEXT("NoSeat");
	case EMilCommandRejectReason::FormationNotAllowed: return TEXT("FormationNotAllowed");
	}
	return TEXT("Unknown");
}

const TCHAR* RejectReasonText(const EMilCommandRejectReason Reason)
{
	switch (Reason)
	{
	case EMilCommandRejectReason::None:          return TEXT("");
	case EMilCommandRejectReason::NoUnits:       return TEXT("keine eigenen Einheiten");
	case EMilCommandRejectReason::UnknownType:   return TEXT("Befehl nicht vorgesehen");
	case EMilCommandRejectReason::InvalidTarget: return TEXT("Ziel fehlt oder liegt falsch");
	case EMilCommandRejectReason::NotOwnGroup:   return TEXT("Fahrzeug gehoert nicht zur Gruppe");
	case EMilCommandRejectReason::NoSeat:        return TEXT("kein freier Sitz");
	case EMilCommandRejectReason::FormationNotAllowed: return TEXT("Formation fuer diese Ebene nicht vorgesehen");
	}
	return TEXT("unbekannter Grund");
}

namespace MilSim::Commands
{
	bool IsPanelType(const FGameplayTag& CommandType)
	{
		return CommandType == MilSimTags::Command_FireSupport || CommandType == MilSimTags::Command_CeaseFire
			|| CommandType == MilSimTags::Command_AirStrike;
	}

	bool IsSupportedType(const FGameplayTag& CommandType)
	{
		return CommandType == MilSimTags::Command_Move || CommandType == MilSimTags::Command_MoveFast
			|| CommandType == MilSimTags::Command_MoveSlow || CommandType == MilSimTags::Command_Stop
			|| CommandType == MilSimTags::Command_SetFormation || CommandType == MilSimTags::Command_FormTeam || CommandType == MilSimTags::Command_Reload
			|| CommandType == MilSimTags::Command_SetPosture || CommandType == MilSimTags::Command_Attack || CommandType == MilSimTags::Command_SetROE
			|| CommandType == MilSimTags::Command_Assault || CommandType == MilSimTags::Command_Defend || CommandType == MilSimTags::Command_Hold
			|| CommandType == MilSimTags::Command_Observe || CommandType == MilSimTags::Command_Withdraw
			|| CommandType == MilSimTags::Command_Assembly || CommandType == MilSimTags::Command_Secure || CommandType == MilSimTags::Command_Delay
			|| CommandType == MilSimTags::Command_AttachOrg || CommandType == MilSimTags::Command_FormTaskForce || CommandType == MilSimTags::Command_RestoreOrg
			|| CommandType == MilSimTags::Command_Mount || CommandType == MilSimTags::Command_Dismount || CommandType == MilSimTags::Command_SwitchSeat
			|| CommandType == MilSimTags::Command_Tactic || CommandType == MilSimTags::Command_Suppress || CommandType == MilSimTags::Command_Neutralize
			|| CommandType == MilSimTags::Command_Grenade || CommandType == MilSimTags::Command_Smoke || CommandType == MilSimTags::Command_CloseCombat
			|| CommandType == MilSimTags::Command_Secondary || CommandType == MilSimTags::Command_FireMission
			|| IsPanelType(CommandType)
			|| CommandType == MilSimTags::Command_TrenchCover || CommandType == MilSimTags::Command_TrenchReady
			|| CommandType == MilSimTags::Command_TrenchReverse || CommandType == MilSimTags::Command_TrenchBlock
			|| CommandType == MilSimTags::Command_Load || CommandType == MilSimTags::Command_Unload || CommandType == MilSimTags::Command_Resupply
			|| CommandType == MilSimTags::Command_Repair || CommandType == MilSimTags::Command_Build
			|| CommandType == MilSimTags::Command_Fortify
			|| CommandType == MilSimTags::Command_Recon || CommandType == MilSimTags::Command_Rally
			|| CommandType == MilSimTags::Command_Reserve
			|| CommandType == MilSimTags::Command_ClearLane || CommandType == MilSimTags::Command_Defuse || CommandType == MilSimTags::Command_LayMines
			|| CommandType == MilSimTags::Command_Extinguish || CommandType == MilSimTags::Command_Camouflage
			|| CommandType == MilSimTags::Command_Lights
			|| CommandType == MilSimTags::Command_DemolishBridge || CommandType == MilSimTags::Command_RepairBridge
			|| CommandType == MilSimTags::Command_PlaceIED || CommandType == MilSimTags::Command_Detonate
			|| CommandType == MilSimTags::Command_Occupy || CommandType == MilSimTags::Command_ClearBuilding
			|| CommandType == MilSimTags::Command_Tow || CommandType == MilSimTags::Command_Unhitch || CommandType == MilSimTags::Command_ToggleRelocate
			|| CommandType == MilSimTags::Command_LayBridge || CommandType == MilSimTags::Command_RecoverBridge;
	}

	bool IsDefensiveType(const FGameplayTag& CommandType)
	{
		return CommandType == MilSimTags::Command_Defend || CommandType == MilSimTags::Command_Hold
			|| CommandType == MilSimTags::Command_Delay || CommandType == MilSimTags::Command_Secure
			|| CommandType == MilSimTags::Command_Observe || CommandType == MilSimTags::Command_Fortify
			|| CommandType == MilSimTags::Command_Reserve;
	}

	bool RequiresParameterTag(const FGameplayTag& CommandType)
	{
		return CommandType == MilSimTags::Command_SetFormation || CommandType == MilSimTags::Command_SetPosture || CommandType == MilSimTags::Command_SetROE
			|| CommandType == MilSimTags::Command_Build || CommandType == MilSimTags::Command_LayMines || CommandType == MilSimTags::Command_PlaceIED
			|| CommandType == MilSimTags::Command_Tactic;
	}

	bool RequiresTarget(const FGameplayTag& CommandType)
	{
		return CommandType == MilSimTags::Command_Move || CommandType == MilSimTags::Command_MoveFast
			|| CommandType == MilSimTags::Command_MoveSlow
			|| CommandType == MilSimTags::Command_Assault || CommandType == MilSimTags::Command_Defend || CommandType == MilSimTags::Command_Tactic
			|| CommandType == MilSimTags::Command_Assembly || CommandType == MilSimTags::Command_Secure || CommandType == MilSimTags::Command_Delay
			|| CommandType == MilSimTags::Command_Fortify
			|| CommandType == MilSimTags::Command_Recon || CommandType == MilSimTags::Command_Rally
			|| CommandType == MilSimTags::Command_Reserve
			|| CommandType == MilSimTags::Command_Suppress || CommandType == MilSimTags::Command_Grenade || CommandType == MilSimTags::Command_Smoke
			|| CommandType == MilSimTags::Command_Secondary || CommandType == MilSimTags::Command_FireMission
			|| CommandType == MilSimTags::Command_FireSupport || CommandType == MilSimTags::Command_AirStrike;
	}

	EMilCommandRejectReason Validate(const FMilCommandRequest& Request, const FMilUnitStore& Store, TArray<FMilUnitId>& OutUnits)
	{
		OutUnits.Reset();
		if (!IsSupportedType(Request.CommandType))
		{
			return EMilCommandRejectReason::UnknownType;
		}
		if (RequiresTarget(Request.CommandType) && (Request.TargetLocation.ContainsNaN() || Request.TargetLocation.GetAbsMax() > UE_LARGE_WORLD_MAX))
		{
			return EMilCommandRejectReason::InvalidTarget;
		}
		if (RequiresParameterTag(Request.CommandType) && !Request.ParameterTag.IsValid())
		{
			return EMilCommandRejectReason::InvalidTarget;
		}
		if (Request.CommandType == MilSimTags::Command_Neutralize || Request.CommandType == MilSimTags::Command_CloseCombat)
		{
			// Unterdruecken (T-M2): erkanntes, gegnerisches, handlungsfaehiges Ziel
			const FMilUnitIdentity* Target = Store.FindIdentity(Request.TargetUnit);
			if (!Target || Target->Faction == Request.IssuerFaction || !Store.CanAct(Request.TargetUnit))
			{
				return EMilCommandRejectReason::InvalidTarget;
			}
		}
		if (Request.CommandType == MilSimTags::Command_Resupply)
		{
			// Versorgen (P6-M4): Ziel ist eine eigene, handlungsfaehige Einheit (ihr Verband wird versorgt)
			const FMilUnitIdentity* Target = Store.FindIdentity(Request.TargetUnit);
			if (!Target || Target->Faction != Request.IssuerFaction || !Store.CanAct(Request.TargetUnit))
			{
				return EMilCommandRejectReason::InvalidTarget;
			}
		}
		if (Request.CommandType == MilSimTags::Command_Attack && !Request.TargetVehicle.IsValid())
		{
			// Ziel muss existieren, gegnerisch und handlungsfaehig sein. Ein Fahrzeugziel pruefen die Fahrzeugdaten
			// im Spielmodul (dieses Modul kennt nur den Einheiten-Store).
			const FMilUnitIdentity* Target = Store.FindIdentity(Request.TargetUnit);
			if (!Target || Target->Faction == Request.IssuerFaction || !Store.CanAct(Request.TargetUnit))
			{
				return EMilCommandRejectReason::InvalidTarget;
			}
		}
		// FU-M1: Befehle aus dem Panel Feuerunterstuetzung kommen vom Spieler selbst, nicht von Einheiten
		if (IsPanelType(Request.CommandType))
		{
			return EMilCommandRejectReason::None;
		}
		for (const FMilUnitId Unit : Request.Units)
		{
			const FMilUnitIdentity* Identity = Store.FindIdentity(Unit);
			if (Identity && Identity->Faction == Request.IssuerFaction && Store.CanAct(Unit))
			{
				OutUnits.AddUnique(Unit);
			}
		}
		// Befehle nur an Fahrzeuge (P5-M4): Fahrzeug-Pruefung im Spielmodul
		return OutUnits.IsEmpty() && Request.Vehicles.IsEmpty() ? EMilCommandRejectReason::NoUnits : EMilCommandRejectReason::None;
	}
}
