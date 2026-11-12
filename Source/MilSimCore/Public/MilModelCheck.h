#pragma once

#include "CoreMinimal.h"
#include "MilModelCheck.generated.h"

// Werkzeugkette fuer Fahrzeugmodelle (Kapitel FM, FM-2, docs/CONCEPT_MODELS.md §3.1/§3.4).
//
// Zwei Teile, beide rein (ohne Engine-Objekte) und darum ohne Editor pruefbar:
// 1) Grundkoerper (Weg C): aus den Massen eines Fahrzeugs (Data/Art/Vehicles/models.csv) und seiner Definition
//    (Waffenstationen, Sitze) entsteht ein grober Koerper mit richtigen Proportionen, Ursprung, Sockets und UVs.
//    Er ist Vorstufe fuer die Handarbeit (Massstab und Sockets stimmen von Anfang an) und besserer Platzhalter.
// 2) Einlese-Pruefung: jedes Modell - Grundkoerper wie spaeteres Handmodell aus Blender - wird gegen die Vorgaben
//    aus §3.4 geprueft: Masse, Ursprung, Sockets je Definition (Zahl und Reihenfolge der Stationen), Texeldichte,
//    Nanite, Dreiecksgrenze des Rueckfallmodells, Lizenz.
//
// Einheiten: cm, Ursprung in der Bodenmitte, X nach vorn, Z nach oben (Unreal).

UENUM(BlueprintType)
enum class EMilBaseBodyLayout : uint8
{
	Tracked		UMETA(DisplayName = "Kette"),
	Wheeled		UMETA(DisplayName = "Rad"),
	Heli		UMETA(DisplayName = "Hubschrauber"),
};

UENUM(BlueprintType)
enum class EMilTurretKind : uint8
{
	None		UMETA(DisplayName = "keiner"),
	Station		UMETA(DisplayName = "Waffenstation"),
	Small		UMETA(DisplayName = "klein (Schuetzenpanzer)"),
	Large		UMETA(DisplayName = "gross (Kampfpanzer, Haubitze)"),
};

// Eingabe des Grundkoerpers: eine Zeile aus models.csv plus Stationen und Sitze der Definition
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilBaseBodySpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	EMilBaseBodyLayout Layout = EMilBaseBodyLayout::Tracked;

	// Wanne ohne Rohr bzw. Rumpf ohne Rotor
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (Units = "Centimeters"))
	float Length = 700.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (Units = "Centimeters"))
	float Width = 350.f;

	// Hoehe bis Turmdach bzw. Rotorkopf
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (Units = "Centimeters"))
	float Height = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	int32 Axles = 4;

	// Laufrollen je Seite
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	int32 RoadWheels = 6;

	// Rohrlaenge der Hauptwaffe ab Turmfront (0 = Maschinengewehr der Waffenstation)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model", meta = (Units = "Centimeters"))
	float GunLength = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	float GunCaliberMm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	EMilTurretKind Turret = EMilTurretKind::None;

	// Aus der Definition
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	int32 Stations = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	int32 Seats = 0;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilModelSocket
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	FVector Location = FVector::ZeroVector;
};

// Dreiecksnetz des Grundkoerpers (flach schattiert: je Flaeche eigene Eckpunkte)
struct MILSIMCORE_API FMilBaseBodyMesh
{
	TArray<FVector3f> Positions;
	TArray<FVector3f> Normals;
	TArray<FVector2f> UVs;
	TArray<int32> Indices;		// je drei ein Dreieck, gegen den Uhrzeigersinn von aussen gesehen (Unreal: Vorderseite)
	TArray<FMilModelSocket> Sockets;
	int32 Parts = 0;

	int32 NumTriangles() const { return Indices.Num() / 3; }
	FBox3f Bounds() const;
};

