#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilDefence.h"
#include "MilStructure.h"
#include "MilIds.h"
#include "MilTrenchMesh.h"
#include "MilEngineeringSubsystem.generated.h"

class UMilUnitSubsystem;
class UNavigationQueryFilter;
class UMilCrewSubsystem;
class UMilCoverSubsystem;
class AActor;

// Bauwerk in der Welt (ENG-M1): Simulationsdaten; Darstellung ueber AMilStructureActor
struct FMilStructureState
{
	TObjectPtr<const UMilStructureDefinition> Definition;
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	FGameplayTag Faction;			// leer = neutral (jeder nutzt es)
	float Health = 0.f;
	float BuildProgress = 1.f;		// 0..1 (ENG-M2: Baustelle)
	TWeakObjectPtr<AActor> Actor;
	bool bDestroyed = false;
	// FW-M4: Darstellung eines Grabenstuecks, an das gebaut wurde: 0 normal, 1 ueberbaut (Modell aus, Grube bleibt),
	// 2 Abzweig nach vorn, 3 Abzweig nach hinten (Modell mit Oeffnung in der Wand)
	uint8 TrenchVariant = 0;
	// FW-M5: Schnittansicht aktiv (Decke abgenommen, nur Darstellung - nicht gespeichert): Insassen werden gezeigt
	bool bCutaway = false;
	// FW-M6: Tunnel, zu dem der Abschnitt gehoert (Index in GetTunnels, INDEX_NONE = keiner)
	int32 Tunnel = INDEX_NONE;
	// K7-4: Grabenlinie (Grabennetz), zu der das Stueck gehoert, und sein Bereich der Bogenlaenge
	int32 TrenchLine = INDEX_NONE;
	float LineS0 = 0.f, LineS1 = 0.f;
	// K7-5: Einbau-Variante (0 frei, 1/2 hinein flach/tief, 3/4 Tuer zum Verbindungsgraben flach/tief) und bei
	// ueberbauten Grabenstuecken das Bauwerk darueber
	uint8 AttachVariant = 0;
	int32 CoveredBy = INDEX_NONE;
	TArray<FVector> Breaches;		// H-M3: zusaetzliche Eingaenge durch Sprengung (Weltkoordinaten am Boden)
	// H-M4: Schadensstufe 0 intakt, 1 beschaedigt, 2 teilweise eingestuerzt, 3 Truemmer; stehende Geschosse (-1 = alle)
	uint8 DamageStage = 0;
	int32 StandingFloors = -1;
	float Fire = 0.f;				// H2-M6: Brand 0 = keiner, bis 1 = Vollbrand
	float FireSmokeTimer = 0.f;
	// KA-M10: Brand je Raum des Grundrisses (0..1) und Rauch je Raum; leer, solange es im Gebaeude nicht brennt.
	// `Fire` ist dann das Mittel ueber die Raeume (Darstellung, Schaden am Gebaeude, Ausbreitung auf Nachbarn).
	TArray<float> RoomFire;
	TArray<float> RoomSmoke;
	int32 GetStandingFloors() const { return StandingFloors >= 0 ? StandingFloors : (Definition ? Definition->Floors : 0); }
	bool IsRubble() const { return bDestroyed && Definition && Definition->Floors > 0; }
};

// K7-4: gezeichnete Grabenlinie - Linie (mit verlaengerten Enden fuer die Stirnwaende), Querschnitt, Stuecke
struct FMilTrenchLineState
{
	TSharedPtr<MilSim::TrenchMesh::FLine> Line;
	MilSim::TrenchMesh::FProfile Profile;
	TArray<int32> Pieces;
	TArray<FVector> RawPoints;	// Zeichnung (gespeichert)
	// Bogenlaengen der Zeichnung ohne die Stirnwaende an den Enden (Abzweige nur dazwischen)
	float DrawnS0 = 0.f;
	float DrawnS1 = 0.f;
	// GK-M3: Grabenkampf abschnittsweise - Besitzer je Abschnitt (TrenchSectionLength) und abgeriegelte Abschnitte
	TArray<FGameplayTag> SectionOwner;
	TArray<uint8> SectionBlocked;
};

// GK-M2: Art eines Grabenplatzes
enum class EMilTrenchPost : uint8
{
	FireStep,	// Schuetzenauftritt: feuert ueber die Brustwehr
	Observer,	// Beobachter (Fuehrer, Funker): weites Blickfeld
	MG,			// MG-Platz (MG-Schuetze, Panzerabwehr): groesseres Schussfeld
};

// FW-M6: Tunnel - Abschnitte in Reihenfolge, Weg von Mundloch A ueber die Abschnittsmitten zu Mundloch B, die
// eingegrabenen Bauwerke bzw. Graeben an beiden Enden. Offen, wenn alle Abschnitte fertig und keiner eingestuerzt ist.
struct FMilTunnelState
{
	TArray<int32> Sections;
	TArray<FVector> Path;		// Mundloch A, Abschnittsmitten, Mundloch B
	TArray<float> Arc;			// Bogenlaenge je Wegpunkt
	int32 EndA = INDEX_NONE;
	int32 EndB = INDEX_NONE;
	FGameplayTag Faction;
	bool bCollapsed = false;
	float Length() const { return Arc.IsEmpty() ? 0.f : Arc.Last(); }
	FVector At(float Distance) const;
};

// Panzerminenfeld (ENG-M5): Flaeche mit Dichte; bekannt fuer den Leger, fuer andere nach Ausloesung bzw. Aufklaerung
struct FMilMinefieldState
{
	FVector Location = FVector::ZeroVector;
	FVector2D HalfExtent = FVector2D(1000.f, 1000.f);
	float Yaw = 0.f;
	FGameplayTag Faction;					// Leger
	float DensityPerMeter = 0.1f;			// Ausloesewahrscheinlichkeit je Meter Fahrt im Feld
	int32 Mines = 20;						// Restbestand (jede Ausloesung verbraucht eine)
	float Damage = 800.f;
	float Penetration = 150.f;
	// Z-M5: Schuetzenminen (Soldaten loesen aus, Splitter; Fahrzeuge nicht), Zielbestand beim Verlegen, Zufall des Feldes
	bool bAntiPersonnel = false;
	// Seemine (B-M7): liegt im Wasser und trifft nur Wasserfahrzeuge. Die Grundmine braucht Tiefgang (sie liegt
	// am Boden und wirkt nur unter grossen Schiffen), die Ankertaumine trifft jedes Boot.
	bool bNaval = false;
	float MinDraftCm = 0.f;
	int32 MinesTarget = 0;
	float FullDensityPerMeter = 0.1f;
	int32 RandomSeed = 0;
	TSet<FGameplayTag> KnownBy;
	// Gassen: geraeumte Streifen (Mitte, Richtung, halbe Breite, Laenge)
	struct FLane { FVector Start; FVector End; float HalfWidth = 250.f; float Progress = 0.f; };
	TArray<FLane> Lanes;
	TWeakObjectPtr<AActor> Actor;
};

// Sprengfalle/IED (ENG-M6): verdeckt; Ausloeser Annaeherung (Soldaten/Fahrzeuge) bzw. nur Fahrzeuge
enum class EMilIEDTrigger : uint8
{
	Proximity,	// Gegner (Soldat oder Fahrzeug) im Ausloeseradius
	Vehicle,	// nur Fahrzeuge (Druckplatte)
	Remote,		// Fernzuendung auf Befehl (Z-M6)
};

struct FMilIEDState
{
	FVector Location = FVector::ZeroVector;
	FGameplayTag Faction;
	EMilIEDTrigger Trigger = EMilIEDTrigger::Vehicle;
	float TriggerRadius = 300.f;
	float BlastDamage = 400.f;			// Sprengwirkung auf Soldaten (wie Handgranate)
	float LethalRadius = 400.f;
	float FragRadius = 1500.f;
	float VehicleDamage = 1500.f;		// Fahrzeug ueber/neben der Ladung
	float VehiclePenetration = 200.f;
	TSet<FGameplayTag> KnownBy;
	bool bActive = true;
	TWeakObjectPtr<AActor> Actor;
	FMilUnitId Placer;			// Z-M6: Leger (Spieler-Sprengfalle)
};

// Stand einer Baustelle, so wie die Oberflaeche ihn braucht. Bewusst eine Abschrift und keine Referenz:
// die Anzeige rechnet nichts und haelt keinen Zeiger in den Simulationsspeicher (Multiplayer-Vorbereitung,
// und die Felder von FBuildTask bleiben privat).
//
// `WorkersOnSite` und `bMaterialShort` sind kein Neuberechnen, sondern der Stand des letzten
// Bauschritts (UpdateConstruction, alle UpdateSeconds). Sie hier noch einmal auszurechnen wuerde die
// Reichweiten- und Materialpruefung der Simulation doppeln - und damit irgendwann widersprechen.
// Ein Abschnitt eines entlang einer Linie geplanten Bauwerks (Korrektur 2026-11-13, Graben nach Zeichnung)
struct FMilLineSegment
{
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	// FW-M1: Bauwerk dieses Abschnitts (Eckstueck oder nullptr = das gewaehlte Bauwerk) und sein Grundriss
	const UMilStructureDefinition* Definition = nullptr;
	FVector2D HalfExtent = FVector2D::ZeroVector;
	bool bCorner = false;
	bool bEnd = false;		// FW-M4: Stirnwand am offenen Linienende bzw. Stueck eines Verbindungsgrabens
	bool bValid = false;
	FString Reason;
};

