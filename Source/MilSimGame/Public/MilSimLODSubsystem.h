#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilSimLOD.h"
#include "MilSimLODSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilOrganizationSubsystem;

// Simulations-LOD (P3-M4): bestimmt je Schritt die Gefechtsrelevanz jedes obersten Verbandes (Abstand zum naechsten
// Gegnerverband Rand zu Rand, Kontakt) und daraus die Stufe jeder Einheit. Nur aus dem Simulationszustand ->
// reproduzierbar, kameraunabhaengig. Nutzer: Kampf (Zielsuche nur bei Gegner in Reichweite), Formation/Abstandshaltung
// (Navmesh-Pruefungen gestaffelt). Einheiten ohne Verband sind immer High.
UCLASS()
class MILSIMGAME_API UMilSimLODSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// Zu Beginn jedes Schritts (nach Befehlen/Formationszuordnung) aufrufen
	void UpdateStep(int64 StepIndex);

	// Zugriff je Einheitenindex des Speichers (Stand: aktueller Schritt); ausserhalb des Bereichs: High / 0
	EMilSimLOD GetLevel(int32 UnitIndex) const { return Levels.IsValidIndex(UnitIndex) ? Levels[UnitIndex] : EMilSimLOD::High; }
	float GetEnemyDistance(int32 UnitIndex) const { return EnemyDistances.IsValidIndex(UnitIndex) ? EnemyDistances[UnitIndex] : 0.f; }
	// Faellig fuer teure Pruefungen in diesem Schritt (gestaffelt nach Einheiten-ID)
	bool IsDue(int32 UnitIndex) const;
	int64 GetStepIndex() const { return StepIndex; }
	const FMilSimLODParams& GetParams() const { return Params; }

	// Einheiten je Stufe im aktuellen Schritt (High, Medium, Low)
	int32 NumAt(EMilSimLOD Level) const { return Counts[static_cast<int32>(Level)]; }

	// Oberster Verband hat Feindkontakt (mindestens ein Soldat mit Ziel; Stand der letzten vollstaendigen Bestimmung)
	bool IsRootInContact(FMilOrgId Root) const { return ContactRoots.Contains(Root); }

	// Oberste Verbaende mit Schwerpunkt/Radius/Fraktion (Stand der letzten Bestimmung, gleiche Reihenfolge)
	TConstArrayView<FMilOrgId> GetRoots() const { return RootScratch; }
	TConstArrayView<FMilOrgRelevanceInput> GetRootInputs() const { return InputScratch; }
	TConstArrayView<int32> GetRootUnitIndices(int32 RootIndex) const { return RootUnitIndices.IsValidIndex(RootIndex) ? TConstArrayView<int32>(RootUnitIndices[RootIndex]) : TConstArrayView<int32>(); }

private:
	FMilSimLODParams Params;
	int64 StepIndex = 0;
	TArray<EMilSimLOD> Levels;
	TArray<float> EnemyDistances;
	TArray<uint32> Keys;
	TMap<FMilOrgId, EMilSimLOD> OrgLevels;
	TSet<FMilOrgId> ContactRoots;
	int32 Counts[3] = {};

	// Puffer
	TArray<FMilOrgId> RootScratch;
	TArray<FMilOrgRelevanceInput> InputScratch;
	TArray<float> DistanceScratch;
	TArray<FMilUnitId> UnitScratch;
	TArray<TArray<int32>> RootUnitIndices;
	// Mitgliedschaft (oberste Verbaende -> Einheitenindizes) wird nur periodisch neu gesammelt
	int32 CachedUnitCount = -1;
	int64 MembershipBuiltStep = -1;
	static constexpr int32 MembershipRefreshInterval = 20;
	// Stufen/Abstaende werden nur jeden n-ten Schritt neu bestimmt (Reaktion auf Kontakt spaetestens nach 0,2 s)
	static constexpr int32 UpdateInterval = 4;
	void RebuildMembership();

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
};
