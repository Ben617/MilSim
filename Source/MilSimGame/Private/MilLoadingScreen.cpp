#include "MilLoadingScreen.h"
#include "MilLoadProgress.h"
#include "MilSimLog.h"
#include "MoviePlayer.h"
#include "Misc/SlowTask.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

namespace
{
	// Ladebildschirm: Titel, Balken, Abschnitt und verstrichene Zeit. Wird vom Thread des Ladebildschirms gezeichnet;
	// die Werte kommen ueber die Sperre aus MilSim::LoadProgress.
	class SMilLoadingWidget : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMilLoadingWidget) {}
			SLATE_ARGUMENT(FText, Title)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			const double Start = FPlatformTime::Seconds();
			ChildSlot
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.025f, 0.02f))
				.HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(640.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
						[
							SNew(STextBlock).Text(InArgs._Title).Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
								.ColorAndOpacity(FLinearColor(0.85f, 0.88f, 0.8f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
						[
							SNew(SBox).HeightOverride(14.f)
							[
								SNew(SProgressBar).FillColorAndOpacity(FLinearColor(0.45f, 0.55f, 0.3f))
									.Percent_Lambda([]() { float F; FText T; MilSim::LoadProgress::Get(F, T); return TOptional<float>(F); })
							]
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13)).ColorAndOpacity(FLinearColor(0.7f, 0.72f, 0.66f))
								.Text_Lambda([Start]()
								{
									float F; FText T;
									MilSim::LoadProgress::Get(F, T);
									return FText::FromString(FString::Printf(TEXT("%s  -  %.0f %%, %.0f s"), *T.ToString(), F * 100.f, FPlatformTime::Seconds() - Start));
								})
						]
					]
				]
			];
		}
	};
}

namespace MilSim::LoadingScreen
{
	void RunWithProgress(const FText& Title, TFunctionRef<void()> Work)
	{
		FMilLoadProgressScope Scope;
		const double Start = FPlatformTime::Seconds();
		const bool bScreen = FSlateApplication::IsInitialized() && !IsRunningCommandlet() && !GUsingNullRHI && !FApp::IsUnattended();
		if (GIsEditor)
		{
			// Spiel im Editor: Fortschrittsdialog, der bei jeder Meldung weitergeschaltet wird
			FScopedSlowTask Task(1.f, Title);
			if (bScreen)
			{
				Task.MakeDialog(false);
			}
			float Last = 0.f;
			MilSim::LoadProgress::SetListener([&Task, &Last](float Fraction, const FText& Text)
			{
				if (IsInGameThread())
				{
					Task.EnterProgressFrame(FMath::Max(0.f, Fraction - Last), Text);
					Last = FMath::Max(Last, Fraction);
				}
			});
			Work();
			MilSim::LoadProgress::SetListener(nullptr);
		}
		else if (bScreen && IsMoviePlayerEnabled())
		{
			// Spiel: Ladebildschirm auf eigenem Thread; endet mit WaitForMovieToFinish (Laden fertig)
			FLoadingScreenAttributes Attributes;
			Attributes.bAutoCompleteWhenLoadingCompletes = true;
			Attributes.bWaitForManualStop = false;
			Attributes.MinimumLoadingScreenDisplayTime = 0.f;
			Attributes.WidgetLoadingScreen = SNew(SMilLoadingWidget).Title(Title);
			GetMoviePlayer()->SetupLoadingScreen(Attributes);
			const bool bPlaying = GetMoviePlayer()->PlayMovie();
			Work();
			if (bPlaying)
			{
				GetMoviePlayer()->WaitForMovieToFinish();
			}
		}
		else
		{
			Work();
		}
		UE_LOG(LogMilSim, Log, TEXT("Aufbau mit Fortschrittsanzeige: %.1f s"), FPlatformTime::Seconds() - Start);
	}
}
