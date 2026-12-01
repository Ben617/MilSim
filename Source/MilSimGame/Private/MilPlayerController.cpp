#include "MilPlayerController.h"
#include "MilPerception.h"
#include "MilSceneLookSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilWorldSubsystem.h"
#include "MilWorldDescription.h"
#include "MilCoverSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilMoraleSubsystem.h"
#include "MilFatigue.h"
#include "MilSelectionStats.h"
#include "MilTacticalProfile.h"
#include "SMilUnitPanel.h"
#include "SMilPauseMenu.h"
#include "SMilPlacementBar.h"
#include "MilVehicleSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilBuildPreviewActor.h"
#include "MilControlMeasureSubsystem.h"
#include "DrawDebugHelpers.h"
#include "SMilCommandBar.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "SMilOrgTreePanel.h"
#include "MilSoundSubsystem.h"
#include "SMilFireSupportPanel.h"
#include "InputActionValue.h"
#include "MilInputSet.h"
#include "MilRtsCameraPawn.h"
#include "MilSelectionComponent.h"
#include "MilContextCommand.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilFormationDefinition.h"
#include "MilEchelonDefinition.h"
#include "MilSurfaceSubsystem.h"
#include "MilTacticSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilUnitSubsystem.h"
#include "MilUnitRepresentationActor.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilFormationSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilHUD.h"
#include "Misc/ScopeExit.h"
#include "MilMinimapSubsystem.h"
#include "MilSituationMap.h"

AMilPlayerController::AMilPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;

	SelectionComponent = CreateDefaultSubobject<UMilSelectionComponent>(TEXT("Selection"));
}

void AMilPlayerController::BeginPlay()
{
	Super::BeginPlay();

	DefaultROE = GetDefault<UMilSimSettings>()->DefaultROE;
	if (IsLocalController() && SelectionComponent)
	{
		// TO-M3: leiser Ton bei geaenderter Auswahl
		SelectionComponent->OnSelectionChanged.AddWeakLambda(this, [this]()
		{
			if (UMilSoundSubsystem* Sound = GetWorld() ? GetWorld()->GetSubsystem<UMilSoundSubsystem>() : nullptr)
			{
				Sound->PlayUI(EMilUISound::Select);
			}
		});
	}
	if (IsLocalController())
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways); // fuer Kartenrand-Scrollen
		SetInputMode(InputMode);

		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(GetOrCreateInputSet()->MappingContext, 0);
		}
		CreateDebugUI();
		UpdatePlacementBar(); // Aufstellungsphase (F1-M6), falls das Szenario eine verlangt
	}
}

void AMilPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DestroyDebugUI();
	Super::EndPlay(EndPlayReason);
}

void AMilPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	GetOrCreateInputSet();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		UE_LOG(LogMilSim, Error, TEXT("Kein EnhancedInputComponent - DefaultInputComponentClass in DefaultInput.ini pruefen."));
		return;
	}
	Input->BindAction(InputSet->CameraPan, ETriggerEvent::Triggered, this, &AMilPlayerController::OnCameraPan);
	Input->BindAction(InputSet->CameraZoom, ETriggerEvent::Triggered, this, &AMilPlayerController::OnCameraZoom);
	Input->BindAction(InputSet->CameraRotate, ETriggerEvent::Triggered, this, &AMilPlayerController::OnCameraRotate);
	Input->BindAction(InputSet->CameraTilt, ETriggerEvent::Triggered, this, &AMilPlayerController::OnCameraTilt);
	Input->BindAction(InputSet->CameraDrag, ETriggerEvent::Started, this, &AMilPlayerController::OnCameraDragStarted);
	Input->BindAction(InputSet->CameraDrag, ETriggerEvent::Completed, this, &AMilPlayerController::OnCameraDragCompleted);
	Input->BindAction(InputSet->MouseDelta, ETriggerEvent::Triggered, this, &AMilPlayerController::OnMouseDelta);
	Input->BindAction(InputSet->CameraReset, ETriggerEvent::Started, this, &AMilPlayerController::OnCameraReset);
	Input->BindAction(InputSet->Select, ETriggerEvent::Started, this, &AMilPlayerController::OnSelectStarted);
	Input->BindAction(InputSet->Select, ETriggerEvent::Completed, this, &AMilPlayerController::OnSelectCompleted);
	Input->BindAction(InputSet->Cancel, ETriggerEvent::Started, this, &AMilPlayerController::OnCancel);
	Input->BindAction(InputSet->PauseMenu, ETriggerEvent::Started, this, &AMilPlayerController::TogglePauseMenu);
	Input->BindAction(InputSet->EndPlacement, ETriggerEvent::Started, this, &AMilPlayerController::EndPlacementPhase);
	Input->BindAction(InputSet->FocusSelection, ETriggerEvent::Started, this, &AMilPlayerController::OnFocusSelection);
	Input->BindAction(InputSet->SelectParentLevel, ETriggerEvent::Started, this, &AMilPlayerController::OnSelectParentLevel);
	Input->BindAction(InputSet->HoldPosition, ETriggerEvent::Started, this, &AMilPlayerController::OnHoldPosition);
	Input->BindAction(InputSet->Observe, ETriggerEvent::Started, this, &AMilPlayerController::OnObserve);
	Input->BindAction(InputSet->Withdraw, ETriggerEvent::Started, this, &AMilPlayerController::OnWithdraw);
	Input->BindAction(InputSet->SpeedUp, ETriggerEvent::Started, this, &AMilPlayerController::OnSpeedUp);
	Input->BindAction(InputSet->SpeedDown, ETriggerEvent::Started, this, &AMilPlayerController::OnSpeedDown);
	Input->BindAction(InputSet->TogglePause, ETriggerEvent::Started, this, &AMilPlayerController::OnTogglePause);
	Input->BindAction(InputSet->SituationMap, ETriggerEvent::Started, this, &AMilPlayerController::OnToggleSituationMap);
	Input->BindAction(InputSet->Mount, ETriggerEvent::Started, this, &AMilPlayerController::OnMount);
	Input->BindAction(InputSet->Dismount, ETriggerEvent::Started, this, &AMilPlayerController::OnDismount);
	Input->BindAction(InputSet->SelectChildLevel, ETriggerEvent::Started, this, &AMilPlayerController::OnSelectChildLevel);
	Input->BindAction(InputSet->Command, ETriggerEvent::Started, this, &AMilPlayerController::OnCommand);
	Input->BindAction(InputSet->Command, ETriggerEvent::Completed, this, &AMilPlayerController::OnCommandReleased);
	Input->BindAction(InputSet->Stop, ETriggerEvent::Started, this, &AMilPlayerController::OnStop);
	Input->BindAction(InputSet->ToggleDebugUI, ETriggerEvent::Started, this, &AMilPlayerController::OnToggleDebugUI);
	Input->BindAction(InputSet->FireSupport, ETriggerEvent::Started, this, &AMilPlayerController::OnToggleFireSupport);
	Input->BindAction(InputSet->NightView, ETriggerEvent::Started, this, &AMilPlayerController::OnToggleNightView);
	Input->BindAction(InputSet->FormTeam, ETriggerEvent::Started, this, &AMilPlayerController::OnFormTeam);
	Input->BindAction(InputSet->Reload, ETriggerEvent::Started, this, &AMilPlayerController::OnReload);
	Input->BindAction(InputSet->PostureStand, ETriggerEvent::Started, this, &AMilPlayerController::OnPostureStand);
	Input->BindAction(InputSet->PostureKneel, ETriggerEvent::Started, this, &AMilPlayerController::OnPostureKneel);
	Input->BindAction(InputSet->PostureProne, ETriggerEvent::Started, this, &AMilPlayerController::OnPostureProne);
	Input->BindAction(InputSet->ToggleROE, ETriggerEvent::Started, this, &AMilPlayerController::OnToggleROE);
	for (int32 Index = 0; Index < InputSet->FormationHotkeys.Num(); ++Index)
	{
		Input->BindAction(InputSet->FormationHotkeys[Index], ETriggerEvent::Started, this, &AMilPlayerController::OnFormationHotkey, Index);
	}
	for (int32 Index = 0; Index < InputSet->ControlGroups.Num(); ++Index)
	{
		Input->BindAction(InputSet->ControlGroups[Index], ETriggerEvent::Started, this, &AMilPlayerController::OnControlGroup, Index);
	}
}

UMilInputSet* AMilPlayerController::GetOrCreateInputSet()
{
	if (!InputSet)
	{
		InputSet = UMilInputSet::CreateDefault(this);
	}
	return InputSet;
}

AMilRtsCameraPawn* AMilPlayerController::GetCameraPawn() const
{
	return GetPawn<AMilRtsCameraPawn>();
}

void AMilPlayerController::OnCameraPan(const FInputActionValue& Value)
{
	// Lagekarte (ST-M6): WASD verschiebt den Kartenausschnitt, nicht die Kamera
	if (SituationMapPan(Value.Get<FVector2D>()))
	{
		return;
	}
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->AddPanInput(Value.Get<FVector2D>(), IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift));
	}
}

void AMilPlayerController::OnCameraZoom(const FInputActionValue& Value)
{
	// Lagekarte (ST-M6): Mausrad zoomt die Karte, nicht die Kamera
	if (SituationMapZoom(Value.Get<float>()))
	{
		return;
	}
	// Steuerungsmittel (D-M1): Strg + Mausrad aendert Breite bzw. Radius
	if (ArmedCommand == MilSimTags::Command_DrawMeasure && (IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl)))
	{
		const EMilControlMeasureType Type = ArmedTactic == MilSimTags::Measure_Boundary ? EMilControlMeasureType::Boundary
			: ArmedTactic == MilSimTags::Measure_Objective ? EMilControlMeasureType::Objective : ArmedTactic == MilSimTags::Measure_Assembly ? EMilControlMeasureType::Assembly
			: EMilControlMeasureType::Rally;
		const float Current = DrawSize > 0.f ? DrawSize : MilSim::ControlMeasures::DefaultSize(Type);
		DrawSize = FMath::Clamp(Current * (Value.Get<float>() > 0.f ? 1.15f : 0.87f), 1000.f, 200000.f);
		SetCommandFeedback(FString::Printf(TEXT("Groesse %.0f m"), DrawSize / 100.f));
		return;
	}
	// Bauvorschau (Z-M1): Strg + Mausrad dreht das Bauwerk statt zu zoomen
	if ((ArmedCommand == MilSimTags::Command_Build || ArmedCommand == MilSimTags::Command_LayMines) && (IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl)))
	{
		PreviewYawOffset = FRotator::NormalizeAxis(PreviewYawOffset + (Value.Get<float>() > 0.f ? 15.f : -15.f));
		return;
	}
	// Zielausrichtung (Korrektur 2026-11-13): Strg + Mausrad dreht die Front der Einheitenvorschau
	if (!ArmedCommand.IsValid() && SelectionComponent
		&& (!SelectionComponent->IsSelectionEmpty() || !SelectionComponent->GetSelectedVehicles().IsEmpty())
		&& (IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl)))
	{
		MoveYawOffset = FRotator::NormalizeAxis(MoveYawOffset + (Value.Get<float>() > 0.f ? 15.f : -15.f));
		SetCommandFeedback(FString::Printf(TEXT("Zielausrichtung %+.0f Grad (Strg + Mausrad)"), MoveYawOffset));
		return;
	}
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->AddZoomInput(Value.Get<float>());
	}
}

void AMilPlayerController::OnCameraRotate(const FInputActionValue& Value)
{
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->AddRotateInput(Value.Get<float>());
	}
}

void AMilPlayerController::OnCameraTilt(const FInputActionValue& Value)
{
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->AddTiltInput(Value.Get<float>());
	}
}

void AMilPlayerController::OnCameraDragStarted(const FInputActionValue& Value)
{
	bCameraDragging = true;
}

void AMilPlayerController::OnCameraDragCompleted(const FInputActionValue& Value)
{
	bCameraDragging = false;
}

void AMilPlayerController::OnMouseDelta(const FInputActionValue& Value)
{
	if (bCommandCameraRotate && !IsInputKeyDown(EKeys::RightMouseButton))
	{
		bCommandCameraRotate = false;	// Loslassen verpasst (z. B. ueber der Oberflaeche)
	}
	if (!bCameraDragging && !bCommandCameraRotate)
	{
		return;
	}
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		const bool bRotate = bCommandCameraRotate || IsInputKeyDown(EKeys::LeftAlt) || IsInputKeyDown(EKeys::RightAlt);
		CameraPawn->AddDragInput(Value.Get<FVector2D>(), bRotate);
	}
}

void AMilPlayerController::OnCameraReset(const FInputActionValue& Value)
{
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->ResetView();
	}
}

bool AMilPlayerController::GetActiveSelectionBox(FVector2D& OutStart, FVector2D& OutEnd) const
{
	if (!bSelectPressed)
	{
		return false;
	}
	float MouseX, MouseY;
	if (!GetMousePosition(MouseX, MouseY))
	{
		return false;
	}
	OutStart = SelectStartPosition;
	OutEnd = FVector2D(MouseX, MouseY);
	return MilSim::Selection::IsDragSelection(OutStart, OutEnd, DragSelectThresholdPixels);
}

EMilSelectionMode AMilPlayerController::GetSelectionModeFromModifiers() const
{
	if (IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl))
	{
		return EMilSelectionMode::Remove;
	}
	if (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift))
	{
		return EMilSelectionMode::Add;
	}
	return EMilSelectionMode::Replace;
}

bool AMilPlayerController::GetMinimapWorldAt(const FVector2D& Screen, FVector& OutWorld) const
{
	const AMilHUD* Hud = Cast<AMilHUD>(GetHUD());
	if (!Hud || !Hud->GetMinimapLayout().IsValid() || !Hud->GetMinimapLayout().Contains(Screen))
	{
		return false;
	}
	OutWorld = Hud->GetMinimapLayout().ScreenToWorld(Screen);
	if (const UMilMinimapSubsystem* Minimap = GetWorld()->GetSubsystem<UMilMinimapSubsystem>())
	{
		OutWorld.Z = Minimap->GetGroundZ(FVector2D(OutWorld));
	}
	return true;
}

void AMilPlayerController::OnSelectStarted(const FInputActionValue& Value)
{
	float MouseX, MouseY;
	FVector MapPoint;
	// Lagekarte (ST-M6) liegt ueber allem: der Klick gehoert ihr
	if (GetMousePosition(MouseX, MouseY) && HandleSituationMapClick(FVector2D(MouseX, MouseY)))
	{
		return;
	}
	if (GetMousePosition(MouseX, MouseY) && GetMinimapWorldAt(FVector2D(MouseX, MouseY), MapPoint))
	{
		// Minimap: Kamera an den Ort, keine Auswahl
		bMinimapDrag = true;
		if (AMilRtsCameraPawn* Camera = GetCameraPawn())
		{
			Camera->FocusOn(MapPoint);
		}
		return;
	}
	if (GetMousePosition(MouseX, MouseY))
	{
		bSelectPressed = true;
		SelectStartPosition = FVector2D(MouseX, MouseY);
	}
}

void AMilPlayerController::OnSelectCompleted(const FInputActionValue& Value)
{
	bMinimapDrag = false;
	// Planungsgrafik auf der Lagekarte losgelassen (ST-M7)
	if (SituationDragMeasure != 0)
	{
		SituationDragMeasure = 0;
		SetCommandFeedback(TEXT("Grafik verschoben"));
		return;
	}
	if (!bSelectPressed)
	{
		return; // abgebrochen (Escape) oder ausserhalb des Viewports begonnen
	}
	bSelectPressed = false;

	float MouseX, MouseY;
	const FVector2D End = GetMousePosition(MouseX, MouseY) ? FVector2D(MouseX, MouseY) : SelectStartPosition;
	const EMilSelectionMode Mode = GetSelectionModeFromModifiers();
	if (ArmedCommand == MilSimTags::Command_FireSupport && !MilSim::Selection::IsDragSelection(SelectStartPosition, End, DragSelectThresholdPixels))
	{
		// Steilfeuer scharf (K-M6, FU-M1): Klick auf einen eigenen Moerser bzw. ein Geschuetz waehlt die Waffe statt der Auswahl
		const FMilUnitId ClickedUnit = SelectionComponent->TraceUnitAt(SelectStartPosition);
		const FMilVehicleId ClickedVehicle = SelectionComponent->TraceVehicleAt(SelectStartPosition);
		TArray<UMilCombatSubsystem::FFireSupportStatus> All;
		if (const UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>())
		{
			Combat->GetAllFireSupport(SelectionComponent->GetPlayerFaction(), All);
		}
		for (const UMilCombatSubsystem::FFireSupportStatus& Line : All)
		{
			if ((Line.Unit.IsValid() && Line.Unit == ClickedUnit) || (Line.Vehicle.IsValid() && Line.Vehicle == ClickedVehicle))
			{
				SelectFireSupport(Line.Unit, Line.Vehicle);
				return;
			}
		}
	}
	if (MilSim::Selection::IsDragSelection(SelectStartPosition, End, DragSelectThresholdPixels))
	{
		SelectionComponent->SelectInScreenRect(SelectStartPosition, End, Mode);
	}
	else
	{
		// Doppelklick auf dieselbe Einheit bzw. dasselbe Fahrzeug: vergleichbare Einheiten/Fahrzeuge (P4-M2, P5-M2)
		float UnitDistance = TNumericLimits<float>::Max();
		float VehicleDistance = TNumericLimits<float>::Max();
		FMilUnitId Clicked = SelectionComponent->TraceUnitAt(SelectStartPosition, &UnitDistance);
		const FMilVehicleId ClickedVehicle = SelectionComponent->TraceVehicleAt(SelectStartPosition, &VehicleDistance);
		const bool bVehicleInFront = ClickedVehicle.IsValid() && (!Clicked.IsValid() || VehicleDistance < UnitDistance);
		if (bVehicleInFront)
		{
			Clicked = FMilUnitId();
		}
		if (bVehicleInFront && UnitDoubleClick.Register(static_cast<int32>(HashCombine(GetTypeHash(ClickedVehicle), 0x5EEDu)), GetWorld()->GetRealTimeSeconds(), UnitDoubleClickSeconds))
		{
			SelectionComponent->SelectComparableVehicles(ClickedVehicle, Mode);
		}
		else if (Clicked.IsValid() && UnitDoubleClick.Register(static_cast<int32>(GetTypeHash(Clicked)), GetWorld()->GetRealTimeSeconds(), UnitDoubleClickSeconds))
		{
			SelectionComponent->SelectComparable(Clicked, Mode);
		}
		else
		{
			if (!Clicked.IsValid() && !bVehicleInFront)
			{
				UnitDoubleClick.Reset();
			}
			SelectionComponent->SelectAtScreenPosition(SelectStartPosition, Mode);
		}
	}
}

// --- Lagekarte (Kapitel ST, ST-M6) ---

AMilHUD* AMilPlayerController::GetMilHUD() const
{
	return Cast<AMilHUD>(GetHUD());
}

bool AMilPlayerController::IsSituationMapOpen() const
{
	const AMilHUD* Hud = Cast<AMilHUD>(GetHUD());
	return Hud && Hud->bSituationMapOpen;
}

void AMilPlayerController::ToggleSituationMap()
{
	if (UMilSoundSubsystem* Sound = GetWorld() ? GetWorld()->GetSubsystem<UMilSoundSubsystem>() : nullptr)
	{
		Sound->PlayUI(EMilUISound::Map);
	}
	AMilHUD* Hud = GetMilHUD();
	if (!Hud)
	{
		return;
	}
	Hud->bSituationMapOpen = !Hud->bSituationMapOpen;
	if (Hud->bSituationMapOpen)
	{
		// Beim Oeffnen auf den Kameraausschnitt zeigen, damit der Spieler sich wiederfindet
		if (const APawn* Camera = GetPawn())
		{
			Hud->SituationView.Center = FVector2D(Camera->GetActorLocation());
		}
		SituationDoubleClick.Reset();
		SetCommandFeedback(FString::Printf(TEXT("Lagekarte: Ebene %s"),
			MilSim::SituationMap::LevelName(Hud->SituationLevel)));
	}
	else
	{
		SetCommandFeedback(TEXT("Lagekarte geschlossen"));
	}
}

bool AMilPlayerController::SituationMapZoom(float Steps)
{
	AMilHUD* Hud = GetMilHUD();
	if (!Hud || !Hud->bSituationMapOpen)
	{
		return false;
	}
	const UMilMinimapSubsystem* Minimap = GetWorld()->GetSubsystem<UMilMinimapSubsystem>();
	float MouseX = 0.f, MouseY = 0.f;
	GetMousePosition(MouseX, MouseY);
	if (Minimap)
	{
		MilSim::SituationMap::ZoomAt(Hud->SituationView, const_cast<UMilMinimapSubsystem*>(Minimap)->GetWorldBounds(),
			Hud->GetSituationLayout(), FVector2D(MouseX, MouseY), Steps > 0.f ? 1.f : -1.f);
	}
	return true;
}

