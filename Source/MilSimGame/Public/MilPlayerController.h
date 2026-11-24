#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "MilControlGroups.h"
#include "MilSelection.h"
#include "MilCommandTypes.h"
#include "MilContextCommand.h"
#include "MilPlayerController.generated.h"

class AMilRtsCameraPawn;

class UMilSelectionComponent;
class SMilOrgTreePanel;
class SWidget;
class UMilInputSet;
struct FInputActionValue;

// Lokale Eingabe -> Kamera. Spaeter (M4+) auch Auswahl und Befehlsanforderungen;
// der Weltzustand wird hier nie direkt veraendert.
UCLASS()
class MILSIMGAME_API AMilPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMilPlayerController();

	// --- Debug-Cheats (Konsole), umgehen bewusst das Befehlssystem; nur zum Testen ---
	// Schaden auf alle ausgewaehlten Einheiten
	UFUNCTION(Exec)
	void MilDamageSelection(float Amount);

	// Einen Schuss (ohne Ziel) fuer alle ausgewaehlten Einheiten ausloesen
	UFUNCTION(Exec)
	void MilFireSelection();

	UMilSelectionComponent* GetSelectionComponent() const { return SelectionComponent; }

	// Laufender Auswahlrahmen (Bildschirmpixel); false, wenn keiner aktiv ist
	bool GetActiveSelectionBox(FVector2D& OutStart, FVector2D& OutEnd) const;

	// Rueckmeldung zum letzten Befehl fuer das HUD (leer, wenn abgelaufen)
	FString GetCommandFeedback() const;

	// Vorschau des Rechtsklick-Befehls am Mauszeiger (P4-M4): leer ohne Auswahl
	FString GetContextPreview() const { return ContextPreview; }

	// Formationsanzeige (F-M5): moegliche Formationen der Auswahl je Bereich (Soldaten/Fahrzeuge), Reihenfolge = Tasten
	struct FFormationChoice
	{
		FGameplayTag Tag;
		FString Name;
		FString Hint;			// z. B. "nur im Stand"
		bool bActive = false;	// gewaehlte Formation (aller gewaehlten Verbaende)
		bool bSubstituted = false;	// gewaehlt, aber in Bewegung gilt die Ersatzform
		FString SubstituteName;
	};
	struct FFormationChoices
	{
		FString Header;			// z. B. "Gruppe: Schuetzenreihe · Fz: Kolonne"
		TArray<FFormationChoice> Infantry;
		TArray<FFormationChoice> Vehicles;
		bool bMixedEchelons = false;
	};
	bool GetFormationChoices(FFormationChoices& OutChoices) const;
	// Formation fuer die Auswahl befehlen (Taste oder Panel-Klick)
	void RequestFormation(const FGameplayTag& Formation);

	// Taktiken (T-M2): erlaubte Taktiken der Auswahl (Tag, Name) und laufende Taktik; Befehl scharf schalten -> naechster
	// Rechtsklick liefert das Ziel (Command = MilSim.Command.Tactic mit Taktik-Tag, Suppress oder Neutralize)
	bool GetTacticChoices(TArray<TPair<FGameplayTag, FString>>& OutTactics, FString& OutRunning) const;
	// Zusatzwaffen der Auswahl (E-M6): Waffenkategorie -> Beschriftung mit Bestand, z. B. "Panzerfaust (2)"
	void GetSecondaryChoices(TArray<TPair<FGameplayTag, FString>>& OutChoices) const;
	void ArmCommand(const FGameplayTag& Command, const FGameplayTag& Tactic = FGameplayTag());
	void ClearArmedCommand() { ArmedCommand = FGameplayTag(); ArmedTactic = FGameplayTag(); bLineDrawing = false; LinePoints.Reset(); }
	// Scharf geschalteten Befehl samt Vorschau verwerfen (Esc, Ruecktaste, Knopf in der Leiste oben)
	void CancelArmedCommand();
	bool HasArmedCommand() const { return ArmedCommand.IsValid(); }
	FString GetArmedText() const;

	// Standard-Einsatzregel der eigenen Seite (Panel): umschalten und auf alle eigenen Einheiten anwenden
	void ToggleDefaultROE();
	// Pausemenue (F1-M2, F10) bzw. Ergebnisbildschirm (F1-M5, sobald die Siegbedingung entschieden ist)
	void TogglePauseMenu();
	// Aufstellungsphase (F1-M6): Leiste oben zeigen bzw. entfernen (je nach UMilScenarioSubsystem::IsPlacementPhase)
	void UpdatePlacementBar();
	// Aufstellungsphase beenden (Knopf in der Leiste bzw. Eingabetaste)
	void EndPlacementPhase();
	void HandlePlacementClick(const FVector& Location);
	// KE-M6: Befestigen in der Aufstellungsphase. Gewaehlte Art (nullptr = Verbaende versetzen); Einzelbauwerk mit
	// einem Rechtsklick (Front zum Feind), Linie mit zwei Rechtsklicks (Anfang, Ende)
	void ArmPlacementFort(const class UMilStructureDefinition* Definition);
	const class UMilStructureDefinition* GetPlacementFort() const { return PlacementFort.Get(); }
	bool HasPlacementFortStart() const { return !PlacementFortPoints.IsEmpty(); }
	void ShowPauseMenu(bool bResult);
	void HidePauseMenu();
	bool IsPauseMenuOpen() const { return PauseRoot.IsValid(); }

	// Befehlsleiste (K-M4): verfuegbare Befehle der Auswahl (gleiche Regel wie im Befehlssystem), Kopfzeile, Sofortbefehle
	void GetAvailableCommands(FGameplayTagContainer& OutCommands) const;
	FString GetSelectionSummary() const;

	// Einheitenpanel (Kapitel UP): Zustand der Auswahl - Staerke, Verluste, Moral, Unterdrueckung, Munition,
	// Versorgung, Auftrag. Einmal je Sekunde neu gerechnet und zwischengespeichert (Entscheidung des Benutzers
	// 2026-10-26); eine geaenderte Auswahl rechnet sofort neu, damit kein alter Stand stehen bleibt.
	const struct FMilSelectionStats& GetSelectionStats() const;
	// Ohne Zwischenspeicher (Tests)
	void ComputeSelectionStats(struct FMilSelectionStats& Out) const;
	// Taktisches Profil (UT-M1): auf die naechste Vorlage aus den Projekteinstellungen umschalten; gilt fuer die
	// vollstaendig gewaehlten Verbaende. Liefert den Namen des neuen Profils (leer = nichts geaendert).
	FString CycleTacticalProfile();

	// Vorschau der Formation (UT-M7): Wo die Soldaten der Auswahl stehen werden, wenn der Befehl auf den Ort
	// unter dem Mauszeiger ginge. Liefert false, wenn es nichts zu zeigen gibt (keine Auswahl, kein Bodenziel).
	// Die Plaetze stammen aus derselben Formationsrechnung wie die Ausfuehrung, nur um das Ziel gelegt.
	bool GetFormationPreview(TArray<FVector>& OutPositions, FVector& OutTarget) const;
	// Wie oben, dazu die Front am Ziel (Grad) und die geplanten Plaetze der mitfahrenden Fahrzeuge mit Laenge/Breite
	// (Korrektur 2026-11-13: Fahrzeuge und abgesessene Soldaten bekommen unterschiedliche Ausrichtungszeichen)
	bool GetFormationPreview(TArray<FVector>& OutPositions, FVector& OutTarget, float& OutYaw,
		TArray<FVector>& OutVehicles, TArray<FVector2D>& OutVehicleSizes) const;
	// Zielausrichtung des naechsten Bewegungsbefehls (Korrektur 2026-11-13): Rechte Maustaste gedrueckt halten und
	// ziehen legt die Front fest (vom Druckpunkt zum Mauszeiger), Strg + Mausrad dreht sie in 15-Grad-Schritten.
	bool IsDraggingFacing() const { return bCommandDrag; }
	float GetMoveYawOffset() const { return MoveYawOffset; }
	// Front fuer einen Bewegungsbefehl auf Ziel: aus dem Ziehen, sonst Richtung vom Schwerpunkt plus Versatz.
	// false = keine Vorgabe (der Befehl bestimmt sie wie bisher selbst)
	bool ComputeMoveFacing(const FVector& Target, const FVector& Cursor, float& OutYaw) const;

	// Formation einstellen (UT-M7): Breite, Tiefe, Abstand und Schwerpunkt der vollstaendig gewaehlten
	// Verbaende. Die Werte wirken sofort; die Vorschau zeigt das Ergebnis vor dem naechsten Befehl.
	void AdjustFormationWidth(float Factor);
	void AdjustFormationDepth(float Factor);
	void AdjustFormationSpacing(float Factor);
	void CycleFormationFocus();
	void ResetFormationAdjust();
	// Beschreibung fuer das Panel ("Breite 150 %, Schwerpunkt rechts"); leer, wenn alles im Standard steht
	FString DescribeFormationAdjust() const;

