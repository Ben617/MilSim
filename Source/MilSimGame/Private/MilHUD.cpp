#include "MilHUD.h"
#include "MilVehicleSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilOrganizationSubsystem.h"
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
#include "MilCombatSubsystem.h"
#include "MilMinimapSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilReportSubsystem.h"
#include "MilRtsCameraPawn.h"
#include "Camera/PlayerCameraManager.h"

void AMilHUD::DrawHUD()
{
	MILSIM_PROFILE_SCOPE(MilSim::Profiling::Get(GetWorld()), Hud);
	Super::DrawHUD();
	DrawUnitBars();
	DrawBuildProgress();
	DrawFormationPreview();
	DrawLinePreview();
	DrawSelectionMarkers();
	DrawSelectionBox();
	DrawTacticalSymbols();
	DrawReports();
	DrawMinimap();
	DrawSituationMap();
}

void AMilHUD::DrawReports()
{
	const UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>();
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	const UMilSelectionComponent* SelectionComp = PC ? PC->GetSelectionComponent() : nullptr;
	if (!Canvas || !Reports || !SelectionComp || MaxReportLines <= 0)
	{
		return;
	}
	TArray<FMilReport> Recent;
	Reports->GetRecent(SelectionComp->GetPlayerFaction(), ReportDisplaySeconds, Recent);
	float Y = 60.f;
	for (int32 k = 0; k < FMath::Min(Recent.Num(), MaxReportLines); ++k)
	{
		float W = 0.f, H = 0.f;
		GetTextSize(Recent[k].Text, W, H);
		// Farbe nach Dringlichkeit (UT-M12): Was der Spieler tun muss, soll er nicht erst lesen muessen.
		// Die Reihenfolge kommt aus GetRecent - dringendste zuerst.
		const FLinearColor Colour = Recent[k].Urgency == EMilReportUrgency::Urgent ? FLinearColor(1.f, 0.45f, 0.35f)
			: Recent[k].Urgency == EMilReportUrgency::Important ? FLinearColor(1.f, 0.9f, 0.5f)
			: FLinearColor(0.85f, 0.85f, 0.85f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), Canvas->ClipX - W - 24.f, Y - 2.f, W + 12.f, H + 4.f);
		DrawText(Recent[k].Text, Colour, Canvas->ClipX - W - 18.f, Y);
		Y += H + 6.f;
	}
}

void AMilHUD::DrawTacticalSymbols()
{
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	const AMilRtsCameraPawn* Camera = PC ? Cast<AMilRtsCameraPawn>(PC->GetPawn()) : nullptr;
	const UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>();
	const UMilSelectionComponent* SelectionComp = PC ? PC->GetSelectionComponent() : nullptr;
	if (!Canvas || !Camera || !Reports || !SelectionComp || TacticalSymbolArmLength <= 0.f)
	{
		return;
	}
	const float Arm = Camera->GetCurrentArmLength();
	if (Arm < TacticalSymbolArmLength)
	{
		return;
	}
	const TCHAR* EchelonName = Arm >= TacticalSymbolArmLength * 5.f ? TEXT("MilSim.Echelon.Battalion")
		: Arm >= TacticalSymbolArmLength * 2.5f ? TEXT("MilSim.Echelon.Company") : TEXT("MilSim.Echelon.Platoon");
	const FGameplayTag PlayerFaction = SelectionComp->GetPlayerFaction();
	TArray<FMilSymbol> Symbols;
	Reports->CollectSymbols(PlayerFaction, FGameplayTag::RequestGameplayTag(EchelonName), Symbols);
	for (const FMilSymbol& Symbol : Symbols)
	{
		FVector2D P;
		if (PC->ProjectWorldLocationToScreen(Symbol.Location, P, true))
		{
			DrawSymbol(P, Symbol, PlayerFaction, 1.f, true);
		}
	}
}

