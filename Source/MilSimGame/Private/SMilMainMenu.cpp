#include "SMilMainMenu.h"
#include "Engine/Texture2D.h"
#include "MilSettlement.h"
#include "MilStructure.h"
#include "Framework/Application/SlateApplication.h"
#include "MilEngineeringSubsystem.h"
#include "MilLineSimplify.h"
#include "MilWorldDescription.h"
#include "MilWorldGenerator.h"
#include "MilWorldPreview.h"
#include "Widgets/Images/SImage.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/STableRow.h"
#include "MilForceCatalog.h"
#include "SMilForceSelect.h"
#include "MilRealData.h"
#include "MilSaveGame.h"
#include "MilOrgTemplate.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilStrategy.h"

namespace
{
	const FLinearColor TitleColor(1.f, 0.85f, 0.4f);
	const FLinearColor TextColor(0.85f, 0.85f, 0.85f);
	const FLinearColor DimColor(0.55f, 0.55f, 0.55f);

	TSharedRef<SWidget> Title(const FString& Text, int32 Size = 18)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(FCoreStyle::GetDefaultFontStyle("Bold", Size)).ColorAndOpacity(TitleColor);
	}

	TSharedRef<SWidget> Label(const FString& Text, FLinearColor Color = TextColor)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).ColorAndOpacity(Color).AutoWrapText(true);
	}

	TSharedRef<SButton> Button(const FString& Text, TFunction<void()> OnClick, float MinWidth = 220.f)
	{
		return SNew(SButton)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(SBox).MinDesiredWidth(MinWidth).Padding(FMargin(6.f, 3.f))
				[
					SNew(STextBlock).Text(FText::FromString(Text))
				]
			];
	}

	FString EchelonName(const FGameplayTag& Tag)
	{
		const FString Name = Tag.ToString();
		return Name.EndsWith(TEXT("Company")) ? TEXT("Kompanie") : Name.EndsWith(TEXT("Battalion")) ? TEXT("Bataillon") : Name.EndsWith(TEXT("Brigade")) ? TEXT("Brigade")
			: Name.EndsWith(TEXT("Platoon")) ? TEXT("Zug") : Name.EndsWith(TEXT("Squad")) ? TEXT("Gruppe") : Name.EndsWith(TEXT("Fireteam")) ? TEXT("Trupp") : Name;
	}

	const TCHAR* Branches[] = { TEXT("Mechanized"), TEXT("Armor"), TEXT("Infantry"), TEXT("Recon"), TEXT("Artillery"), TEXT("Engineer"), TEXT("AirDefense"),
		TEXT("Logistics"), TEXT("Command") };
	const TCHAR* Echelons[] = { TEXT("Company"), TEXT("Battalion"), TEXT("Brigade") };
}

void SMilMainMenu::Construct(const FArguments& InArgs)
{
	GameInstance = InArgs._GameInstance;
	PlayerController = InArgs._PlayerController;
	OnBack = InArgs._OnBack;
	LoadMaps();
	Setup = FMilScenarioSetup::MakeDefault(MapPaths.IsEmpty() ? FString() : MapPaths[0]);
	SelectedMap = MapPaths.IsEmpty() ? INDEX_NONE : 0;
	Draft.Echelon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Echelon.Battalion"));
	Draft.Branch = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Branch.Mechanized"));
	Draft.Faction = Setup.Sides[0].Faction;
	Draft.Name = TEXT("Kampfgruppe");
	Draft.ShortName = TEXT("KpfGrp");
	RefreshCatalog();

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.04f, 0.05f, 0.06f, 0.97f))
		.Padding(FMargin(32.f, 24.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				SAssignNew(Switcher, SWidgetSwitcher)
				+ SWidgetSwitcher::Slot()[BuildStart()]
				+ SWidgetSwitcher::Slot()[BuildMap()]
				+ SWidgetSwitcher::Slot()[BuildForceSelect(0)]
				+ SWidgetSwitcher::Slot()[BuildBuilder()]
				+ SWidgetSwitcher::Slot()[BuildOptions()]
				+ SWidgetSwitcher::Slot()[BuildStrategy()]
				+ SWidgetSwitcher::Slot()[BuildLoad()]
				+ SWidgetSwitcher::Slot()[BuildEditor()]
				+ SWidgetSwitcher::Slot()[BuildForceSelect(1)]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
			[
				SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(Status); }).ColorAndOpacity(FLinearColor(1.f, 0.6f, 0.3f))
			]
		]
	];
	Show(EScreen::Start);
}

void SMilMainMenu::Show(EScreen Screen)
{
	// EA-M3: Einheitenauswahl liest Katalog und eigene Zusammenstellungen beim Oeffnen neu
	if ((Screen == EScreen::Forces || Screen == EScreen::ForcesRed) && ForceSelect[Screen == EScreen::Forces ? 0 : 1].IsValid())
	{
		ForceSelect[Screen == EScreen::Forces ? 0 : 1]->Refresh();
	}
	if (Screen == EScreen::Map && MapBox.IsValid())
	{
		// Auswahl neu zeichnen
		MapBox->ClearChildren();
		for (int32 i = 0; i < Maps.Num(); ++i)
		{
			const UMilMapInfo* Map = Maps[i].Get();
			if (!Map)
			{
				continue;
			}
			MapBox->AddSlot().AutoHeight().Padding(0, 2)
			[
				Button(FString::Printf(TEXT("%s%s  (%.0f x %.0f m)"), i == SelectedMap ? TEXT("> ") : TEXT("   "), *Map->DisplayName.ToString(), Map->SizeMeters.X, Map->SizeMeters.Y),
					[this, i]()
					{
						SelectedMap = i;
						Setup.MapInfo = MapPaths[i];
						if (UMilGameInstance* Instance = GameInstance.Get())
						{
							Instance->SetEditedWorld(nullptr);	// andere Karte gewaehlt: Editorwelt verwerfen
						}
						Show(EScreen::Map);
					}, 420.f)
			];
		}
	}
	if (Screen == EScreen::Strategy)
	{
		RefreshStrategy();
	}
	if (Screen == EScreen::Forces)
	{
		RefreshForces(0);
		RefreshForces(1);
	}
	if (Screen == EScreen::Builder)
	{
		RefreshBuilder();
	}
	if (Screen == EScreen::Load)
	{
		RefreshLoad();
	}
	Switcher->SetActiveWidgetIndex(static_cast<int32>(Screen));
}

void SMilMainMenu::LoadMaps()
{
	Maps.Reset();
	MapPaths.Reset();
	for (const TSoftObjectPtr<UMilMapInfo>& Soft : GetDefault<UMilSimSettings>()->MenuMaps)
	{
		if (const UMilMapInfo* Map = Soft.LoadSynchronous())
		{
			Maps.Add(Map);
			MapPaths.Add(Soft.ToSoftObjectPath().ToString());
		}
	}
}

const UMilMapInfo* SMilMainMenu::SelectedMapInfo() const
{
	return Maps.IsValidIndex(SelectedMap) ? Maps[SelectedMap].Get() : nullptr;
}

// ------------------------------------------------------------------------------------------------ Start