private:
	// Nach einer Aenderung: Formationszuordnung neu berechnen lassen und Rueckmeldung geben
	void MarkFormationChanged(const TCHAR* Message = nullptr);
public:

	// Variante des naechsten Angriffs- bzw. Marschbefehls (UT-M3). Sie gilt, bis der Spieler sie wieder
	// umstellt - so wie die Formation, die auch gewaehlt bleibt.
	EMilAttackVariant GetAttackVariant() const { return AttackVariant; }
	void CycleAttackVariant();
	static FString DescribeAttackVariant(EMilAttackVariant Variant);

	// Verteidigungsart fuer den naechsten Befehl (UT-M8); sie gilt fuer Verteidigen, Halten, Verzoegern,
	// Sichern und das Ausbauen der Stellung
	EMilDefenceVariant GetDefenceVariant() const { return DefenceVariant; }
	void CycleDefenceVariant();

	// Art des Ausweichens fuer den naechsten Rueckzugsbefehl (UT-M9)
	EMilWithdrawVariant GetWithdrawVariant() const { return WithdrawVariant; }
	void CycleWithdrawVariant();

	// Marschart fuer den naechsten Marschbefehl (UT-M10)
	EMilMarchType GetMarchType() const { return MarchType; }
	void CycleMarchType();
	static constexpr float SelectionStatsInterval = 1.f;
	// Sofortbefehl aus der Leiste (Halt, Halten, Beobachten, Rueckzug, Nachladen, Trupp, Auf-/Absitzen, Sitzwechsel, Haltung, Einsatzregel)
	void SubmitBarCommand(const FGameplayTag& Command, const FGameplayTag& Parameter = FGameplayTag());
	bool IsSelectionEmpty() const;
	void FocusCameraOnSelection();
	// Gefechtsbeginn (Wunsch des Benutzers 2026-11-15): Kamera einmal mittig ueber die eigenen Verbaende bzw. den
	// eigenen Aufstellungsraum, Blick zum gegnerischen Raum, Zoom so, dass die eigenen Kraefte im Bild sind.
	// Liefert false, solange Gefecht oder Kamera noch nicht stehen.
	bool PlaceCameraForScenario();
	// Kamera auf einen Ort (Depot-Reiter des Panels)
	void FocusCameraAt(const FVector& Location);
	FGameplayTag GetArmedCommand() const { return ArmedCommand; }
	FGameplayTag GetArmedTactic() const { return ArmedTactic; }
	// Panel Feuerunterstuetzung (FU-M1, Taste J bzw. Schaltflaeche oben): der Spieler fordert selbst an, ohne Auswahl.
	// Gewaehlte Waffe (ungueltig = automatisch), Munition und Schuss je Rohr gelten fuer die naechsten Feuerauftraege.
	void ToggleFireSupportPanel();
	bool IsFireSupportPanelOpen() const { return bFireSupportPanelOpen; }
	void SelectFireSupport(FMilUnitId Unit, FMilVehicleId Vehicle);
	void SetFireSupportSmoke(bool bSmoke);
	bool IsFireSupportSmoke() const { return bFireSupportSmoke; }
	void SetFireSupportRounds(int32 Rounds) { FireSupportRounds = FMath::Max(0, Rounds); }
	int32 GetFireSupportRounds() const { return FireSupportRounds; }
	// Ziel per Rechtsklick: Steilfeuer bzw. Luftunterstuetzung (MissionId gueltig = neues Ziel fuer diesen Einsatz)
	void ArmFireSupport();
	void ArmAirStrike(int32 MissionId = INDEX_NONE);
	int32 GetArmedAirMission() const { return ArmedAirMission; }
	void SubmitCeaseFire(FMilUnitId Unit, FMilVehicleId Vehicle);
	// Bauen (ENG-M2): Bauwerke, die die Auswahl bauen darf (Tag, Name)
	void GetBuildChoices(TArray<TPair<FGameplayTag, FString>>& OutChoices) const;
	// Bauvorschau (Z-M1): Ort, Ausrichtung und Gueltigkeit der aktuellen Vorschau (false, wenn keine)
	bool GetBuildPreview(FVector& OutLocation, float& OutYaw, bool& bOutValid, FString& OutReason) const;
	// Bauen nach Zeichnung (Korrektur 2026-11-13): Mit scharf geschaltetem laenglichem Bauwerk (Graben, Draht,
	// Sandsackwand) die rechte Maustaste gedrueckt halten und die Linie ziehen; beim Loslassen werden die Abschnitte
	// entlang der Linie angelegt. Ein kurzer Klick setzt wie bisher ein einzelnes Stueck. Liefert false ohne Zeichnung.
	bool GetLinePreview(TArray<struct FMilLineSegment>& OutSegments, TArray<FVector>& OutPoints, FVector2D& OutHalf) const;
	bool IsDrawingLine() const { return bLineDrawing; }
	FMilUnitId GetChosenFireUnit() const { return ChosenFireUnit; }
	FMilVehicleId GetChosenFireVehicle() const { return ChosenFireVehicle; }

	// Lagekarte (Kapitel ST, ST-M6): Vollbildkarte ein/aus (Taste M, Esc schliesst). Das Spiel laeuft weiter;
	// anhalten bleibt P. Der Zustand liegt im HUD, weil dort gezeichnet wird.
	void ToggleSituationMap();
	bool IsSituationMapOpen() const;

	// Planungsgrafik auf der Lagekarte (ST-M7): Werkzeug waehlen (Zifferntasten, solange die Karte offen ist),
	// Punkte setzen, abschliessen. Ohne Werkzeug waehlt der Klick Verbaende und zieht Fuehrungsmittel.
	enum class ESituationTool : uint8 { None = 0, Arrow, MainAttack, Defence, Assembly, PhaseLine, Delete };
	void SetSituationTool(ESituationTool Tool);
	ESituationTool GetSituationTool() const { return SituationTool; }
	TConstArrayView<FVector2D> GetSituationDrawPoints() const { return SituationDrawPoints; }
	// Laufendes Zeichen abschliessen (Eingabetaste); false = zu wenige Punkte
	bool FinishSituationDrawing();

	// "Ausfuehren" (ST-M8): aus der gezeichneten Grafik bei der Auswahl wird ein Auftrag ueber das bestehende
	// Befehlssystem - Pfeil = Angriff entlang der Achse, breiter Pfeil = Angriff mit Schwerpunkt,
	// Stellung = Verteidigen auf der Linie, Raum = Verlegen in den Raum. Die Grafik bleibt stehen.
	// false = keine Auswahl oder keine passende Grafik in der Naehe.
	bool ExecuteSituationPlan();
	// Reichweite, in der eine Grafik noch zur Auswahl gehoert (Vorgabe 500 m)
	UPROPERTY(EditAnywhere, Category = "Selection", meta = (Units = "Centimeters"))
	float SituationPlanRange = 50000.f;

	// Spieltempo (Stufen aus UMilSimSettings::TimeScalePresets); Pause merkt sich das vorherige Tempo
	void SetSimulationSpeed(float TimeScale);
	void StepSimulationSpeed(int32 Direction);
	void ToggleSimulationPause();
	float GetSimulationSpeed() const;
	const FGameplayTag& GetDefaultROE() const { return DefaultROE; }

	// Ab dieser Mausstrecke wird aus einem Klick ein Auswahlrahmen
	UPROPERTY(EditAnywhere, Category = "Selection")
	float DragSelectThresholdPixels = 6.f;

	// Zeitfenster fuer Doppeldruck einer Kontrollgruppe (Kamera fokussieren)
	UPROPERTY(EditAnywhere, Category = "Selection", meta = (Units = "Seconds"))
	float ControlGroupDoubleTapSeconds = 0.35f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	UMilInputSet* GetOrCreateInputSet();
	AMilRtsCameraPawn* GetCameraPawn() const;

	void OnCameraPan(const FInputActionValue& Value);
	void OnCameraZoom(const FInputActionValue& Value);
	void OnCameraRotate(const FInputActionValue& Value);
	void OnCameraTilt(const FInputActionValue& Value);
	void OnCameraDragStarted(const FInputActionValue& Value);
	void OnCameraDragCompleted(const FInputActionValue& Value);
	void OnMouseDelta(const FInputActionValue& Value);
	void OnCameraReset(const FInputActionValue& Value);
	void OnSelectStarted(const FInputActionValue& Value);
	void OnSelectCompleted(const FInputActionValue& Value);
	void OnCancel(const FInputActionValue& Value);
	void OnFocusSelection(const FInputActionValue& Value);
	void OnSelectParentLevel(const FInputActionValue& Value);
	void OnHoldPosition(const FInputActionValue& Value);
	void OnObserve(const FInputActionValue& Value);
	void OnWithdraw(const FInputActionValue& Value);
	void OnMount(const FInputActionValue& Value);
	void OnDismount(const FInputActionValue& Value);
	// Soldaten der Auswahl plus Insassen ausgewaehlter Fahrzeuge
	TArray<FMilUnitId> GetSelectedUnitsWithCrews() const;
	// Wasser (F-M6): 0 = kein Sonderfall, 1 = Ziel im Wasser ohne Boot (nicht erreichbar), 2 = Boot mit Ziel an Land (legt am Ufer an)
	int32 ClassifyWaterTarget(const FVector& Location) const;
	void OnSpeedUp(const FInputActionValue& Value) { StepSimulationSpeed(1); }
	void OnSpeedDown(const FInputActionValue& Value) { StepSimulationSpeed(-1); }
	void OnTogglePause(const FInputActionValue& Value) { ToggleSimulationPause(); }
	void OnToggleSituationMap(const FInputActionValue& Value) { ToggleSituationMap(); }
	// Klick auf der Lagekarte: Zeichen waehlt den Verband, Doppelklick springt mit der Kamera dorthin.
	// true = der Klick gehoerte der Karte (die 3D-Auswahl bleibt unberuehrt).
	bool HandleSituationMapClick(const FVector2D& Screen);
	// Lagekarte verschieben/zoomen, solange sie offen ist; true = die Eingabe gehoerte der Karte
	bool SituationMapPan(const FVector2D& Axis);
	bool SituationMapZoom(float Steps);
	class AMilHUD* GetMilHUD() const;
	FMilDoubleTapDetector SituationDoubleClick;
	// Zeichnen auf der Lagekarte (ST-M7)
	ESituationTool SituationTool = ESituationTool::None;
	TArray<FVector2D> SituationDrawPoints;
	int32 SituationDragMeasure = 0;			// gezogenes Fuehrungsmittel (0 = keines)
	FVector2D SituationDragLast = FVector2D::ZeroVector;
	// true = der Klick wurde als Zeichnen/Loeschen/Ziehen verbraucht
	bool HandleSituationTool(const FVector2D& Screen, const FVector& World);
	float SpeedBeforePause = 1.f;
	// Befehl ohne Ziel an die Auswahl (Halten, Beobachten, Rueckzug)
	void SubmitSelectionOrder(const FGameplayTag& Type);
	// Kontext unter dem Mauszeiger bestimmen (Ziel-Art, Einheit, Bodenpunkt)
	bool ResolveCursorContext(FMilContextResult& OutResult, FMilUnitId& OutUnit, FVector& OutLocation) const;
	void UpdateContextPreview();
	void OnSelectChildLevel(const FInputActionValue& Value);
	void OnControlGroup(int32 Index);
	void OnCommand(const FInputActionValue& Value);
	void OnCommandReleased(const FInputActionValue& Value);
	// Befehl auf Bodenziel bzw. Ziel unter dem Mauszeiger absetzen (ohne scharf geschalteten Befehl)
	void IssueContextOrder(const FMilContextResult& Context, FMilUnitId Unit, const FVector& Location, bool bHasYaw, float Yaw);
	// Zielausrichtung (Korrektur 2026-11-13)
	// Kamera drehen mit gedrueckter rechter Taste (Wunsch 2026-11-13): nur ohne Auswahl und ohne scharfen Befehl -
	// mit Auswahl bleibt rechts ziehen Zielausrichtung bzw. Grabenlinie
	bool bCommandCameraRotate = false;
	bool bCommandDrag = false;			// rechte Taste auf einem Bodenziel gedrueckt, Befehl kommt beim Loslassen
	FMilContextResult CommandDragContext;
	// Bauen nach Zeichnung (Korrektur 2026-11-13)
	bool bLineDrawing = false;
	bool bLineReplay = false;			// kurzer Zug: als einfacher Klick wiederholen
	TArray<FVector> LinePoints;
	void FinishLineDrawing();
	FMilUnitId CommandDragUnit;
	FVector CommandDragAnchor = FVector::ZeroVector;
	float MoveYawOffset = 0.f;
	void OnStop(const FInputActionValue& Value);
	void SetCommandFeedback(const FString& Text);
	// Fahrzeug unter dem Mauszeiger aus der letzten Kontextbestimmung (P5-M3)
	mutable FMilVehicleId ContextVehicle;
	// Minimap: Mauszeiger ueber der Karte -> Weltort (Boden); Kamera folgt beim Ziehen mit gedrueckter Taste
	bool GetMinimapWorldAt(const FVector2D& Screen, FVector& OutWorld) const;
	bool bMinimapDrag = false;
	mutable FMilVehicleId CursorEnemyVehicle;	// gegnerisches Fahrzeug unter dem Mauszeiger (Zusatzwaffe, E-M6)
	void OnToggleDebugUI(const FInputActionValue& Value);
	void OnToggleFireSupport(const FInputActionValue& Value);
	// NA-M6: Bildfilter reihum (aus -> Restlicht -> Waermebild, soweit die Auswahl die Geraete hat -> aus)
	void OnToggleNightView(const FInputActionValue& Value);
