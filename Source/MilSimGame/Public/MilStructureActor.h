#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "MilBuildingLayout.h"
#include "MilTrenchMesh.h"
#include "MilStructureActor.generated.h"

class UMilStructureDefinition;
class UStaticMeshComponent;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;

// K7-4: Stueck eines Grabennetzes (Linie, Querschnitt, Bereich der Bogenlaenge, Stirnwaende)
struct FMilTrenchSlice
{
	TSharedPtr<const MilSim::TrenchMesh::FLine> Line;
	MilSim::TrenchMesh::FProfile Profile;
	float S0 = 0.f, S1 = 0.f, SCenter = 0.f;
	bool bEnd0 = false, bEnd1 = false;
	// K7-5: ueberbaut (Einbau "hinein") - im Grundriss des Bauwerks keine Grabenwaende [CoverA, CoverB] bzw. keine
	// Grube [DigCoverA, DigCoverB]; ausserhalb bleibt der Graben
	bool bCover = false;
	float CoverA = 0.f, CoverB = 0.f, DigCoverA = 0.f, DigCoverB = 0.f;
};

// Bauwerk im Szenario (ENG-M1, PLATZHALTER-Darstellung): Quader in der Groesse des Grundrisses. Meldet sich beim
// Pioniersystem an; Schutz, Plaetze und Zustand leben dort. Kein Takt.
// Gebaeude mit Geschossen werden seit S-M1 aus Bauteilen zusammengesetzt (MilSim::Parts): Waende mit Oeffnungen,
// Geschossdecken, Innenwaende aus dem Grundriss, Treppe, Dach - je Werkstoff ein Instanzsatz. Der Quader bleibt
// dabei als unsichtbarer Koerper fuer Sicht- und Schussabfragen bestehen (Oeffnungen in der Kollision: S-M2).
UCLASS()
class MILSIMGAME_API AMilStructureActor : public AActor
{
	GENERATED_BODY()

public:
	// KG-M3: Bauwerke werden bis zu dieser Entfernung von der Kamera gezeichnet (nur Bild)
	static constexpr float StructureDrawDistanceCm = 800000.f;

	AMilStructureActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	TObjectPtr<const UMilStructureDefinition> Definition;

	// leer = neutral (jede Seite kann es nutzen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "1"))
	float BuildProgress = 1.f;

