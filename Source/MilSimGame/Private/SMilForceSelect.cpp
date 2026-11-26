#include "SMilForceSelect.h"
#include "MilScenarioSetup.h"
#include "MilSimSettings.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace FS = MilSim::ForceSelect;

namespace
{
	const FLinearColor SelTextColor(0.9f, 0.92f, 0.95f);
	const FLinearColor SelDimColor(0.55f, 0.6f, 0.65f);
	const FLinearColor SelTitleColor(1.f, 0.85f, 0.4f);
	const FLinearColor SelActiveColor(1.f, 0.75f, 0.3f);
	const FLinearColor SelPanelColor(0.07f, 0.08f, 0.1f, 1.f);

	TSharedRef<STextBlock> SelText(const FString& Value, const FLinearColor& Color = SelTextColor, int32 Size = 10)
	{
		return SNew(STextBlock).Text(FText::FromString(Value)).ColorAndOpacity(Color).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	}
}

void SMilForceSelect::Construct(const FArguments& InArgs)
{
	Setup = InArgs._Setup;
	Side = FMath::Clamp(InArgs._Side, 0, 1);
	OnBack = InArgs._OnBack;
	OnNext = InArgs._OnNext;
	OnBuilder = InArgs._OnBuilder;
	FMilForceSelectModel::Nations(Nations);
	for (int32 k = 0; k < Nations.Num(); ++k)
	{
		NationOptions.Add(MakeShared<int32>(k));
	}
	static const TCHAR* WindowNames[4] = { TEXT("Land"), TEXT("Luft"), TEXT("See"), TEXT("Weltraum") };	// Reihenfolge FS::WindowOfService
	TSharedRef<SVerticalBox> Windows = SNew(SVerticalBox);
	for (int32 w : { 0, 2, 1, 3 })	// Anzeige: Land, See, Luft, Weltraum
	{
		Windows->AddSlot().FillHeight(w == 3 ? 0.5f : 1.f).Padding(0, 0, 0, 6)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(SelPanelColor).Padding(6.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[SelText(WindowNames[w], SelTitleColor, 11)]
				+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(WindowBoxes[w], SVerticalBox)]]
			]
		];
	}
	// EA-M3a: Bau-Punkte fuer Befestigungen - aus den Punkten der Seite gekauft, in der Aufstellungsphase verbaut
	Windows->AddSlot().AutoHeight()
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(SelPanelColor).Padding(6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).ColorAndOpacity(SelTextColor).Text_Lambda([this]()
				{
					const int32 Points = Setup ? Setup->Sides[Side].FortificationPoints : 0;
					return FText::FromString(FString::Printf(TEXT("Befestigungen: Bau-Punkte (= %.0f Punkte)"), FMilForceSelectModel::FortificationForcePoints(Points)));
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).MinDesiredWidth(110.f)
				[
					SNew(SSpinBox<int32>).MinValue(0).MaxValue(5000).MinSliderValue(0).MaxSliderValue(2000).Delta(10)
					.Value_Lambda([this]() { return Setup ? Setup->Sides[Side].FortificationPoints : 0; })
					.OnValueChanged_Lambda([this](int32 V) { if (Setup) { Setup->Sides[Side].FortificationPoints = FMath::Max(0, V); } })
				]
			]
		]
	];

	ChildSlot
	[
		SNew(SVerticalBox)
		// Kopf: Schritt, Staat, Punkte
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SelText(Side == 0 ? TEXT("Schritt 1/2: Blau (Spieler)") : TEXT("Schritt 2/2: Rot (Gegner)"), SelTitleColor, 18)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).ColorAndOpacity(SelTitleColor).Text_Lambda([this]()
				{
					const float Own = Setup ? Model.SidePoints(Setup->Sides[Side]) : 0.f;
					return FText::FromString(FString::Printf(TEXT("Punkte %.0f"), Own));
				})
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SHorizontalBox)
			// Links: Knopfflaechen und Einheiten
			+ SHorizontalBox::Slot().FillWidth(1.5f).Padding(0, 0, 16, 0)
			[
				SNew(SScrollBox)
				// Spieltest 2026-11-15: das Land-Menue stand klein rechts oben neben den Punkten und wurde uebersehen - jetzt der
				// erste Schritt links, gross
				+ SScrollBox::Slot().Padding(0, 0, 0, 4)[SelText(TEXT("Land"), SelDimColor)]
				+ SScrollBox::Slot().Padding(0, 0, 0, 10)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SBox).MinDesiredWidth(340.f)
						[
							SNew(SComboBox<TSharedPtr<int32>>)
					.OptionsSource(&NationOptions)
					.OnGenerateWidget_Lambda([this](TSharedPtr<int32> Option) -> TSharedRef<SWidget>
					{
						return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13)).Text(FText::FromString(Nations.IsValidIndex(*Option) ? Nations[*Option].Value : FString()));
					})
					.OnSelectionChanged_Lambda([this](TSharedPtr<int32> Option, ESelectInfo::Type)
					{
						if (Option.IsValid() && Nations.IsValidIndex(*Option))
						{
							Model.SetNation(Nations[*Option].Key);
							if (Setup)
							{
								Setup->Sides[Side].Nation = Nations[*Option].Key;
							}
							Marked = INDEX_NONE;
							RefreshLeft();
						}
					})
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).Text_Lambda([this]() { return FText::FromString(NationName(Model.GetNation())); })
					]
						]
					]
				]
				+ SScrollBox::Slot().Padding(0, 0, 0, 4)[SelText(TEXT("Teilstreitkraft"), SelDimColor)]
				+ SScrollBox::Slot().Padding(0, 0, 0, 8)[SAssignNew(ServiceBox, SWrapBox).UseAllottedSize(true)]
				+ SScrollBox::Slot().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock).ColorAndOpacity(SelDimColor).Text_Lambda([this]()
					{
						return FText::FromString(FString::Printf(TEXT("Truppengattung (%s)"), *FS::ServiceName(Model.GetService())));
					})
				]
				+ SScrollBox::Slot().Padding(0, 0, 0, 8)[SAssignNew(BranchArea, SVerticalBox)]
				+ SScrollBox::Slot().Padding(0, 0, 0, 4)[SelText(TEXT("Groesse"), SelDimColor)]
				+ SScrollBox::Slot().Padding(0, 0, 0, 8)[SAssignNew(EchelonBox, SWrapBox).UseAllottedSize(true)]
				+ SScrollBox::Slot().Padding(0, 0, 0, 6)
				[
					SNew(SEditableTextBox).HintText(FText::FromString(TEXT("Suche ueber alle Einheiten des Landes (Kurzname, Name, Gattung)")))
					.OnTextChanged_Lambda([this](const FText& Value) { Model.SetSearch(Value.ToString()); RefreshLeft(); })
				]
				+ SScrollBox::Slot().Padding(0, 0, 0, 4)[SelText(TEXT("Einheiten (Doppelklick oder Hinzufuegen)"), SelDimColor)]
				+ SScrollBox::Slot()[SAssignNew(EntryBox, SVerticalBox)]
				+ SScrollBox::Slot().Padding(0, 8, 0, 0)
				[
					SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(SelDimColor).Text_Lambda([this]()
					{
						const TArray<FMilForceSelectModel::FItem>& Items = Model.GetItems();
						if (!Items.IsValidIndex(Marked))
						{
							return FText::FromString(TEXT("Eintrag anklicken fuer die Beschreibung"));
						}
						const FMilForceSelectModel::FItem& Item = Items[Marked];
						return FText::FromString(FString::Printf(TEXT("%s (%s): %s"), *Item.Entry.Label, *FS::EchelonName(Item.Entry.Echelon),
							Item.Description.IsEmpty() ? TEXT("keine Beschreibung") : *Item.Description));
					})
				]
			]
			// Rechts: vier Fenster und Bau-Punkte
			+ SHorizontalBox::Slot().FillWidth(1.f)[Windows]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[SmallButton(TEXT("Zurueck"), [this]() { OnBack.ExecuteIfBound(); }, 120.f)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[SmallButton(TEXT("Baukasten: eigener Verband"), [this]() { OnBuilder.ExecuteIfBound(); }, 220.f)]
			+ SHorizontalBox::Slot().FillWidth(1.f)[SNullWidget::NullWidget]
			+ SHorizontalBox::Slot().AutoWidth()[SmallButton(Side == 0 ? TEXT("Weiter: Rot") : TEXT("Weiter: Optionen"), [this]() { OnNext.ExecuteIfBound(); }, 180.f)]
		]
	];
	Refresh();
}

