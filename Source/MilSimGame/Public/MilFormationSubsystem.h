#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilFormationLayout.h"
#include "MilFrontage.h"
#include "MilMovement.h"
#include "MilFormationTrail.h"
#include "MilDefileCrossing.h"
#include "MilFormationSubsystem.generated.h"

class UMilFormationDefinition;
class UMilOrganizationSubsystem;
class UMilUnitSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FMilUnitFormationEvent, FMilUnitId);

// Formationssystem: haelt fuer jede Einheit Anker und Sollversatz (FMilUnitFormationSlot im Einheitenspeicher)
// und bewegt Folger im festen Takt auf ihre Plaetze. Nur Wurzelanker (bzw. abgekoppelte Einheiten) folgen Pfaden.
UCLASS()
class MILSIMGAME_API UMilFormationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Simulation (vom UMilSimulationSubsystem): Zuordnungen bei Bedarf neu berechnen, Folger bewegen
	void RebuildIfDirty();
	// Frozen (optional, je Einheitenindex): 1 = starr mitgefuehrt (aggregierter Verband) -> folgt nicht einzeln
	void SimulateFollowStep(float StepSeconds, TConstArrayView<uint8> Frozen = {});
	void MarkDirty() { bDirty = true; }

	// Einheiten aus der Formation loesen (Einzelbefehl) bzw. wieder eingliedern
	void SetDetached(TConstArrayView<FMilUnitId> Units, bool bDetached);

	// Stellt einen Verband sofort in Formation auf (Mittelpunkt bei Origin, Blickrichtung = Origin-Yaw)
	// Je Einheitenindex: 1 = Navmesh-Pruefung erfolgt gestaffelt in der Folger-Pruefung (Simulations-LOD Medium/Low)
	TConstArrayView<uint8> GetDeferredValidationMask() const { return DeferredValidationMask; }

	// Zaehlt jede Neuberechnung der Formationszuordnung (Aggregation erkennt so Strukturaenderungen)
	int32 GetAssignmentRevision() const { return AssignmentRevision; }
	// Folger-Pruefung fuer diese Einheitenindizes ab ihrer aktuellen Position neu beginnen (nach Versetzen)
	void ResetValidatedPositions(TConstArrayView<int32> UnitIndices);

	// Bereitstellung beim Aufstellen ist dichter als die Gefechtsgliederung: Abstaende mit diesem Faktor.
	// Sobald sich ein Verband bewegt, gelten wieder die vollen Abstaende der Formation.
	static constexpr float DeploymentSpacingScale = 0.4f;

	// SpacingScale < 1 stellt dichter auf (Bereitstellung, s. DeploymentSpacingScale)
	void SnapOrgToFormation(FMilOrgId Org, const FTransform& Origin, float SpacingScale = 1.f);

	// Platzbedarf, den ein Bauplan beim Aufstellen einnehmen wird (Tiefe X, Breite Y in cm). Rechnet mit denselben
	// Regeln wie die Formation selbst (LayoutElements): Unterverbaende nebeneinander, darunter die Form der Ebene.
	// Wird fuer die Aufstellung im Raum gebraucht, bevor es die Verbaende gibt.
	FVector2D EstimateDeploymentFootprint(const class UMilOrgTemplate& Template, float SpacingScale = DeploymentSpacingScale) const;

	// Formationsdaten
	// Gewaehlte Formation, sofern fuer die Ebene erlaubt, sonst Ebenenstandard (F-M1); ohne Ersatzform in Bewegung
	FGameplayTag GetEffectiveFormationTag(FMilOrgId Org) const;
	FGameplayTag GetEffectiveVehicleFormationTag(FMilOrgId Org) const;
	// Tatsaechlich eingenommene Formation (Ersatzform, solange sich ein Verband mit Formation "nur im Stand" bewegt)
	FGameplayTag GetActiveFormationTag(FMilOrgId Org) const;
	// Formationskatalog der Ebene (F-M1); leer konfiguriert = alle bekannten Formationen des Bereichs
	TArray<FGameplayTag> GetAllowedFormations(FMilOrgId Org, bool bVehicle) const;
	bool IsFormationAllowed(FMilOrgId Org, const FGameplayTag& Formation) const;
	bool IsVehicleFormation(const FGameplayTag& Formation) const;
	// Formationsverband bewegt sich (Anker laeuft einen Pfad) - Grundlage der Ersatzform (F-M1)
	bool IsFormationRootMoving(FMilOrgId Org) const;
	// Ersatzform einer Formation "nur im Stand": MovingFormation der Definition, sonst Ebenenstandard (F-M1)
	FGameplayTag GetMovingFormationTag(FMilOrgId Org, const UMilFormationDefinition& Definition) const;
	// Fahrzeugformation des Verbandes als Fahrauftrag (F-M4); false, wenn keine konfiguriert ist
	bool GetVehicleFormationOrder(FMilOrgId Org, FMilVehicleFormationOrder& OutOrder) const;
	FMilFormationParams GetParamsForOrg(FMilOrgId Org) const;
	// Auftragsart fuer die Gefechtsbreite (eigener Auftrag, sonst der des naechsten Vorgesetzten)
	MilSim::Formation::EMilFrontageTask GetFrontageTask(FMilOrgId Org) const;
	const UMilFormationDefinition* FindDefinition(const FGameplayTag& FormationTag) const;
	// Formation fuer Schnelltaste Ziffernblock 1.. (Index 0 = Num1); nullptr, wenn nicht belegt
	const UMilFormationDefinition* GetHotkeyFormation(int32 Index) const;
	int32 NumHotkeyFormations() const { return HotkeyFormations.Num(); }

	// Folger hat seinen Platz bei stehendem Anker erreicht
	FMilUnitFormationEvent OnUnitFormationSettled;

	// Debug/Tests: interner Folgezustand einer Einheit als Text (leer, wenn sie kein Folger ist)
	FString DescribeFollower(FMilUnitId Unit) const;

	// FK-3 (docs/CONCEPT_FIX_CROSSINGS.md): Verband quert gerade eine Engstelle (Bruecke, Furt) in Reihe.
	// Unit = beliebige Einheit des Verbandes (Fuehrer oder Folger).
	bool IsUnitInDefile(FMilUnitId Unit) const;
	int32 NumActiveDefiles() const { return Defiles.Num(); }