void AMilHUD::DrawMinimap()
{
	MinimapLayout = MilSim::Minimap::FLayout();
	UMilMinimapSubsystem* Minimap = GetWorld()->GetSubsystem<UMilMinimapSubsystem>();
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	const UMilUnitSubsystem* UnitSys = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!Canvas || !Minimap || !PC || !UnitSys || MinimapSize <= 0.f)
	{
		return;
	}
	MinimapLayout = MilSim::Minimap::MakeLayout(Minimap->GetWorldBounds(), FVector2D(Canvas->ClipX, Canvas->ClipY), MinimapSize, 16.f);
	const MilSim::Minimap::FLayout& L = MinimapLayout;
	if (!L.IsValid())
	{
		return;
	}
	// Hintergrund und Hindernisse
	DrawRect(FLinearColor(0.04f, 0.06f, 0.04f, 0.78f), L.Origin.X, L.Origin.Y, L.Size.X, L.Size.Y);
	// Untergrundbild (Wunsch aus dem Spieltest): ein Abbild der Flaechenkarte statt grober Rechtecke
	if (UTexture2D* Surface = Minimap->GetSurfaceTexture())
	{
		DrawTexture(Surface, L.Origin.X, L.Origin.Y, L.Size.X, L.Size.Y, 0.f, 0.f, 1.f, 1.f,
			FLinearColor(1.f, 1.f, 1.f, 0.55f));
	}
	for (const FBox2D& Box : Minimap->GetObstacles())
	{
		const FVector2D A = L.WorldToScreen(FVector(Box.Min, 0.0)), B = L.WorldToScreen(FVector(Box.Max, 0.0));
		const FVector2D Min(FMath::Max(FMath::Min(A.X, B.X), L.Origin.X), FMath::Max(FMath::Min(A.Y, B.Y), L.Origin.Y));
		const FVector2D Max(FMath::Min(FMath::Max(A.X, B.X), L.Origin.X + L.Size.X), FMath::Min(FMath::Max(A.Y, B.Y), L.Origin.Y + L.Size.Y));
		if (Max.X > Min.X && Max.Y > Min.Y)
		{
			DrawRect(FLinearColor(0.45f, 0.45f, 0.42f, 0.9f), Min.X, Min.Y, FMath::Max(1.0, Max.X - Min.X), FMath::Max(1.0, Max.Y - Min.Y));
		}
	}

	// Punkte: je Bildpunkt hoechstens einer je Durchgang (viele Soldaten liegen auf demselben Pixel)
	const int32 Width = FMath::CeilToInt(L.Size.X) + 1, Height = FMath::CeilToInt(L.Size.Y) + 1;
	auto Dot = [&](const FVector& World, const FLinearColor& Color, float Half)
	{
		const FVector2D P = L.WorldToScreen(World);
		if (!L.Contains(P))
		{
			return;
		}
		const int32 Cell = FMath::Clamp(FMath::FloorToInt(P.Y - L.Origin.Y), 0, Height - 1) * Width + FMath::Clamp(FMath::FloorToInt(P.X - L.Origin.X), 0, Width - 1);
		if (MinimapPixels[Cell])
		{
			return;
		}
		MinimapPixels[Cell] = true;
		DrawRect(Color, P.X - Half, P.Y - Half, Half * 2.f, Half * 2.f);
	};
	auto ResetPixels = [&]() { MinimapPixels.Init(false, Width * Height); };

	const FMilUnitStore& Store = UnitSys->GetStore();
	const UMilSelectionComponent* SelectionComp = PC->GetSelectionComponent();
	const FGameplayTag PlayerFaction = SelectionComp ? SelectionComp->GetPlayerFaction() : FGameplayTag();
	TSet<FMilUnitId> Selected;
	if (SelectionComp)
	{
		Selected.Append(SelectionComp->GetSelection().GetUnits());
	}
	// Bekannte Gegner: gehoert (blass, Unschaerfe) und gesehen (rot, aktueller Ort)
	const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	const FMilContactList* Contacts = Perception ? Perception->FindContacts(PlayerFaction) : nullptr;
	ResetPixels();
	if (Contacts)
	{
		TArray<const FMilContact*> Known;
		Contacts->GetSorted(Known);
		for (const FMilContact* Contact : Known)
		{
			const FMilUnitTransform* T = Store.FindTransform(Contact->Unit);
			if (!T || !Store.CanAct(Contact->Unit))
			{
				continue;
			}
			if (Contact->IsSeen(Perception->GetTime(), UMilPerceptionSubsystem::SeenMemorySeconds))
			{
				Dot(T->Location, FLinearColor(1.f, 0.2f, 0.15f), 1.5f);
			}
			else
			{
				Dot(Contact->Location, FLinearColor(1.f, 0.6f, 0.3f, 0.45f), 2.5f);
			}
		}
	}
	// Eigene Soldaten (Auswahl hervorgehoben, Ausgefallene dunkel)
	ResetPixels();
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const FMilUnitIdentity& Identity = Store.GetIdentities()[i];
		if (Identity.Faction != PlayerFaction)
		{
			continue;
		}
		const bool bAble = MilSim::Health::CanAct(Store.GetHealth()[i]);
		const FLinearColor Color = !bAble ? FLinearColor(0.25f, 0.25f, 0.3f) : Selected.Contains(Identity.Id) ? FLinearColor(0.3f, 1.f, 0.4f) : FLinearColor(0.35f, 0.6f, 1.f);
		Dot(Store.GetTransforms()[i].Location, Color, 1.5f);
	}
	// Fahrzeuge: eigene, bekannte gegnerische
	if (const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>())
	{
		ResetPixels();
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			const bool bOwn = VStore.GetIdentities()[v].Faction == PlayerFaction;
			const FMilContact* Contact = !bOwn && Contacts ? Contacts->FindVehicle(VStore.GetIdentities()[v].Id) : nullptr;
			if (!bOwn && !Contact)
			{
				continue;
			}
			const FLinearColor Color = VStore.GetStates()[v].bDestroyed ? FLinearColor(0.2f, 0.2f, 0.2f) : bOwn ? FLinearColor(0.5f, 0.75f, 1.f) : FLinearColor(1.f, 0.35f, 0.2f);
			Dot(VStore.GetTransforms()[v].Location, Color, 3.f);
		}
	}
	// Laufende Versorgungsauftraege der eigenen Seite (P6-M6): Linie Versorger -> Verband
	if (const UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>())
	{
		const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const FMilOrganizationModel& Model = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		for (const FResupplyTask& Task : Logistics->GetResupplyTasks())
		{
			TArray<FMilUnitId> Members;
			Model.CollectUnitsRecursive(Task.Target, Members);
			FVector Center;
			const FMilVehicleTransform* From = Task.Faction == PlayerFaction && !Task.SupplyVehicles.IsEmpty() ? VStore.FindTransform(Task.SupplyVehicles[0]) : nullptr;
			if (From && UnitSys->GetStore().ComputeCentroid(Members, Center))
			{
				const FVector2D A = L.WorldToScreen(From->Location), B = L.WorldToScreen(Center);
				DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(0.9f, 0.8f, 0.2f), 1.5f);
			}
		}
	}
	// Bekannte Minenfelder der Spielerseite (ENG-M5): Flaeche rot, Gassen gruen
	if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
	{
		for (int32 f = 0; f < Engineering->GetMinefields().Num(); ++f)
		{
			const FMilMinefieldState& Field = Engineering->GetMinefields()[f];
			if (!Engineering->IsMinefieldKnownBy(f, PlayerFaction))
			{
				continue;
			}
			const FVector2D P = L.WorldToScreen(Field.Location);
			const float W = FMath::Max(3.f, L.WorldToPixels(static_cast<float>(Field.HalfExtent.Size())));
			if (L.Contains(P))
			{
				DrawRect(FLinearColor(1.f, 0.1f, 0.1f, 0.35f), P.X - W, P.Y - W, W * 2.f, W * 2.f);
			}
			for (const FMilMinefieldState::FLane& Lane : Field.Lanes)
			{
				const FVector2D A = L.WorldToScreen(Lane.Start), B = L.WorldToScreen(FMath::Lerp(Lane.Start, Lane.End, Lane.Progress));
				DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(0.2f, 1.f, 0.3f), 2.f);
			}
		}
	}
	// Bekannte Sprengfallen der Gegenseite (ENG-M6): orange Raute
	if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
	{
		for (int32 k = 0; k < Engineering->GetIEDs().Num(); ++k)
		{
			const FMilIEDState& Device = Engineering->GetIEDs()[k];
			if (Device.bActive && Device.Faction != PlayerFaction && Engineering->IsIEDKnownBy(k, PlayerFaction))
			{
				const FVector2D P = L.WorldToScreen(Device.Location);
				if (L.Contains(P))
				{
					DrawRect(FLinearColor(1.f, 0.5f, 0.f), P.X - 3.f, P.Y - 3.f, 6.f, 6.f);
				}
			}
		}
	}
	// Depots (P6-M2): Ladebereich als Rahmen, Kern in Fraktionsfarbe
	if (const UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>())
	{
		for (const FMilDepotState& Depot : Logistics->GetDepots())
		{
			const FVector2D P = L.WorldToScreen(Depot.Location);
			if (!L.Contains(P))
			{
				continue;
			}
			const FLinearColor Color = Depot.Faction == PlayerFaction ? FLinearColor(0.3f, 0.6f, 1.f) : FLinearColor(1.f, 0.35f, 0.3f);
			const float R = FMath::Max(4.f, L.WorldToPixels(Depot.Radius));
			DrawRect(FLinearColor(Color.R, Color.G, Color.B, 0.15f), P.X - R, P.Y - R, R * 2.f, R * 2.f);
			DrawRect(Color, P.X - 4.f, P.Y - 4.f, 8.f, 8.f);
		}
	}
	// Leuchtkugeln und Signalmarken der eigenen Seite
	if (const UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>())
	{
		ResetPixels();
		for (const UMilCombatSubsystem::FMilMarker& Flare : Combat->GetFlares())
		{
			const FVector2D P = L.WorldToScreen(Flare.Location);
			const float R = FMath::Max(3.f, L.WorldToPixels(Flare.Radius));
			if (L.Contains(P))
			{
				DrawRect(FLinearColor(1.f, 1.f, 0.6f, 0.18f), P.X - R, P.Y - R, R * 2.f, R * 2.f);
			}
		}
		for (const UMilCombatSubsystem::FMilMarker& Marker : Combat->GetSignalMarkers())
		{
			if (Marker.Faction == PlayerFaction)
			{
				Dot(Marker.Location, FLinearColor(0.2f, 1.f, 0.3f), 3.f);
			}
		}
	}
	DrawCameraFootprint(MinimapLayout);
	// Rahmen
	const FLinearColor Frame(0.8f, 0.85f, 0.8f, 0.9f);
	const FVector2D C[] = { L.Origin, L.Origin + FVector2D(L.Size.X, 0.0), L.Origin + L.Size, L.Origin + FVector2D(0.0, L.Size.Y) };
	for (int32 k = 0; k < 4; ++k)
	{
		DrawLine(static_cast<float>(C[k].X), static_cast<float>(C[k].Y), static_cast<float>(C[(k + 1) % 4].X), static_cast<float>(C[(k + 1) % 4].Y), Frame, 1.5f);
	}
}