bool AMilPlayerController::SituationMapPan(const FVector2D& Axis)
{
	AMilHUD* Hud = GetMilHUD();
	if (!Hud || !Hud->bSituationMapOpen)
	{
		return false;
	}
	if (UMilMinimapSubsystem* Minimap = GetWorld()->GetSubsystem<UMilMinimapSubsystem>())
	{
		// Anteil des sichtbaren Ausschnitts je Sekunde (unabhaengig von der Bildrate)
		const float Speed = 0.8f * GetWorld()->GetDeltaSeconds();
		Hud->SituationView.Pan(Minimap->GetWorldBounds(), Axis * Speed);
	}
	return true;
}

bool AMilPlayerController::HandleSituationMapClick(const FVector2D& Screen)
{
	AMilHUD* Hud = GetMilHUD();
	if (!Hud || !Hud->bSituationMapOpen || !SelectionComponent)
	{
		return false;
	}
	const MilSim::Minimap::FLayout& Layout = Hud->GetSituationLayout();
	if (!Layout.IsValid() || !Layout.Contains(Screen))
	{
		return true;	// Klick neben der Karte: nichts tun, aber nicht in die 3D-Auswahl fallen
	}
	// Zeichnen, Loeschen, Ziehen (ST-M7) gehen vor der Auswahl
	if (HandleSituationTool(Screen, Layout.ScreenToWorld(Screen)))
	{
		return true;
	}
	const TConstArrayView<FMilSymbol> Symbols = Hud->GetSituationSymbols();
	TArray<FVector> Locations;
	Locations.Reserve(Symbols.Num());
	const FGameplayTag PlayerFaction = SelectionComponent->GetPlayerFaction();
	TArray<int32> Own;		// nur eigene Verbaende sind waehlbar
	for (int32 Index = 0; Index < Symbols.Num(); ++Index)
	{
		if (Symbols[Index].Faction == PlayerFaction)
		{
			Own.Add(Index);
			Locations.Add(Symbols[Index].Location);
		}
	}
	const int32 Hit = MilSim::SituationMap::FindSymbolAt(Layout, Locations, Screen, 28.f);
	if (Hit == INDEX_NONE)
	{
		return true;
	}
	const FMilSymbol& Symbol = Symbols[Own[Hit]];
	SelectionComponent->SelectOrganization(Symbol.Org, GetSelectionModeFromModifiers());
	// Doppelklick auf dasselbe Zeichen: Kamera springt dorthin (die Karte bleibt offen)
	if (SituationDoubleClick.Register(Own[Hit], GetWorld()->GetTimeSeconds(), UnitDoubleClickSeconds))
	{
		if (AMilRtsCameraPawn* Camera = GetCameraPawn())
		{
			Camera->FocusOn(Symbol.Location);
		}
		SetCommandFeedback(TEXT("Kamera springt zum Verband"));
	}
	return true;
}

// --- Planungsgrafik auf der Lagekarte (Kapitel ST, ST-M7) ---

// Art des Fuehrungsmittels zum Werkzeug (dateilokal: der Header kennt EMilControlMeasureType nicht)
static EMilControlMeasureType MeasureTypeOf(AMilPlayerController::ESituationTool Tool)
{
	using ESituationTool = AMilPlayerController::ESituationTool;
	switch (Tool)
	{
	case ESituationTool::MainAttack:	return EMilControlMeasureType::MainAttack;
	case ESituationTool::Defence:		return EMilControlMeasureType::DefenceLine;
	case ESituationTool::Assembly:		return EMilControlMeasureType::Assembly;
	case ESituationTool::PhaseLine:		return EMilControlMeasureType::PhaseLine;
	default:							return EMilControlMeasureType::AttackArrow;
	}
}

void AMilPlayerController::SetSituationTool(ESituationTool Tool)
{
	SituationTool = Tool;
	SituationDrawPoints.Reset();
	switch (Tool)
	{
	case ESituationTool::None:		SetCommandFeedback(TEXT("Lagekarte: Auswahl (Zeichen waehlen, Grafik ziehen)")); break;
	case ESituationTool::Arrow:		SetCommandFeedback(TEXT("Lagekarte: Angriffspfeil zeichnen")); break;
	case ESituationTool::MainAttack:	SetCommandFeedback(TEXT("Lagekarte: Hauptstoss zeichnen (breiter Pfeil)")); break;
	case ESituationTool::Defence:	SetCommandFeedback(TEXT("Lagekarte: Stellung zeichnen (Zinnen nach vorn)")); break;
	case ESituationTool::Assembly:	SetCommandFeedback(TEXT("Lagekarte: Verfuegungsraum zeichnen")); break;
	case ESituationTool::PhaseLine:	SetCommandFeedback(TEXT("Lagekarte: Phasenlinie zeichnen")); break;
	case ESituationTool::Delete:	SetCommandFeedback(TEXT("Lagekarte: Grafik loeschen (Klick auf das Zeichen)")); break;
	}
}

bool AMilPlayerController::FinishSituationDrawing()
{
	UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>();
	if (!Measures || SituationTool == ESituationTool::None || SituationTool == ESituationTool::Delete)
	{
		return false;
	}
	const EMilControlMeasureType Type = MeasureTypeOf(SituationTool);
	if (SituationDrawPoints.Num() < MilSim::ControlMeasures::RequiredPoints(Type))
	{
		return false;
	}
	const int32 Id = Measures->Add(Type, SelectionComponent->GetPlayerFaction(), SituationDrawPoints);
	SituationDrawPoints.Reset();
	if (Id == 0)
	{
		return false;
	}
	const FMilControlMeasure* Added = Measures->Find(Id);
	SetCommandFeedback(Added ? FString::Printf(TEXT("%s gezeichnet"), *Added->Name) : TEXT("Grafik gezeichnet"));
	return true;
}

bool AMilPlayerController::HandleSituationTool(const FVector2D& Screen, const FVector& World)
{
	UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>();
	if (!Measures || !SelectionComponent)
	{
		return false;
	}
	const FGameplayTag Faction = SelectionComponent->GetPlayerFaction();
	const FVector2D Point(World);

	// Loeschen: das naechste eigene Zeichen in Reichweite
	if (SituationTool == ESituationTool::Delete)
	{
		const int32 Id = Measures->FindNearest(Point, Faction, 20000.f);
		if (const FMilControlMeasure* Measure = Measures->Find(Id))
		{
			const FString Name = Measure->Name;
			Measures->Remove(Id);
			SetCommandFeedback(FString::Printf(TEXT("%s geloescht"), *Name));
		}
		else
		{
			SetCommandFeedback(TEXT("Dort ist keine Grafik"));
		}
		return true;
	}

	// Zeichnen: Punkt setzen. Mit Shift bleibt der Zug offen (Zwischenpunkte fuer Pfeile und Stellungen),
	// sonst wird mit dem letzten noetigen Punkt abgeschlossen.
	if (SituationTool != ESituationTool::None)
	{
		SituationDrawPoints.Add(Point);
		const EMilControlMeasureType Type = MeasureTypeOf(SituationTool);
		const int32 Needed = MilSim::ControlMeasures::RequiredPoints(Type);
		const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		if (SituationDrawPoints.Num() >= Needed && !bShift)
		{
			FinishSituationDrawing();
		}
		else
		{
			SetCommandFeedback(FString::Printf(TEXT("%d Punkt(e) gesetzt - Eingabetaste schliesst ab"),
				SituationDrawPoints.Num()));
		}
		return true;
	}

	// Ohne Werkzeug: eine eigene Planungsgrafik unter dem Zeiger wird gezogen (ST-M7)
	const int32 Id = Measures->FindNearest(Point, Faction, 8000.f);
	if (const FMilControlMeasure* Measure = Measures->Find(Id); Measure && MilSim::ControlMeasures::IsPlanningGraphic(Measure->Type))
	{
		SituationDragMeasure = Id;
		SituationDragLast = Point;
		return true;
	}
	return false;	// nichts getroffen: der Klick waehlt ein Zeichen
}

// --- "Ausfuehren": aus der Planungsgrafik wird ein Auftrag (Kapitel ST, ST-M8) ---

bool AMilPlayerController::ExecuteSituationPlan()
{
	UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>();
	UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>();
	if (!Measures || !Commands || !SelectionComponent)
	{
		return false;
	}
	if (SelectionComponent->GetSelection().IsEmpty())
	{
		SetCommandFeedback(TEXT("Erst einen Verband waehlen, dann ausfuehren"));
		return false;
	}
	FVector Centroid;
	if (!SelectionComponent->GetSelectionCentroid(Centroid))
	{
		return false;
	}
	const FVector2D At(Centroid);
	const FGameplayTag Faction = SelectionComponent->GetPlayerFaction();

	// Die naechste eigene Grafik: bei Pfeilen zaehlt der Anfang (der Pfeil soll beim Verband beginnen),
	// bei Stellung und Raum der Abstand zur Linie bzw. zum Rand.
	const FMilControlMeasure* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (const FMilControlMeasure& Measure : Measures->GetAll())
	{
		if (Measure.Faction != Faction)
		{
			continue;
		}
		const bool bArrow = Measure.Type == EMilControlMeasureType::AttackArrow
			|| Measure.Type == EMilControlMeasureType::MainAttack;
		if (!bArrow && Measure.Type != EMilControlMeasureType::DefenceLine
			&& Measure.Type != EMilControlMeasureType::Assembly)
		{
			continue;	// Streifen, Phasenlinien und Ziele sind Planung der Fuehrung, kein Auftrag
		}
		const float Distance = bArrow
			? static_cast<float>(FVector2D::Distance(Measure.Points[0], At))
			: MilSim::ControlMeasures::Distance(Measure, At);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = &Measure;
		}
	}
	if (!Best || BestDistance > SituationPlanRange)
	{
		SetCommandFeedback(TEXT("Keine Grafik bei der Auswahl - Pfeil beim Verband beginnen"));
		return false;
	}

	FMilCommandRequest Request;
	Request.IssuerFaction = Faction;
	Request.Units = SelectionComponent->GetSelection().GetUnits();
	Request.Options.MarchType = MarchType;
	FString What;
	switch (Best->Type)
	{
	// Der Angriff auf eine Achse ist ein Marschbefehl mit Angriffsart (UT-M3): MilSim.Command.Attack
	// braucht eine erkannte Zieleinheit, hier ist das Ziel aber ein Ort. Die Angriffsart traegt der Auftrag
	// weiter und bestimmt Tempo, Gefechtsbreite und was am Ziel folgt.
	case EMilControlMeasureType::AttackArrow:
		Request.CommandType = MilSimTags::Command_Move;
		Request.TargetLocation = FVector(Best->Points.Last(), Centroid.Z);
		Request.Options.AttackVariant = EMilAttackVariant::Direct;
		What = TEXT("Angriff entlang der Achse");
		break;
	case EMilControlMeasureType::MainAttack:
		Request.CommandType = MilSimTags::Command_Move;
		Request.TargetLocation = FVector(Best->Points.Last(), Centroid.Z);
		// Verstaerkter Angriff: Kraefte zusammengefasst, schmale Front (UT-M3)
		Request.Options.AttackVariant = EMilAttackVariant::Focused;
		What = TEXT("Angriff mit Schwerpunkt");
		break;
	case EMilControlMeasureType::DefenceLine:
		Request.CommandType = MilSimTags::Command_Defend;
		Request.TargetLocation = FVector(MilSim::ControlMeasures::Center(*Best), Centroid.Z);
		Request.Options.DefenceVariant = EMilDefenceVariant::Hold;
		What = TEXT("Stellung halten");
		break;
	default:
		Request.CommandType = MilSimTags::Command_Move;
		Request.TargetLocation = FVector(Best->Points[0], Centroid.Z);
		What = TEXT("Verlegen in den Raum");
		break;
	}
	const FMilCommandResult Result = Commands->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted()
		? FString::Printf(TEXT("%s: %s, %d Einheiten"), *Best->Name, *What, Result.NumUnits)
		: FString::Printf(TEXT("%s nicht ausfuehrbar"), *Best->Name));
	return Result.IsAccepted();
}

void AMilPlayerController::OnSelectParentLevel(const FInputActionValue& Value)
{
	// Lagekarte (ST-M6): Bild auf waehlt die naechsthoehere Ebene der Zeichen
	if (AMilHUD* Hud = GetMilHUD())
	{
		if (Hud->bSituationMapOpen)
		{
			Hud->SituationLevel = MilSim::SituationMap::StepLevel(Hud->SituationLevel, 1);
			return;
		}
	}
	SelectionComponent->SelectParentLevel();
}

void AMilPlayerController::OnSelectChildLevel(const FInputActionValue& Value)
{
	// Lagekarte (ST-M6): Bild ab waehlt die naechstniedrigere Ebene der Zeichen
	if (AMilHUD* Hud = GetMilHUD())
	{
		if (Hud->bSituationMapOpen)
		{
			Hud->SituationLevel = MilSim::SituationMap::StepLevel(Hud->SituationLevel, -1);
			return;
		}
	}
	SelectionComponent->SelectChildLevel();
}

void AMilPlayerController::CancelArmedCommand()
{
	ClearArmedCommand();
	DrawPoints.Reset();
	bPreviewHasLast = false;
	SetCommandFeedback(TEXT("Befehl abgebrochen"));
}

void AMilPlayerController::OnCancel(const FInputActionValue& Value)
{
	// Esc bzw. Ruecktaste: offene Lagekarte schliessen, scharf geschalteten Befehl (z. B. Bauvorschau)
	// abbrechen, laufenden Auswahlrahmen abbrechen, sonst Auswahl aufheben
	if (IsSituationMapOpen() && (!SituationDrawPoints.IsEmpty() || SituationTool != ESituationTool::None))
	{
		// Erst das laufende Zeichen bzw. das Werkzeug zuruecklegen, dann schliesst Esc die Karte
		SituationDrawPoints.Reset();
		SetSituationTool(ESituationTool::None);
	}
	else if (IsSituationMapOpen())
	{
		ToggleSituationMap();
	}
	else if (ArmedCommand.IsValid())
	{
		CancelArmedCommand();
	}
	else if (bSelectPressed)
	{
		bSelectPressed = false;
	}
	else
	{
		SelectionComponent->ClearSelection();
	}
}

void AMilPlayerController::OnFocusSelection(const FInputActionValue& Value)
{
	FocusCameraOnSelection();
}

void AMilPlayerController::OnControlGroup(int32 Index)
{
	// Lagekarte (ST-M7): die Zifferntasten waehlen das Zeichenwerkzeug statt eine Kontrollgruppe
	if (IsSituationMapOpen())
	{
		switch (Index)
		{
		case 0: SetSituationTool(ESituationTool::None); return;
		case 1: SetSituationTool(ESituationTool::Arrow); return;
		case 2: SetSituationTool(ESituationTool::MainAttack); return;
		case 3: SetSituationTool(ESituationTool::Defence); return;
		case 4: SetSituationTool(ESituationTool::Assembly); return;
		case 5: SetSituationTool(ESituationTool::PhaseLine); return;
		case 9: SetSituationTool(ESituationTool::Delete); return;
		default: return;
		}
	}
	const bool bCtrl = IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl);
	const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);

	if (bCtrl)
	{
		SelectionComponent->AssignControlGroup(Index);
		ControlGroupDoubleTap.Reset();
		return;
	}
	if (bShift)
	{
		SelectionComponent->AddSelectionToControlGroup(Index);
		ControlGroupDoubleTap.Reset();
		return;
	}

	const bool bDoubleTap = ControlGroupDoubleTap.Register(Index, GetWorld()->GetRealTimeSeconds(), ControlGroupDoubleTapSeconds);
	if (SelectionComponent->RecallControlGroup(Index, EMilSelectionMode::Replace) && bDoubleTap)
	{
		FocusCameraOnSelection();
	}
}

bool AMilPlayerController::PlaceCameraForScenario()
{
	AMilRtsCameraPawn* CameraPawn = GetCameraPawn();
	const UMilScenarioSubsystem* Scenario = GetWorld() ? GetWorld()->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
	if (!CameraPawn || !Scenario || !Scenario->IsBuilt())
	{
		return false;
	}
	// Erzeugte Welt: Bewegungsbereich der Kamera auf die ganze Karte (das Navmesh-Volumen der Grundkarte ist kleiner)
	if (const UMilWorldSubsystem* WorldSystem = GetWorld()->GetSubsystem<UMilWorldSubsystem>(); WorldSystem && WorldSystem->HasRelief())
	{
		const UMilWorldDescription* Description = WorldSystem->GetDescription();
		CameraPawn->ExpandMovementBounds(FBox2D(Description->OriginCm(), Description->OriginCm() + Description->HeightField.SizeCm()));
	}
	// Eigene Seite: die der Spielerfraktion in der Aufstellung (sonst Blau = Seite 0)
	const FGameplayTag Own = SelectionComponent ? SelectionComponent->GetPlayerFaction() : FGameplayTag();
	const int32 Side = Scenario->GetSetup().Sides.IsValidIndex(1) && Own.IsValid() && Scenario->GetSetup().Sides[1].Faction == Own ? 1 : 0;
	const FMilDeploymentZone* OwnZone = Scenario->FindZone(Side);
	const FMilDeploymentZone* EnemyZone = Scenario->FindZone(1 - Side);
	// Mitte: Schwerpunkt der eigenen Soldaten; Ausdehnung: weitester Soldat
	FVector Centre = OwnZone ? FVector(OwnZone->Center.X, OwnZone->Center.Y, 0.f) : CameraPawn->GetActorLocation();
	double Spread = OwnZone ? FMath::Max(OwnZone->HalfExtent.X, OwnZone->HalfExtent.Y) : 5000.0;
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilUnitSubsystem* UnitSystem = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (Orgs && UnitSystem)
	{
		TArray<FMilUnitId> Units;
		for (const FMilOrgId Org : Scenario->GetSideOrgs(Side))
		{
			Orgs->GetModel().CollectUnitsRecursive(Org, Units);
		}
		FVector Centroid;
		if (!Units.IsEmpty() && UnitSystem->GetStore().ComputeCentroid(Units, Centroid))
		{
			Centre = Centroid;
			Spread = 0.0;
			for (const FMilUnitId Unit : Units)
			{
				if (const FMilUnitTransform* Transform = UnitSystem->GetStore().FindTransform(Unit))
				{
					Spread = FMath::Max(Spread, FVector::Dist2D(Transform->Location, Centroid));
				}
			}
		}
	}
	// Blick zum Feind: zum gegnerischen Raum, sonst Blickrichtung des eigenen Raums
	float Yaw = OwnZone ? OwnZone->FacingYaw : CameraPawn->GetActorRotation().Yaw;
	if (EnemyZone)
	{
		const FVector2D ToEnemy = EnemyZone->Center - FVector2D(Centre);
		Yaw = ToEnemy.IsNearlyZero() ? Yaw : static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ToEnemy.Y, ToEnemy.X)));
	}
	CameraPawn->FocusOn(Centre);
	CameraPawn->SetViewAngles(Yaw, CameraPawn->GetDefaultPitch());
	// Zoom: die eigenen Kraefte ganz im Bild (Armlaenge etwa das Dreifache der Ausdehnung, mindestens 80 m)
	CameraPawn->SetZoomDistance(static_cast<float>(FMath::Clamp(Spread * 3.0, 8000.0, static_cast<double>(CameraPawn->GetMaxArmLength()))));
	UE_LOG(LogMilSim, Log, TEXT("Kamera zum Gefechtsbeginn: Seite %d, ueber %s, Blick %.0f Grad, Ausdehnung %.0f m"), Side,
		*Centre.ToCompactString(), Yaw, Spread / 100.0);
	return true;
}

void AMilPlayerController::FocusCameraAt(const FVector& Location)
{
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->FocusOn(Location);
	}
}

void AMilPlayerController::FocusCameraOnSelection()
{
	FVector Centroid;
	AMilRtsCameraPawn* CameraPawn = GetCameraPawn();
	if (CameraPawn && SelectionComponent->GetSelectionCentroid(Centroid))
	{
		CameraPawn->FocusOn(Centroid);
	}
}

