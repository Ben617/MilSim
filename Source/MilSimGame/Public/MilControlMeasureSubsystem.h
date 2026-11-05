#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilControlMeasure.h"
#include "MilControlMeasureSubsystem.generated.h"

class UInstancedStaticMeshComponent;
class UTextRenderComponent;

// Darstellung eines Steuerungsmittels (D-M1, PLATZHALTER): flache Balken entlang des Umrisses, Name als Text von oben lesbar
UCLASS()
class MILSIMGAME_API AMilControlMeasureActor : public AActor
{
	GENERATED_BODY()

public:
	AMilControlMeasureActor();
	void Show(const FMilControlMeasure& Measure);

private:
	UPROPERTY(VisibleAnywhere, Category = "ControlMeasure")
	TObjectPtr<UInstancedStaticMeshComponent> Segments;

	UPROPERTY(VisibleAnywhere, Category = "ControlMeasure")
	TObjectPtr<UTextRenderComponent> Label;
};

// Steuerungsmittel (Kapitel D, D-M1): Phasenlinien, Streifen, Ziele, Verfuegungsraeume, Sammelpunkte je Fraktion. Planungsdaten
// fuer Auftraege hoeherer Ebene (D-M2 ff.); Darstellung nur fuer die eigene Fraktion.
UCLASS()
class MILSIMGAME_API UMilControlMeasureSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// Anlegen (Name leer = Standardname); liefert die Id
	int32 Add(EMilControlMeasureType Type, const FGameplayTag& Faction, TConstArrayView<FVector2D> Points, float Size = -1.f, const FString& Name = FString());
	bool Remove(int32 Id);
	bool SetSize(int32 Id, float Size);
	// Punkte ersetzen (Planungsgrafik auf der Lagekarte verschieben oder aendern, ST-M7)
	bool SetPoints(int32 Id, TConstArrayView<FVector2D> Points);
	// Um einen Vektor verschieben (Ziehen auf der Lagekarte)
	bool Move(int32 Id, const FVector2D& Delta);
	const FMilControlMeasure* Find(int32 Id) const;
	TConstArrayView<FMilControlMeasure> GetAll() const { return Measures; }
	// Naechstes Steuerungsmittel der Fraktion in MaxDistance (Art optional), sonst 0
	int32 FindNearest(const FVector2D& Location, const FGameplayTag& Faction, float MaxDistance, TOptional<EMilControlMeasureType> Type = {}) const;

	DECLARE_MULTICAST_DELEGATE_OneParam(FMilControlMeasureChanged, int32 /*Id*/);
	FMilControlMeasureChanged OnChanged;

private:
	TArray<FMilControlMeasure> Measures;
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<AMilControlMeasureActor>> Actors;
	int32 NextId = 1;
	TMap<uint8, int32> Counters;
	void UpdateActor(const FMilControlMeasure& Measure);
};