void SMilForceSelect::Refresh()
{
	if (!Setup)
	{
		return;
	}
	Model.Rebuild(Setup->Sides[Side].Faction);
	Model.SetNation(Setup->Sides[Side].Nation);
	RefreshLeft();
	RefreshRight();
}

FString SMilForceSelect::NationName(const FGameplayTag& Nation) const
{
	const TPair<FGameplayTag, FString>* Found = Nations.FindByPredicate([&Nation](const TPair<FGameplayTag, FString>& N) { return N.Key == Nation; });
	return Found ? Found->Value : Nation.ToString();
}

TSharedRef<SWidget> SMilForceSelect::ChoiceButton(const FString& Label, bool bActive, bool bEnabled, const FString& Tooltip, TFunction<void()> OnClick) const
{
	return SNew(SBox).Padding(FMargin(0, 0, 6, 6))
	[
		SNew(SButton)
		.IsEnabled(bEnabled)
		.ToolTipText(FText::FromString(Tooltip))
		.ButtonColorAndOpacity(bActive ? SelActiveColor : FLinearColor::White)
		.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
		[
			SNew(SBox).Padding(FMargin(6.f, 2.f))[SNew(STextBlock).Text(FText::FromString(Label))]
		]
	];
}

TSharedRef<SWidget> SMilForceSelect::SmallButton(const FString& Label, TFunction<void()> OnClick, float Width) const
{
	return SNew(SBox).MinDesiredWidth(Width)
	[
		SNew(SButton).HAlign(HAlign_Center).OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
		[SNew(STextBlock).Text(FText::FromString(Label))]
	];
}

