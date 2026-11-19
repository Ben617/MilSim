#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilFormationLayout.h"
#include "MilIds.h"
#include "MilOrganizationModel.generated.h"

UENUM()
enum class EMilOrgResult : uint8
{
	Ok,
	InvalidId,
	NotFound,
	WouldCreateCycle,
	EchelonNotAllowed,
	UnitNotInSubtree,
};

MILSIMCORE_API const TCHAR* LexToString(EMilOrgResult Result);

// Eine Organisationseinheit (Trupp, Gruppe, Zug, ...). Ebene nur als Tag, Bedeutung kommt aus Daten.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilOrgNode
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilOrgId Id;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FString Name;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Echelon"))
	FGameplayTag Echelon;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilOrgId Parent;

	// Reihenfolge ist stabil (Einfuegereihenfolge) -> deterministische Iteration
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	TArray<FMilOrgId> Children;

	// Direkt zugeordnete Einheiten (nicht die der Untereinheiten)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	TArray<FMilUnitId> Units;

	// Direkt gefuehrte Fahrzeuge (P5-M2, personengebunden; zaehlen nicht als Soldaten)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	TArray<FMilVehicleId> Vehicles;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilUnitId Commander;

	// Rolle in der Doktrin (E-M9, aus dem Template), z. B. MilSim.OrgRole.FireSupport
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.OrgRole"))
	FGameplayTag DoctrineRole;

	// Gliederung (I-M1): Gattung (MilSim.Branch.*) und Kurzbezeichnung aus dem Template
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Branch"))
	FGameplayTag Branch;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FString ShortName;

	// Kapitel GS (2026-11-19): Herkunft auf der Weltkarte (FormationId der Gefechtsanfrage); leer bei Menuegefechten.
	// Der Gefechtsbericht spricht nur in diesen IDs.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FName OriginId;

	// Eigene Einsatzregel (K-M3); leer = uebernimmt die des Vorgesetzten
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.ROE"))
	FGameplayTag ROE;

	// Taktisches Profil (UT-M1): wie der Verband seine Auftraege ausfuehrt. Leer = uebernimmt das des
	// Vorgesetzten, ganz oben das Standardprofil aus den Projekteinstellungen.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	TSoftObjectPtr<class UMilTacticalProfile> Profile;

	// Einstellungen des Spielers zur Formation (UT-M7): Breite, Tiefe, Abstand, Schwerpunkt, Halten/Aufloesen,
	// Sammelpunkt. Anders als das Profil wird sie **nicht** vererbt - sie gilt genau fuer diesen Verband.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilFormationAdjust FormationAdjust;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilCommandId CurrentCommand;

	// true = Verband handelt selbststaendig (eigener Befehl) und ist nicht Teil der Formation seines Vorgesetzten
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	bool bIndependent = false;

	// Aktive Formation (leer = Standard der Hierarchieebene)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Formation"))
	FGameplayTag Formation;

	// Aktive Fahrzeugformation (leer = Standard der Hierarchieebene, F-M4)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Formation"))
	FGameplayTag VehicleFormation;

	// Kampf-, Versorgungs- und Einsatzstatus als Tags (MilSim.OrgStatus.*)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.OrgStatus"))
	FGameplayTagContainer StatusTags;
};

// Erlaubte Unterebenen je Ebene. Leere Regeln erlauben alles (unkonfiguriert).
USTRUCT()
struct MILSIMCORE_API FMilEchelonRules
{
	GENERATED_BODY()

	UPROPERTY()
	TMap<FGameplayTag, FGameplayTagContainer> AllowedChildren;

	bool IsEmpty() const { return AllowedChildren.IsEmpty(); }
	bool IsChildAllowed(const FGameplayTag& ParentEchelon, const FGameplayTag& ChildEchelon) const;
};

// Reines Datenmodell der Organisationshierarchie. Keine Welt, keine Actors.
// Haelt die Konsistenz: Baum ohne Zyklen, jede Einheit hoechstens in einer Organisation,
// Befehlshaber stets innerhalb des eigenen Teilbaums.
USTRUCT()
struct MILSIMCORE_API FMilOrganizationModel
{
	GENERATED_BODY()