void AMilHUD::DrawCameraFootprint(const MilSim::Minimap::FLayout& Layout)
{
	// Bildschirmecken auf den Boden (Hoehe des Kamerazentrums) projizieren; Strahlen ueber den Horizont: 1 km voraus
	const MilSim::Minimap::FLayout& L = Layout;
	if (!L.IsValid())
	{
		return;
	}
	APlayerController* PC = GetOwningPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!PC || !Pawn)
	{
		return;
	}
	const double GroundZ = Pawn->GetActorLocation().Z;
	const FVector2D Corners[] = { FVector2D(0.0, 0.0), FVector2D(Canvas->ClipX, 0.0), FVector2D(Canvas->ClipX, Canvas->ClipY), FVector2D(0.0, Canvas->ClipY) };
	FVector2D Points[4];
	for (int32 k = 0; k < 4; ++k)
	{
		FVector Origin, Direction;
		if (!PC->DeprojectScreenPositionToWorld(Corners[k].X, Corners[k].Y, Origin, Direction))
		{
			return;
		}
		FVector Ground;
		if (Direction.Z < -0.05)
		{
			const double T = (GroundZ - Origin.Z) / Direction.Z;
			Ground = Origin + Direction * FMath::Min(T, 100000.0);
		}
		else
		{
			Ground = Origin + Direction.GetSafeNormal2D() * 100000.0;
		}
		const FVector2D P = L.WorldToScreen(Ground);
		Points[k] = FVector2D(FMath::Clamp(P.X, L.Origin.X, L.Origin.X + L.Size.X), FMath::Clamp(P.Y, L.Origin.Y, L.Origin.Y + L.Size.Y));
	}
	const FLinearColor Color(1.f, 1.f, 1.f, 0.8f);
	for (int32 k = 0; k < 4; ++k)
	{
		DrawLine(static_cast<float>(Points[k].X), static_cast<float>(Points[k].Y), static_cast<float>(Points[(k + 1) % 4].X),
			static_cast<float>(Points[(k + 1) % 4].Y), Color, 1.f);
	}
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