void SMilForceSelect::RefreshLeft()
{
	if (!ServiceBox.IsValid())
	{
		return;
	}
	// Teilstreitkraefte: alle zeigen (NU-M1: mit Marine Corps), die ohne Gattung beim Staat ausgegraut (Weltraum: vorerst leer)
	ServiceBox->ClearChildren();
	TArray<FGameplayTag> Services;
	Model.GetServices(Services);
	for (const FGameplayTag& Service : FS::AllServices())
	{
		TArray<const FS::FBranchRow*> Rows;
		MilSim::ForceSelect::Branches(FS::GetBranchTable(), Model.GetNation(), Service, Rows);
		const bool bHas = !Rows.IsEmpty();
		ServiceBox->AddSlot()[ChoiceButton(FS::ServiceName(Service), Model.GetService() == Service, bHas,
			bHas ? FString() : FString(TEXT("noch keine Einheiten")), [this, Service]() { Model.SetService(Service); Marked = INDEX_NONE; RefreshLeft(); })];
	}
	// Gattungen in Spalten je Rolle (ND-M1, Wunsch des Benutzers: wie seine Tabelle - Kampftruppen | Kampfunterstuetzer |
	// ... nebeneinander, die Gattungen untereinander). Bei schmalem Fenster brechen die Spalten in die naechste Zeile um.
	BranchArea->ClearChildren();
	TArray<const FS::FBranchRow*> Rows;
	Model.GetBranches(Rows);
	TArray<FString> Roles;
	for (const FS::FBranchRow* Row : Rows)
	{
		Roles.AddUnique(Row->Role);
	}
	TSharedRef<SWrapBox> Columns = SNew(SWrapBox).UseAllottedSize(true);
	for (const FString& Role : Roles)
	{
		TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
		if (!Role.IsEmpty())
		{
			Column->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[SelText(FS::RoleName(Role), SelTitleColor, 10)];
		}
		for (const FS::FBranchRow* Row : Rows)
		{
			if (Row->Role != Role)
			{
				continue;
			}
			const FGameplayTag Branch = Row->Branch;
			const FString Tooltip = Row->Native.IsEmpty() ? Row->Source : FString::Printf(TEXT("%s - %s"), *Row->Native, *Row->Source);
			Column->AddSlot().AutoHeight().Padding(0, 0, 0, 2)[ChoiceButton(Row->Name, Model.GetBranch() == Branch, true, Tooltip,
				[this, Branch]() { Model.SetBranch(Branch); Marked = INDEX_NONE; RefreshLeft(); })];
		}
		Columns->AddSlot().Padding(0, 0, 12, 8)[SNew(SBox).MinDesiredWidth(150.f)[Column]];
	}
	BranchArea->AddSlot().AutoHeight()[Columns];
	if (Rows.IsEmpty())
	{
		BranchArea->AddSlot().AutoHeight()[SelText(TEXT("noch keine Einheiten"), SelDimColor)];
	}
	// Groessen: nur, was es in der Gattung gibt; ohne Gliederung bzw. bewusst ausgegraut nicht waehlbar
	EchelonBox->ClearChildren();
	TArray<FS::FEchelonChoice> Choices;
	Model.GetEchelons(Choices);
	for (const FS::FEchelonChoice& Choice : Choices)
	{
		const FGameplayTag Echelon = Choice.Echelon;
		const bool bAvailable = Choice.State == FS::EEchelonState::Available;
		const FString Label = bAvailable ? FString::Printf(TEXT("%s (%d)"), *FS::EchelonName(Echelon), Choice.Count) : FS::EchelonName(Echelon);
		const FString Tooltip = Choice.State == FS::EEchelonState::Disabled ? TEXT("zurueckgestellt") : bAvailable ? FString() : TEXT("keine Gliederung");
		EchelonBox->AddSlot()[ChoiceButton(Label, Model.GetEchelon() == Echelon, bAvailable, Tooltip,
			[this, Echelon]() { Model.SetEchelon(Echelon); Marked = INDEX_NONE; RefreshLeft(); })];
	}
	// Einheiten
	EntryBox->ClearChildren();
	TArray<int32> Visible;
	Model.GetVisible(Visible);
	const TArray<FMilForceSelectModel::FItem>& Items = Model.GetItems();
	for (const int32 k : Visible)
	{
		const FMilForceSelectModel::FItem& Item = Items[k];
		const FString Info = FString::Printf(TEXT("%d Soldaten, %d Fahrzeuge, %.0f Punkte"), Item.Strength.Soldiers, Item.Strength.Vehicles, Item.Strength.Points);
		EntryBox->AddSlot().AutoHeight().Padding(0, 1)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([this, k]() { return Marked == k ? FLinearColor(0.16f, 0.14f, 0.08f) : SelPanelColor; })
			.Padding(FMargin(6.f, 3.f))
			.OnMouseButtonDown_Lambda([this, k](const FGeometry&, const FPointerEvent&) { Marked = k; return FReply::Handled(); })
			.OnMouseDoubleClick_Lambda([this, k](const FGeometry&, const FPointerEvent&)
			{
				if (Setup)
				{
					Model.Add(Setup->Sides[Side], k);
					RefreshRight();
				}
				return FReply::Handled();
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SelText(Item.ShortName.IsEmpty() ? Item.Entry.Label : FString::Printf(TEXT("%s  -  %s"), *Item.ShortName, *Item.Entry.Label))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0)[SelText(Info, SelDimColor, 9)]
				+ SHorizontalBox::Slot().AutoWidth()[SmallButton(TEXT("Hinzufuegen"), [this, k]() { if (Setup) { Model.Add(Setup->Sides[Side], k); RefreshRight(); } }, 100.f)]
			]
		];
	}
	if (Visible.IsEmpty())
	{
		EntryBox->AddSlot().AutoHeight()[SelText(Model.GetSearch().IsEmpty() ? TEXT("keine Gliederung in dieser Gattung und Groesse") : TEXT("nichts gefunden"), SelDimColor)];
	}
}

