#include "MilContextCommand.h"
#include "MilGameplayTags.h"

namespace MilSim::Context
{
	FMilContextResult Resolve(const FMilContextInput& Input)
	{
		FMilContextResult Result;
		switch (Input.Target)
		{
		case EMilContextTarget::Enemy:
			Result.bValid = true;
			Result.bUsesTargetUnit = true;
			Result.CommandType = Input.bCtrl ? FGameplayTag(MilSimTags::Command_Assault)
				: Input.bAlt ? FGameplayTag(MilSimTags::Command_Suppress) // Niederhalten (Taktikkapitel T-M2)
				: FGameplayTag(MilSimTags::Command_Attack);
			break;
		case EMilContextTarget::EnemyVehicle:
			// gegnerisches Fahrzeug: dieselben Befehle wie gegen einen Soldaten, Ziel ist das Fahrzeug
			Result.bValid = true;
			Result.bUsesTargetVehicle = true;
			Result.CommandType = Input.bCtrl ? FGameplayTag(MilSimTags::Command_Assault)
				: Input.bAlt ? FGameplayTag(MilSimTags::Command_Suppress)
				: FGameplayTag(MilSimTags::Command_Attack);
			break;
		case EMilContextTarget::Ground:
		case EMilContextTarget::Friendly:
			Result.bValid = true;
			Result.CommandType = Input.bCtrl ? FGameplayTag(MilSimTags::Command_Assault)
				: Input.bAlt ? FGameplayTag(MilSimTags::Command_Suppress) // Feuer auf Ort / Niederhalten (T-M2; Verteidigen: Taktik im Panel)
				: Input.bShift ? FGameplayTag(MilSimTags::Command_MoveFast)
				: FGameplayTag(MilSimTags::Command_Move);
			break;
		case EMilContextTarget::OwnVehicle:
			Result.bValid = true;
			Result.bUsesTargetVehicle = true;
			Result.CommandType = MilSimTags::Command_Mount;
			break;
		case EMilContextTarget::Building:
			// Gebaeude: Klick besetzt es, Strg nimmt es im Haeuserkampf, Shift geht nur hin (Bewegen).
			Result.bValid = true;
			Result.CommandType = Input.bShift ? FGameplayTag(MilSimTags::Command_Move)
				: Input.bCtrl ? FGameplayTag(MilSimTags::Command_ClearBuilding)
				: FGameplayTag(MilSimTags::Command_Occupy);
			break;
		default:
			break;
		}
		Result.DisplayName = Result.bValid ? DisplayName(Result.CommandType) : TEXT("kein gueltiges Ziel");
		return Result;
	}

