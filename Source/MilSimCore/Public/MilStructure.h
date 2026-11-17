#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilStructureSlot.h"
#include "MilBuildingLayout.h"
#include "MilStructure.generated.h"

// Feldbefestigung (Kapitel Pioniere, ENG-M1): Bauwerke als Daten (Schuetzenloch, Graben, Stellungen, Bunker ...).
// Rein, testbar: Schutzfaktor je Bedrohung, Lage eines Punktes im Grundriss, Plaetze in Weltkoordinaten.

// Bedrohungsart fuer den Schutz in Stellung
UENUM(BlueprintType)
enum class EMilStructureThreat : uint8
{
	Rifle,		// Gewehr, MG, Praezisionsgewehr, Pistole
	Fragment,	// Handgranate, Granatpistole, Splitter
	Indirect,	// Moerser, Artillerie (ausser Volltreffer)
	AntiTank,	// Panzerfaust, Sprengladung
};

// Wirkung auf das Navmesh (ENG-M4, Sperren): das Spielmodul bildet sie auf Navmesh-Flaechen je Agent ab
UENUM(BlueprintType)
enum class EMilObstacleNav : uint8
{
	None,			// Stellung: keine Wirkung
	VehicleBlocked,	// Panzersperre, Barrikade: Fahrzeuge gesperrt, Infanterie passiert
	Costly,			// Stacheldraht: alle meiden die Flaeche (hohe Kosten), passierbar
	Blocked,		// fuer alle gesperrt
	Trench,			// Graben (S-M7): gedeckter Weg fuer Infanterie (billig), fuer Fahrzeuge kein Weg
};

