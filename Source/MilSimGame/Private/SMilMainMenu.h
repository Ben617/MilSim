#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"
#include "MilScenarioSetup.h"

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

// Menue "Gefechtsaufstellung" (Kapitel F1, docs/CONCEPT_MENU.md §10, PLATZHALTER-Optik): Startbildschirm, Kartenwahl, Kraefte beider
// Seiten aus dem Kraeftekatalog bzw. eigene Gliederungen (Baukasten), Optionen und Siegbedingung, Speichern/Laden, Schnellstart.
// Spiellogik nur ueber FMilScenarioSetup und UMilGameInstance (kein Weltzustand im Widget).
class SMilMainMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilMainMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UMilGameInstance>, GameInstance)
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	// Mausrad im Karteneditor: dreht den naechsten Aufstellungsraum
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	enum class EScreen : int32 { Start = 0, Map, Forces, Builder, Options, Load, Editor };
	void Show(EScreen Screen);

	TSharedRef<SWidget> BuildStart();
	TSharedRef<SWidget> BuildMap();
	// Weltgenerierung (W-M8)
	TSharedRef<SWidget> BuildGenerator();
	TSharedRef<SWidget> BuildGeneratorControls();
	bool IsGeneratedMapSelected() const;
	TSharedRef<SWidget> BuildForces();
	TSharedRef<SWidget> BuildSide(int32 Side);
	TSharedRef<SWidget> BuildBuilder();
	TSharedRef<SWidget> BuildOptions();
	TSharedRef<SWidget> BuildLoad();
	// Karteneditor (W-M9): erzeugte Welt ansehen und mit den Werkzeugen aus W-M4 veraendern
	TSharedRef<SWidget> BuildEditor();
	void GenerateEditorWorld();
	void RefreshEditorPreview();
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

	// Baukasten
	FMilCustomForce Draft;
	int32 DraftSide = 0;
	TSharedPtr<FMilMenuEntry> BuilderSelected;
	TSharedPtr<SListView<TSharedPtr<FMilMenuEntry>>> BuilderList;
	TArray<TSharedPtr<FMilMenuEntry>> BuilderEntries;
	TSharedPtr<SVerticalBox> BuilderChildren;

	// Laden/Speichern
	TSharedPtr<SVerticalBox> LoadBox;
	FString SaveName = TEXT("Meine Aufstellung");

	// Karteneditor (W-M9)
	enum class ETool : uint8 { None, Road, Settlement, Forest, Flatten, ZoneBlue, ZoneRed, Objective, Crossing };
	ETool Tool = ETool::None;
	TArray<FVector2D> ToolPoints;		// Punkte des laufenden Zuges (Strasse) bzw. Anfang eines Rechtecks
	bool bEditorDragging = false;
	float ZoneYaw = 0.f;				// Drehung des naechsten Aufstellungsraums (Mausrad)
	FString EditorInfo;
	TSharedPtr<struct FSlateBrush> PreviewBrush;
	TSharedPtr<class SBorder> EditorImage;	// Vorschaubild des Karteneditors (faengt beim Ziehen die Maus)
	int32 PreviewSizeX = 0;
	int32 PreviewSizeY = 0;
};