struct FMilBuildSite
{
	int32 Structure = INDEX_NONE;
	FVector Location = FVector::ZeroVector;		// Mitte des Grundrisses am Boden
	float Height = 0.f;							// Gesamthoehe des fertigen Bauwerks
	float Progress = 0.f;						// 0..1
	FGameplayTag Faction;
	FText DisplayName;
	int32 Workers = 0;							// zugeteilte Arbeiter
	int32 WorkersOnSite = 0;					// davon beim letzten Bauschritt wirklich am Bauwerk
	bool bMaterialShort = false;				// Fortschritt haengt am Baumaterial, nicht an den Arbeitern
	FGameplayTag MaterialSupply;				// FW-M3: welches Gut (Baumaterial oder Beton)
	float IdleSeconds = 0.f;					// ohne Arbeiter seit; ab 180 s wird die Baustelle aufgegeben
};

// FW-M4: Bauwerk an einem Graben - Ort und Ausrichtung nach dem Einrasten, Verbindungsgraben und ueberbaute Stuecke
struct FMilTrenchSnap
{
	EMilTrenchAttach Mode = EMilTrenchAttach::None;
	int32 Trench = INDEX_NONE;			// eingerasteter Grabenabschnitt
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	TArray<FMilLineSegment> Connectors;	// Verbindungsgraben vom Graben zum Eingang (davor/dahinter)
	TArray<int32> Covered;				// Grabenstuecke unter dem Bauwerk (hinein)
	uint8 JunctionVariant = 0;			// Abzweig am eingerasteten Abschnitt (2 vorn, 3 hinten)
};