bool AMilPlayerController::ResolveCursorContext(FMilContextResult& OutResult, FMilUnitId& OutUnit, FVector& OutLocation) const
{
	FMilContextInput Input;
	bool bTrenchTarget = false;
	bool bEnemyTrench = false;
	Input.bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	Input.bCtrl = IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl);
	Input.bAlt = IsInputKeyDown(EKeys::LeftAlt) || IsInputKeyDown(EKeys::RightAlt);

	OutUnit = FMilUnitId();
	float MouseX, MouseY;
	if (!GetMousePosition(MouseX, MouseY))
	{
		OutResult = MilSim::Context::Resolve(Input);
		return false;
	}
	float UnitDistance = TNumericLimits<float>::Max();
	float VehicleDistance = TNumericLimits<float>::Max();
	// Mauszeiger ueber der Minimap: Kartenort als Bodenziel (Bewegen, Feueranforderung usw.)
	FVector MapPoint;
	if (GetMinimapWorldAt(FVector2D(MouseX, MouseY), MapPoint))
	{
		ContextVehicle = FMilVehicleId();
		CursorEnemyVehicle = FMilVehicleId();
		Input.Target = EMilContextTarget::Ground;
		OutLocation = MapPoint;
		OutResult = MilSim::Context::Resolve(Input);
		return OutResult.bValid;
	}
	const FMilUnitId Under = SelectionComponent->TraceUnitAt(FVector2D(MouseX, MouseY), &UnitDistance);
	const FMilVehicleId VehicleUnder = SelectionComponent->TraceVehicleAt(FVector2D(MouseX, MouseY), &VehicleDistance);
	const FMilUnitStore& Store = GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	const FMilUnitIdentity* Identity = Store.FindIdentity(Under);
	ContextVehicle = FMilVehicleId();
	CursorEnemyVehicle = FMilVehicleId();
	if (VehicleUnder.IsValid() && (!Identity || VehicleDistance < UnitDistance))
	{
		const FMilVehicleStore& UnderStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const FMilVehicleIdentity* UnderIdentity = UnderStore.FindIdentity(VehicleUnder);
		const int32 UnderIndex = UnderStore.IndexOf(VehicleUnder);
		if (UnderIdentity && UnderIdentity->Faction != SelectionComponent->GetPlayerFaction())
		{
			CursorEnemyVehicle = VehicleUnder;
			// Gegnerisches Fahrzeug ist ein Ziel wie ein gegnerischer Soldat (Feuer, Angreifen, Niederhalten);
			// ein zerstoertes Wrack nicht mehr.
			if (UnderIndex != INDEX_NONE && !UnderStore.GetStates()[UnderIndex].bDestroyed)
			{
				Input.Target = EMilContextTarget::EnemyVehicle;
				ContextVehicle = VehicleUnder;
				OutLocation = UnderStore.GetTransforms()[UnderIndex].Location;
				OutResult = MilSim::Context::Resolve(Input);
				return OutResult.bValid;
			}
		}
		// Eigenes Fahrzeug (P5-M3): Einsteigen
		const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const FMilVehicleIdentity* VehicleIdentity = VStore.FindIdentity(VehicleUnder);
		if (VehicleIdentity && VehicleIdentity->Faction == SelectionComponent->GetPlayerFaction())
		{
			Input.Target = EMilContextTarget::OwnVehicle;
			ContextVehicle = VehicleUnder;
			OutLocation = VStore.FindTransform(VehicleUnder)->Location;
			OutResult = MilSim::Context::Resolve(Input);
			return OutResult.bValid;
		}
	}
	FHitResult Hit;
	// Boden unter dem Mauszeiger (WorldStatic: Einheiten-Darstellungen blockieren nur Visibility)
	const bool bGround = GetHitResultAtScreenPosition(FVector2D(MouseX, MouseY), ECC_WorldStatic, false, Hit);
	if (Identity && Identity->Faction != SelectionComponent->GetPlayerFaction() && Store.CanAct(Under))
	{
		Input.Target = EMilContextTarget::Enemy;
		OutUnit = Under;
		OutLocation = Store.FindTransform(Under)->Location;
	}
	else if (Identity)
	{
		Input.Target = EMilContextTarget::Friendly;
		OutUnit = Under; // eigene Einheit unter dem Mauszeiger (Versorgen, P6-M4); Bewegen nutzt nur den Ort
		OutLocation = Store.FindTransform(Under)->Location;
	}
	else if (bGround)
	{
		Input.Target = EMilContextTarget::Ground;
		OutLocation = Hit.ImpactPoint;
		// Liegt der Punkt in einem Gebaeude, ist es ein Gebaeudeziel - aber nur, wenn ueberhaupt Soldaten zu
		// Fuss ausgewaehlt sind. Ein Panzer kann kein Haus besetzen, fuer ihn bleibt es ein Bodenziel.
		if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
		{
			bool bAnyOnFoot = false;
			if (const UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>())
			{
				for (const FMilUnitId Unit : SelectionComponent->GetSelection().GetUnits())
				{
					const int32 Index = Store.IndexOf(Unit);
					if (Index != INDEX_NONE && Store.CanAct(Unit) && !Crew->IsInVehicle(Index))
					{
						bAnyOnFoot = true;
						break;
					}
				}
			}
			const int32 Occupiable = bAnyOnFoot ? Engineering->FindOccupiableAt(Hit.ImpactPoint) : INDEX_NONE;
			if (Occupiable != INDEX_NONE)	// FW-M5: auch eingegrabene Bauwerke; GK-M1: auch Graeben
			{
				Input.Target = EMilContextTarget::Building;
				bTrenchTarget = Engineering->IsTrenchLinePiece(Occupiable);
				bEnemyTrench = bTrenchTarget && Engineering->IsEnemyTrench(Occupiable, Hit.ImpactPoint, SelectionComponent->GetPlayerFaction());
			}
		}
	}
	OutResult = MilSim::Context::Resolve(Input);
	if (bTrenchTarget && OutResult.CommandType == MilSimTags::Command_Occupy)
	{
		OutResult.DisplayName = bEnemyTrench ? TEXT("Graben stuermen") : TEXT("Graben besetzen");	// GK-M1, GK-M3
	}
	return OutResult.bValid;
}

void AMilPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	// Gefechtsbeginn: Kamera ueber die eigenen Kraefte (einmal, sobald Gefecht und Kamera stehen)
	if (!bCameraPlacedForScenario && IsLocalController())
	{
		bCameraPlacedForScenario = PlaceCameraForScenario();
	}
	// Siegbedingung entschieden (F1-M5): Ergebnisbildschirm einmal zeigen
	if (!bResultShown && IsLocalController())
	{
		if (const UMilScenarioSubsystem* Scenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>(); Scenario && Scenario->IsDecided())
		{
			bResultShown = true;
			ShowPauseMenu(true);
		}
	}
	// Planungsgrafik auf der Lagekarte ziehen (ST-M7)
	if (SituationDragMeasure != 0)
	{
		const AMilHUD* Hud = Cast<AMilHUD>(GetHUD());
		UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>();
		float MouseX = 0.f, MouseY = 0.f;
		if (Hud && Measures && Hud->GetSituationLayout().IsValid() && GetMousePosition(MouseX, MouseY))
		{
			const FVector2D Now(Hud->GetSituationLayout().ScreenToWorld(FVector2D(MouseX, MouseY)));
			Measures->Move(SituationDragMeasure, Now - SituationDragLast);
			SituationDragLast = Now;
		}
	}
	if (bMinimapDrag)
	{
		float MouseX, MouseY;
		FVector MapPoint;
		if (GetMousePosition(MouseX, MouseY) && GetMinimapWorldAt(FVector2D(MouseX, MouseY), MapPoint))
		{
			if (AMilRtsCameraPawn* Camera = GetCameraPawn())
			{
				Camera->FocusOn(MapPoint);
			}
		}
	}
	// Aufstellungsphase (F1-M6): Die Leiste muss im Takt nachgezogen werden - das Szenario wird erst nach BeginPlay
	// des Controllers aufgebaut (AMilGameMode::StartPlay), die Phase beginnt also spaeter als dieser Controller.
	UpdatePlacementBar();
	UpdateContextPreview();
	UpdateBuildPreview();
	// Steuerungsmittel (D-M1): Linie vom ersten Punkt zum Mauszeiger (Platzhalter)
	if (ArmedCommand == MilSimTags::Command_DrawMeasure && DrawPoints.Num() == 1)
	{
		FMilContextResult Context;
		FMilUnitId Unit;
		FVector Cursor;
		if (ResolveCursorContext(Context, Unit, Cursor))
		{
			DrawDebugLine(GetWorld(), FVector(DrawPoints[0], Cursor.Z + 80.f), Cursor + FVector(0.f, 0.f, 80.f), FColor::Orange, false, -1.f, 0, 40.f);
		}
	}
}

void AMilPlayerController::UpdateContextPreview()
{
	ContextPreview.Reset();
	// Kapitel BR: Ueber einer Bruecke stehen Art, Traglast und Zustand am Mauszeiger - auch ohne Auswahl
	FString BridgeHint;
	if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>(); Engineering && (Engineering->HasBridges(false) || Engineering->HasBridges(true)))
	{
		FHitResult Hit;
		if (GetHitResultUnderCursor(ECC_Visibility, false, Hit))
		{
			BridgeHint = Engineering->DescribeBridgeAt(Hit.ImpactPoint);
		}
	}
	ON_SCOPE_EXIT
	{
		if (!BridgeHint.IsEmpty())
		{
			ContextPreview = ContextPreview.IsEmpty() ? BridgeHint : ContextPreview + TEXT("  |  ") + BridgeHint;
		}
	};
	const TArray<FMilUnitId>& Selected = SelectionComponent->GetSelection().GetUnits();
	if (SelectionComponent->IsSelectionEmpty())
	{
		return;
	}
	FMilContextResult Context;
	FMilUnitId Unit;
	FVector Location;
	if (!ResolveCursorContext(Context, Unit, Location))
	{
		ContextPreview = TEXT("kein gueltiges Ziel");
		return;
	}
	// Abzweig (Benutzer 2026-12-01): beim Zeichnen eines Grabens nennen, wo er an einen vorhandenen anschliesst
	FString TrenchBranchHint;
	ON_SCOPE_EXIT
	{
		if (!TrenchBranchHint.IsEmpty())
		{
			ContextPreview = ContextPreview.IsEmpty() ? TrenchBranchHint : ContextPreview + TEXT("  |  ") + TrenchBranchHint;
		}
	};
	// GK-M5: Tunnel zeichnen - woran die Enden einrasten bzw. warum es nicht geht
	if (ArmedCommand == MilSimTags::Command_Build && bLineDrawing && LinePoints.Num() >= 1)
	{
		const UMilEngineeringSubsystem* Eng = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
		const UMilStructureDefinition* Def = Eng ? Eng->FindDefinition(ArmedTactic) : nullptr;
		if (Def && Eng->IsTrenchBranchLine(*Def))
		{
			FVector Start = LinePoints[0];
			FVector End = Location;
			const FVector TowardStart = LinePoints.Num() > 1 ? LinePoints[1] : Location;
			const bool bStart = Eng->SnapTrenchBranch(Start, TowardStart) != INDEX_NONE;
			const bool bEnd = FVector::Dist2D(Location, LinePoints.Last()) > 1.0 && Eng->SnapTrenchBranch(End, LinePoints.Last()) != INDEX_NONE;
			TrenchBranchHint = bStart && bEnd ? TEXT("Verbindungsgraben: Abzweig an beiden Enden")
				: bStart ? TEXT("Abzweig vom vorhandenen Graben") : bEnd ? TEXT("muendet als Abzweig in den Graben") : TEXT("");
		}
		if (Def && Def->bTunnel)
		{
			TArray<FVector> Points(LinePoints);
			Points.Add(Location);
			ContextPreview = FString::Printf(TEXT("Tunnel %s"), *Eng->DescribeTunnelLine(Points));
			return;
		}
	}
	if ((ArmedCommand == MilSimTags::Command_Build || ArmedCommand == MilSimTags::Command_LayMines) && bPreviewActive)
	{
		// FW-M4: eingerastet am Graben - Art nennen (Alt wechselt zwischen hinein und darueber)
		static const TCHAR* AttachTexts[] = { TEXT(""), TEXT(" - in den Graben (Alt: darueber)"), TEXT(" - ueber den Graben"),
			TEXT(" - vor den Graben, mit Verbindungsgraben"), TEXT(" - hinter den Graben, mit Verbindungsgraben") };
		const TCHAR* Attach = AttachTexts[FMath::Clamp(static_cast<int32>(PreviewAttach), 0, 4)];
		ContextPreview = GetArmedText() + Attach + (bPreviewValid ? FString(TEXT(" - Rechtsklick: bauen, Strg+Mausrad: drehen, Shift: weiter"))
			: FString::Printf(TEXT(" - ungueltig: %s"), *PreviewReason));
		return;
	}
	if (ArmedCommand.IsValid())
	{
		ContextPreview = GetArmedText() + TEXT(" (Rechtsklick: Ziel)");
		return;
	}
	if (Context.bUsesTargetVehicle && Context.CommandType != MilSimTags::Command_Mount)
	{
		// Gegnerisches Fahrzeug: Befehl und Zahl der eigenen Einheiten anzeigen
		ContextPreview = FString::Printf(TEXT("%s auf Fahrzeug (%d)"), Context.DisplayName,
			Selected.Num() + SelectionComponent->GetSelectedVehicles().Num());
		return;
	}
	if (Context.bUsesTargetVehicle)
	{
		int32 Count = 0;
		const EMilCommandRejectReason MountReason = GetWorld()->GetSubsystem<UMilCrewSubsystem>()->ValidateMount(Selected, ContextVehicle, Count);
		ContextPreview = MountReason == EMilCommandRejectReason::None ? FString::Printf(TEXT("%s (%d)"), Context.DisplayName, Count)
			: MountReason == EMilCommandRejectReason::NotOwnGroup ? FString::Printf(TEXT("%s: nicht die eigene Gruppe"), Context.DisplayName)
			: MountReason == EMilCommandRejectReason::NoSeat ? FString::Printf(TEXT("%s: kein freier Sitz"), Context.DisplayName)
			: FString::Printf(TEXT("%s: nicht moeglich"), Context.DisplayName);
		return;
	}
	// Ausfuehrbarkeit wie bei der Annahme pruefen (gleiche Regel wie SubmitRequest)
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = Context.CommandType;
	Request.Units = Selected;
	Request.Vehicles = SelectionComponent->GetSelectedVehicles();
	Request.TargetLocation = Location;
	Request.TargetUnit = Unit;
	TArray<FMilUnitId> Valid;
	const EMilCommandRejectReason Reason = MilSim::Commands::Validate(Request, GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore(), Valid);
	const int32 Water = Context.bUsesTargetUnit ? 0 : ClassifyWaterTarget(Location);
	if (Water == 1)
	{
		ContextPreview = FString::Printf(TEXT("%s: Ziel im Wasser (nicht erreichbar)"), Context.DisplayName);
		return;
	}
	ContextPreview = Reason == EMilCommandRejectReason::None
		? FString::Printf(TEXT("%s (%d)%s"), Context.DisplayName, Valid.Num(), Water == 2 ? TEXT(" - Boot legt am Ufer an") : TEXT(""))
		: FString::Printf(TEXT("%s: nicht ausfuehrbar (%s)"), Context.DisplayName,
			Reason == EMilCommandRejectReason::NoUnits ? TEXT("keine eigenen Einheiten") : LexToString(Reason));
}

void AMilPlayerController::OnCommand(const FInputActionValue& Value)
{
	// Lagekarte (ST-M6): auf der Karte wird geplant, nicht befohlen. Aus der Planung wird erst mit dem Knopf
	// "ausfuehren" ein Auftrag (ST-M8) - sonst waere die Karte eine Befehlsleiste, und ein Rechtsklick wuerde
	// die Einheiten auf einen Punkt im Gelaende **hinter** der Karte schicken.
	if (IsSituationMapOpen())
	{
		return;
	}
	if (SelectionComponent->IsSelectionEmpty() && !ArmedCommand.IsValid())
	{
		bCommandCameraRotate = true;	// rechte Taste gedrueckt halten und ziehen dreht die Kamera
		return;
	}
	const bool bPanelArmed = ArmedCommand == MilSimTags::Command_FireSupport || ArmedCommand == MilSimTags::Command_AirStrike;	// FU-M1: ohne Auswahl
	if (SelectionComponent->IsSelectionEmpty() && ArmedCommand != MilSimTags::Command_DrawMeasure && ArmedCommand != MilSimTags::Command_DeleteMeasure && !bPanelArmed)
	{
		return;
	}
	FMilContextResult Context;
	FMilUnitId Unit;
	FVector Location;
	if (!ResolveCursorContext(Context, Unit, Location))
	{
		SetCommandFeedback(TEXT("Kein gueltiges Ziel"));
		return;
	}
	// Aufstellungsphase (F1-M6): die rechte Maustaste versetzt den gewaehlten Verband statt einen Befehl zu geben
	if (UMilScenarioSubsystem* Scenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>(); Scenario && Scenario->IsPlacementPhase())
	{
		HandlePlacementClick(Location);
		return;
	}
	if (ArmedCommand == MilSimTags::Command_DrawMeasure || ArmedCommand == MilSimTags::Command_DeleteMeasure)
	{
		HandleMeasureClick(Location); // Steuerungsmittel (D-M1), unabhaengig von der Auswahl
		return;
	}
	if (bPanelArmed)
	{
		HandleFireSupportClick(Location); // FU-M1: Panel Feuerunterstuetzung, unabhaengig von der Auswahl
		return;
	}
	if (ArmedCommand.IsValid())
	{
		// Scharf geschaltete Taktik bzw. Feuerart (T-M2): Rechtsklick liefert Ort bzw. Gegner
		FMilCommandRequest Armed;
		Armed.IssuerFaction = SelectionComponent->GetPlayerFaction();
		Armed.CommandType = ArmedCommand;
		Armed.ParameterTag = ArmedTactic;
		Armed.Units = SelectionComponent->GetSelection().GetUnits();
		Armed.TargetLocation = Location;
		Armed.TargetUnit = Context.bUsesTargetUnit ? Unit : FMilUnitId();
		Armed.TargetVehicle = Armed.CommandType == MilSimTags::Command_Secondary ? CursorEnemyVehicle : FMilVehicleId();
		// Bewegen aus der Befehlsleiste (2026-11-11): wie der Rechtsklick - Fahrzeuge fahren mit, Ziel nicht im Wasser
		const bool bArmedMove = ArmedCommand == MilSimTags::Command_Move || ArmedCommand == MilSimTags::Command_MoveFast
			|| ArmedCommand == MilSimTags::Command_MoveSlow || ArmedCommand == MilSimTags::Command_Attack || ArmedCommand == MilSimTags::Command_Defend;
		if (bArmedMove)
		{
			if (ClassifyWaterTarget(Location) == 1)
			{
				SetCommandFeedback(TEXT("Ziel im Wasser: fuer Soldaten und Landfahrzeuge nicht erreichbar"));
				return;
			}
			Armed.Vehicles = SelectionComponent->GetSelectedVehicles();
		}
		Armed.Options.AttackVariant = AttackVariant;	// UT-M3
		Armed.Options.DefenceVariant = DefenceVariant;	// UT-M8: auch "Stellung ausbauen" richtet sich danach
		Armed.Options.WithdrawVariant = WithdrawVariant;	// UT-M9
		Armed.Options.MarchType = MarchType;	// UT-M10
		if (Armed.CommandType == MilSimTags::Command_Reserve)
		{
			// Eine Reserve ohne Ausloeser wartet bis zum Sankt-Nimmerleins-Tag. Darum die ueblichen zwei:
			// eingreifen, wenn der gestuetzte Verband auf die Haelfte faellt oder der Gegner auf 300 m
			// herankommt. Beides laesst sich spaeter im Auftrag aendern.
			Armed.Options.ReserveTrigger.NeighbourStrengthBelow = 0.5f;
			Armed.Options.ReserveTrigger.EnemyWithinCm = 30000.f;
		}
		if (Armed.CommandType == MilSimTags::Command_Build && !bLineReplay
			&& !(IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)))
		{
			// Bauen nach Zeichnung (Korrektur 2026-11-13): laengliche Bauwerke werden beim Ziehen als Linie gelegt
			const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
			const UMilStructureDefinition* Definition = Engineering ? Engineering->FindDefinition(ArmedTactic) : nullptr;
			if (Definition && UMilEngineeringSubsystem::IsLineStructure(*Definition))
			{
				bLineDrawing = true;
				LinePoints = { Location };
				return;
			}
		}
		if (Armed.CommandType == MilSimTags::Command_Build || Armed.CommandType == MilSimTags::Command_LayMines)
		{
			// Bauvorschau (Z-M1), auch fuer Minenfelder (Z-M5): Ort und Ausrichtung der Vorschau; ungueltig -> scharf bleiben
			if (!bPreviewActive || !bPreviewValid)
			{
				// Der Befehl bleibt scharf, damit der Spieler gleich die naechste Stelle versuchen kann.
				// Spieltest-Befund S3-3: Wenn keine Stelle geht, wird man die Vorschau so nie los - darum
				// steht jetzt dabei, wie man sie beendet.
				SetCommandFeedback(FString::Printf(TEXT("Bauplatz ungueltig: %s (Esc, Ruecktaste oder \"Abbrechen\" oben)"), *PreviewReason));
				return;
			}
			Armed.TargetLocation = PreviewAttach != EMilTrenchAttach::None ? PreviewCursor : PreviewLocation;
			Armed.bHasTargetYaw = true;
			Armed.TargetYaw = PreviewYaw;
			Armed.Options.TrenchAttach = PreviewAttach;	// FW-M4
			const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
			const FMilCommandResult BuildResult = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Armed);
			SetCommandFeedback(BuildResult.IsAccepted() ? FString::Printf(TEXT("%s: angeordnet"), *GetArmedText()) : FString::Printf(TEXT("%s abgelehnt"), *GetArmedText()));
			// Shift: weiterbauen, naechster Abschnitt schliesst an (Linienbau fuer Graben/Draht)
			bPreviewHasLast = bShift;
			PreviewLastLocation = PreviewLocation;
			PreviewLastYaw = PreviewYaw;
			if (!bShift)
			{
				ClearArmedCommand();
			}
			return;
		}
		if (Armed.CommandType == MilSimTags::Command_Tow)
		{
			// Anhaengen (A-M6): eigenen Anhaenger anklicken; Fahrzeuge der Auswahl ziehen
			Armed.TargetVehicle = ContextVehicle;
			Armed.Vehicles = SelectionComponent->GetSelectedVehicles();
			Armed.Units = GetSelectedUnitsWithCrews();
			if (!ContextVehicle.IsValid())
			{
				SetCommandFeedback(TEXT("Anhaengen: einen eigenen Anhaenger anklicken"));
				ClearArmedCommand();
				return;
			}
		}
		if (Armed.CommandType == MilSimTags::Command_Repair)
		{
			// Instandsetzen (P6-M5): eigenes Fahrzeug anklicken; Insassen gewaehlter Fahrzeuge arbeiten mit
			Armed.TargetVehicle = ContextVehicle;
			Armed.Units = GetSelectedUnitsWithCrews();
			if (!ContextVehicle.IsValid())
			{
				SetCommandFeedback(TEXT("Instandsetzen: ein eigenes Fahrzeug anklicken"));
				ClearArmedCommand();
				return;
			}
		}
		if (Armed.CommandType == MilSimTags::Command_Resupply)
		{
			// Versorgen (P6-M4): eigene Einheit anklicken; Fahrzeuge der Auswahl gehoeren zum Trupp
			Armed.TargetUnit = Unit;
			Armed.Vehicles = SelectionComponent->GetSelectedVehicles();
			if (!Unit.IsValid())
			{
				SetCommandFeedback(TEXT("Versorgen: einen eigenen Verband anklicken"));
				ClearArmedCommand();
				return;
			}
		}
		if (Armed.CommandType == MilSimTags::Command_FireMission)
		{
			// Feueranforderung (K-M6): Ziel ist der Ort; TargetUnit/TargetVehicle tragen die gewaehlte Waffe (leer = automatisch)
			Armed.TargetUnit = ChosenFireUnit;
			Armed.TargetVehicle = ChosenFireVehicle;
			// K7-3: auch mit nur Fahrzeugen in der Auswahl (Geschuetz angeklickt) - deren Besatzung fordert an
			if (Armed.Vehicles.IsEmpty())
			{
				Armed.Vehicles = SelectionComponent->GetSelectedVehicles();
			}
			ChosenFireUnit = FMilUnitId();
			ChosenFireVehicle = FMilVehicleId();
		}
		const FString Text = GetArmedText();
		ClearArmedCommand();
		if ((Armed.CommandType == MilSimTags::Command_Neutralize || Armed.CommandType == MilSimTags::Command_CloseCombat) && !Armed.TargetUnit.IsValid())
		{
			SetCommandFeedback(FString::Printf(TEXT("%s: einen Gegner anklicken"), *Text));
			return;
		}
		const FMilCommandResult ArmedResult = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Armed);
		SetCommandFeedback(ArmedResult.IsAccepted() ? FString::Printf(TEXT("%s: %d Einheiten"), *Text, ArmedResult.NumUnits)
			: FString::Printf(TEXT("%s abgelehnt (%s)"), *Text, LexToString(ArmedResult.RejectReason)));
		return;
	}
	if (!Context.bUsesTargetUnit && !Context.bUsesTargetVehicle && ClassifyWaterTarget(Location) == 1)
	{
		SetCommandFeedback(TEXT("Ziel im Wasser: fuer Soldaten und Landfahrzeuge nicht erreichbar"));
		return;
	}
	// Bewegung auf ein Bodenziel (Korrektur 2026-11-13): Der Befehl geht erst beim Loslassen heraus. Wer dabei zieht,
	// legt die Front am Ziel fest (vom Druckpunkt zum Mauszeiger).
	if (!Context.bUsesTargetUnit && !Context.bUsesTargetVehicle && MilSim::Orders::GetTraits(Context.CommandType).bMoves)
	{
		bCommandDrag = true;
		CommandDragContext = Context;
		CommandDragUnit = Unit;
		CommandDragAnchor = Location;
		return;
	}
	IssueContextOrder(Context, Unit, Location, false, 0.f);
}