// Gemessene Werte eines Modells (aus einem Static Mesh im Editor oder direkt aus einem Grundkoerper)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilModelMeasure
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	FVector BoundsMin = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	FVector BoundsMax = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	TArray<FMilModelSocket> Sockets;

	// Dreiecke der Quellgeometrie (Nanite)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	int32 Triangles = 0;

	// Dreiecke des Rueckfallmodells (Darstellung ohne Nanite); 0 = unbekannt, dann gilt Triangles
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	int32 FallbackTriangles = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	int32 MaterialSlots = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	bool bNanite = false;

	// Bildpunkte je Meter bei der Bezugstextur; < 0 = nicht messbar (keine UVs)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	float TexelDensity = -1.f;

	// Herkunft im Lizenzregister eingetragen (eigene Erzeugung gilt als eingetragen)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	bool bLicensed = false;
};

// Vorgaben aus §3.4
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilModelLimits
{
	GENERATED_BODY()

	// Abweichung der Masse (Anteil)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	float SizeTolerance = 0.05f;

	// Ursprung: Unterkante hoechstens so weit von 0, Mitte quer hoechstens so weit von 0 (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	float OriginTolerance = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	float TargetTexelDensity = 1024.f;

	// Erlaubte Abweichung der Texeldichte (Anteil)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	float TexelTolerance = 0.25f;

	// Rueckfallmodell (Stufe "niedrig"): hoechstens so viele Dreiecke
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	int32 MaxFallbackTriangles = 25000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Model")
	int32 MaxMaterialSlots = 2;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilModelCheckResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Model")
	TArray<FString> Errors;

	UPROPERTY(BlueprintReadOnly, Category = "Model")
	TArray<FString> Warnings;

	bool Passed() const { return Errors.IsEmpty(); }
};

namespace MilSim::BaseBody
{
	// Grundkoerper bauen. Bekannte Grenzen (PLATZHALTER): Kastenformen, keine Kettenglieder, kein Rotorblatt (der
	// Rotor ist ein eigenes Teil mit Socket "Rotor"); Formarbeit bleibt Handarbeit (Weg A).
	MILSIMCORE_API void Build(const FMilBaseBodySpec& Spec, FMilBaseBodyMesh& Out);

	// Bausteine (auch fuer Tests): Quader, Quader mit abgeschraegter Front (Wanne, Turm), Zylinder entlang einer Achse
	// (0 = X, 1 = Y, 2 = Z). UVs dreiseitig projiziert, 1 UV-Einheit = 1 m.
	MILSIMCORE_API void AddBox(FMilBaseBodyMesh& Out, const FVector3f& Center, const FVector3f& Size);
	MILSIMCORE_API void AddSlopedBox(FMilBaseBodyMesh& Out, const FVector3f& Center, const FVector3f& Size, float FrontSetback);
	MILSIMCORE_API void AddCylinder(FMilBaseBodyMesh& Out, const FVector3f& Center, float Radius, float Length, int32 Axis, int32 Segments = 12);
}

namespace MilSim::ModelCheck
{
	// Sockets, die ein Modell dieser Definition haben MUSS: Turret (wenn ein Turm da ist und es Stationen gibt),
	// Gun_<i> und Muzzle_<i> je Station in der Reihenfolge der Definition, Seat_<n> je Sitz, Exhaust.
	// Hatch_<n>, Smoke_<n>, Rotor sind erlaubt, aber nicht verlangt.
	MILSIMCORE_API TArray<FName> RequiredSockets(int32 Stations, int32 Seats, bool bTurret);

	// Bildpunkte je Meter: Wurzel aus (UV-Flaeche / Weltflaeche in m^2) mal Texturgroesse. Positionen in cm.
	MILSIMCORE_API float TexelDensity(TConstArrayView<FVector3f> Positions, TConstArrayView<FVector2f> UVs, TConstArrayView<int32> Indices,
		float TextureSize = 1024.f);

	// Messung eines Grundkoerpers ohne Umweg ueber ein Asset
	MILSIMCORE_API FMilModelMeasure Measure(const FMilBaseBodyMesh& Mesh, bool bNanite, bool bLicensed);

	// Pruefung gegen die Vorgaben. Spec liefert Masse, Stationen, Sitze und Turm.
	MILSIMCORE_API FMilModelCheckResult Check(const FMilModelMeasure& Measure, const FMilBaseBodySpec& Spec, const FMilModelLimits& Limits);
}