TSharedRef<SWidget> SMilMainMenu::BuildStart()
{
	FMilScenarioSetup Last;
	const bool bHasLast = MilSim::Scenario::LoadSetup(UMilGameInstance::LastSetupName, Last);
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 24)[Title(TEXT("Gefecht"), 28)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3)[Button(TEXT("Neues Gefecht"), [this]() { SetStatus(TEXT("")); Show(EScreen::Map); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3)[Button(TEXT("Aufstellung laden"), [this]() { SetStatus(TEXT("")); Show(EScreen::Load); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3)
		[
			SNew(SBox)[Button(TEXT("Schnellstart (letzte Aufstellung)"), [this]()
			{
				FMilScenarioSetup Loaded;
				if (MilSim::Scenario::LoadSetup(UMilGameInstance::LastSetupName, Loaded))
				{
					StartBattle(Loaded);
				}
				else
				{
					SetStatus(TEXT("Noch keine letzte Aufstellung vorhanden."));
				}
			})]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3)
		[
			Button(TEXT("Karteneditor"), [this]()
			{
				SetStatus(TEXT(""));
				Show(EScreen::Editor);
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)[Button(TEXT("Zurueck zum Hauptmenue"), [this]() { OnBack.ExecuteIfBound(); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 24, 0, 0)
		[
			Label(bHasLast ? TEXT("Schnellstart: letzte gestartete Aufstellung.") : TEXT("Tipp: Eine gestartete Aufstellung steht danach als Schnellstart bereit."), DimColor)
		];
}

// ------------------------------------------------------------------------------------------------ Karte

TSharedRef<SWidget> SMilMainMenu::BuildMap()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[Title(TEXT("Karte waehlen"))]
		+ SVerticalBox::Slot().AutoHeight()[SAssignNew(MapBox, SVerticalBox)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(TextColor).Text_Lambda([this]()
			{
				const UMilMapInfo* Map = SelectedMapInfo();
				if (!Map)
				{
					return FText::FromString(TEXT("Keine Karte gewaehlt."));
				}
				FString Zones;
				for (const FMilDeploymentZone& Zone : Map->Zones)
				{
					Zones += FString::Printf(TEXT("\n  %s: %s (%.0f x %.0f m)"), Zone.Side == 0 ? TEXT("Blau") : TEXT("Rot"), *Zone.Name, Zone.HalfExtent.X / 50.f, Zone.HalfExtent.Y / 50.f);
				}
				return FText::FromString(Map->Description.ToString() + TEXT("\nAufstellungsraeume:") + Zones);
			})
		]
		+ SVerticalBox::Slot().AutoHeight()[BuildGenerator()]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[Button(TEXT("Zurueck"), [this]() { Show(EScreen::Start); }, 120.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Weiter: Kraefte"), [this]()
			{
				if (!SelectedMapInfo())
				{
					SetStatus(TEXT("Bitte eine Karte waehlen."));
					return;
				}
				Setup.MapInfo = MapPaths[SelectedMap];
				Setup.bGenerateWorld = IsGeneratedMapSelected();
				SetStatus(TEXT(""));
				Show(EScreen::Forces);
			}, 160.f)]
		];
}

// Weltgenerierung (W-M8): nur sichtbar, wenn die Karte "Karte generieren" gewaehlt ist
bool SMilMainMenu::IsGeneratedMapSelected() const
{
	const FString Generated = GetDefault<UMilSimSettings>()->GeneratedMapInfo.ToString();
	return !Generated.IsEmpty() && MapPaths.IsValidIndex(SelectedMap) && MapPaths[SelectedMap] == Generated;
}

TSharedRef<SWidget> SMilMainMenu::BuildGenerator()
{
	return SNew(SBox).Visibility_Lambda([this]() { return IsGeneratedMapSelected() ? EVisibility::Visible : EVisibility::Collapsed; })
		[BuildGeneratorControls()];
}

TSharedRef<SWidget> SMilMainMenu::BuildGeneratorControls()
{
	auto Row = [this](const TCHAR* Name, float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set, int32 Digits)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)[Label(Name)]
			+ SHorizontalBox::Slot().FillWidth(0.55f)
			[
				SNew(SSpinBox<float>).MinValue(Min).MaxValue(Max).MinSliderValue(Min).MaxSliderValue(Max)
					.MinFractionalDigits(Digits).MaxFractionalDigits(Digits)
					.Value_Lambda([Get]() { return Get(); })
					.OnValueChanged_Lambda([Set](float V) { Set(V); })
			];
	};
	auto KindButton = [this](const TCHAR* Name, EMilTerrainKind Kind)
	{
		return SNew(SBox).WidthOverride(150.f)
		[
			SNew(SCheckBox).Style(FAppStyle::Get(), "RadioButton")
				.IsChecked_Lambda([this, Kind]() { return Setup.World.TerrainKind == Kind ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([this, Kind](ECheckBoxState) { Setup.World.TerrainKind = Kind; })
				[SNew(STextBlock).ColorAndOpacity(TextColor).Text(FText::FromString(Name))]
		];
	};
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 4)[Title(TEXT("Karte erzeugen"), 18)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)[Label(TEXT("Startwert (gleicher Wert = gleiche Karte)"))]
			+ SHorizontalBox::Slot().FillWidth(0.35f)
			[
				SNew(SSpinBox<int32>).MinValue(1).MaxValue(99999999).MinSliderValue(1).MaxSliderValue(99999999)
					.Value_Lambda([this]() { return Setup.World.Seed; })
					.OnValueChanged_Lambda([this](int32 V) { Setup.World.Seed = V; })
			]
			+ SHorizontalBox::Slot().FillWidth(0.2f).Padding(8, 0, 0, 0)
			[
				Button(TEXT("Wuerfeln"), [this]() { Setup.World.Seed = FMath::Rand() % 99999999 + 1; }, 110.f)
			]
		]
		// KG-M5: bis 40 km je Seite, Flaeche hoechstens 20 x 40 km (die jeweils andere Seite wird nachgefuehrt)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Row(TEXT("Breite Ost-West (m)"), MilSim::Scenario::MinWorldSideMeters, MilSim::Scenario::MaxWorldSideMeters,
			[this]() { return Setup.World.SizeMetersY; }, [this](float V) { Setup.World.SizeMetersY = V; MilSim::Scenario::ClampWorldArea(Setup.World, false); }, 0)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Row(TEXT("Tiefe Nord-Sued (m)"), MilSim::Scenario::MinWorldSideMeters, MilSim::Scenario::MaxWorldSideMeters,
			[this]() { return Setup.World.SizeMetersX; }, [this](float V) { Setup.World.SizeMetersX = V; MilSim::Scenario::ClampWorldArea(Setup.World, true); }, 0)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Row(TEXT("Orte je Quadratkilometer"), 0.f, 2.f,
			[this]() { return Setup.World.SettlementsPerSqKm; }, [this](float V) { Setup.World.SettlementsPerSqKm = V; }, 2)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Row(TEXT("Waldanteil"), 0.f, 0.6f,
			[this]() { return Setup.World.ForestFraction; }, [this](float V) { Setup.World.ForestFraction = V; }, 2)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[KindButton(TEXT("Flachland"), EMilTerrainKind::Flat)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[KindButton(TEXT("Huegelland"), EMilTerrainKind::Hills)]
			+ SHorizontalBox::Slot().AutoWidth()[KindButton(TEXT("Hochland"), EMilTerrainKind::Highland)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(DimColor).Text_Lambda([this]()
			{
				FString Text = FString::Printf(
					TEXT("Die Welt entsteht beim Start: Gelaende mit Erosion, Fluesse und Seen, Orte und Strassennetz mit Bruecken, "
						"Wald und Felder, Aufstellungsraeume und Ziele. %.0f x %.0f m, Startwert %d."),
					Setup.World.SizeMetersX, Setup.World.SizeMetersY, Setup.World.Seed);
				// KG-M5 (Entscheidung §6.4): bei grossen Karten erwartete Orte, Gebaeude und Aufbauzeit, damit die Wahl bewusst faellt
				const MilSim::Scenario::FWorldEstimate Estimate = MilSim::Scenario::EstimateWorld(Setup.World);
				if (Estimate.AreaSqKm > 64.f)
				{
					Text += FString::Printf(TEXT("\nGrosse Karte (%.0f km2): etwa %d Orte und %d Gebaeude, Aufbau etwa %.0f s."),
						Estimate.AreaSqKm, Estimate.Settlements, Estimate.Buildings, Estimate.BuildSeconds);
				}
				return FText::FromString(Text);
			})
		];
}

// ------------------------------------------------------------------------------------------------ Karteneditor (W-M9)

void SMilMainMenu::GenerateEditorWorld()
{
	UMilGameInstance* Instance = GameInstance.Get();
	if (!Instance)
	{
		return;
	}
	UMilWorldDescription* World = NewObject<UMilWorldDescription>(Instance);
	const FMilWorldGenReport Report = UMilWorldGenerator::GenerateWorld(World, MilSim::Scenario::MakeGenParams(Setup.World));
	Instance->SetEditedWorld(World);
	ToolPoints.Reset();
	ResetEditorView();
	EditorInfo = FString::Printf(TEXT("%s: %.0f x %.0f m, %d Orte, %d Gebaeude, %.1f km Strasse, %d Bruecken, %d Ziele (%.0f ms)"),
		*World->DisplayName.ToString(), World->SizeMeters().X, World->SizeMeters().Y, Report.Settlements, Report.Buildings,
		Report.RoadKilometers, Report.Bridges, Report.Objectives, Report.Seconds * 1000.f);
	RefreshEditorPreview();
}

void SMilMainMenu::ResetEditorView()
{
	ViewZoom = 1.0;
	const UMilGameInstance* Instance = GameInstance.Get();
	const UMilWorldDescription* World = Instance ? Instance->GetEditedWorld() : nullptr;
	ViewCenter = World ? World->OriginCm() + World->HeightField.SizeCm() * 0.5 : FVector2D::ZeroVector;
}

MilSim::WorldPreview::FView SMilMainMenu::EditorView(const UMilWorldDescription& World) const
{
	return ViewZoom <= 1.0 ? MilSim::WorldPreview::FullView(World) : MilSim::WorldPreview::MakeView(World, ViewCenter, ViewZoom);
}

void SMilMainMenu::RefreshEditorPreview(bool bQuick)
{
	UMilGameInstance* Instance = GameInstance.Get();
	UMilWorldDescription* World = Instance ? Instance->GetEditedWorld() : nullptr;
	if (!World || !World->HeightField.IsValid())
	{
		return;
	}
	TArray<FColor> Pixels;
	// KE-M1: Seitenverhaeltnis der Karte, laengere Seite 1024 Pixel (vorher feste Breite 640 in einer 4:3-Flaeche - verzerrt).
	// KE-M2: gezeichnet wird der Ausschnitt; er hat dasselbe Seitenverhaeltnis wie die Karte, das Bild bleibt gleich gross.
	// Beim Verschieben grob (384 Pixel), damit es fluessig folgt; beim Loslassen wieder fein.
	const int32 SizeX = MilSim::WorldPreview::SizeXForLongSide(*World, bQuick ? 384 : 1024);
	const FVector2D FullCm = World->HeightField.SizeCm();
	const int32 SizeY = FMath::Clamp(FMath::RoundToInt(SizeX * FullCm.X / FMath::Max(1.0, FullCm.Y)), 64, 4096);	// Hoehe = Nord-Sued (X)
	MilSim::WorldPreview::RenderView(*World, EditorView(*World), SizeX, SizeY, Pixels);
	if (Pixels.IsEmpty())
	{
		return;
	}
	// Laufender Zug (Strasse, Befestigungslinie) gelb, damit man sieht, was beim Abschluss entsteht
	if (!ToolPoints.IsEmpty() && (Tool == ETool::Road || Tool == ETool::Fortify))
	{
		const MilSim::WorldPreview::FView View = EditorView(*World);
		auto Dot = [&](const FVector2D& WorldPoint, int32 Thickness)
		{
			const FVector2D Pixel = MilSim::WorldPreview::WorldToImageView(View, SizeX, SizeY, WorldPoint);
			for (int32 Dy = -Thickness; Dy <= Thickness; ++Dy)
			{
				for (int32 Dx = -Thickness; Dx <= Thickness; ++Dx)
				{
					const int32 X = FMath::RoundToInt(Pixel.X) + Dx, Y = FMath::RoundToInt(Pixel.Y) + Dy;
					if (X >= 0 && Y >= 0 && X < SizeX && Y < SizeY)
					{
						Pixels[Y * SizeX + X] = FColor(255, 220, 40);
					}
				}
			}
		};
		const double CmPerPixel = FMath::Max(1.0, View.SizeCm.Y / SizeX);
		for (int32 p = 0; p < ToolPoints.Num(); ++p)
		{
			Dot(ToolPoints[p], 2);
			if (p + 1 < ToolPoints.Num())
			{
				const int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector2D::Distance(ToolPoints[p], ToolPoints[p + 1]) / CmPerPixel), 1, 8192);
				for (int32 Step = 0; Step <= Steps; ++Step)
				{
					Dot(FMath::Lerp(ToolPoints[p], ToolPoints[p + 1], static_cast<double>(Step) / Steps), 1);
				}
			}
		}
	}
	PreviewSizeX = SizeX;
	PreviewSizeY = SizeY;
	PreviewDisplayX = MilSim::WorldPreview::SizeXForLongSide(*World, 1024);
	PreviewDisplayY = FMath::Clamp(FMath::RoundToInt(PreviewDisplayX * FullCm.X / FMath::Max(1.0, FullCm.Y)), 64, 4096);
	// Vorhandene Textur weiterverwenden, solange die Groesse passt: beim Malen im Ziehen wird die Vorschau
	// viele Male je Sekunde neu gezeichnet - jedes Mal eine neue Textur anzulegen kostet spuerbar Zeit.
	UTexture2D* Texture = PreviewBrush.IsValid() ? Cast<UTexture2D>(PreviewBrush->GetResourceObject()) : nullptr;
	if (!Texture || Texture->GetSizeX() != PreviewSizeX || Texture->GetSizeY() != PreviewSizeY)
	{
		UTexture2D* Fresh = UTexture2D::CreateTransient(PreviewSizeX, PreviewSizeY, PF_B8G8R8A8);
		if (!Fresh)
		{
			return;
		}
		Fresh->AddToRoot();	// darf nicht eingesammelt werden, solange der Pinsel sie zeigt
		if (Texture)
		{
			Texture->RemoveFromRoot();
		}
		Texture = Fresh;
	}
	void* Data = Texture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	Texture->GetPlatformData()->Mips[0].BulkData.Unlock();
	Texture->UpdateResource();
	if (!PreviewBrush.IsValid())
	{
		PreviewBrush = MakeShared<FSlateBrush>();
	}
	PreviewBrush->SetResourceObject(Texture);
	PreviewBrush->ImageSize = FVector2D(PreviewDisplayX, PreviewDisplayY);
}

const UMilStructureDefinition* SMilMainMenu::FortDefinition() const
{
	return FortPalette.IsValidIndex(FortChoice) ? FortPalette[FortChoice].Get() : nullptr;
}

bool SMilMainMenu::FortIsLine() const
{
	const UMilStructureDefinition* Definition = FortDefinition();
	return Definition && UMilEngineeringSubsystem::IsLineStructure(*Definition);
}

bool SMilMainMenu::FinishFortLine()
{
	// KE-M4: Graben-, Draht- bzw. Sandsacklinie anlegen (Spieltest 2026-11-15: abschliessen beim Loslassen)
	UMilWorldDescription* World = GameInstance.IsValid() ? GameInstance->GetEditedWorld() : nullptr;
	UMilStructureDefinition* Definition = FortPalette.IsValidIndex(FortChoice) ? FortPalette[FortChoice].Get() : nullptr;
	double Length = 0.0;
	for (int32 p = 1; p < ToolPoints.Num(); ++p)
	{
		Length += FVector2D::Distance(ToolPoints[p - 1], ToolPoints[p]);
	}
	if (!World || !Definition || ToolPoints.Num() < 2 || Length < 300.0)
	{
		return false;
	}
	// Spieltest 2026-11-15 (falsche Uebergaenge): Mauszittern glaetten (Toleranz 1,5 Bildpunkte, mindestens 2 m),
	// Strecken kuerzer als zwei Abschnitte und spitze Rueckwaertsknicke entfernen - jede Ecke wird ein Eckstueck
	const double CmPerPixel = PreviewDisplayX > 0 ? EditorView(*World).SizeCm.Y / PreviewDisplayX : 100.0;
	MilSim::Line::Simplify(ToolPoints, FMath::Max(200.0, 1.5 * CmPerPixel), FMath::Max(800.0, 2.0 * Definition->GetLineSegmentLength()));
	World->AddFortification(Definition, ToolPoints, 0.f, FortSide, bFortFlip);
	EditorInfo = FString::Printf(TEXT("%s: Linie %.0f m (%s)%s"), *Definition->DisplayName.ToString(), Length / 100.0,
		FortSide == 0 ? TEXT("Blau") : FortSide == 1 ? TEXT("Rot") : TEXT("neutral"), bFortFlip ? TEXT(", Front umgedreht") : TEXT(""));
	ToolPoints.Reset();
	RefreshEditorPreview();
	return true;
}

float SMilMainMenu::FortAutoYaw(const UMilWorldDescription& World, const FVector2D& At) const
{
	// Front (+X) zum gegnerischen Aufstellungsraum, ohne ihn von der eigenen Seite weg; Umschalt+Mausrad dreht dazu
	const FMilWorldZone* Enemy = nullptr;
	const FMilWorldZone* Own = nullptr;
	for (const FMilWorldZone& Zone : World.Zones)
	{
		Enemy = Zone.Side == 1 - FortSide && FortSide >= 0 ? &Zone : Enemy;
		Own = Zone.Side == FortSide && FortSide >= 0 ? &Zone : Own;
	}
	FVector2D Direction = Enemy ? Enemy->Center - At : Own ? At - Own->Center : FVector2D(1.0, 0.0);
	Direction = Direction.IsNearlyZero() ? FVector2D(1.0, 0.0) : Direction;
	return FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)) + ZoneYaw);
}

