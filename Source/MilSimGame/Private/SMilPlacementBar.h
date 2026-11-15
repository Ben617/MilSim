#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AMilPlayerController;

// Aufstellungsphase (Kapitel F1, F1-M6): Leiste oben mit Hinweis und Schaltflaeche "Gefecht beginnen".
// Die Simulation steht (Spieltempo 0); der Spieler versetzt seine Verbaende mit der rechten Maustaste im eigenen Raum.
class SMilPlacementBar : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilPlacementBar) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMilPlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<AMilPlayerController> PlayerController;
	// KE-M6: Arten fuer "Befestigen" (Bauwerksarten der Einstellungen ohne Tunnel)
	TArray<TWeakObjectPtr<const class UMilStructureDefinition>> FortTypes;
};