void AMilHUD::DrawLinePreview()
{
	// Bauen nach Zeichnung (Korrektur 2026-11-13): gezogene Linie und die Abschnitte entlang der Linie als Umriss -
	// gruen gueltig, rot ungueltig (wird ausgelassen); ein kurzer Strich zeigt die Front (Erdwall)
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	TArray<FMilLineSegment> Segments;
	TArray<FVector> Points;
	FVector2D Half;
	if (!PC || !PC->GetLinePreview(Segments, Points, Half))
	{
		return;
	}
	auto Line = [this, PC](const FVector& A, const FVector& B, const FLinearColor& Color, float Thickness)
	{
		FVector2D PA, PB;
		if (PC->ProjectWorldLocationToScreen(A, PA, true) && PC->ProjectWorldLocationToScreen(B, PB, true))
		{
			DrawLine(static_cast<float>(PA.X), static_cast<float>(PA.Y), static_cast<float>(PB.X), static_cast<float>(PB.Y), Color, Thickness);
		}
	};
	const FVector Lift(0.f, 0.f, 30.f);
	for (int32 i = 1; i < Points.Num(); ++i)
	{
		Line(Points[i - 1] + Lift, Points[i] + Lift, FLinearColor(1.f, 1.f, 1.f, 0.5f), 1.f);
	}
	int32 Valid = 0;
	for (const FMilLineSegment& Segment : Segments)
	{
		const FLinearColor Color = Segment.bValid ? FLinearColor(0.3f, 1.f, 0.4f, 0.9f) : FLinearColor(1.f, 0.3f, 0.25f, 0.9f);
		Valid += Segment.bValid ? 1 : 0;
		const FRotator Rotation(0.f, Segment.Yaw, 0.f);
		const FVector C = Segment.Location + Lift;
		const FVector2D H = Segment.HalfExtent.IsZero() ? Half : Segment.HalfExtent;	// FW-M1: Eckstuecke haben eigenen Grundriss
		const FVector X = Rotation.RotateVector(FVector(H.X, 0.f, 0.f));
		const FVector Y = Rotation.RotateVector(FVector(0.f, H.Y, 0.f));
		Line(C + X + Y, C + X - Y, Color, 2.f);
		Line(C + X - Y, C - X - Y, Color, 1.5f);
		Line(C - X - Y, C - X + Y, Color, 1.5f);
		Line(C - X + Y, C + X + Y, Color, 1.5f);
		Line(C + X, C + X * 2.2f, Color, 2.f);	// Front
	}
	FVector2D P;
	if (PC->ProjectWorldLocationToScreen(Points.Last() + Lift, P, true))
	{
		DrawText(FString::Printf(TEXT("%d Abschnitte%s"), Valid, Valid < Segments.Num() ? *FString::Printf(TEXT(", %d ungueltig"), Segments.Num() - Valid) : TEXT("")),
			FLinearColor::White, static_cast<float>(P.X) + 12.f, static_cast<float>(P.Y) - 8.f);
	}
}

