#pragma once

#include "CoreMinimal.h"
#include "MilIds.h"
#include "MilUnitData.h"
#include "MilUnitDefinition.h"
#include "MilCombatData.h"
#include "MilMorale.h"
#include "MilExperience.h"
#include "MilTraining.h"
#include "MilFatigue.h"
#include "MilWeaponDefinition.h"
#include "MilUnitStore.generated.h"

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitSpawnParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim", meta = (Categories = "MilSim.Role"))
	FGameplayTag Role;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FMilOrgId Org;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	float Yaw = 0.f;

	// Anfangs-Einsatzregel (leer = Feuer frei)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim", meta = (Categories = "MilSim.ROE"))
	FGameplayTag ROE;

	// Anfangshaltung (leer = Stehen)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim", meta = (Categories = "MilSim.Posture"))
	FGameplayTag Posture;
};

// Speicher aller simulierten Einheiten als parallele, dichte Arrays (Structure of Arrays).
// Index i in allen Arrays gehoert zur selben Einheit. Entfernen per Swap -> Indizes sind nicht stabil,
// nur IDs sind stabil. Gebuendelte Systeme iterieren direkt ueber die Arrays (spaeter: Mass-Chunks).
// Keine Welt, keine Actors -> ohne Welt testbar.
USTRUCT()
struct MILSIMCORE_API FMilUnitStore
{
	GENERATED_BODY()

	// Weapon = nullptr: Einheit ohne Waffe
	FMilUnitId Add(const FPrimaryAssetId& DefinitionId, const FMilUnitStats& Stats, const FMilUnitSpawnParams& Params,
		const FMilWeaponStats* Weapon = nullptr, int32 MagazineCount = 0);
	bool Remove(FMilUnitId Id);
	void Reset();

	// Speichern/Laden (SL-M1): Nach dem Einlesen der Felder die ID-Tabelle neu aufbauen und den ID-Allokator
	// nachziehen, damit neue Einheiten keine schon vergebene Nummer bekommen.
	void RebuildAfterLoad();

	int32 Num() const { return Identities.Num(); }
	// Belegter Speicher aller Fragment-Arrays inkl. innerer Arrays (Wegpunkte, Magazine) und ID-Tabelle, in Byte
	SIZE_T GetAllocatedSize() const;
	int32 IndexOf(FMilUnitId Id) const;
	bool Contains(FMilUnitId Id) const { return IdToIndex.Contains(Id); }

	// Zugriff per ID (nullptr, wenn unbekannt). Zeiger nur kurzfristig verwenden: Add/Remove invalidieren sie.
	const FMilUnitIdentity* FindIdentity(FMilUnitId Id) const;
	const FMilUnitTransform* FindTransform(FMilUnitId Id) const;
	const FMilUnitStats* FindStats(FMilUnitId Id) const;
	FMilUnitStats* FindStatsMutable(FMilUnitId Id);
	FMilUnitOrderState* FindOrderStateMutable(FMilUnitId Id);
	FMilUnitMovement* FindMovementMutable(FMilUnitId Id);
	FMilUnitTransform* FindTransformMutable(FMilUnitId Id);
	FMilUnitPath* FindPathMutable(FMilUnitId Id);
	const FMilUnitPath* FindPath(FMilUnitId Id) const;
	const FMilUnitOrderState* FindOrderState(FMilUnitId Id) const;
	const FMilUnitFormationSlot* FindFormationSlot(FMilUnitId Id) const;
	const FMilUnitPosture* FindPosture(FMilUnitId Id) const;
	FMilUnitPosture* FindPostureMutable(FMilUnitId Id);
	const FMilUnitHealth* FindHealth(FMilUnitId Id) const;
	FMilUnitHealth* FindHealthMutable(FMilUnitId Id);
	const FMilUnitWeaponState* FindWeaponState(FMilUnitId Id) const;
	FMilUnitWeaponState* FindWeaponStateMutable(FMilUnitId Id);
	const FMilWeaponStats* FindWeaponStats(FMilUnitId Id) const;
	// Schreibzugriff auf Waffenwerte nur fuer Tests/Debug (Werte stammen aus der Definition)
	FMilWeaponStats* FindWeaponStatsMutable(FMilUnitId Id);
	const FMilUnitCombat* FindCombat(FMilUnitId Id) const;
	FMilUnitCombat* FindCombatMutable(FMilUnitId Id);
	const FMilUnitMorale* FindMorale(FMilUnitId Id) const;
	FMilUnitMorale* FindMoraleMutable(FMilUnitId Id);
	const FMilUnitExperience* FindExperience(FMilUnitId Id) const;
	FMilUnitExperience* FindExperienceMutable(FMilUnitId Id);
	const FMilUnitTraining* FindTraining(FMilUnitId Id) const;	// Kapitel AU
	FMilUnitTraining* FindTrainingMutable(FMilUnitId Id);
	const FMilUnitSecondary* FindSecondary(FMilUnitId Id) const;
	const FMilUnitFatigue* FindFatigue(FMilUnitId Id) const;
	FMilUnitFatigue* FindFatigueMutable(FMilUnitId Id);
	FMilUnitSecondary* FindSecondaryMutable(FMilUnitId Id);
	// Handlungsfaehig (existiert und Zustand gesund/verwundet)
	bool CanAct(FMilUnitId Id) const;
	FMilUnitFormationSlot* FindFormationSlotMutable(FMilUnitId Id);