	void SetEchelonRules(const FMilEchelonRules& InRules) { Rules = InRules; }
	const FMilEchelonRules& GetEchelonRules() const { return Rules; }

	// Legt eine Organisation an. Ungueltiger Parent -> neue Wurzel.
	EMilOrgResult AddOrg(const FString& Name, const FGameplayTag& Echelon, FMilOrgId Parent, FMilOrgId& OutId);
	// Rolle in der Doktrin (E-M9)
	void SetDoctrineRole(FMilOrgId Id, const FGameplayTag& Role) { if (FMilOrgNode* Node = Nodes.Find(Id)) { Node->DoctrineRole = Role; } }
	// Gliederung (I-M1): Gattung und Kurzbezeichnung aus dem Template
	void SetTemplateInfo(FMilOrgId Id, const FGameplayTag& Branch, const FString& ShortName)
	{
		if (FMilOrgNode* Node = Nodes.Find(Id)) { Node->Branch = Branch; Node->ShortName = ShortName; }
	}
	// Einsatzregel (K-M3): eigene Regel setzen (leer = uebernehmen); wirksame Regel = eigene oder die des naechsten Vorgesetzten
	// mit eigener Regel, sonst Fallback
	void SetOrgROE(FMilOrgId Id, const FGameplayTag& ROE) { if (FMilOrgNode* Node = Nodes.Find(Id)) { Node->ROE = ROE; } }
	// Kapitel GS: Herkunft auf der Weltkarte
	void SetOrgOriginId(FMilOrgId Id, FName OriginId) { if (FMilOrgNode* Node = Nodes.Find(Id)) { Node->OriginId = OriginId; } }
	// Taktisches Profil (UT-M1) als Pfad; leerer Pfad = erbt wieder vom Vorgesetzten. Der Pfad statt eines
	// Zeigers, weil der Knoten das Profil nur weich haelt (so steht im Spielstand sein Pfad).
	void SetOrgProfile(FMilOrgId Id, const FSoftObjectPath& Profile) { if (FMilOrgNode* Node = Nodes.Find(Id)) { Node->Profile = Profile; } }
	// Formationseinstellung (UT-M7)
	void SetOrgFormationAdjust(FMilOrgId Id, const FMilFormationAdjust& Adjust) { if (FMilOrgNode* Node = Nodes.Find(Id)) { Node->FormationAdjust = Adjust; } }
	FMilFormationAdjust GetOrgFormationAdjust(FMilOrgId Id) const { const FMilOrgNode* Node = Nodes.Find(Id); return Node ? Node->FormationAdjust : FMilFormationAdjust(); }
	FGameplayTag ResolveROE(FMilOrgId Org, const FGameplayTag& Fallback) const
	{
		for (int32 Guard = 0; Guard < 64 && Org.IsValid(); ++Guard)
		{
			const FMilOrgNode* Node = Nodes.Find(Org);
			if (!Node)
			{
				break;
			}
			if (Node->ROE.IsValid())
			{
				return Node->ROE;
			}
			Org = Node->Parent;
		}
		return Fallback;
	}

	// Entfernt die Organisation samt Teilbaum. Zugeordnete Einheiten werden freigegeben.
	EMilOrgResult RemoveOrg(FMilOrgId Id, TArray<FMilUnitId>* OutReleasedUnits = nullptr);

	// Haengt eine Organisation um. Ungueltiger NewParent -> wird Wurzel.
	EMilOrgResult SetParent(FMilOrgId Id, FMilOrgId NewParent);

	// Ordnet eine Einheit zu. Eine bereits zugeordnete Einheit wird verschoben.
	EMilOrgResult AssignUnit(FMilUnitId Unit, FMilOrgId Org);
	// Fahrzeug einer Organisation zuordnen (P5-M2); entfernt es aus der bisherigen
	EMilOrgResult AssignVehicle(FMilVehicleId Vehicle, FMilOrgId Org);
	void RemoveVehicle(FMilVehicleId Vehicle);
	FMilOrgId GetOrgOfVehicle(FMilVehicleId Vehicle) const;
	void CollectVehiclesRecursive(FMilOrgId Org, TArray<FMilVehicleId>& OutVehicles) const;
	void UnassignUnit(FMilUnitId Unit);

