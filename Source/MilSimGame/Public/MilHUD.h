#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MilMinimap.h"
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

	// Minimap unten links: laengste Seite in Pixeln (0 = aus)
	UPROPERTY(EditAnywhere, Category = "MilSim")
	float MinimapSize = 280.f;

	// Versorgungswarnung (P6-M6), einmal je Sekunde neu bestimmt
	FString SupplyWarning;
	double SupplyWarningTime = -10.0;

	// Lage der Minimap im letzten Frame (Klicks im PlayerController)
	const MilSim::Minimap::FLayout& GetMinimapLayout() const { return MinimapLayout; }

private:
	void DrawSelectionBox();
	void DrawSelectionMarkers();
	// Lebens-/Munitionsbalken: ausgewaehlte Einheiten immer, uebrige nur wenn verletzt
	void DrawUnitBars();
	void DrawBar(const FVector2D& TopLeft, float Fraction, const FLinearColor& Color);
	// Minimap: Hindernisse, eigene Einheiten/Fahrzeuge, bekannte Gegner (gesehen bzw. gehoert), Leuchtkugeln/Signale,
	// Blickfeld der Kamera
	void DrawMinimap();
	void DrawMinimapCameraFootprint();
	MilSim::Minimap::FLayout MinimapLayout;
	TBitArray<> MinimapPixels;
};
