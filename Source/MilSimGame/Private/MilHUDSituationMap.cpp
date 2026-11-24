#include "MilHUD.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "MilControlMeasure.h"
#include "MilControlMeasureSubsystem.h"
#include "MilMinimapSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilPlayerController.h"
#include "MilScenarioSubsystem.h"
#include "MilSelectionComponent.h"
#include "MilOrganizationSubsystem.h"
#include "MilSelection.h"
#include "MilSimProfiling.h"
#include "MilStrategySubsystem.h"
#include "MilUnitSubsystem.h"

// Lagekarte (Kapitel ST, ST-M6): Vollbildkarte aus dem Untergrundbild der Minimap und den taktischen Zeichen.
// Kein neues Rendern der Welt - dieselben Daten wie Minimap (Gelaende) und Lagebild (Zeichen, D-M6), nur
// grosse Darstellung mit waehlbarer Ebene, Zoom und Verschieben. Das Spiel laeuft weiter.

void AMilHUD::DrawSymbol(const FVector2D& P, const FMilSymbol& Symbol, const FGameplayTag& PlayerFaction,
	float Scale, bool bLabel)
{
	const float HalfW = 18.f * Scale, HalfH = 12.f * Scale;
	const bool bOwn = Symbol.Faction == PlayerFaction;
	const FLinearColor Line = bOwn ? FLinearColor(0.35f, 0.65f, 1.f) : FLinearColor(1.f, 0.3f, 0.25f);
	const FLinearColor Fill = bOwn ? FLinearColor(0.1f, 0.25f, 0.6f, 0.55f) : FLinearColor(0.6f, 0.1f, 0.1f, 0.55f);
	auto L = [&](double X0, double Y0, double X1, double Y1, float T = 1.5f)
	{
		DrawLine(static_cast<float>(P.X + X0), static_cast<float>(P.Y + Y0), static_cast<float>(P.X + X1),
			static_cast<float>(P.Y + Y1), Line, T);
	};
	if (bOwn)
	{
		DrawRect(Fill, P.X - HalfW, P.Y - HalfH, HalfW * 2.f, HalfH * 2.f);
		L(-HalfW, -HalfH, HalfW, -HalfH, 2.f); L(HalfW, -HalfH, HalfW, HalfH, 2.f);
		L(HalfW, HalfH, -HalfW, HalfH, 2.f); L(-HalfW, HalfH, -HalfW, -HalfH, 2.f);
	}
	else
	{
		const float R = HalfW;
		DrawRect(Fill, P.X - R * 0.5f, P.Y - R * 0.5f, R, R);
		L(0, -R, R, 0, 2.f); L(R, 0, 0, R, 2.f); L(0, R, -R, 0, 2.f); L(-R, 0, 0, -R, 2.f);
	}
	// TA-M6: nur entdeckt -> Fragezeichen, ohne Gattung und Groesse; erkannt -> Gattung ohne Groesse
	if (!bOwn && Symbol.KnownLevel <= 0)
	{
		float QW = 0.f, QH = 0.f;
		GetTextSize(TEXT("?"), QW, QH);
		DrawText(TEXT("?"), Line, P.X - QW * 0.5f, P.Y - QH * 0.5f);
		return;
	}
	// Gattung (angelehnt an NATO-Zeichen, Platzhalter): Kreuz Infanterie, Oval Panzer, beides mechanisiert,
	// Punkt Artillerie, E-Balken Pioniere, Querbalken Logistik
	const float W = bOwn ? HalfW : HalfW * 0.5f, H = bOwn ? HalfH : HalfW * 0.5f;
	auto Oval = [&]()
	{
		const int32 N = 12;
		for (int32 k = 0; k < N; ++k)
		{
			const double A0 = 2.0 * PI * k / N, A1 = 2.0 * PI * (k + 1) / N;
			L(FMath::Cos(A0) * W * 0.65, FMath::Sin(A0) * H * 0.45, FMath::Cos(A1) * W * 0.65, FMath::Sin(A1) * H * 0.45);
		}
	};
	switch (Symbol.Branch)
	{
	case EMilBranch::Infantry: L(-W, -H, W, H); L(-W, H, W, -H); break;
	case EMilBranch::Armor: Oval(); break;
	case EMilBranch::Mechanized: L(-W, -H, W, H); L(-W, H, W, -H); Oval(); break;
	case EMilBranch::Artillery: DrawRect(Line, P.X - 3.f * Scale, P.Y - 3.f * Scale, 6.f * Scale, 6.f * Scale); break;
	case EMilBranch::Engineer:
		L(-W * 0.5, -H * 0.4, W * 0.5, -H * 0.4); L(-W * 0.5, -H * 0.4, -W * 0.5, H * 0.3);
		L(0, -H * 0.4, 0, H * 0.3); L(W * 0.5, -H * 0.4, W * 0.5, H * 0.3); break;
	case EMilBranch::Logistics: L(-W, H * 0.5, W, H * 0.5); break;
	case EMilBranch::Recon: L(-W, H, W, -H); break;
	case EMilBranch::AirDefense:
		for (int32 k = 0; k < 8; ++k)
		{
			const double A0 = PI * k / 8, A1 = PI * (k + 1) / 8;
			L(-FMath::Cos(A0) * W * 0.8, H - FMath::Sin(A0) * H * 0.9, -FMath::Cos(A1) * W * 0.8, H - FMath::Sin(A1) * H * 0.9);
		}
		break;
	case EMilBranch::Medical: L(-W * 0.6, 0, W * 0.6, 0, 3.f); L(0, -H * 0.7, 0, H * 0.7, 3.f); break;
	case EMilBranch::Signals: L(-W, -H, 0, H * 0.3); L(0, H * 0.3, 0, -H * 0.3); L(0, -H * 0.3, W, H); break;
	case EMilBranch::Command: L(-W, -H * 0.3, W, -H * 0.3); L(-W, H * 0.3, W, H * 0.3); break;
	}
	if (!bOwn && Symbol.KnownLevel == 1)
	{
		return;	// TA-M6: erkannt - Groesse (Ebene) noch unbekannt
	}
	const FString Mark = UMilReportSubsystem::EchelonMark(Symbol.Echelon);
	float TW = 0.f, TH = 0.f;
	GetTextSize(Mark, TW, TH);
	DrawText(Mark, Line, P.X - TW * 0.5f, P.Y - (bOwn ? HalfH : HalfW) - TH - 1.f);
	if (bLabel && bOwn)
	{
		const FString Label = Symbol.Strength < 0.99f
			? FString::Printf(TEXT("%s %d%%"), *Symbol.Name, FMath::RoundToInt(Symbol.Strength * 100.f))
			: Symbol.Name;
		GetTextSize(Label, TW, TH);
		DrawText(Label, FLinearColor(0.85f, 0.9f, 1.f), P.X - TW * 0.5f, P.Y + HalfH + 2.f);
	}
}