int32 SMilMainMenu::FortSnap(const UMilWorldDescription& World, const UMilStructureDefinition& Definition, const FVector2D& At,
	bool bOver, FVector2D& OutAt) const
{
	OutAt = At;
	if (!Definition.bTrenchAttach)
	{
		return 0;
	}
	// Reichweite wie UMilEngineeringSubsystem::SnapToTrenchLine (Brustwehr + doppelte Tiefe des Bauwerks + 2 m)
	double Best = Definition.HalfExtent.X * 2.0 + 200.0;
	const FMilWorldFortification* Line = nullptr;
	FVector2D Point = At, Along = FVector2D(1.0, 0.0);
	for (const FMilWorldFortification& Fort : World.Fortifications)
	{
		const UMilStructureDefinition* LineDefinition = Fort.IsLine() ? Fort.Definition.LoadSynchronous() : nullptr;
		if (!LineDefinition || LineDefinition->DigDepth <= 0.f || !LineDefinition->LineConnector || LineDefinition->bTunnel)
		{
			continue;	// nur Graeben (Draht, Sandsaecke, Tunnel nicht)
		}
		for (int32 p = 0; p + 1 < Fort.Points.Num(); ++p)
		{
			const FVector2D Q = FMath::ClosestPointOnSegment2D(At, Fort.Points[p], Fort.Points[p + 1]);
			const double Distance = FVector2D::Distance(Q, At);
			if (Distance < Best)
			{
				Best = Distance;
				Line = &Fort;
				Point = Q;
				Along = Fort.Points[p + 1] - Fort.Points[p];
			}
		}
	}
	if (!Line)
	{
		return 0;
	}
	if (bOver || Best <= Line->Definition.LoadSynchronous()->GetDigHalfExtent().X + 60.0)
	{
		OutAt = Point;
		return bOver ? 4 : 1;
	}
	// Front des Grabens wie in der Vorschau (vom eigenen Aufstellungsraum weg, bFlip dreht)
	FVector2D From = World.Center;
	for (const FMilWorldZone& Zone : World.Zones)
	{
		From = Zone.Side == Line->Side && Line->Side >= 0 ? Zone.Center : From;
	}
	const FVector2D Normal = FVector2D(-Along.Y, Along.X) * MilSim::Line::FrontSide(Line->Points, From, Line->bFlip);
	return FVector2D::DotProduct(At - Point, Normal) > 0.0 ? 2 : 3;
}

const TCHAR* SMilMainMenu::FortSnapName(int32 Mode)
{
	switch (Mode)
	{
	case 1: return TEXT("in den Graben");
	case 2: return TEXT("vor den Graben (Verbindungsgraben)");
	case 3: return TEXT("hinter den Graben (Verbindungsgraben)");
	case 4: return TEXT("ueber den Graben");
	default: return TEXT("frei (mit Eingangsgraben)");
	}
}

void SMilMainMenu::ApplyEditorTool(const FVector2D& At)
{
	UMilGameInstance* Instance = GameInstance.Get();
	UMilWorldDescription* World = Instance ? Instance->GetEditedWorld() : nullptr;
	if (!World)
	{
		return;
	}
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	static const FGameplayTag Forest = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"), false);
	switch (Tool)
	{
	case ETool::Road:
		ToolPoints.Add(At);
		if (ToolPoints.Num() >= 2)
		{
			World->AddRoad(ToolPoints, 1, 700.f, true);
			EditorInfo = FString::Printf(TEXT("Strasse mit %d Punkten gezeichnet"), ToolPoints.Num());
			ToolPoints.Reset();
		}
		else
		{
			EditorInfo = TEXT("Strasse: zweiten Punkt setzen (Rechtsklick auf das Bild bricht ab)");
		}
		break;
	case ETool::Settlement:
		if (!Settings->GeneratorSettlementBlocks.IsEmpty())
		{
			UMilSettlementBlock* Block = Settings->GeneratorSettlementBlocks[FMath::Rand() % Settings->GeneratorSettlementBlocks.Num()].LoadSynchronous();
			const int32 Placed = World->PlaceSettlement(Block, At, 0.f, true, true);
			EditorInfo = FString::Printf(TEXT("Ortschaft gesetzt (%d Gebaeude)"), Placed);
		}
		break;
	case ETool::Forest:
		World->PaintSurfaceCircle(Forest, At, 15000.f);
		EditorInfo = TEXT("Wald gemalt (Radius 150 m)");
		break;
	case ETool::Flatten:
		World->FlattenArea(At, 15000.f);
		EditorInfo = TEXT("Flaeche eingeebnet (Radius 150 m)");
		break;
	case ETool::Crossing:
		if (UMilStructureDefinition* Ford = Settings->GeneratorFord.LoadSynchronous())
		{
			World->AddStructure(Ford, At, 0.f);
			EditorInfo = TEXT("Furt gesetzt");
		}
		break;
	case ETool::DepotBlue:
	case ETool::DepotRed:
	{
		// W-M10: Depot mit dem Standardbestand aus den Einstellungen. Ein Klick in den Ladebereich eines
		// vorhandenen Depots derselben Seite versetzt es (AddDepot), statt ein zweites daneben zu stellen.
		const int32 Side = Tool == ETool::DepotBlue ? 0 : 1;
		const int32 Before = World->Depots.Num();
		const int32 Index = World->AddDepot(Side, At, Settings->EditorDepotStock, 3000.f);
		float BuildMaterial = 0.f;
		static const FGameplayTag Material = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"), false);
		for (const FMilInventoryItem& Item : World->Depots[Index].Stock)
		{
			BuildMaterial += Item.Supply == Material ? Item.Amount : 0.f;
		}
		EditorInfo = FString::Printf(TEXT("%s %s (%d Gueterarten, %.0f Einheiten Baumaterial, Ladebereich 30 m)"),
			*World->Depots[Index].DisplayName.ToString(), World->Depots.Num() > Before ? TEXT("gesetzt") : TEXT("versetzt"),
			World->Depots[Index].Stock.Num(), BuildMaterial);
		break;
	}
	case ETool::DepotRemove:
		EditorInfo = World->RemoveDepotAt(At, 6000.f) ? TEXT("Depot entfernt") : TEXT("Dort steht kein Depot (Umkreis 60 m)");
		break;
	case ETool::Fortify:
	{
		// Einzelbauwerk (Linien entstehen beim Ziehen, siehe OnEditorImageMove/Rechtsklick)
		UMilStructureDefinition* Definition = FortPalette.IsValidIndex(FortChoice) ? FortPalette[FortChoice].Get() : nullptr;
		if (!Definition)
		{
			EditorInfo = TEXT("Erst eine Befestigungsart waehlen");
			return;
		}
		// Am gezeichneten Graben: einrasten (Alt = darueber); die Lage am Graben bestimmt der Aufbau wie im Spiel
		const bool bOver = FSlateApplication::Get().GetModifierKeys().IsAltDown();
		FVector2D Snapped;
		const int32 Snap = FortSnap(*World, *Definition, At, bOver, Snapped);
		const float Yaw = FortAutoYaw(*World, Snapped);
		World->AddFortification(Definition, { Snapped }, Yaw, FortSide, bFortFlip, Snap == 4);
		EditorInfo = FString::Printf(TEXT("%s (%s) gesetzt: %s%s"), *Definition->DisplayName.ToString(),
			FortSide == 0 ? TEXT("Blau") : FortSide == 1 ? TEXT("Rot") : TEXT("neutral"), FortSnapName(Snap),
			Snap == 0 ? *FString::Printf(TEXT(", Front %.0f Grad"), Yaw) : TEXT(""));
		break;
	}
	case ETool::FortRemove:
		EditorInfo = World->RemoveFortificationAt(At, 2000.f) ? TEXT("Befestigung bzw. Minenfeld entfernt") : TEXT("Dort ist keine Befestigung (Umkreis 20 m)");
		break;
	default:
		EditorInfo = TEXT("Erst ein Werkzeug waehlen");
		return;
	}
	RefreshEditorPreview();
}

bool SMilMainMenu::EditorWorldAt(const FGeometry& Geometry, const FPointerEvent& Event, FVector2D& OutWorld) const
{
	const UMilGameInstance* Instance = GameInstance.Get();
	const UMilWorldDescription* World = Instance ? Instance->GetEditedWorld() : nullptr;
	if (!World || PreviewSizeX <= 0 || PreviewSizeY <= 0)
	{
		return false;
	}
	const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	const FVector2D Size = Geometry.GetLocalSize();
	if (Size.X <= 0.f || Size.Y <= 0.f || Local.X < 0.f || Local.Y < 0.f || Local.X > Size.X || Local.Y > Size.Y)
	{
		return false;
	}
	const FVector2D Pixel(Local.X / Size.X * PreviewSizeX, Local.Y / Size.Y * PreviewSizeY);
	OutWorld = MilSim::WorldPreview::ImageToWorldView(EditorView(*World), PreviewSizeX, PreviewSizeY, Pixel);
	return true;
}