void AMilHUD::DrawFormationPreview()
{
	// Vorschau der Plaetze am Ziel (UT-M7, Korrektur 2026-11-13): Sie zeigt vor dem Loslassen der rechten Maustaste,
	// wie der Verband am Ziel stehen wird - und wohin seine Front zeigt. Abgesessene Soldaten erscheinen als kleine
	// Pfeilspitzen in Blickrichtung, Fahrzeuge als Umriss in ihrer Groesse mit Bugkeil; am Ziel ein Pfeil fuer die
	// Front. Waehrend die rechte Maustaste gezogen wird, steht das Ziel fest und der Pfeil folgt dem Mauszeiger.
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	if (!PC || PC->IsPauseMenuOpen())
	{
		return;
	}
	TArray<FVector> Positions;
	FVector Target;
	float Yaw = 0.f;
	TArray<FVector> Vehicles;
	TArray<FVector2D> Sizes;
	if (!PC->GetFormationPreview(Positions, Target, Yaw, Vehicles, Sizes))
	{
		return;
	}
	const FVector Forward = FRotator(0.f, Yaw, 0.f).Vector();
	const FVector Right(-Forward.Y, Forward.X, 0.f);
	const FVector Lift(0.f, 0.f, 20.f);
	auto Line = [this, PC](const FVector& A, const FVector& B, const FLinearColor& Color, float Thickness)
	{
		FVector2D PA, PB;
		if (PC->ProjectWorldLocationToScreen(A, PA, true) && PC->ProjectWorldLocationToScreen(B, PB, true))
		{
			DrawLine(static_cast<float>(PA.X), static_cast<float>(PA.Y), static_cast<float>(PB.X), static_cast<float>(PB.Y), Color, Thickness);
		}
	};
	// Soldaten: Pfeilspitze (Winkel) in Blickrichtung, 1,2 m gross
	const FLinearColor Soldier(0.45f, 0.8f, 1.f, 0.8f);
	for (const FVector& Position : Positions)
	{
		const FVector Tip = Position + Lift + Forward * 80.f;
		Line(Position + Lift - Forward * 40.f + Right * 55.f, Tip, Soldier, 1.5f);
		Line(Position + Lift - Forward * 40.f - Right * 55.f, Tip, Soldier, 1.5f);
	}
	// Fahrzeuge: Umriss (Laenge x Breite) mit Bugkeil, in Gelb
	const FLinearColor Vehicle(1.f, 0.82f, 0.3f, 0.85f);
	for (int32 k = 0; k < Vehicles.Num(); ++k)
	{
		const FVector C = Vehicles[k] + Lift;
		const FVector F = Forward * (Sizes[k].X * 0.5f);
		const FVector R = Right * (Sizes[k].Y * 0.5f);
		Line(C + F + R, C - F + R, Vehicle, 2.f);
		Line(C - F + R, C - F - R, Vehicle, 2.f);
		Line(C - F - R, C + F - R, Vehicle, 2.f);
		// Bug als Keil: Front zeigt in Fahrtrichtung
		const FVector Nose = C + F + Forward * (Sizes[k].Y * 0.35f);
		Line(C + F + R, Nose, Vehicle, 2.f);
		Line(C + F - R, Nose, Vehicle, 2.f);
	}
	// Frontpfeil am Ziel (beim Ziehen hervorgehoben)
	const bool bDrag = PC->IsDraggingFacing();
	const FLinearColor Arrow = bDrag ? FLinearColor(1.f, 1.f, 1.f, 0.95f) : FLinearColor(0.45f, 0.8f, 1.f, 0.75f);
	const float Length = 800.f;
	const FVector Base = Target + Lift;
	const FVector Head = Base + Forward * Length;
	Line(Base, Head, Arrow, bDrag ? 3.f : 2.f);
	Line(Head, Head - Forward * 220.f + Right * 160.f, Arrow, bDrag ? 3.f : 2.f);
	Line(Head, Head - Forward * 220.f - Right * 160.f, Arrow, bDrag ? 3.f : 2.f);
	Line(Base - Right * 300.f, Base + Right * 300.f, Arrow, bDrag ? 3.f : 2.f);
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
			// Spieltest 2026-11-20: Der Rumpfbalken war gruen, obwohl Laufwerk und Waffen zerstoert waren - Ausfall
			// der Bereiche Antrieb und Waffen ausdruecklich anzeigen
			if (!VStore.GetStates()[Index].bDestroyed)
			{
				auto ZoneDown = [&](const FGameplayTag& Zone)
				{
					const int32 Z = Def->FindZone(Zone);
					return Z != INDEX_NONE && VStore.GetRuntimes()[Index].ZoneHealth.IsValidIndex(Z) && VStore.GetRuntimes()[Index].ZoneHealth[Z] <= 0.f;
				};
				FString Down;
				if (ZoneDown(MilSimTags::VehicleZone_Mobility)) { Down = TEXT("bewegungsunfaehig"); }
				if (ZoneDown(MilSimTags::VehicleZone_Weapons)) { Down += Down.IsEmpty() ? TEXT("Waffen ausgefallen") : TEXT(", Waffen ausgefallen"); }
				if (!Down.IsEmpty())
				{
					float TW = 0.f, TH = 0.f;
					GetTextSize(Down, TW, TH);
					DrawText(Down, FLinearColor(1.f, 0.4f, 0.35f), (Min.X + Max.X) * 0.5f - TW * 0.5f, TopLeft.Y - TH - 2.f);
				}
			}
		}
	}

	const int32 NumVehicles = SelectionComp->GetSelectedVehicles().Num();
	DrawText(NumVehicles > 0 ? FString::Printf(TEXT("Ausgewaehlt: %d Soldaten, %d Fahrzeuge"), SelectionComp->GetSelection().Num(), NumVehicles)
		: FString::Printf(TEXT("Ausgewaehlt: %d"), SelectionComp->GetSelection().Num()), FLinearColor::White, 16.f, 40.f);

	// Formation der Auswahl (F-M5)
	AMilPlayerController::FFormationChoices FormationChoices;
	if (PC->GetFormationChoices(FormationChoices))
	{
		DrawText(TEXT("Formation: ") + FormationChoices.Header, FLinearColor(0.7f, 0.9f, 1.f), 16.f, 94.f);
	}
	// Laufende Taktik der Auswahl (T-M2)
	TArray<TPair<FGameplayTag, FString>> Tactics;
	FString Running;
	if (PC->GetTacticChoices(Tactics, Running) && !Running.IsEmpty())
	{
		DrawText(TEXT("Taktik: ") + Running, FLinearColor(1.f, 0.75f, 0.5f), 16.f, 112.f);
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
		DrawText(TEXT("Gruppen: ") + Groups, FLinearColor::White, 16.f, 58.f);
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
		DrawText(Feedback, FLinearColor::Yellow, 16.f, 76.f);
	}

	// Rueckmeldung der letzten eigenen Feueranforderung (E-M8), 8 s sichtbar
	if (const UMilCombatSubsystem* CombatSys = GetWorld()->GetSubsystem<UMilCombatSubsystem>())
	{
		const UMilCombatSubsystem::FFireMissionReport& Report = CombatSys->GetLastFireMissionReport();
		if (Report.Time >= 0.0 && GetWorld()->GetTimeSeconds() - Report.Time < 8.0 && SelectionComp && Report.Faction == SelectionComp->GetPlayerFaction())
		{
			DrawText(Report.Text, Report.Text.Contains(TEXT("keine")) ? FLinearColor(1.f, 0.45f, 0.3f) : FLinearColor(0.4f, 1.f, 0.5f), 16.f, 130.f);
		}
	}

	// Versorgungswarnung (P6-M6): eigene oberste Verbaende unter der Bedarfsschwelle (gedrosselt, 1 Hz)
	if (const UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>(); Logistics && SelectionComp)
	{
		const double Now = GetWorld()->GetRealTimeSeconds();
		if (Now - SupplyWarningTime > 1.0)
		{
			SupplyWarningTime = Now;
			SupplyWarning.Reset();
			const FMilOrganizationModel& Model = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
			for (const FMilOrgId Root : Model.GetRootOrgs())
			{
				const FMilOrgNode* Node = Model.FindOrg(Root);
				if (!Node || Node->Faction != SelectionComp->GetPlayerFaction())
				{
					continue;
				}
				const FMilOrgSupplyStatus Status = Logistics->GetOrgSupplyStatus(Root);
				if (Status.bNeedsAmmo || Status.bNeedsFuel)
				{
					SupplyWarning += FString::Printf(TEXT("%s%s: %s%s%s"), SupplyWarning.IsEmpty() ? TEXT("Versorgung knapp - ") : TEXT(", "), *Node->Name,
						Status.bNeedsAmmo ? *FString::Printf(TEXT("Munition %.0f %%"), Status.AmmoFraction * 100.f) : TEXT(""),
						Status.bNeedsAmmo && Status.bNeedsFuel ? TEXT(" / ") : TEXT(""),
						Status.bNeedsFuel ? *FString::Printf(TEXT("Kraftstoff %.0f %%"), Status.FuelFraction * 100.f) : TEXT(""));
				}
			}
		}
		if (!SupplyWarning.IsEmpty())
		{
			DrawText(SupplyWarning, FLinearColor(1.f, 0.6f, 0.2f), 16.f, 148.f);
		}
	}

	// Staerke je Seite oben links (E-M1; Spieltest 2026-11-20: von oben Mitte nach oben links): handlungsfaehig / Soll.
	// Die Zeilen darunter (Auswahl, Gruppen, Rueckmeldung ...) beginnen deshalb eine Zeile tiefer.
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
				DrawText(StrengthText, FLinearColor::White, 16.f, 10.f, nullptr, 1.3f);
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