	// Mittelpunkt der Positionen der angegebenen (existierenden) Einheiten; false, wenn keine existiert
	bool ComputeCentroid(TConstArrayView<FMilUnitId> Units, FVector& OutCentroid) const;

	// Werte der aktuellen Haltung (Grundlast 4): wie MilSim::Posture::FindModifiers(Stats, Current), aber je Einheit
	// zwischengespeichert. Neu gesucht wird nach einem Haltungswechsel und nach FindStatsMutable; die Suche in
	// Stats.Postures liegt je Einheit auf dem Heap und kostete im Lastfall Fight rund 0,5 ms je Schritt. Nicht threadsicher.
	const FMilPostureModifiers& GetCurrentPostureModifiers(int32 Index) const;

	// Zu Beginn jedes Simulationsschritts: aktuelle Transforms als "vorherige" sichern (Interpolation der Darstellung)
	void CapturePreviousTransforms();

	// Array-Zugriff fuer gebuendelte Updates
	TConstArrayView<FMilUnitIdentity> GetIdentities() const { return Identities; }
	TConstArrayView<FMilUnitTransform> GetTransforms() const { return Transforms; }
	TConstArrayView<FMilUnitTransform> GetPreviousTransforms() const { return PreviousTransforms; }
	TConstArrayView<FMilUnitMovement> GetMovements() const { return Movements; }
	TConstArrayView<FMilUnitOrderState> GetOrderStates() const { return OrderStates; }
	TConstArrayView<FMilUnitStats> GetStats() const { return Stats; }
	TConstArrayView<FMilUnitPath> GetPaths() const { return Paths; }
	TConstArrayView<FMilUnitFormationSlot> GetFormationSlots() const { return FormationSlots; }
	TConstArrayView<FMilUnitHealth> GetHealth() const { return Health; }
	TConstArrayView<FMilUnitPosture> GetPostures() const { return Postures; }
	TConstArrayView<FMilUnitCombat> GetCombat() const { return Combat; }
	TConstArrayView<FMilUnitMorale> GetMorale() const { return Morale; }
	TConstArrayView<FMilUnitExperience> GetExperience() const { return Experience; }
	TConstArrayView<FMilUnitTraining> GetTraining() const { return Training; }
	TConstArrayView<FMilUnitSecondary> GetSecondary() const { return Secondary; }
	TConstArrayView<FMilUnitFatigue> GetFatigue() const { return Fatigue; }
	TConstArrayView<FMilUnitWeaponState> GetWeaponStates() const { return WeaponStates; }
	TConstArrayView<FMilWeaponStats> GetWeaponStats() const { return WeaponStats; }
	TArrayView<FMilUnitTransform> GetTransformsMutable() { return Transforms; }
	TArrayView<FMilUnitMovement> GetMovementsMutable() { return Movements; }
	TArrayView<FMilUnitOrderState> GetOrderStatesMutable() { return OrderStates; }
	TArrayView<FMilUnitPath> GetPathsMutable() { return Paths; }
	TArrayView<FMilUnitFormationSlot> GetFormationSlotsMutable() { return FormationSlots; }
	TArrayView<FMilUnitWeaponState> GetWeaponStatesMutable() { return WeaponStates; }
	TArrayView<FMilUnitPosture> GetPosturesMutable() { return Postures; }
	TArrayView<FMilUnitCombat> GetCombatMutable() { return Combat; }
	TArrayView<FMilUnitMorale> GetMoraleMutable() { return Morale; }
	TArrayView<FMilUnitExperience> GetExperienceMutable() { return Experience; }
	TArrayView<FMilUnitTraining> GetTrainingMutable() { return Training; }
	TArrayView<FMilUnitSecondary> GetSecondaryMutable() { return Secondary; }
	TArrayView<FMilUnitFatigue> GetFatigueMutable() { return Fatigue; }

private:
	UPROPERTY(SaveGame)
	TArray<FMilUnitIdentity> Identities;