// Pioniere/Feldbefestigung (Kapitel Pioniere): Bauwerksspeicher, Zuordnung Soldat -> Bauwerk (in Stellung), Schutzfaktor bei
// Treffern/Explosionen, Plaetze als Deckungspunkte. Zuordnung gebuendelt alle 0,5 s ueber das Raumraster.
UCLASS()
class MILSIMGAME_API UMilEngineeringSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	// Grundlast Teil 3: Bauwerksdefinitionen zu Spielbeginn laden - vorher lud sie der erste Aufruf der Pionier-KI
	// (nach AIEngineeringSeconds) mitten im Gefecht synchron von der Platte (einmaliger Ruckler)
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	void SimulateStep(float StepSeconds);

	int32 RegisterStructure(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, const FGameplayTag& Faction,
		float BuildProgress = 1.f, AActor* Actor = nullptr);

	// Speichern und Laden (SL-M3): Bauwerke, Minenfelder und Sprengfallen in den Spielstand und zurueck. Laufende
	// Arbeiten (Bauen, Gasse raeumen, Sprengfalle legen, Haeuserkampf) gehen dabei verloren - sie sind
	// Zwischenschritte weniger Sekunden und haengen an Soldaten, die der Spielstand ohnehin neu zuordnet.
	void CaptureState(TArray<struct FMilSavedStructure>& OutStructures, TArray<struct FMilSavedMinefield>& OutMinefields,
		TArray<struct FMilSavedIED>& OutIEDs) const;
	void RestoreState(const TArray<struct FMilSavedStructure>& InStructures, const TArray<struct FMilSavedMinefield>& InMinefields,
		const TArray<struct FMilSavedIED>& InIEDs);
	TConstArrayView<FMilStructureState> GetStructures() const { return Structures; }

	// Laufende Baustellen (BuildProgress < 1). Leere Fraktion = alle. Fuer die Anzeige des
	// Baufortschritts im HUD und fuer Tests; aendert nichts am Zustand.
	void GetBuildSites(TArray<FMilBuildSite>& OutSites, const FGameplayTag& Faction = FGameplayTag()) const;
	// Zeit ohne Arbeiter, nach der eine Baustelle aufgegeben wird
	static constexpr float AbandonSeconds = 180.f;

	// Bauwerk, in dem der Soldat steht (INDEX_NONE = keins); Stand der letzten Zuordnung
	int32 GetStructureOfUnit(int32 UnitIndex) const { return StructureOfUnit.IsValidIndex(UnitIndex) ? StructureOfUnit[UnitIndex] : INDEX_NONE; }
	// Schadensfaktor fuer einen Soldaten (1 = ungeschuetzt); Impact: Einschlagort (Volltreffer im Steilfeuer ohne Schutz)
	// From (S-M6): Ort des Schuetzen bzw. der Wirkung - Stellungen mit Deckungssektor schuetzen nur in ihrem Sektor
	float DamageFactor(int32 UnitIndex, EMilStructureThreat Threat, const FVector* Impact = nullptr, const FVector* From = nullptr) const;

	// Zuordnung sofort neu bestimmen (Tests, Szenariostart)
	void UpdateOccupancy();

	// FW-M2: Wie tief steht ein Soldat an diesem Ort unter dem Gelaende (cm, 0 = auf dem Gelaende)? Nur fertige,
	// tatsaechlich eingegrabene Bauwerke (Grabmaske im Gelaende, nicht auf Karten mit Bodenplatte); das groesste
	// Mass aller Gruben am Ort - an Fugen und Ecken uebernimmt der Nachbar.
	float GetFloorDropAt(const FVector& Location) const;
	// Dasselbe fuer einen Soldaten; billig fuer alle, die in keinem eingegrabenen Bauwerk stehen (Darstellung je Bild)
	float GetFloorDropOfUnit(int32 UnitIndex, const FVector& Location) const;
	// FW-M6: Tunnel. Bau als Linie (StartBuildLine/PlaceFinishedLine mit einer Tunneldefinition); beide Enden muessen in
	// einem eingegrabenen Bauwerk bzw. Graben liegen. Durchgang: Soldaten in der Naehe des einen Mundlochs, deren Ziel
	// (Bewegen oder Besetzen) am anderen Ende liegt, gehen durch den Tunnel - unsichtbar und nicht beschiessbar, mit
	// TunnelWalkSpeed - und setzen am anderen Ende ihren Auftrag fort. Ein schwerer Treffer (MinBlastDamage) laesst einen
	// Abschnitt einstuerzen: wer dort ist, wird verschuettet, die uebrigen kehren um bzw. gehen weiter.
	TConstArrayView<FMilTunnelState> GetTunnels() const { return Tunnels; }
	// K7-4: Grabenlinien (durchgehendes Grabennetz je gezeichneter Linie)
	TConstArrayView<FMilTrenchLineState> GetTrenchLines() const { return TrenchLines; }
	bool IsTunnelOpen(int32 Tunnel) const;
	// eingegrabenes Bauwerk bzw. Graben am Ort (Ende eines Tunnels), sonst INDEX_NONE
	int32 FindTunnelEnd(const FVector& Location) const;
	// GK-M5: Tunnelenden rasten ein - an einem eingegrabenen Bauwerk (Mitte, der Gang beginnt an dessen Rand) bzw. an der
	// Achse einer Grabenlinie (bis 4,5 m daneben bzw. 6 m vom Bauwerk). Liefert das Bauwerk bzw. Grabenstueck (INDEX_NONE = keins).
	int32 SnapTunnelEnd(FVector& InOutPoint, int32 Exclude = INDEX_NONE) const;
	void SnapTunnelEnds(TArray<FVector>& InOutPoints) const;
	// Enden gleich, wenn dasselbe Bauwerk bzw. dieselbe Grabenlinie (zwei Stuecke einer Linie sind kein Tunnelziel)
	bool SameTunnelEnd(int32 A, int32 B) const;
	// Beschreibung fuer die Vorschau beim Zeichnen: woran die Enden liegen bzw. warum es nicht geht
	FString DescribeTunnelLine(TConstArrayView<FVector> Points) const;
	// Liefert die Zahl der Soldaten, die den Tunnel nehmen (OutSent: welche); die uebrigen fuehrt der Aufrufer wie bisher
	int32 StartTunnelTransit(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction, bool bOccupy,
		TArray<FMilUnitId>* OutSent = nullptr);
	bool IsInTunnel(FMilUnitId Unit) const;	// unterwegs zum Mundloch oder im Tunnel
	bool IsInsideTunnel(FMilUnitId Unit) const;	// im Tunnel (verdeckt)
	int32 NumTunnelTravelers() const { return Travelers.Num(); }
	static constexpr float TunnelWalkSpeed = 120.f;		// gebueckt, cm/s
	static constexpr float TunnelReach = 3000.f;		// so nah am Mundloch nimmt ein Soldat den Tunnel
	static constexpr float TunnelTargetReach = 2500.f;	// so nah am anderen Mundloch muss das Ziel liegen
	static constexpr float TunnelBuryFraction = 0.7f;	// Schaden (Anteil der Lebenspunkte) fuer Verschuettete

	// FW-M5: Schnittansicht eines eingegrabenen Bauwerks (vom Actor, Kamera nah) - verdeckte Insassen werden dann gezeigt
	void SetStructureCutaway(int32 Structure, bool bCut);
	bool IsShownInCutaway(int32 UnitIndex) const;
	// Ruhende Soldaten, die im Grundriss eines Grabens auf dem Wall stehen, ruecken in die Grube (cm vom Rand)
	static constexpr float PitInsetCm = 25.f;

	// Explosion (ENG-M3): Bauwerke, deren Grundriss im Wirkungsradius liegt, verlieren BlastDamage x StructureDamage(Bedrohung);
	// bei 0 zerstoert (kein Schutz, Einsturzschaden fuer Soldaten darin, Darstellung flach). Liefert die Zahl getroffener Bauwerke
	int32 ApplyExplosion(const FVector& Location, float Radius, float BlastDamage, EMilStructureThreat Threat);
	// Bauwerk zerstoeren (Einsturz trifft die Besatzung, Sperre beseitigt)
	void DestroyStructure(int32 Structure);
	DECLARE_MULTICAST_DELEGATE_OneParam(FMilStructureDestroyed, int32 /*Structure*/);
	FMilStructureDestroyed OnStructureDestroyed;

	// Minen (ENG-M5): Feld anmelden; Fahrzeuge loesen beim Durchfahren nach Dichte aus (reproduzierbar ueber den Zufall des
	// Fahrzeugs), die betroffene Fraktion kennt das Feld danach. Pioniere (MineClearing) klaeren es in MineDetectRange auf
	// und raeumen auf Befehl eine Gasse (Fahrzeuge in der Gasse loesen nichts aus)
	int32 RegisterMinefield(const FMilMinefieldState& Field);
	TConstArrayView<FMilMinefieldState> GetMinefields() const { return Minefields; }
	bool IsMinefieldKnownBy(int32 Field, const FGameplayTag& Faction) const;
	// Gasse vom Ort der Pioniere bis zum Ziel durch das Feld; liefert false ohne Pioniere/Feld
	bool StartClearLane(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction);
	bool IsInClearedLane(int32 Field, const FVector& Location) const;
	// Minen verlegen (Z-M5): Pioniere (MineLaying) verlegen ein Feld (MineFieldHalfExtent) am Ort; jede Mine kostet LaySecondsPerMine
	// Arbeit und ein Stueck des Guts aus Laderaum bzw. Depot im Umkreis von MaterialRange. Schuetzenminen nur, wenn das Szenario
	// sie erlaubt. Liefert den Feldindex (INDEX_NONE mit Grund)
	// Seeminensperre (B-M7): Feld auf dem Wasser anmelden; MinDraftCm > 0 macht es zur Grundmine (trifft nur
	// Schiffe mit mindestens diesem Tiefgang), sonst Ankertauminen (treffen jedes Boot).
	int32 AddNavalMinefield(const FVector& Location, const FVector2D& HalfExtent, float Yaw, const FGameplayTag& Faction,
		int32 Mines, float MinDraftCm, float Damage = 2500.f);

	// Minenjagd (B-M10): Seeminen im Umkreis raeumen (Bruchteile sammeln sich auf); liefert die geraeumten Minen
	int32 ClearNavalMinesAt(const FVector& Location, float Range, float Amount, const FGameplayTag& Faction);

	// Sonar (B-M7): Seeminensperren im Umkreis werden der Fraktion bekannt; liefert die Zahl der neu erkannten
	int32 RevealNavalMinefields(const FVector& Location, float Range, const FGameplayTag& Faction);

	int32 StartLayMines(TConstArrayView<FMilUnitId> Units, const FVector& Location, float Yaw, const FGameplayTag& Faction, bool bAntiPersonnel,
		FString* OutReason = nullptr);
	bool IsLayingMines(int32 Field) const;
	static bool AntiPersonnelMinesAllowed(const UWorld* World);
	static constexpr float LaySecondsPerMine = 4.f;
	static constexpr int32 AntiTankMinesPerField = 12;
	static constexpr int32 AntiPersonnelMinesPerField = 24;
	static FVector2D MineFieldHalfExtent() { return FVector2D(500.f, 1000.f); }
	// Gut aus Laderaum eigener Fahrzeuge bzw. eigenem Depot im Umkreis von MaterialRange entnehmen; liefert die entnommene Menge
	float TakeSupply(const FVector& Location, const FGameplayTag& Faction, const FGameplayTag& Supply, float Amount);
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FMilMineTriggered, int32 /*Field*/, FMilVehicleId /*Vehicle*/, const FVector& /*Location*/);
	FMilMineTriggered OnMineTriggered;
	static constexpr float MineDetectRange = 1500.f;

	// IEDs (ENG-M6): Gegner im Umkreis erkennen sie mit Wahrscheinlichkeit (EOD-Faehigkeit vierfach, im Fahrzeug bzw. schnell
	// seltener); bekannte koennen Soldaten mit EOD entschaerfen (DefuseSeconds am Ort, sie loesen dabei nicht aus)
	int32 RegisterIED(const FMilIEDState& IED);
	TConstArrayView<FMilIEDState> GetIEDs() const { return IEDs; }
	bool IsIEDKnownBy(int32 IED, const FGameplayTag& Faction) const;
	bool StartDefuse(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction);
	// Sprengfalle legen (Z-M6): ein Soldat mit Faehigkeit Demolition geht hin und legt sie in PlaceIEDSeconds; Sprengmittel aus seiner
	// Sprengladung (Zusatzwaffe) bzw. PlaceIEDExplosives kg aus Laderaum/Depot. Liefert den Index (INDEX_NONE mit Grund)
	int32 StartPlaceIED(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, EMilIEDTrigger Trigger, FString* OutReason = nullptr);
	bool IsPlacingIED(int32 IED) const;
	// Fernzuendung (Z-M6): naechste eigene, gelegte Sprengfalle (Fern) am Ziel; einer der Soldaten muss sie sehen (SightRange, Rauch
	// sperrt) oder Funker sein. Liefert den Index der gezuendeten Sprengfalle (INDEX_NONE mit Grund)
	int32 DetonateRemote(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction, FString* OutReason = nullptr);
	bool HasRemoteIEDs(const FGameplayTag& Faction) const;
	static constexpr float PlaceIEDSeconds = 15.f;
	static constexpr float PlaceIEDExplosives = 10.f;
	static constexpr float RemoteSightRange = 40000.f;
	bool HasSupplyNear(const FVector& Location, const FGameplayTag& Faction, const FGameplayTag& Supply) const;
	DECLARE_MULTICAST_DELEGATE_TwoParams(FMilIEDEvent, int32 /*IED*/, const FVector& /*Location*/);
	FMilIEDEvent OnIEDDetonated;
	FMilIEDEvent OnIEDDefused;
	// KI und Wegfindung (ENG-M7): Pfad um bekannte Minenfelder herumfuehren (Umweg ueber die naehere Seite)
	void AvoidKnownMinefields(const FGameplayTag& Faction, const FVector& From, TArray<FVector>& InOutWaypoints) const;
	static constexpr float MinefieldAvoidMargin = 800.f;
	// KI-Seiten: haltende Verbaende graben sich ein (Schuetzenloch), Pioniere sprengen gegnerische Sperren in AIBreachRange
	static constexpr float AIEngineeringSeconds = 10.f;
	static constexpr float AIBreachRange = 6000.f;
	static constexpr int32 AIBuildsPerUpdate = 8;
	// Ortskampf-KI (H-M7): haltende Verbaende besetzen ein freies Gebaeude in AIOccupyRange, angreifende raeumen gegnerisch besetzte
	// Gebaeude in AIClearRange
	static constexpr float AIOccupyRange = 6000.f;
	static constexpr float AIClearRange = 8000.f;
	int32 FindFreeBuildingNear(const FVector& Location, float Range, const FGameplayTag& Faction, int32 MinSlots) const;
	int32 FindEnemyBuildingNear(const FVector& Location, float Range, const FGameplayTag& Faction) const;

	static constexpr float IEDDetectRange = 2000.f;
	static constexpr float IEDDetectChance = 0.05f;		// je Pruefung (0,5 s) und Soldat
	static constexpr float DefuseSeconds = 20.f;
	static constexpr float DefuseRange = 250.f;
	static constexpr float LaneMetersPerSecond = 0.5f;	// je Pionier

	// Bauen (ENG-M2): Baustelle anlegen (Fortschritt 0), die Soldaten gehen hin und arbeiten. Arbeit je Soldat und Sekunde 1,
	// mit Faehigkeit Fortify BuildRateFortify; verlangt die Definition Faehigkeiten, arbeiten nur Soldaten damit. Material
	// (MilSim.Supply.BuildMaterial) anteilig aus Laderaum bzw. Depot im Umkreis von MaterialRange. Liefert den Bauwerksindex.
	int32 StartBuild(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition, const FVector& Location, float Yaw,
		const FGameplayTag& Faction);
	bool IsUnderConstruction(int32 Structure) const;

	// Gruppenstellung bauen (UT-M8, Vorgabe des Benutzers 2026-11-02): Statt Bauwerk fuer Bauwerk einzeln zu
	// setzen, graebt sich die Gruppe als Ganzes ein - je Soldat ein Loch an seinem Platz, das MG an die Flanke,
	// der Fuehrer dahinter, bei der hoechsten Stufe Graeben dazwischen. Yaw ist die Front der Stellung.
	// Liefert die Zahl begonnener Bauwerke; Gruende fuer Ausfaelle in OutReason.
	int32 StartGroupPosition(TConstArrayView<FMilUnitId> Units, const FVector& Location, float Yaw,
		const FGameplayTag& Faction, EMilFortifyLevel Level, float FrontageCm = 0.f, FString* OutReason = nullptr);
	// Laufende Stellungen (Test und Anzeige): Zahl der Stellungen, deren Ausbau noch nicht fertig ist
	int32 NumGroupPositions() const { return PositionTasks.Num(); }
	// Aufgabe einer Einheit in der Stellung: aus Fuehrungsrolle und Waffe, nicht aus einem Namen
	EMilPositionRole RoleOfUnit(FMilUnitId Unit) const;
	// Bauplatz pruefen (Z-M1): Mitte und Ecken auf dem Navmesh, kein Wasser, keine Ueberlappung mit Bauwerken; Grund in OutReason
	// bIgnoreTrenchWorks (FW-M4): Grabenstuecke zaehlen nicht als Ueberlappung (Bauen in bzw. an den Graben)
	bool CanPlaceStructure(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, FString* OutReason = nullptr,
		bool bIgnoreTrenchWorks = false) const;

	// FW-M4: Einbau in Graeben. Rastet an einem fertigen, eingegrabenen Grabenabschnitt in der Naehe des Mauszeigers ein:
	// auf der Achse hinein (bOver: darueber), vor der Brustwehr davor, sonst dahinter. Liefert false, wenn das Bauwerk
	// nicht an Graeben gebaut wird oder kein Graben in Reichweite ist.
	bool SnapToTrench(const UMilStructureDefinition& Definition, const FVector& Cursor, bool bOver, FMilTrenchSnap& Out) const;
	// GK-M4: Einrasten an einer gezeichneten Grabenlinie - an jeder Stelle, auch in Kurven und an Eckstuecken; Ausrichtung
	// nach Linie und Front an dieser Stelle. false = keine Linie in Reichweite (dann gilt das alte Einrasten am Stueck).
	bool SnapToTrenchLine(const UMilStructureDefinition& Definition, const FVector& Cursor, bool bOver, FMilTrenchSnap& Out) const;
	// Bauen am Graben: Bauwerk und Verbindungsgraben als eine Folge (dieselben Soldaten); ist das Bauwerk fertig, werden
	// die ueberbauten Stuecke ausgeblendet bzw. der Abschnitt zum Abzweig. Liefert die Zahl der Baustellen (0 = nicht moeglich).
	int32 StartBuildAttached(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition, const FVector& Cursor, bool bOver,
		const FGameplayTag& Faction, FString* OutReason = nullptr);
	// Fertig setzen (Tests, Konsole): wie StartBuildAttached, ohne Bauzeit. Liefert den Index des Bauwerks.
	int32 PlaceFinishedAttached(const UMilStructureDefinition& Definition, const FVector& Cursor, bool bOver, const FGameplayTag& Faction,
		FMilTrenchSnap* OutSnap = nullptr);
	static bool IsTrenchWork(const UMilStructureDefinition& Definition)
	{
		return Definition.DigDepth > 0.f && Definition.ObstacleNav == EMilObstacleNav::Trench;
	}
	// Gebaeude besetzen (H-M2): Gebaeude am Ort (mit Geschossen, nicht zerstoert); Plaetze nach Feindrichtung (vom Schwerpunkt der
	// Soldaten weg) - Fenster/Dach zur Feindseite zuerst (MG-Schuetzen vorn), dann Innenplaetze, dann die uebrigen Fenster. Die Soldaten
	// gehen zum naechsten Eingang und werden dort auf ihren Platz (mit Geschosshoehe) gesetzt. Liefert die Zahl zugewiesener Soldaten
	int32 StartOccupy(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason = nullptr);
	// Besetzer verlassen ihr Gebaeude am naechsten Eingang (vor Bewegungsauftraegen); Anmarschierende geben auf, ausser der Auftrag
	// ist ihr eigener Anmarsch (Except)
	void LeaveBuildings(TConstArrayView<FMilUnitId> Units, FMilCommandId Except = FMilCommandId());
	int32 FindBuildingAt(const FVector& Location, float Margin = 300.f) const;
	// FW-M5: besetzbar - Gebaeude mit Geschossen und eingegrabene Bauwerke mit Plaetzen an Scharten bzw. im Innenraum
	// (Bunker, Kampfstand, Unterstand). FindOccupiableAt: wie FindBuildingAt, dazu fertige besetzbare Feldbefestigungen.
	static bool IsOccupiable(const UMilStructureDefinition& Definition);
	int32 FindOccupiableAt(const FVector& Location, float Margin = 300.f) const;
	// GK-M1: Graben als Bauwerk. Ein fertiges Stueck einer gezeichneten Grabenlinie am Ort (INDEX_NONE = keins); Margin
	// neben der Brust- bzw. Rueckenwehr. FindOccupiableAt liefert es, wenn dort kein Gebaeude bzw. eingegrabenes Bauwerk ist.
	// bSkipCovered: ueberbaute Stuecke auslassen (Einrasten - dort steht schon ein Bauwerk)
	int32 FindTrenchPieceAt(const FVector& Location, float Margin = 150.f, bool bSkipCovered = false) const;
	bool IsTrenchLinePiece(int32 Structure) const
	{
		return Structures.IsValidIndex(Structure) && TrenchLines.IsValidIndex(Structures[Structure].TrenchLine);
	}
	// Graben besetzen (GK-M1): Die Soldaten verteilen sich um den angeklickten Punkt auf Plaetze entlang der Linie
	// (TrenchPostSpacing), an der Brustwehr mit Blick zur Front; Reihenfolge wie sie stehen (keiner kreuzt). Ueberbaute
	// Stuecke, Baustellen und besetzte Plaetze werden ausgelassen. Liefert die Zahl zugewiesener Soldaten.
	// ExcludeS0/S1: Bereich der Linie ohne Plaetze (Abriegeln: der aufgegebene Abschnitt)
	int32 StartOccupyTrench(TConstArrayView<FMilUnitId> Units, int32 Piece, const FVector& Location, const FGameplayTag& Faction,
		FString* OutReason = nullptr, float ExcludeS0 = -1.f, float ExcludeS1 = -1.f);
	static constexpr float TrenchPostSpacing = 250.f;
	static constexpr float TrenchPostFireArc = 80.f;	// halber Oeffnungswinkel des Schussfelds an der Brustwehr
	// Grabenplatz eines Soldaten (false = keiner); bArrived = am Platz angekommen
	bool GetTrenchPost(FMilUnitId Unit, FVector& OutLocation, float& OutYaw, bool* bOutArrived = nullptr) const;
	int32 CountTrenchOccupants(int32 Line, bool bArrivedOnly = true) const;
	// GK-M2: Stellungsmoeglichkeiten im Graben. In Deckung: geduckt (liegend), feuert nicht, besser geschuetzt; Feuerbereit:
	// zurueck an die Brustwehr; Front umkehren: an die Rueckwand, Blick und Schussfeld nach hinten. Liefern die Zahl betroffener.
	int32 SetTrenchCover(TConstArrayView<FMilUnitId> Units, bool bCover);
	int32 ReverseTrenchFront(TConstArrayView<FMilUnitId> Units);
	bool HasTrenchPost(FMilUnitId Unit) const { return TrenchPosts.Contains(Unit); }
	bool GetTrenchPostState(FMilUnitId Unit, EMilTrenchPost& OutKind, bool& bOutCover, bool& bOutRear) const;
	FString DescribeTrenchPost(FMilUnitId Unit) const;	// Anzeige, leer = kein Grabenplatz
	static constexpr float TrenchCoverDirect = 0.25f;	// Schadensfaktor in Deckung gegen Gewehr- und Panzerabwehrfeuer
	static constexpr float TrenchCoverBlast = 0.5f;		// gegen Splitter und Steilfeuer
	static constexpr float TrenchObserverArc = 120.f;
	static constexpr float TrenchMGArc = 110.f;
	// GK-M3: Grabenkampf abschnittsweise. Angreifer brechen am angeklickten Punkt ein und kaempfen sich Abschnitt fuer
	// Abschnitt vor (Handgranaten in den Abschnitt, dann Nahkampf; Ueberzahl zaehlt, Verteidiger im Vorteil, abgeriegelt mehr).
	// Eroberte Abschnitte gehoeren den Angreifern. Graben besetzen bzw. Gebaeude raeumen auf einen gegnerischen Graben
	// startet ihn. Liefert die Zahl der Angreifer.
	int32 StartTrenchAssault(TConstArrayView<FMilUnitId> Units, int32 Piece, const FVector& Location, const FGameplayTag& Faction,
		FString* OutReason = nullptr);
	// Abriegeln: Soldaten auf Grabenplaetzen geben ihren Abschnitt auf und halten den naechsten (weg vom Angriff); dort
	// kaempfen die Verteidiger mit TrenchBlockedFactor. KI-Verteidiger riegeln selbst ab, wenn sie unterlegen sind.
	int32 StartTrenchBlock(TConstArrayView<FMilUnitId> Units, FString* OutReason = nullptr);
	int32 NumTrenchAssaults() const { return TrenchAssaults.Num(); }
	int32 TrenchSectionAt(int32 Line, float S) const;
	FGameplayTag GetTrenchSectionOwner(int32 Line, float S) const;
	// Graben am Ort gehoert (in diesem Abschnitt) dem Gegner der Fraktion
	bool IsEnemyTrench(int32 Piece, const FVector& Location, const FGameplayTag& Faction) const;
	static constexpr float TrenchSectionLength = 1000.f;
	// KI (Abrundung GK): eigener Graben mit freien Plaetzen im Umkreis (Punkt auf der Achse) bzw. gegnerischer, besetzter
	// Graben im Umkreis eines Ziels; INDEX_NONE = keiner
	int32 FindOwnTrenchNear(const FVector& Center, float Radius, const FGameplayTag& Faction, FVector& OutPoint) const;
	int32 FindEnemyTrenchNear(const FVector& Center, float Radius, const FGameplayTag& Faction, FVector& OutPoint) const;
	// Speichern und Laden (Abrundung GK): Grabenplaetze und laufende Grabenkaempfe
	void CaptureTrenchState(TArray<struct FMilSavedTrenchPost>& OutPosts, TArray<struct FMilSavedTrenchAssault>& OutAssaults) const;
	void RestoreTrenchState(const TArray<struct FMilSavedTrenchPost>& InPosts, const TArray<struct FMilSavedTrenchAssault>& InAssaults);
	static constexpr float TrenchDefenderFactor = 1.2f;
	static constexpr float TrenchBlockedFactor = 1.6f;
	int32 NumTrenchPosts() const { return TrenchPosts.Num(); }
	// S-M3: Oeffnung verbarrikadieren (Pionierarbeit, kurze Dauer): sperrt Sicht, Schuss und Durchstieg.
	// Units muessen in der Naehe sein; liefert die Zahl begonnener Arbeiten (0 = nichts zu tun).
	int32 StartBarricade(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction, FString* OutReason = nullptr);
	static constexpr float BarricadeSeconds = 15.f;
	int32 NumBarricading() const { return BarricadeTasks.Num(); }
	int32 CountOccupants(int32 Structure, bool bInsideOnly = true) const;
	// Begehbare Gebaeude (H2-M4): Laufweg eines Besetzers vom Eingang ueber Tueren und Treppen zu seinem Platz (leer = am Platz)
	bool GetIndoorRoute(FMilUnitId Unit, TArray<FVector>& OutRoute) const;
	int32 NumIndoorWalkers() const { return IndoorWalkers.Num(); }
	static constexpr float IndoorWalkSpeed = 150.f;
	// je Einheitenindex: 0 nicht im Gebaeude, 1 Fenster/Tuer/Dach, 2 innen (verdeckt)
	TConstArrayView<uint8> GetBuildingMask() const { return BuildingMask; }
	// Kapitel AN: arbeitet gerade an einem Bauwerk (Stand des letzten Bauschritts) - fuer die Darstellung (Graben)
	bool IsWorkingOnSite(FMilUnitId Unit) const { return WorkersOnSite.Contains(Unit); }

	// Schussfeld eines Besetzers (S-M2): Blickrichtung in Weltkoordinaten und halber Oeffnungswinkel in Grad.
	// HalfAngle <= 0 bedeutet "kein Sektor" (Dachplatz, Innenraum, nicht im Gebaeude).
	struct FMilFireArc { float Yaw = 0.f; float HalfAngle = 0.f; };
	TConstArrayView<FMilFireArc> GetFireArcs() const { return FireArcs; }
	// true, wenn der Schuetze das Ziel in seinem Schussfeld hat (ohne Sektor immer true)
	bool IsInFireArc(int32 UnitIndex, const FVector& From, const FVector& Target) const;
	static constexpr float EnterRange = 1000.f;
	// Gebaeude raeumen (H-M3): Angreifer sammeln sich am Eingang, dann geschossweise (unten zuerst) Handgranaten in das Geschoss
	// und Nahkampf gegen die Verteidiger dort (Ueberzahl zaehlt); geraeumt -> die Angreifer besetzen das Gebaeude
	bool StartClearing(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason = nullptr);
	bool IsClearing(int32 Structure) const;
	int32 CountEnemyOccupants(int32 Structure, const FGameplayTag& Faction) const;
	static constexpr float ClearRoundSeconds = 2.f;
	static constexpr float ClearDefenderFactor = 1.5f;
	// S-M3: Tuer als Engstelle - auch im Raumkampf draengen sich nur wenige Angreifer gleichzeitig durch
	static constexpr int32 ClearDoorAttackers = 3;
	// S-M3: Eindringen kostet Zeit, in der der Soldat ungedeckt ist (Tuer/Durchbruch schnell, Fenster langsam)
	static constexpr float EnterSecondsDoor = 2.f;
	static constexpr float EnterSecondsWindow = 6.f;
	// Brand (H2-M6): Entzuenden (Intensitaet 0..1), brennt?; Wachstum, Schaden am Gebaeude (Anteil der Lebenspunkte je Sekunde bei Vollbrand),
	// an der Besatzung, Raeumen ab FireEvacuate, Ausbreitung auf Nachbarn (Abstand der Grundrisse, Wind), Rauchwolke
	// Room (KA-M10): Raum des Grundrisses, in dem es anfaengt (INDEX_NONE = Eingangsraum des Erdgeschosses)
	bool Ignite(int32 Structure, float Intensity = 0.2f, int32 Room = INDEX_NONE);
	bool IsBurning(int32 Structure) const { return Structures.IsValidIndex(Structure) && Structures[Structure].Fire > 0.f; }
	int32 NumBurning() const { return Burning.Num(); }
	TConstArrayView<int32> GetBurning() const { return Burning; }
	// KA-M10 (C6): Brand und Rauch je Raum, Zahl der brennenden Raeume, Raum benutzbar? (Feuer/Rauch sperren ihn)
	float GetRoomFire(int32 Structure, int32 Room) const;
	float GetRoomSmoke(int32 Structure, int32 Room) const;
	int32 NumBurningRooms(int32 Structure) const;
	bool IsRoomUsable(int32 Structure, int32 Room) const;
	// Loeschen durch Pioniere: Sie gehen in das Gebaeude und nehmen dem heissesten erreichbaren Raum das Feuer
	bool StartExtinguish(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason = nullptr);
	bool IsExtinguishing(int32 Structure) const;
	int32 GetExtinguishWorkers(int32 Structure) const;
	// Faehigkeiten, die zum Loeschen genuegen (Pionierausbildung; ein eigener Faehigkeitstag waere ein Editor-Schritt)
	static const FGameplayTagContainer& FireFightingAbilities();

	// ---- Kapitel BR (BR-M4): Bruecken sprengen und instand setzen
	static bool IsBridge(const UMilStructureDefinition* Definition) { return Definition && Definition->BridgeLoadTons > 0.f && !Definition->bFord; }
	// Bruecke, deren Grundriss (plus Range) den Ort enthaelt - die naechste; bDestroyed: gesprengte statt intakter
	int32 FindBridgeAt(const FVector& Location, float Range, bool bDestroyed) const;
	// Gibt es eine (intakte bzw. gesprengte) Bruecke? - Befehlsleiste
	bool HasBridges(bool bDestroyed) const;
	// Sprengen: Soldaten mit Sprengausbildung (zu Fuss) gehen an das naechste Brueckenende und bringen
	// DemolitionCharges Ladungen an (je DemolishSecondsPerCharge Arbeit; Sprengmittel: eigene Sprengladung, sonst
	// DemolishExplosivesPerCharge kg aus Laderaum/Depot). Danach ziehen sie sich zurueck, nach DemolishFuseSeconds
	// stuerzt die Bruecke ein. Liefert die Bruecke (INDEX_NONE mit Grund).
	int32 StartDemolishBridge(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason = nullptr);
	// Instandsetzen: Pioniere (zu Fuss) bauen eine gesprengte Bruecke wieder auf - BridgeRepairSecondsPerMeter Arbeit
	// und BridgeRepairMaterialPerMeter Baumaterial je Meter Laenge (anteilig aus Laderaum/Depot). Liefert die Bruecke.
	int32 StartRepairBridge(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason = nullptr);
	// Einsturz (Sprengung, Tests): Wer auf der Bruecke steht, stuerzt ab (Soldaten tot, Fahrzeuge zerstoert), dann
	// DestroyStructure und Sperre im Navmesh
	void CollapseBridge(int32 Structure);
	// Wieder intakt (Abschluss der Instandsetzung, Tests): Lebenspunkte voll, Darstellung und Navmesh wie vorher
	void RestoreStructure(int32 Structure);
	// Ladungen je Bruecke: eine je angefangene 24 m Laenge, hoechstens 6
	static int32 DemolitionCharges(const UMilStructureDefinition& Definition);
	// Stand der Sprengung: -1 = keine, 0..1 = Ladungen angebracht, 1 = Zuender laeuft
	float GetDemolishProgress(int32 Structure) const;
	// Stand der Instandsetzung: -1 = keine, sonst 0..1
	float GetBridgeRepairProgress(int32 Structure) const;
	// Hinweis am Mauszeiger: Art, Traglast und Zustand der Bruecke am Ort (leer = keine Bruecke)
	FString DescribeBridgeAt(const FVector& Location) const;
	static constexpr float DemolishSecondsPerCharge = 20.f;
	static constexpr float DemolishExplosivesPerCharge = 10.f;
	static constexpr float DemolishFuseSeconds = 10.f;
	static constexpr float DemolishRetreatCm = 4000.f;
	static constexpr float BridgeRepairSecondsPerMeter = 40.f;
	static constexpr float BridgeRepairMaterialPerMeter = 1.f;
	static constexpr float BridgeWorkRange = 1500.f;	// Abstand der Arbeiter zu ihrem Brueckenende
	static constexpr float BridgeTaskAbandonSeconds = 120.f;
	DECLARE_MULTICAST_DELEGATE_OneParam(FMilStructureRestored, int32 /*Structure*/);
	FMilStructureRestored OnStructureRestored;
	static constexpr float FireGrowthPerSecond = 0.05f;
	static constexpr float FireStructureDamagePerSecond = 0.015f;
	static constexpr float FireOccupantDamagePerSecond = 5.f;
	static constexpr float FireEvacuate = 0.3f;
	static constexpr float FireSpreadRange = 2000.f;
	static constexpr float FireSpreadChancePerSecond = 0.2f;
	static constexpr float FireIgniteChance = 0.5f;
	static constexpr float FireSmokeSeconds = 8.f;
	// Raum fuer Raum (H2-M5): leerer Raum ist nach dieser Zeit durchsucht; Treppe nach oben als Engstelle (hoechstens zwei Angreifer,
	// staerkerer Verteidigervorteil)
	static constexpr float ClearEmptyRoomSeconds = 1.f;
	static constexpr float ClearStairDefenderFactor = 2.5f;
	static constexpr int32 ClearStairAttackers = 2;
	// KA-M9: Soldaten, die geraeumte Raeume sichern, und die Treffer der Feuerwechsel (Test, Anzeige)
	int32 GetSecuringCount(int32 Structure) const;
	int32 GetClearingFireHitsTaken(int32 Structure) const;
	int32 GetClearingFireHitsDealt(int32 Structure) const;
	// Stand des Raeumens (Test, Anzeige): geraeumte Raeume, aktueller Raum (INDEX_NONE = keiner)
	int32 GetClearedRooms(int32 Structure) const;
	int32 GetClearingRoom(int32 Structure) const;
	// Truemmer (H-M4): Schadensfaktor fuer Soldaten darin (Deckung); Plaetze eines Geschosses nutzbar?
	static FMilStructureProtection RubbleProtection() { FMilStructureProtection P; P.Rifle = 0.6f; P.Fragment = 0.6f; P.Indirect = 0.8f; P.AntiTank = 1.f; return P; }
	bool IsSlotUsable(const FMilStructureState& Structure, int32 SlotIndex) const;
	// Gelaende (H-M5): Tarnfaktor auf die Erkennungsweite eines Soldaten (Bauwerk/Wald, in dem er steht; 1 = keiner)
	float ConcealmentFactor(int32 UnitIndex) const;
	// Fahrzeuggeschwindigkeit am Ort (Wald), Kette weniger betroffen
	float VehicleSpeedFactorAt(const FVector& Location, bool bTracked) const;
	int32 NumSlowingStructures = 0; // Bauwerke mit VehicleSpeedFactor < 1 (ohne sie keine Pruefung)
	// Traglast der intakten Bruecke am Ort in Tonnen, -1 = keine Bruecke (Furt: jede Last, H2-M2)
	float BridgeLoadAt(const FVector& Location) const;
	static constexpr float FordLoadTons = 1000.f;
	// Querung am Ort (H2-M2): intakte Bruecke oder Furt, nullptr = keine
	const FMilStructureState* FindCrossingAt(const FVector& Location) const;
	// Intakte Bruecke (keine Furt), deren Grundriss mit Rand MarginCm den Ort enthaelt; erster Treffer in Structures
	const FMilStructureState* FindBridgeNear(const FVector& Location, float MarginCm) const;
	// Weg ueber die guenstigste Querung (Bruecke mit ausreichender Traglast oder Furt; H2-M1/M2), wenn kein durchgehender Weg besteht:
	// Teilwege zur und von der Querung zaehlen nicht, Wegpunkte auf der Achse der Querung; OutCost = Weglaenge (2D)
	bool PlanViaCrossing(const FVector& From, const FVector& Goal, float AgentRadius, float AgentHeight, float WeightTons,
		TSubclassOf<UNavigationQueryFilter> FilterClass, TArray<FVector>& OutWaypoints, double* OutCost = nullptr) const;
	// Ortschaftsbaustein (H-M6) zur Laufzeit setzen: Bauwerke (Actors) und Strassen (Untergrund); liefert die Bauwerksindizes
	TArray<int32> SpawnSettlementBlock(const class UMilSettlementBlock& Block, const FVector& Origin, float Yaw, const FGameplayTag& Faction = FGameplayTag());
	// Flaeche pruefen (Z-M5: auch Minenfelder): Navmesh, Wasser, optional Ueberlappung mit Bauwerken
	bool CanPlaceArea(const FVector2D& HalfExtent, const FVector& Location, float Yaw, bool bCheckStructures, FString* OutReason = nullptr,
		bool bIgnoreTrenchWorks = false) const;

	// Bauen nach Zeichnung (Korrektur 2026-11-13, Wunsch des Benutzers: Graeben nicht nur gerade, sondern so, wie
	// sie gezeichnet werden). Laengliche Bauwerke (Laengsachse Y mindestens doppelt so lang wie X: Graben, Draht,
	// Sandsackwand) lassen sich als Linie ziehen.
	static bool IsLineStructure(const UMilStructureDefinition& Definition)
	{
		return Definition.LineSegmentLength > 0.f || Definition.HalfExtent.Y >= 2.f * Definition.HalfExtent.X;	// FW-M1: kurze Grabenabschnitte
	}
	static constexpr int32 MaxLineSegments = 80;
	// Spieltest 2026-11-16 ("lange Zeichnungen von Graeben werden nicht korrekt uebernommen"): Befestigungen der Karte
	// werden fertig gesetzt, nicht Stueck fuer Stueck gebaut - dort gilt die Grenze von 80 Abschnitten (240 m bei 3 m)
	// nicht; 3000 Abschnitte reichen fuer rund 9 km Graben je Linie.
	static constexpr int32 MaxFinishedLineSegments = 3000;
	// Linie in Abschnitte von Bauwerkslaenge teilen (der letzte reicht bis zum Ende, Abschnitte ueberlappen eher, als
	// dass Luecken bleiben), je Abschnitt Mitte, Ausrichtung (Laengsachse entlang der Linie, Front +X vom Schwerpunkt
	// From weg bzw. mit bFlip zu ihm hin) und Gueltigkeit des Bauplatzes.
	void PlanStructureLine(const UMilStructureDefinition& Definition, TConstArrayView<FVector> Points, const FVector& From, bool bFlip,
		TArray<FMilLineSegment>& OutSegments, int32 MaxSegments = MaxLineSegments) const;
	// Alle gueltigen Abschnitte als Baustellen anlegen; die Soldaten bauen sie der Reihe nach (vom Linienanfang her).
	// Liefert die Zahl angelegter Abschnitte.
	int32 StartBuildLine(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition, TConstArrayView<FVector> Points,
		bool bFlip, const FGameplayTag& Faction, FString* OutReason = nullptr);
	int32 NumBuildLines() const { return BuildLines.Num(); }
	// FW-M1: Linie sofort fertig setzen (Szenario, Test, Konsole MilSim.Fw.Trench) - ohne Bautrupp; liefert die Zahl
	// gesetzter Abschnitte (Eckstuecke eingeschlossen)
	// FW-M3: ein fertiges Bauwerk setzen (Szenario, Tests, Konsole MilSim.Fw.Positions); Location = Boden. Liefert den Index.
	// bEntrance (FW-M5): mit Eingangsgraben, wenn die Definition einen hat (am Graben gebaut: ohne)
	int32 PlaceFinishedStructure(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, const FGameplayTag& Faction,
		bool bEntrance = true);
	// FW-M5: Eingangsgraben eines frei gebauten, eingegrabenen Bauwerks (Stuecke und Stirnwand; leer = keiner)
	void PlanEntrance(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, TArray<FMilLineSegment>& OutSegments) const;
	int32 PlaceFinishedLine(const UMilStructureDefinition& Definition, TConstArrayView<FVector> Points, const FVector& From, bool bFlip,
		const FGameplayTag& Faction);
	// Abzweig (Benutzer 2026-12-01: "bei den Graeben will ich Abzweigungen machen koennen"): Beginnt oder endet eine
	// gezeichnete Grabenlinie an einem vorhandenen Graben (Achse naeher als BranchSnapCm), rastet das Ende an dessen
	// Wand ein (Seite zur Zeichnung hin). Dort gibt es keine Stirnwand, der vorhandene Graben bekommt eine Oeffnung.
	// End wird verschoben; liefert die Grabenlinie (INDEX_NONE = kein Abzweig). ExcludeLine: diese Linie nicht.
	int32 SnapTrenchBranch(FVector& End, const FVector& Toward, float* OutS = nullptr, int32* OutSide = nullptr, int32 ExcludeLine = INDEX_NONE) const;
	static constexpr float BranchSnapCm = 300.f;
	// K8-3: Navmesh-Suche im Umkreis, um "noch nicht gebaut" von "nicht begehbar" zu unterscheiden, und groesste
	// Steigung (Hoehe je Strecke, rund 35 Grad) fuer Bauplaetze ohne Navmesh
	static constexpr float UnbuiltNavProbeCm = 3000.f;
	static constexpr float MaxPlaceSlopeWithoutNavmesh = 0.7f;
	bool CanPlaceWithoutNavmesh(TConstArrayView<FVector> Points, FString* OutReason) const;
	// Abzweige einer Linie (Anfang, Ende) - fuer Anzeige und Test
	bool IsTrenchBranchLine(const UMilStructureDefinition& Definition) const
	{
		return IsTrenchWork(Definition) && Definition.LineCorner && !Definition.bTunnel;
	}
	// Bauwerksarten aus den Einstellungen; Suche nach Tag
	TConstArrayView<const UMilStructureDefinition*> GetBuildableDefinitions() const;
	const UMilStructureDefinition* FindDefinition(const FGameplayTag& StructureType) const;
	// Darf mindestens einer der Soldaten das Bauwerk bauen?
	bool CanBuild(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition) const;

	static constexpr float BuildRateFortify = 2.5f;
	static constexpr float WorkRange = 600.f;
	static constexpr float MaterialRange = 3000.f;
	static constexpr int32 MaxWorkersPerSlot = 2;

	static constexpr float UpdateSeconds = 0.5f;
	// Pionierpanzer (A-M9): Sperre in Reichweite ist nach dieser Zeit geraeumt
	static constexpr float VehicleObstacleClearSeconds = 8.f;