private:
	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilSimLODSubsystem> SimLODSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilNavClearanceSubsystem> ClearanceSubsystem;

	UPROPERTY(Transient)
	TMap<FGameplayTag, TObjectPtr<const UMilFormationDefinition>> Definitions;

	UPROPERTY(Transient)
	TArray<TObjectPtr<const UMilFormationDefinition>> HotkeyFormations;

	// Ersatzform in Bewegung (F-M1): Formationswurzeln mit einer Formation "nur im Stand" im Teilbaum (bei der Neuberechnung
	// gesammelt) und die davon gerade bewegten; Pruefung alle StationaryCheckInterval Schritte
	FMilOrgId FindFormationRoot(FMilOrgId Org) const;
	void UpdateStationaryForms();
	mutable TSet<FMilOrgId> StationaryRoots;
	TSet<FMilOrgId> MovingRoots;
	static constexpr int64 StationaryCheckInterval = 5;

	// Navmesh-Bewusstsein der Folger: Umwege um Hindernisse, Plaetze aus Hindernissen verschieben,
	// Schritte ins Hindernis verhindern. Arrays je Folge-Eintrag (Index = FollowEntries).
	void UpdateFollowerRouting(float StepSeconds);
	void ValidateFollowerSteps();
	FVector ComputeSlotLocation(int32 EntryIndex) const;
	// Kurvenlaufen (K-M1): Spur je Anker (Einheitenindex), laeuft der Anker? Vor dem Folgeschritt fortgeschrieben
	void UpdateTrails();
	bool IsAnchorMoving(int32 AnchorIndex) const;
	FVector SlotFor(const MilSim::Movement::FFollowEntry& Entry, const FMilUnitTransform& Anchor, bool bAnchorMoving) const;
	// Spur je Einheitenindex (Leistung: kein Hash); Owner erkennt einen Indexwechsel (Entfernen tauscht Indizes)
	struct FTrailState
	{
		FMilUnitId Owner;
		MilSim::Formation::FTrail Trail;
		bool bWasMoving = false;
	};
	TArray<FTrailState> TrailOfUnit;
	TArray<int32> TrailOfIndex;					// Einheitenindex -> Index in TrailPointers (oder INDEX_NONE)
	TArray<uint8> MarchingOfIndex;				// Einheitenindex (Anker) -> 1, wenn der oberste Anker seiner Kette einen Pfad ablaeuft
	// Zuletzt berechneter Platz je Einheitenindex (Folgeschritt) -> Platzpruefungen nutzen ihn (Leistung, K-M1)
	mutable TArray<FVector> CachedSlotOfIndex;
	mutable TArray<uint8> CachedSlotValid;			// Einheitenindex -> Formationsrichtung (Wurzel: Blickrichtung; sonst Richtung des Ankers + Platzrichtung)
	TArray<const MilSim::Formation::FTrail*> TrailPointers;
public:
	// Restweg je Einheitenindex zum Formationsplatz aus dem letzten Folgeschritt (-1 = kein Folger), K-M2
	TConstArrayView<float> GetFollowRemaining() const { return FollowRemaining; }