bool AMilPlayerController::ComputeMoveFacing(const FVector& Target, const FVector& Cursor, float& OutYaw) const
{
	// Mindestens 3 m gezogen: Front vom Druckpunkt zum Mauszeiger
	const FVector Drag = (Cursor - Target) * FVector(1.f, 1.f, 0.f);
	if (bCommandDrag && Drag.SizeSquared() > FMath::Square(300.f))
	{
		OutYaw = static_cast<float>(Drag.Rotation().Yaw);
		return true;
	}
	if (FMath::IsNearlyZero(MoveYawOffset))
	{
		return false;
	}
	// Strg + Mausrad: Richtung vom Schwerpunkt der Auswahl zum Ziel, um den Versatz gedreht
	const UWorld* World = GetWorld();
	FVector Sum = FVector::ZeroVector;
	int32 Count = 0;
	if (const UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr)
	{
		FVector Centroid;
		if (SelectionComponent && Units->GetStore().ComputeCentroid(SelectionComponent->GetSelection().GetUnits(), Centroid))
		{
			Sum = Centroid;
			Count = 1;
		}
	}
	if (Count == 0 && SelectionComponent)
	{
		if (const UMilVehicleSubsystem* Vehicles = World ? World->GetSubsystem<UMilVehicleSubsystem>() : nullptr)
		{
			for (const FMilVehicleId Vehicle : SelectionComponent->GetSelectedVehicles())
			{
				const int32 Index = Vehicles->GetStore().IndexOf(Vehicle);
				if (Index != INDEX_NONE)
				{
					Sum += Vehicles->GetStore().GetTransforms()[Index].Location;
					++Count;
				}
			}
		}
	}
	const FVector Centroid = Count > 0 ? Sum / Count : Target;
	const FVector ToTarget = (Target - Centroid) * FVector(1.f, 1.f, 0.f);
	OutYaw = FRotator::NormalizeAxis((ToTarget.SizeSquared() > 1.f ? static_cast<float>(ToTarget.Rotation().Yaw) : 0.f) + MoveYawOffset);
	return true;
}

void AMilPlayerController::FinishLineDrawing()
{
	bLineDrawing = false;
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	const UMilStructureDefinition* Definition = Engineering ? Engineering->FindDefinition(ArmedTactic) : nullptr;
	FMilContextResult Ignored;
	FMilUnitId IgnoredUnit;
	FVector Cursor;
	if (ResolveCursorContext(Ignored, IgnoredUnit, Cursor) && !LinePoints.IsEmpty() && FVector::Dist2D(Cursor, LinePoints.Last()) > 50.f)
	{
		LinePoints.Add(Cursor);
	}
	double Length = 0.0;
	for (int32 i = 1; i < LinePoints.Num(); ++i)
	{
		Length += FVector::Dist2D(LinePoints[i - 1], LinePoints[i]);
	}
	// Spieltest 2026-11-14: ein Tunnel ist nur als Zug zwischen zwei Zielen sinnvoll - ein Klick setzt kein einzelnes Stueck
	if (Definition && Definition->bTunnel && Length < 200.0)
	{
		LinePoints.Reset();
		SetCommandFeedback(TEXT("Tunnel: mit gedrueckter rechter Taste von einem Graben bzw. Bunker zum anderen ziehen"));
		return;
	}
	// Kurzer Zug (unter drei Vierteln eines Stuecks): wie ein Klick - ein Stueck an der Vorschau
	if (!Definition || (!Definition->bTunnel && Length < 1.5 * Definition->HalfExtent.Y))
	{
		LinePoints.Reset();
		bLineReplay = true;
		OnCommand(FInputActionValue());
		bLineReplay = false;
		return;
	}
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = MilSimTags::Command_Build;
	Request.ParameterTag = ArmedTactic;
	Request.Units = SelectionComponent->GetSelection().GetUnits();
	Request.TargetLocation = LinePoints[0];
	Request.PathPoints = LinePoints;
	Request.bHasTargetYaw = FMath::Abs(PreviewYawOffset) > 90.f;	// Strg + Mausrad: Front umdrehen
	Request.TargetYaw = Request.bHasTargetYaw ? 180.f : 0.f;
	const FString Text = GetArmedText();
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("%s entlang der Linie (%.0f m): angeordnet"), *Text, Length / 100.0)
		: FString::Printf(TEXT("%s abgelehnt (%s)"), *Text, LexToString(Result.RejectReason)));
	LinePoints.Reset();
	ClearArmedCommand();
}

bool AMilPlayerController::GetLinePreview(TArray<FMilLineSegment>& OutSegments, TArray<FVector>& OutPoints, FVector2D& OutHalf) const
{
	OutSegments.Reset();
	OutPoints = LinePoints;
	const UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	// FW-M4: Verbindungsgraben der eingerasteten Vorschau (Bauen am Graben) bzw. Eingangsgraben (FW-M5) - als Abschnitte zeigen
	if (!bLineDrawing && bPreviewActive && !PreviewConnectorLocations.IsEmpty())	// FW-M5: auch Eingangsgraben
	{
		for (int32 k = 0; k < PreviewConnectorLocations.Num(); ++k)
		{
			FMilLineSegment& Segment = OutSegments.AddDefaulted_GetRef();
			Segment.Location = PreviewConnectorLocations[k];
			Segment.Yaw = PreviewConnectorYaws[k];
			Segment.HalfExtent = PreviewConnectorHalf;
			Segment.bValid = bPreviewValid;
		}
		OutPoints = { PreviewLocation, PreviewConnectorLocations[0] };
		OutHalf = PreviewConnectorHalf;
		return true;
	}
	const UMilStructureDefinition* Definition = bLineDrawing && Engineering ? Engineering->FindDefinition(ArmedTactic) : nullptr;
	if (!Definition || LinePoints.Num() < 2)
	{
		return false;
	}
	FVector From = LinePoints[0];
	if (const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>())
	{
		Units->GetStore().ComputeCentroid(SelectionComponent->GetSelection().GetUnits(), From);
	}
	Engineering->PlanStructureLine(*Definition, LinePoints, From, FMath::Abs(PreviewYawOffset) > 90.f, OutSegments);
	OutHalf = Definition->HalfExtent;
	return !OutSegments.IsEmpty();
}

void AMilPlayerController::OnCommandReleased(const FInputActionValue& Value)
{
	if (bCommandCameraRotate)
	{
		bCommandCameraRotate = false;
		return;
	}
	if (bLineDrawing)
	{
		FinishLineDrawing();
		return;
	}
	if (!bCommandDrag)
	{
		return;
	}
	FMilContextResult Ignored;
	FMilUnitId IgnoredUnit;
	FVector Cursor = CommandDragAnchor;
	ResolveCursorContext(Ignored, IgnoredUnit, Cursor);
	float Yaw = 0.f;
	const bool bYaw = ComputeMoveFacing(CommandDragAnchor, Cursor, Yaw);
	bCommandDrag = false;
	IssueContextOrder(CommandDragContext, CommandDragUnit, CommandDragAnchor, bYaw, Yaw);
	MoveYawOffset = 0.f;	// gilt fuer einen Befehl
}

void AMilPlayerController::IssueContextOrder(const FMilContextResult& Context, FMilUnitId Unit, const FVector& Location, bool bHasYaw, float Yaw)
{
	FMilCommandRequest Request;
	Request.bHasTargetYaw = bHasYaw;
	Request.TargetYaw = Yaw;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = Context.CommandType;
	Request.Units = SelectionComponent->GetSelection().GetUnits();
	Request.TargetLocation = Location;
	Request.TargetUnit = Context.bUsesTargetUnit ? Unit : FMilUnitId();
	Request.TargetVehicle = Context.bUsesTargetVehicle ? ContextVehicle : FMilVehicleId();
	Request.Vehicles = SelectionComponent->GetSelectedVehicles(); // Fahrzeuge fahren mit (P5-M4)
	Request.Options.AttackVariant = AttackVariant;	// Variante des Angriffs (UT-M3)
	Request.Options.DefenceVariant = DefenceVariant;	// Variante der Verteidigung (UT-M8)
	Request.Options.WithdrawVariant = WithdrawVariant;	// Art des Ausweichens (UT-M9)
	Request.Options.MarchType = MarchType;	// Marschart (UT-M10)
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted()
		? FString::Printf(TEXT("%s: %d Einheiten"), Context.DisplayName, Result.NumUnits)
		: Result.RejectReason == EMilCommandRejectReason::NoUnits
			? FString::Printf(TEXT("%s nicht ausfuehrbar: keine eigenen Einheiten ausgewaehlt"), Context.DisplayName)
			: FString::Printf(TEXT("%s abgelehnt (%s)"), Context.DisplayName, LexToString(Result.RejectReason)));
}

void AMilPlayerController::SubmitSelectionOrder(const FGameplayTag& Type)
{
	if (SelectionComponent->GetSelection().IsEmpty())
	{
		return;
	}
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = Type;
	Request.Units = SelectionComponent->GetSelection().GetUnits();
	Request.Options.DefenceVariant = DefenceVariant;	// UT-M8 (Halten, Beobachten)
	Request.Options.WithdrawVariant = WithdrawVariant;	// UT-M9 (Rueckzug ohne Zielpunkt)
	Request.Options.MarchType = MarchType;	// UT-M10
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted()
		? FString::Printf(TEXT("%s: %d Einheiten"), MilSim::Context::DisplayName(Type), Result.NumUnits)
		: FString::Printf(TEXT("%s nicht ausfuehrbar"), MilSim::Context::DisplayName(Type)));
}

bool AMilPlayerController::GetTacticChoices(TArray<TPair<FGameplayTag, FString>>& OutTactics, FString& OutRunning) const
{
	OutTactics.Reset();
	OutRunning.Reset();
	const UMilTacticSubsystem* Tactics = GetWorld()->GetSubsystem<UMilTacticSubsystem>();
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	if (!Tactics || !Orgs || SelectionComponent->GetSelection().IsEmpty())
	{
		return false;
	}
	TArray<FMilOrgId> TopOrgs;
	Orgs->GetModel().FindTopOrgsFullyCovered(SelectionComponent->GetSelection().GetUnits(), TopOrgs);
	for (const UMilTacticDefinition* Definition : Tactics->GetTacticsFor(TopOrgs))
	{
		OutTactics.Add({ Definition->TacticTag, Definition->DisplayName.ToString() });
	}
	if (const FMilTacticOperation* Op = Tactics->FindOperationOfUnit(SelectionComponent->GetSelection().GetUnits()[0]))
	{
		OutRunning = Tactics->DescribeOperation(*Op);
	}
	return true;
}

void AMilPlayerController::GetSecondaryChoices(TArray<TPair<FGameplayTag, FString>>& OutChoices) const
{
	OutChoices.Reset();
	const FMilUnitStore& Store = GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	TMap<FGameplayTag, TPair<FString, int32>> ByClass;
	for (const FMilUnitId Unit : SelectionComponent->GetSelection().GetUnits())
	{
		const FMilUnitSecondary* Secondary = Store.FindSecondary(Unit);
		if (Secondary && Secondary->Weapon && Store.CanAct(Unit))
		{
			TPair<FString, int32>& Entry = ByClass.FindOrAdd(Secondary->Weapon->Stats.WeaponClass, { Secondary->Weapon->DisplayName.ToString(), 0 });
			Entry.Value += Secondary->Ammo;
		}
	}
	for (const TPair<FGameplayTag, TPair<FString, int32>>& Pair : ByClass)
	{
		if (Pair.Value.Value <= 0)
		{
			continue; // nur mit Bestand (K-M4)
		}
		OutChoices.Add({ Pair.Key, FString::Printf(TEXT("%s (%d)"), *Pair.Value.Key, Pair.Value.Value) });
	}
	OutChoices.Sort([](const TPair<FGameplayTag, FString>& A, const TPair<FGameplayTag, FString>& B) { return A.Value < B.Value; });
}

bool AMilPlayerController::IsSelectionEmpty() const
{
	return SelectionComponent->IsSelectionEmpty();
}

void AMilPlayerController::GetAvailableCommands(FGameplayTagContainer& OutCommands) const
{
	const UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>();
	if (!Commands)
	{
		OutCommands.Reset();
		return;
	}
	Commands->GetAvailableCommands(SelectionComponent->GetPlayerFaction(), SelectionComponent->GetSelection().GetUnits(),
		SelectionComponent->GetSelectedVehicles(), OutCommands);
}

FString AMilPlayerController::GetSelectionSummary() const
{
	const UWorld* World = GetWorld();
	const UMilUnitSubsystem* UnitSys = World->GetSubsystem<UMilUnitSubsystem>();
	const UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
	const TArray<FMilUnitId>& Units = SelectionComponent->GetSelection().GetUnits();
	const int32 NumVehicles = SelectionComponent->GetSelectedVehicles().Num();
	if (!UnitSys || !Orgs || !Commands)
	{
		return FString();
	}
	// Name: vollstaendig gewaehlte oberste Verbaende, sonst Anzahl
	TArray<FMilOrgId> Covered;
	Orgs->GetModel().FindTopOrgsFullyCovered(Units, Covered);
	FString Name;
	if (Covered.Num() == 1)
	{
		Name = Orgs->GetModel().FindOrg(Covered[0])->Name;
	}
	else if (Covered.Num() > 1)
	{
		Name = FString::Printf(TEXT("%d Verbaende"), Covered.Num());
	}
	FString Text = Name.IsEmpty() ? FString::Printf(TEXT("%d Soldaten"), Units.Num()) : Name;
	if (!Units.IsEmpty())
	{
		const UMilUnitSubsystem::FStrength Strength = UnitSys->ComputeStrength(Units);
		Text += FString::Printf(TEXT("  ·  %d/%d einsatzfaehig"), Strength.Active, Strength.Target);
	}
	if (NumVehicles > 0)
	{
		Text += FString::Printf(TEXT("  ·  %d Fahrzeuge"), NumVehicles);
	}
	// Einsatzregel (K-M3): eine gemeinsame Beschreibung, sonst "gemischt"
	FString ROE;
	for (const FMilUnitId Unit : Units)
	{
		const FString Described = Commands->DescribeROE(Unit);
		if (Described.IsEmpty())
		{
			continue;
		}
		if (ROE.IsEmpty())
		{
			ROE = Described;
		}
		else if (ROE != Described)
		{
			ROE = TEXT("Einsatzregel gemischt");
			break;
		}
	}
	if (!ROE.IsEmpty())
	{
		Text += TEXT("  ·  ") + ROE;
	}
	if (const FString Armed = GetArmedText(); !Armed.IsEmpty())
	{
		Text += FString::Printf(TEXT("  ·  scharf: %s (Rechtsklick)"), *Armed);
	}
	return Text;
}

void AMilPlayerController::SubmitBarCommand(const FGameplayTag& Command, const FGameplayTag& Parameter)
{
	if (Command == MilSimTags::Command_Stop) { OnStop(FInputActionValue()); return; }
	if (Command == MilSimTags::Command_Hold || Command == MilSimTags::Command_Observe || Command == MilSimTags::Command_Withdraw)
	{
		SubmitSelectionOrder(Command);
		return;
	}
	if (Command == MilSimTags::Command_Reload) { OnReload(FInputActionValue()); return; }
	if (Command == MilSimTags::Command_FormTeam) { OnFormTeam(FInputActionValue()); return; }
	if (Command == MilSimTags::Command_Dismount) { OnDismount(FInputActionValue()); return; }
	if (Command == MilSimTags::Command_Mount || Command == MilSimTags::Command_SwitchSeat)
	{
		const TArray<FMilUnitId> Units = Command == MilSimTags::Command_SwitchSeat ? GetSelectedUnitsWithCrews() : TArray<FMilUnitId>(SelectionComponent->GetSelection().GetUnits());
		if (Units.IsEmpty())
		{
			return;
		}
		FMilCommandRequest Request;
		Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
		Request.CommandType = Command;
		Request.Units = Units;
		const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
		SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("%s: %d Einheiten"), MilSim::Context::DisplayName(Command), Result.NumUnits)
			: FString::Printf(TEXT("%s nicht ausfuehrbar"), MilSim::Context::DisplayName(Command)));
		return;
	}
	if (Command == MilSimTags::Command_Load || Command == MilSimTags::Command_Unload)
	{
		FMilCommandRequest Request;
		Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
		Request.CommandType = Command;
		Request.Vehicles = SelectionComponent->GetSelectedVehicles();
		const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
		SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("%s: %d Fahrzeuge"), Command == MilSimTags::Command_Load ? TEXT("Laden") : TEXT("Entladen"),
			Request.Vehicles.Num()) : FString(TEXT("Laden/Entladen nicht moeglich")));
		return;
	}
	if (Command == MilSimTags::Command_SetPosture)
	{
		SubmitPosture(Parameter, Parameter == MilSimTags::Posture_Standing ? TEXT("Stehen") : Parameter == MilSimTags::Posture_Kneeling ? TEXT("Knien") : TEXT("Liegen"));
		return;
	}
	if (Command == MilSimTags::Command_SetROE)
	{
		const TArray<FMilUnitId> Units = GetSelectedUnitsWithCrews();
		if (!Units.IsEmpty())
		{
			SubmitROE(Units, Parameter);
		}
	}
}