// Baufortschritt der Pionierbauwerke (Anzeige 2026-11-05).
//
// Warum im HUD und nicht als Schild in der Welt: eine Leiste soll lesbar bleiben, egal wie schraeg die
// Kamera steht und wie weit sie weg ist. Ein Weltobjekt muesste dafuer gedreht und skaliert werden und
// waere zudem ein Zeichenaufruf je Baustelle.
//
// Angezeigt werden nur eigene Baustellen. Der Fortschritt einer fremden ist eine Aufklaerungsfrage
// (wer beobachtet dort?) und keine Sache der Oberflaeche - solange es dafuer keine Regel gibt, zeigt
// die Leiste nichts, was der Spieler nicht wissen darf.
void AMilHUD::DrawBuildProgress()
{
	const AMilPlayerController* PC = Cast<AMilPlayerController>(GetOwningPlayerController());
	const UMilSelectionComponent* SelectionComp = PC ? PC->GetSelectionComponent() : nullptr;
	const UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	if (!Canvas || !PC || !SelectionComp || !Engineering || BuildBarRange <= 0.f || MaxBuildBars <= 0)
	{
		return;
	}

	TArray<FMilBuildSite> Sites;
	Engineering->GetBuildSites(Sites, SelectionComp->GetPlayerFaction());
	if (Sites.IsEmpty())
	{
		return;
	}

	const FVector Camera = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	// Naechste zuerst: wird die Obergrenze erreicht, fallen die weitesten weg, nicht die wichtigsten.
	Sites.Sort([&Camera](const FMilBuildSite& A, const FMilBuildSite& B)
	{
		return FVector::DistSquared(A.Location, Camera) < FVector::DistSquared(B.Location, Camera);
	});

	const float RangeSq = BuildBarRange * BuildBarRange;
	int32 Drawn = 0;
	for (const FMilBuildSite& Site : Sites)
	{
		if (Drawn >= MaxBuildBars)
		{
			break;
		}
		const float DistSq = FVector::DistSquared(Site.Location, Camera);
		if (DistSq > RangeSq)
		{
			break;	// sortiert: alles Weitere liegt noch weiter weg
		}

		// Leiste ueber den Bauwerkskopf, nicht in ihn hinein
		const FVector Above = Site.Location + FVector(0.f, 0.f, FMath::Max(Site.Height, 50.f) + 60.f);
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(Above, Screen, true))
		{
			continue;
		}

		// Farbe sagt, woran es liegt: gruen es laeuft, orange das Material fehlt, grau keiner arbeitet.
		// Die Reihenfolge ist wichtig - ohne Arbeiter ist der Materialstand belanglos.
		FLinearColor Color(0.35f, 0.85f, 0.35f);
		if (Site.WorkersOnSite <= 0)
		{
			Color = FLinearColor(0.55f, 0.55f, 0.55f);
		}
		else if (Site.bMaterialShort)
		{
			Color = FLinearColor(0.95f, 0.6f, 0.1f);
		}

		const FVector2D TopLeft(Screen.X - BarWidth * 0.5f, Screen.Y);
		DrawBar(TopLeft, Site.Progress, Color);
		++Drawn;

		if (DistSq > BuildBarTextRange * BuildBarTextRange)
		{
			continue;
		}

		// Nah: Name, Prozent und warum es steht. Die Zahl der Arbeiter steht dabei, weil sie die
		// einzige Angabe ist, auf die der Spieler unmittelbar reagieren kann.
		FString Text = FString::Printf(TEXT("%s %d%%"), *Site.DisplayName.ToString(),
			FMath::FloorToInt(Site.Progress * 100.f));
		if (Site.WorkersOnSite <= 0)
		{
			Text += Site.Workers > 0
				? FString::Printf(TEXT(" - keiner am Bau (%d zugeteilt)"), Site.Workers)
				: FString(TEXT(" - keine Arbeiter"));
			if (Site.IdleSeconds > 0.f)
			{
				// Die Baustelle wird nach AbandonSeconds aufgegeben; die Restzeit ist das Einzige,
				// was aus der Wartezeit fuer den Spieler folgt.
				const int32 Left = FMath::Max(0, FMath::CeilToInt(UMilEngineeringSubsystem::AbandonSeconds - Site.IdleSeconds));
				Text += FString::Printf(TEXT(", aufgegeben in %d s"), Left);
			}
		}
		else if (Site.bMaterialShort)
		{
			static const FGameplayTag Concrete = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Concrete"), false);
			Text += FString::Printf(TEXT(" - %s fehlt (%d Arbeiter)"), Concrete.IsValid() && Site.MaterialSupply == Concrete ? TEXT("Beton") : TEXT("Baumaterial"),
				Site.WorkersOnSite);
		}
		else
		{
			Text += FString::Printf(TEXT(" - %d Arbeiter"), Site.WorkersOnSite);
		}
		DrawText(Text, Color, TopLeft.X - 10.f, TopLeft.Y - 16.f, nullptr, 1.f);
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