	// Befehlshaber muss im Teilbaum der Organisation liegen. Ungueltige ID entfernt den Befehlshaber.
	EMilOrgResult SetCommander(FMilOrgId Org, FMilUnitId Unit);

	EMilOrgResult SetFaction(FMilOrgId Org, const FGameplayTag& Faction, bool bRecursive = true);

	// Aktueller Auftrag einer Organisation (nur Verweis; der Befehl selbst liegt im Befehlssystem)
	EMilOrgResult SetCurrentCommand(FMilOrgId Org, FMilCommandId Command);
	// Entfernt den Auftrag bei allen Organisationen, die ihn tragen
	void ClearCommand(FMilCommandId Command);

	// Organisationen, deren Teilbaum mindestens eine Einheit hat und deren Einheiten alle in Units enthalten sind.
	// Reihenfolge: Tiefensuche ab den Wurzeln (deterministisch).
	void FindOrgsFullyCovered(TConstArrayView<FMilUnitId> Units, TArray<FMilOrgId>& OutOrgs) const;

	// Wie FindOrgsFullyCovered, aber nur die obersten (deren Elternteil nicht vollstaendig abgedeckt ist)
	void FindTopOrgsFullyCovered(TConstArrayView<FMilUnitId> Units, TArray<FMilOrgId>& OutOrgs) const;

	EMilOrgResult SetFormation(FMilOrgId Org, const FGameplayTag& Formation, bool bVehicle = false);

	// Verband selbststaendig fuehren bzw. wieder in die Formation des Vorgesetzten eingliedern
	EMilOrgResult SetIndependent(FMilOrgId Org, bool bIndependent);

	// Tiefste Organisation, die alle angegebenen Einheiten im Teilbaum enthaelt (ungueltig, wenn keine)
	FMilOrgId FindLowestCommonAncestor(TConstArrayView<FMilUnitId> Units) const;

	const FMilOrgNode* FindOrg(FMilOrgId Id) const { return Nodes.Find(Id); }
	FMilOrgId GetOrgOfUnit(FMilUnitId Unit) const;
	const TArray<FMilOrgId>& GetRootOrgs() const { return Roots; }
	int32 NumOrgs() const { return Nodes.Num(); }
	int32 NumAssignedUnits() const { return UnitToOrg.Num(); }

	// true, wenn Ancestor == Descendant oder Ancestor ein Vorfahr ist
	bool IsInSubtree(FMilOrgId Ancestor, FMilOrgId Descendant) const;

	// Alle Einheiten des Teilbaums, Tiefensuche in stabiler Reihenfolge
	void CollectUnitsRecursive(FMilOrgId Org, TArray<FMilUnitId>& OutUnits) const;
	void CollectSubtree(FMilOrgId Org, TArray<FMilOrgId>& OutOrgs) const;

	int32 GetDepth(FMilOrgId Org) const;

	void Reset();

private:
	FMilOrgNode* FindOrgMutable(FMilOrgId Id) { return Nodes.Find(Id); }
	void DetachFromParent(FMilOrgNode& Node);
	// Liefert true, wenn der Teilbaum vollstaendig abgedeckt ist; zaehlt Einheiten im Teilbaum
	bool CollectCovered(FMilOrgId Org, const TSet<FMilUnitId>& Units, TArray<FMilOrgId>& OutOrgs, int32& OutUnitCount) const;
	// Entfernt Befehlshaber in StartOrg und dessen Vorfahren, die nicht mehr im jeweiligen Teilbaum liegen
	void ClearInvalidCommanders(FMilOrgId StartOrg);

	UPROPERTY(SaveGame)
	TMap<FMilOrgId, FMilOrgNode> Nodes;

	UPROPERTY(SaveGame)
	TMap<FMilUnitId, FMilOrgId> UnitToOrg;

	UPROPERTY(SaveGame)
	TMap<FMilVehicleId, FMilOrgId> VehicleToOrg;

	UPROPERTY(SaveGame)
	TArray<FMilOrgId> Roots;

	UPROPERTY(SaveGame)
	FMilIdAllocator OrgIdAllocator;

	UPROPERTY()
	FMilEchelonRules Rules;
};