FReply SMilMainMenu::OnEditorImageClicked(const FGeometry& Geometry, const FPointerEvent& Event)
{
	FVector2D At;
	if (!EditorWorldAt(Geometry, Event, At))
	{
		return FReply::Unhandled();
	}
	if (Event.GetEffectingButton() == EKeys::MiddleMouseButton || (Event.GetEffectingButton() == EKeys::LeftMouseButton && Event.IsControlDown()))
	{
		// KE-M2: Ausschnitt verschieben (Spieltest 2026-11-15: auch Strg + linke Maustaste)
		bEditorPanning = true;
		PanStartLocal = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		PanStartCenter = ViewCenter;
		return EditorImage.IsValid() ? FReply::Handled().CaptureMouse(EditorImage.ToSharedRef()) : FReply::Handled();
	}
	if (Event.GetEffectingButton() == EKeys::RightMouseButton)
	{
		// Rechtsklick: laufenden Zug abschliessen bzw. abbrechen
		if (Tool == ETool::Road && ToolPoints.Num() >= 2)
		{
			UMilWorldDescription* World = GameInstance->GetEditedWorld();
			World->AddRoad(ToolPoints, 1, 700.f, true);
			EditorInfo = FString::Printf(TEXT("Strasse mit %d Punkten gezeichnet"), ToolPoints.Num());
			RefreshEditorPreview();
		}
		else if (Tool == ETool::Fortify && FortIsLine() && FinishFortLine())
		{
		}
		else
		{
			EditorInfo = TEXT("Abgebrochen");
		}
		ToolPoints.Reset();
		bEditorDragging = false;
		return FReply::Handled();
	}
	// Ziehen beginnt: Flaechenwerkzeuge malen laufend, Raeume ziehen ein Rechteck auf, Strassen sammeln Punkte
	bEditorDragging = true;
	switch (Tool)
	{
	case ETool::ZoneBlue:
	case ETool::ZoneRed:
	case ETool::Objective:
		ToolPoints = { At };
		EditorInfo = TEXT("Rechteck aufziehen und loslassen (Umschalt+Mausrad dreht den Raum)");
		break;
	case ETool::Road:
		ToolPoints.Add(At);
		EditorInfo = TEXT("Strasse: ziehen, Rechtsklick schliesst sie ab");
		break;
	case ETool::Minefield:
	case ETool::MinefieldAP:
		ToolPoints = { At };
		EditorInfo = TEXT("Minenfeld: Rechteck aufziehen und loslassen (Umschalt+Mausrad dreht)");
		break;
	case ETool::Fortify:
		if (FortIsLine())
		{
			ToolPoints.Add(At);
			EditorInfo = TEXT("Linie: ziehen und loslassen - oder Punkte klicken, Rechtsklick schliesst ab");
			RefreshEditorPreview(true);
			break;
		}
		ApplyEditorTool(At);
		break;
	default:
		ApplyEditorTool(At);
		break;
	}
	// Die Maus muss an DAS Widget gefangen werden, dessen Freigabe-Handler laeuft (das Vorschaubild).
	// Frueher fing das ganze Menue die Maus: das Loslassen ging dann an SMilMainMenu statt an das Bild,
	// die Freigabe blieb aus und das Menue nahm keine Eingaben mehr an (erst Fensterwechsel half).
	return EditorImage.IsValid() ? FReply::Handled().CaptureMouse(EditorImage.ToSharedRef()) : FReply::Handled();
}

FReply SMilMainMenu::OnEditorImageMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	FVector2D At;
	if (bEditorPanning)
	{
		const UMilWorldDescription* PanWorld = GameInstance.IsValid() ? GameInstance->GetEditedWorld() : nullptr;
		const FVector2D Size = Geometry.GetLocalSize();
		if (PanWorld && Size.X > 0.f && Size.Y > 0.f)
		{
			const MilSim::WorldPreview::FView View = EditorView(*PanWorld);
			const FVector2D Delta = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) - PanStartLocal;
			// Karte folgt der Maus: nach rechts ziehen schiebt den Ausschnitt nach Westen (-Y), nach unten nach Norden (+X)
			FVector2D Center = PanStartCenter + FVector2D(Delta.Y / Size.Y * View.SizeCm.X, -Delta.X / Size.X * View.SizeCm.Y);
			const MilSim::WorldPreview::FView Clamped = MilSim::WorldPreview::MakeView(*PanWorld, Center, ViewZoom);
			ViewCenter = Clamped.MinCm + Clamped.SizeCm * 0.5;
			RefreshEditorPreview(true);
		}
		return FReply::Handled();
	}
	bEditorMouseValid = EditorWorldAt(Geometry, Event, At);
	if (bEditorMouseValid)
	{
		EditorMouse = At;
	}
	if (!bEditorDragging && bEditorMouseValid && Tool == ETool::Fortify && !FortIsLine() && FortDefinition() && GameInstance.IsValid()
		&& GameInstance->GetEditedWorld())
	{
		// Spieltest 2026-11-16: zeigen, wie das Bauwerk hier gesetzt wuerde (am Graben eingerastet oder frei)
		FVector2D Snapped;
		const int32 Snap = FortSnap(*GameInstance->GetEditedWorld(), *FortDefinition(), At, Event.IsAltDown(), Snapped);
		EditorInfo = FString::Printf(TEXT("%s hier: %s%s"), *FortDefinition()->DisplayName.ToString(), FortSnapName(Snap),
			Snap == 0 ? TEXT(" - nahe am Graben rastet es ein, Alt = darueber") : TEXT(""));
	}
	if (!bEditorDragging || !bEditorMouseValid)
	{
		return FReply::Unhandled();
	}
	UMilWorldDescription* World = GameInstance.IsValid() ? GameInstance->GetEditedWorld() : nullptr;
	if (!World)
	{
		return FReply::Unhandled();
	}
	// Mindestabstand, damit ein Zug nicht aus hunderten Punkten besteht (KE-M2: bezogen auf den Ausschnitt)
	const MilSim::WorldPreview::FView StepView = EditorView(*World);
	const float MinStep = static_cast<float>(FMath::Max(StepView.SizeCm.X, StepView.SizeCm.Y)) * 0.01f;
	switch (Tool)
	{
	case ETool::Road:
		if (ToolPoints.IsEmpty() || FVector2D::Distance(ToolPoints.Last(), At) > MinStep)
		{
			ToolPoints.Add(At);
			EditorInfo = FString::Printf(TEXT("Strasse: %d Punkte (Rechtsklick schliesst ab)"), ToolPoints.Num());
			RefreshEditorPreview(true);	// gelbe Linie folgt der Maus
		}
		break;
	case ETool::Fortify:
		// Linie: Punkte mindestens 3 m auseinander (Abschnittslaenge), sonst wie die Strasse
		if (FortIsLine() && (ToolPoints.IsEmpty() || FVector2D::Distance(ToolPoints.Last(), At) > FMath::Max(MinStep, 300.f)))
		{
			ToolPoints.Add(At);
			EditorInfo = FString::Printf(TEXT("Linie: %d Punkte (loslassen legt sie an)"), ToolPoints.Num());
			RefreshEditorPreview(true);
		}
		break;
	case ETool::Forest:
	case ETool::Flatten:
		if (ToolPoints.IsEmpty() || FVector2D::Distance(ToolPoints.Last(), At) > MinStep)
		{
			ToolPoints.Add(At);
			ApplyEditorTool(At);	// laufend malen
		}
		break;
	case ETool::Settlement:
		// Ortschaften beim Ziehen aneinanderreihen; eigener Mindestabstand, damit die Orte nicht ineinanderstehen
		if (ToolPoints.IsEmpty() || FVector2D::Distance(ToolPoints.Last(), At) > FMath::Max(MinStep, 20000.f))
		{
			ToolPoints.Add(At);
			ApplyEditorTool(At);
		}
		break;
	default:
		break;
	}
	return FReply::Handled();
}

FReply SMilMainMenu::OnEditorImageReleased(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (bEditorPanning)
	{
		bEditorPanning = false;
		RefreshEditorPreview();	// wieder fein
		return FReply::Handled().ReleaseMouseCapture();
	}
	FVector2D At;
	const bool bInside = EditorWorldAt(Geometry, Event, At);
	UMilWorldDescription* World = GameInstance.IsValid() ? GameInstance->GetEditedWorld() : nullptr;
	if (bEditorDragging && World && bInside && !ToolPoints.IsEmpty()
		&& (Tool == ETool::ZoneBlue || Tool == ETool::ZoneRed || Tool == ETool::Objective))
	{
		// Rechteck aus Anfangs- und Endpunkt; zu kleine Zuege bekommen eine Mindestgroesse
		const FVector2D Start = ToolPoints[0];
		const FVector2D Centre = (Start + At) * 0.5;
		const FVector2D Extent(FMath::Max(FMath::Abs(At.X - Start.X) * 0.5, 3000.0), FMath::Max(FMath::Abs(At.Y - Start.Y) * 0.5, 3000.0));
		const int32 Side = Tool == ETool::ZoneBlue ? 0 : Tool == ETool::ZoneRed ? 1 : -1;
		World->SetZone(Side, Centre, Extent, FText::FromString(Side == 0 ? TEXT("Aufstellungsraum Blau")
			: Side == 1 ? TEXT("Aufstellungsraum Rot") : TEXT("Ziel")), ZoneYaw);
		EditorInfo = FString::Printf(TEXT("%s: %.0f x %.0f m, %.0f Grad gedreht"),
			Side == 0 ? TEXT("Aufstellungsraum Blau") : Side == 1 ? TEXT("Aufstellungsraum Rot") : TEXT("Ziel"),
			Extent.X / 50.f, Extent.Y / 50.f, ZoneYaw);
		ToolPoints.Reset();
		RefreshEditorPreview();
	}
	else if (bEditorDragging && World && bInside && !ToolPoints.IsEmpty() && (Tool == ETool::Minefield || Tool == ETool::MinefieldAP))
	{
		// KE-M4: Minenfeld als Rechteck im eigenen System (gedreht um ZoneYaw); Minenzahl nach Flaeche
		const FVector2D Start = ToolPoints[0];
		const FVector2D Centre = (Start + At) * 0.5;
		const FVector2D Half = ((At - Start) * 0.5).GetRotated(-ZoneYaw).GetAbs();
		const FVector2D Extent(FMath::Max(Half.X, 1000.0), FMath::Max(Half.Y, 500.0));
		const bool bAP = Tool == ETool::MinefieldAP;
		const double AreaM2 = 4.0 * Extent.X * Extent.Y / 10000.0;
		const int32 Mines = FMath::Clamp(FMath::RoundToInt(AreaM2 / (bAP ? 25.0 : 100.0)), 5, 400);
		const int32 Side = FortSide >= 0 ? FortSide : 0;	// Minen gehoeren immer einer Seite
		World->AddMinefield(Side, Centre, Extent, ZoneYaw, Mines, bAP);
		EditorInfo = FString::Printf(TEXT("%s (%s): %.0f x %.0f m, %d Minen"), bAP ? TEXT("Schuetzenminenfeld") : TEXT("Panzerminenfeld"),
			Side == 0 ? TEXT("Blau") : TEXT("Rot"), Extent.X / 50.0, Extent.Y / 50.0, Mines);
		ToolPoints.Reset();
		RefreshEditorPreview();
	}
	else if (bEditorDragging && World && Tool == ETool::Fortify && FortIsLine() && !ToolPoints.IsEmpty())
	{
		// Linie beim Loslassen anlegen (gezogen bzw. zweiter Klick); ein einzelner Klick setzt nur den Anfang
		if (bInside && FVector2D::Distance(ToolPoints.Last(), At) > 50.0)
		{
			ToolPoints.Add(At);
		}
		if (!FinishFortLine())
		{
			EditorInfo = TEXT("Linie: Anfang gesetzt - zum Ende ziehen oder klicken");
			RefreshEditorPreview(true);
		}
	}
	else if (Tool == ETool::Forest || Tool == ETool::Flatten || Tool == ETool::Settlement)
	{
		ToolPoints.Reset();
	}
	bEditorDragging = false;
	return FReply::Handled().ReleaseMouseCapture();
}

