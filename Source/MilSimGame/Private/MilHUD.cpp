#include "MilHUD.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilGameplayTags.h"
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

	// Fahrzeuge (P5-M2): Rahmen um den Quader (Bildschirm-Huelle der acht Ecken), Zustand und Kraftstoff
	if (const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>())
	{
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		for (const FMilVehicleId Vehicle : SelectionComp->GetSelectedVehicles())
		{
			const int32 Index = VStore.IndexOf(Vehicle);
			if (Index == INDEX_NONE)
			{
				continue;
			}
			const FMilVehicleTransform& T = VStore.GetTransforms()[Index];
			const FVector D = VStore.GetDefinitions()[Index]->Dimensions;
			FBox2D Box(ForceInit);
			for (int32 Corner = 0; Corner < 8; ++Corner)
			{
				const FVector Local((Corner & 1 ? 0.5f : -0.5f) * D.X, (Corner & 2 ? 0.5f : -0.5f) * D.Y, Corner & 4 ? D.Z : 0.f);
				FVector2D P;
				if (PC->ProjectWorldLocationToScreen(T.Location + FRotator(0.f, T.Yaw, 0.f).RotateVector(Local), P, true))
				{
					Box += P;
				}
			}
			if (!Box.bIsValid)
			{
				continue;
			}
			const FLinearColor& C = SelectionMarkerColor;
			const FVector2D Min = Box.Min - FVector2D(4.f), Max = Box.Max + FVector2D(4.f);
			const float CL = FMath::Min(14.f, (Max.X - Min.X) * 0.3f);
			DrawLine(Min.X, Min.Y, Min.X + CL, Min.Y, C, 2.f); DrawLine(Min.X, Min.Y, Min.X, Min.Y + CL, C, 2.f);
			DrawLine(Max.X, Min.Y, Max.X - CL, Min.Y, C, 2.f); DrawLine(Max.X, Min.Y, Max.X, Min.Y + CL, C, 2.f);
			DrawLine(Min.X, Max.Y, Min.X + CL, Max.Y, C, 2.f); DrawLine(Min.X, Max.Y, Min.X, Max.Y - CL, C, 2.f);
			DrawLine(Max.X, Max.Y, Max.X - CL, Max.Y, C, 2.f); DrawLine(Max.X, Max.Y, Max.X, Max.Y - CL, C, 2.f);
			// Balken: Rumpf (Zustand), Kraftstoff
			const UMilVehicleDefinition* Def = VStore.GetDefinitions()[Index];
			const int32 Hull = Def->FindZone(MilSimTags::VehicleZone_Hull);
			const float HullFraction = Hull != INDEX_NONE ? VStore.GetRuntimes()[Index].ZoneHealth[Hull] / FMath::Max(1.f, Def->Zones[Hull].MaxHealth) : 1.f;
			const FVector2D TopLeft((Min.X + Max.X) * 0.5f - BarWidth * 0.5f, Min.Y - 14.f);
			DrawBar(TopLeft, HullFraction, FLinearColor::LerpUsingHSV(FLinearColor::Red, FLinearColor::Green, HullFraction));
			DrawBar(TopLeft + FVector2D(0.f, 6.f), VStore.GetStates()[Index].Fuel / FMath::Max(1.f, Def->Fuel.Capacity), FLinearColor(0.9f, 0.6f, 0.1f));
		}
	}

	const int32 NumVehicles = SelectionComp->GetSelectedVehicles().Num();
	DrawText(NumVehicles > 0 ? FString::Printf(TEXT("Ausgewaehlt: %d Soldaten, %d Fahrzeuge"), SelectionComp->GetSelection().Num(), NumVehicles)
		: FString::Printf(TEXT("Ausgewaehlt: %d"), SelectionComp->GetSelection().Num()), FLinearColor::White, 16.f, 16.f);

	// Formation der Auswahl (F-M5)
	AMilPlayerController::FFormationChoices FormationChoices;
	if (PC->GetFormationChoices(FormationChoices))
	{
		DrawText(TEXT("Formation: ") + FormationChoices.Header, FLinearColor(0.7f, 0.9f, 1.f), 16.f, 70.f);
	}
	// Laufende Taktik der Auswahl (T-M2)
	TArray<TPair<FGameplayTag, FString>> Tactics;
	FString Running;
	if (PC->GetTacticChoices(Tactics, Running) && !Running.IsEmpty())
	{
		DrawText(TEXT("Taktik: ") + Running, FLinearColor(1.f, 0.75f, 0.5f), 16.f, 88.f);
	}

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

	// Staerke je Seite oben Mitte (E-M1): handlungsfaehig / Soll
	if (Canvas)
	{
		if (const UMilUnitSubsystem* UnitSys = GetWorld()->GetSubsystem<UMilUnitSubsystem>())
		{
			TArray<TPair<FGameplayTag, UMilUnitSubsystem::FStrength>> Strengths;
			UnitSys->ComputeFactionStrengths(Strengths);
			FString StrengthText;
			for (const TPair<FGameplayTag, UMilUnitSubsystem::FStrength>& Pair : Strengths)
			{
				FString Name = Pair.Key.ToString();
				int32 Dot;
				if (Name.FindLastChar(TEXT('.'), Dot)) { Name = Name.RightChop(Dot + 1); }
				Name = Name == TEXT("Blue") ? TEXT("Blau") : Name == TEXT("Red") ? TEXT("Rot") : Name;
				StrengthText += FString::Printf(TEXT("%s%s %d / %d"), StrengthText.IsEmpty() ? TEXT("") : TEXT("   ·   "), *Name, Pair.Value.Active, Pair.Value.Target);
			}
			if (!StrengthText.IsEmpty())
			{
				float TextW = 0.f, TextH = 0.f;
				GetTextSize(StrengthText, TextW, TextH, nullptr, 1.3f);
				DrawText(StrengthText, FLinearColor::White, (Canvas->ClipX - TextW) * 0.5f, 12.f, nullptr, 1.3f);
			}
		}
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