void SMilForceSelect::RefreshRight()
{
	if (!Setup || !WindowBoxes[0].IsValid())
	{
		return;
	}
	const TArray<FGameplayTag> Services = FS::AllServices();
	for (int32 w = 0; w < 4; ++w)
	{
		WindowBoxes[w]->ClearChildren();
	}
	TArray<FMilScenarioForce>& Forces = Setup->Sides[Side].Forces;
	int32 Counts[4] = { 0, 0, 0, 0 };
	for (int32 i = 0; i < Forces.Num(); ++i)
	{
		const int32 w = FS::WindowOfService(Model.WindowOf(Forces[i]));	// NU-M1: Marine Corps im Fenster Land
		++Counts[w];
		const FMilForceSelectModel::FItem* Item = Model.FindItem(Forces[i]);
		const FString Label = Item ? Item->Entry.Label : (Forces[i].CustomForce.IsEmpty() ? Forces[i].Template : Forces[i].CustomForce);
		WindowBoxes[w]->AddSlot().AutoHeight().Padding(0, 1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[SelText(FString::Printf(TEXT("%d x %s"), Forces[i].Count, *Label))]
			+ SHorizontalBox::Slot().AutoWidth()[SmallButton(TEXT("-"), [this, i]() { auto& F = Setup->Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].Count = FMath::Max(1, F[i].Count - 1); } RefreshRight(); })]
			+ SHorizontalBox::Slot().AutoWidth()[SmallButton(TEXT("+"), [this, i]() { auto& F = Setup->Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].Count = FMath::Min(20, F[i].Count + 1); } RefreshRight(); })]
			+ SHorizontalBox::Slot().AutoWidth()[SmallButton(Forces[i].bMounted ? TEXT("aufges.") : TEXT("abges."), [this, i]() { auto& F = Setup->Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].bMounted = !F[i].bMounted; } RefreshRight(); }, 60.f)]
			// Kapitel AU im Menue: Handwerk und Koerper fuer alle Soldaten der Kraft (Umlauf, Vorgabe = Einheitendefinition)
			+ SHorizontalBox::Slot().AutoWidth()[SmallButton(MilSim::Scenario::TrainingLabel(Forces[i].CraftLevel, true), [this, i]() { auto& F = Setup->Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].CraftLevel = MilSim::Scenario::NextTrainingLevel(F[i].CraftLevel, MilSim::Scenario::NumTrainingLevels(true)); } RefreshRight(); }, 110.f)]
			+ SHorizontalBox::Slot().AutoWidth()[SmallButton(MilSim::Scenario::TrainingLabel(Forces[i].PhysicalLevel, false), [this, i]() { auto& F = Setup->Sides[Side].Forces; if (F.IsValidIndex(i)) { F[i].PhysicalLevel = MilSim::Scenario::NextTrainingLevel(F[i].PhysicalLevel, MilSim::Scenario::NumTrainingLevels(false)); } RefreshRight(); }, 110.f)]
			+ SHorizontalBox::Slot().AutoWidth()[SmallButton(TEXT("X"), [this, i]() { auto& F = Setup->Sides[Side].Forces; if (F.IsValidIndex(i)) { F.RemoveAt(i); } RefreshRight(); })]
		];
	}
	for (int32 w = 0; w < 4; ++w)
	{
		if (Counts[w] == 0)
		{
			WindowBoxes[w]->AddSlot().AutoHeight()[SelText(w == 3 ? TEXT("(vorerst keine Einheiten)") : TEXT("(leer)"), SelDimColor)];
		}
	}
}

TSharedRef<SWidget> MakeForceSelectWidget(FMilScenarioSetup* Setup, int32 Side)
{
	return SNew(SMilForceSelect).Setup(Setup).Side(Side);
}
