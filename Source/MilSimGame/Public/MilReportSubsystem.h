#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilReports.h"
#include "MilReportSubsystem.generated.h"

// Truppengattung fuer das taktische Zeichen (D-M6, abgeleitet aus Fahrzeugen, Rollen, Faehigkeiten)
UENUM(BlueprintType)
enum class EMilBranch : uint8
{
	Infantry,
	Mechanized,
	Armor,
	Artillery,
	Engineer,
	Logistics,
	Recon,		// Kapitel I: aus der Gattung des Templates
	AirDefense,
	Medical,
	Signals,
	Command,
};

// Meldung (D-M6): Text, Ort (Klick springt dorthin), Zeit. Art und Dringlichkeit ab UT-M12: Sie bestimmen
// Reihenfolge, Farbe und Standzeit in der Anzeige und die Wiederholsperre.
struct FMilReport
{
	FString Text;
	FVector Location = FVector::ZeroVector;
	double Time = 0.0;
	FGameplayTag Faction;
	EMilReportKind Kind = EMilReportKind::Info;
	EMilReportUrgency Urgency = EMilReportUrgency::Routine;
};

// Lagemeldung eines Verbandes (D-M6)
struct FMilSituation
{
	int32 Total = 0;
	int32 Active = 0;
	float Strength = 1.f;		// handlungsfaehig / gesamt
	float Ammo = 1.f;			// Mittel der Munitionsanteile
	float Morale = 1.f;
	float Suppression = 0.f;
	bool bContact = false;		// Gegner von Soldaten des Verbandes kuerzlich gesehen bzw. beschossen
};

// Taktisches Zeichen eines Verbandes fuer die Kartenansicht
struct FMilSymbol
{
	FMilOrgId Org;
	FVector Location = FVector::ZeroVector;
	EMilBranch Branch = EMilBranch::Infantry;
	FGameplayTag Echelon;
	FGameplayTag Faction;
	FString Name;
	float Strength = 1.f;
	// TA-M6: was die betrachtende Seite ueber einen gegnerischen Verband weiss (hoechste Stufe der gesehenen Soldaten)
	int32 KnownLevel = 2;
};

// Meldungen und Lagebild (Kapitel D, D-M6): Ereignismeldungen der eigenen Fraktion (Phasenlinie, Verluste, Feuer, Kontakt, Auftraege,
// Gefechtsstand, Reserve), Lagemeldung je Verband, taktische Zeichen je Ebene (eigene und erkannte Gegner). Pruefung 1 Hz.
UCLASS()
class MILSIMGAME_API UMilReportSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	void SimulateStep(float StepSeconds);
	void AddReport(const FGameplayTag& Faction, const FString& Text, const FVector& Location,
		EMilReportKind Kind = EMilReportKind::Info);
	// Meldung eines Verbandes (Name vorangestellt, Ort = Schwerpunkt); nur fuer die Spielerfaktion.
	// Die Wiederholsperre der Art gilt je Verband (UT-M12): false, wenn die Meldung unterdrueckt wurde.
	bool ReportOrg(FMilOrgId Org, const FString& Text, EMilReportKind Kind = EMilReportKind::Info);
	// Meldungen der Fraktion juenger als ihre Standzeit, dringendste zuerst, darin die neuesten zuerst.
	// MaxAgeSeconds ist die obere Grenze; die Standzeit je Dringlichkeit kann kuerzer sein.
	void GetRecent(const FGameplayTag& Faction, float MaxAgeSeconds, TArray<FMilReport>& Out) const;
	// Letzte Meldung dieser Art fuer den Verband (Simulationszeit; < 0 = noch keine). Fuer Tests und
	// fuer Systeme, die selbst entscheiden, ob sie melden.
	double LastReportTime(FMilOrgId Org, EMilReportKind Kind) const;
	TConstArrayView<FMilReport> GetAll() const { return Reports; }

	FMilSituation GetSituation(FMilOrgId Org) const;
	EMilBranch GetBranch(FMilOrgId Org) const;
	// Zeichen aller Verbaende der Ebene: eigene Fraktion vollstaendig, fremde nur mit erkannten Soldaten (Ort = Mitte der erkannten)
	void CollectSymbols(const FGameplayTag& ViewerFaction, const FGameplayTag& Echelon, TArray<FMilSymbol>& Out) const;
	static FString EchelonMark(const FGameplayTag& Echelon);

private:
	TArray<FMilReport> Reports;
	float Accumulator = 0.f;
	double SimTime = 0.0;
	// je Verband: letzte Seite je Phasenlinie, gemeldete Verluststufe, letzte Feuermeldung, Kontakt
	struct FOrgTrack { TMap<int32, float> LineSide; int32 LossLevel = 0; bool bContact = false; TMap<EMilReportKind, double> LastOfKind; };
	TMap<FMilOrgId, FOrgTrack> Tracks;
	void Evaluate();
};