FReply SMilMainMenu::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// Sicherheitsnetz: Sollte das Loslassen doch einmal hier ankommen, wird die Maus freigegeben,
	// damit das Menue nicht haengen bleibt.
	if (HasMouseCapture())
	{
		bEditorDragging = false;
		bEditorPanning = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

FReply SMilMainMenu::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const bool bZoneTool = Tool == ETool::ZoneBlue || Tool == ETool::ZoneRed || Tool == ETool::Objective
		|| Tool == ETool::Fortify || Tool == ETool::Minefield || Tool == ETool::MinefieldAP;
	if (!Event.IsShiftDown() || !bZoneTool)
	{
		// KE-M2: Mausrad ueber der Karte vergroessert um den Mauszeiger (Umschalt+Mausrad dreht Raeume)
		UMilWorldDescription* World = GameInstance.IsValid() ? GameInstance->GetEditedWorld() : nullptr;
		if (!World || !EditorImage.IsValid() || !Switcher.IsValid() || Switcher->GetActiveWidgetIndex() != static_cast<int32>(EScreen::Editor))
		{
			return FReply::Unhandled();
		}
		FVector2D Anchor;
		if (!EditorWorldAt(EditorImage->GetTickSpaceGeometry(), Event, Anchor))
		{
			return FReply::Unhandled();
		}
		const double NewZoom = FMath::Clamp(ViewZoom * (Event.GetWheelDelta() > 0.f ? 1.5 : 1.0 / 1.5), 1.0, 32.0);
		const MilSim::WorldPreview::FView View = MilSim::WorldPreview::ZoomViewAt(*World, EditorView(*World), Anchor, NewZoom);
		ViewZoom = NewZoom < 1.01 ? 1.0 : NewZoom;
		ViewCenter = View.MinCm + View.SizeCm * 0.5;
		RefreshEditorPreview();
		return FReply::Handled();
	}
	ZoneYaw = FMath::UnwindDegrees(ZoneYaw + (Event.GetWheelDelta() > 0.f ? 15.f : -15.f));
	EditorInfo = FString::Printf(TEXT("Drehung des naechsten Raums bzw. Bauwerks: %.0f Grad"), ZoneYaw);
	return FReply::Handled();
}

