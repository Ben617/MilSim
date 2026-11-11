#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilOrganizationModel.h"
#include "MilOrganizationSubsystem.generated.h"

class UMilOrgTemplate;
class UMilEchelonDefinition;

DECLARE_MULTICAST_DELEGATE(FMilHierarchyChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FMilOrgLayoutChanged, FMilOrgId);
// Befehlshaber eines Verbandes ausgefallen und ersetzt (Verband, bisheriger, neuer - ungueltig, wenn keiner)
DECLARE_MULTICAST_DELEGATE_ThreeParams(FMilCommanderLost, FMilOrgId, FMilUnitId, FMilUnitId);

// Haelt die Organisationshierarchie einer Welt und erzeugt Verbaende aus Templates.
UCLASS()
class MILSIMGAME_API UMilOrganizationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Erzeugt Organisation und Einheiten. Aufstellung Phase 1: Raster um Origin (Formationen folgen in M6).
	FMilOrgId SpawnFromTemplate(const UMilOrgTemplate& Template, const FGameplayTag& Faction, const FTransform& Origin, float UnitSpacing);

	// Taktisches Profil (UT-M1): Das wirksame Profil eines Verbandes ist sein eigenes, sonst das des naechsten
	// Vorgesetzten, der eines gesetzt hat, sonst das Standardprofil aus den Projekteinstellungen. Liefert
	// nullptr, wenn es gar keins gibt (dann gelten die Grundwerte der Systeme).
	const class UMilTacticalProfile* GetEffectiveProfile(FMilOrgId Org) const;
	// Profil eines Verbandes setzen (nullptr = erbt wieder vom Vorgesetzten)
	void SetProfile(FMilOrgId Org, const class UMilTacticalProfile* Profile);
	// Wirksames Profil der Einheit ueber ihren Verband
	const class UMilTacticalProfile* GetProfileOfUnit(FMilUnitId Unit) const;
	// Soft-Zeiger auf ein Profil aufloesen, mit eigenem Merker (GR-M4, 2026-11-11). LoadSynchronous() je Soldat und
	// Schritt war im laufenden Spiel 13-mal so teuer wie im Lastfall ohne Grafik: Der Merker im Soft-Zeiger
	// verfaellt, sobald irgendwo ein Objekt geladen wird, und dann sucht jeder Aufruf das Profil ueber den Pfad.
	const class UMilTacticalProfile* ResolveProfile(const TSoftObjectPtr<class UMilTacticalProfile>& Profile) const;

	const FMilOrganizationModel& GetModel() const { return Model; }
	FMilOrganizationModel& GetModelMutable() { return Model; }

	// Auftrag an alle Organisationen haengen, deren Einheiten vollstaendig im Befehl enthalten sind
	void AssignCommandToCoveredOrgs(FMilCommandId Command, TConstArrayView<FMilUnitId> Units);
	void ClearCommand(FMilCommandId Command);

	// Formation eines Verbandes setzen (leerer Tag = Standard der Ebene)
	void SetOrgFormation(FMilOrgId Org, const FGameplayTag& Formation, bool bVehicle = false);

	// Verband fuer einen eigenen Befehl aus der Formation des Vorgesetzten loesen und alle eigenen
	// Unterverbaende wieder eingliedern (oberste Verbaende sind nie "selbststaendig")
	void TakeCommandOf(FMilOrgId Org);

	// Neuen Verband der Ebene Echelon aus den Einheiten bilden, unter dem tiefsten gemeinsamen Vorfahren,
	// dessen Ebenenregeln das erlauben. Erste Einheit wird Befehlshaber. Liefert ungueltige ID bei Fehler.
	FMilOrgId FormTeam(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Echelon);

	const UMilEchelonDefinition* FindEchelonDefinition(const FGameplayTag& Echelon) const;
	// z. B. "Zug > 2. Gruppe > 1. Trupp"
	FString GetOrgPath(FMilOrgId Org) const;
	// Unterstellen und Kampfgruppen (Kapitel D, D-M5): Herkunft wird gemerkt; Rueckfuehren stellt sie wieder her
	EMilOrgResult AttachOrg(FMilOrgId Org, FMilOrgId NewParent);
	// Unterstellen unter den Verband einer Einheit: von deren Verband aufwaerts der erste, der Org als Unterverband aufnehmen darf
	FMilOrgId FindAttachParent(FMilOrgId Org, FMilUnitId TargetUnit) const;
	// Kampfgruppe: neuer Verband eine Ebene ueber den Mitgliedern unter deren gemeinsamem Elternverband; liefert ihn (ungueltig = nicht moeglich)
	FMilOrgId FormTaskForce(TConstArrayView<FMilOrgId> Orgs, const FString& Name = FString());
	// Rueckfuehren: Kampfgruppe aufloesen bzw. unterstellten Verband zur Herkunft zurueck
	bool RestoreOrg(FMilOrgId Org);
	bool IsTaskForce(FMilOrgId Org) const { return TaskForces.Contains(Org); }
	FMilOrgId GetOriginalParent(FMilOrgId Org) const { const FMilOrgId* P = OriginalParents.Find(Org); return P ? *P : FMilOrgId(); }
	bool IsAttached(FMilOrgId Org) const { return OriginalParents.Contains(Org); }

	// Struktur der Hierarchie hat sich geaendert (neue/entfernte Organisationen)
	FMilHierarchyChanged OnHierarchyChanged;
	// Formation oder Selbststaendigkeit eines Verbandes geaendert (P5-M0: Empfaenger rechnen nur dessen obersten Verband neu)
	FMilOrgLayoutChanged OnOrgLayoutChanged;
	FMilCommanderLost OnCommanderLost;

	// Hierarchie ins Log schreiben (Konsole: MilSim.Debug.DumpOrgs)
	void DumpToLog() const;

	// Befehlshaber-Nachfolge (P4-M2) fuer alle Verbaende, die Unit fuehrt (bei Ausfall automatisch)
	void ApplySuccession(FMilUnitId Unit);

private:
	void DumpOrgRecursive(FMilOrgId Org, int32 Depth) const;
	void HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After);

	UPROPERTY()
	FMilOrganizationModel Model;

	UPROPERTY(Transient)
	TMap<FGameplayTag, TObjectPtr<const UMilEchelonDefinition>> EchelonDefinitions;

	int32 FormedTeamCounter = 0;
	// D-M5: Herkunft unterstellter Verbaende, Kampfgruppen
	TMap<FMilOrgId, FMilOrgId> OriginalParents;
	TSet<FMilOrgId> TaskForces;
	int32 TaskForceCounter = 0;

private:
	struct FProfileCacheEntry
	{
		FSoftObjectPath Path;
		TWeakObjectPtr<const class UMilTacticalProfile> Profile;
	};
	// wenige Eintraege (so viele, wie es Profile gibt): lineare Suche
	mutable TArray<FProfileCacheEntry> ProfileCache;
};
