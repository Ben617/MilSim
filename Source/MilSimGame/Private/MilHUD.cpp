#include "MilHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "MilPlayerController.h"
#include "MilControlGroups.h"
#include "MilSelection.h"
#include "MilSelectionComponent.h"
#include "MilUnitSubsystem.h"
#include "MilPosture.h"
#include "MilGameplayTags.h"
#include "MilWeaponCycle.h"
#include "MilSimProfiling.h"

void AMilHUD::DrawHUD()
{
	MILSIM_PROFILE_SCOPE(MilSim::Profiling::Get(GetWorld()), Hud);
	Super::DrawHUD();
	DrawUnitBars();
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

	// Vorschau des Rechtsklick-Befehls am Mauszeiger (P4-M4)
	const FString Preview = PC->GetContextPreview();
	float MouseX, MouseY;
	if (!Preview.IsEmpty() && PC->GetMousePosition(MouseX, MouseY))
	{
		DrawText(Preview, FLinearColor(0.7f, 1.f, 0.7f), MouseX + 18.f, MouseY + 18.f);
	}

	const FString Feedback = PC->GetCommandFeedback();
	if (!Feedback.IsEmpty())
	{
		DrawText(Feedback, FLinearColor::Yellow, 16.f, 52.f);
	}

	// Spieltempo oben rechts (nur wenn nicht Echtzeit)
	const float Speed = PC->GetSimulationSpeed();
	if (!FMath::IsNearlyEqual(Speed, 1.f) && Canvas)
	{
		const FString SpeedText = Speed <= 0.f ? TEXT("PAUSE  (P)") : FString::Printf(TEXT("Tempo x%s  (Num +/-)"), *FString::SanitizeFloat(Speed, 0));
		DrawText(SpeedText, Speed <= 0.f ? FLinearColor(1.f, 0.4f, 0.3f) : FLinearColor(1.f, 0.85f, 0.3f), Canvas->ClipX - 260.f, 16.f, nullptr, 1.4f);
	}
}

void AMilHUD::DrawBar(const FVector2D& TopLeft, float Fraction, const FLinearColor& Color)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), TopLeft.X - 1.f, TopLeft.Y - 1.f, BarWidth + 2.f, 5.f);
	DrawRect(Color, TopLeft.X, TopLeft.Y, BarWidth * FMath::Clamp(Fraction, 0.f, 1.f), 3.f);
}

void AMilHUD::DrawUnitBars()
{
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	const UMilSelectionComponent* SelectionComp = PC ? PC->GetSelectionComponent() : nullptr;
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!SelectionComp || !Units)
	{
		return;
	}
	const FMilUnitStore& Store = Units->GetStore();
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const FMilUnitHealth& Health = Store.GetHealth()[i];
		const bool bSelected = SelectionComp->GetSelection().Contains(Store.GetIdentities()[i].Id);
		const bool bHurt = Health.Health < Health.MaxHealth;
		if ((!bSelected && !bHurt) || Health.Condition == MilSimTags::Condition_Dead)
		{
			continue;
		}
		const float Height = MilSim::Posture::FindModifiers(Store.GetStats()[i], Store.GetPostures()[i].Current).Height;
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(Store.GetTransforms()[i].Location + FVector(0.f, 0.f, Height + 40.f), Screen, true))
		{
			continue;
		}
		const FVector2D TopLeft(Screen.X - BarWidth * 0.5f, Screen.Y);
		const float HealthFraction = Health.Health / FMath::Max(1.f, Health.MaxHealth);
		DrawBar(TopLeft, HealthFraction, FLinearColor::LerpUsingHSV(FLinearColor::Red, FLinearColor::Green, HealthFraction));

		const FMilUnitWeaponState& Weapon = Store.GetWeaponStates()[i];
		if (bSelected && Weapon.bHasWeapon)
		{
			const float AmmoFraction = static_cast<float>(Weapon.RoundsLoaded()) / FMath::Max(1, Store.GetWeaponStats()[i].MagazineCapacity);
			DrawBar(TopLeft + FVector2D(0.f, 6.f), Weapon.IsReloading() ? 0.f : AmmoFraction, FLinearColor(0.3f, 0.6f, 1.f));
		}
	}
}
