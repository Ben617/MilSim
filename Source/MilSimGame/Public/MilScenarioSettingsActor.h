#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "MilScenarioSettingsActor.generated.h"

// Szenario-Einstellungen einer Karte (Kapitel Z): fester Wind fuer die Rauchdrift, Schalter fuer Schuetzenminen.
// Hoechstens ein Actor je Karte; ohne Actor gelten die Standardwerte.
UCLASS()
class MILSIMGAME_API AMilScenarioSettingsActor : public AInfo
{
	GENERATED_BODY()

public:
	// Windrichtung (wohin der Wind weht, Grad wie Yaw) und Staerke
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	float WindDirectionYaw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float WindSpeed = 1.f;

	// Schuetzenminen erlaubt (Z-M5; standardmaessig aus)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	bool bAntiPersonnelMines = false;

	// Befehlsverzug (D-M4): Befehle des Spielers laufen ueber die Ebenen (Zug 5 s ... Brigade 60 s); aus = sofort (Standard)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	bool bCommandDelay = false;

	// Verwundung (A-M10): ein Teil der toedlichen Treffer verwundet schwer; Erste Hilfe, Sanitaetsfahrzeug, Verbandsplatz (Standard aus)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scenario")
	bool bWounding = false;

	// Wind als Geschwindigkeit in cm/s
	FVector GetWindVelocity() const { return FRotator(0.f, WindDirectionYaw, 0.f).Vector() * WindSpeed * 100.f; }

	// Einstellungen der Welt (erster Actor) oder nullptr
	static const AMilScenarioSettingsActor* Find(const UWorld* World);
};