	int32 GetStructureIndex() const { return StructureIndex; }
	// FW-M4: Grabenstueck, an das gebaut wurde - 1 ueberbaut (Modell aus, Grube bleibt), 2/3 Abzweig vorn/hinten
	// (Modell <Definition>_JunctionFront bzw. _JunctionRear mit Oeffnung in der Wand)
	void SetTrenchVariant(uint8 Variant);
	// K7-4: Grabenabschnitt als Stueck des durchgehenden Grabennetzes zeichnen (statt des festen Modells)
	void SetTrenchSlice(const FMilTrenchSlice& InSlice);
	// Benutzer 2026-12-01: Stueck neu zeichnen (ein Abzweig der Linie hat sich geaendert)
	void RefreshTrenchSlice();
	bool HasTrenchSlice() const { return Slice.Line.IsValid(); }
	int32 GetSliceTriangles() const { return SliceTriangles; }
	bool IsSliceShown() const;
	// K7-5: Bereich des Bauwerks, das den Abschnitt ueberbaut (Bogenlaengen); ohne Aufruf wird er ganz ausgeblendet
	void SetTrenchCover(float CoverA, float CoverB, float DigCoverA, float DigCoverB);
	// K7-5: Einbau-Variante (0 frei, 1/2 hinein flach/tief, 3/4 Tuer zum Verbindungsgraben flach/tief) - Modell
	// <Definition>_InShallow, _InDeep, _DoorShallow, _DoorDeep
	void SetAttachVariant(uint8 Variant);
	uint8 GetAttachVariant() const { return AttachVariant; }
	uint8 GetTrenchVariant() const { return TrenchVariant; }
	// Baustelle (ENG-M2): Hoehe der Darstellung nach Fortschritt (mindestens 10 %)
	void SetVisualProgress(float Progress);
	// Zerstoert (ENG-M3): flach, dunkel (Truemmer-Platzhalter); gibt es im Katalog ein Modell <Definition>_Destroyed
	// (Kapitel BR: eingestuerzte Bruecke), zeigt es dieses
	void SetDestroyedVisual();
	// Kapitel BR: wieder instand gesetzt - unbeschaedigte Darstellung
	void SetRestoredVisual();
	// Kapitel BR: gesprengte Bruecke - Grundriss ohne die Auflager fuer das Navmesh sperren (true) bzw. freigeben
	void SetGapBlocked(bool bBlocked);
	// Gebaeude (H-M4): Truemmerhaufen - keine Waende mehr (Sicht frei), Navmesh fuer Fahrzeuge gesperrt, Infanterie passiert
	void SetRubble();
	bool IsRubbleShown() const { return bRubbleShown; }	// ZG-M9 (Test)
	// Kapitel ZG (ZG-M1): Einsturz mit Physik (nur Bild) - die Bauteile oberhalb von MinFloor (0 = alle) fallen als
	// Stuecke (UMilDebrisSubsystem). Liefert die Zahl der Stuecke.
	int32 CollapseParts(int32 MinFloor);
	// ZG-M2: Brueckendeck zerfaellt in Felder (je etwa DeckSegmentCm), die Mittelfelder fallen, die Auflager an den
	// Ufern (BearingCm) bleiben; Spritzwasser. Nur Bild. Liefert die Zahl der Stuecke.
	int32 CollapseBridgeDeck();
	static constexpr float DeckSegmentCm = 600.f;
	static constexpr float BearingCm = 400.f;
	// Ort des letzten schweren Treffers: die Stuecke fallen von ihm weg (vom Pioniersystem gesetzt)
	void SetCollapseFrom(const FVector& Location) { CollapseFrom = Location; bHasCollapseFrom = true; }
	// Gebaeude (H-M4): teilweise eingestuerzt - nur noch Floors Geschosse
	void SetStandingFloors(int32 Floors);
	// Sichtbarer Schaden (S-M8): 0 heil, 1 beschaedigt (Loecher in den Waenden, Scheiben hin), 2 schwer beschaedigt;
	// mit Bauteilsatz fallen Wandstuecke heraus und die Farben werden rauchig
	void SetDamageVisual(uint8 Stage);
	uint8 GetDamageVisual() const { return DamageVisual; }
	// Begehbare Gebaeude (H2-M4): Schnittansicht beim Hineinzoomen - Wuerfel ausgeblendet, Grundriss des Erdgeschosses als niedrige Waende
	void SetCutaway(bool bCut);
	// Schnittansicht 2.0 (S-M5): stufenweise - Floors sichtbare Geschosse, darueber wird abgetragen (Dach zuerst).
	// -1 = volles Gebaeude. Die Waende des obersten sichtbaren Geschosses bleiben halbhoch, damit man hineinsieht.
	void SetCutawayFloors(int32 Floors);
	int32 GetCutawayFloors() const { return CutawayFloors; }
	// FW-M5: eingegrabene Bauwerke (keine Geschosse) - Decke und Erdabdeckung abnehmen (Modell <Definition>_Cut), damit man
	// die Insassen sieht. Ohne _Cut-Modell bleibt alles, wie es ist. Meldet den Zustand an das Pioniersystem.
	void SetRoofCut(bool bCut);
	bool IsRoofCut() const { return bRoofCut; }
	int32 GetFloors() const;
	// Brand (H2-M6, PLATZHALTER): orangefarbener Flammenquader auf dem Dach, Groesse nach Intensitaet (0 = aus)
	void SetFireVisual(float Intensity);
	bool IsCutaway() const { return bCutaway; }

	// S-M2: Liegt der Weltpunkt in einer Oeffnung (Fenster, Tuer) der Aussenwand? Sicht und Schuss gehen dort
	// hindurch, obwohl der Koerper des Gebaeudes getroffen wurde. Geschlossene, verbarrikadierte Oeffnungen
	// sperren wie Wand (S-M3).
	bool IsOpeningAt(const FVector& WorldPoint) const;