// Schadensfaktor fuer Soldaten in Stellung je Bedrohung (1 = kein Schutz, 0 = voller Schutz)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilStructureProtection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0", ClampMax = "1"))
	float Rifle = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0", ClampMax = "1"))
	float Fragment = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0"))
	float Indirect = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0"))
	float AntiTank = 1.f;

	float For(EMilStructureThreat Threat) const;
	static FMilStructureProtection DefaultStructureDamage() { FMilStructureProtection P; P.Rifle = 0.f; P.Fragment = 0.1f; P.Indirect = 1.f; P.AntiTank = 2.f; return P; }
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilStructureDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	// MilSim.Structure.*
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (Categories = "MilSim.Structure"))
	FGameplayTag StructureType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	FText DisplayName;

	// Halbe Ausdehnung des Grundrisses (X vorn, Y rechts), Hoehe der Darstellung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	FVector2D HalfExtent = FVector2D(100.f, 100.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", Units = "Centimeters"))
	float Height = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	TArray<FMilStructureSlot> Slots;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	FMilStructureProtection Protection;

	// Volltreffer im Steilfeuer: innerhalb dieses Abstands zum Einschlag kein Schutz
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", Units = "Centimeters"))
	float DirectHitRadius = 150.f;

	// Deckungssektor (S-M6): halber Oeffnungswinkel in Grad um die Frontrichtung des Bauwerks (dessen Yaw).
	// 0 = rundum wie bisher. Feuer aus einer Richtung ausserhalb des Sektors trifft ungedeckt - ein Schuetzenloch
	// deckt nach vorn und zur Seite, von hinten ist es offen.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "180"))
	float CoverSector = 0.f;

	// Sichtbarkeit der Soldaten in Stellung (Faktor auf die Erkennungsweite, ENG-M1 vorbereitet)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "1"))
	float ConcealmentFactor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "1"))
	float MaxHealth = 500.f;

	// Schaden am Bauwerk (ENG-M3): Faktor auf den Sprengschaden einer Explosion je Bedrohung (Gewehr wirkt nicht)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	FMilStructureProtection StructureDamage = FMilStructureProtection::DefaultStructureDamage();

	// Unter halber Lebensdauer "beschaedigt": Schutz nur noch zur Haelfte; zerstoert: kein Schutz
	// Einsturz (Gebaeude, Bunker): Soldaten darin erhalten diesen Anteil ihrer Hoechstgesundheit als Schaden
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "1"))
	float CollapseDamageFraction = 0.f;

	// Bauen (ENG-M2): Arbeit in Soldaten-Sekunden, Material, wer bauen darf (leer = jeder)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "0"))
	float BuildWork = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "0"))
	float BuildMaterial = 0.f;

	// FW-M3: Gut, aus dem BuildMaterial bezahlt wird (leer = MilSim.Supply.BuildMaterial; Betonbauten: MilSim.Supply.Concrete)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (Categories = "MilSim.Supply"))
	FGameplayTag BuildSupply;

	FGameplayTag GetBuildSupply() const
	{
		return BuildSupply.IsValid() ? BuildSupply : FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"), false);
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (Categories = "MilSim.Ability"))
	FGameplayTagContainer RequiredAbilities;

	// Sperre (ENG-M4): Wirkung auf das Navmesh, sobald fertig gebaut; zerstoert = keine Wirkung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Obstacle")
	EMilObstacleNav ObstacleNav = EMilObstacleNav::None;

	// FW-M4: darf an bzw. in einen Graben gesetzt werden (Bunker, Kampfstaende, Unterstand)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks")
	bool bTrenchAttach = false;

	// FW-M4: Eingang (lokal, cm; Null = Mitte der Rueckseite); dorthin fuehrt der Verbindungsgraben
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks")
	FVector2D EntranceOffset = FVector2D::ZeroVector;

	FVector2D GetEntrance() const { return EntranceOffset.IsZero() ? FVector2D(-HalfExtent.X, 0.f) : EntranceOffset; }

	// FW-M4: Linienende (Stirnwand) bzw. Verbindungsstueck des Grabens (nur Grabenabschnitte)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks")
	TObjectPtr<UMilStructureDefinition> LineEnd;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks")
	TObjectPtr<UMilStructureDefinition> LineConnector;

	// FW-M5: Eingangsgraben eines frei gebauten, eingegrabenen Bauwerks (Bunker, Unterstand): Stueck (Verbindungsgraben)
	// vom Eingang nach hinten ueber EntranceTrenchLength, am Ende eine Stirnwand mit Steigbrettern. Am Graben gebaut
	// (FW-M4) fuehrt stattdessen der Verbindungsgraben vom Graben zum Eingang.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks")
	TObjectPtr<UMilStructureDefinition> EntranceTrench;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks")
	TObjectPtr<UMilStructureDefinition> EntranceTrenchEnd;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks", meta = (ClampMin = "0", Units = "Centimeters"))
	float EntranceTrenchLength = 0.f;

	// FW-M6: Tunnelabschnitt (unterirdischer Gang, nach Zeichnung zwischen zwei eingegrabenen Bauwerken bzw. Graeben).
	// Das Gelaende wird nicht ausgeschnitten (ausser in der Schnittansicht); an der Oberflaeche liegt nur eine Spur.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks")
	bool bTunnel = false;

	// Spieltest 2026-11-16: Gelaendeobjekt der Karte als Instanz statt als eigener Actor (Hecken - tausende je Karte).
	// Nur wirksam ohne Plaetze, Grube und Navmesh-Wirkung und mit Modell (AMilInstancedStructures::CanInstance).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks")
	bool bWorldInstance = false;

	// FW-M6: Sohle des Tunnels unter dem Gelaende (Darstellung der Durchgehenden in der Schnittansicht)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks", meta = (ClampMin = "0", Units = "Centimeters"))
	float TunnelDepth = 0.f;

	// FW-M6: unterirdisch - Sprengwirkungen darunter schaden nicht, und nur Treffer nahe dem Grundriss zaehlen
	// (0 = jede Wirkung im Radius wie bisher). Ein schwerer Treffer laesst den Abschnitt einstuerzen.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks", meta = (ClampMin = "0"))
	float MinBlastDamage = 0.f;

	// Kapitel FW (FW-M1): eingegraben - so tief liegt die Sohle unter dem Gelaende (0 = aufgesetzt). Das Gelaende wird
	// ueber dem Grundriss ausgeschnitten (Grabmaske), das Modell bringt Waende, Sohle und Brustwehr mit.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks", meta = (ClampMin = "0", Units = "Centimeters"))
	float DigDepth = 0.f;

	// Grube, die die Grabmaske ausschneidet (halbe Ausdehnung X/Y; Null = Grundriss). Kleiner als der Grundriss, weil
	// Brust- und Rueckenwehr auf dem Gelaende liegen.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks", meta = (Units = "Centimeters"))
	FVector2D DigHalfExtent = FVector2D::ZeroVector;

	FVector2D GetDigHalfExtent() const { return DigHalfExtent.IsZero() ? HalfExtent : DigHalfExtent; }

	// Bauen nach Zeichnung (FW-M1): Laenge eines Abschnitts entlang der Linie (0 = Laenge des Grundrisses) und das
	// Eckstueck, das an jedem Knick der Zeichnung sitzt (leer = keine Eckstuecke)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks", meta = (ClampMin = "0", Units = "Centimeters"))
	float LineSegmentLength = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fieldworks")
	TObjectPtr<UMilStructureDefinition> LineCorner;

	float GetLineSegmentLength() const { return LineSegmentLength > 0.f ? LineSegmentLength : 2.f * HalfExtent.Y; }

	// Ab diesem Baufortschritt bietet das Bauwerk Schutz (anteilig)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "0", ClampMax = "1"))
	float UsableFraction = 0.5f;

	// Gebaeude (Kapitel Strukturen, H-M1): Geschosse (0 = keine, Feldbefestigung), Geschosshoehe; bSolid = Waende sperren Sicht,
	// Schuesse und Bewegung (Navmesh-Loch), Zugang ueber die Eingaenge (relativ zum Mittelpunkt)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "0"))
	int32 Floors = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "100", Units = "Centimeters"))
	float FloorHeight = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	bool bSolid = false;

	// Gelaende (H-M5): sperrt nur die Sicht (Hecke, hohe Mauer ohne bSolid), Bewegung nach ObstacleNav
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	bool bBlocksSight = false;

	// Fahrzeuge im Grundriss langsamer (Wald; Kette halb so stark betroffen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain", meta = (ClampMin = "0.05", ClampMax = "1"))
	float VehicleSpeedFactor = 1.f;

	// Bruecke (H-M5): Traglast in Tonnen (> 0 = Bruecke ueber Wasser; schwerere Fahrzeuge halten davor), sprengbar
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain", meta = (ClampMin = "0"))
	float BridgeLoadTons = 0.f;

	// Furt (H2-M2): Wasser im Grundriss fuer Infanterie (langsam, InfantryFordSpeedFactor) und Landfahrzeuge jeder Last (VehicleSpeedFactor)
	// passierbar; Querung entlang der lokalen X-Achse wie eine Bruecke
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	bool bFord = false;

	// Platzhalterfarbe (A > 0: gesetzt), z. B. Wald gruen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terrain")
	FLinearColor PlaceholderColor = FLinearColor(0.f, 0.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FVector2D> Entrances;

	// Neue Typen (H2-M7): Anfangszustand als Anteil der Lebenspunkte (Ruinen < 1: beschaedigt bzw. teilweise eingestuerzt)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0.01", ClampMax = "1"))
	float InitialHealthFraction = 1.f;

	// Brand (H2-M6): Entzuendlichkeit 0..1 (Holz/Scheune hoch, Beton niedrig) - Entzuendung durch Sprengtreffer und Ausbreitung im Wind
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "0", ClampMax = "1"))
	float Flammability = 0.f;

	// Gebaeudegenerator (H2-M3): Raumraster, Treppenhaus, Fenster, Plaetze; Ergebnis ueber GetLayout (beim ersten Aufruf erzeugt)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	FMilBuildingParams Generator;

	// Explosion bei Zerstoerung (H-M4, z. B. Tankstelle): Radius und Sprengschaden; 0 = keine
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "0", Units = "Centimeters"))
	float ExplosionRadius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "0"))
	float ExplosionDamage = 0.f;

	// Hoehe des Bauwerks: Geschosse x Geschosshoehe bzw. Height
	float GetTotalHeight() const { return Floors > 0 ? Floors * FloorHeight : Height; }
	int32 CountSlots(EMilSlotKind Kind) const { int32 N = 0; for (const FMilStructureSlot& S : Slots) { N += S.Kind == Kind ? 1 : 0; } return N; }

	// Grundriss aus dem Generator (H2-M3; nur Gebaeude mit Geschossen sinnvoll), zwischengespeichert
	const FMilBuildingLayout& GetLayout() const;

	// Plaetze zum Besetzen. Ein Gebaeude mit Geschossen, dem im Asset keine eingetragen sind, bekommt die
	// aus seinem Grundriss (Fenster, Tueren, Innenraum, Dach) - sonst koennte niemand hinein, obwohl der
	// Generator die Plaetze kennt. Das war der Grund, warum erzeugte Ortschaften nicht zu besetzen waren
	// (Spieltest 2026-10-27). Hand gepflegte Plaetze gehen weiterhin vor.
	TConstArrayView<FMilStructureSlot> GetSlots() const
	{
		return !Slots.IsEmpty() || Floors <= 0 ? TConstArrayView<FMilStructureSlot>(Slots)
			: TConstArrayView<FMilStructureSlot>(GetLayout().Slots);
	}
	// Plaetze aus dem Generator uebernehmen (Inhaltsskript, neue Gebaeudetypen)
	UFUNCTION(BlueprintCallable, Category = "Building")
	void ApplyGeneratedSlots();
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(PrimaryAssetType, GetFName()); }

