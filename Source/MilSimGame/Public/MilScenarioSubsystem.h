#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/GameInstance.h"
#include "MilIds.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.generated.h"

class UMilOrgTemplate;
struct FMilSavedScenario;

// Szenarioaufbau (Kapitel F1, F1-M1): baut eine Gefechtsaufstellung in der geladenen Karte auf - Kraefte je Seite zusammenhaengend im
// Aufstellungsraum (spaeter Standardformationen und Platzierungsphase, F1-M6), aufsitzen, KI-Auftraege, Szenario-Optionen; danach
// Siegbedingung (F1-M5). Reine Daten -> Simulation, ohne Oberflaeche testbar.
UCLASS()
class MILSIMGAME_API UMilScenarioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMilScenarioSubsystem, STATGROUP_Tickables); }
	virtual void Tick(float DeltaTime) override;

	bool BuildScenario(const FMilScenarioSetup& Setup, FString* OutError = nullptr);
	bool BuildScenario(const FMilScenarioSetup& Setup, const UMilMapInfo& Map, FString* OutError = nullptr);

	bool IsBuilt() const { return bBuilt; }
	// Platzierungsphase (F1-M6): Simulation haelt an (Spieltempo 0), der Spieler versetzt seine Verbaende im eigenen Raum
	void BeginPlacementPhase();
	void EndPlacementPhase();
	bool IsPlacementPhase() const { return bPlacementPhase; }
	// Verband des Spielers im eigenen Raum versetzen (Ort und Blickrichtung); false = nicht sein Verband bzw. ausserhalb des Raums
	bool MoveForce(FMilOrgId Org, const FVector& Location, float Yaw, FString* OutReason = nullptr);
	// Kapitel KE (KE-M6): Befestigen in der Aufstellungsphase. Kosten in Bau-Punkten (eine Soldatenminute Bauarbeit je
	// Punkt, mindestens 1); eine Linie kostet die Summe ihrer Abschnitte. Gesetzt wird nur im eigenen Aufstellungsraum
	// und nur, solange das Budget reicht; fertig ohne Bauzeit. bOutsidePhase: auch ohne Aufstellungsphase (KI, Start
	// ohne Phase). Liefert false mit Grund; OutCost = Kosten (auch bei zu knappem Budget).
	static float FortCost(const class UMilStructureDefinition& Definition);
	float FortCost(const class UMilStructureDefinition& Definition, TConstArrayView<FVector> Points) const;
	bool PlaceFortification(int32 Side, const class UMilStructureDefinition& Definition, TConstArrayView<FVector> Points, float Yaw,
		FString* OutReason = nullptr, float* OutCost = nullptr, bool bOutsidePhase = false);
	float GetFortBudget(int32 Side) const { return FortBudget[FMath::Clamp(Side, 0, 1)]; }
	// KI-Seite (bzw. Seite ohne Aufstellungsphase): Budget nach dem Muster der vorbereiteten Stellungen ausgeben (die
	// groesste bezahlbare Stufe); liefert die gesetzten Anlagen
	int32 AutoFortify(int32 Side);
	// Besetzen beim Start: Soldaten zu Fuss, die auf bzw. an einer eigenen (oder neutralen) Stellung stehen, besetzen sie;
	// ein verteidigender KI-Verband geht in die naechste freie Stellung seiner Seite. Liefert die erteilten Befehle.
	int32 OccupyFortifications();
	// Oberster Verband der Aufstellung, zu dem die Einheit gehoert (INDEX_NONE-Ersatz: ungueltige Id)
	FMilOrgId FindForceOf(FMilUnitId Unit, int32* OutSide = nullptr) const;
	// Verband der Aufstellung zu einem Fahrzeug (Auswahl kann nur aus Fahrzeugen bestehen)
	FMilOrgId FindForceOfVehicle(FMilVehicleId Vehicle, int32* OutSide = nullptr) const;
	const TArray<FMilDeploymentZone>& GetZones() const { return Zones; }
	const FMilDeploymentZone* FindZone(int32 Side) const { return Zones.FindByPredicate([Side](const FMilDeploymentZone& Z) { return Z.Side == Side; }); }
	const FMilScenarioSetup& GetSetup() const { return Setup; }
	const TArray<FMilOrgId>& GetSideOrgs(int32 Side) const { return SideOrgs[FMath::Clamp(Side, 0, 1)]; }
	int32 GetInitialStrength(int32 Side) const { return InitialStrength[FMath::Clamp(Side, 0, 1)]; }
	// kampffaehige Soldaten einer Seite (aus der Aufstellung)
	int32 GetCurrentStrength(int32 Side) const;

	// Siegbedingung (F1-M5): Ergebnis, sobald entschieden (Winner = INDEX_NONE: unentschieden bzw. noch offen)
	bool IsDecided() const { return bDecided; }
	int32 GetWinner() const { return Winner; }
	float GetElapsedSeconds() const { return Elapsed; }
	FString GetResultText() const;
	// Pruefung sofort (Tests), sonst je Sekunde im Tick
	void EvaluateVictory();

	// Seegang des Szenarios (B-M1) und sein Geschwindigkeitsfaktor fuer ein Wasserfahrzeug: kleine Boote trifft
	// der Seegang staerker als grosse Schiffe (Gewicht als Massstab).
	EMilSeaState GetSeaState() const { return Setup.Options.SeaState; }
	float SeaStateSpeedFactor(float WeightTons) const;
	// nur fuer Tests: Aufstellung setzen, ohne sie aufzubauen
	void SetSetupForTest(const FMilScenarioSetup& InSetup) { Setup = InSetup; }

	// Speichern und Laden (SL-M2): Stand des Szenarios sichern bzw. zurueckholen. Die Aufstellung selbst
	// (FMilScenarioSetup) wandert daneben als JSON in den Spielstand; hier geht es um das, was beim Aufbau und im
	// Verlauf entsteht - Zeit, Siegstand, Anfangsstaerken, Verbaende je Seite, Raeume.
	void CaptureState(FMilSavedScenario& Out) const;
	void RestoreState(const FMilSavedScenario& In);

	// Kapitel AU (AU-M6): Aufklaerung vor dem Angriff. Hat eine angreifende KI-Seite eigene Aufklaerungsverbaende
	// (Gattung Recon), klaeren diese zuerst auf; die uebrigen Verbaende halten, bis die erste Feindmeldung der Seite
	// eingeht oder ReconWaitSeconds vergangen sind, und greifen dann an. Ohne Aufklaerer greift die Seite sofort an.
	// Pruefung je Sekunde im Tick bzw. sofort (Tests).
	void UpdateReconPhase();
	bool IsHoldingForRecon(int32 Side) const { return ReconHolds.ContainsByPredicate([Side](const FReconHold& H) { return H.Side == Side; }); }
	int32 GetReconReleases() const { return ReconReleases; }
	float ReconWaitSeconds = 180.f;

