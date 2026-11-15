#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"
#include "MilScenarioSetup.h"
#include "MilWorldPreview.h"
#include "UObject/StrongObjectPtr.h"

class APlayerController;
class SVerticalBox;
class SWidgetSwitcher;
class UMilGameInstance;
class UMilMapInfo;

// Eintrag der Kraefteliste: Katalogeintrag (Template) bzw. eigene Gliederung (Baukasten)
struct FMilMenuEntry
{
	FString Template;
	FString Custom;
	FString Label;
	FString Search;
	FMilForceStrength Strength;
	FGameplayTag Echelon;
};

// Menue "Gefecht" (Kapitel F1, docs/CONCEPT_MENU.md §10, PLATZHALTER-Optik): Startbildschirm, Kartenwahl, Kraefte beider
// Seiten aus dem Kraeftekatalog bzw. eigene Gliederungen (Baukasten), Optionen und Siegbedingung, Aufstellung
// speichern/laden, Schnellstart, Karteneditor.
// Spiellogik nur ueber FMilScenarioSetup und UMilGameInstance (kein Weltzustand im Widget).
//
// Seit Kapitel M2 (docs/CONCEPT_MENU2.md) liegt dieses Menue unter dem Startmenue (SMilShell): OnBack fuehrt
// dorthin zurueck, und die Spielstaende stehen im Startmenue, weil sie zu keiner Spielart allein gehoeren -
// hier bleiben die Aufstellungen.
class SMilMainMenu : public SCompoundWidget
{
public:
	DECLARE_DELEGATE(FOnBack)

