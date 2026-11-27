#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilUnitStore.h"
#include "MilUnitSubsystem.generated.h"

class UMilUnitDefinition;

DECLARE_MULTICAST_DELEGATE_OneParam(FMilUnitEvent, FMilUnitId);
// Einheit, alter Zustand, neuer Zustand (MilSim.Condition.*)
DECLARE_MULTICAST_DELEGATE_ThreeParams(FMilUnitConditionEvent, FMilUnitId, const FGameplayTag&, const FGameplayTag&);

// Besitzt den Simulationszustand aller Einheiten einer Welt. Einzige Wahrheit fuer Position,
// Bewegung und Auftragszustand; Actors sind nur Darstellung (siehe UMilRepresentationSubsystem).
UCLASS()
class MILSIMGAME_API UMilUnitSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

	FMilUnitId CreateUnit(const UMilUnitDefinition& Definition, const FMilUnitSpawnParams& Params);
	bool RemoveUnit(FMilUnitId Id);

	// Schaden anwenden (einziger Weg, Lebenspunkte zu aendern). Bei Ausfall: Bewegung stoppen, Ereignis senden.
	void ApplyDamage(FMilUnitId Id, float Damage);

	// Erfahrung (N-M1/N-M3): Definition (Einstellungen), Stufe setzen, Punkte hinzufuegen (true = Aufstieg)
	const class UMilExperienceDefinition* GetExperienceDefinition() const;
	void SetExperienceLevel(FMilUnitId Id, int32 Level);
	bool AddExperience(FMilUnitId Id, float Points);
	// Anzeige: Stufenname bzw. Kurzzeichen ("" ohne Definition)
	FString GetExperienceName(FMilUnitId Id, bool bShort = false) const;
	DECLARE_MULTICAST_DELEGATE_TwoParams(FMilExperienceEvent, FMilUnitId /*Unit*/, int32 /*NewLevel*/);
	FMilExperienceEvent OnExperienceLevelUp;

	// Kapitel AU: Ausbildung Handwerk und Koerper. Die Koerperstufe wirkt ueber die Werte der Einheit (Tempo,
	// Erschoepfung) und wird bei einem Wechsel umgerechnet; das Handwerk ueber die Faktoren im Speicher.
	const class UMilTrainingDefinition* GetTrainingDefinition() const;
	void SetCraftLevel(FMilUnitId Id, int32 Level);
	void SetPhysicalLevel(FMilUnitId Id, int32 Level);
	bool AddCraftPoints(FMilUnitId Id, float Points);
	// Kapitel G: Koerperstufe nach den Punkten anheben (Punkte bleiben erhalten); true bei Aufstieg
	bool RaisePhysicalLevelFromPoints(FMilUnitId Id);
	FString GetCraftName(FMilUnitId Id, bool bShort = false) const;
	FString GetPhysicalName(FMilUnitId Id, bool bShort = false) const;
	FMilExperienceEvent OnCraftLevelUp;
	FMilExperienceEvent OnPhysicalLevelUp;	// Kapitel G

	// Aufgeben (N-M6): Soldat gilt als gefangen (nicht mehr handlungsfaehig, kein Ziel mehr)
	void CaptureUnit(FMilUnitId Id);
	// Zusatzwaffe zuweisen (E-M6; nullptr = ablegen), z. B. Ausruestung im Spiel bzw. in Tests
	bool SetSecondaryWeapon(FMilUnitId Id, const UMilWeaponDefinition* Weapon, int32 Ammo);
	// Spezialisierung (E-M7): Definition der Einheit und ihre Faehigkeiten (Required leer = immer erfuellt)
	const UMilUnitDefinition* FindDefinition(FMilUnitId Id) const;
	bool HasAnyAbility(FMilUnitId Id, const FGameplayTagContainer& Required) const;

	// Staerke (E-M1): Soll = alle Einheiten (auch ausgefallene), Ist = handlungsfaehig; Aufteilung der Ausfaelle
	struct FStrength
	{
		int32 Target = 0;		// Soll
		int32 Active = 0;		// Ist (handlungsfaehig)
		int32 Wounded = 0;		// davon verwundet
		int32 Incapacitated = 0;
		int32 Dead = 0;
		int32 Captured = 0;
		float Fraction() const { return Target > 0 ? static_cast<float>(Active) / Target : 0.f; }
	};
	FStrength ComputeStrength(TConstArrayView<FMilUnitId> Units) const;
	// Je Fraktion (Reihenfolge des ersten Auftretens im Speicher)
	void ComputeFactionStrengths(TArray<TPair<FGameplayTag, FStrength>>& Out) const;

	const FMilUnitStore& GetStore() const { return Store; }
	// Schreibzugriff nur fuer Simulationssysteme (Bewegung, Befehle), nicht fuer UI
	FMilUnitStore& GetStoreMutable() { return Store; }

	FMilUnitEvent OnUnitCreated;
	FMilUnitEvent OnUnitRemoved;
	FMilUnitConditionEvent OnUnitConditionChanged;

private:
	UPROPERTY()
	FMilUnitStore Store;

	UPROPERTY(Transient)
	mutable TObjectPtr<const class UMilExperienceDefinition> ExperienceDefinition;
	// Erzeugte Einheitentypen (Asset-ID -> Definition), fuer Faehigkeiten und Anzeige
	UPROPERTY(Transient) TMap<FPrimaryAssetId, TObjectPtr<const UMilUnitDefinition>> Definitions;
	mutable bool bExperienceLoaded = false;
	UPROPERTY(Transient)
	mutable TObjectPtr<const class UMilTrainingDefinition> TrainingDefinition;
	mutable bool bTrainingLoaded = false;
	// Koerperfaktoren auf die Werte einer Einheit anwenden (Faktor bzw. Verhaeltnis neu/alt)
	static void ScalePhysicalStats(FMilUnitStats& Stats, float Speed, float FatigueGain, float Recovery);
};
