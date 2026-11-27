#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilBattleContract.h"
#include "MilIds.h"
#include "MilBattleSubsystem.generated.h"

struct FMilDeploymentZone;

// Kapitel GS (GS-M3 bis GS-M5, docs/CONCEPT_BATTLE_INTERFACE.md §14): Gefecht aus einer Gefechtsanfrage - Ist-Staerke
// beim Aufbau, Aufstellung nach der Georeferenz, Ergebnis am Ende. Verfolgt je oberstem Verband der Anfrage, welche
// Soldaten zu welcher Personalkategorie und welche Fahrzeuge zu welchem System gehoeren; daraus entstehen Verluste,
// Verbrauch, Verschiebung und die Veraenderung von Moral, Erfahrung und Ausbildung. Ohne Anfrage (Menuegefecht)
// tut es nichts.

USTRUCT()
struct FMilBattleTrackedUnit
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FMilUnitId Unit;
	UPROPERTY(SaveGame) int32 Category = -2;	// Index in Personnel der Anfrage; -2 = ohne Angabe
};

USTRUCT()
struct FMilBattleTrackedVehicle
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FMilVehicleId Vehicle;
	UPROPERTY(SaveGame) int32 System = -2;		// Index in Systems der Anfrage; -2 = ohne Angabe
	UPROPERTY(SaveGame) bool bStartDamaged = false;
	UPROPERTY(SaveGame) float StartFuel = 0.f;
};

USTRUCT()
struct FMilBattleTrackedFormation
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FName FormationId;
	UPROPERTY(SaveGame) int32 RequestIndex = INDEX_NONE;	// Index in Formations der Anfrage
	UPROPERTY(SaveGame) int32 ScenarioSide = 0;
	UPROPERTY(SaveGame) FMilOrgId Org;
	UPROPERTY(SaveGame) TArray<FMilBattleTrackedUnit> Units;
	UPROPERTY(SaveGame) TArray<FMilBattleTrackedVehicle> Vehicles;
	UPROPERTY(SaveGame) FVector2D StartCenter = FVector2D::ZeroVector;
	UPROPERTY(SaveGame) float StartMorale = 1.f;
	UPROPERTY(SaveGame) float StartExperience = 0.f;
	UPROPERTY(SaveGame) float StartCraft = 0.f;
	UPROPERTY(SaveGame) float StartPhysical = 0.f;
};

USTRUCT()
struct FMilBattleTracking
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) TArray<FMilBattleTrackedFormation> Formations;
	// Szenarioseite -> Seite der Anfrage
	UPROPERTY(SaveGame) int32 RequestSideOfScenario0 = 0;
	UPROPERTY(SaveGame) int32 RequestSideOfScenario1 = 1;
	UPROPERTY(SaveGame) bool bFinished = false;
};

UCLASS()
class MILSIMGAME_API UMilBattleSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMilBattleSubsystem, STATGROUP_Tickables); }
	virtual void Tick(float DeltaTime) override;

	// Anfrage fuer dieses Gefecht (vor dem Aufbau; die Spielinstanz setzt sie, Tests direkt)
	void SetRequest(const FMilBattleRequest& InRequest, const int32 InRequestSides[2]);
	bool HasRequest() const { return bHasRequest; }
	const FMilBattleRequest& GetRequest() const { return Request; }
	const FMilBattleTracking& GetTracking() const { return Tracking; }

	// GS-M5: Aufstellungspunkt eines Verbands aus der Georeferenz, in den eigenen Raum gezogen. false = ohne Bezug
	bool GetDeploymentPoint(FName FormationId, const FMilDeploymentZone& Zone, float Margin, FVector& InOutAt) const;
	// GS-M3: Ist-Staerke auf den eben erzeugten Verband anwenden (vor Formation und Aufsitzen): Fahrzeuge und Soldaten
	// ueber der Ist-Staerke entfernen, beschaedigte vorbelegen, Kraftstoff, Moral, Erfahrung, Ausbildung, Bereitschaft
	void PrepareFormation(FName FormationId, FMilOrgId Org, int32 ScenarioSide);
	// nach dem ganzen Aufbau: Ausgangswerte merken (Lage, Kraftstoff, Mittelwerte)
	void CaptureStart();

	// GS-M4: Ergebnis bilden (rein lesend)
	FMilBattleResult BuildResult(bool bAborted) const;
	// einmal: Ergebnis bilden, versiegeln, in der Spielinstanz ablegen und als Datei schreiben
	// (Saved/Battles/<RequestId>.result.json). false, wenn schon geschehen oder ohne Anfrage
	bool FinishBattle(bool bAborted, FMilBattleResult* OutResult = nullptr);
	bool IsFinished() const { return Tracking.bFinished; }
	static FString ResultFilePath(FName RequestId);

	// GS-M5 Speichern/Laden mitten im Gefecht
	void CaptureState(FString& OutRequestJson, FString& OutTrackingJson) const;
	void RestoreState(const FString& RequestJson, const FString& TrackingJson);

private:
	FMilBattleRequest Request;
	bool bHasRequest = false;
	FMilBattleTracking Tracking;
	int32 RequestSideOf(int32 ScenarioSide) const { return ScenarioSide == 0 ? Tracking.RequestSideOfScenario0 : Tracking.RequestSideOfScenario1; }
	const FMilBattleFormation* FindRequestFormation(FName FormationId, int32* OutIndex = nullptr) const;
	FVector2D CenterOf(const FMilBattleTrackedFormation& Formation) const;
	void Averages(const FMilBattleTrackedFormation& Formation, float& OutMorale, float& OutExperience, float& OutCraft, float& OutPhysical) const;
};
