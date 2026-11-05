#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilCover.h"
#include "MilIds.h"
#include "MilSpatialGrid.h"
#include "MilCoverSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilSimLODSubsystem;
class UMilOrganizationSubsystem;

// Deckung und Gefahr (P4-M7):
// - Deckungspunkte werden beim ersten Schritt mit fertigem Navmesh aus statischen Hindernissen erzeugt (Raender der
//   Hindernisse abgetastet, auf das Navmesh projiziert, Schutzrichtung zum Hindernis, Hoehe niedrig/hoch);
// - Gefahrenkarte je Fraktion (1 Hz): erkannte Gegner (Ziele eigener Soldaten), klingt ab;
// - Soldaten ohne Marschauftrag, die unterdrueckt sind oder deren Verband Feindkontakt hat, suchen gestaffelt (1 Hz,
//   nur Simulations-LOD High) die beste freie schuetzende Deckung im Umkreis (reserviert), laufen hin und knien hinter
//   niedriger Deckung; sie verlassen sie bei neuem Befehl, Ausfall oder 10 s Ruhe.
// Waehrenddessen sind sie von Formationsfolgen und Abstandshaltung ausgenommen (Maske je Einheitenindex).
UCLASS()
class MILSIMGAME_API UMilCoverSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void SimulateStep(float StepSeconds);
	void DrawDebug() const;

	// Je Einheitenindex: 1 = in/auf dem Weg zur Deckung (folgt nicht der Formation)
	TConstArrayView<uint8> GetCoverMask() const { return CoverMask; }
	const TArray<FMilCoverPoint>& GetCoverPoints() const { return Points; }
	bool IsUsingCover(FMilUnitId Unit) const { return Users.Contains(Unit); }
	// Index des genutzten Deckungspunktes (INDEX_NONE, wenn keiner)
	int32 GetCoverPointOf(FMilUnitId Unit) const;
	bool IsInCover(FMilUnitId Unit) const;
	const FMilThreatMap* FindThreatMap(const FGameplayTag& Faction) const { return ThreatMaps.Find(Faction); }
	// nur fuer Tests: Bedrohung von Hand eintragen (im Spiel fuellt UpdateThreatMaps die Karte aus den Zielen)
	void AddThreatForTest(const FGameplayTag& Faction, const FVector& Location, float Amount)
	{
		ThreatMaps.FindOrAdd(Faction).Add(Location, Amount);
	}

	// Punkte (neu) erzeugen; liefert die Anzahl
	int32 GeneratePoints();
	// Zusaetzliche Deckungspunkte (Bauwerke: Plaetze und Aussenwaende, ENG-M1/KA-M2); bleiben bei Neuerzeugung
	// erhalten. bProjectToNavmesh = true fuer Punkte im Gelaende (Wandpunkte): Sie gelten nur, wenn sie erreichbar
	// sind. Punkte im Bauwerk (Plaetze, auch in Obergeschossen und im Keller) werden nie projiziert.
	// Die Punkte werden gesammelt und das Punktraster hoechstens einmal je Schritt neu gebaut - eine Ortschaft
	// registriert Dutzende Bauwerke im selben Schritt, ein Rebuild je Bauwerk waere quadratisch.
	void AddPoints(TConstArrayView<FMilCoverPoint> NewPoints, bool bProjectToNavmesh = false);

	static constexpr float SearchRadius = 1500.f;
	static constexpr float ThreatRadius = 60000.f;
	static constexpr float CalmSecondsToLeave = 10.f;
	static constexpr int32 DecisionInterval = 20; // Schritte (1 Hz)
	// Sprengwirkung in der Naehe (KA-M5): Wie lange ein Einschlag die Deckungswahl nach unten zieht und in
	// welchem Umkreis er zaehlt
	static constexpr float BlastMemorySeconds = 8.f;
	static constexpr float BlastRadius = 3000.f;

private:
	struct FCoverUse
	{
		int32 Point = INDEX_NONE;
		FMilCommandId CommandAtEntry;
		float CalmSeconds = 0.f;
		bool bArrived = false;
	};

	void UpdateThreatMaps(float Seconds);
	// Gesammelte Punkte uebernehmen (projizieren, anhaengen, Raster einmal neu bauen)
	void FlushPendingPoints();
	void RebuildGrid();
	void UpdateUsers(float StepSeconds);
	void SeekCover();
	void Release(FMilUnitId Unit);

	TArray<FMilCoverPoint> Points;
	TArray<FMilCoverPoint> ExtraPoints;
	TArray<FMilCoverPoint> PendingPoints;
	TArray<uint8> PendingProject;
	TArray<uint8> Reserved;
	FMilSpatialGrid PointGrid;
	bool bGenerated = false;
	TMap<FMilUnitId, FCoverUse> Users;
	TArray<uint8> CoverMask;
	TMap<FGameplayTag, FMilThreatMap> ThreatMaps;
	int64 LocalStep = 0;
	// Einschlaege der letzten Sekunden (Ort, Restzeit): Steilfeuer und Handgranaten treiben die Soldaten nach
	// unten und nach innen, statt hinter die naechste Mauer
	TArray<TPair<FVector, float>> RecentBlasts;
	bool bBlastBound = false;

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilSimLODSubsystem> SimLODSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
};