void AMilPlayerController::HandleMeasureClick(const FVector& Location)
{
	UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>();
	const FGameplayTag Faction = SelectionComponent->GetPlayerFaction();
	if (!Measures)
	{
		return;
	}
	if (ArmedCommand == MilSimTags::Command_DeleteMeasure)
	{
		const int32 Id = Measures->FindNearest(FVector2D(Location), Faction, 3000.f);
		SetCommandFeedback(Id != 0 && Measures->Remove(Id) ? TEXT("Steuerungsmittel geloescht") : TEXT("kein Steuerungsmittel in der Naehe"));
		return;
	}
	const EMilControlMeasureType Type = ArmedTactic == MilSimTags::Measure_PhaseLine ? EMilControlMeasureType::PhaseLine
		: ArmedTactic == MilSimTags::Measure_Boundary ? EMilControlMeasureType::Boundary : ArmedTactic == MilSimTags::Measure_Objective ? EMilControlMeasureType::Objective
		: ArmedTactic == MilSimTags::Measure_Assembly ? EMilControlMeasureType::Assembly : EMilControlMeasureType::Rally;
	DrawPoints.Add(FVector2D(Location));
	if (DrawPoints.Num() < MilSim::ControlMeasures::RequiredPoints(Type))
	{
		SetCommandFeedback(GetArmedText() + TEXT(": zweiten Punkt mit Rechtsklick"));
		return;
	}
	const int32 Id = Measures->Add(Type, Faction, DrawPoints, DrawSize);
	DrawPoints.Reset();
	const FMilControlMeasure* Measure = Measures->Find(Id);
	SetCommandFeedback(Measure ? FString::Printf(TEXT("%s angelegt"), *Measure->Name) : FString(TEXT("Steuerungsmittel nicht angelegt")));
	// Shift: weiter zeichnen
	if (!IsInputKeyDown(EKeys::LeftShift) && !IsInputKeyDown(EKeys::RightShift))
	{
		ClearArmedCommand();
	}
}

bool AMilPlayerController::GetBuildPreview(FVector& OutLocation, float& OutYaw, bool& bOutValid, FString& OutReason) const
{
	OutLocation = PreviewLocation;
	OutYaw = PreviewYaw;
	bOutValid = bPreviewValid;
	OutReason = PreviewReason;
	return bPreviewActive;
}

void AMilPlayerController::UpdateBuildPreview()
{
	bPreviewActive = false;
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	const UMilStructureDefinition* Definition = ArmedCommand == MilSimTags::Command_Build && Engineering ? Engineering->FindDefinition(ArmedTactic) : nullptr;
	const bool bMines = ArmedCommand == MilSimTags::Command_LayMines && Engineering; // Minenfeld (Z-M5)
	const FVector2D Half = bMines ? UMilEngineeringSubsystem::MineFieldHalfExtent() : Definition ? Definition->HalfExtent : FVector2D::ZeroVector;
	if (!Definition && !bMines)
	{
		if (BuildPreview)
		{
			BuildPreview->HidePreview();
		}
		if (!ArmedCommand.IsValid())
		{
			PreviewYawOffset = 0.f;
			bPreviewHasLast = false;
		}
		return;
	}
	FMilContextResult Context;
	FMilUnitId Unit;
	FVector Cursor;
	if (!ResolveCursorContext(Context, Unit, Cursor))
	{
		if (BuildPreview)
		{
			BuildPreview->HidePreview();
		}
		return;
	}
	const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	if (bShift && bPreviewHasLast)
	{
		// Linienbau: Laengsachse (Y) des Bauwerks zeigt zum Mauszeiger, Abschnitt schliesst an den letzten an
		FVector Direction = (Cursor - PreviewLastLocation).GetSafeNormal2D();
		if (Direction.IsNearlyZero())
		{
			Direction = FRotator(0.f, PreviewLastYaw + 90.f, 0.f).Vector();
		}
		PreviewYaw = FRotator::NormalizeAxis(static_cast<float>(Direction.Rotation().Yaw) - 90.f);
		PreviewLocation = PreviewLastLocation + Direction * (2.f * Half.Y);
		PreviewLocation.Z = Cursor.Z;
	}
	else
	{
		// Front vom Schwerpunkt der Bauenden weg, gedreht um den eingestellten Versatz
		FVector Centroid = Cursor;
		UMilUnitSubsystem* UnitSys = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
		if (UnitSys)
		{
			UnitSys->GetStore().ComputeCentroid(SelectionComponent->GetSelection().GetUnits(), Centroid);
		}
		const FVector Facing = (Cursor - Centroid) * FVector(1.f, 1.f, 0.f);
		const float BaseYaw = Facing.SizeSquared() > 1.f ? static_cast<float>(Facing.Rotation().Yaw) : 0.f;
		PreviewYaw = FRotator::NormalizeAxis(BaseYaw + PreviewYawOffset);
		PreviewLocation = Cursor;
	}
	PreviewReason.Reset();
	// FW-M4: In der Naehe eines fertigen Grabens rastet die Vorschau ein - auf der Achse hinein (Alt: darueber), vor der
	// Brustwehr davor, hinter dem Graben dahinter (Eingang zum Graben); davor/dahinter mit Verbindungsgraben
	PreviewAttach = EMilTrenchAttach::None;
	PreviewConnectorLocations.Reset();
	PreviewConnectorYaws.Reset();
	PreviewCursor = Cursor;
	FMilTrenchSnap Snap;
	const bool bAlt = IsInputKeyDown(EKeys::LeftAlt) || IsInputKeyDown(EKeys::RightAlt);
	if (!bMines && !bLineDrawing && !(bShift && bPreviewHasLast) && Engineering->SnapToTrench(*Definition, Cursor, bAlt, Snap))
	{
		PreviewAttach = Snap.Mode;
		for (const FMilLineSegment& Connector : Snap.Connectors)
		{
			PreviewConnectorLocations.Add(Connector.Location);
			PreviewConnectorYaws.Add(Connector.Yaw);
			PreviewConnectorHalf = Connector.HalfExtent;
		}
		PreviewLocation = Snap.Location;
		PreviewYaw = Snap.Yaw;
	}
	else if (!bMines && !bLineDrawing)
	{
		// FW-M5: frei gebaut - Eingangsgraben des eingegrabenen Bauwerks mit anzeigen
		TArray<FMilLineSegment> Entrance;
		Engineering->PlanEntrance(*Definition, PreviewLocation, PreviewYaw, Entrance);
		for (const FMilLineSegment& Piece : Entrance)
		{
			PreviewConnectorLocations.Add(Piece.Location);
			PreviewConnectorYaws.Add(Piece.Yaw);
			PreviewConnectorHalf = Piece.HalfExtent;
		}
	}
	bPreviewValid = bMines ? Engineering->CanPlaceArea(Half, PreviewLocation, PreviewYaw, false, &PreviewReason)
		: Engineering->CanPlaceStructure(*Definition, PreviewLocation, PreviewYaw, &PreviewReason, PreviewAttach != EMilTrenchAttach::None);
	bPreviewActive = true;
	if (!BuildPreview)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		BuildPreview = GetWorld()->SpawnActor<AMilBuildPreviewActor>(AMilBuildPreviewActor::StaticClass(), FTransform::Identity, Params);
	}
	// Bauen nach Zeichnung (Korrektur 2026-11-13): Punkte der Linie sammeln (alle 1 m); sobald sie laenger als ein
	// Stueck ist, zeigt das HUD die Abschnitte und die Einzelvorschau verschwindet
	bool bLineShown = false;
	if (bLineDrawing && Definition)
	{
		if (LinePoints.IsEmpty() || FVector::Dist2D(LinePoints.Last(), Cursor) > 100.f)
		{
			LinePoints.Add(Cursor);
		}
		double Length = 0.0;
		for (int32 i = 1; i < LinePoints.Num(); ++i)
		{
			Length += FVector::Dist2D(LinePoints[i - 1], LinePoints[i]);
		}
		bLineShown = Length >= 1.5 * Definition->HalfExtent.Y;
	}
	if (BuildPreview)
	{
		if (bLineShown)
		{
			BuildPreview->HidePreview();
		}
		else if (bMines)
		{
			BuildPreview->ShowArea(Half, 20.f, PreviewLocation, PreviewYaw, bPreviewValid);
		}
		else
		{
			BuildPreview->ShowAt(*Definition, PreviewLocation, PreviewYaw, bPreviewValid);
		}
	}
}

void AMilPlayerController::GetBuildChoices(TArray<TPair<FGameplayTag, FString>>& OutChoices) const
{
	OutChoices.Reset();
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	if (!Engineering)
	{
		return;
	}
	const TArray<FMilUnitId>& Units = SelectionComponent->GetSelection().GetUnits();
	for (const UMilStructureDefinition* Definition : Engineering->GetBuildableDefinitions())
	{
		if (Engineering->CanBuild(Units, *Definition))
		{
			OutChoices.Add({ Definition->StructureType, Definition->DisplayName.ToString() });
		}
	}
}

void AMilPlayerController::SelectFireSupport(FMilUnitId Unit, FMilVehicleId Vehicle)
{
	ChosenFireUnit = Unit;
	ChosenFireVehicle = Vehicle;
	SetCommandFeedback(Unit.IsValid() || Vehicle.IsValid() ? FString(TEXT("Feuerunterstuetzung: Waffe gewaehlt"))
		: FString(TEXT("Feuerunterstuetzung: Waffe automatisch (naechste freie mit Reichweite)")));
}

void AMilPlayerController::ToggleFireSupportPanel()
{
	bFireSupportPanelOpen = !bFireSupportPanelOpen;
	if (!bFireSupportPanelOpen && (ArmedCommand == MilSimTags::Command_FireSupport || ArmedCommand == MilSimTags::Command_AirStrike))
	{
		ClearArmedCommand();
	}
}

void AMilPlayerController::OnToggleNightView(const FInputActionValue& Value)
{
	CycleNightView();
}

void AMilPlayerController::CycleNightView()
{
	UMilSceneLookSubsystem* Look = GetWorld() ? GetWorld()->GetSubsystem<UMilSceneLookSubsystem>() : nullptr;
	const UMilUnitSubsystem* UnitSub = GetWorld() ? GetWorld()->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	if (!Look || !UnitSub || !SelectionComponent)
	{
		return;
	}
	// Bestes Geraet in der Auswahl (Soldaten; aufgesessen zaehlt das Waermebild des Fahrzeugs)
	EMilNightDevice Best = EMilNightDevice::None;
	const UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>();
	const UMilVehicleSubsystem* VehicleSub = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	for (const FMilUnitId Unit : SelectionComponent->GetSelection().GetUnits())
	{
		if (const FMilUnitStats* Stats = UnitSub->GetStore().FindStats(Unit))
		{
			Best = MilSim::Perception::BetterDevice(Best, Stats->Perception.NightDevice);
		}
		if (const UMilVehicleDefinition* Def = Crew && VehicleSub ? VehicleSub->GetStore().FindDefinition(Crew->GetVehicleOf(Unit)) : nullptr)
		{
			Best = MilSim::Perception::BetterDevice(Best, Def->bThermalSight ? EMilNightDevice::Thermal : Def->Perception.NightDevice);
		}
	}
	for (const FMilVehicleId Vehicle : SelectionComponent->GetSelectedVehicles())
	{
		if (const UMilVehicleDefinition* Def = VehicleSub ? VehicleSub->GetStore().FindDefinition(Vehicle) : nullptr)
		{
			Best = MilSim::Perception::BetterDevice(Best, Def->bThermalSight ? EMilNightDevice::Thermal : Def->Perception.NightDevice);
		}
	}
	const uint8 Next = static_cast<uint8>(Look->GetViewFilter()) + 1;
	Look->SetViewFilter(Next <= static_cast<uint8>(Best) ? static_cast<EMilNightDevice>(Next) : EMilNightDevice::None);
}

void AMilPlayerController::OnToggleFireSupport(const FInputActionValue& Value)
{
	ToggleFireSupportPanel();
}

void AMilPlayerController::SetFireSupportSmoke(bool bSmoke)
{
	bFireSupportSmoke = bSmoke;
	if (ArmedCommand == MilSimTags::Command_FireSupport)
	{
		ArmedTactic = bSmoke ? MilSimTags::Ammo_Smoke.GetTag() : FGameplayTag();
	}
}

void AMilPlayerController::ArmFireSupport()
{
	ArmedAirMission = INDEX_NONE;
	ArmCommand(MilSimTags::Command_FireSupport, bFireSupportSmoke ? MilSimTags::Ammo_Smoke.GetTag() : FGameplayTag());
}

void AMilPlayerController::ArmAirStrike(int32 MissionId)
{
	ArmCommand(MilSimTags::Command_AirStrike, FGameplayTag());
	ArmedAirMission = MissionId;
}

void AMilPlayerController::SubmitCeaseFire(FMilUnitId Unit, FMilVehicleId Vehicle)
{
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = MilSimTags::Command_CeaseFire;
	Request.TargetUnit = Unit;
	Request.TargetVehicle = Vehicle;
	GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(TEXT("Feuer einstellen"));
}

void AMilPlayerController::HandleFireSupportClick(const FVector& Location)
{
	// FU-M1: Der Spieler ist die Feuerleitstelle - Befehl ohne Einheiten; Shift laesst ihn fuer weitere Ziele scharf
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = ArmedCommand;
	Request.TargetLocation = Location;
	if (ArmedCommand == MilSimTags::Command_FireSupport)
	{
		Request.ParameterTag = bFireSupportSmoke ? MilSimTags::Ammo_Smoke.GetTag() : FGameplayTag();
		Request.TargetUnit = ChosenFireUnit;
		Request.TargetVehicle = ChosenFireVehicle;
		Request.FireRounds = FireSupportRounds;
	}
	else
	{
		Request.SupportMissionId = ArmedAirMission;
		Request.TargetVehicle = CursorEnemyVehicle;
	}
	const FString Text = GetArmedText();
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	if (!(IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)))
	{
		ClearArmedCommand();
		ArmedAirMission = INDEX_NONE;
	}
	SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("%s: angefordert (Lage im Panel Feuerunterstuetzung)"), *Text)
		: FString::Printf(TEXT("%s: %s"), *Text, RejectReasonText(Result.RejectReason)));
}

void AMilPlayerController::ArmCommand(const FGameplayTag& Command, const FGameplayTag& Tactic)
{
	ArmedCommand = Command;
	ArmedTactic = Tactic;
	SetCommandFeedback(GetArmedText() + TEXT(": Ziel mit Rechtsklick waehlen"));
}

FString AMilPlayerController::GetArmedText() const
{
	if (!ArmedCommand.IsValid())
	{
		return FString();
	}
	if (ArmedCommand == MilSimTags::Command_Tactic)
	{
		const UMilTacticSubsystem* Tactics = GetWorld()->GetSubsystem<UMilTacticSubsystem>();
		const UMilTacticDefinition* Definition = Tactics ? Tactics->FindDefinition(ArmedTactic) : nullptr;
		return FString::Printf(TEXT("Taktik %s"), Definition ? *Definition->DisplayName.ToString() : TEXT("?"));
	}
	if (ArmedCommand == MilSimTags::Command_Secondary)
	{
		TArray<TPair<FGameplayTag, FString>> Choices;
		GetSecondaryChoices(Choices);
		const TPair<FGameplayTag, FString>* Choice = Choices.FindByPredicate([this](const TPair<FGameplayTag, FString>& C) { return C.Key == ArmedTactic; });
		return Choice ? Choice->Value : FString(TEXT("Zusatzwaffe"));
	}
	if (ArmedCommand == MilSimTags::Command_DrawMeasure)
	{
		const TCHAR* Names[] = { TEXT("Phasenlinie"), TEXT("Streifen"), TEXT("Ziel"), TEXT("Verfuegungsraum"), TEXT("Sammelpunkt") };
		const int32 Index = ArmedTactic == MilSimTags::Measure_PhaseLine ? 0 : ArmedTactic == MilSimTags::Measure_Boundary ? 1 : ArmedTactic == MilSimTags::Measure_Objective ? 2
			: ArmedTactic == MilSimTags::Measure_Assembly ? 3 : 4;
		return FString::Printf(TEXT("%s zeichnen (%s)"), Names[Index], DrawPoints.IsEmpty() ? (Index <= 1 ? TEXT("Anfang") : TEXT("Mitte")) : TEXT("Ende"));
	}
	if (ArmedCommand == MilSimTags::Command_DeleteMeasure)
	{
		return TEXT("Steuerungsmittel loeschen");
	}
	if (ArmedCommand == MilSimTags::Command_PlaceIED)
	{
		return ArmedTactic == MilSimTags::IEDTrigger_Remote ? TEXT("Sprengfalle (Fern) legen")
			: ArmedTactic == MilSimTags::IEDTrigger_Proximity ? TEXT("Sprengfalle (Annaeherung) legen") : TEXT("Sprengfalle (Druck) legen");
	}
	if (ArmedCommand == MilSimTags::Command_LayMines)
	{
		return ArmedTactic.ToString().EndsWith(TEXT("AntiPersonnel")) ? TEXT("Schuetzenminen verlegen") : TEXT("Panzerminen verlegen");
	}
	if (ArmedCommand == MilSimTags::Command_FireMission && ArmedTactic == MilSimTags::Ammo_Smoke)
	{
		return TEXT("Feueranforderung Nebel");
	}
	if (ArmedCommand == MilSimTags::Command_FireSupport)
	{
		return FString::Printf(TEXT("Steilfeuer %s (%s)"), bFireSupportSmoke ? TEXT("Nebel") : TEXT("Spreng"),
			ChosenFireUnit.IsValid() || ChosenFireVehicle.IsValid() ? TEXT("gewaehlte Waffe") : TEXT("automatisch"));
	}
	if (ArmedCommand == MilSimTags::Command_AirStrike)
	{
		return ArmedAirMission != INDEX_NONE ? TEXT("Luftunterstuetzung: neues Ziel") : TEXT("Luftunterstuetzung anfordern");
	}
	if (ArmedCommand == MilSimTags::Command_Resupply)
	{
		return TEXT("Versorgen");
	}
	if (ArmedCommand == MilSimTags::Command_Repair)
	{
		return TEXT("Instandsetzen");
	}
	if (ArmedCommand == MilSimTags::Command_Defuse)
	{
		return TEXT("Entschaerfen");
	}
	if (ArmedCommand == MilSimTags::Command_Extinguish)
	{
		return TEXT("Loeschen");
	}
	if (ArmedCommand == MilSimTags::Command_DemolishBridge)
	{
		return TEXT("Bruecke sprengen");
	}
	if (ArmedCommand == MilSimTags::Command_RepairBridge)
	{
		return TEXT("Bruecke instand setzen");
	}
	if (ArmedCommand == MilSimTags::Command_ClearLane)
	{
		return TEXT("Gasse raeumen");
	}
	if (ArmedCommand == MilSimTags::Command_Build)
	{
		const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
		const UMilStructureDefinition* Definition = Engineering ? Engineering->FindDefinition(ArmedTactic) : nullptr;
		return FString::Printf(TEXT("Bauen: %s"), Definition ? *Definition->DisplayName.ToString() : TEXT("?"));
	}
	return MilSim::Context::DisplayName(ArmedCommand);
}

int32 AMilPlayerController::ClassifyWaterTarget(const FVector& Location) const
{
	UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>();
	if (!Surfaces || !Vehicles || !Crew)
	{
		return 0;
	}
	static const FGameplayTag WaterTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	const bool bWater = WaterTag.IsValid() && Surfaces->GetSurfaceAt(Location) == WaterTag;
	// Boote in der Auswahl: gewaehlte Boote bzw. Boote der eingestiegenen gewaehlten Soldaten
	auto IsBoat = [&](FMilVehicleId Vehicle)
	{
		const UMilVehicleDefinition* Definition = Vehicles->GetStore().FindDefinition(Vehicle);
		return Definition && Definition->Category == EMilVehicleCategory::Water;
	};
	bool bBoat = false;
	for (const FMilVehicleId Vehicle : SelectionComponent->GetSelectedVehicles())
	{
		bBoat |= IsBoat(Vehicle);
	}
	for (const FMilUnitId Unit : SelectionComponent->GetSelection().GetUnits())
	{
		bBoat = bBoat || IsBoat(Crew->GetVehicleOf(Unit));
	}
	if (bWater && !bBoat)
	{
		return 1;
	}
	return !bWater && bBoat ? 2 : 0;
}