private:
	FMilScenarioSetup Setup;
	bool bBuilt = false;
	TArray<FMilOrgId> SideOrgs[2];
	int32 InitialStrength[2] = { 0, 0 };
	UPROPERTY(Transient) TArray<TObjectPtr<UMilOrgTemplate>> CustomTemplates;
	TArray<FMilDeploymentZone> Zones;
	bool bPlacementPhase = false;
	float Elapsed = 0.f;
	float VictoryTimer = 0.f;
	bool bDecided = false;
	int32 Winner = INDEX_NONE;
	void ApplyOptions(const FMilScenarioOptions& Options);
	// KE-M5: vorbereitete Stellungen je Seite (Setup.Sides[].PreparedPositions) fertig setzen
	void BuildPreparedPositions();
	float FortBudget[2] = { 0.f, 0.f };
	void IssueAIOrders(const UMilMapInfo& Map);
	struct FReconHold
	{
		int32 Side = 0;
		FGameplayTag Faction;
		TArray<FMilOrgId> Waiting;
		FVector Target = FVector::ZeroVector;
		uint64 StartStep = 0;
		int32 ReportsAtStart = 0;
	};
	TArray<FReconHold> ReconHolds;
	int32 ReconReleases = 0;
	float ReconTimer = 0.f;
};

