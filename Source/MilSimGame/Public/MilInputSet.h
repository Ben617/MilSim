#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "MilInputSet.generated.h"

class UInputAction;
class UInputMappingContext;

// Alle Input Actions und die Standardbelegung des Spiels.
// Phase 1: zur Laufzeit in C++ aufgebaut (compilergeprueft; die Mapping-Context-API hat sich in 5.7
// geaendert, Python-Erzeugung waere fragil). Spaeter fuer Tastenbelegung durch Assets ersetzbar.
UCLASS()
class MILSIMGAME_API UMilInputSet : public UObject
{
	GENERATED_BODY()

public:
	static UMilInputSet* CreateDefault(UObject* Outer);

	UPROPERTY() TObjectPtr<UInputMappingContext> MappingContext;

	// Kamera
	UPROPERTY() TObjectPtr<UInputAction> CameraPan;      // Axis2D: WASD / Pfeiltasten
	UPROPERTY() TObjectPtr<UInputAction> CameraZoom;     // Axis1D: Mausrad
	UPROPERTY() TObjectPtr<UInputAction> CameraRotate;   // Axis1D: Q / E
	UPROPERTY() TObjectPtr<UInputAction> CameraTilt;     // Axis1D: R / F
	UPROPERTY() TObjectPtr<UInputAction> CameraDrag;     // Bool:   mittlere Maustaste halten
	UPROPERTY() TObjectPtr<UInputAction> MouseDelta;     // Axis2D: Mausbewegung
	UPROPERTY() TObjectPtr<UInputAction> CameraReset;    // Bool:   Pos1

	// Auswahl und Befehle
	UPROPERTY() TObjectPtr<UInputAction> Select;         // Bool:   linke Maustaste
	UPROPERTY() TObjectPtr<UInputAction> Cancel;         // Bool:   Escape, Ruecktaste (Esc ist im Editor doppelt belegt)
	UPROPERTY() TObjectPtr<UInputAction> PauseMenu;      // Bool:   F10 (Pausemenue, F1-M2)
	UPROPERTY() TObjectPtr<UInputAction> EndPlacement;   // Bool:   Eingabetaste (Aufstellung beenden, F1-M6)
	UPROPERTY() TObjectPtr<UInputAction> FocusSelection; // Bool:   Leertaste
	UPROPERTY() TObjectPtr<UInputAction> SelectParentLevel; // Bool: Bild auf (uebergeordneter Verband)
	UPROPERTY() TObjectPtr<UInputAction> SelectChildLevel;  // Bool: Bild ab (Unterverband)
	UPROPERTY() TObjectPtr<UInputAction> Command;        // Bool:   rechte Maustaste
	UPROPERTY() TObjectPtr<UInputAction> Stop;           // Bool:   H
	UPROPERTY() TObjectPtr<UInputAction> ToggleDebugUI;  // Bool:   Tab
	UPROPERTY() TObjectPtr<UInputAction> FormTeam;       // Bool:   T
	UPROPERTY() TObjectPtr<UInputAction> Reload;         // Bool:   N
	UPROPERTY() TObjectPtr<UInputAction> PostureStand;   // Bool:   Y
	UPROPERTY() TObjectPtr<UInputAction> PostureKneel;   // Bool:   X
	UPROPERTY() TObjectPtr<UInputAction> PostureProne;   // Bool:   C
	UPROPERTY() TObjectPtr<UInputAction> ToggleROE;      // Bool:   B
	UPROPERTY() TObjectPtr<UInputAction> HoldPosition;   // Bool:   G (Stellung halten)
	UPROPERTY() TObjectPtr<UInputAction> Observe;        // Bool:   O (Beobachten)
	UPROPERTY() TObjectPtr<UInputAction> Withdraw;       // Bool:   U (Rueckzug)
	UPROPERTY() TObjectPtr<UInputAction> SpeedUp;        // Bool:   Num + (Spieltempo hoeher)
	UPROPERTY() TObjectPtr<UInputAction> SpeedDown;      // Bool:   Num - (Spieltempo niedriger)
	UPROPERTY() TObjectPtr<UInputAction> TogglePause;    // Bool:   P (Pause ein/aus)
	UPROPERTY() TObjectPtr<UInputAction> SituationMap;   // Bool:   M (Lagekarte ein/aus, ST-M6)
	UPROPERTY() TObjectPtr<UInputAction> Mount;          // Bool:   I (Aufsitzen; Shift+I Sitz wechseln)
	UPROPERTY() TObjectPtr<UInputAction> Dismount;       // Bool:   K (Absitzen/Aussteigen)
	UPROPERTY() TObjectPtr<UInputAction> FireSupport;    // Bool:   J (Panel Feuerunterstuetzung, FU-M1)
	UPROPERTY() TObjectPtr<UInputAction> NightView;      // Bool:   L (Bildfilter Nachtsicht/Waermebild, NA-M6)

	// Formationen, Index 0 = Ziffernblock 1
	UPROPERTY() TArray<TObjectPtr<UInputAction>> FormationHotkeys;

	// Kontrollgruppen, Index = Zahlentaste (0-9)
	UPROPERTY() TArray<TObjectPtr<UInputAction>> ControlGroups;
};