public:
	void CycleNightView();
protected:
	void HandleFireSupportClick(const FVector& Location);
	void OnFormationHotkey(int32 Index);
	void OnFormTeam(const FInputActionValue& Value);
	void OnReload(const FInputActionValue& Value);
	void OnPostureStand(const FInputActionValue& Value);
	void OnPostureKneel(const FInputActionValue& Value);
	void OnPostureProne(const FInputActionValue& Value);
	void SubmitPosture(const FGameplayTag& Posture, const TCHAR* Name);
	void OnToggleROE(const FInputActionValue& Value);
	void SubmitROE(TConstArrayView<FMilUnitId> Units, const FGameplayTag& ROE);
	// Gegnerische, handlungsfaehige Einheit unter dem Mauszeiger (sonst ungueltig)
	FMilUnitId FindEnemyUnderCursor() const;
	void CreateDebugUI();
	void DestroyDebugUI();
	EMilSelectionMode GetSelectionModeFromModifiers() const;

	UPROPERTY(Transient)
	TObjectPtr<UMilInputSet> InputSet;

	UPROPERTY(VisibleAnywhere, Category = "Selection")
	TObjectPtr<UMilSelectionComponent> SelectionComponent;

	bool bCameraDragging = false;
	bool bSelectPressed = false;
	FMilDoubleTapDetector ControlGroupDoubleTap;
	// Doppelklick auf eine Einheit (vergleichbare Einheiten auswaehlen)
	FMilDoubleTapDetector UnitDoubleClick;
	float UnitDoubleClickSeconds = 0.35f;
	// Einheitenpanel (UP-M1): Zwischenspeicher samt Stand der Auswahl, an dem die Neuberechnung haengt
	mutable TSharedPtr<struct FMilSelectionStats> CachedStats;
	mutable double CachedStatsTime = -1.0;
	mutable int32 CachedStatsUnits = -1;
	mutable int32 CachedStatsVehicles = -1;
	mutable uint32 CachedStatsFirstUnit = 0;

	// Variante des naechsten Marsch-/Angriffsbefehls (UT-M3)
	EMilAttackVariant AttackVariant = EMilAttackVariant::Direct;
	EMilDefenceVariant DefenceVariant = EMilDefenceVariant::Hold;
	EMilWithdrawVariant WithdrawVariant = EMilWithdrawVariant::Fast;
	EMilMarchType MarchType = EMilMarchType::Normal;

	TSharedPtr<SWidget> UnitPanelRoot;	// Einheitenpanel links (Kapitel UP)
	TSharedPtr<SMilOrgTreePanel> DebugPanel;
	TSharedPtr<SWidget> DebugPanelRoot;
	TSharedPtr<SWidget> CommandBarRoot;	// Befehlsleiste unten (K-M4)
	TSharedPtr<SWidget> FireSupportRoot;	// Panel Feuerunterstuetzung (FU-M1)
	bool bFireSupportPanelOpen = false;
	bool bFireSupportSmoke = false;
	int32 FireSupportRounds = 0;			// 0 = Vorgabe der Waffe
	int32 ArmedAirMission = INDEX_NONE;
	TSharedPtr<SWidget> PauseRoot;		// Pausemenue bzw. Ergebnis (F1-M2/M5)
	TSharedPtr<SWidget> PlacementRoot;	// Leiste der Aufstellungsphase (F1-M6)
	bool bCameraPlacedForScenario = false;
	TWeakObjectPtr<const class UMilStructureDefinition> PlacementFort;	// KE-M6
	TArray<FVector> PlacementFortPoints;
	bool bResultShown = false;
	FString CommandFeedback;
	FString ContextPreview;
	FGameplayTag ArmedCommand;
	FGameplayTag ArmedTactic;
	FMilUnitId ChosenFireUnit;			// K-M6: gewaehlte Steilfeuerwaffe (ungueltig = automatisch)
	// Steuerungsmittel zeichnen (D-M1): gesetzte Punkte, Groesse (Strg+Mausrad), Art aus ArmedTactic
	TArray<FVector2D> DrawPoints;
	float DrawSize = -1.f;
	void HandleMeasureClick(const FVector& Location);
	// Bauvorschau (Z-M1)
	void UpdateBuildPreview();
	UPROPERTY(Transient)
	TObjectPtr<class AMilBuildPreviewActor> BuildPreview;
	float PreviewYawOffset = 0.f;		// Strg + Mausrad dreht in 15-Grad-Schritten
	bool bPreviewHasLast = false;		// Shift: naechster Abschnitt schliesst an den letzten an (Linienbau)
	FVector PreviewLastLocation = FVector::ZeroVector;
	float PreviewLastYaw = 0.f;
	FVector PreviewLocation = FVector::ZeroVector;
	float PreviewYaw = 0.f;
	bool bPreviewValid = false;
	bool bPreviewActive = false;
	FString PreviewReason;
	// FW-M4: eingerastet am Graben (Art, Verbindungsgraben fuer die Anzeige)
	EMilTrenchAttach PreviewAttach = EMilTrenchAttach::None;
	FVector PreviewCursor = FVector::ZeroVector;	// Mauszeiger beim Einrasten (der Befehl rastet damit erneut ein)
	TArray<FVector> PreviewConnectorLocations;
	TArray<float> PreviewConnectorYaws;
	FVector2D PreviewConnectorHalf = FVector2D::ZeroVector;
	FMilVehicleId ChosenFireVehicle;
	FGameplayTag DefaultROE;
	double CommandFeedbackTime = -1.0;
	FVector2D SelectStartPosition = FVector2D::ZeroVector;
};