	// S-M3: Zustand der Oeffnungen (offen, Tuer zu, verbarrikadiert, Mauerbruch)
	int32 FindOpeningAt(const FVector& WorldPoint, float Margin = 0.f) const;	// Index in GetOpenings, sonst INDEX_NONE
	EMilOpeningState GetOpeningState(int32 Index) const;
	void SetOpeningState(int32 Index, EMilOpeningState State);
	// Mauerbruch an diesem Weltpunkt (Sprengladung, Panzerfaust, Fahrzeug): neue, dauerhaft offene Luecke
	int32 AddBreach(const FVector& WorldPoint);
	// Oeffnungen des Gebaeudes: die des Grundrisses, danach die Mauerbrueche
	TArray<FMilBuildingOpening> GetOpenings() const;
	int32 NumBreaches() const { return Breaches.Num(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void UpdateMesh();

	// GR-M2: Meshes und Bauteilmaterial aus den Darstellungssaetzen (einmalig, aus UpdateMesh)
	void ApplyVisuals();
	bool bVisualsApplied = false;
	// Sperre (ENG-M4): Navmesh-Flaeche ein/aus; liefert true, wenn sich etwas geaendert hat
	bool ApplyNavigation(bool bActive);
public:
	// vom Pioniersystem: Sperre fertig bzw. zerstoert -> Navmesh neu
	void SetObstacleActive(bool bActive);
private:
	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UBoxComponent> NavBox;
	// N-1: Navmesh-Flaeche UMilNavArea_Bridge auf dem Deck (nur Bruecken, nur intakt und fertig)
	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> DeckBox;
	void SetDeckNavigation(bool bActive);

	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// Gebaeude (H-M1, PLATZHALTER): dunkle Marken an Fenstern und Tueren (nur noch fuer Bauwerke ohne Bauteilsatz)
	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UInstancedStaticMeshComponent> Openings;

	// Bauteile des Gebaeudes (S-M1): ein Instanzsatz je Werkstoff (Putz, Beton, Ziegel, Holz, Erde, Sandsack, Glas)
	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> PartSets;
	bool bHasParts = false;

	// Gebaeude aus Bauteilen aufbauen (StandingFloors < 0 = alle Geschosse); liefert false, wenn es kein Gebaeude ist
	bool BuildParts(int32 StandingFloors);
	void ClearParts();

	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UInstancedStaticMeshComponent> FloorPlan;

	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UStaticMeshComponent> Flames;

	// Kapitel FM: echtes Modell der Feldbefestigung bzw. des Gelaendeobjekts (Katalog UMilSimSettings::StructureModels).
	// Sichtbar nur fertig und unbeschaedigt; Schaden, Zerstoerung und Truemmer zeigen weiter die Bauteile bzw. den Quader.
	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UStaticMeshComponent> Model;
	bool bModelShown = false;
	uint8 TrenchVariant = 0;
	bool bRoofCut = false;	// FW-M5
	uint8 AttachVariant = 0;	// K7-5
	// K7-4: Grabennetz
	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UProceduralMeshComponent> SliceMesh;
	FMilTrenchSlice Slice;
	bool bSliceBuilt = false;
	uint8 SliceVariant = 255;
	int32 SliceTriangles = 0;
	// Netz aufbauen und Grube anmelden; false, wenn es kein Gelaende gibt (dann festes Modell wie bisher)
	bool ShowSlice();
	bool bRubbleShown = false;
	bool bDestroyedShown = false;	// Darstellung "zerstoert" aktiv (Schadensstufen aendern sie nicht mehr)
	FVector CollapseFrom = FVector::ZeroVector;
	bool bHasCollapseFrom = false;
	float GroundZ = 0.f;			// Bodenhoehe des Bauwerks (BeginPlay; das Gebaeude sinkt beim Teileinsturz)
	bool bGroundKnown = false;
	// Modell zur Definition oder nullptr; Suffix: Zustand (z. B. "_Destroyed")
	UStaticMesh* FindModel(const TCHAR* Suffix = nullptr) const;
	void HideModel();
	// Kapitel FW (FW-M1): Grube im Gelaende ausschneiden (eingegrabene Bauwerke mit sichtbarem Modell) bzw. freigeben.
	// Liefert false, wenn es kein Gelaende zum Ausschneiden gibt (Testkarten mit Bodenplatte).
	bool UpdateDig(bool bDug);
	bool bDigRegistered = false;

	bool bCutaway = false;

	int32 CutawayFloors = -1;	// S-M5: sichtbare Geschosse (-1 = alle)
	uint8 DamageVisual = 0;		// S-M8: sichtbare Schadensstufe

	// S-M3: Zustand je Oeffnung des Grundrisses, danach je Mauerbruch
	TArray<EMilOpeningState> OpeningStates;
	TArray<FMilBuildingOpening> Breaches;

	int32 StructureIndex = INDEX_NONE;
};