TArray<FMilUnitId> AMilPlayerController::GetSelectedUnitsWithCrews() const
{
	TArray<FMilUnitId> Units = SelectionComponent->GetSelection().GetUnits();
	if (const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>())
	{
		for (const FMilVehicleId Vehicle : SelectionComponent->GetSelectedVehicles())
		{
			if (const FMilVehicleRuntime* Runtime = Vehicles->GetStore().FindRuntime(Vehicle))
			{
				for (const FMilUnitId Occupant : Runtime->Seats)
				{
					if (Occupant.IsValid())
					{
						Units.AddUnique(Occupant);
					}
				}
			}
		}
	}
	return Units;
}

void AMilPlayerController::OnMount(const FInputActionValue& Value)
{
	// I: Aufsitzen auf die Fahrzeuge der eigenen Gruppe; Shift+I: Sitz wechseln (naechster freier Sitz)
	const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	const TArray<FMilUnitId> Units = bShift ? GetSelectedUnitsWithCrews() : TArray<FMilUnitId>(SelectionComponent->GetSelection().GetUnits());
	if (Units.IsEmpty())
	{
		return;
	}
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = bShift ? MilSimTags::Command_SwitchSeat : MilSimTags::Command_Mount;
	Request.Units = Units;
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("%s: %d Einheiten"), MilSim::Context::DisplayName(Request.CommandType), Result.NumUnits)
		: FString::Printf(TEXT("%s nicht ausfuehrbar"), MilSim::Context::DisplayName(Request.CommandType)));
}

void AMilPlayerController::OnDismount(const FInputActionValue& Value)
{
	const TArray<FMilUnitId> Units = GetSelectedUnitsWithCrews();
	if (Units.IsEmpty())
	{
		return;
	}
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = MilSimTags::Command_Dismount;
	Request.Units = Units;
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("Aussteigen: %d Einheiten"), Result.NumUnits) : FString(TEXT("Aussteigen nicht ausfuehrbar")));
}

void AMilPlayerController::OnHoldPosition(const FInputActionValue& Value)
{
	SubmitSelectionOrder(MilSimTags::Command_Hold);
}

void AMilPlayerController::OnObserve(const FInputActionValue& Value)
{
	SubmitSelectionOrder(MilSimTags::Command_Observe);
}

float AMilPlayerController::GetSimulationSpeed() const
{
	const UMilSimulationSubsystem* Simulation = GetWorld() ? GetWorld()->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
	return Simulation ? Simulation->GetTimeScale() : 1.f;
}

void AMilPlayerController::SetSimulationSpeed(float TimeScale)
{
	// Sitzungseinstellung, kein Weltzustand der Einheiten; im Mehrspieler spaeter Server-RPC (MULTIPLAYER.md)
	if (UMilSimulationSubsystem* Simulation = GetWorld() ? GetWorld()->GetSubsystem<UMilSimulationSubsystem>() : nullptr)
	{
		if (TimeScale <= 0.f && Simulation->GetTimeScale() > 0.f)
		{
			SpeedBeforePause = Simulation->GetTimeScale();
		}
		Simulation->SetTimeScale(TimeScale);
	}
}

void AMilPlayerController::StepSimulationSpeed(int32 Direction)
{
	SetSimulationSpeed(MilSim::Clock::StepTimeScale(GetDefault<UMilSimSettings>()->TimeScalePresets, GetSimulationSpeed(), Direction));
}

void AMilPlayerController::ToggleSimulationPause()
{
	SetSimulationSpeed(GetSimulationSpeed() > 0.f ? 0.f : FMath::Max(SpeedBeforePause, 0.1f));
}

void AMilPlayerController::OnWithdraw(const FInputActionValue& Value)
{
	SubmitSelectionOrder(MilSimTags::Command_Withdraw);
}

void AMilPlayerController::OnStop(const FInputActionValue& Value)
{
	if (SelectionComponent->IsSelectionEmpty())
	{
		return;
	}
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = MilSimTags::Command_Stop;
	Request.Units = SelectionComponent->GetSelection().GetUnits();
	Request.Vehicles = SelectionComponent->GetSelectedVehicles();
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("Halt: %d Einheiten"), Result.NumUnits) : FString(TEXT("Halt nicht ausfuehrbar")));
}

void AMilPlayerController::SetCommandFeedback(const FString& Text)
{
	if (UMilSoundSubsystem* Sound = GetWorld() ? GetWorld()->GetSubsystem<UMilSoundSubsystem>() : nullptr)
	{
		Sound->PlayUI(EMilUISound::Click);	// TO-M3: leise Rueckmeldung zu jeder Eingabe
	}
	CommandFeedback = Text;
	CommandFeedbackTime = GetWorld()->GetRealTimeSeconds();
}

FString AMilPlayerController::GetCommandFeedback() const
{
	constexpr double DisplaySeconds = 3.0;
	return (CommandFeedbackTime >= 0.0 && GetWorld()->GetRealTimeSeconds() - CommandFeedbackTime < DisplaySeconds) ? CommandFeedback : FString();
}

void AMilPlayerController::CreateDebugUI()
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport || DebugPanelRoot.IsValid())
	{
		return;
	}
	// Vollflaechiger, fuer Klicks durchlaessiger Container; nur das Panel selbst nimmt Mausereignisse an
	DebugPanelRoot = SNew(SBox)
		.Visibility(EVisibility::SelfHitTestInvisible)
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 16.f, 16.f, 0.f))
		[
			SNew(SVerticalBox)
			.Visibility(EVisibility::SelfHitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, 0, 0, 4)
			[
				SNew(SMilTopBar).PlayerController(this)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SAssignNew(DebugPanel, SMilOrgTreePanel)
				.PlayerController(this)
			]
			// Allgemeine Befehle (2026-11-11): direkt unter dem Einheiten-/Fahrzeugbaum, so breit wie er
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, 4, 0, 0)
			[
				SNew(SBox).WidthOverride(420.f)
				[
					SNew(SMilCommandBar).PlayerController(this).Section(EMilBarSection::General).MaxWidth(420.f)
				]
			]
		];
	Viewport->AddViewportWidgetContent(DebugPanelRoot.ToSharedRef(), 10);

	// Einheitenpanel (Kapitel UP): links, nur sichtbar, solange etwas ausgewaehlt ist
	UnitPanelRoot = SNew(SBox)
		.Visibility(EVisibility::SelfHitTestInvisible)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(FMargin(16.f, 16.f, 0.f, 0.f))
		[
			SNew(SMilUnitPanel).PlayerController(this)
		];
	Viewport->AddViewportWidgetContent(UnitPanelRoot.ToSharedRef(), 10);
	// Befehlsleiste der einheitenspezifischen Befehle (K-M4, seit 2026-11-11 nur noch diese): unten, rechts neben
	// der Minimap, nur bei Auswahl sichtbar. Die allgemeinen Befehle stehen rechts unter dem Baum.
	const AMilHUD* Hud = Cast<AMilHUD>(GetHUD());
	const float LeftMargin = (Hud ? Hud->MinimapSize : 280.f) + 32.f;
	CommandBarRoot = SNew(SBox)
		.Visibility(EVisibility::SelfHitTestInvisible)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(LeftMargin, 0.f, 16.f, 16.f))
		[
			SNew(SMilCommandBar).PlayerController(this).Section(EMilBarSection::Specific)
		];
	Viewport->AddViewportWidgetContent(CommandBarRoot.ToSharedRef(), 10);
	// Panel Feuerunterstuetzung (FU-M1): oben in der Mitte, ein/aus mit J bzw. der Schaltflaeche oben rechts
	FireSupportRoot = SNew(SBox)
		.Visibility_Lambda([this]() { return bFireSupportPanelOpen ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 56.f, 0.f, 0.f))
		[
			SNew(SMilFireSupportPanel).PlayerController(this)
		];
	Viewport->AddViewportWidgetContent(FireSupportRoot.ToSharedRef(), 11);
}

void AMilPlayerController::DestroyDebugUI()
{
	if (DebugPanelRoot.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(DebugPanelRoot.ToSharedRef());
			if (CommandBarRoot.IsValid())
			{
				Viewport->RemoveViewportWidgetContent(CommandBarRoot.ToSharedRef());
			}
			if (UnitPanelRoot.IsValid())
			{
				Viewport->RemoveViewportWidgetContent(UnitPanelRoot.ToSharedRef());
			}
			if (FireSupportRoot.IsValid())
			{
				Viewport->RemoveViewportWidgetContent(FireSupportRoot.ToSharedRef());
			}
		}
	}
	DebugPanel.Reset();
	DebugPanelRoot.Reset();
	CommandBarRoot.Reset();
	UnitPanelRoot.Reset();
	FireSupportRoot.Reset();
}

void AMilPlayerController::OnToggleDebugUI(const FInputActionValue& Value)
{
	if (DebugPanel.IsValid())
	{
		const bool bVisible = DebugPanel->GetVisibility() != EVisibility::Collapsed;
		DebugPanel->SetVisibility(bVisible ? EVisibility::Collapsed : EVisibility::Visible);
	}
}

void AMilPlayerController::OnFormationHotkey(int32 Index)
{
	// Ziffernblock 1..n = n-te erlaubte Formation der gewaehlten Ebene; mit Strg die Fahrzeugformation (F-M5).
	// Nicht Shift: unter Windows macht Shift bei NumLock aus Ziffernblock-Tasten Navigationstasten (Num1 -> Ende)
	FFormationChoices Choices;
	if (!GetFormationChoices(Choices))
	{
		SetCommandFeedback(TEXT("Formation nur fuer vollstaendig ausgewaehlte Verbaende (z. B. Klick im Organisationsbaum)"));
		return;
	}
	const bool bCtrl = IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl);
	const TArray<FFormationChoice>& List = bCtrl ? Choices.Vehicles : Choices.Infantry;
	if (!List.IsValidIndex(Index))
	{
		SetCommandFeedback(bCtrl ? TEXT("Keine Fahrzeugformation auf dieser Taste") : TEXT("Keine Formation auf dieser Taste"));
		return;
	}
	RequestFormation(List[Index].Tag);
}

bool AMilPlayerController::GetFormationChoices(FFormationChoices& OutChoices) const
{
	OutChoices = FFormationChoices();
	const UWorld* World = GetWorld();
	const UMilFormationSubsystem* Formations = World ? World->GetSubsystem<UMilFormationSubsystem>() : nullptr;
	const UMilCommandSubsystem* Commands = World ? World->GetSubsystem<UMilCommandSubsystem>() : nullptr;
	const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!Formations || !Commands || !Orgs || !SelectionComponent)
	{
		return false;
	}
	TArray<FMilOrgId> TopOrgs;
	Commands->CollectFormationOrgs(SelectionComponent->GetSelection().GetUnits(), SelectionComponent->GetSelectedVehicles(), TopOrgs);
	if (TopOrgs.IsEmpty())
	{
		return false;
	}
	const FMilOrganizationModel& Model = Orgs->GetModel();
	auto BuildList = [&](bool bVehicle, TArray<FFormationChoice>& OutList)
	{
		// Schnittmenge der Kataloge aller gewaehlten Verbaende (Reihenfolge des ersten)
		TArray<FGameplayTag> Allowed = Formations->GetAllowedFormations(TopOrgs[0], bVehicle);
		for (int32 o = 1; o < TopOrgs.Num(); ++o)
		{
			const TArray<FGameplayTag> Other = Formations->GetAllowedFormations(TopOrgs[o], bVehicle);
			OutChoices.bMixedEchelons |= Other != Allowed;
			Allowed.RemoveAll([&Other](const FGameplayTag& Tag) { return !Other.Contains(Tag); });
		}
		for (const FGameplayTag& Tag : Allowed)
		{
			const UMilFormationDefinition* Definition = Formations->FindDefinition(Tag);
			if (!Definition)
			{
				continue;
			}
			FFormationChoice& Choice = OutList.AddDefaulted_GetRef();
			Choice.Tag = Tag;
			Choice.Name = Definition->DisplayName.ToString();
			Choice.Hint = Definition->Hint.ToString();
			Choice.bActive = true;
			for (const FMilOrgId Org : TopOrgs)
			{
				const FGameplayTag Chosen = bVehicle ? Formations->GetEffectiveVehicleFormationTag(Org) : Formations->GetEffectiveFormationTag(Org);
				Choice.bActive &= Chosen == Tag;
			}
			if (Choice.bActive && !bVehicle && Definition->bStationaryOnly && Formations->IsFormationRootMoving(TopOrgs[0]))
			{
				const UMilFormationDefinition* Substitute = Formations->FindDefinition(Formations->GetActiveFormationTag(TopOrgs[0]));
				Choice.bSubstituted = Substitute && Substitute != Definition;
				Choice.SubstituteName = Substitute ? Substitute->DisplayName.ToString() : FString();
			}
		}
	};
	BuildList(false, OutChoices.Infantry);
	// Fahrzeugformationen nur, wenn die gewaehlten Verbaende Fahrzeuge haben
	bool bHasVehicles = false;
	for (const FMilOrgId Org : TopOrgs)
	{
		TArray<FMilVehicleId> OrgVehicles;
		Model.CollectVehiclesRecursive(Org, OrgVehicles);
		bHasVehicles |= !OrgVehicles.IsEmpty();
	}
	if (bHasVehicles)
	{
		BuildList(true, OutChoices.Vehicles);
	}
	// Kopfzeile: Ebene und aktive Formation des ersten Verbandes
	const FMilOrgNode* Node = Model.FindOrg(TopOrgs[0]);
	const UMilEchelonDefinition* Echelon = Node ? Orgs->FindEchelonDefinition(Node->Echelon) : nullptr;
	const UMilFormationDefinition* Active = Formations->FindDefinition(Formations->GetActiveFormationTag(TopOrgs[0]));
	OutChoices.Header = FString::Printf(TEXT("%s%s: %s"), Echelon ? *Echelon->DisplayName.ToString() : TEXT("Verband"),
		TopOrgs.Num() > 1 ? *FString::Printf(TEXT(" (+%d)"), TopOrgs.Num() - 1) : TEXT(""), Active ? *Active->DisplayName.ToString() : TEXT("-"));
	if (bHasVehicles)
	{
		const UMilFormationDefinition* Vehicle = Formations->FindDefinition(Formations->GetEffectiveVehicleFormationTag(TopOrgs[0]));
		OutChoices.Header += FString::Printf(TEXT("  ·  Fz: %s"), Vehicle ? *Vehicle->DisplayName.ToString() : TEXT("-"));
	}
	return true;
}

void AMilPlayerController::RequestFormation(const FGameplayTag& Formation)
{
	const UMilFormationSubsystem* Formations = GetWorld()->GetSubsystem<UMilFormationSubsystem>();
	const UMilFormationDefinition* Definition = Formations ? Formations->FindDefinition(Formation) : nullptr;
	if (!Definition)
	{
		return;
	}
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = MilSimTags::Command_SetFormation;
	Request.ParameterTag = Formation;
	Request.Units = SelectionComponent->GetSelection().GetUnits();
	Request.Vehicles = SelectionComponent->GetSelectedVehicles();
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted()
		? FString::Printf(TEXT("%s %s"), Definition->bVehicleFormation ? TEXT("Fahrzeugformation") : TEXT("Formation"), *Definition->DisplayName.ToString())
		: Result.RejectReason == EMilCommandRejectReason::FormationNotAllowed
			? FString::Printf(TEXT("%s ist fuer diese Ebene nicht erlaubt"), *Definition->DisplayName.ToString())
			: FString(TEXT("Formation nicht ausfuehrbar")));
}

void AMilPlayerController::OnFormTeam(const FInputActionValue& Value)
{
	if (SelectionComponent->GetSelection().IsEmpty())
	{
		return;
	}
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = MilSimTags::Command_FormTeam;
	Request.Units = SelectionComponent->GetSelection().GetUnits();
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted()
		? FString::Printf(TEXT("Neuer Trupp aus %d Einheiten"), Result.NumUnits)
		: FString(TEXT("Trupp bilden nicht moeglich (keine eigenen Einheiten)")));
}

void AMilPlayerController::OnReload(const FInputActionValue& Value)
{
	if (SelectionComponent->GetSelection().IsEmpty())
	{
		return;
	}
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = MilSimTags::Command_Reload;
	Request.Units = SelectionComponent->GetSelection().GetUnits();
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("Nachladen: %d Einheiten"), Result.NumUnits) : FString(TEXT("Nachladen nicht moeglich")));
}

void AMilPlayerController::MilDamageSelection(float Amount)
{
	UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	for (const FMilUnitId Unit : TArray<FMilUnitId>(SelectionComponent->GetSelection().GetUnits()))
	{
		Units->ApplyDamage(Unit, Amount);
	}
}

void AMilPlayerController::MilFireSelection()
{
	FMilUnitStore& Store = GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStoreMutable();
	for (const FMilUnitId Unit : SelectionComponent->GetSelection().GetUnits())
	{
		FMilUnitWeaponState* Weapon = Store.FindWeaponStateMutable(Unit);
		if (Weapon && Store.CanAct(Unit))
		{
			const EMilFireResult Result = MilSim::Weapons::TryFire(*Weapon, *Store.FindWeaponStats(Unit));
			UE_LOG(LogMilSim, Log, TEXT("Debug-Schuss %s: %s, Magazin %d, gesamt %d"), *Unit.ToString(), LexToString(Result),
				Weapon->RoundsLoaded(), MilSim::Weapons::TotalRounds(*Weapon));
		}
	}
}

void AMilPlayerController::OnPostureStand(const FInputActionValue& Value) { SubmitPosture(MilSimTags::Posture_Standing, TEXT("Stehen")); }
void AMilPlayerController::OnPostureKneel(const FInputActionValue& Value) { SubmitPosture(MilSimTags::Posture_Kneeling, TEXT("Knien")); }
void AMilPlayerController::OnPostureProne(const FInputActionValue& Value) { SubmitPosture(MilSimTags::Posture_Prone, TEXT("Liegen")); }

void AMilPlayerController::SubmitPosture(const FGameplayTag& Posture, const TCHAR* Name)
{
	if (SelectionComponent->GetSelection().IsEmpty())
	{
		return;
	}
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = MilSimTags::Command_SetPosture;
	Request.ParameterTag = Posture;
	Request.Units = SelectionComponent->GetSelection().GetUnits();
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("%s: %d Einheiten"), Name, Result.NumUnits) : FString(TEXT("Haltungswechsel nicht moeglich")));
}

FMilUnitId AMilPlayerController::FindEnemyUnderCursor() const
{
	float MouseX, MouseY;
	if (!GetMousePosition(MouseX, MouseY))
	{
		return FMilUnitId();
	}
	// Treffer ueber Simulationsdaten (auch fuer instanziert dargestellte Einheiten)
	const FMilUnitId Under = SelectionComponent->TraceUnitAt(FVector2D(MouseX, MouseY));
	if (!Under.IsValid())
	{
		return FMilUnitId();
	}
	const FMilUnitStore& Store = GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	const FMilUnitIdentity* Identity = Store.FindIdentity(Under);
	return Identity && Identity->Faction != SelectionComponent->GetPlayerFaction() && Store.CanAct(Identity->Id) ? Identity->Id : FMilUnitId();
}

void AMilPlayerController::OnToggleROE(const FInputActionValue& Value)
{
	const TArray<FMilUnitId>& Selected = SelectionComponent->GetSelection().GetUnits();
	if (Selected.IsEmpty())
	{
		return;
	}
	// Wenn irgendeine Einheit Feuer frei hat -> Feuer halten, sonst Feuer frei
	const FMilUnitStore& Store = GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	bool bAnyFiring = false;
	for (const FMilUnitId Unit : Selected)
	{
		const FMilUnitCombat* Combat = Store.FindCombat(Unit);
		bAnyFiring |= Combat && Combat->ROE == MilSimTags::ROE_FireAtWill;
	}
	SubmitROE(Selected, bAnyFiring ? MilSimTags::ROE_HoldFire : MilSimTags::ROE_FireAtWill);
}

void AMilPlayerController::SubmitROE(TConstArrayView<FMilUnitId> Units, const FGameplayTag& ROE)
{
	FMilCommandRequest Request;
	Request.IssuerFaction = SelectionComponent->GetPlayerFaction();
	Request.CommandType = MilSimTags::Command_SetROE;
	Request.ParameterTag = ROE;
	Request.Units = Units;
	const FMilCommandResult Result = GetWorld()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	const TCHAR* Name = ROE == MilSimTags::ROE_HoldFire ? TEXT("Feuer halten") : TEXT("Feuer frei");
	SetCommandFeedback(Result.IsAccepted() ? FString::Printf(TEXT("%s: %d Einheiten"), Name, Result.NumUnits) : FString(TEXT("Einsatzregel nicht ausfuehrbar")));
}