	SLATE_BEGIN_ARGS(SMilMainMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UMilGameInstance>, GameInstance)
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, PlayerController)
		SLATE_EVENT(FOnBack, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	// Mausrad im Karteneditor: dreht den naechsten Aufstellungsraum
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	FOnBack OnBack;
	// Forces = Einheitenauswahl Blau, ForcesRed = Rot (Kapitel EA, EA-M3: zwei Bildschirme nacheinander)
	enum class EScreen : int32 { Start = 0, Map, Forces, Builder, Options, Strategy, Load, Editor, ForcesRed };
	void Show(EScreen Screen);

	TSharedRef<SWidget> BuildStart();
	TSharedRef<SWidget> BuildMap();
	// Weltgenerierung (W-M8)
	TSharedRef<SWidget> BuildGenerator();
	TSharedRef<SWidget> BuildGeneratorControls();
	bool IsGeneratedMapSelected() const;
	TSharedRef<SWidget> BuildForces();
	TSharedRef<SWidget> BuildForceSelect(int32 Side);	// EA-M3
	TSharedRef<SWidget> BuildSide(int32 Side);
	TSharedRef<SWidget> BuildBuilder();
	TSharedRef<SWidget> BuildOptions();
	// Strategiewahl (Kapitel ST, ST-M3): eigener Schritt nach den Kraeften und vor dem Start
	TSharedRef<SWidget> BuildStrategy();
	void RefreshStrategy();
	TSharedRef<SWidget> BuildLoad();
	// Karteneditor (W-M9): erzeugte Welt ansehen und mit den Werkzeugen aus W-M4 veraendern
	TSharedRef<SWidget> BuildEditor();
	void GenerateEditorWorld();
	void RefreshEditorPreview(bool bQuick = false);	// bQuick: grobes Bild beim Verschieben (KE-M2)
	void ResetEditorView();
	MilSim::WorldPreview::FView EditorView(const class UMilWorldDescription& World) const;
	void ApplyEditorTool(const FVector2D& At);
	FReply OnEditorImageClicked(const FGeometry& Geometry, const FPointerEvent& Event);
	FReply OnEditorImageMove(const FGeometry& Geometry, const FPointerEvent& Event);
	FReply OnEditorImageReleased(const FGeometry& Geometry, const FPointerEvent& Event);

	// Bildpunkt -> Weltkoordinaten; liefert false, wenn der Zeiger ausserhalb des Bildes ist
	bool EditorWorldAt(const FGeometry& Geometry, const FPointerEvent& Event, FVector2D& OutWorld) const;

	void LoadMaps();
	void RefreshCatalog();
	void RefreshForces(int32 Side);
	void RefreshBuilder();
	void RefreshLoad();
	void StartBattle(const FMilScenarioSetup& ToStart);
	const UMilMapInfo* SelectedMapInfo() const;
	FString LabelFor(const FMilScenarioForce& Force) const;
	float SidePoints(int32 Side) const;
	FText StrengthText(const FMilForceStrength& Strength) const;
	void SetStatus(const FString& Text) { Status = Text; }

	TWeakObjectPtr<UMilGameInstance> GameInstance;
	TWeakObjectPtr<APlayerController> PlayerController;
	TSharedPtr<SWidgetSwitcher> Switcher;
	FString Status;

	FMilScenarioSetup Setup;
	TArray<TWeakObjectPtr<const UMilMapInfo>> Maps;
	TArray<FString> MapPaths;
	int32 SelectedMap = INDEX_NONE;
	TSharedPtr<SVerticalBox> MapBox;

	// Kraefte je Seite: Liste (gefiltert), Auswahl, Eintraege der Aufstellung
	TArray<TSharedPtr<FMilMenuEntry>> AllEntries[2];
	TArray<TSharedPtr<FMilMenuEntry>> Filtered[2];
	FString Filter[2];
	TSharedPtr<FMilMenuEntry> Selected[2];
	TSharedPtr<SListView<TSharedPtr<FMilMenuEntry>>> Lists[2];
	TSharedPtr<SVerticalBox> ForceBoxes[2];
	TSharedPtr<class SMilForceSelect> ForceSelect[2];	// EA-M3

	// Baukasten
	FMilCustomForce Draft;
	int32 DraftSide = 0;
	TSharedPtr<FMilMenuEntry> BuilderSelected;
	TSharedPtr<SListView<TSharedPtr<FMilMenuEntry>>> BuilderList;
	TArray<TSharedPtr<FMilMenuEntry>> BuilderEntries;
	TSharedPtr<SVerticalBox> BuilderChildren;

	// Strategiewahl (ST-M3)
	TSharedPtr<SVerticalBox> StrategyBox;

	// Laden/Speichern
	TSharedPtr<SVerticalBox> LoadBox;
	FString SaveName = TEXT("Meine Aufstellung");

	// Karteneditor (W-M9)
	enum class ETool : uint8 { None, Road, Settlement, Forest, Flatten, ZoneBlue, ZoneRed, Objective, Crossing,
		DepotBlue, DepotRed, DepotRemove, Fortify, Minefield, MinefieldAP, FortRemove };
	ETool Tool = ETool::None;
	TArray<FVector2D> ToolPoints;		// Punkte des laufenden Zuges (Strasse) bzw. Anfang eines Rechtecks
	bool bEditorDragging = false;
	FVector2D EditorMouse = FVector2D::ZeroVector;	// KE-M1: Mausort ueber der Karte (Welt, cm)
	bool bEditorMouseValid = false;
	// KE-M2: Bildausschnitt (Vergroesserung 1 = ganze Karte) und Verschieben mit der mittleren Maustaste
	double ViewZoom = 1.0;
	FVector2D ViewCenter = FVector2D::ZeroVector;
	bool bEditorPanning = false;
	FVector2D PanStartLocal = FVector2D::ZeroVector;
	FVector2D PanStartCenter = FVector2D::ZeroVector;
	float ZoneYaw = 0.f;				// Drehung des naechsten Aufstellungsraums (Mausrad)
	// KE-M4: Befestigungen - Auswahl aus den Bauwerksarten der Einstellungen, Seite (0 Blau, 1 Rot, -1 neutral), Front
	TArray<TStrongObjectPtr<class UMilStructureDefinition>> FortPalette;
	int32 FortChoice = 0;
	int32 FortSide = 0;
	bool bFortFlip = false;
	const class UMilStructureDefinition* FortDefinition() const;
	bool FortIsLine() const;
	// Laufende Befestigungslinie anlegen (ToolPoints); false = zu kurz bzw. keine Linie
	bool FinishFortLine();
	float FortAutoYaw(const class UMilWorldDescription& World, const FVector2D& At) const;
	// Spieltest 2026-11-16: Einzelbauwerk am gezeichneten Graben einrasten (wie beim Bauen im Spiel). Liefert die Art
	// (0 frei, 1 hinein, 2 davor, 3 dahinter, 4 darueber) und den Punkt (hinein/darueber: auf der Grabenlinie).
	int32 FortSnap(const class UMilWorldDescription& World, const class UMilStructureDefinition& Definition, const FVector2D& At,
		bool bOver, FVector2D& OutAt) const;
	static const TCHAR* FortSnapName(int32 Mode);
	FString EditorInfo;
	TSharedPtr<struct FSlateBrush> PreviewBrush;
	TSharedPtr<class SBorder> EditorImage;	// Vorschaubild des Karteneditors (faengt beim Ziehen die Maus)
	int32 PreviewSizeX = 0;
	int32 PreviewSizeY = 0;
	// Spieltest 2026-11-15 ("beim Zeichnen zoomt der Editor raus"): Anzeigegroesse immer die der feinen Vorschau -
	// die grobe Vorschau beim Ziehen (384 statt 1024 Bildpunkte) liess das Bild sonst auf dem Bildschirm schrumpfen
	int32 PreviewDisplayX = 0;
	int32 PreviewDisplayY = 0;
};