private:
	TArray<float> FollowRemaining;

	TArray<MilSim::Movement::FFollowEntry> FollowEntries;
	TArray<FVector> SlotCorrections;
	TArray<float> RouteCheckTimers;
	TArray<uint8> NeedsRoute;
	TArray<FVector> PositionsBeforeFollow;
	// Simulations-LOD: zuletzt per Navmesh bestaetigte Position je Folge-Eintrag; Pruefung erst, wenn faellig
	TArray<FVector> LastValidated;
	TArray<FVector> RoutePointsScratch;
	// Stillstand je Folge-Eintrag (P4-M3): bei stehendem Anker ohne Fortschritt gilt der Platz nach StallSeconds als eingenommen
	TArray<float> StallTimers;
	// Je Folge-Eintrag: Einheitenindex des obersten Ankers der Kette (Pfadlaeufer)
	TArray<int32> ChainRootIndex;
	TArray<float> StallBestDistance;
	static constexpr float StallSeconds = 3.f;
	static constexpr float StallSecondsCrowded = 10.f;
	// Spreizung im Gefecht: letzter Schritt mit Feindkontakt je oberstem Verband, aktuell gespreizte Verbaende
	TMap<FMilOrgId, int64> LastContactStep;
	TSet<FMilOrgId> SpreadRoots;
	static constexpr int64 SpreadHoldSteps = 200; // 10 s bei 20 Hz
	static constexpr int64 SpreadCheckInterval = 20; // 1 s
	void UpdateContactSpread();
	void UpdateStalls(float StepSeconds);
	// Je Einheitenindex: 1 = Folger mit gestaffelter Pruefung (Abstandshaltung prueft nicht selbst)
	TArray<uint8> DeferredValidationMask;
	int32 AssignmentRevision = 0;
	// Folge-Eintraege ohne starr mitgefuehrte Einheiten (aggregierte Verbaende) und ihre Platzkorrekturen
	TArray<MilSim::Movement::FFollowEntry> ActiveEntriesScratch;
	TArray<FVector> ActiveCorrectionsScratch;
	// Je Einheitenindex: 1 = starr mitgefuehrt (aggregierter Verband), gilt waehrend SimulateFollowStep
	TConstArrayView<uint8> CurrentFrozen;
	TArray<int32> SettledScratch;
	TArray<float> SpeedFactorScratch;
	bool bDirty = true;
	// Ausfall seit der letzten Zuordnung (gebuendelte Neuberechnung)
	bool bCasualtyDirty = false;
	int32 CasualtyDeferSteps = 0;
	// P5-M0: oberste Verbaende, deren Zuordnung sich durch Ausfaelle/Spreizung geaendert hat (Teil-Neuberechnung);
	// bAllRootsDirty = Aenderung ohne bekannten Verband -> alle
	TSet<FMilOrgId> CasualtyDirtyRoots;
	bool bAllRootsDirty = false;
	void MarkRootDirtyForUnit(FMilUnitId Unit);
	// Sofort (naechster Schritt) neu zu berechnende oberste Verbaende (Befehle: Abkoppeln, Selbststaendigkeit, Formation)
	TSet<FMilOrgId> ImmediateDirtyRoots;
	FMilOrgId FindTopRoot(FMilOrgId Org) const;
	void MarkRootDirtyNow(FMilOrgId Org);
	// Neuberechnung: alle (TopRoots leer) oder nur die Teilbaeume der angegebenen obersten Verbaende
	void RebuildAssignments(TConstArrayView<FMilOrgId> TopRoots);
	static constexpr int32 CasualtyRebuildInterval = 4;

	// FK-3: Engstelle im Verband. Liegt eine Querung auf dem Weg des Fuehrers (oberster Anker einer Kette), stellen sich
	// alle Folger der Kette in Reihe auf seiner Spur an (Plaetze aus MilSim::Formation::DefileOffset) und kehren hinter
	// der Ausfahrt auf ihre Plaetze zurueck. Gefuehrt ueber Einheiten-IDs (Indizes wechseln beim Entfernen).
	struct FDefileState
	{
		FMilUnitId Root;
		int32 Structure = INDEX_NONE;
		MilSim::Formation::FDefile Defile;
		MilSim::Formation::FDefilePlan Plan;
		TArray<FMilUnitId> Queue;		// Folger in der Reihenfolge der Querung
		int64 StartStep = 0;
		int64 TimeoutSteps = 0;
	};
	TArray<FDefileState> Defiles;
	TArray<int32> DefileOfIndex;		// Einheitenindex -> Index in Defiles (Folger und Fuehrer), sonst INDEX_NONE
	TArray<int32> DefileQueueOfIndex;	// Einheitenindex -> Platz in der Reihe (Folger), sonst INDEX_NONE
	TArray<int32> DefileRootIndex;		// je Eintrag in Defiles: Einheitenindex des Fuehrers in diesem Schritt
	// Zuletzt gequerte Engstelle je Fuehrer (Bauwerksindex, Schritt): nicht gleich wieder erkennen
	TMap<FMilUnitId, TPair<int32, int64>> RecentDefiles;
	void UpdateDefiles(float StepSeconds);
	bool FindDefileAhead(int32 RootIndex, int32& OutStructure, MilSim::Formation::FDefile& OutDefile) const;
	static constexpr int64 DefileCheckInterval = 5;

	// Parameter (Phase 2 fest)
	float RouteCheckInterval = 0.5f;
	int32 MaxRouteRequestsPerStep = 16;
	FVector NavProjectionExtent = FVector(300.f, 300.f, 300.f);
};