// Spielinstanz (F1-M1/M2): haelt die Aufstellung vom Menue bis zum Aufbau in der Karte; Start, Neustart, Rueckkehr ins Menue
UCLASS()
class MILSIMGAME_API UMilGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	// Aufstellung merken (auch als "Letzte" fuer den Schnellstart) und die Karte oeffnen
	bool StartScenario(const FMilScenarioSetup& InSetup, FString* OutError = nullptr);
	bool RestartScenario();

	// Kapitel GS (GS-M2): Gefecht aus einer Gefechtsanfrage (Weltkarte, Werkzeuge, Tests) - prueft sie, leitet die
	// Aufstellung ab (MilSim::BattleGateway::MakeSetup) und oeffnet die Karte. Die Anfrage bleibt bis zum Ende des
	// Gefechts gemerkt; das Ergebnis gehoert zu ihr. Ein Menuegefecht hat keine Anfrage.
	bool StartBattle(const struct FMilBattleRequest& Request, FString* OutError = nullptr);
	bool HasBattleRequest() const { return bHasBattleRequest; }
	const struct FMilBattleRequest& GetBattleRequest() const;
	// Szenarioseite -> Seite der Anfrage (der Mensch fuehrt Szenarioseite 0)
	int32 GetRequestSideOf(int32 ScenarioSide) const { return ScenarioSide == 0 || ScenarioSide == 1 ? RequestSides[ScenarioSide] : ScenarioSide; }
	// GS-M4: Ergebnis des zuletzt beendeten Gefechts aus einer Anfrage (bleibt ueber den Levelwechsel; nullptr = keins)
	void SetBattleResult(const struct FMilBattleResult& Result);
	const struct FMilBattleResult* GetBattleResult() const;
	// GS-M5: Anfrage aus einem Spielstand zurueckholen
	void RestoreBattleRequest(const struct FMilBattleRequest& Request, const int32 Sides[2]);
	// Anfrage und Ergebnis vergessen (Menuegefecht danach; Tests)
	void ClearBattle() { bHasBattleRequest = false; BattleRequest.Reset(); BattleResult.Reset(); }

	// Karteneditor (W-M9): Welt, die im Menue erzeugt und bearbeitet wurde. Beim Aufbau wird sie gebaut, statt neu
	// zu erzeugen (die Bearbeitung ginge sonst verloren). Nicht gespeichert - der Schnellstart erzeugt aus dem
	// Startwert neu.
	void SetEditedWorld(UMilWorldDescription* InWorld) { EditedWorld = InWorld; }
	UMilWorldDescription* GetEditedWorld() const { return EditedWorld; }
	void ReturnToMenu();

	// Spielstand laden (SL-M4): oeffnet die Karte des Stands und merkt ihn vor; der Spielmodus wendet ihn an,
	// sobald die Karte steht. Aus dem Hauptmenue wie aus einem laufenden Gefecht.
	bool LoadGame(const FString& SlotName, FString* OutError = nullptr);
	bool HasPendingLoad() const { return !PendingLoadSlot.IsEmpty(); }
	const FString& GetPendingLoadSlot() const { return PendingLoadSlot; }
	void ClearPendingLoad() { PendingLoadSlot.Reset(); }

	bool HasPendingSetup() const { return bHasSetup; }
	const FMilScenarioSetup& GetPendingSetup() const { return PendingSetup; }
	void ClearPendingSetup() { bHasSetup = false; }
	// Aufstellung fuer diese Karte vorgemerkt (und die Karte laesst ihre Spawner aus)?
	bool ShouldBuildIn(const UWorld* World, bool* bOutSuppressSpawners = nullptr) const;

	static constexpr const TCHAR* MenuMap = TEXT("/Game/MilSim/Maps/L_MainMenu");
private:
	TSharedPtr<struct FMilBattleRequest> BattleRequest;
	TSharedPtr<struct FMilBattleResult> BattleResult;
	bool bHasBattleRequest = false;
	int32 RequestSides[2] = { 0, 1 };
public:
	static constexpr const TCHAR* LastSetupName = TEXT("Letzte");

private:
	FMilScenarioSetup PendingSetup;
	bool bHasSetup = false;
	FString PendingLoadSlot;

	UPROPERTY(Transient)
	TObjectPtr<UMilWorldDescription> EditedWorld;
};
