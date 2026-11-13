#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MilMinimap.h"
#include "MilReportSubsystem.h"
#include "MilSituationMap.h"
#include "MilHUD.generated.h"

// Canvas-HUD (PLATZHALTER-Optik): Auswahlrahmen und Markierung ausgewaehlter Einheiten.
// Liest nur Zustand (Auswahl, Simulationspositionen), veraendert nichts.
UCLASS()
class MILSIMGAME_API AMilHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	UPROPERTY(EditAnywhere, Category = "MilSim")
	FLinearColor SelectionBoxColor = FLinearColor(0.2f, 1.f, 0.3f, 1.f);

	UPROPERTY(EditAnywhere, Category = "MilSim")
	FLinearColor SelectionMarkerColor = FLinearColor(0.2f, 1.f, 0.3f, 1.f);

	// Halbe Kantenlaenge der Auswahlmarkierung in Pixeln
	UPROPERTY(EditAnywhere, Category = "MilSim")
	float MarkerHalfSize = 10.f;

	// Balkenbreite in Pixeln
	UPROPERTY(EditAnywhere, Category = "MilSim")
	float BarWidth = 28.f;

	// Baufortschritt der Pionierbauwerke: Leiste ueber der Baustelle bis zu dieser Entfernung von der
	// Kamera (0 = aus). Daraus folgt auch, dass ein weit entferntes Feldlager das Bild nicht zupflastert.
	UPROPERTY(EditAnywhere, Category = "MilSim")
	float BuildBarRange = 25000.f;

	// Hoechstzahl gleichzeitig gezeichneter Baufortschritte (naechste zuerst). Eine Gruppenstellung
	// besteht aus einem Loch je Soldat und den Graeben dazwischen - ohne Obergrenze waeren das rasch
	// zwanzig Leisten auf einem Fleck.
	UPROPERTY(EditAnywhere, Category = "MilSim")
	int32 MaxBuildBars = 16;

	// Name und Prozentzahl erst ab dieser Naehe; weiter weg bleibt nur die Leiste
	UPROPERTY(EditAnywhere, Category = "MilSim")
	float BuildBarTextRange = 9000.f;

	// Taktische Zeichen (D-M6) ab dieser Kameraentfernung (Zug); Kompanie ab dem 2,5-fachen, Bataillon ab dem 5-fachen (0 = aus)
	UPROPERTY(EditAnywhere, Category = "MilSim")
	float TacticalSymbolArmLength = 15000.f;

	// Meldungen oben rechts: Anzeigedauer in Sekunden und Hoechstzahl
	UPROPERTY(EditAnywhere, Category = "MilSim")
	float ReportDisplaySeconds = 30.f;

	UPROPERTY(EditAnywhere, Category = "MilSim")
	int32 MaxReportLines = 6;

	// Minimap unten links: laengste Seite in Pixeln (0 = aus)
	UPROPERTY(EditAnywhere, Category = "MilSim")
	float MinimapSize = 280.f;

	// Versorgungswarnung (P6-M6), einmal je Sekunde neu bestimmt
	FString SupplyWarning;
	double SupplyWarningTime = -10.0;

	// Lage der Minimap im letzten Frame (Klicks im PlayerController)
	const MilSim::Minimap::FLayout& GetMinimapLayout() const { return MinimapLayout; }

	// --- Lagekarte (Kapitel ST, ST-M6) ---
	// Vollbildkarte aus dem Untergrundbild der Minimap und den taktischen Zeichen. Das Spiel laeuft weiter
	// (Pause bleibt P, Entscheidung des Benutzers zu Paragraph 9 Nr. 1). Der Zustand liegt hier, weil hier
	// gezeichnet wird; die Eingaben kommen aus AMilPlayerController.
	bool bSituationMapOpen = false;
	MilSim::SituationMap::FView SituationView;
	MilSim::SituationMap::ELevel SituationLevel = MilSim::SituationMap::ELevel::Platoon;

	// Rand der Vollbildkarte in Pixeln (Platz fuer Kopf- und Fusszeile)
	UPROPERTY(EditAnywhere, Category = "MilSim")
	float SituationMapMargin = 48.f;

	// Abbildung und Zeichen des letzten Frames (Klicks im PlayerController)
	const MilSim::Minimap::FLayout& GetSituationLayout() const { return SituationLayout; }
	TConstArrayView<FMilSymbol> GetSituationSymbols() const { return SituationSymbols; }

private:
	void DrawSelectionBox();
	void DrawSelectionMarkers();
	// Vorschau der Formation (UT-M7): wo die Soldaten stehen werden, bevor der Befehl erteilt ist
	void DrawFormationPreview();
	void DrawLinePreview();
	// Lebens-/Munitionsbalken: ausgewaehlte Einheiten immer, uebrige nur wenn verletzt
	void DrawUnitBars();
	void DrawBuildProgress();
	void DrawBar(const FVector2D& TopLeft, float Fraction, const FLinearColor& Color);
	// Minimap: Hindernisse, eigene Einheiten/Fahrzeuge, bekannte Gegner (gesehen bzw. gehoert), Leuchtkugeln/Signale,
	// Blickfeld der Kamera
	void DrawMinimap();
	// Blickfeld der Kamera auf einer Karte (Minimap oder Lagekarte)
	void DrawCameraFootprint(const MilSim::Minimap::FLayout& Layout);
	// Ein taktisches Zeichen an einer Bildschirmstelle (gemeinsam fuer 3D-Ansicht und Lagekarte)
	void DrawSymbol(const FVector2D& Screen, const FMilSymbol& Symbol, const FGameplayTag& PlayerFaction,
		float Scale, bool bLabel);
	// Meldungen der eigenen Fraktion (D-M6)
	void DrawReports();
	// Taktische Zeichen je Zoomstufe: eigene Verbaende blau (Rechteck), erkannte Gegner rot (Raute), Gattung im Zeichen, Groesse darueber
	void DrawTacticalSymbols();
	// Lagekarte (ST-M6): Gelaende, Zeichen je Ebene, Fuehrungsmittel, Raeume, Kamerarahmen
	void DrawSituationMap();
	MilSim::Minimap::FLayout MinimapLayout;
	MilSim::Minimap::FLayout SituationLayout;
	TArray<FMilSymbol> SituationSymbols;
	TBitArray<> MinimapPixels;
};
