#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilWorldDescription.h"
#include "MilWorldGenerator.h"
#include "MilWorldSubsystem.generated.h"

class AMilTerrainActor;
class AMilRoadActor;
class AMilStructureActor;

// Weltbauer und Weltabfrage (Kapitel W, W-M1/W-M2). Build() macht aus einer Weltbeschreibung eine spielbare Karte:
// Gelaende (AMilTerrainActor), Strassen (AMilRoadActor), Bauwerke (AMilStructureActor); die Flaechenkarte beantwortet
// Untergrundabfragen (UMilSurfaceSubsystem fragt hier zuerst), das Hoehenfeld beantwortet Hoehe und Neigung
// (Fahrzeugbewegung, Freiraum-Cache). Ohne gebaute Welt verhalten sich alle Abfragen wie bisher.
// Weltbeschreibung in einer Karte (W-M1): Dieser Actor baut die Welt beim Start der Karte auf. So kommen Hand-Karten
// (Beschreibung im Asset) und spaeter die Generierung zur Laufzeit (W-M8) ueber denselben Weg. Das Navmesh entsteht
// dabei zur Laufzeit (RuntimeGeneration=Dynamic).
UCLASS()
class MILSIMGAME_API AMilWorldActor : public AActor
{
	GENERATED_BODY()

public:
	AMilWorldActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	TObjectPtr<UMilWorldDescription> Description;

protected:
	virtual void BeginPlay() override;
};

UCLASS()
class MILSIMGAME_API UMilWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// Karte aus der Beschreibung aufbauen; prueft zuerst (Validate). Bereits gebaute Teile werden vorher entfernt.
	bool Build(const UMilWorldDescription* Description, FString* OutReason = nullptr);
	// Welt zur Laufzeit erzeugen und aufbauen (W-M8): Beschreibung aus Startwert und Parametern, dann Build.
	// Dieselbe Pipeline wie im Commandlet - gleicher Startwert ergibt dieselbe Karte.
	bool GenerateAndBuild(const FMilWorldGenParams& Params, FMilWorldGenReport* OutReport = nullptr, FString* OutReason = nullptr);

	// Gebaute Teile entfernen (Gelaende, Strassen, Bauwerke dieser Welt)
	void Clear();

	const UMilWorldDescription* GetDescription() const { return Description.Get(); }
	bool HasRelief() const { return Description.IsValid() && Description->HeightField.IsValid(); }
	bool HasSurfaceMap() const { return Description.IsValid() && Description->SurfaceMap.IsValid(); }

	// Hoehe des Gelaendes (cm); ohne Welt der uebergebene Rueckfallwert
	float GetHeightAt(const FVector& Location, float Fallback = 0.f) const;
	// Neigung in Grad; ohne Welt 0 (ebene Karte)
	float GetSlopeDegreesAt(const FVector& Location) const;
	// Untergrund aus der Flaechenkarte; ohne Welt ein leeres Tag
	FGameplayTag GetSurfaceAt(const FVector& Location) const;

	// Grosse Karte (W-M3): Gelaendekacheln und Navmesh folgen den Einheiten; im Simulationstakt aufgerufen (1 Hz)
	void SimulateStep(float StepSeconds);
	bool IsStreaming() const { return Description.IsValid() && Description->bStreamTerrain; }
	// Navmesh nur um die Rufer (Spieltest-Befund S3-4/S3-5): Gemessen auf einer erzeugten Welt von 3 x 3 km -
	// das vollstaendige Navmesh war erst nach **sechs Minuten** fertig (79 von 81 Pruefpunkten; die beiden
	// uebrigen liegen im Wasser und sollen es bleiben). So lange gilt jede Stelle als unbegehbar: Pioniere
	// koennen nicht bauen, und die Wegsuche faellt auf die gerade Linie zurueck, die durch den See fuehrt.
	// Ab dieser Flaeche entsteht das Navmesh darum nur um Einheiten und Kamera - dort, wo der Spieler
	// arbeitet, steht es in Sekunden.
	bool UsesNavInvokers() const;
	// Abstand der Stuetzpunkte eines Strassenbandes (S3-7): 10 m. Das Band laeuft zwischen den Punkten
	// gerade - zu weit auseinander, und es schwebt ueber Senken bzw. steckt in Kuppen.
	static constexpr float RoadSampleCm = 1000.f;
	static constexpr float NavInvokerFromAreaSquareMeters = 1000000.f;	// 1 km x 1 km
	int32 NumInterestPoints() const { return InterestPoints.Num(); }
	int32 NumInvokers() const { return Invokers.Num(); }
	int32 NumStreamingChanges() const { return StreamingChanges; }
	// KG-M4: Strassenabschnitte nur um die Interessenpunkte (gestreamte Karten). bUnlimited baut alle faelligen auf
	// einmal (Laden), sonst nach Zeitbudget MilSim::Roads::StreamBudgetMs, die naechsten zuerst. Liefert die Zahl der
	// gebauten und abgebauten Abschnitte.
	int32 UpdateRoadStreaming(bool bUnlimited);
	// gebaute und alle Abschnitte ueber alle Strassen (Tests, Messung)
	void CountRoadChunks(int32& OutBuilt, int32& OutTotal) const;

	// Fernwegplanung (W-M3): grober Weg ueber ein Kostenraster aus Hoehenfeld, Flaechenkarte und Strassen; das
	// Navmesh uebernimmt die Feinplanung zwischen den Punkten. Liefert false, wenn es keinen groben Weg gibt.
	bool FindCoarsePath(const FVector& From, const FVector& To, float MaxSlopeDegrees, TArray<FVector>& OutPoints) const;
	// Kosten einer Zelle fuer die Fernwegplanung (0 = unpassierbar); oeffentlich fuer Tests und Debug-Anzeige
	float CoarseCost(const FVector& Location, float MaxSlopeDegrees) const;

	TConstArrayView<FMilWorldZone> GetZones() const;
	const FMilWorldZone* FindDeploymentZone(int32 Side) const;

	AMilTerrainActor* GetTerrain() const { return Terrain.Get(); }
	int32 NumBuiltRoads() const { return Roads.Num(); }
	int32 NumBuiltStructures() const;
	int32 NumInstancedStructures() const;
	int32 NumBuiltDepots() const { return Depots.Num(); }

	// Kapitel KE (KE-M4/KE-M5): Befestigungen und Minenfelder fertig setzen (ohne Bauzeit, mit Grabmaske und Navmesh
	// wie im Spiel). Eigentuemer ist die Fraktion der Seite aus der Aufstellung (ohne Aufstellung Blau/Rot), neutral
	// keiner. Die Front einer Linie zeigt von Rear[Seite] weg (eigener Aufstellungsraum), neutral von RearNeutral.
	// Auch ohne Weltbeschreibung nutzbar (feste Karten): die Hoehe kommt dann aus einem Strahl auf den Boden.
	// Liefert die Zahl gesetzter Bauwerke.
	int32 PlaceFortifications(TConstArrayView<FMilWorldFortification> InFortifications, TConstArrayView<FMilWorldMinefield> InMinefields,
		const FVector2D& RearBlue, const FVector2D& RearRed, const FVector2D& RearNeutral);
	// Bodenpunkt: Hoehenfeld, sonst Strahl nach unten (feste Karten), sonst Z = 0
	FVector GroundAt(const FVector2D& At) const;

	// Kantenlaenge einer Zelle der Fernwegplanung (200 m, Gefechtsbreite eines Zuges)
	static constexpr float CoarseCellSize = 20000.f;
	// Hoechstzahl Interessenpunkte (Einheitenhaufen, Kamera), die Gelaende und Navmesh nachziehen
	static constexpr int32 MaxInterestPoints = 24;	// kleinere Zellen (s. UpdateInterestPoints) brauchen mehr Rufer
	// Streaming nur jede Sekunde pruefen
	static constexpr float StreamingInterval = 1.f;