	UPROPERTY(SaveGame)
	TArray<FMilUnitTransform> Transforms;

	// Stand des vorherigen Simulationsschritts (nur Darstellung, nicht gespeichert)
	UPROPERTY(Transient)
	TArray<FMilUnitTransform> PreviousTransforms;

	UPROPERTY(SaveGame)
	TArray<FMilUnitMovement> Movements;

	UPROPERTY(SaveGame)
	TArray<FMilUnitOrderState> OrderStates;

	UPROPERTY(SaveGame)
	TArray<FMilUnitPath> Paths;

	UPROPERTY(SaveGame)
	TArray<FMilUnitFormationSlot> FormationSlots;

	UPROPERTY(SaveGame)
	TArray<FMilUnitHealth> Health;

	UPROPERTY(SaveGame)
	TArray<FMilUnitPosture> Postures;

	UPROPERTY(SaveGame)
	TArray<FMilUnitCombat> Combat;

	UPROPERTY(SaveGame)
	TArray<FMilUnitMorale> Morale;

	UPROPERTY(SaveGame)
	TArray<FMilUnitExperience> Experience;	// Erfahrung (N-M1)

	UPROPERTY(SaveGame)
	TArray<FMilUnitTraining> Training;	// Ausbildung Handwerk/Koerper (Kapitel AU)

	UPROPERTY(SaveGame)
	TArray<FMilUnitSecondary> Secondary;	// Zusatzwaffe (E-M6)

	UPROPERTY(SaveGame)
	TArray<FMilUnitFatigue> Fatigue;	// Erschoepfung (UT-M4)

	UPROPERTY(SaveGame)
	TArray<FMilUnitWeaponState> WeaponStates;

	// Kopie der Waffenwerte je Einheit (spaeter Const-Shared-Fragment); gehoert in den Spielstand, weil
	// Ausruestung und Spezialisierung sie je Einheit veraendern (SL-M1)
	UPROPERTY(SaveGame)
	TArray<FMilWeaponStats> WeaponStats;

	// Kopie der Definitionswerte je Einheit (spaeter Const-Shared-Fragment)
	UPROPERTY(SaveGame)
	TArray<FMilUnitStats> Stats;

	TMap<FMilUnitId, int32> IdToIndex;

	// Zwischenspeicher zu GetCurrentPostureModifiers, parallel zu Stats (nicht gespeichert)
	mutable TArray<FMilPostureModifiers> PostureCache;
	mutable TArray<uint8> PostureCacheValid;

	UPROPERTY(SaveGame)
	FMilIdAllocator IdAllocator;
};
