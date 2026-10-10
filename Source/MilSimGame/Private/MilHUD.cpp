#include "MilHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "MilPlayerController.h"
#include "MilControlGroups.h"
#include "MilSelection.h"
#include "MilSelectionComponent.h"
#include "MilUnitSubsystem.h"

void AMilHUD::DrawHUD()
{
	Super::DrawHUD();
	DrawSelectionMarkers();
	DrawSelectionBox();
}

void AMilHUD::DrawSelectionBox()
{
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	FVector2D Start, End;
	if (!PC || !PC->GetActiveSelectionBox(Start, End))
	{
		return;
	}
	const FBox2D Rect = MilSim::Selection::MakeRect(Start, End);
	const FVector2D Size = Rect.GetSize();

	FLinearColor Fill = SelectionBoxColor;
	Fill.A = 0.15f;
	DrawRect(Fill, Rect.Min.X, Rect.Min.Y, Size.X, Size.Y);

	const FLinearColor& C = SelectionBoxColor;
	DrawLine(Rect.Min.X, Rect.Min.Y, Rect.Max.X, Rect.Min.Y, C, 1.f);
	DrawLine(Rect.Max.X, Rect.Min.Y, Rect.Max.X, Rect.Max.Y, C, 1.f);
	DrawLine(Rect.Max.X, Rect.Max.Y, Rect.Min.X, Rect.Max.Y, C, 1.f);
	DrawLine(Rect.Min.X, Rect.Max.Y, Rect.Min.X, Rect.Min.Y, C, 1.f);
}

void AMilHUD::DrawSelectionMarkers()
{
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	const UMilSelectionComponent* SelectionComp = PC ? PC->GetSelectionComponent() : nullptr;
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!SelectionComp || !Units)
	{
		return;
	}

	const FMilUnitStore& Store = Units->GetStore();
	const float H = MarkerHalfSize;
	const float L = H * 0.5f; // Laenge der Eckwinkel
	for (const FMilUnitId Id : SelectionComp->GetSelection().GetUnits())
	{
		const FMilUnitTransform* Transform = Store.FindTransform(Id);
		if (!Transform)
		{
			continue;
		}
		FVector2D P;
		if (!PC->ProjectWorldLocationToScreen(Transform->Location + FVector(0.f, 0.f, SelectionComp->ProjectionHeightOffset), P, true))
		{
			continue;
		}
		// Eckwinkel um die Einheit
		const FLinearColor& C = SelectionMarkerColor;
		DrawLine(P.X - H, P.Y - H, P.X - H + L, P.Y - H, C, 2.f); DrawLine(P.X - H, P.Y - H, P.X - H, P.Y - H + L, C, 2.f);
		DrawLine(P.X + H, P.Y - H, P.X + H - L, P.Y - H, C, 2.f); DrawLine(P.X + H, P.Y - H, P.X + H, P.Y - H + L, C, 2.f);
		DrawLine(P.X - H, P.Y + H, P.X - H + L, P.Y + H, C, 2.f); DrawLine(P.X - H, P.Y + H, P.X - H, P.Y + H - L, C, 2.f);
		DrawLine(P.X + H, P.Y + H, P.X + H - L, P.Y + H, C, 2.f); DrawLine(P.X + H, P.Y + H, P.X + H, P.Y + H - L, C, 2.f);
	}

	DrawText(FString::Printf(TEXT("Ausgewaehlt: %d"), SelectionComp->GetSelection().Num()), FLinearColor::White, 16.f, 16.f);

	FString Groups;
	const FMilControlGroups& ControlGroups = SelectionComp->GetControlGroups();
	for (int32 Index = 1; Index <= FMilControlGroups::NumGroups; ++Index)
	{
		const int32 Key = Index % FMilControlGroups::NumGroups; // Reihenfolge 1..9, 0
		if (const int32 Num = ControlGroups.Get(Key).Num())
		{
			Groups += FString::Printf(TEXT("[%d: %d]  "), Key, Num);
		}
	}
	if (!Groups.IsEmpty())
	{
		DrawText(TEXT("Gruppen: ") + Groups, FLinearColor::White, 16.f, 34.f);
	}

	const FString Feedback = PC->GetCommandFeedback();
	if (!Feedback.IsEmpty())
	{
		DrawText(Feedback, FLinearColor::Yellow, 16.f, 52.f);
	}
}