void AMilHUD::DrawSituationMap()
{
	SituationLayout = MilSim::Minimap::FLayout();
	SituationSymbols.Reset();
	if (!bSituationMapOpen || !Canvas)
	{
		return;
	}
	MILSIM_PROFILE_SCOPE(MilSim::Profiling::Get(GetWorld()), Hud);
	UMilMinimapSubsystem* Minimap = GetWorld()->GetSubsystem<UMilMinimapSubsystem>();
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	const UMilSelectionComponent* SelectionComp = PC ? PC->GetSelectionComponent() : nullptr;
	if (!Minimap || !PC || !SelectionComp)
	{
		return;
	}
	const FBox2D World = Minimap->GetWorldBounds();
	SituationView.Clamp(World);
	SituationLayout = MilSim::SituationMap::MakeLayout(World, SituationView,
		FVector2D(Canvas->ClipX, Canvas->ClipY), SituationMapMargin);
	const MilSim::Minimap::FLayout& L = SituationLayout;
	if (!L.IsValid())
	{
		return;
	}
	const FGameplayTag PlayerFaction = SelectionComp->GetPlayerFaction();

	// --- Gelaende ---
	// Alles darunter abdunkeln, damit die Karte lesbar ist (die Welt laeuft dahinter weiter)
	DrawRect(FLinearColor(0.02f, 0.03f, 0.03f, 0.92f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	DrawRect(FLinearColor(0.05f, 0.07f, 0.05f, 1.f), L.Origin.X, L.Origin.Y, L.Size.X, L.Size.Y);
	if (UTexture2D* Surface = Minimap->GetSurfaceTexture())
	{
		// Zoom: nur der sichtbare Ausschnitt der Textur (U nach Welt-Y, V nach Welt-X von oben)
		const FVector2D Full = World.GetSize();
		const FVector2D Min = L.World.Min - World.Min, Max = L.World.Max - World.Min;
		const float U = static_cast<float>(Min.Y / FMath::Max(1.0, Full.Y));
		const float V = static_cast<float>(1.0 - Max.X / FMath::Max(1.0, Full.X));
		const float UL = static_cast<float>((Max.Y - Min.Y) / FMath::Max(1.0, Full.Y));
		const float VL = static_cast<float>((Max.X - Min.X) / FMath::Max(1.0, Full.X));
		DrawTexture(Surface, L.Origin.X, L.Origin.Y, L.Size.X, L.Size.Y, U, V, UL, VL, FLinearColor::White);
	}
	for (const FBox2D& Box : Minimap->GetObstacles())
	{
		const FVector2D A = L.WorldToScreen(FVector(Box.Min, 0.0)), B = L.WorldToScreen(FVector(Box.Max, 0.0));
		const FVector2D Min(FMath::Max(FMath::Min(A.X, B.X), L.Origin.X), FMath::Max(FMath::Min(A.Y, B.Y), L.Origin.Y));
		const FVector2D Max(FMath::Min(FMath::Max(A.X, B.X), L.Origin.X + L.Size.X),
			FMath::Min(FMath::Max(A.Y, B.Y), L.Origin.Y + L.Size.Y));
		if (Max.X > Min.X && Max.Y > Min.Y)
		{
			DrawRect(FLinearColor(0.45f, 0.45f, 0.42f, 0.7f), Min.X, Min.Y,
				FMath::Max(1.0, Max.X - Min.X), FMath::Max(1.0, Max.Y - Min.Y));
		}
	}

	auto Clip = [&L](const FVector2D& P) { return L.Contains(P); };
	auto WorldLine = [&](const FVector2D& A, const FVector2D& B, const FLinearColor& Color, float Thickness)
	{
		const FVector2D P0 = L.WorldToScreen(FVector(A, 0.0)), P1 = L.WorldToScreen(FVector(B, 0.0));
		if (Clip(P0) || Clip(P1))
		{
			DrawLine(static_cast<float>(P0.X), static_cast<float>(P0.Y), static_cast<float>(P1.X),
				static_cast<float>(P1.Y), Color, Thickness);
		}
	};

	// --- Aufstellungsraeume (eigener blau, gegnerischer rot) ---
	if (const UMilScenarioSubsystem* Scenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>())
	{
		for (const FMilDeploymentZone& Zone : Scenario->GetZones())
		{
			const bool bOwn = Scenario->GetSetup().Sides.IsValidIndex(Zone.Side)
				&& Scenario->GetSetup().Sides[Zone.Side].Faction == PlayerFaction;
			const FLinearColor Color = bOwn ? FLinearColor(0.3f, 0.6f, 1.f, 0.5f) : FLinearColor(1.f, 0.35f, 0.3f, 0.5f);
			const FVector2D Min = Zone.Center - Zone.HalfExtent, Max = Zone.Center + Zone.HalfExtent;
			WorldLine(Min, FVector2D(Min.X, Max.Y), Color, 1.5f);
			WorldLine(FVector2D(Min.X, Max.Y), Max, Color, 1.5f);
			WorldLine(Max, FVector2D(Max.X, Min.Y), Color, 1.5f);
			WorldLine(FVector2D(Max.X, Min.Y), Min, Color, 1.5f);
		}
	}

	// --- Fuehrungsmittel der eigenen Seite (D-M1, dazu die Vorschlaege der Strategie ST-M2) ---
	if (const UMilControlMeasureSubsystem* Measures = GetWorld()->GetSubsystem<UMilControlMeasureSubsystem>())
	{
		TArray<FVector2D> Outline;
		for (const FMilControlMeasure& Measure : Measures->GetAll())
		{
			if (Measure.Faction != PlayerFaction)
			{
				continue;	// die Planung des Gegners bleibt verdeckt
			}
			MilSim::ControlMeasures::Outline(Measure, Outline);
			// Planungsgrafik des Spielers (ST-M7) gruen, Fuehrungsmittel der Strategie blass
			const FLinearColor Color = MilSim::ControlMeasures::IsPlanningGraphic(Measure.Type)
				? FLinearColor(0.4f, 1.f, 0.5f, 0.95f)
				: Measure.Type == EMilControlMeasureType::Objective
					? FLinearColor(1.f, 0.85f, 0.25f, 0.9f)
					: Measure.Type == EMilControlMeasureType::PhaseLine
						? FLinearColor(0.5f, 0.9f, 1.f, 0.9f)
						: FLinearColor(0.75f, 0.85f, 0.95f, 0.8f);
			for (int32 k = 0; k + 1 < Outline.Num(); ++k)
			{
				WorldLine(Outline[k], Outline[k + 1], Color, 1.5f);
			}
			const FVector2D P = L.WorldToScreen(FVector(MilSim::ControlMeasures::Center(Measure), 0.0));
			if (Clip(P) && !Measure.Name.IsEmpty())
			{
				float TW = 0.f, TH = 0.f;
				GetTextSize(Measure.Name, TW, TH);
				DrawText(Measure.Name, Color, P.X - TW * 0.5f, P.Y - TH * 0.5f);
			}
		}
	}

	// --- Kontakte, die nicht mehr gesehen werden: blasse Raute mit Alter (Konzept Paragraph 7) ---
	const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	const UMilUnitSubsystem* UnitSys = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (Perception && UnitSys)
	{
		if (const FMilContactList* Contacts = Perception->FindContacts(PlayerFaction))
		{
			TArray<const FMilContact*> Known;
			Contacts->GetSorted(Known);
			const double Now = Perception->GetTime();
			for (const FMilContact* Contact : Known)
			{
				if (Contact->IsSeen(Now, UMilPerceptionSubsystem::SeenMemorySeconds))
				{
					continue;	// gesehene stehen als Zeichen auf der Karte
				}
				const FVector2D P = L.WorldToScreen(Contact->Location);
				if (!Clip(P))
				{
					continue;
				}
				const FLinearColor Color(1.f, 0.6f, 0.3f, 0.55f);
				const float R = 5.f;
				DrawLine(P.X, P.Y - R, P.X + R, P.Y, Color, 1.f);
				DrawLine(P.X + R, P.Y, P.X, P.Y + R, Color, 1.f);
				DrawLine(P.X, P.Y + R, P.X - R, P.Y, Color, 1.f);
				DrawLine(P.X - R, P.Y, P.X, P.Y - R, Color, 1.f);
				const int32 Age = FMath::RoundToInt(Now - Contact->LastUpdateTime);
				if (Age > 0)
				{
					DrawText(FString::Printf(TEXT("%d s"), Age), Color, P.X + R + 2.f, P.Y - 6.f);
				}
			}
		}
	}

	// --- Taktische Zeichen der gewaehlten Ebene (eigene und gesehene Gegner) ---
	if (const UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
	{
		const FGameplayTag Echelon = FGameplayTag::RequestGameplayTag(
			MilSim::SituationMap::EchelonTagName(SituationLevel));
		Reports->CollectSymbols(PlayerFaction, Echelon, SituationSymbols);
	}
	// Auswahl: ein Verband gilt als gewaehlt, sobald eine seiner Einheiten in der Auswahl steht
	TSet<FMilUnitId> Selected(SelectionComp->GetSelection().GetUnits());
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	TArray<FMilUnitId> Members;
	for (const FMilSymbol& Symbol : SituationSymbols)
	{
		const FVector2D P = L.WorldToScreen(Symbol.Location);
		if (!Clip(P))
		{
			continue;
		}
		// Ausgewaehlte Verbaende bekommen einen gruenen Ring
		bool bSelected = false;
		if (Orgs && !Selected.IsEmpty())
		{
			Orgs->GetModel().CollectUnitsRecursive(Symbol.Org, Members);
			bSelected = Members.ContainsByPredicate([&Selected](FMilUnitId U) { return Selected.Contains(U); });
		}
		if (bSelected)
		{
			const float R = 22.f;
			const FLinearColor Ring(0.3f, 1.f, 0.4f, 0.9f);
			DrawLine(P.X - R, P.Y - R * 0.8f, P.X + R, P.Y - R * 0.8f, Ring, 1.5f);
			DrawLine(P.X + R, P.Y - R * 0.8f, P.X + R, P.Y + R * 0.8f, Ring, 1.5f);
			DrawLine(P.X + R, P.Y + R * 0.8f, P.X - R, P.Y + R * 0.8f, Ring, 1.5f);
			DrawLine(P.X - R, P.Y + R * 0.8f, P.X - R, P.Y - R * 0.8f, Ring, 1.5f);
		}
		DrawSymbol(P, Symbol, PlayerFaction, 1.f, true);
	}

	// --- Laufendes Zeichen (ST-M7): gesetzte Punkte und der Zug bis zum Mauszeiger ---
	const TConstArrayView<FVector2D> Draw = PC->GetSituationDrawPoints();
	if (!Draw.IsEmpty())
	{
		const FLinearColor Color(0.4f, 1.f, 0.5f, 0.9f);
		for (int32 k = 0; k < Draw.Num(); ++k)
		{
			const FVector2D P = L.WorldToScreen(FVector(Draw[k], 0.0));
			DrawRect(Color, P.X - 3.f, P.Y - 3.f, 6.f, 6.f);
			if (k + 1 < Draw.Num())
			{
				WorldLine(Draw[k], Draw[k + 1], Color, 2.f);
			}
		}
		float MouseX = 0.f, MouseY = 0.f;
		if (GetOwningPlayerController()->GetMousePosition(MouseX, MouseY))
		{
			WorldLine(Draw.Last(), FVector2D(L.ScreenToWorld(FVector2D(MouseX, MouseY))),
				FLinearColor(0.4f, 1.f, 0.5f, 0.4f), 1.f);
		}
	}

	// --- Kamerarahmen und Rahmen der Karte ---
	DrawCameraFootprint(L);
	const FLinearColor Frame(0.8f, 0.85f, 0.8f, 0.9f);
	const FVector2D C[] = { L.Origin, L.Origin + FVector2D(L.Size.X, 0.0), L.Origin + L.Size,
		L.Origin + FVector2D(0.0, L.Size.Y) };
	for (int32 k = 0; k < 4; ++k)
	{
		DrawLine(static_cast<float>(C[k].X), static_cast<float>(C[k].Y), static_cast<float>(C[(k + 1) % 4].X),
			static_cast<float>(C[(k + 1) % 4].Y), Frame, 1.5f);
	}

	// --- Kopf- und Fusszeile ---
	const TCHAR* ToolName = TEXT("Auswahl");
	switch (PC->GetSituationTool())
	{
	case AMilPlayerController::ESituationTool::Arrow:		ToolName = TEXT("Angriffspfeil (1)"); break;
	case AMilPlayerController::ESituationTool::MainAttack:	ToolName = TEXT("Hauptstoss (2)"); break;
	case AMilPlayerController::ESituationTool::Defence:		ToolName = TEXT("Stellung (3)"); break;
	case AMilPlayerController::ESituationTool::Assembly:	ToolName = TEXT("Verfuegungsraum (4)"); break;
	case AMilPlayerController::ESituationTool::PhaseLine:	ToolName = TEXT("Phasenlinie (5)"); break;
	case AMilPlayerController::ESituationTool::Delete:		ToolName = TEXT("Loeschen (9)"); break;
	default: break;
	}
	const FString Head = FString::Printf(TEXT("Lagekarte  -  Ebene: %s  -  Zoom %.1fx  -  Werkzeug: %s"),
		MilSim::SituationMap::LevelName(SituationLevel), SituationView.Zoom, ToolName);
	DrawText(Head, FLinearColor(0.9f, 0.95f, 1.f), L.Origin.X, FMath::Max(4.f, static_cast<float>(L.Origin.Y) - 22.f));
	const float FootY = FMath::Min(Canvas->ClipY - 30.f, static_cast<float>(L.Origin.Y + L.Size.Y) + 6.f);
	const FLinearColor FootColor(0.7f, 0.75f, 0.8f);
	DrawText(TEXT("M / Esc schliesst  -  Mausrad Zoom  -  WASD verschieben  -  Klick waehlt  -  ")
		TEXT("Doppelklick springt  -  Bild auf/ab wechselt die Ebene  -  P haelt das Spiel an"),
		FootColor, L.Origin.X, FootY);
	// Zeichnen und Ausfuehren (ST-M7/ST-M8)
	DrawText(TEXT("Zeichnen: 1 Pfeil, 2 Hauptstoss, 3 Stellung, 4 Raum, 5 Phasenlinie, 9 loeschen, 0 Auswahl  -  ")
		TEXT("Shift-Klick setzt Zwischenpunkte  -  Eingabetaste schliesst ab bzw. fuehrt die Grafik aus"),
		FootColor, L.Origin.X, FootY + 14.f);
}
