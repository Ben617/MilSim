#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "MilControlGroups.h"
#include "MilSelection.h"
#include "MilSelectionComponent.generated.h"

class APlayerController;
class UMilUnitSubsystem;

DECLARE_MULTICAST_DELEGATE(FMilSelectionChanged);

// Auswahl des lokalen Spielers (am PlayerController). Arbeitet nur mit IDs und Simulationspositionen,
// nicht mit Actors - funktioniert damit auch mit spaeterer Darstellung ohne Actor (ISM/Mass).
UCLASS(ClassGroup = (MilSim), meta = (BlueprintSpawnableComponent))
class MILSIMGAME_API UMilSelectionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMilSelectionComponent();

	// Klick: Einheit unter dem Mauszeiger (Trace, sonst naechste projizierte Einheit)
	void SelectAtScreenPosition(const FVector2D& ScreenPosition, EMilSelectionMode Mode);

	// Auswahlrahmen: nur Einheiten der eigenen Fraktion
	void SelectInScreenRect(const FVector2D& Start, const FVector2D& End, EMilSelectionMode Mode);

	void SetSelection(TConstArrayView<FMilUnitId> Units, EMilSelectionMode Mode);

	// Alle Einheiten einer Organisation (inkl. Untereinheiten) auswaehlen
	void SelectOrganization(FMilOrgId Org, EMilSelectionMode Mode);
	void ClearSelection();

	// Ebenenwechsel (P4-M2): zum uebergeordneten Verband bzw. zum Unterverband der ersten ausgewaehlten Einheit
	void SelectParentLevel();
	void SelectChildLevel();
	// Doppelklick (P4-M2): alle sichtbaren Einheiten gleichen Typs und gleicher Fraktion wie Unit
	void SelectComparable(FMilUnitId Unit, EMilSelectionMode Mode);

	// Kontrollgruppen: aktuelle Auswahl speichern/ergaenzen bzw. Gruppe auswaehlen
	void AssignControlGroup(int32 Index);
	void AddSelectionToControlGroup(int32 Index);
	// Liefert false, wenn die Gruppe leer ist
	bool RecallControlGroup(int32 Index, EMilSelectionMode Mode);
	const FMilControlGroups& GetControlGroups() const { return ControlGroups; }

	// Mittelpunkt der Auswahl (Simulationspositionen)
	bool GetSelectionCentroid(FVector& OutCentroid) const;

	const FMilSelectionSet& GetSelection() const { return Selection; }
	const FGameplayTag& GetPlayerFaction() const { return PlayerFaction; }

	FMilSelectionChanged OnSelectionChanged;

	// Hoehe ueber dem Einheitenursprung, die fuer die Projektion verwendet wird (Koerpermitte)
	UPROPERTY(EditAnywhere, Category = "Selection", meta = (Units = "Centimeters"))
	float ProjectionHeightOffset = 90.f;

	// Toleranz fuer Klicks neben eine Einheit
	UPROPERTY(EditAnywhere, Category = "Selection")
	float ClickTolerancePixels = 14.f;

	// Einheit unter einer Bildschirmposition: Strahl gegen die Koerperzylinder aus den Simulationsdaten (unabhaengig
	// von der Darstellungsstufe Actor/Instanz), verdeckt durch statische Geometrie. Ungueltig, wenn keine getroffen.
	FMilUnitId TraceUnitAt(const FVector2D& ScreenPosition) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void GatherScreenCandidates(TArray<FMilScreenCandidate>& OutCandidates, bool bOwnFactionOnly) const;
	void HandleUnitRemoved(FMilUnitId Unit);
	void NotifyIfChanged(bool bChanged);
	APlayerController* GetPlayerController() const;

	UPROPERTY(VisibleInstanceOnly, Category = "Selection")
	FMilSelectionSet Selection;

	UPROPERTY(VisibleInstanceOnly, Category = "Selection")
	FMilControlGroups ControlGroups;

	UPROPERTY(VisibleInstanceOnly, Category = "Selection")
	FGameplayTag PlayerFaction;

	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
};
