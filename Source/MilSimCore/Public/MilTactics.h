#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilTactics.generated.h"

// Befehlsketten (P4-M5): ein Auftrag an einen Verband wird nach einer Doktrin in Teilauftraege fuer seine
// Unterverbaende zerlegt. Doktrinen sind Daten (UMilDoctrineDefinition); die Zerlegung ist eine reine Funktion.

UENUM(BlueprintType)
enum class EMilTaskRole : uint8
{
	SupportByFire,	// bleibt (an eigener Position), unterstuetzt mit Feuer; die vom Ziel entferntesten Unterverbaende
	Maneuver,		// geht auf das Ziel vor, seitlich gestaffelt quer zur Annaeherungsrichtung
	Sector,			// bezieht einen Abschnitt nebeneinander quer zur Front (Verteidigung)
	Reserve,		// D-M2: folgt hinter der Front (ReserveDistance vor dem Ziel), nicht erforderlich; fuer Neuplanung (D-M3)
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilDoctrineTask
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine")
	EMilTaskRole Role = EMilTaskRole::Maneuver;

	// Anzahl Unterverbaende fuer diese Aufgabe; -1 = alle uebrigen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine")
	int32 Count = -1;

	// Auftragstyp der Teilauftraege (MilSim.Command.*)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine", meta = (Categories = "MilSim.Command"))
	FGameplayTag OrderType;

	// Teilauftraege dieser Aufgabe muessen fertig sein, bevor der Verbandsauftrag endet
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine")
	bool bRequired = true;

	// Verbandsrollen (E-M9): bevorzugt fuer diese Aufgabe (z. B. MG-Trupp fuer die Feuerunterstuetzung) bzw. nie
	// (z. B. Moerser geht nicht mit vor)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine", meta = (Categories = "MilSim.OrgRole"))
	FGameplayTagContainer PreferredRoles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine", meta = (Categories = "MilSim.OrgRole"))
	FGameplayTagContainer ExcludedRoles;
};

// Doktrin: wie ein Auftragstyp auf einer Ebene zerlegt wird
UCLASS(BlueprintType)
class MILSIMCORE_API UMilDoctrineDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	// Auftragstyp, fuer den die Doktrin gilt (MilSim.Command.*)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine", meta = (Categories = "MilSim.Command"))
	FGameplayTag OrderType;

	// Ebenen, auf denen sie gilt (MilSim.Echelon.*)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine", meta = (Categories = "MilSim.Echelon"))
	FGameplayTagContainer Echelons;

	// Aufgaben in Zuteilungsreihenfolge
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine")
	TArray<FMilDoctrineTask> Tasks;

	// Seitlicher Abstand der Ziele vorgehender/verteidigender Unterverbaende
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine", meta = (Units = "Centimeters"))
	float LateralSpacing = 3000.f;

	// Reserve (D-M2): Abstand hinter dem Ziel bzw. der Front
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Doctrine", meta = (Units = "Centimeters"))
	float ReserveDistance = 15000.f;
};

// Streifen eines Auftrags (D-M2): Achse (Anfang -> Ende) und Breite; ungueltig = kein Streifen
struct FMilTacticalLane
{
	bool bValid = false;
	FVector2D Start = FVector2D::ZeroVector;
	FVector2D End = FVector2D::ZeroVector;
	float Width = 0.f;
};

// Unterverband als Eingabe der Zerlegung
struct FMilTacticalChild
{
	FMilOrgId Org;
	FVector Center = FVector::ZeroVector;
	FGameplayTag Role;	// Verbandsrolle (E-M9)
};

// Teilauftrag als Ergebnis der Zerlegung
struct FMilTacticalTask
{
	FMilOrgId Org;
	EMilTaskRole Role = EMilTaskRole::Maneuver;
	FGameplayTag OrderType;
	FVector TargetLocation = FVector::ZeroVector;
	bool bRequired = true;
	FMilTacticalLane Lane;	// D-M2: Teilstreifen fuer die naechste Ebene
};

namespace MilSim::Tactics
{
	// Zerlegt einen Auftrag (Ziel Target, Schwerpunkt des Verbandes ParentCenter) auf Children nach Tasks.
	// Unterstuetzung: die vom Ziel entferntesten Unterverbaende, Ziel = eigene Position. Vorgehen/Abschnitte: Ziele
	// quer zur Richtung ParentCenter -> Target, Abstand LateralSpacing, links nach rechts in Reihenfolge der
	// seitlichen Lage der Unterverbaende (keine Kreuzungen). Deterministisch.
	MILSIMCORE_API void Decompose(TConstArrayView<FMilTacticalChild> Children, const FVector& ParentCenter, const FVector& Target,
		TConstArrayView<FMilDoctrineTask> Tasks, float LateralSpacing, TArray<FMilTacticalTask>& OutTasks);
	// D-M2: mit Streifen (Vorgehen/Abschnitte je Teilstreifen, Ziel auf Hoehe des Auftragsziels) und Reserve (ReserveDistance hinter dem Ziel)
	MILSIMCORE_API void Decompose(TConstArrayView<FMilTacticalChild> Children, const FVector& ParentCenter, const FVector& Target,
		TConstArrayView<FMilDoctrineTask> Tasks, float LateralSpacing, float ReserveDistance, const FMilTacticalLane& Lane, TArray<FMilTacticalTask>& OutTasks);
}