TSharedRef<SWidget> SMilMainMenu::BuildEditor()
{
	auto ToolButton = [this](const TCHAR* Name, ETool Which)
	{
		return SNew(SBox).Padding(FMargin(0, 0, 6, 6))
		[
			SNew(SCheckBox).Style(FAppStyle::Get(), "RadioButton")
				.IsChecked_Lambda([this, Which]() { return Tool == Which ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([this, Which](ECheckBoxState) { Tool = Which; ToolPoints.Reset(); })
				[SNew(STextBlock).ColorAndOpacity(TextColor).Text(FText::FromString(Name))]
		];
	};
	auto Group = [this](const TCHAR* Name)
	{
		return SNew(STextBlock).ColorAndOpacity(DimColor).Text(FText::FromString(Name));
	};
	// KE-M1: rechts die Karte im Seitenverhaeltnis der Welt, eingepasst (ScaleToFit); die Mausumrechnung arbeitet
	// auf dem Bild selbst, der Rand ausserhalb nimmt keine Klicks an
	TSharedRef<SWidget> MapView = SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.025f, 0.03f, 1.f))
			.HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(4.f)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
				[
					SNew(SBox)
					.WidthOverride_Lambda([this]() { return FOptionalSize(PreviewDisplayX > 0 ? PreviewDisplayX : 1024); })
					.HeightOverride_Lambda([this]() { return FOptionalSize(PreviewDisplayY > 0 ? PreviewDisplayY : 768); })
					[
						SAssignNew(EditorImage, SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.1f, 0.1f, 0.1f, 1.f))
							.Padding(0.f)
							.OnMouseButtonDown(FPointerEventHandler::CreateSP(this, &SMilMainMenu::OnEditorImageClicked))
							.OnMouseMove(FPointerEventHandler::CreateSP(this, &SMilMainMenu::OnEditorImageMove))
							.OnMouseButtonUp(FPointerEventHandler::CreateSP(this, &SMilMainMenu::OnEditorImageReleased))
						[
							SNew(SImage).Image_Lambda([this]() { return PreviewBrush.IsValid() ? PreviewBrush.Get() : FCoreStyle::Get().GetBrush("WhiteBrush"); })
						]
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
		[
			SNew(STextBlock).ColorAndOpacity(DimColor).Text_Lambda([this]()
			{
				const UMilGameInstance* Instance = GameInstance.Get();
				const UMilWorldDescription* World = Instance ? Instance->GetEditedWorld() : nullptr;
				if (!World || !World->HeightField.IsValid() || PreviewSizeX <= 0)
				{
					return FText::FromString(TEXT("Noch keine Welt - links \"Welt erzeugen\""));
				}
				const FVector2D Size = World->SizeMeters();
				const double MetersPerPixel = EditorView(*World).SizeCm.Y / 100.0 / FMath::Max(1, PreviewDisplayX);
				FString Text = FString::Printf(TEXT("Karte %.1f km Ost-West x %.1f km Nord-Sued  |  1 Bildpunkt = %.1f m  |  Norden oben"),
					Size.Y / 1000.0, Size.X / 1000.0, MetersPerPixel);
				if (ViewZoom > 1.0)
				{
					Text += FString::Printf(TEXT("  |  Zoom %.1fx"), ViewZoom);
				}
				if (bEditorMouseValid)
				{
					const FVector2D Local = (EditorMouse - World->OriginCm()) / 100.0;
					Text += FString::Printf(TEXT("  |  Maus %.0f / %.0f m"), Local.X, Local.Y);
				}
				return FText::FromString(Text);
			})
		];

	TSharedRef<SWrapBox> TerrainTools = SNew(SWrapBox).UseAllottedSize(true)
		+ SWrapBox::Slot()[ToolButton(TEXT("Strasse"), ETool::Road)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Ortschaft"), ETool::Settlement)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Wald"), ETool::Forest)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Einebnen"), ETool::Flatten)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Furt"), ETool::Crossing)];
	TSharedRef<SWrapBox> GameTools = SNew(SWrapBox).UseAllottedSize(true)
		+ SWrapBox::Slot()[ToolButton(TEXT("Raum Blau"), ETool::ZoneBlue)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Raum Rot"), ETool::ZoneRed)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Ziel"), ETool::Objective)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Depot Blau"), ETool::DepotBlue)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Depot Rot"), ETool::DepotRed)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Depot weg"), ETool::DepotRemove)];

	// KE-M4: Befestigungen - Arten aus den Bauwerksarten der Einstellungen (ohne Tunnel: der braucht zwei Enden im
	// Graben), Seite, Front; Minenfelder als Rechteck
	FortPalette.Reset();
	for (const TSoftObjectPtr<UMilStructureDefinition>& Soft : GetDefault<UMilSimSettings>()->StructureDefinitions)
	{
		UMilStructureDefinition* Definition = Soft.LoadSynchronous();
		if (Definition && !Definition->bTunnel)
		{
			FortPalette.Emplace(Definition);
		}
	}
	TSharedRef<SWrapBox> FortTypes = SNew(SWrapBox).UseAllottedSize(true);
	for (int32 k = 0; k < FortPalette.Num(); ++k)
	{
		const bool bLine = UMilEngineeringSubsystem::IsLineStructure(*FortPalette[k]);
		const FString Name = FortPalette[k]->DisplayName.ToString() + (bLine ? TEXT(" ~") : TEXT(""));
		FortTypes->AddSlot()
		[
			SNew(SBox).Padding(FMargin(0, 0, 6, 4))
			[
				SNew(SCheckBox).Style(FAppStyle::Get(), "RadioButton")
					.IsChecked_Lambda([this, k]() { return Tool == ETool::Fortify && FortChoice == k ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
					.OnCheckStateChanged_Lambda([this, k](ECheckBoxState) { Tool = ETool::Fortify; FortChoice = k; ToolPoints.Reset(); })
					[SNew(STextBlock).ColorAndOpacity(TextColor).Text(FText::FromString(Name))]
			]
		];
	}
	auto SideButton = [this](const TCHAR* Name, int32 Side)
	{
		return SNew(SBox).Padding(FMargin(0, 0, 6, 4))
		[
			SNew(SCheckBox).Style(FAppStyle::Get(), "RadioButton")
				.IsChecked_Lambda([this, Side]() { return FortSide == Side ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([this, Side](ECheckBoxState) { FortSide = Side; })
				[SNew(STextBlock).ColorAndOpacity(TextColor).Text(FText::FromString(Name))]
		];
	};
	TSharedRef<SWrapBox> FortOptions = SNew(SWrapBox).UseAllottedSize(true)
		+ SWrapBox::Slot()[SNew(STextBlock).ColorAndOpacity(DimColor).Text(FText::FromString(TEXT("Seite:  ")))]
		+ SWrapBox::Slot()[SideButton(TEXT("Blau"), 0)]
		+ SWrapBox::Slot()[SideButton(TEXT("Rot"), 1)]
		+ SWrapBox::Slot()[SideButton(TEXT("neutral"), -1)]
		+ SWrapBox::Slot()
		[
			SNew(SBox).Padding(FMargin(12, 0, 6, 4))
			[
				SNew(SCheckBox)
					.IsChecked_Lambda([this]() { return bFortFlip ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
					.OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bFortFlip = State == ECheckBoxState::Checked; })
					[SNew(STextBlock).ColorAndOpacity(TextColor).Text(FText::FromString(TEXT("Front umdrehen")))]
			]
		];
	TSharedRef<SWrapBox> FortTools = SNew(SWrapBox).UseAllottedSize(true)
		+ SWrapBox::Slot()[ToolButton(TEXT("Panzerminen"), ETool::Minefield)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Schuetzenminen"), ETool::MinefieldAP)]
		+ SWrapBox::Slot()[ToolButton(TEXT("Befestigung weg"), ETool::FortRemove)];

	TSharedRef<SVerticalBox> Left = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[Title(TEXT("Karteneditor"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(DimColor).Text(FText::FromString(
				TEXT("Welt erzeugen, dann rechts auf der Karte mit den Werkzeugen veraendern. Wald und Einebnen malen beim "
					"Ziehen; eine Strasse entsteht durch Ziehen und wird mit der rechten Maustaste abgeschlossen; "
					"Aufstellungsraeume und Ziele zieht man als Rechteck auf, Umschalt+Mausrad dreht sie. Mausrad vergroessert, die mittlere Maustaste (oder Strg + linke) verschiebt die Karte. Ein Depot bringt "
					"Munition, Kraftstoff und Baumaterial ins Gefecht. Die Aenderungen gelten fuer das naechste Gefecht.")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[BuildGeneratorControls()]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 2)[Group(TEXT("Gelaende"))]
		+ SVerticalBox::Slot().AutoHeight()[TerrainTools]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 2)[Group(TEXT("Spiel"))]
		+ SVerticalBox::Slot().AutoHeight()[GameTools]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 2)[Group(TEXT("Befestigungen  (~ = als Linie ziehen; Kampfstaende und Bunker am Graben rasten ein, Alt = darueber; Front zeigt zum Gegner)"))]
		+ SVerticalBox::Slot().AutoHeight()[FortOptions]
		+ SVerticalBox::Slot().AutoHeight()[FortTypes]
		+ SVerticalBox::Slot().AutoHeight()[FortTools]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(TextColor).Text_Lambda([this]() { return FText::FromString(EditorInfo); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			// Spieltest 2026-11-15: in einer Zeile wurde "Weiter: Kraefte" am Spaltenrand abgeschnitten - zwei Zeilen
			SNew(SWrapBox).UseAllottedSize(true)
			+ SWrapBox::Slot().Padding(0, 0, 8, 6)[Button(TEXT("Zurueck"), [this]() { Show(EScreen::Start); }, 120.f)]
			+ SWrapBox::Slot().Padding(0, 0, 8, 6)[Button(TEXT("Welt erzeugen"), [this]() { GenerateEditorWorld(); }, 160.f)]
			+ SWrapBox::Slot().Padding(0, 0, 8, 6)[Button(TEXT("Ganze Karte"), [this]() { ResetEditorView(); RefreshEditorPreview(); }, 130.f)]
			+ SWrapBox::Slot().Padding(0, 0, 8, 6)[Button(TEXT("Pruefen"), [this]()
			{
				UMilGameInstance* Instance = GameInstance.Get();
				UMilWorldDescription* World = Instance ? Instance->GetEditedWorld() : nullptr;
				if (!World)
				{
					EditorInfo = TEXT("Erst eine Welt erzeugen");
					return;
				}
				const TArray<FString> Problems = World->CheckWorld();
				EditorInfo = Problems.IsEmpty() ? TEXT("Pruefung: in Ordnung")
					: FString::Printf(TEXT("Pruefung: %d Beanstandungen - %s"), Problems.Num(), *FString::Join(Problems, TEXT("; ")));
			}, 130.f)]
			+ SWrapBox::Slot().Padding(0, 0, 8, 6)[Button(TEXT("Weiter: Kraefte >"), [this]()
			{
				UMilGameInstance* Instance = GameInstance.Get();
				if (!Instance || !Instance->GetEditedWorld())
				{
					EditorInfo = TEXT("Erst eine Welt erzeugen");
					return;
				}
				const FString Generated = GetDefault<UMilSimSettings>()->GeneratedMapInfo.ToString();
				Setup.MapInfo = Generated;
				Setup.bGenerateWorld = true;		// die bearbeitete Welt wird beim Aufbau gebaut
				SelectedMap = MapPaths.IndexOfByKey(Generated);
				SetStatus(TEXT("Karte aus dem Editor uebernommen."));
				Show(EScreen::Forces);
			}, 240.f)]
		];
	// KE-M1: links Werkzeuge und Einstellungen (rollbar), rechts die Karte
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 16, 0)
		[
			SNew(SBox).WidthOverride(620.f)
			[
				SNew(SScrollBox) + SScrollBox::Slot()[Left]
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)[MapView];
}

// ------------------------------------------------------------------------------------------------ Kraefte

void SMilMainMenu::RefreshCatalog()
{
	const UMilForceCatalog* Catalog = GetDefault<UMilSimSettings>()->ForceCatalog.LoadSynchronous();
	TArray<FString> Customs = MilSim::Scenario::ListCustomForces();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		AllEntries[Side].Reset();
		TArray<const UMilOrgTemplate*> Templates;
		if (Catalog)
		{
			Catalog->GetEntriesFor(Setup.Sides[Side].Faction, Setup.Sides[Side].Nation, Templates);
		}
		for (const UMilOrgTemplate* Template : Templates)
		{
			TSharedPtr<FMilMenuEntry> Entry = MakeShared<FMilMenuEntry>();
			Entry->Template = FSoftObjectPath(Template).ToString();
			// Gliederungen der Gegenseite stehen ebenfalls zur Wahl und sind gekennzeichnet
			const bool bOtherSide = Template->CatalogFaction.IsValid() && Template->CatalogFaction != Setup.Sides[Side].Faction;
			// Mit gewaehlter Nation: deren reale Gliederungen zuerst, die generischen sind gekennzeichnet (E-M6)
			const bool bGenericWithNation = Setup.Sides[Side].Nation.IsValid() && !Template->Real.IsReal();
			Entry->Label = FString::Printf(TEXT("%s  -  %s (%s)%s%s"), *Template->ShortName, *Template->DisplayName.ToString(),
				*EchelonName(Template->Echelon), bOtherSide && !Template->Real.IsReal() ? TEXT("  [andere Seite]") : TEXT(""),
				bGenericWithNation ? TEXT("  [generisch]") : TEXT(""));
			Entry->Search = (Template->ShortName + TEXT(" ") + Template->DisplayName.ToString() + TEXT(" ") + Template->Branch.ToString()).ToLower();
			Entry->Strength = MilSim::Scenario::ComputeStrength(*Template);
			Entry->Echelon = Template->Echelon;
			AllEntries[Side].Add(Entry);
		}
		for (const FString& Name : Customs)
		{
			FMilCustomForce Custom;
			if (!MilSim::Scenario::LoadCustomForce(Name, Custom) || (Custom.Faction.IsValid() && Custom.Faction != Setup.Sides[Side].Faction))
			{
				continue;
			}
			const UMilOrgTemplate* Built = MilSim::Scenario::BuildCustomTemplate(Custom, GetTransientPackage());
			if (!Built)
			{
				continue;
			}
			TSharedPtr<FMilMenuEntry> Entry = MakeShared<FMilMenuEntry>();
			Entry->Custom = Custom.Name;
			Entry->Label = FString::Printf(TEXT("[Eigen] %s  -  %s (%s)"), *Custom.ShortName, *Custom.Name, *EchelonName(Custom.Echelon));
			Entry->Search = (Custom.ShortName + TEXT(" ") + Custom.Name + TEXT(" eigen")).ToLower();
			Entry->Strength = MilSim::Scenario::ComputeStrength(*Built);
			Entry->Echelon = Custom.Echelon;
			AllEntries[Side].Add(Entry);
		}
		Filtered[Side] = AllEntries[Side].FilterByPredicate([&](const TSharedPtr<FMilMenuEntry>& E) { return Filter[Side].IsEmpty() || E->Search.Contains(Filter[Side].ToLower()); });
		if (Lists[Side].IsValid())
		{
			Lists[Side]->RequestListRefresh();
		}
	}
}

FText SMilMainMenu::StrengthText(const FMilForceStrength& Strength) const
{
	FString Vehicles;
	for (const TPair<FGameplayTag, int32>& Pair : Strength.VehiclesByRole)
	{
		FString Role = Pair.Key.ToString();
		Role.RemoveFromStart(TEXT("MilSim.VehicleRole."));
		Vehicles += FString::Printf(TEXT("%s%d %s"), Vehicles.IsEmpty() ? TEXT("") : TEXT(", "), Pair.Value, *Role);
	}
	return FText::FromString(FString::Printf(TEXT("%d Soldaten, %d Fahrzeuge%s%s%s - %.0f Punkte"), Strength.Soldiers, Strength.Vehicles,
		Vehicles.IsEmpty() ? TEXT("") : TEXT(" ("), *Vehicles, Vehicles.IsEmpty() ? TEXT("") : TEXT(")"), Strength.Points));
}

FString SMilMainMenu::LabelFor(const FMilScenarioForce& Force) const
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (const TSharedPtr<FMilMenuEntry>& Entry : AllEntries[Side])
		{
			if ((!Force.CustomForce.IsEmpty() && Entry->Custom == Force.CustomForce) || (Force.CustomForce.IsEmpty() && Entry->Template == Force.Template))
			{
				return Entry->Label;
			}
		}
	}
	return Force.CustomForce.IsEmpty() ? Force.Template : Force.CustomForce;
}

float SMilMainMenu::SidePoints(int32 Side) const
{
	float Points = 0.f;
	for (const FMilScenarioForce& Force : Setup.Sides[Side].Forces)
	{
		for (const TSharedPtr<FMilMenuEntry>& Entry : AllEntries[Side])
		{
			if ((!Force.CustomForce.IsEmpty() && Entry->Custom == Force.CustomForce) || (Force.CustomForce.IsEmpty() && Entry->Template == Force.Template))
			{
				Points += Entry->Strength.Points * Force.Count;
				break;
			}
		}
	}
	// KE-M6: Bau-Punkte fuer Befestigungen werden aus den Punkten der Seite gekauft
	Points += Setup.Sides[Side].FortificationPoints / FMath::Max(0.1f, GetDefault<UMilSimSettings>()->FortificationPointsPerForcePoint);
	return Points;
}

void SMilMainMenu::RefreshForces(int32 Side)
{
	if (!ForceBoxes[Side].IsValid())
	{
		return;
	}
	ForceBoxes[Side]->ClearChildren();
	TArray<FMilScenarioForce>& Forces = Setup.Sides[Side].Forces;
	for (int32 i = 0; i < Forces.Num(); ++i)
	{
		ForceBoxes[Side]->AddSlot().AutoHeight().Padding(0, 1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Label(FString::Printf(TEXT("%d x %s"), Forces[i].Count, *LabelFor(Forces[i])))]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("-"), [this, Side, i]() { auto& F = Setup.Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].Count = FMath::Max(1, F[i].Count - 1); } RefreshForces(Side); }, 24.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("+"), [this, Side, i]() { auto& F = Setup.Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].Count = FMath::Min(20, F[i].Count + 1); } RefreshForces(Side); }, 24.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(Forces[i].bMounted ? TEXT("aufges.") : TEXT("abges."), [this, Side, i]() { auto& F = Setup.Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].bMounted = !F[i].bMounted; } RefreshForces(Side); }, 60.f)]
			// Kapitel AU im Menue: Handwerk und Koerper fuer alle Soldaten der Kraft
			+ SHorizontalBox::Slot().AutoWidth()[Button(MilSim::Scenario::TrainingLabel(Forces[i].CraftLevel, true), [this, Side, i]() { auto& F = Setup.Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].CraftLevel = MilSim::Scenario::NextTrainingLevel(F[i].CraftLevel, MilSim::Scenario::NumTrainingLevels(true)); } RefreshForces(Side); }, 110.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(MilSim::Scenario::TrainingLabel(Forces[i].PhysicalLevel, false), [this, Side, i]() { auto& F = Setup.Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].PhysicalLevel = MilSim::Scenario::NextTrainingLevel(F[i].PhysicalLevel, MilSim::Scenario::NumTrainingLevels(false)); } RefreshForces(Side); }, 110.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("X"), [this, Side, i]() { auto& F = Setup.Sides[Side].Forces; if (F.IsValidIndex(i)) { F.RemoveAt(i); } RefreshForces(Side); }, 24.f)]
		];
	}
	if (Forces.IsEmpty())
	{
		ForceBoxes[Side]->AddSlot().AutoHeight()[Label(TEXT("(noch keine Kraefte)"), DimColor)];
	}
}