private:
	void UpdateInterestPoints();
	void UpdateInvokers();

	TWeakObjectPtr<const UMilWorldDescription> Description;
	UPROPERTY(Transient) TObjectPtr<UMilWorldDescription> GeneratedDescription;	// zur Laufzeit erzeugte Welt (W-M8)
	TWeakObjectPtr<AMilTerrainActor> Terrain;
	TArray<TWeakObjectPtr<AMilRoadActor>> Roads;
	TArray<TWeakObjectPtr<AMilStructureActor>> Structures;
	// Gelaendeobjekte als Instanzen (Hecken; Spieltest 2026-11-16)
	TWeakObjectPtr<class AMilInstancedStructures> InstancedStructures;
	TArray<TWeakObjectPtr<class AMilDepotActor>> Depots;
	TArray<TWeakObjectPtr<class AMilSurfaceVolume>> WaterVolumes;	// sperren das Wasser fuer die Wegsuche

	// Aus der Flaechenkarte Sperrquader ueber den Wasserflaechen bauen (zusammengefasste Rechtecke)
	void BuildWaterVolumes(const UMilWorldDescription& InDescription);

public:
	// Zahl der Wassersperren und Abfrage, ob ein Ort darin liegt (fuer Tests und Fehlersuche)
	int32 NumWaterVolumes() const { return WaterVolumes.Num(); }
	bool IsWaterBlockedAt(const FVector& Location) const;

private:
	TArray<FVector> InterestPoints;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Invokers;
	float StreamingCooldown = 0.f;
	int32 StreamingChanges = 0;
};