void AMilPlayerController::ToggleDefaultROE()
{
	DefaultROE = DefaultROE == MilSimTags::ROE_HoldFire ? MilSimTags::ROE_FireAtWill.GetTag() : MilSimTags::ROE_HoldFire.GetTag();
	TArray<FMilUnitId> Own;
	for (const FMilUnitIdentity& Identity : GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore().GetIdentities())
	{
		if (Identity.Faction == SelectionComponent->GetPlayerFaction())
		{
			Own.Add(Identity.Id);
		}
	}
	SubmitROE(Own, DefaultROE);
}

void AMilPlayerController::TogglePauseMenu()
{
	if (PauseRoot.IsValid())
	{
		HidePauseMenu();
	}
	else
	{
		ShowPauseMenu(false);
	}
}

void AMilPlayerController::ShowPauseMenu(bool bResult)
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!Viewport)
	{
		return;
	}
	HidePauseMenu();
	PauseRoot = SNew(SMilPauseMenu).PlayerController(this).bResult(bResult);
	Viewport->AddViewportWidgetContent(PauseRoot.ToSharedRef(), 30);
	SetPause(true);
}

void AMilPlayerController::HidePauseMenu()
{
	if (PauseRoot.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(PauseRoot.ToSharedRef());
		}
		PauseRoot.Reset();
		SetPause(false);
	}
}

void AMilPlayerController::EndPlacementPhase()
{
	// Lagekarte (ST-M7/ST-M8): die Eingabetaste schliesst erst das laufende Zeichen ab, danach fuehrt sie die
	// Planung aus. Die Aufstellung beendet man mit geschlossener Karte.
	if (IsSituationMapOpen())
	{
		if (!FinishSituationDrawing())
		{
			ExecuteSituationPlan();
		}
		return;
	}
	if (UMilScenarioSubsystem* Scenario = GetWorld() ? GetWorld()->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		Scenario && Scenario->IsPlacementPhase())
	{
		PlacementFort.Reset();
		PlacementFortPoints.Reset();
		Scenario->EndPlacementPhase();
		UpdatePlacementBar();
		SetCommandFeedback(TEXT("Aufstellung beendet - das Gefecht laeuft"));
	}
}

void AMilPlayerController::UpdatePlacementBar()
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	const UMilScenarioSubsystem* Scenario = GetWorld() ? GetWorld()->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
	const bool bWanted = Scenario && Scenario->IsPlacementPhase();
	if (!Viewport || bWanted == PlacementRoot.IsValid())
	{
		return;
	}
	if (bWanted)
	{
		PlacementRoot = SNew(SMilPlacementBar).PlayerController(this);
		Viewport->AddViewportWidgetContent(PlacementRoot.ToSharedRef(), 25);
	}
	else
	{
		Viewport->RemoveViewportWidgetContent(PlacementRoot.ToSharedRef());
		PlacementRoot.Reset();
	}
}

void AMilPlayerController::ArmPlacementFort(const UMilStructureDefinition* Definition)
{
	PlacementFort = Definition;
	PlacementFortPoints.Reset();
	SetCommandFeedback(!Definition ? FString(TEXT("Aufstellung: Verbaende versetzen"))
		: UMilEngineeringSubsystem::IsLineStructure(*Definition)
		? FString::Printf(TEXT("Befestigen: %s - rechte Maustaste setzt Anfang, dann Ende"), *Definition->DisplayName.ToString())
		: FString::Printf(TEXT("Befestigen: %s - rechte Maustaste setzt es (Front zum Feind, Umschalt: zum Mauszeiger)"), *Definition->DisplayName.ToString()));
}

void AMilPlayerController::HandlePlacementClick(const FVector& Location)
{
	UMilScenarioSubsystem* Scenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>();
	// KE-M6: Befestigen statt versetzen, solange eine Art gewaehlt ist
	if (const UMilStructureDefinition* Fort = PlacementFort.Get(); Fort && Scenario)
	{
		const FMilDeploymentZone* OwnZone = Scenario->FindZone(0);
		const bool bLine = UMilEngineeringSubsystem::IsLineStructure(*Fort);
		if (bLine && PlacementFortPoints.IsEmpty())
		{
			PlacementFortPoints.Add(Location);
			SetCommandFeedback(FString::Printf(TEXT("Befestigen: %s - Anfang gesetzt, rechte Maustaste setzt das Ende"), *Fort->DisplayName.ToString()));
			return;
		}
		TArray<FVector> Points(PlacementFortPoints);
		Points.Add(Location);
		float Yaw = OwnZone ? OwnZone->FacingYaw : 0.f;
		if (!bLine && (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) && OwnZone)
		{
			const FVector2D Delta = FVector2D(Location) - OwnZone->Center;
			Yaw = Delta.IsNearlyZero() ? Yaw : static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
		}
		FString Reason;
		float Cost = 0.f;
		PlacementFortPoints.Reset();
		if (Scenario->PlaceFortification(0, *Fort, Points, Yaw, &Reason, &Cost))
		{
			SetCommandFeedback(FString::Printf(TEXT("Befestigen: %s gesetzt (%.0f Bau-Punkte, %.0f uebrig)"), *Fort->DisplayName.ToString(), Cost, Scenario->GetFortBudget(0)));
		}
		else
		{
			SetCommandFeedback(FString::Printf(TEXT("Befestigen: %s"), *Reason));
		}
		return;
	}
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!Scenario || !Orgs || !Units || SelectionComponent->IsSelectionEmpty())
	{
		return;
	}
	// Verband der Aufstellung, zu dem die Auswahl gehoert. Die Auswahl kann auch nur aus Fahrzeugen bestehen
	// (ein angeklickter Panzer ohne abgesessene Besatzung) - dann fuehrt das Fahrzeug zum Verband.
	const TArray<FMilUnitId>& SelectedUnits = SelectionComponent->GetSelection().GetUnits();
	const TArray<FMilVehicleId>& SelectedVehicles = SelectionComponent->GetSelectedVehicles();
	const FMilOrgId Force = !SelectedUnits.IsEmpty() ? Scenario->FindForceOf(SelectedUnits[0])
		: !SelectedVehicles.IsEmpty() ? Scenario->FindForceOfVehicle(SelectedVehicles[0]) : FMilOrgId();
	if (!Force.IsValid())
	{
		SetCommandFeedback(TEXT("Aufstellung: nur eigene Verbaende der Aufstellung lassen sich versetzen"));
		return;
	}
	TArray<FMilUnitId> ForceUnits;
	Orgs->GetModel().CollectUnitsRecursive(Force, ForceUnits);
	FVector Centroid;
	const bool bHasCentroid = Units->GetStore().ComputeCentroid(ForceUnits, Centroid);
	// Umschalt: nur ausrichten (Blickrichtung zum Mauszeiger), sonst versetzen mit Blick nach vorn (Front des Raums)
	const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	const FMilDeploymentZone* Zone = Scenario->FindZone(0);
	float Yaw = Zone ? Zone->FacingYaw : 0.f;
	FVector Target = Location;
	if (bShift && bHasCentroid)
	{
		Target = Centroid;
		const FVector Delta = (Location - Centroid) * FVector(1.f, 1.f, 0.f);
		Yaw = Delta.SizeSquared() > 1.f ? static_cast<float>(Delta.Rotation().Yaw) : Yaw;
	}
	FString Reason;
	if (Scenario->MoveForce(Force, Target, Yaw, &Reason))
	{
		SetCommandFeedback(bShift ? TEXT("Aufstellung: ausgerichtet") : TEXT("Aufstellung: versetzt"));
	}
	else
	{
		SetCommandFeedback(FString::Printf(TEXT("Aufstellung: %s"), *Reason));
	}
}

// ------------------------------------------------------------------ Einheitenpanel (Kapitel UP)

const FMilSelectionStats& AMilPlayerController::GetSelectionStats() const
{
	if (!CachedStats.IsValid())
	{
		CachedStats = MakeShared<FMilSelectionStats>();
	}
	// Neu rechnen, wenn die Zeit um ist oder sich die Auswahl geaendert hat. Die Auswahl erkennen wir an Zahl
	// der Soldaten, Zahl der Fahrzeuge und der ersten Kennung - das genuegt und kostet nichts.
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	const TArray<FMilUnitId>& Units = SelectionComponent ? SelectionComponent->GetSelection().GetUnits() : TArray<FMilUnitId>();
	const int32 NumUnits = Units.Num();
	const int32 NumVehicles = SelectionComponent ? SelectionComponent->GetSelectedVehicles().Num() : 0;
	const uint32 First = NumUnits > 0 ? Units[0].Value : 0u;
	const bool bChanged = NumUnits != CachedStatsUnits || NumVehicles != CachedStatsVehicles || First != CachedStatsFirstUnit;
	if (bChanged || CachedStatsTime < 0.0 || Now - CachedStatsTime >= SelectionStatsInterval)
	{
		ComputeSelectionStats(*CachedStats);
		CachedStatsTime = Now;
		CachedStatsUnits = NumUnits;
		CachedStatsVehicles = NumVehicles;
		CachedStatsFirstUnit = First;
	}
	return *CachedStats;
}

void AMilPlayerController::ComputeSelectionStats(FMilSelectionStats& Out) const
{
	Out = FMilSelectionStats();
	const UWorld* World = GetWorld();
	const UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!UnitSys || !Orgs || !SelectionComponent)
	{
		return;
	}
	const TArray<FMilUnitId>& Selected = SelectionComponent->GetSelection().GetUnits();
	const TArray<FMilVehicleId>& Vehicles = SelectionComponent->GetSelectedVehicles();
	if (Selected.IsEmpty() && Vehicles.IsEmpty())
	{
		return;
	}
	Out.bValid = true;
	const FMilUnitStore& Store = UnitSys->GetStore();
	// Spieltest 2026-11-27: Ausgefallene sind nicht mehr waehlbar. Damit Soll und Verluste stimmen, zaehlen die
	// Ausgefallenen eines Verbands mit, dessen handlungsfaehige Soldaten alle gewaehlt sind.
	TArray<FMilUnitId> Units = Selected;
	{
		const FMilOrganizationModel& Model = Orgs->GetModel();
		const TSet<FMilUnitId> SelectedSet(Selected);
		TSet<FMilOrgId> Candidates;
		for (const FMilUnitId Unit : Selected)
		{
			for (FMilOrgId Org = Model.GetOrgOfUnit(Unit); Org.IsValid() && !Candidates.Contains(Org);)
			{
				Candidates.Add(Org);
				const FMilOrgNode* Node = Model.FindOrg(Org);
				Org = Node ? Node->Parent : FMilOrgId();
			}
		}
		TSet<FMilUnitId> Fallen;
		for (const FMilOrgId Org : Candidates)
		{
			TArray<FMilUnitId> OrgUnits;
			Model.CollectUnitsRecursive(Org, OrgUnits);
			bool bAllActing = true;
			for (const FMilUnitId Unit : OrgUnits)
			{
				if (Store.CanAct(Unit) && !SelectedSet.Contains(Unit))
				{
					bAllActing = false;
					break;
				}
			}
			if (bAllActing)
			{
				for (const FMilUnitId Unit : OrgUnits)
				{
					if (!Store.CanAct(Unit) && !SelectedSet.Contains(Unit))
					{
						Fallen.Add(Unit);
					}
				}
			}
		}
		Units.Append(Fallen.Array());
	}
	const UMilCoverSubsystem* Cover = World->GetSubsystem<UMilCoverSubsystem>();
	// Die Bruchschwelle steht je Einheitentyp in den Werten der Einheit (FMilUnitStats::Morale)

	// --- Kopf: vollstaendig gewaehlte oberste Verbaende ---
	TArray<FMilOrgId> Covered;
	Orgs->GetModel().FindTopOrgsFullyCovered(Units, Covered);
	if (Covered.Num() == 1)
	{
		if (const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Covered[0]))
		{
			Out.Name = Node->Name;
			Out.Echelon = Node->Echelon;
			Out.Branch = Node->Branch;
			Out.Faction = Node->Faction;
		}
	}
	else if (Covered.Num() > 1)
	{
		Out.Name = FString::Printf(TEXT("%d Verbaende"), Covered.Num());
	}
	else
	{
		Out.Name = FString::Printf(TEXT("%d Soldaten"), Units.Num());
	}

	// --- Ein Durchlauf ueber die Auswahl: Staerke, Zustand, Munition ---
	const UMilUnitSubsystem::FStrength Strength = UnitSys->ComputeStrength(Units);
	Out.Target = Strength.Target;
	Out.Active = Strength.Active;
	Out.Wounded = Strength.Wounded;
	Out.Incapacitated = Strength.Incapacitated;
	Out.Dead = Strength.Dead;
	Out.Captured = Strength.Captured;

	float MoraleSum = 0.f, SuppressionSum = 0.f, AmmoSum = 0.f, FatigueSum = 0.f;
	int32 Counted = 0, AmmoCounted = 0;
	TMap<FGameplayTag, int32> PostureCount;
	// Die Nummer der Einheit wird **einmal** aufgeloest, danach laufen alle Werte ueber den Index in die
	// Fragment-Arrays. Mit je einem Find... je Wert waren es neun Tabellenzugriffe pro Soldat; bei 500
	// Gewaehlten lag die Aktualisierung damit genau auf dem Budget von 0,2 ms (UP-M4).
	const TConstArrayView<FMilUnitHealth> HealthView = Store.GetHealth();
	const TConstArrayView<FMilUnitMorale> MoraleView = Store.GetMorale();
	const TConstArrayView<FMilUnitStats> StatsView = Store.GetStats();
	const TConstArrayView<FMilUnitPosture> PostureView = Store.GetPostures();
	const TConstArrayView<FMilUnitWeaponState> WeaponView = Store.GetWeaponStates();
	const TConstArrayView<FMilWeaponStats> WeaponStatsView = Store.GetWeaponStats();
	const TConstArrayView<FMilUnitCombat> CombatView = Store.GetCombat();
	const TConstArrayView<FMilUnitSecondary> SecondaryView = Store.GetSecondary();
	const TConstArrayView<FMilUnitFatigue> FatigueView = Store.GetFatigue();
	for (const FMilUnitId Unit : Units)
	{
		const int32 Index = Store.IndexOf(Unit);
		// Nur die Handlungsfaehigen zaehlen fuer die Anteile - sonst zieht ein Gefallener den Schnitt
		if (Index == INDEX_NONE || !MilSim::Health::CanAct(HealthView[Index]))
		{
			continue;
		}
		++Counted;
		{
			const FMilUnitMorale& Morale = MoraleView[Index];
			MoraleSum += Morale.Morale;
			SuppressionSum += Morale.Suppression;
			Out.Broken += Morale.Morale < StatsView[Index].Morale.BrokenMorale ? 1 : 0;
		}
		PostureCount.FindOrAdd(PostureView[Index].Current) += 1;
		if (Cover && Cover->IsInCover(Unit))
		{
			++Out.InCover;
		}
		{
			const FMilUnitWeaponState& Weapon = WeaponView[Index];
			const int32 PerMagazine = WeaponStatsView[Index].MagazineCapacity;
			if (PerMagazine > 0 && !Weapon.Magazines.IsEmpty())
			{
				int32 Rounds = 0;
				for (const int32 InMagazine : Weapon.Magazines)
				{
					Rounds += InMagazine;
					Out.FullMagazines += InMagazine >= PerMagazine ? 1 : 0;
				}
				AmmoSum += static_cast<float>(Rounds) / (PerMagazine * Weapon.Magazines.Num());
				++AmmoCounted;
			}
		}
		Out.Grenades += CombatView[Index].Grenades;
		{
			const FMilUnitSecondary& Secondary = SecondaryView[Index];
			Out.SecondaryAmmo += Secondary.Ammo;
			if (Out.SecondaryName.IsEmpty() && Secondary.Weapon)
			{
				Out.SecondaryName = Secondary.Weapon->DisplayName.IsEmpty()
					? Secondary.Weapon->GetName() : Secondary.Weapon->DisplayName.ToString();
			}
		}
		Out.bHasFatigue = true;
		FatigueSum += FatigueView[Index].Value;
		if (Out.ExperienceLevel.IsEmpty())
		{
			Out.ExperienceLevel = UnitSys->GetExperienceName(Unit);
		}
	}
	if (Counted > 0)
	{
		Out.Morale = MoraleSum / Counted;
		Out.Suppression = SuppressionSum / Counted;
		Out.Fatigue = FatigueSum / Counted;
	}
	Out.AmmoFraction = AmmoCounted > 0 ? AmmoSum / AmmoCounted : 1.f;
	int32 MostCommon = 0;
	for (const TPair<FGameplayTag, int32>& Pair : PostureCount)
	{
		if (Pair.Value > MostCommon)
		{
			MostCommon = Pair.Value;
			Out.Posture = Pair.Key;
		}
	}

	// --- Fahrzeuge ---
	if (const UMilVehicleSubsystem* VehicleSys = World->GetSubsystem<UMilVehicleSubsystem>())
	{
		const FMilVehicleStore& VStore = VehicleSys->GetStore();
		float FuelSum = 0.f;
		int32 FuelCounted = 0;
		for (const FMilVehicleId Vehicle : Vehicles)
		{
			const int32 Index = VStore.IndexOf(Vehicle);
			if (Index == INDEX_NONE)
			{
				continue;
			}
			++Out.Vehicles;
			const FMilVehicleState& State = VStore.GetStates()[Index];
			Out.VehiclesReady += State.bDestroyed ? 0 : 1;
			if (const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[Index]; Definition && Definition->Fuel.Capacity > 0.f)
			{
				FuelSum += FMath::Clamp(State.Fuel / Definition->Fuel.Capacity, 0.f, 1.f);
				++FuelCounted;
			}
		}
		if (FuelCounted > 0)
		{
			Out.bHasFuel = true;
			Out.FuelFraction = FuelSum / FuelCounted;
		}
	}

	// --- Versorgung, Auftrag, Taktik, Einsatzregel ---
	if (const UMilLogisticsSubsystem* Logistics = World->GetSubsystem<UMilLogisticsSubsystem>())
	{
		for (const FMilOrgId Org : Covered)
		{
			const FMilOrgSupplyStatus Supply = Logistics->GetOrgSupplyStatus(Org);
			Out.bSupplyLow |= Supply.bNeedsAmmo || Supply.bNeedsFuel;
		}
	}
	// Taktisches Profil (UT-M1): das wirksame Profil der gewaehlten Verbaende, "gemischt", wenn sie verschiedene haben
	{
		const UMilTacticalProfile* Common = nullptr;
		bool bFirst = true;
		for (const FMilOrgId Org : Covered)
		{
			const UMilTacticalProfile* Profile = Orgs->GetEffectiveProfile(Org);
			if (bFirst)
			{
				Common = Profile;
				bFirst = false;
			}
			else if (Profile != Common)
			{
				Out.bMixedProfile = true;
			}
		}
		if (bFirst && !Units.IsEmpty())
		{
			Common = Orgs->GetProfileOfUnit(Units[0]);	// Auswahl ohne vollstaendigen Verband
		}
		if (!Out.bMixedProfile && Common)
		{
			Out.ProfileName = Common->DisplayName.IsEmpty() ? Common->GetName() : Common->DisplayName.ToString();
		}
	}

	if (const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>(); Orders && Covered.Num() == 1)
	{
		if (const FMilOrder* Order = Orders->FindLastOrderOfOrg(Covered[0]); Order && !Order->IsFinished())
		{
			FString Type = Order->Type.ToString();
			Type.Split(TEXT("."), nullptr, &Type, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
			Out.OrderText = FString::Printf(TEXT("%s (%d:%02d)"), *Type,
				FMath::FloorToInt(Order->ElapsedSeconds / 60.f), FMath::FloorToInt(Order->ElapsedSeconds) % 60);
		}
	}
	// N-1 (FK, UT-M10): Verband quert gerade eine Engstelle (Bruecke oder Furt) in Reihe
	if (const UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>(); Formations && Formations->NumActiveDefiles() > 0)
	{
		for (const FMilUnitId Unit : Units)
		{
			if (Formations->IsUnitInDefile(Unit))
			{
				Out.OrderText = Out.OrderText.IsEmpty() ? FString(TEXT("quert Bruecke")) : Out.OrderText + TEXT(" - quert Bruecke");
				break;
			}
		}
	}
	if (const UMilTacticSubsystem* Tactics = World->GetSubsystem<UMilTacticSubsystem>(); Tactics && !Units.IsEmpty())
	{
		if (const FMilTacticOperation* Operation = Tactics->FindOperationOfUnit(Units[0]))
		{
			Out.TacticText = Tactics->DescribeOperation(*Operation);
		}
	}
	if (const UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>(); Commands && !Units.IsEmpty())
	{
		Out.ROEText = Commands->DescribeROE(Units[0]);
	}

	// --- Mehrfachauswahl: eine Zeile je Verband mit seinem schlechtesten Wert ---
	if (Covered.Num() > 1)
	{
		for (const FMilOrgId Org : Covered)
		{
			const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Org);
			if (!Node)
			{
				continue;
			}
			TArray<FMilUnitId> OrgUnits;
			Orgs->GetModel().CollectUnitsRecursive(Org, OrgUnits);
			const UMilUnitSubsystem::FStrength OrgStrength = UnitSys->ComputeStrength(OrgUnits);
			FMilSelectionOrgRow& Row = Out.Orgs.AddDefaulted_GetRef();
			Row.Org = Org;
			Row.Name = Node->Name;
			Row.Active = OrgStrength.Active;
			Row.Target = OrgStrength.Target;

			float MoraleOrg = 0.f, AmmoOrg = 0.f;
			int32 MoraleCount = 0, AmmoCount = 0;
			for (const FMilUnitId Unit : OrgUnits)
			{
				if (!Store.CanAct(Unit))
				{
					continue;
				}
				if (const FMilUnitMorale* Morale = Store.FindMorale(Unit))
				{
					MoraleOrg += Morale->Morale;
					++MoraleCount;
				}
				const FMilUnitWeaponState* Weapon = Store.FindWeaponState(Unit);
				const FMilWeaponStats* Stats = Store.FindWeaponStats(Unit);
				if (Weapon && Stats && Stats->MagazineCapacity > 0 && !Weapon->Magazines.IsEmpty())
				{
					int32 Rounds = 0;
					for (const int32 InMagazine : Weapon->Magazines)
					{
						Rounds += InMagazine;
					}
					AmmoOrg += static_cast<float>(Rounds) / (Stats->MagazineCapacity * Weapon->Magazines.Num());
					++AmmoCount;
				}
			}
			// Der schlechteste der drei Anteile steht in der Zeile - so ist zu sehen, wer in Not ist
			Row.WorstValue = OrgStrength.Fraction();
			Row.WorstLabel = TEXT("Staerke");
			if (MoraleCount > 0 && MoraleOrg / MoraleCount < Row.WorstValue)
			{
				Row.WorstValue = MoraleOrg / MoraleCount;
				Row.WorstLabel = TEXT("Moral");
			}
			if (AmmoCount > 0 && AmmoOrg / AmmoCount < Row.WorstValue)
			{
				Row.WorstValue = AmmoOrg / AmmoCount;
				Row.WorstLabel = TEXT("Munition");
			}
		}
		Out.Orgs.Sort([](const FMilSelectionOrgRow& A, const FMilSelectionOrgRow& B) { return A.WorstValue < B.WorstValue; });
	}
}