private:
	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCoverSubsystem> CoverSubsystem;
	UPROPERTY(Transient) mutable TArray<TObjectPtr<const UMilStructureDefinition>> KeepDefinitions;

	void UpdateConstruction();
	void UpdateActorVisual(int32 Structure);

	struct FBuildTask
	{
		int32 Structure = INDEX_NONE;
		TArray<FMilUnitId> Workers;
		float MaterialPaid = 0.f;	// bereits verbrauchtes Material (Einheiten)
		float IdleSeconds = 0.f;
		// Stand des letzten Bauschritts, nur fuer die Anzeige (s. FMilBuildSite). Nichts in der
		// Simulation liest diese beiden Felder.
		int32 WorkersOnSite = 0;
		bool bMaterialShort = false;
		// Abschnitt einer Linie, der noch wartet (Korrektur 2026-11-13): keine Arbeiter, wird nicht aufgegeben
		bool bQueued = false;
	};
	TArray<FBuildTask> BuildTasks;
	TSet<FMilUnitId> WorkersOnSite;	// Kapitel AN: wer beim letzten Bauschritt am Bauwerk gearbeitet hat (Darstellung)

	// Bauwerk entlang einer Linie (Korrektur 2026-11-13): Abschnitte in Bau-Reihenfolge, dieselben Soldaten bauen einen
	// nach dem anderen. Wird ein Abschnitt aufgegeben (keine Arbeiter mehr da, z. B. anderer Befehl), endet die Linie.
	struct FBuildLine
	{
		TArray<int32> Structures;
		TArray<FMilUnitId> Workers;
		FGameplayTag Faction;
		int32 Active = INDEX_NONE;
	};
	TArray<FBuildLine> BuildLines;
	void UpdateBuildLines();
	// FW-M4: Bauwerke am Graben, deren Grabenstuecke nach Fertigstellung umgestellt werden
	struct FAttachment
	{
		int32 Structure = INDEX_NONE;
		TArray<int32> Covered;
		int32 Junction = INDEX_NONE;
		uint8 JunctionVariant = 0;
	};
	TArray<FAttachment> Attachments;
	void UpdateAttachments();
	void SetTrenchVariant(int32 Structure, uint8 Variant);
	int32 CreateSite(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, const FGameplayTag& Faction);
	TArray<FMilUnitId> PickWorkers(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition) const;

	// Eine Gruppenstellung im Bau (UT-M8). Sie laeuft in zwei Phasen: Erst graebt jeder Soldat sein eigenes
	// Loch, danach werden die Graeben dazwischen angelegt. Ohne diese Reihenfolge liefen die Soldaten zum
	// Graben, bevor ihr Loch fertig ist - gebaut wird nur, wer am Bauwerk steht (s. UpdateConstruction).
	struct FPositionTask
	{
		TArray<FMilUnitId> Members;
		TArray<FMilPlannedWork> Later;	// Graeben: erst nach den Loechern
		TArray<int32> Holes;			// angelegte Loecher (Index in Structures)
		FVector Location = FVector::ZeroVector;
		float Yaw = 0.f;
		FGameplayTag Faction;
	};
	TArray<FPositionTask> PositionTasks;
	void UpdateGroupPositions();
	// Ein geplantes Bauwerk anlegen; liefert INDEX_NONE, wenn der Platz nicht taugt
	int32 BuildPlannedWork(const FMilPlannedWork& Work, const FVector& Origin, float Yaw,
		TConstArrayView<FMilUnitId> Workers, const FGameplayTag& Faction, FString* OutReason);

	void UpdateMinefields();
	TArray<FMilMinefieldState> Minefields;
	// B-M10: angefangene Minen je Feld (Minenjagd raeumt langsam)
	TMap<int32, float> NavalClearProgress;
	void UpdateIEDs();
	// Kettenfahrzeuge walzen Stacheldraht nieder (Z-M3)
	void UpdateCrushing();
	void UpdateAIEngineering();
	float AIAccumulator = 0.f;
	TSet<int32> AIBreachTargets;
	void DetonateIED(int32 IED);
	TArray<FMilIEDState> IEDs;
	struct FDefuseTask { int32 IED = INDEX_NONE; TArray<FMilUnitId> Workers; float Progress = 0.f; FGameplayTag Faction; };
	struct FPlaceTask { int32 IED = INDEX_NONE; FMilUnitId Worker; float Progress = 0.f; float IdleSeconds = 0.f; bool bExplosivesTaken = false; };
	TArray<FPlaceTask> PlaceTasks;
	struct FOccupant { int32 Structure = INDEX_NONE; int32 Slot = INDEX_NONE; bool bInside = false; float WaitSeconds = 0.f; FMilCommandId Approach;
		TArray<FVector> Route; int32 RouteIndex = 0;	// Route: Laufweg im Gebaeude (H2-M4)
		float EnterTimer = -1.f;						// S-M3: >= 0 = steigt gerade ein (ungedeckt), zaehlt hoch
		float EnterSeconds = 0.f; };					// Dauer des gewaehlten Zugangs
	TMap<FMilUnitId, FOccupant> Occupants;
	struct FClearTask { int32 Structure = INDEX_NONE; TArray<FMilUnitId> Attackers; FGameplayTag Faction; int32 Floor = 0; bool bAtDoor = false;
		bool bGrenadesThrown = false; float Timer = 0.f; float WaitSeconds = 0.f; FMilCommandId Approach; int32 RandomSeed = 0;
		// Raum fuer Raum (H2-M5): Reihenfolge der Raeume (Breitensuche vom Eingang), aktueller Raum, geraeumte Raeume
		TArray<int32> RoomOrder; TArray<int32> RoomVia; int32 RoomStep = 0; int32 RoomsCleared = 0; float RoomSeconds = 0.f;
		// KA-M9: Feuerwechsel beim Eintritt (einmal je Raum) und Soldaten, die geraeumte Raeume sichern
		bool bFireExchanged = false; TArray<FMilUnitId> Securing; int32 FireHitsTaken = 0; int32 FireHitsDealt = 0; };
	TArray<FClearTask> ClearTasks;
	void UpdateClearing();
	// Raum fuer Raum (H2-M5): true = Gebaeude geraeumt
	bool StepRoomClearing(FClearTask& Task, const TArray<int32>& AtDoor, class UMilCombatSubsystem& Combat);
	int32 RoomOfSlot(const UMilStructureDefinition& Definition, const FMilStructureSlot& Slot) const;
	void UpdateDamageStage(int32 Structure);
	TArray<uint8> BuildingMask;
	TArray<FMilFireArc> FireArcs;	// S-M2: Schussfeld je Einheitenindex
	void UpdateBuildingOccupants();
	void UpdateBarricades();

	// S-M3: laufende Verbarrikadierungen
	struct FBarricadeTask { int32 Structure = INDEX_NONE; int32 Opening = INDEX_NONE; float Timer = 0.f; };
	TArray<FBarricadeTask> BarricadeTasks;
	void PlaceOccupant(int32 UnitIndex, const FMilStructureState& Structure, const FMilStructureSlot& Slot);
	// Begehbare Gebaeude (H2-M4): Raumgraph des Grundrisses (Generator H2-M3) -> Wegpunkte in Weltkoordinaten; false = kein Grundriss
	bool BuildIndoorRoute(const FMilStructureState& Structure, const FVector& From, const FMilStructureSlot& Slot, TArray<FVector>& OutRoute) const;
	void UpdateIndoorWalkers(float StepSeconds);
	void UpdateFires();
	void UpdateRoomFire(int32 Structure, float Dt, const FVector& WindDirection, float WindStrength);
	void UpdateExtinguish();
	// KA-M10: Loeschauftrag (Pioniere im Gebaeude); Room = Raum, an dem gerade geloescht wird
	struct FExtinguishTask { int32 Structure = INDEX_NONE; TArray<FMilUnitId> Workers; FGameplayTag Faction;
		int32 Room = INDEX_NONE; float WaitSeconds = 0.f; float Doused = 0.f; };
	TArray<FExtinguishTask> ExtinguishTasks;
	// Kapitel BR: Sprengung (Ladungen anbringen, zurueckziehen, Zuender) und Instandsetzung einer Bruecke
	struct FDemolishTask { int32 Structure = INDEX_NONE; TArray<FMilUnitId> Workers; FGameplayTag Faction; FVector WorkPoint = FVector::ZeroVector;
		FVector Retreat = FVector::ZeroVector; int32 Charges = 1; int32 ChargesPlaced = 0; float Work = 0.f; float Fuse = -1.f; float IdleSeconds = 0.f; };
	TArray<FDemolishTask> DemolishTasks;
	struct FBridgeRepairTask { int32 Structure = INDEX_NONE; TArray<FMilUnitId> Workers; FGameplayTag Faction; FVector WorkPoint = FVector::ZeroVector;
		float Progress = 0.f; float MaterialPaid = 0.f; float IdleSeconds = 0.f; int32 WorkersOnSite = 0; bool bMaterialShort = false; };
	TArray<FBridgeRepairTask> BridgeRepairTasks;
	void UpdateDemolitions();
	void UpdateBridgeRepairs();
	// Brueckenende (auf der Querachse, knapp innerhalb), das From naeher liegt
	FVector BridgeEndToward(const FMilStructureState& Bridge, const FVector& From) const;
	void MoveUnitsTo(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction);
	TArray<int32> Burning;
	FRandomStream FireRandom = FRandomStream(4711);
	TArray<FMilUnitId> IndoorWalkers;
	FVector NearestEntrance(const FMilStructureState& Structure, const FVector& From) const;
	void UpdatePlacing();
	TSet<FMilOrgId> AIMineOrgs;
	TArray<FDefuseTask> DefuseTasks;
	TMap<FMilVehicleId, FVector> LastVehicleLocation;
	struct FLayTask { int32 Field = INDEX_NONE; TArray<FMilUnitId> Workers; FGameplayTag Faction; FGameplayTag Supply; float Work = 0.f; float IdleSeconds = 0.f; };
	TArray<FLayTask> LayTasks;
	void UpdateLaying();
	void UpdateAntiPersonnelMines();
	struct FLaneTask { int32 Field = INDEX_NONE; int32 Lane = INDEX_NONE; TArray<FMilUnitId> Workers; FGameplayTag Faction; float SinceMove = 0.f; };
	// A-M9: Raeumfortschritt der Pionierpanzer je Sperre; laufende Gasse je Minenraeumfahrzeug und Feld
	TMap<int32, float> ObstacleClearProgress;
	TMap<TPair<FMilVehicleId, int32>, int32> VehicleLanes;
	TArray<FLaneTask> LaneTasks;
	mutable TArray<const UMilStructureDefinition*> Buildable;
	mutable bool bBuildableLoaded = false;

	TArray<FMilStructureState> Structures;
	// K7-4: Grabenlinien
	TArray<FMilTrenchLineState> TrenchLines;
	// GK-M1: Lage eines Punkts zur Linie eines Grabenstuecks - Bogenlaenge, Abstand quer (+ zur Front), Ueberstand ueber
	// ein Linienende hinaus, Ort und Richtungen der Linie dort. false = kein Stueck einer Grabenlinie.
	struct FTrenchLocal { float S = 0.f; float Lateral = 0.f; float Overshoot = 0.f; FVector2D Pos = FVector2D::ZeroVector;
		FVector2D Front = FVector2D(1.f, 0.f); FVector2D Tangent = FVector2D(0.f, 1.f); };
	bool TrenchLocal(const FMilStructureState& Piece, const FVector& Point, FTrenchLocal& Out) const;
	// Punkt im Bereich des Stuecks (Bogenlaenge [LineS0, LineS1], quer bis zur Brustwehr + Margin)
	bool InTrenchPiece(const FMilStructureState& Piece, const FVector& Point, float Margin) const;
	// Sohlenhoehe aus der Linie (statt aus dem Grundriss des Stuecks): voll bis 15 cm vor der Wand, Ausstieg ueber die Wand
	float TrenchLineFloorDrop(const FMilStructureState& Piece, const FVector& Point) const;
	// fertiges, nicht ueberbautes Stueck der Linie an der Bogenlaenge (INDEX_NONE = keins)
	int32 TrenchPieceAtS(int32 Line, float S) const;
	struct FTrenchPost { int32 Line = INDEX_NONE; float S = 0.f; FVector Location = FVector::ZeroVector; float Yaw = 0.f;
		FMilCommandId Approach; bool bArrived = false; float WaitSeconds = 0.f;
		EMilTrenchPost Kind = EMilTrenchPost::FireStep; bool bCover = false; bool bRear = false; };
	// Ort und Blick eines Grabenplatzes (an der Brustwehr bzw. umgekehrt an der Rueckwand)
	void PlaceTrenchPost(FTrenchPost& Post) const;
	const FTrenchPost* Store_FindPost(int32 UnitIndex) const;
	void ApplyTrenchPosture(FMilUnitId Unit, const FTrenchPost& Post);
	struct FTrenchAssault { int32 Line = INDEX_NONE; TArray<FMilUnitId> Attackers; FGameplayTag Faction; int32 Section = 0;
		int32 Dir = 0; bool bEntered = false; bool bGrenades = false; float Timer = 0.f; float WaitSeconds = 0.f; int32 Seed = 1;
		int32 Cleared = 0; FVector Entry = FVector::ZeroVector; };
	TArray<FTrenchAssault> TrenchAssaults;
	void UpdateTrenchAssaults();
	void SectionDefenders(int32 Line, int32 Section, const FGameplayTag& Attacker, TArray<int32>& Out) const;
	FVector SectionPoint(int32 Line, int32 Section) const;
	int32 NumSections(int32 Line) const;
	TMap<FMilUnitId, FTrenchPost> TrenchPosts;
	// Laden: gespeicherter Index einer Grabenlinie -> neuer Index (RestoreState; RestoreTrenchState uebersetzt damit)
	TMap<int32, int32> RestoredLineIndex;
	// GK-M4: besetzbare Bauwerke, die an die Linie gebaut sind (hinein, davor, dahinter), mit ihrer Bogenlaenge
	void CollectTrenchAttachments(int32 Line, TArray<TPair<int32, float>>& Out) const;
	// Einen Soldaten auf einen Platz eines Bauwerks schicken (wie StartOccupy, einzeln)
	bool AssignOccupant(FMilUnitId Unit, int32 Structure, int32 Slot, const FGameplayTag& Faction);
	void UpdateTrenchPosts(TArray<FMilFireArc>& InOutFireArcs);
	int32 RegisterTrenchLine(const UMilStructureDefinition& Definition, TConstArrayView<FVector> RawPoints, const TArray<int32>& Pieces);
	// K7-5: Einbau-Variante setzen bzw. ueberbautes Grabenstueck dem Bauwerk darueber zuordnen
	void SetAttachVariant(int32 Structure, uint8 Variant);
	void ApplyCover(int32 Piece, int32 Structure);
