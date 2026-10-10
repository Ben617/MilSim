#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "MilSimSettings.generated.h"

class UMilEchelonDefinition;
class AMilUnitRepresentationActor;

// Projektweite MilSim-Einstellungen (Projekteinstellungen > Game > MilSim, gespeichert in DefaultGame.ini).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MilSim"))
class MILSIMGAME_API UMilSimSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UMilSimSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Alle Hierarchieebenen; daraus werden die Regeln fuer erlaubte Unterebenen gebaut
	UPROPERTY(Config, EditAnywhere, Category = "Organization")
	TArray<TSoftObjectPtr<UMilEchelonDefinition>> EchelonDefinitions;

	// Fraktion des lokalen Spielers (Phase 1: fest; spaeter aus Sandbox-Konfiguration)
	UPROPERTY(Config, EditAnywhere, Category = "Player", meta = (Categories = "MilSim.Faction"))
	FGameplayTag DefaultPlayerFaction;

	// Abstand zwischen Formationsplaetzen bei Gruppenbewegung
	UPROPERTY(Config, EditAnywhere, Category = "Commands", meta = (ClampMin = "50", Units = "Centimeters"))
	float FormationSpacing = 250.f;

	// Darstellungsklasse fuer Einheiten (Phase 1: Platzhalter-Actor fuer jede Einheit)
	UPROPERTY(Config, EditAnywhere, Category = "Representation")
	TSoftClassPtr<AMilUnitRepresentationActor> UnitRepresentationClass;

	UPROPERTY(Config, EditAnywhere, Category = "Representation", meta = (Categories = "MilSim.Faction"))
	TMap<FGameplayTag, FLinearColor> FactionColors;

	UPROPERTY(Config, EditAnywhere, Category = "Representation")
	FLinearColor UnknownFactionColor = FLinearColor(0.6f, 0.6f, 0.6f);

	FLinearColor GetFactionColor(const FGameplayTag& Faction) const;
};
