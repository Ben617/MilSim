#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MilVehicleModel.generated.h"

class UStaticMesh;

// Echtes Fahrzeugmodell (Kapitel FM, FM-3): Wanne und je Waffenstation ein drehbares Teil.
// Reine Darstellung wie UMilVisualSet: kein Spielwert haengt daran, ein fehlendes Modell fuehrt zum Platzhalter.
//
// Konvention (geprueft beim Einlesen, MilModelCheck): Ursprung Bodenmitte, X nach vorn. Die Wanne traegt den Socket
// "Turret" (Station 0) bzw. "Turret_<i>"; das Stationsteil hat seinen Ursprung im Drehpunkt und traegt "Gun_<i>" und
// "Muzzle_<i>".
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleModel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TSoftObjectPtr<UStaticMesh> Hull;

	// Je Waffenstation ein Teil (Index = Station der Definition); leer = die Station ist in der Wanne enthalten
	// bzw. dreht sich nicht sichtbar
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TArray<TSoftObjectPtr<UStaticMesh>> Stations;

	// Hoehenrichtteil je Station (Rohr mit Blende, Spieltest 2026-11-13): Ursprung im Schildzapfen, sitzt im Socket
	// "Elevation_<i>" des Stationsteils und kippt um Y. Leer = das Rohr ist Teil der Station.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TArray<TSoftObjectPtr<UStaticMesh>> Elevations;

	// Hubschrauber: Nabe und Blaetter (dreht im Spiel), Ursprung in der Nabe, sitzt im Socket "Rotor" der Wanne
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TSoftObjectPtr<UStaticMesh> Rotor;

	// Hoehenversatz des Modells im Spiel (cm): Schiffe liegen mit dem Tiefgang im Wasser (negativ). Die Einlese-Pruefung
	// misst das Modell ohne Versatz (Ursprung am Kiel).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	float ZOffset = 0.f;

	// Eigener Anstrich statt Tarnmuster (Alpha > 0): Marinegrau, Luftwaffengrau
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	FLinearColor PaintColor = FLinearColor(0.f, 0.f, 0.f, 0.f);

	bool IsSet() const { return !Hull.IsNull(); }

	static FName RotorSocket() { return FName(TEXT("Rotor")); }
	// Kapitel NR: zweiter Rotor (Tandem, z. B. Chinook) - dasselbe Rotorteil im Socket "Rotor_1", gegenlaeufig
	static FName SecondRotorSocket() { return FName(TEXT("Rotor_1")); }
	static FName ElevationSocket(int32 Station) { return FName(*FString::Printf(TEXT("Elevation_%d"), Station)); }

	// Name des Drehpunkt-Sockets der Station in der Wanne
	static FName TurretSocket(int32 Station)
	{
		return Station == 0 ? FName(TEXT("Turret")) : FName(*FString::Printf(TEXT("Turret_%d"), Station));
	}
};

// Zuordnung Fahrzeugdefinition -> Modell. Schluessel ist der Asset-Name der Definition (z. B.
// DA_Vehicle_DEU_Boxer), damit Simulationsdaten und Darstellung getrennt bleiben. Erzeugt von
// Scripts/Python/import_vehicle_models.py.
UCLASS(BlueprintType)
class MILSIMCORE_API UMilVehicleModelCatalog : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TMap<FName, FMilVehicleModel> Models;

	const FMilVehicleModel* Find(FName Definition) const
	{
		const FMilVehicleModel* Found = Models.Find(Definition);
		return Found && Found->IsSet() ? Found : nullptr;
	}
};