FString AMilPlayerController::CycleTacticalProfile()
{
	UWorld* World = GetWorld();
	UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!Orgs || !SelectionComponent)
	{
		return FString();
	}
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	if (!Settings || Settings->TacticalProfiles.IsEmpty())
	{
		return FString();
	}
	TArray<FMilOrgId> Covered;
	Orgs->GetModel().FindTopOrgsFullyCovered(SelectionComponent->GetSelection().GetUnits(), Covered);
	if (Covered.IsEmpty())
	{
		return FString();	// ohne vollstaendig gewaehlten Verband gibt es nichts zu setzen
	}
	// Reihum durch die Vorlagen: ausgehend vom Profil des ersten gewaehlten Verbandes
	const UMilTacticalProfile* Current = Orgs->GetEffectiveProfile(Covered[0]);
	int32 Index = INDEX_NONE;
	for (int32 i = 0; i < Settings->TacticalProfiles.Num(); ++i)
	{
		if (Settings->TacticalProfiles[i].Get() == Current || Settings->TacticalProfiles[i].ToSoftObjectPath() == FSoftObjectPath(Current))
		{
			Index = i;
			break;
		}
	}
	const UMilTacticalProfile* Next = nullptr;
	for (int32 Step = 1; Step <= Settings->TacticalProfiles.Num() && !Next; ++Step)
	{
		const int32 At = (Index + Step) % Settings->TacticalProfiles.Num();
		Next = Settings->TacticalProfiles[At].LoadSynchronous();
	}
	if (!Next)
	{
		return FString();
	}
	for (const FMilOrgId Org : Covered)
	{
		Orgs->SetProfile(Org, Next);
	}
	// Die Einsatzregel haengt am Profil - sie muss sofort nachziehen
	if (UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>())
	{
		Commands->RefreshROE(SelectionComponent->GetSelection().GetUnits());
	}
	CachedStatsTime = -1.0;	// Panel sofort auffrischen
	return Next->DisplayName.IsEmpty() ? Next->GetName() : Next->DisplayName.ToString();
}

FString AMilPlayerController::DescribeAttackVariant(EMilAttackVariant Variant)
{
	switch (Variant)
	{
	case EMilAttackVariant::Cautious: return TEXT("vorsichtig");
	case EMilAttackVariant::Wide:     return TEXT("breit");
	case EMilAttackVariant::Focused:  return TEXT("Schwerpunkt");
	case EMilAttackVariant::ToLine:   return TEXT("bis Linie");
	case EMilAttackVariant::AndHold:  return TEXT("und halten");
	default:                          return TEXT("direkt");
	}
}

void AMilPlayerController::CycleMarchType()
{
	const uint8 Next = (static_cast<uint8>(MarchType) + 1) % (static_cast<uint8>(EMilMarchType::Combat) + 1);
	MarchType = static_cast<EMilMarchType>(Next);
	SetCommandFeedback(FString::Printf(TEXT("Marschart: %s"), MilSim::March::MarchName(MarchType)));
	CachedStatsTime = -1.0;	// Panel sofort auffrischen
}

void AMilPlayerController::CycleWithdrawVariant()
{
	const uint8 Next = (static_cast<uint8>(WithdrawVariant) + 1) % (static_cast<uint8>(EMilWithdrawVariant::Infiltrate) + 1);
	WithdrawVariant = static_cast<EMilWithdrawVariant>(Next);
	SetCommandFeedback(FString::Printf(TEXT("Ausweichen: %s"), MilSim::Withdraw::VariantName(WithdrawVariant)));
	CachedStatsTime = -1.0;	// Panel sofort auffrischen
}

void AMilPlayerController::CycleDefenceVariant()
{
	const uint8 Next = (static_cast<uint8>(DefenceVariant) + 1) % (static_cast<uint8>(EMilDefenceVariant::Reverse) + 1);
	DefenceVariant = static_cast<EMilDefenceVariant>(Next);
	SetCommandFeedback(FString::Printf(TEXT("Verteidigungsart: %s"), MilSim::Defence::VariantName(DefenceVariant)));
	CachedStatsTime = -1.0;	// Panel sofort auffrischen
}

void AMilPlayerController::CycleAttackVariant()
{
	const uint8 Next = (static_cast<uint8>(AttackVariant) + 1) % (static_cast<uint8>(EMilAttackVariant::AndHold) + 1);
	AttackVariant = static_cast<EMilAttackVariant>(Next);
	SetCommandFeedback(FString::Printf(TEXT("Angriffsart: %s"), *DescribeAttackVariant(AttackVariant)));
	CachedStatsTime = -1.0;	// Panel sofort auffrischen
}

bool AMilPlayerController::GetFormationPreview(TArray<FVector>& OutPositions, FVector& OutTarget) const
{
	float Yaw = 0.f;
	TArray<FVector> Vehicles;
	TArray<FVector2D> Sizes;
	return GetFormationPreview(OutPositions, OutTarget, Yaw, Vehicles, Sizes);
}

bool AMilPlayerController::GetFormationPreview(TArray<FVector>& OutPositions, FVector& OutTarget, float& OutYaw,
	TArray<FVector>& OutVehicles, TArray<FVector2D>& OutVehicleSizes) const
{
	OutPositions.Reset();
	OutVehicles.Reset();
	OutVehicleSizes.Reset();
	const UWorld* World = GetWorld();
	const UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	const UMilFormationSubsystem* Formations = World ? World->GetSubsystem<UMilFormationSubsystem>() : nullptr;
	if (!Units || !Orgs || !Formations || !SelectionComponent
		|| (SelectionComponent->GetSelection().IsEmpty() && SelectionComponent->GetSelectedVehicles().IsEmpty()))
	{
		return false;
	}
	// Ziel: der Ort unter dem Mauszeiger (derselbe Kontext, den der Klick benutzen wuerde); beim Ziehen der Druckpunkt
	FMilContextResult Context;
	FMilUnitId ContextUnit;
	FVector Cursor;
	if (!ResolveCursorContext(Context, ContextUnit, Cursor))
	{
		return false;
	}
	if (!bCommandDrag && (!Context.bValid || Context.bUsesTargetUnit || Context.bUsesTargetVehicle))
	{
		return false;	// nur fuer Bodenziele - bei einem Zielobjekt gibt es keine Formation zu zeigen
	}
	const FVector Location = bCommandDrag ? CommandDragAnchor : Cursor;
	OutTarget = Location;

	const FMilUnitStore& Store = Units->GetStore();
	const TArray<FMilUnitId>& Selected = SelectionComponent->GetSelection().GetUnits();
	FVector Centroid = Location;
	const bool bHasUnits = Store.ComputeCentroid(Selected, Centroid);
	// Front: aus dem Ziehen bzw. Strg + Mausrad, sonst vom jetzigen Schwerpunkt zum Ziel - wie beim Marschbefehl
	float Facing = 0.f;
	if (!ComputeMoveFacing(Location, Cursor, Facing))
	{
		const FVector ToTarget = (Location - Centroid) * FVector(1.f, 1.f, 0.f);
		Facing = ToTarget.SizeSquared() > 1.f ? ToTarget.Rotation().Yaw : bHasUnits ? Store.FindTransform(Selected[0])->Yaw : 0.f;
	}
	OutYaw = Facing;
	// Spieltest 2026-11-16: Aufgesessene Soldaten fahren mit - sie bekommen keinen eigenen Platz am Ziel, ihr Fahrzeug
	// erscheint dafuer in der Vorschau (auch wenn nur die Soldaten gewaehlt sind)
	const UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
	const UMilVehicleSubsystem* VehicleSys = World->GetSubsystem<UMilVehicleSubsystem>();
	auto IsMounted = [Crew](FMilUnitId Unit) { return Crew && Crew->IsMounted(Unit); };
	TArray<FMilVehicleId> PreviewVehicles(SelectionComponent->GetSelectedVehicles());
	bool bAnyDismounted = false;
	for (const FMilUnitId Unit : Selected)
	{
		if (!IsMounted(Unit))
		{
			bAnyDismounted = true;
		}
		else if (VehicleSys)
		{
			const FMilVehicleId Vehicle = VehicleSys->FindVehicleOfUnit(Unit);
			if (Vehicle.IsValid())
			{
				PreviewVehicles.AddUnique(Vehicle);
			}
		}
	}
	// Fahrzeuge (Vorschau): nebeneinander quer zur Front wie beim Fahrbefehl; folgen sie einer abgesessenen Gruppe,
	// halten sie 20 m dahinter
	if (VehicleSys)
	{
		TArray<FVector2D> Sizes;
		for (const FMilVehicleId Vehicle : PreviewVehicles)
		{
			const int32 Index = VehicleSys->GetStore().IndexOf(Vehicle);
			if (Index != INDEX_NONE && !VehicleSys->GetStore().GetStates()[Index].bDestroyed)
			{
				const FVector D = VehicleSys->GetStore().GetDefinitions()[Index]->Dimensions;
				Sizes.Add(FVector2D(D.X, D.Y));
			}
		}
		float Spacing = 0.f;
		for (const FVector2D& Size : Sizes)
		{
			Spacing = FMath::Max(Spacing, static_cast<float>(Size.Y) + 600.f);
		}
		const FVector Forward = FRotator(0.f, Facing, 0.f).Vector();
		const FVector Right(-Forward.Y, Forward.X, 0.f);
		const float Back = bAnyDismounted ? 2000.f : 0.f;
		for (int32 k = 0; k < Sizes.Num(); ++k)
		{
			OutVehicles.Add(Location + Right * ((k - (Sizes.Num() - 1) * 0.5f) * Spacing) - Forward * Back);
			OutVehicleSizes.Add(Sizes[k]);
		}
	}
	if (!bHasUnits || !bAnyDismounted)
	{
		return !OutVehicles.IsEmpty();
	}

	TArray<FMilOrgId> Covered;
	Orgs->GetModel().FindTopOrgsFullyCovered(Selected, Covered);
	const auto ParamsLookup = [Formations](FMilOrgId Org) { return Formations->GetParamsForOrg(Org); };
	const auto IsAvailable = [&Store, &IsMounted](FMilUnitId Unit) { return Store.CanAct(Unit) && !IsMounted(Unit); };

	TSet<FMilUnitId> Shown;
	for (const FMilOrgId Org : Covered)
	{
		const MilSim::Formation::FOrgFormation Formation =
			MilSim::Formation::ComputeOrgFormation(Orgs->GetModel(), Org, ParamsLookup, IsAvailable);
		for (const TPair<FMilUnitId, FVector2D>& Pair : Formation.UnitOffsets)
		{
			// Offsets liegen relativ zum Anker in Formationskoordinaten; auf das Ziel drehen und legen
			const FVector Rotated = MilSim::Formation::RotateOffset(Pair.Value - Formation.Center, Facing);
			OutPositions.Add(Location + FVector(Rotated.X, Rotated.Y, 0.f));
			Shown.Add(Pair.Key);
		}
	}
	// Einzelne Soldaten ohne vollstaendig gewaehlten Verband: nebeneinander um das Ziel
	TArray<FMilUnitId> Loose;
	for (const FMilUnitId Unit : Selected)
	{
		if (!Shown.Contains(Unit) && Store.CanAct(Unit) && !IsMounted(Unit))
		{
			Loose.Add(Unit);
		}
	}
	if (!Loose.IsEmpty())
	{
		const float Spacing = GetDefault<UMilSimSettings>()->FormationSpacing;
		const float Half = (Loose.Num() - 1) * Spacing * 0.5f;
		for (int32 i = 0; i < Loose.Num(); ++i)
		{
			const FVector Rotated = MilSim::Formation::RotateOffset(FVector2D(0.f, i * Spacing - Half), Facing);
			OutPositions.Add(Location + FVector(Rotated.X, Rotated.Y, 0.f));
		}
	}
	return !OutPositions.IsEmpty() || !OutVehicles.IsEmpty();
}

namespace
{
	// Gemeinsame Hilfe: Einstellung aller vollstaendig gewaehlten Verbaende aendern
	template <typename TFunc>
	void ForEachSelectedOrgAdjust(const UMilOrganizationSubsystem* Orgs, UMilOrganizationSubsystem* OrgsMutable,
		TConstArrayView<FMilUnitId> Units, TFunc&& Change)
	{
		if (!Orgs || !OrgsMutable)
		{
			return;
		}
		TArray<FMilOrgId> Covered;
		Orgs->GetModel().FindTopOrgsFullyCovered(Units, Covered);
		for (const FMilOrgId Org : Covered)
		{
			FMilFormationAdjust Adjust = Orgs->GetModel().GetOrgFormationAdjust(Org);
			Change(Adjust);
			OrgsMutable->GetModelMutable().SetOrgFormationAdjust(Org, Adjust);
		}
	}

	// Spieltest 2026-11-16 ("Abstaende zwischen und in den Einheiten"): wie oben, aber fuer die gewaehlten Verbaende
	// und alle ihre Teileinheiten bis zur Gruppe
	template <typename TFunc>
	void ForEachSelectedOrgAdjustRecursive(UMilOrganizationSubsystem* Orgs, TConstArrayView<FMilUnitId> Units, TFunc&& Change)
	{
		if (!Orgs)
		{
			return;
		}
		TArray<FMilOrgId> Queue;
		Orgs->GetModel().FindTopOrgsFullyCovered(Units, Queue);
		for (int32 k = 0; k < Queue.Num() && k < 100000; ++k)
		{
			FMilFormationAdjust Adjust = Orgs->GetModel().GetOrgFormationAdjust(Queue[k]);
			Change(Adjust);
			Orgs->GetModelMutable().SetOrgFormationAdjust(Queue[k], Adjust);
			if (const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Queue[k]))
			{
				Queue.Append(Node->Children);
			}
		}
	}
}

void AMilPlayerController::AdjustFormationWidth(float Factor)
{
	UMilOrganizationSubsystem* Orgs = GetWorld() ? GetWorld()->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!Orgs || !SelectionComponent)
	{
		return;
	}
	ForEachSelectedOrgAdjust(Orgs, Orgs, SelectionComponent->GetSelection().GetUnits(),
		[Factor](FMilFormationAdjust& Adjust) { Adjust.WidthScale = FMath::Clamp(Adjust.WidthScale * Factor, 0.25f, 4.f); });
	MarkFormationChanged();
}

void AMilPlayerController::AdjustFormationDepth(float Factor)
{
	UMilOrganizationSubsystem* Orgs = GetWorld() ? GetWorld()->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!Orgs || !SelectionComponent)
	{
		return;
	}
	ForEachSelectedOrgAdjust(Orgs, Orgs, SelectionComponent->GetSelection().GetUnits(),
		[Factor](FMilFormationAdjust& Adjust) { Adjust.DepthScale = FMath::Clamp(Adjust.DepthScale * Factor, 0.25f, 4.f); });
	MarkFormationChanged();
}

void AMilPlayerController::AdjustFormationSpacing(float Factor)
{
	UMilOrganizationSubsystem* Orgs = GetWorld() ? GetWorld()->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!Orgs || !SelectionComponent)
	{
		return;
	}
	ForEachSelectedOrgAdjustRecursive(Orgs, SelectionComponent->GetSelection().GetUnits(),
		[Factor](FMilFormationAdjust& Adjust) { Adjust.SpacingScale = FMath::Clamp(Adjust.SpacingScale * Factor, 0.25f, 4.f); });
	MarkFormationChanged();
}

void AMilPlayerController::CycleFormationFocus()
{
	UMilOrganizationSubsystem* Orgs = GetWorld() ? GetWorld()->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!Orgs || !SelectionComponent)
	{
		return;
	}
	ForEachSelectedOrgAdjust(Orgs, Orgs, SelectionComponent->GetSelection().GetUnits(), [](FMilFormationAdjust& Adjust)
	{
		Adjust.Focus = Adjust.Focus == EMilFormationFocus::Center ? EMilFormationFocus::Left
			: Adjust.Focus == EMilFormationFocus::Left ? EMilFormationFocus::Right : EMilFormationFocus::Center;
	});
	MarkFormationChanged();
}

void AMilPlayerController::ResetFormationAdjust()
{
	UMilOrganizationSubsystem* Orgs = GetWorld() ? GetWorld()->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!Orgs || !SelectionComponent)
	{
		return;
	}
	ForEachSelectedOrgAdjustRecursive(Orgs, SelectionComponent->GetSelection().GetUnits(),
		[](FMilFormationAdjust& Adjust) { Adjust = FMilFormationAdjust(); });
	MarkFormationChanged(TEXT("Formation zurueckgesetzt"));
}

void AMilPlayerController::MarkFormationChanged(const TCHAR* Message)
{
	// Die Sollplaetze stehen zwischengespeichert, bis das Formationssystem sie neu berechnet. Ohne diesen
	// Anstoss aendert sich an der Aufstellung nichts, obwohl der Wert gesetzt ist - die Knoepfe taten dann
	// scheinbar nichts (Spieltest 2026-10-27).
	if (UMilFormationSubsystem* Formations = GetWorld() ? GetWorld()->GetSubsystem<UMilFormationSubsystem>() : nullptr)
	{
		Formations->MarkDirty();
	}
	SetCommandFeedback(Message ? FString(Message) : DescribeFormationAdjust());
	CachedStatsTime = -1.0;	// Panel sofort auffrischen
}

FString AMilPlayerController::DescribeFormationAdjust() const
{
	const UMilOrganizationSubsystem* Orgs = GetWorld() ? GetWorld()->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!Orgs || !SelectionComponent)
	{
		return FString();
	}
	TArray<FMilOrgId> Covered;
	Orgs->GetModel().FindTopOrgsFullyCovered(SelectionComponent->GetSelection().GetUnits(), Covered);
	if (Covered.IsEmpty())
	{
		return FString();
	}
	const FMilFormationAdjust Adjust = Orgs->GetModel().GetOrgFormationAdjust(Covered[0]);
	if (Adjust.IsDefault())
	{
		return FString();
	}
	TArray<FString> Parts;
	if (Adjust.WidthScale != 1.f) { Parts.Add(FString::Printf(TEXT("Breite %.0f %%"), Adjust.WidthScale * 100.f)); }
	if (Adjust.DepthScale != 1.f) { Parts.Add(FString::Printf(TEXT("Tiefe %.0f %%"), Adjust.DepthScale * 100.f)); }
	if (Adjust.SpacingScale != 1.f) { Parts.Add(FString::Printf(TEXT("Abstand %.0f %%"), Adjust.SpacingScale * 100.f)); }
	if (Adjust.Focus != EMilFormationFocus::Center)
	{
		Parts.Add(Adjust.Focus == EMilFormationFocus::Left ? TEXT("Schwerpunkt links") : TEXT("Schwerpunkt rechts"));
	}
	if (!Adjust.bKeepFormation) { Parts.Add(TEXT("loest am Ziel auf")); }
	return FString::Join(Parts, TEXT(" · "));
}