TSharedRef<SWidget> SMilMainMenu::BuildSide(int32 Side)
{
	const bool bRed = Side == 1;
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[Title(bRed ? TEXT("Rot (Gegner)") : TEXT("Blau (Spieler)"), 16)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			// Nation (Block E Realdaten, E-M6): generisch -> Nationen der Reihe nach; aendert nur die Katalogauswahl
			SNew(SButton)
			.OnClicked_Lambda([this, Side]()
			{
				TArray<const UMilNationDefinition*> Nations;
				UMilForceCatalog::FindNations(Nations);
				FGameplayTag& Nation = Setup.Sides[Side].Nation;
				const int32 Current = Nations.IndexOfByPredicate([&](const UMilNationDefinition* N) { return N->Nation == Nation; });
				Nation = Nations.IsValidIndex(Current + 1) ? Nations[Current + 1]->Nation : FGameplayTag();
				RefreshCatalog();
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text_Lambda([this, Side]()
				{
					FString Name = TEXT("generisch");
					TArray<const UMilNationDefinition*> Nations;
					UMilForceCatalog::FindNations(Nations);
					for (const UMilNationDefinition* N : Nations)
					{
						if (N->Nation == Setup.Sides[Side].Nation)
						{
							Name = FString::Printf(TEXT("%s (%s, Stand %d)"), *N->DisplayName.ToString(), *N->ShortCode, N->ServiceYear);
						}
					}
					return FText::FromString(FString::Printf(TEXT("Nation: %s"), *Name));
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(SEditableTextBox).HintText(FText::FromString(TEXT("Suche: Kurzname, Name, Gattung (z. B. PzBtl)")))
			.OnTextChanged_Lambda([this, Side](const FText& Text)
			{
				Filter[Side] = Text.ToString();
				RefreshCatalog();
			})
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SBox).MinDesiredHeight(220.f)
			[
				SAssignNew(Lists[Side], SListView<TSharedPtr<FMilMenuEntry>>)
				.ListItemsSource(&Filtered[Side])
				.SelectionMode(ESelectionMode::Single)
				.OnGenerateRow_Lambda([](TSharedPtr<FMilMenuEntry> Item, const TSharedRef<STableViewBase>& Owner)
				{
					return SNew(STableRow<TSharedPtr<FMilMenuEntry>>, Owner)[SNew(STextBlock).Text(FText::FromString(Item->Label))];
				})
				.OnSelectionChanged_Lambda([this, Side](TSharedPtr<FMilMenuEntry> Item, ESelectInfo::Type) { Selected[Side] = Item; })
				.OnMouseButtonDoubleClick_Lambda([this, Side](TSharedPtr<FMilMenuEntry> Item)
				{
					if (Item.IsValid())
					{
						FMilScenarioForce Force;
						Force.Template = Item->Template;
						Force.CustomForce = Item->Custom;
						Setup.Sides[Side].Forces.Add(Force);
						RefreshForces(Side);
					}
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(DimColor).Text_Lambda([this, Side]()
			{
				return Selected[Side].IsValid() ? StrengthText(Selected[Side]->Strength) : FText::FromString(TEXT("Eintrag waehlen fuer die Vorschau (Doppelklick: hinzufuegen)"));
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			Button(TEXT("Hinzufuegen"), [this, Side]()
			{
				if (!Selected[Side].IsValid())
				{
					SetStatus(TEXT("Bitte erst einen Verband in der Liste waehlen."));
					return;
				}
				FMilScenarioForce Force;
				Force.Template = Selected[Side]->Template;
				Force.CustomForce = Selected[Side]->Custom;
				Setup.Sides[Side].Forces.Add(Force);
				RefreshForces(Side);
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 2)
		[
			SNew(STextBlock).ColorAndOpacity(TitleColor).Text_Lambda([this, Side]() { return FText::FromString(FString::Printf(TEXT("Aufstellung (%.0f Punkte)"), SidePoints(Side))); })
		]
		+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).MaxDesiredHeight(180.f)[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(ForceBoxes[Side], SVerticalBox)]]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
		[
			// KE-M6 (vorlaeufig bis EA-M3a): Bau-Punkte fuer Befestigungen in der Aufstellungsphase
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
			[
				SNew(STextBlock).ColorAndOpacity(TextColor).Text_Lambda([this, Side]()
				{
					const float PerPoint = FMath::Max(0.1f, GetDefault<UMilSimSettings>()->FortificationPointsPerForcePoint);
					return FText::FromString(FString::Printf(TEXT("Bau-Punkte Befestigen (%.0f Punkte):"), Setup.Sides[Side].FortificationPoints / PerPoint));
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).MinDesiredWidth(110.f)
				[
					SNew(SSpinBox<int32>).MinValue(0).MaxValue(5000).MinSliderValue(0).MaxSliderValue(2000).Delta(10)
					.Value_Lambda([this, Side]() { return Setup.Sides[Side].FortificationPoints; })
					.OnValueChanged_Lambda([this, Side](int32 V) { Setup.Sides[Side].FortificationPoints = FMath::Max(0, V); })
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)
		[
			SNew(SButton)
			.OnClicked_Lambda([this, Side]()
			{
				EMilScenarioAIOrder& Order = Setup.Sides[Side].AIOrder;
				Order = Order == EMilScenarioAIOrder::None ? EMilScenarioAIOrder::Attack : Order == EMilScenarioAIOrder::Attack ? EMilScenarioAIOrder::Defend : EMilScenarioAIOrder::None;
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text_Lambda([this, Side]()
				{
					const EMilScenarioAIOrder Order = Setup.Sides[Side].AIOrder;
					return FText::FromString(FString::Printf(TEXT("KI-Auftrag: %s"), Order == EMilScenarioAIOrder::Attack ? TEXT("Angreifen") : Order == EMilScenarioAIOrder::Defend ? TEXT("Verteidigen") : TEXT("keiner (Spieler fuehrt)")));
				})
			]
		];
}

TSharedRef<SWidget> SMilMainMenu::BuildForceSelect(int32 Side)
{
	return SAssignNew(ForceSelect[Side], SMilForceSelect)
		.Setup(&Setup)
		.Side(Side)
		.OnBack_Lambda([this, Side]() { Show(Side == 0 ? EScreen::Map : EScreen::Forces); })
		.OnBuilder_Lambda([this, Side]() { DraftSide = Side; Show(EScreen::Builder); })
		.OnNext_Lambda([this, Side]()
		{
			if (Setup.Sides[Side].Forces.IsEmpty())
			{
				SetStatus(Side == 0 ? TEXT("Blau braucht mindestens einen Verband.") : TEXT("Rot braucht mindestens einen Verband."));
				return;
			}
			SetStatus(TEXT(""));
			Show(Side == 0 ? EScreen::ForcesRed : EScreen::Options);
		});
}

// Bisherige Kraefteseite (beide Seiten nebeneinander); seit EA-M3 ersetzt durch SMilForceSelect, nicht mehr eingehaengt
TSharedRef<SWidget> SMilMainMenu::BuildForces()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[Title(TEXT("Kraefte zusammenstellen"))]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 16, 0)[BuildSide(0)]
			+ SHorizontalBox::Slot().FillWidth(1.f)[BuildSide(1)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[Button(TEXT("Zurueck"), [this]() { Show(EScreen::Map); }, 120.f)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[Button(TEXT("Baukasten: eigener Verband"), [this]() { Show(EScreen::Builder); })]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Weiter: Optionen"), [this]()
			{
				if (Setup.Sides[0].Forces.IsEmpty() || Setup.Sides[1].Forces.IsEmpty())
				{
					SetStatus(TEXT("Beide Seiten brauchen mindestens einen Verband."));
					return;
				}
				SetStatus(TEXT(""));
				Show(EScreen::Options);
			}, 160.f)]
		];
}

// ------------------------------------------------------------------------------------------------ Baukasten

void SMilMainMenu::RefreshBuilder()
{
	BuilderEntries = AllEntries[DraftSide].FilterByPredicate([](const TSharedPtr<FMilMenuEntry>& E) { return E->Custom.IsEmpty(); });
	if (BuilderList.IsValid())
	{
		BuilderList->RequestListRefresh();
	}
	if (!BuilderChildren.IsValid())
	{
		return;
	}
	BuilderChildren->ClearChildren();
	for (int32 i = 0; i < Draft.Children.Num(); ++i)
	{
		FString Name = Draft.Children[i].Template;
		for (const TSharedPtr<FMilMenuEntry>& Entry : BuilderEntries)
		{
			Name = Entry->Template == Draft.Children[i].Template ? Entry->Label : Name;
		}
		BuilderChildren->AddSlot().AutoHeight().Padding(0, 1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Label(FString::Printf(TEXT("%d x %s"), Draft.Children[i].Count, *Name))]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("-"), [this, i]() { if (Draft.Children.IsValidIndex(i)) { Draft.Children[i].Count = FMath::Max(1, Draft.Children[i].Count - 1); } RefreshBuilder(); }, 24.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("+"), [this, i]() { if (Draft.Children.IsValidIndex(i)) { Draft.Children[i].Count = FMath::Min(9, Draft.Children[i].Count + 1); } RefreshBuilder(); }, 24.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("X"), [this, i]() { if (Draft.Children.IsValidIndex(i)) { Draft.Children.RemoveAt(i); } RefreshBuilder(); }, 24.f)]
		];
	}
}

TSharedRef<SWidget> SMilMainMenu::BuildBuilder()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[Title(TEXT("Baukasten: eigener Verband"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)[Label(TEXT("Name"))]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 12, 0)[SNew(SEditableTextBox).Text_Lambda([this]() { return FText::FromString(Draft.Name); }).OnTextChanged_Lambda([this](const FText& T) { Draft.Name = T.ToString(); })]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)[Label(TEXT("Kurzname"))]
			+ SHorizontalBox::Slot().FillWidth(0.5f)[SNew(SEditableTextBox).Text_Lambda([this]() { return FText::FromString(Draft.ShortName); }).OnTextChanged_Lambda([this](const FText& T) { Draft.ShortName = T.ToString(); })]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
			[
				SNew(SButton).OnClicked_Lambda([this]()
				{
					int32 Index = 0;
					for (int32 k = 0; k < UE_ARRAY_COUNT(Echelons); ++k) { Index = Draft.Echelon.ToString().EndsWith(Echelons[k]) ? k : Index; }
					Draft.Echelon = FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("MilSim.Echelon.%s"), Echelons[(Index + 1) % UE_ARRAY_COUNT(Echelons)]));
					return FReply::Handled();
				})
				[SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(TEXT("Ebene: ") + EchelonName(Draft.Echelon)); })]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
			[
				SNew(SButton).OnClicked_Lambda([this]()
				{
					int32 Index = 0;
					for (int32 k = 0; k < UE_ARRAY_COUNT(Branches); ++k) { Index = Draft.Branch.ToString().EndsWith(Branches[k]) ? k : Index; }
					Draft.Branch = FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("MilSim.Branch.%s"), Branches[(Index + 1) % UE_ARRAY_COUNT(Branches)]));
					return FReply::Handled();
				})
				[SNew(STextBlock).Text_Lambda([this]() { FString B = Draft.Branch.ToString(); B.RemoveFromStart(TEXT("MilSim.Branch.")); return FText::FromString(TEXT("Gattung: ") + B); })]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton).OnClicked_Lambda([this]()
				{
					DraftSide = 1 - DraftSide;
					Draft.Faction = Setup.Sides[DraftSide].Faction;
					Draft.Children.Reset();
					RefreshBuilder();
					return FReply::Handled();
				})
				[SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(DraftSide == 0 ? TEXT("Seite: Blau") : TEXT("Seite: Rot")); })]
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 16, 0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Label(TEXT("Unterverbaende aus dem Katalog (Doppelklick: hinzufuegen)"), DimColor)]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SAssignNew(BuilderList, SListView<TSharedPtr<FMilMenuEntry>>)
					.ListItemsSource(&BuilderEntries)
					.SelectionMode(ESelectionMode::Single)
					.OnGenerateRow_Lambda([](TSharedPtr<FMilMenuEntry> Item, const TSharedRef<STableViewBase>& Owner)
					{
						return SNew(STableRow<TSharedPtr<FMilMenuEntry>>, Owner)[SNew(STextBlock).Text(FText::FromString(Item->Label))];
					})
					.OnSelectionChanged_Lambda([this](TSharedPtr<FMilMenuEntry> Item, ESelectInfo::Type) { BuilderSelected = Item; })
					.OnMouseButtonDoubleClick_Lambda([this](TSharedPtr<FMilMenuEntry> Item)
					{
						if (Item.IsValid())
						{
							Draft.Children.Add({ Item->Template, 1, FGameplayTag() });
							RefreshBuilder();
						}
					})
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Label(TEXT("Gliederung"), TitleColor)]
				+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(BuilderChildren, SVerticalBox)]]
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[Button(TEXT("Zurueck"), [this]() { Show(EScreen::Forces); }, 120.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Pruefen und speichern"), [this]()
			{
				FString Error;
				if (!MilSim::Scenario::ValidateCustomForce(Draft, &Error))
				{
					SetStatus(TEXT("Nicht gueltig: ") + Error);
					return;
				}
				if (!MilSim::Scenario::SaveCustomForce(Draft))
				{
					SetStatus(TEXT("Speichern fehlgeschlagen."));
					return;
				}
				SetStatus(FString::Printf(TEXT("Gespeichert: %s (in der Kraefteliste als [Eigen])"), *Draft.Name));
				RefreshCatalog();
				RefreshBuilder();
			})]
		];
}