public:
	static uint8 AttachVariantFor(EMilTrenchAttach Mode, float TrenchDepth)
	{
		const bool bDeep = TrenchDepth >= 140.f;
		return Mode == EMilTrenchAttach::Into ? (bDeep ? 2 : 1) : (Mode == EMilTrenchAttach::Front || Mode == EMilTrenchAttach::Rear) ? (bDeep ? 4 : 3) : 0;
	}
private:
	// FW-M6: Tunnel und Durchgehende
	TArray<FMilTunnelState> Tunnels;
	struct FTunnelTraveler
	{
		int32 Tunnel = INDEX_NONE;
		bool bForward = true;		// von A nach B
		bool bInside = false;		// im Tunnel (sonst unterwegs zum Mundloch)
		bool bReturning = false;	// nach Einsturz umgekehrt - am Mundloch kein Folgeauftrag
		bool bOccupy = false;
		float Distance = 0.f;		// Bogenlaenge ab Mundloch A
		float WaitSeconds = 0.f;
		FVector Target = FVector::ZeroVector;
		FGameplayTag Faction;
	};
	TMap<FMilUnitId, FTunnelTraveler> Travelers;
	int32 RegisterTunnel(const TArray<int32>& Sections, const FVector& MouthA, const FVector& MouthB, const FGameplayTag& Faction);
	void UpdateTunnelTravelers(float StepSeconds);
	void OnTunnelSectionDestroyed(int32 Section);
	const FTunnelTraveler* FindTraveler(int32 UnitIndex) const;
	// Raster der Bauwerke (UT-M12): Die Ueberlappungspruefung lief ueber **alle** Bauwerke - je Platz neun
	// Punkttests gegen jedes vorhandene Bauwerk. Beim Eingraben wird das quadratisch: Gemessen im Lastfall
	// UnitTactics 0,6 ms je Bauplatz bei 1 260 Bauwerken und 1,7 ms bei 2 520. Bauwerke werden nur angehaengt
	// (und beim Laden alle verworfen), darum darf das Raster Indizes halten.
	TMap<FIntPoint, TArray<int32>> StructureGrid;
	// Erstes fertiges, intaktes Bauwerk (kleinster Index), dessen Grundriss mit Rand den Ort enthaelt und das Predicate erfuellt
	// Kandidaten (aufsteigend, ohne Doppelte) fuer Bauwerke, deren Grundriss mit Rand den Ort enthalten kann
	void GatherStructuresNear(const FVector& Location, float MarginCm, TArray<int32>& Out) const;
	template <typename FPredicate>
	const FMilStructureState* FindFirstStructureNear(const FVector& Location, float MarginCm, FPredicate&& Predicate) const;
	static constexpr float StructureGridCellCm = 2000.f;	// 20 m - groesser als jeder Grundriss im Spiel
	// Zellen, die der Umriss (Mitte + halbe Diagonale) beruehrt
	static void StructureGridCells(const FVector& Location, const FVector2D& Half, TArray<FIntPoint>& OutCells);
	void AddToStructureGrid(int32 Index);
	TArray<int32> StructureOfUnit;
	// FW-M2: Gelaende mit Grabmaske (gesucht beim ersten Bedarf; ohne Gelaende keine Absenkung)
	mutable TWeakObjectPtr<class AMilTerrainActor> DigTerrain;
	mutable bool bDigTerrainSearched = false;
	bool HasDigTerrain() const;
	float Accumulator = 0.f;
};
