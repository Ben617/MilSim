#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilCommandTypes.h"
#include "MilIds.h"
#include "MilCrewSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilVehicleSubsystem;
class UMilOrganizationSubsystem;
class UMilFormationSubsystem;

// Besatzung (Phase 5, P5-M3): Ein-/Aussteigen, Sitzwechsel, Nachruecken, Mitfuehren der Insassen.
// Einsteigen: Soldat laeuft zum Einstiegspunkt seines Sitzes, steigt nach MountSeconds ein (Sitz bis dahin reserviert).
// Nur Soldaten der eigenen Gruppe (fuehrende Organisation des Fahrzeugs und ihre Unterverbaende). Eingestiegene Soldaten
// bleiben im Einheitenspeicher, folgen dem Fahrzeug und sind ueber die Maske von Bewegung, Formation, Abstandshaltung,
// Deckung, Zielsuche und Darstellung ausgenommen (exponierte Sitze bleiben sichtbar und treffbar).
UCLASS()
class MILSIMGAME_API UMilCrewSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Befehle (aus UMilCommandSubsystem). Liefert die Zahl der beauftragten Soldaten.
	// TargetVehicle ungueltig = Aufsitzen auf die Fahrzeuge der jeweils eigenen Gruppe.
	int32 ExecuteMount(TConstArrayView<FMilUnitId> Units, FMilVehicleId TargetVehicle);
	int32 ExecuteDismount(TConstArrayView<FMilUnitId> Units);

	// Anlanden (B-M2): Alle Mitfahrer eines Bootes steigen an Land aus; der Bootsfuehrer bleibt an Bord.
	// Shore ist der Ort an Land, an dem sie stehen sollen. Liefert die Zahl der Abgesetzten.
	int32 DisembarkAtShore(FMilVehicleId Vehicle, const FVector& Shore);
	// Rolle angegeben: erster freier Sitz dieser Rolle, sonst naechster freier Sitz
	bool ExecuteSwitchSeat(FMilUnitId Unit, const FGameplayTag& Role);
	// Laufende Ein-/Ausstiege abbrechen (neuer Befehl)
	void CancelTasks(TConstArrayView<FMilUnitId> Units);
	// Fahrzeug zerstoert (P5-M5): alle Insassen sofort heraus, jeder erhaelt Damage
	void EjectAll(FMilVehicleId Vehicle, float Damage);
	// Szenarioaufbau (P5-M9): Soldaten einer Organisation sofort auf deren Fahrzeuge setzen (ohne Laufen/Einstiegsdauer)
	int32 MountImmediately(FMilOrgId Org);

	// Pruefung ohne Ausfuehrung (HUD-Vorschau): Zahl der Soldaten, die einsteigen koennten
	// Sitzregel (E-M7): Faehigkeit fuer den Sitz (z. B. Hubschrauber-Pilot)
	bool CanTakeSeat(FMilUnitId Unit, const struct FMilVehicleSeatDef& SeatDef) const;
	EMilCommandRejectReason ValidateMount(TConstArrayView<FMilUnitId> Units, FMilVehicleId TargetVehicle, int32& OutCount) const;

	void SimulateStep(float StepSeconds);

	bool IsMounted(FMilUnitId Unit) const { return Mounted.Contains(Unit); }
	bool IsBoarding(FMilUnitId Unit) const { return Tasks.Contains(Unit); }
	FMilVehicleId GetVehicleOf(FMilUnitId Unit, int32* OutSeat = nullptr) const;
	// Je Einheitenindex: 0 = nicht eingestiegen, 1 = eingestiegen (verdeckt), 2 = eingestiegen auf exponiertem Sitz
	TConstArrayView<uint8> GetMountedMask() const { return MountedMask; }
	// Verdeckt: im Fahrzeug (nicht exponiert) bzw. auf einem Innenplatz eines Gebaeudes (H-M2, vom Pioniersystem gesetzt)
	bool IsHiddenInVehicle(int32 UnitIndex) const
	{
		return (MountedMask.IsValidIndex(UnitIndex) && MountedMask[UnitIndex] == 1) || (BuildingHidden.IsValidIndex(UnitIndex) && BuildingHidden[UnitIndex] != 0);
	}
	void SetBuildingHidden(TArray<uint8>&& Mask) { BuildingHidden = MoveTemp(Mask); }
	TArray<uint8> BuildingHidden;
	bool IsInVehicle(int32 UnitIndex) const { return MountedMask.IsValidIndex(UnitIndex) && MountedMask[UnitIndex] != 0; }
	// Fahrzeug fahrbereit (handlungsfaehiger Fahrer)?
	bool CanDrive(FMilVehicleId Vehicle) const;

	// Abstand zum Einstiegspunkt, ab dem der Einstieg beginnt
	static constexpr float BoardDistance = 250.f;

	// Absitzen unter Feuerschutz (A-M3): Fahrzeuge mit Faehigkeit Dismount behalten Fahrer und Richtschuetzen, die Absitzenden
	// steigen hinten aus; danach folgt das Fahrzeug der abgesessenen Gruppe als Unterstuetzung (SupportDistance dahinter) und
	// faehrt ihr beim Aufsitzen entgegen
	bool IsSupporting(FMilVehicleId Vehicle) const { return Supports.Contains(Vehicle); }
	void StopSupporting(FMilVehicleId Vehicle) { Supports.Remove(Vehicle); }
	static constexpr float SupportDistance = 6000.f;