	const TCHAR* DisplayName(const FGameplayTag& CommandType)
	{
		if (CommandType == MilSimTags::Command_Move) { return TEXT("Bewegen"); }
		if (CommandType == MilSimTags::Command_MoveFast) { return TEXT("Schnell bewegen"); }
		if (CommandType == MilSimTags::Command_MoveSlow) { return TEXT("Gedeckt bewegen"); }
		if (CommandType == MilSimTags::Command_Occupy) { return TEXT("Gebaeude besetzen"); }
		if (CommandType == MilSimTags::Command_ClearBuilding) { return TEXT("Gebaeude nehmen"); }
		if (CommandType == MilSimTags::Command_Attack) { return TEXT("Feuer auf Ziel"); }
		if (CommandType == MilSimTags::Command_Assault) { return TEXT("Angreifen"); }
		if (CommandType == MilSimTags::Command_Defend) { return TEXT("Verteidigen"); }
		if (CommandType == MilSimTags::Command_Hold) { return TEXT("Stellung halten"); }
		if (CommandType == MilSimTags::Command_Observe) { return TEXT("Beobachten"); }
		if (CommandType == MilSimTags::Command_Withdraw) { return TEXT("Rueckzug"); }
		if (CommandType == MilSimTags::Command_Stop) { return TEXT("Halt"); }
		if (CommandType == MilSimTags::Command_Mount) { return TEXT("Einsteigen"); }
		if (CommandType == MilSimTags::Command_Dismount) { return TEXT("Aussteigen"); }
		if (CommandType == MilSimTags::Command_SwitchSeat) { return TEXT("Sitz wechseln"); }
		if (CommandType == MilSimTags::Command_Suppress) { return TEXT("Niederhalten"); }
		if (CommandType == MilSimTags::Command_Neutralize) { return TEXT("Unterdruecken"); }
		if (CommandType == MilSimTags::Command_Tactic) { return TEXT("Taktik"); }
		if (CommandType == MilSimTags::Command_Grenade) { return TEXT("Handgranate"); }
		if (CommandType == MilSimTags::Command_Smoke) { return TEXT("Nebelgranate"); }
		if (CommandType == MilSimTags::Command_LayMines) { return TEXT("Minen verlegen"); }
		if (CommandType == MilSimTags::Command_PlaceIED) { return TEXT("Sprengfalle legen"); }
		if (CommandType == MilSimTags::Command_Detonate) { return TEXT("Zuenden"); }
		if (CommandType == MilSimTags::Command_Occupy) { return TEXT("Gebaeude besetzen"); }
		if (CommandType == MilSimTags::Command_ClearBuilding) { return TEXT("Gebaeude raeumen"); }
		if (CommandType == MilSimTags::Command_Assembly) { return TEXT("Bereitstellen"); }
		if (CommandType == MilSimTags::Command_Secure) { return TEXT("Sichern"); }
		if (CommandType == MilSimTags::Command_Delay) { return TEXT("Verzoegern"); }
		if (CommandType == MilSimTags::Command_Fortify) { return TEXT("Stellung ausbauen"); }
		if (CommandType == MilSimTags::Command_Recon) { return TEXT("Aufklaeren"); }
		if (CommandType == MilSimTags::Command_Rally) { return TEXT("Sammeln"); }
		if (CommandType == MilSimTags::Command_Reserve) { return TEXT("Reserve"); }
		if (CommandType == MilSimTags::Command_Tow) { return TEXT("Anhaengen"); }
		if (CommandType == MilSimTags::Command_Unhitch) { return TEXT("Abkoppeln"); }
		if (CommandType == MilSimTags::Command_ToggleRelocate) { return TEXT("Stellungswechsel an/aus"); }
		if (CommandType == MilSimTags::Command_LayBridge) { return TEXT("Bruecke legen"); }
		if (CommandType == MilSimTags::Command_RecoverBridge) { return TEXT("Bruecke aufnehmen"); }
		if (CommandType == MilSimTags::Command_AttachOrg) { return TEXT("Unterstellen"); }
		if (CommandType == MilSimTags::Command_FormTaskForce) { return TEXT("Kampfgruppe bilden"); }
		if (CommandType == MilSimTags::Command_RestoreOrg) { return TEXT("Rueckfuehren"); }
		if (CommandType == MilSimTags::Command_CloseCombat) { return TEXT("Nahkampf"); }
		if (CommandType == MilSimTags::Command_Secondary) { return TEXT("Zusatzwaffe"); }
		if (CommandType == MilSimTags::Command_FireMission) { return TEXT("Feueranforderung"); }
		if (CommandType == MilSimTags::Command_FireSupport) { return TEXT("Feuerunterstuetzung"); }
		if (CommandType == MilSimTags::Command_CeaseFire) { return TEXT("Feuer einstellen"); }
		if (CommandType == MilSimTags::Command_AirStrike) { return TEXT("Luftunterstuetzung"); }
		if (CommandType == MilSimTags::Command_TrenchCover) { return TEXT("In Deckung"); }
		if (CommandType == MilSimTags::Command_TrenchReady) { return TEXT("Feuerbereit"); }
		if (CommandType == MilSimTags::Command_TrenchReverse) { return TEXT("Front umkehren"); }
		if (CommandType == MilSimTags::Command_TrenchBlock) { return TEXT("Abriegeln"); }
		return TEXT("?");
	}
}