// ------------------------------------------------------------------------------------------------ Optionen

TSharedRef<SWidget> SMilMainMenu::BuildOptions()
{
	auto Check = [this](const FString& Text, bool FMilScenarioOptions::* Member) -> TSharedRef<SWidget>
	{
		return SNew(SCheckBox)
			.IsChecked_Lambda([this, Member]() { return (Setup.Options.*Member) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this, Member](ECheckBoxState State) { Setup.Options.*Member = State == ECheckBoxState::Checked; })
			[Label(Text)];
	};
	auto Spin = [this](const FString& Text, float FMilScenarioOptions::* Member, float Min, float Max) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[SNew(SBox).MinDesiredWidth(200.f)[Label(Text)]]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).MinDesiredWidth(120.f)
				[
					SNew(SSpinBox<float>).MinValue(Min).MaxValue(Max)
					.Value_Lambda([this, Member]() { return Setup.Options.*Member; })
					.OnValueChanged_Lambda([this, Member](float V) { Setup.Options.*Member = V; })
				]
			];
	};
	// KE-M5: vorbereitete Stellungen je Seite (keine -> leicht -> mittel -> stark), im eigenen Aufstellungsraum fertig gebaut
	auto Prepared = [this](int32 Side) -> TSharedRef<SWidget>
	{
		return SNew(SButton).OnClicked_Lambda([this, Side]()
		{
			EMilPreparedPositions& Level = Setup.Sides[Side].PreparedPositions;
			Level = static_cast<EMilPreparedPositions>((static_cast<int32>(Level) + 1) % 4);
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text_Lambda([this, Side]()
			{
				const int32 Level = static_cast<int32>(Setup.Sides[Side].PreparedPositions);
				static const TCHAR* Names[4] = { TEXT("keine"), TEXT("leicht (Graben, 2 Kampfstaende)"),
					TEXT("mittel (Graben, 4 Kampfstaende, Unterstand)"), TEXT("stark (Graben, 6 Kampfstaende, 2 Unterstaende, Draht)") };
				return FText::FromString(FString::Printf(TEXT("Vorbereitete Stellungen %s: %s"), Side == 0 ? TEXT("Blau") : TEXT("Rot"), Names[FMath::Clamp(Level, 0, 3)]));
			})
		];
	};
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[Title(TEXT("Optionen"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Check(TEXT("Befehlsverzug (Gefechtsstaende, Funk)"), &FMilScenarioOptions::bCommandDelay)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Check(TEXT("Verwundung und Sanitaet"), &FMilScenarioOptions::bWounding)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Check(TEXT("Schuetzenminen erlaubt"), &FMilScenarioOptions::bAntiPersonnelMines)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Spin(TEXT("Windrichtung (Grad)"), &FMilScenarioOptions::WindDirectionYaw, 0.f, 359.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Spin(TEXT("Windstaerke (m/s)"), &FMilScenarioOptions::WindSpeed, 0.f, 20.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Check(TEXT("Aufstellungsphase vor dem Start (Verbaende selbst versetzen)"), &FMilScenarioOptions::bPlacementPhase)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Prepared(0)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Prepared(1)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)
		[
			SNew(SButton).OnClicked_Lambda([this]()
			{
				EMilVictoryCondition& V = Setup.Options.Victory;
				V = V == EMilVictoryCondition::None ? EMilVictoryCondition::Annihilate : V == EMilVictoryCondition::Annihilate ? EMilVictoryCondition::TimeLimit : EMilVictoryCondition::None;
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text_Lambda([this]()
				{
					const EMilVictoryCondition V = Setup.Options.Victory;
					return FText::FromString(FString::Printf(TEXT("Siegbedingung: %s"), V == EMilVictoryCondition::Annihilate ? TEXT("Gegner zerschlagen (unter 20 %)")
						: V == EMilVictoryCondition::TimeLimit ? TEXT("Zeitlimit (weniger Verluste gewinnt)") : TEXT("keine (Sandbox)")));
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Spin(TEXT("Zeitlimit (Minuten)"), &FMilScenarioOptions::TimeLimitMinutes, 1.f, 240.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[Label(TEXT("Aufstellung speichern als"))]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[SNew(SBox).MinDesiredWidth(220.f)[SNew(SEditableTextBox).Text_Lambda([this]() { return FText::FromString(SaveName); }).OnTextChanged_Lambda([this](const FText& T) { SaveName = T.ToString(); })]]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Speichern"), [this]()
			{
				SetStatus(MilSim::Scenario::SaveSetup(Setup, SaveName) ? FString::Printf(TEXT("Gespeichert: %s"), *SaveName) : FString(TEXT("Speichern fehlgeschlagen.")));
			}, 100.f)]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)[SNullWidget::NullWidget]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[Button(TEXT("Zurueck"), [this]() { Show(EScreen::ForcesRed); }, 120.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Weiter: Strategie"), [this]() { Show(EScreen::Strategy); }, 200.f)]
		];
}

// --------------------------------------------------------------------------------------------- Strategie

// ST-M3: Der Angreifer waehlt seine Strategie, danach der Verteidiger. Der Spieler waehlt hier seine eigene;
// die Gegenseite waehlt beim Aufbau des Gefechts nach ihrer Lage (UMilStrategySubsystem::SetupFromScenario),
// und er erfaehrt ihre Wahl nicht - nur, was er aufklaert.
void SMilMainMenu::RefreshStrategy()
{
	if (!StrategyBox.IsValid())
	{
		return;
	}
	StrategyBox->ClearChildren();
	const EMilStrategyRole Role = MilSim::Scenario::StrategyRole(Setup, 0);
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();

	TArray<const UMilStrategyDefinition*> Choices;
	for (const TSoftObjectPtr<UMilStrategyDefinition>& Soft : Settings->Strategies)
	{
		if (const UMilStrategyDefinition* Definition = Soft.LoadSynchronous())
		{
			if (Definition->Role == Role)
			{
				Choices.Add(Definition);
			}
		}
	}
	Choices.Sort([](const UMilStrategyDefinition& A, const UMilStrategyDefinition& B) { return A.GetName() < B.GetName(); });

	// Erster Eintrag: die KI waehlt auch fuer den Spieler (leerer Pfad in der Aufstellung)
	StrategyBox->AddSlot().AutoHeight().Padding(0, 2)
	[
		Button(FString::Printf(TEXT("%sKeine Vorgabe (Fuehrung entscheidet nach der Lage)"),
			Setup.Sides[0].Strategy.IsEmpty() ? TEXT("> ") : TEXT("   ")),
			[this]() { Setup.Sides[0].Strategy.Reset(); RefreshStrategy(); }, 620.f)
	];
	for (const UMilStrategyDefinition* Definition : Choices)
	{
		const FString Path = Definition->GetPathName();
		const bool bSelected = Setup.Sides[0].Strategy == Path;
		StrategyBox->AddSlot().AutoHeight().Padding(0, 2)
		[
			Button(FString::Printf(TEXT("%s%s"), bSelected ? TEXT("> ") : TEXT("   "), *Definition->DisplayName.ToString()),
				[this, Path]() { Setup.Sides[0].Strategy = Path; RefreshStrategy(); }, 620.f)
		];
		StrategyBox->AddSlot().AutoHeight().Padding(24, 0, 0, 6)
		[
			Label(Definition->Description.ToString(), DimColor)
		];
	}
	if (Choices.IsEmpty())
	{
		StrategyBox->AddSlot().AutoHeight()
		[
			Label(TEXT("(keine Strategien eingetragen - Projekteinstellungen, MilSim: Strategies)"), DimColor)
		];
	}
}

TSharedRef<SWidget> SMilMainMenu::BuildStrategy()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Title(TEXT("Strategie"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 2)
		[
			SNew(STextBlock).Text_Lambda([this]()
			{
				const EMilStrategyRole Role = MilSim::Scenario::StrategyRole(Setup, 0);
				return FText::FromString(Role == EMilStrategyRole::Attack
					? TEXT("Du greifst an. Waehle deine Angriffsstrategie - sie legt Streifen, Schwerpunkt, Reserve und Ziele fest.")
					: TEXT("Du verteidigst. Waehle deine Abwehrstrategie - sie legt Stellungen, Tiefe und Reserve fest."));
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
		[
			Label(TEXT("Die Gegenseite waehlt nach ihrer Lage; ihre Wahl erfaehrst du nicht. Die Fuehrungsmittel der "
				"Strategie sind ein Vorschlag - auf der Lagekarte (M) kannst du sie verschieben."), DimColor)
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(StrategyBox, SVerticalBox)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[Button(TEXT("Zurueck"), [this]() { Show(EScreen::Options); }, 120.f)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Gefecht starten"), [this]() { StartBattle(Setup); }, 200.f)]
		];
}

// ------------------------------------------------------------------------------------------------ Laden

void SMilMainMenu::RefreshLoad()
{
	if (!LoadBox.IsValid())
	{
		return;
	}
	LoadBox->ClearChildren();

	const TArray<FString> Names = MilSim::Scenario::ListSetups();
	for (const FString& Name : Names)
	{
		LoadBox->AddSlot().AutoHeight().Padding(0, 2)
		[
			Button(Name, [this, Name]()
			{
				FMilScenarioSetup Loaded;
				if (!MilSim::Scenario::LoadSetup(Name, Loaded))
				{
					SetStatus(TEXT("Laden fehlgeschlagen: ") + Name);
					return;
				}
				Setup = Loaded;
				SelectedMap = MapPaths.IndexOfByKey(Setup.MapInfo);
				SaveName = Name;
				RefreshCatalog();
				SetStatus(FString::Printf(TEXT("Geladen: %s"), *Name));
				Show(EScreen::Forces);
			}, 360.f)
		];
	}
	if (Names.IsEmpty())
	{
		LoadBox->AddSlot().AutoHeight()[Label(TEXT("(keine gespeicherten Aufstellungen)"), DimColor)];
	}
}

TSharedRef<SWidget> SMilMainMenu::BuildLoad()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[Title(TEXT("Aufstellung laden"))]
		+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(LoadBox, SVerticalBox)]]
		+ SVerticalBox::Slot().AutoHeight()[Button(TEXT("Zurueck"), [this]() { Show(EScreen::Start); }, 120.f)];
}

void SMilMainMenu::StartBattle(const FMilScenarioSetup& ToStart)
{
	FString Error;
	if (!GameInstance.IsValid() || !GameInstance->StartScenario(ToStart, &Error))
	{
		SetStatus(TEXT("Start nicht moeglich: ") + (Error.IsEmpty() ? FString(TEXT("Spielinstanz fehlt (GameInstanceClass)")) : Error));
	}
}