private:
	struct FTask
	{
		FMilVehicleId Vehicle;
		int32 Seat = INDEX_NONE;
		float Timer = 0.f;
		float RepathTimer = 0.f;
		bool bDismount = false;
		bool bAtVehicle = false;
	};

	FVector GetSeatPoint(FMilVehicleId Vehicle, int32 Seat) const;
	// Ein-/Ausstiegspunkt an Land (P5-M6/M7): Sitzpunkt aufs Infanterie-Navmesh projiziert (Boot: Ufer); false, wenn
	// kein Land erreichbar ist
	bool GetLandPoint(FMilVehicleId Vehicle, int32 Seat, FVector& OutPoint) const;
	// Ein-/Aussteigen moeglich: Boot steht, Hubschrauber gelandet (Landfahrzeuge immer)
	bool CanBoardNow(FMilVehicleId Vehicle) const;
	void SendTo(FMilUnitId Unit, const FVector& Location);
	void Seat(FMilUnitId Unit, FMilVehicleId Vehicle, int32 SeatIndex);
public:
	// Sofort aus dem Fahrzeug nehmen (kein Aussteigen ueber Zeit); bPlaceAtExit = am Ausstiegspunkt absetzen.
	// Fuer den Fallschirmabsprung (C-M7): die Springer setzt der Lufttransport selbst ab.
	void Unseat(FMilUnitId Unit, bool bPlaceAtExit);
private:
	bool IsSeatReserved(FMilVehicleId Vehicle, int32 Seat) const;
	void RebuildMask();
	void HandleVehicleRemoved(FMilVehicleId Vehicle);

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilFormationSubsystem> FormationSubsystem;

	TMap<FMilUnitId, FTask> Tasks;
	// A-M3: unterstuetzende Fahrzeuge (Gruppe, Bewegungsrichtung, letzter Schwerpunkt)
	struct FSupport { FMilOrgId Org; FVector Forward = FVector::ForwardVector; FVector LastCenter = FVector::ZeroVector; FVector LastOrder = FVector::ZeroVector; bool bHasCenter = false; bool bHasDirection = false; bool bOrdered = false; };
	TMap<FMilVehicleId, FSupport> Supports;
	float SupportTimer = 0.f;
	void UpdateSupports(float StepSeconds);
	TMap<FMilUnitId, TPair<FMilVehicleId, int32>> Mounted;
	TArray<uint8> MountedMask;
	bool bMaskDirty = true;
};