private:
	mutable TOptional<FMilBuildingLayout> CachedLayout;
};

namespace MilSim::Structure
{
	// Bedrohungsart aus der Waffenkategorie (MilSim.WeaponClass.*) und ob es eine Explosion ist
	MILSIMCORE_API EMilStructureThreat ThreatFor(const FGameplayTag& WeaponClass, bool bExplosion);

	// Liegt Point im (gedrehten) Grundriss um Center? Margin vergroessert den Grundriss
	MILSIMCORE_API bool Contains(const FVector& Center, float YawDegrees, const FVector2D& HalfExtent, const FVector& Point, float Margin = 0.f);

	// Durchdringung zweier Grundrisse in cm (0 = sie beruehren sich hoechstens). Rechnet mit gedrehten
	// Rechtecken, nicht mit Kreisen: Eine Lagerhalle (20 x 10 m) sperrt sonst in der kurzen Richtung 34 m,
	// weil ihre Diagonale den Kreis bestimmt - dort fielen Nachbargebaeude aus, die gar nicht anstossen.
	MILSIMCORE_API float OverlapDepth(const FVector2D& CenterA, float YawA, const FVector2D& HalfA,
		const FVector2D& CenterB, float YawB, const FVector2D& HalfB);

	// FW-M2: Absenkung (cm) eines Soldaten in der Grube eines eingegrabenen Bauwerks. Voll in der Grube (Pit = halbe
	// lichte Weite und Laenge), zum Rand hin ueber RampCm auslaufend: quer etwas innerhalb der Wand (Einstieg ueber die
	// Wand), laengs ueber das Ende hinaus - aneinanderstossende Abschnitte haben an der Fuge keine Delle, am offenen
	// Linienende steigt der Soldat aus.
	MILSIMCORE_API float FloorDrop(const FVector& Center, float YawDegrees, const FVector2D& Pit, float Depth, const FVector& Point, float RampCm = 40.f);

	// Minenfeld (ENG-M5): Wahrscheinlichkeit, auf Distance cm im Feld mindestens eine Mine auszuloesen (Dichte je Meter)
	MILSIMCORE_API float MineTriggerChance(float DensityPerMeter, float DistanceCm);

	// Platz in Weltkoordinaten
	MILSIMCORE_API FVector SlotLocation(const FVector& Center, float YawDegrees, const FMilStructureSlot& Slot);
	// mit Hoehe des Geschosses (H-M1): Center ist der Boden des Bauwerks
	MILSIMCORE_API FVector SlotLocation(const FVector& Center, float YawDegrees, const FMilStructureSlot& Slot, float FloorHeight);

	// Wirksamer Schadensfaktor: Schutz anteilig nach Baufortschritt (unter UsableFraction kein Schutz, darueber linear bis voll);
	// HealthFraction (ENG-M3): unter 0,5 nur noch halber Schutz, 0 = zerstoert (kein Schutz)
	MILSIMCORE_API float DamageFactor(const UMilStructureDefinition& Definition, EMilStructureThreat Threat, float BuildProgress, float HealthFraction = 1.f);
}
