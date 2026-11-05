#include "MilStrategySubsystem.h"
#include "MilControlMeasureSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilOrgAISubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilReportSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilTacticalProfile.h"
#include "MilUnitSubsystem.h"

bool UMilStrategySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilStrategySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ScenarioSubsystem = Collection.InitializeDependency<UMilScenarioSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	ControlMeasureSubsystem = Collection.InitializeDependency<UMilControlMeasureSubsystem>();
	OrgAISubsystem = Collection.InitializeDependency<UMilOrgAISubsystem>();
}

EMilStrategyRole UMilStrategySubsystem::RoleOf(int32 Side) const
{
	if (!ScenarioSubsystem || Side < 0 || Side > 1)
	{
		return EMilStrategyRole::Defend;
	}
	return MilSim::Scenario::StrategyRole(ScenarioSubsystem->GetSetup(), Side);
}

TArray<const UMilStrategyDefinition*> UMilStrategySubsystem::GetAvailable(TOptional<EMilStrategyRole> Role) const
{
	TArray<const UMilStrategyDefinition*> Out;
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	if (!Settings)
	{
		return Out;
	}
	for (const TSoftObjectPtr<UMilStrategyDefinition>& Soft : Settings->Strategies)
	{
		if (const UMilStrategyDefinition* Definition = Soft.LoadSynchronous())
		{
			if (!Role.IsSet() || Definition->Role == Role.GetValue())
			{
				Out.Add(Definition);
			}
		}
	}
	// Deterministische Reihenfolge, unabhaengig von der Reihenfolge in den Einstellungen
	Out.Sort([](const UMilStrategyDefinition& A, const UMilStrategyDefinition& B) { return A.GetName() < B.GetName(); });
	return Out;
}

bool UMilStrategySubsystem::SetStrategy(int32 Side, const FString& AssetPath, FString* OutError)
{
	const UMilStrategyDefinition* Definition = Cast<UMilStrategyDefinition>(
		StaticLoadObject(UMilStrategyDefinition::StaticClass(), nullptr, *AssetPath));
	if (!Definition)
	{
		if (OutError) { *OutError = FString::Printf(TEXT("Strategie '%s' nicht gefunden"), *AssetPath); }
		return false;
	}
	return SetStrategyDefinition(Side, Definition, OutError);
}

bool UMilStrategySubsystem::SetStrategyDefinition(int32 Side, const UMilStrategyDefinition* Definition, FString* OutError)
{
	if (Side < 0 || Side > 1 || !Definition)
	{
		if (OutError) { *OutError = TEXT("Seite oder Strategie ungueltig"); }
		return false;
	}
	if (Definition->Role != RoleOf(Side))
	{
		// Eine Angriffsstrategie fuer den Verteidiger waere kein Plan, sondern ein Fehler in der Aufstellung
		if (OutError)
		{
			*OutError = FString::Printf(TEXT("Strategie '%s' passt nicht zur Rolle der Seite %d"), *Definition->GetName(), Side);
		}
		return false;
	}
	ClearMeasures(Side);
	Sides[Side] = FSidePlan();
	Sides[Side].Plan.Strategy = Definition->GetPathName();
	Sides[Side].Plan.Values = MilSim::Strategy::ValuesOf(Definition);
	Sides[Side].Plan.Role = Definition->Role;
	bHasPlan[Side] = true;
	return BuildPlan(Side, OutError);
}

const UMilStrategyDefinition* UMilStrategySubsystem::ChooseForAI(int32 Side, int32 Seed) const
{
	const EMilStrategyRole Role = RoleOf(Side);
	TArray<const UMilStrategyDefinition*> Choices = GetAvailable(Role);
	if (Choices.IsEmpty())
	{
		return nullptr;
	}
	// Lage: Kraefteverhaeltnis und Zeitdruck. Die KI wuerfelt nicht gleichverteilt, sondern gewichtet -
	// damit es nicht immer dasselbe ist, aber zur Lage passt.
	float OwnValue = 0.f;
	float EnemyValue = 0.f;
	if (ScenarioSubsystem && OrgAISubsystem)
	{
		for (const FMilOrgId Org : ScenarioSubsystem->GetSideOrgs(Side))
		{
			OwnValue += OrgAISubsystem->ComputeOrgValue(Org);
		}
		for (const FMilOrgId Org : ScenarioSubsystem->GetSideOrgs(1 - Side))
		{
			EnemyValue += OrgAISubsystem->ComputeOrgValue(Org);
		}
	}
	const float Ratio = EnemyValue > 0.f ? OwnValue / EnemyValue : 1.f;
	const bool bTimePressure = ScenarioSubsystem
		&& ScenarioSubsystem->GetSetup().Options.Victory == EMilVictoryCondition::TimeLimit;

	TArray<float> Weights;
	Weights.Reserve(Choices.Num());
	for (const UMilStrategyDefinition* Definition : Choices)
	{
		float Weight = 1.f;
		const FMilStrategyValues V = MilSim::Strategy::ValuesOf(Definition);
		if (Role == EMilStrategyRole::Attack)
		{
			// Ueberlegen: breit und zuegig. Unterlegen: schmal, vorsichtig, umfassend.
			Weight *= Ratio >= 1.5f ? (1.f + 0.8f * V.Lanes / 3.f) : 1.f;
			Weight *= Ratio < 1.f ? (1.f + 1.5f * V.EnvelopmentFraction) : 1.f;
			Weight *= Ratio < 1.f && V.Pace == EMilStrategyPace::Careful ? 1.5f : 1.f;
			// Zeitdruck straft vorsichtiges Vorgehen
			Weight *= bTimePressure && V.Pace == EMilStrategyPace::Careful ? 0.4f : 1.f;
			Weight *= bTimePressure && V.Pace == EMilStrategyPace::Fast ? 1.6f : 1.f;
		}
		else
		{
			// Unterlegen: Tiefe und Beweglichkeit. Ueberlegen: vorn halten und Gegenstoss.
			Weight *= Ratio < 1.f ? (1.f + 0.6f * (V.Echelons - 1) + 1.2f * V.ScreenFraction) : 1.f;
			Weight *= Ratio >= 1.2f ? (1.f + 1.2f * V.ReserveFraction) : 1.f;
		}
		Weights.Add(FMath::Max(0.05f, Weight));
	}
	// Gewichtete Wahl mit festem Startwert: dieselbe Aufstellung ergibt dieselbe Wahl (reproduzierbar)
	float Total = 0.f;
	for (const float W : Weights)
	{
		Total += W;
	}
	FRandomStream Stream(Seed);
	float Roll = Stream.FRandRange(0.f, Total);
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		Roll -= Weights[i];
		if (Roll <= 0.f)
		{
			return Choices[i];
		}
	}
	return Choices.Last();
}

bool UMilStrategySubsystem::ChooseAndSetForAI(int32 Side, int32 Seed)
{
	const UMilStrategyDefinition* Definition = ChooseForAI(Side, Seed);
	return Definition != nullptr && SetStrategyDefinition(Side, Definition);
}

const FMilStrategyPlan* UMilStrategySubsystem::GetPlan(int32 Side) const
{
	return Side >= 0 && Side <= 1 && bHasPlan[Side] ? &Sides[Side].Plan : nullptr;
}

const FMilStrategyPlan* UMilStrategySubsystem::FindPlanForFaction(const FGameplayTag& Faction) const
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bHasPlan[Side] && Sides[Side].Faction.IsValid() && Sides[Side].Faction == Faction)
		{
			return &Sides[Side].Plan;
		}
	}
	return nullptr;
}

int32 UMilStrategySubsystem::SideOf(FMilOrgId Org) const
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bHasPlan[Side] && Sides[Side].Plan.TaskOf(Org) != EMilStrategyTask::None)
		{
			return Side;
		}
	}
	if (ScenarioSubsystem)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (ScenarioSubsystem->GetSideOrgs(Side).Contains(Org))
			{
				return Side;
			}
		}
	}
	return INDEX_NONE;
}

EMilStrategyTask UMilStrategySubsystem::TaskOf(FMilOrgId Org) const
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bHasPlan[Side])
		{
			const EMilStrategyTask Task = Sides[Side].Plan.TaskOf(Org);
			if (Task != EMilStrategyTask::None)
			{
				return Task;
			}
		}
	}
	return EMilStrategyTask::None;
}

const FMilStrategyLane* UMilStrategySubsystem::LaneOf(FMilOrgId Org) const
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!bHasPlan[Side])
		{
			continue;
		}
		const int32 Lane = Sides[Side].Plan.LaneOf(Org);
		if (Sides[Side].Plan.Lanes.IsValidIndex(Lane))
		{
			return &Sides[Side].Plan.Lanes[Lane];
		}
	}
	return nullptr;
}

FMilPlanOrder UMilStrategySubsystem::OrderFor(FMilOrgId Org) const
{
	FMilPlanOrder Order;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!bHasPlan[Side])
		{
			continue;
		}
		const FMilStrategyPlan& Plan = Sides[Side].Plan;
		const FMilStrategyAssignment* Assignment = Plan.Assignments.FindByPredicate(
			[Org](const FMilStrategyAssignment& A) { return A.Org == Org; });
		if (!Assignment)
		{
			continue;
		}
		Order.bValid = true;
		Order.Task = Assignment->Task;
		Order.Area = FVector(Plan.ReserveArea.X, Plan.ReserveArea.Y, 0.f);
		Order.AreaRadius = Plan.ReserveRadius;
		Order.Target = FVector(Plan.Objective.X, Plan.Objective.Y, 0.f);
		if (Plan.Lanes.IsValidIndex(Assignment->Lane))
		{
			const FMilStrategyLane& Lane = Plan.Lanes[Assignment->Lane];
			Order.AxisStart = FVector(Lane.Start.X, Lane.Start.Y, 0.f);
			Order.AxisEnd = FVector(Lane.End.X, Lane.End.Y, 0.f);
			Order.Width = Lane.Width;
			Order.Target = Order.AxisEnd;
			Order.Area = FVector(0.5f * (Lane.Start.X + Lane.End.X), 0.5f * (Lane.Start.Y + Lane.End.Y), 0.f);
			Order.AreaRadius = 0.5f * Lane.Width;
			Order.bHasWaypoint = Lane.bHasWaypoint;
			Order.Waypoint = FVector(Lane.Waypoint.X, Lane.Waypoint.Y, 0.f);
		}
		return Order;
	}
	return Order;
}

TConstArrayView<int32> UMilStrategySubsystem::GetPlanMeasures(int32 Side) const
{
	return Side >= 0 && Side <= 1 ? TConstArrayView<int32>(Sides[Side].Measures) : TConstArrayView<int32>();
}

void UMilStrategySubsystem::SetPlanForTest(int32 Side, const FMilStrategyPlan& Plan, float SecondsSincePhase,
	const FGameplayTag& Faction)
{
	if (Side < 0 || Side > 1)
	{
		return;
	}
	ClearMeasures(Side);
	// Fraktion bleibt: an ihr haengen Gefahrenkarte, Fuehrungsmittel und Meldungen. `Faction` setzt sie, wo keine
	// Aufstellung sie liefert (Lastfall Strategy, ST-M9).
	FGameplayTag KeepFaction = Sides[Side].Faction.IsValid() || !ScenarioSubsystem
		? Sides[Side].Faction
		: (ScenarioSubsystem->GetSetup().Sides.IsValidIndex(Side) ? ScenarioSubsystem->GetSetup().Sides[Side].Faction : FGameplayTag());
	if (!KeepFaction.IsValid() && Faction.IsValid())
	{
		KeepFaction = Faction;
	}
	Sides[Side] = FSidePlan();
	Sides[Side].Faction = KeepFaction;
	Sides[Side].Plan = Plan;
	Sides[Side].PhaseSeconds = SecondsSincePhase;
	bHasPlan[Side] = true;
}

bool UMilStrategySubsystem::BuildPlan(int32 Side, FString* OutError)
{
	if (Side < 0 || Side > 1 || !bHasPlan[Side] || !ScenarioSubsystem)
	{
		if (OutError) { *OutError = TEXT("keine Strategie oder kein Szenario"); }
		return false;
	}
	const FMilDeploymentZone* OwnZone = ScenarioSubsystem->FindZone(Side);
	const FMilDeploymentZone* EnemyZone = ScenarioSubsystem->FindZone(1 - Side);
	if (!OwnZone)
	{
		if (OutError) { *OutError = FString::Printf(TEXT("kein Aufstellungsraum fuer Seite %d"), Side); }
		return false;
	}
	FMilStrategyArea Area;
	Area.Center = OwnZone->Center;
	Area.HalfExtent = OwnZone->HalfExtent;
	Area.FacingYaw = OwnZone->FacingYaw;
	const FVector2D EnemyCenter = EnemyZone ? EnemyZone->Center : OwnZone->Center + Area.Forward() * 100000.f;

	const FMilStrategyValues Values = Sides[Side].Plan.Values;
	const FString Strategy = Sides[Side].Plan.Strategy;
	ClearMeasures(Side);
	Sides[Side].Plan = MilSim::Strategy::MakePlan(Values, Area, EnemyCenter);
	Sides[Side].Plan.Strategy = Strategy;

	// Verbaende nach Kampfwert verteilen (KA-M6): die staerksten in den Hauptstoss
	const TArray<FMilOrgId>& Orgs = ScenarioSubsystem->GetSideOrgs(Side);
	TArray<float> Strengths;
	Strengths.Reserve(Orgs.Num());
	for (const FMilOrgId Org : Orgs)
	{
		Strengths.Add(OrgAISubsystem ? OrgAISubsystem->ComputeOrgValue(Org) : 0.f);
	}
	MilSim::Strategy::AssignOrgs(Sides[Side].Plan, Orgs, Strengths);

	// Fraktion der Seite merken (Fuehrungsmittel und Meldungen haengen an ihr)
	const FMilScenarioSetup& Setup = ScenarioSubsystem->GetSetup();
	Sides[Side].Faction = Setup.Sides.IsValidIndex(Side) ? Setup.Sides[Side].Faction : FGameplayTag();

	CreateMeasures(Side);
	ApplyProfiles(Side);
	UE_LOG(LogMilSimOrg, Log, TEXT("Strategie Seite %d: '%s', %d Streifen, Schwerpunkt %d, %d Verbaende verteilt"),
		Side, *Sides[Side].Plan.Strategy, Sides[Side].Plan.Lanes.Num(), Sides[Side].Plan.MainEffortLane,
		Sides[Side].Plan.Assignments.Num());
	OnPlanChanged.Broadcast(Side, Sides[Side].Plan);
	return true;
}

void UMilStrategySubsystem::ApplyProfiles(int32 Side)
{
	if (!OrganizationSubsystem)
	{
		return;
	}
	// Die Strategie bringt das taktische Profil mit (UT-M1): ueber ihn wirkt auch ihr Tempo, denn die
	// Marschgeschwindigkeit haengt an der Aggression des Profils. Ohne Profil im Asset bleibt das Profil
	// des Verbandes, wie es ist.
	const UMilStrategyDefinition* Definition = Cast<UMilStrategyDefinition>(
		StaticLoadObject(UMilStrategyDefinition::StaticClass(), nullptr, *Sides[Side].Plan.Strategy, nullptr, LOAD_NoWarn | LOAD_Quiet));
	if (!Definition)
	{
		return;	// Strategie aus einem Test (kein Asset) oder nicht ladbar
	}
	const UMilTacticalProfile* Main = Definition->Profile.LoadSynchronous();
	const UMilTacticalProfile* Reserve = Definition->ReserveProfile.LoadSynchronous();
	if (!Main && !Reserve)
	{
		return;
	}
	for (const FMilStrategyAssignment& Assignment : Sides[Side].Plan.Assignments)
	{
		const UMilTacticalProfile* Profile = Assignment.Task == EMilStrategyTask::Reserve && Reserve ? Reserve : Main;
		if (Profile)
		{
			OrganizationSubsystem->SetProfile(Assignment.Org, Profile);
		}
	}
}

void UMilStrategySubsystem::UpdatePhase(int32 Side)
{
	if (Side < 0 || Side > 1 || !bHasPlan[Side] || !OrganizationSubsystem)
	{
		return;
	}
	FMilStrategyPlan& Plan = Sides[Side].Plan;
	// Je Phase zwei Punkte; die naechste Linie ist die mit dem Index der erreichten Phase
	const int32 Next = Plan.Phase;
	if (2 * Next + 1 >= Plan.PhaseLinePoints.Num())
	{
		return;	// alle Phasen erreicht bzw. keine Phasenlinien (Verteidigung)
	}
	const FMilDeploymentZone* Zone = ScenarioSubsystem ? ScenarioSubsystem->FindZone(Side) : nullptr;
	if (!Zone)
	{
		return;
	}
	FMilStrategyArea Area;
	Area.Center = Zone->Center;
	Area.HalfExtent = Zone->HalfExtent;
	Area.FacingYaw = Zone->FacingYaw;
	const FVector2D Forward = Area.Forward();
	const float LineAlong = FVector2D::DotProduct(Plan.PhaseLinePoints[2 * Next] - Area.Center, Forward);

	// Erreicht, sobald ein Verband des Schwerpunkts mit seinem Schwerpunkt jenseits der Linie steht
	const UMilUnitSubsystem* Units = GetWorld() ? GetWorld()->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	if (!Units)
	{
		return;
	}
	bool bReached = false;
	for (const FMilStrategyAssignment& Assignment : Plan.Assignments)
	{
		if (Assignment.Task != EMilStrategyTask::MainEffort)
		{
			continue;
		}
		TArray<FMilUnitId> OrgUnits;
		OrganizationSubsystem->GetModel().CollectUnitsRecursive(Assignment.Org, OrgUnits);
		FVector Centroid = FVector::ZeroVector;
		if (!Units->GetStore().ComputeCentroid(OrgUnits, Centroid))
		{
			continue;
		}
		if (FVector2D::DotProduct(FVector2D(Centroid) - Area.Center, Forward) >= LineAlong)
		{
			bReached = true;
			break;
		}
	}
	if (!bReached)
	{
		return;
	}
	++Plan.Phase;
	Sides[Side].PhaseSeconds = 0.f;
	// Reserve wird frei: Sie rueckt in den Schwerpunkt nach
	for (FMilStrategyAssignment& Assignment : Plan.Assignments)
	{
		if (Assignment.Task == EMilStrategyTask::Reserve)
		{
			Assignment.Lane = Plan.MainEffortLane;
			Assignment.Task = EMilStrategyTask::MainEffort;
		}
	}
	if (UMilReportSubsystem* Reports = GetWorld() ? GetWorld()->GetSubsystem<UMilReportSubsystem>() : nullptr)
	{
		const FVector2D At = Plan.PhaseLinePoints[2 * Next];
		Reports->AddReport(Sides[Side].Faction, FString::Printf(TEXT("Phase %d erreicht"), Plan.Phase),
			FVector(At.X, At.Y, 0.f), EMilReportKind::Info);
	}
	UE_LOG(LogMilSimOrg, Log, TEXT("Strategie Seite %d: Phase %d erreicht, Reserve frei"), Side, Plan.Phase);
	OnPlanChanged.Broadcast(Side, Plan);
}

void UMilStrategySubsystem::CreateMeasures(int32 Side)
{
	if (!ControlMeasureSubsystem || !Sides[Side].Faction.IsValid())
	{
		return;
	}
	const FMilStrategyPlan& Plan = Sides[Side].Plan;
	const FGameplayTag& Faction = Sides[Side].Faction;
	TArray<int32>& Ids = Sides[Side].Measures;

	// Streifen je Stoss bzw. Stuetzpunkt
	for (int32 l = 0; l < Plan.Lanes.Num(); ++l)
	{
		const FMilStrategyLane& Lane = Plan.Lanes[l];
		const TArray<FVector2D> Points = { Lane.Start, Lane.End };
		const FString Name = Lane.Task == EMilStrategyTask::MainEffort ? TEXT("Schwerpunkt")
			: Lane.Task == EMilStrategyTask::Screen ? TEXT("Sicherung")
			: FString::Printf(TEXT("Streifen %d"), l + 1);
		const int32 Id = ControlMeasureSubsystem->Add(EMilControlMeasureType::Boundary, Faction, Points, Lane.Width, Name);
		if (Id != 0)
		{
			Ids.Add(Id);
		}
	}
	// Ziel
	const TArray<FVector2D> ObjectivePoints = { Plan.Objective };
	if (const int32 Id = ControlMeasureSubsystem->Add(EMilControlMeasureType::Objective, Faction, ObjectivePoints,
		Plan.ObjectiveRadius, TEXT("Ziel")); Id != 0)
	{
		Ids.Add(Id);
	}
	// Phasenlinien (je zwei Punkte)
	for (int32 p = 0; p + 1 < Plan.PhaseLinePoints.Num(); p += 2)
	{
		const TArray<FVector2D> Points = { Plan.PhaseLinePoints[p], Plan.PhaseLinePoints[p + 1] };
		if (const int32 Id = ControlMeasureSubsystem->Add(EMilControlMeasureType::PhaseLine, Faction, Points, 0.f,
			FString::Printf(TEXT("Phase %d"), p / 2 + 1)); Id != 0)
		{
			Ids.Add(Id);
		}
	}
	// Verfuegungsraum der Reserve
	if (Plan.Values.ReserveFraction > 0.f)
	{
		const TArray<FVector2D> Points = { Plan.ReserveArea };
		if (const int32 Id = ControlMeasureSubsystem->Add(EMilControlMeasureType::Assembly, Faction, Points,
			Plan.ReserveRadius, TEXT("Reserve")); Id != 0)
		{
			Ids.Add(Id);
		}
	}
}

void UMilStrategySubsystem::ClearMeasures(int32 Side)
{
	if (Side < 0 || Side > 1)
	{
		return;
	}
	if (ControlMeasureSubsystem)
	{
		for (const int32 Id : Sides[Side].Measures)
		{
			ControlMeasureSubsystem->Remove(Id);
		}
	}
	Sides[Side].Measures.Reset();
}

UMilStrategySubsystem::FAssessment UMilStrategySubsystem::Assess(int32 Side) const
{
	FAssessment A;
	if (Side < 0 || Side > 1 || !bHasPlan[Side] || !ScenarioSubsystem)
	{
		return A;
	}
	const FMilStrategyPlan& Plan = Sides[Side].Plan;
	A.Phase = Plan.Phase;
	A.SecondsSincePhase = Sides[Side].PhaseSeconds;

	// Kampfwerte beider Seiten (KA-M6)
	if (OrgAISubsystem)
	{
		for (const FMilOrgId Org : ScenarioSubsystem->GetSideOrgs(Side))
		{
			A.OwnValue += OrgAISubsystem->ComputeOrgValue(Org);
		}
		for (const FMilOrgId Org : ScenarioSubsystem->GetSideOrgs(1 - Side))
		{
			A.EnemyValue += OrgAISubsystem->ComputeOrgValue(Org);
		}
	}
	// Verluste gegen Anfangsstaerke (Kopfzahl - der Anfangskampfwert wird nicht gespeichert)
	const int32 Initial = ScenarioSubsystem->GetInitialStrength(Side);
	const int32 Current = ScenarioSubsystem->GetCurrentStrength(Side);
	A.LossFraction = Initial > 0 ? 1.f - static_cast<float>(Current) / static_cast<float>(Initial) : 0.f;

	// Verluste im Schwerpunkt: Verbaende des Hauptstosses gegen ihre Anfangsstaerke aus dem Verbandsgedaechtnis
	const UMilOrganizationSubsystem* Orgs = OrganizationSubsystem;
	const UMilUnitSubsystem* Units = GetWorld() ? GetWorld()->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	if (Orgs && Units)
	{
		int32 Total = 0, Active = 0;
		for (const FMilStrategyAssignment& Assignment : Plan.Assignments)
		{
			if (Assignment.Task != EMilStrategyTask::MainEffort)
			{
				continue;
			}
			TArray<FMilUnitId> OrgUnits;
			Orgs->GetModel().CollectUnitsRecursive(Assignment.Org, OrgUnits);
			Total += OrgUnits.Num();
			for (const FMilUnitId Unit : OrgUnits)
			{
				Active += Units->GetStore().CanAct(Unit) ? 1 : 0;
			}
		}
		A.MainEffortLoss = Total > 0 ? 1.f - static_cast<float>(Active) / static_cast<float>(Total) : 0.f;
	}

	// Widerstand je Streifen aus der Gefahrenkarte (KA-M4): der Streifen mit der geringsten Bedrohung
	// entlang seiner Achse ist der Weg des geringsten Widerstandes.
	if (const UMilCoverSubsystem* Cover = GetWorld() ? GetWorld()->GetSubsystem<UMilCoverSubsystem>() : nullptr)
	{
		if (const FMilThreatMap* Threats = Cover->FindThreatMap(Sides[Side].Faction))
		{
			float Lowest = TNumericLimits<float>::Max();
			for (int32 l = 0; l < Plan.Lanes.Num(); ++l)
			{
				const FMilStrategyLane& Lane = Plan.Lanes[l];
				if (Lane.Task == EMilStrategyTask::Screen || Lane.Echelon > 0)
				{
					continue;	// Sicherung und hintere Staffeln sind keine Schwerpunktkandidaten
				}
				// Vier Punkte entlang der Achse, Bedrohung aufsummiert
				float Sum = 0.f;
				for (int32 s = 1; s <= 4; ++s)
				{
					const FVector2D At = FMath::Lerp(Lane.Start, Lane.End, s / 5.f);
					Sum += Threats->Sample(FVector(At.X, At.Y, 0.f));
				}
				if (Sum < Lowest)
				{
					Lowest = Sum;
					A.WeakestLane = l;
				}
			}
		}
	}

	// Verteidigung: Einbruch - ein Gegner steht hinter der eigenen Stellungslinie.
	// Grundlage sind die Kontakte der eigenen Fraktion, nicht allwissendes Wissen.
	if (Plan.Role == EMilStrategyRole::Defend)
	{
		if (const FMilDeploymentZone* Zone = ScenarioSubsystem->FindZone(Side))
		{
			FMilStrategyArea Area;
			Area.Center = Zone->Center;
			Area.HalfExtent = Zone->HalfExtent;
			Area.FacingYaw = Zone->FacingYaw;
			const FVector2D Forward = Area.Forward();
			const float FrontAlong = FVector2D::DotProduct(Plan.Objective - Area.Center, Forward);
			if (const UMilPerceptionSubsystem* Perception = GetWorld() ? GetWorld()->GetSubsystem<UMilPerceptionSubsystem>() : nullptr)
			{
				if (const FMilContactList* Contacts = Perception->FindContacts(Sides[Side].Faction))
				{
					TArray<const FMilContact*> Sorted;
					Contacts->GetSorted(Sorted);
					for (const FMilContact* Contact : Sorted)
					{
						const float Along = FVector2D::DotProduct(FVector2D(Contact->Location) - Area.Center, Forward);
						if (Along < FrontAlong - 2000.f)
						{
							A.bBreachDetected = true;
							break;
						}
					}
				}
			}
		}
	}
	return A;
}

void UMilStrategySubsystem::ShiftMainEffort(int32 Side, int32 NewLane)
{
	FMilStrategyPlan& Plan = Sides[Side].Plan;
	if (!Plan.Lanes.IsValidIndex(NewLane) || NewLane == Plan.MainEffortLane)
	{
		return;
	}
	const int32 Old = Plan.MainEffortLane;
	if (Plan.Lanes.IsValidIndex(Old))
	{
		Plan.Lanes[Old].Task = EMilStrategyTask::Fixing;
		Swap(Plan.Lanes[Old].ForceFraction, Plan.Lanes[NewLane].ForceFraction);
	}
	Plan.Lanes[NewLane].Task = EMilStrategyTask::MainEffort;
	Plan.MainEffortLane = NewLane;
	++Plan.Changes;
	Plan.Seconds = 0.f;

	// Verbaende umschreiben: wer im neuen Streifen steht, ist jetzt Hauptstoss; die Reserve geht dorthin
	for (FMilStrategyAssignment& Assignment : Plan.Assignments)
	{
		if (Assignment.Lane == NewLane)
		{
			Assignment.Task = EMilStrategyTask::MainEffort;
		}
		else if (Assignment.Lane == Old)
		{
			Assignment.Task = EMilStrategyTask::Fixing;
		}
		else if (Assignment.Task == EMilStrategyTask::Reserve)
		{
			Assignment.Lane = NewLane;
			Assignment.Task = EMilStrategyTask::MainEffort;
		}
	}
	ClearMeasures(Side);
	CreateMeasures(Side);
	if (UMilReportSubsystem* Reports = GetWorld() ? GetWorld()->GetSubsystem<UMilReportSubsystem>() : nullptr)
	{
		const FVector2D At = Plan.Lanes[NewLane].End;
		Reports->AddReport(Sides[Side].Faction, TEXT("Schwerpunkt verlagert"), FVector(At.X, At.Y, 0.f),
			EMilReportKind::PositionChange);
	}
	UE_LOG(LogMilSimOrg, Log, TEXT("Strategie Seite %d: Schwerpunkt von Streifen %d auf %d verlagert (%d. Wechsel)"),
		Side, Old, NewLane, Plan.Changes);
	OnPlanChanged.Broadcast(Side, Plan);
}

void UMilStrategySubsystem::AbandonAttack(int32 Side)
{
	FMilStrategyPlan& Plan = Sides[Side].Plan;
	if (Plan.Role != EMilStrategyRole::Attack || Sides[Side].bAbandoned)
	{
		return;
	}
	// Der Angriff wird aufgegeben: Rolle auf Verteidigung, Streifen bleiben als Abschnitte stehen.
	// Das ist ein Auftragswechsel, keine Flucht - die Verbaende beziehen Stellungen, wo sie stehen.
	Sides[Side].bAbandoned = true;
	Plan.Role = EMilStrategyRole::Defend;
	Plan.Values.Role = EMilStrategyRole::Defend;
	++Plan.Changes;
	Plan.Seconds = 0.f;
	for (FMilStrategyAssignment& Assignment : Plan.Assignments)
	{
		if (Assignment.Task == EMilStrategyTask::MainEffort)
		{
			Assignment.Task = EMilStrategyTask::Fixing;
		}
	}
	if (UMilReportSubsystem* Reports = GetWorld() ? GetWorld()->GetSubsystem<UMilReportSubsystem>() : nullptr)
	{
		const FVector2D At = Plan.Objective;
		Reports->AddReport(Sides[Side].Faction, TEXT("Angriff abgebrochen, Stellungen beziehen"),
			FVector(At.X, At.Y, 0.f), EMilReportKind::OrderFailed);
	}
	UE_LOG(LogMilSimOrg, Log, TEXT("Strategie Seite %d: Angriff aufgegeben, Uebergang zur Verteidigung"), Side);
	OnPlanChanged.Broadcast(Side, Plan);
}

void UMilStrategySubsystem::EvaluateStrategy(int32 Side)
{
	if (Side < 0 || Side > 1 || !bHasPlan[Side])
	{
		return;
	}
	FMilStrategyPlan& Plan = Sides[Side].Plan;
	const FMilStrategyValues& V = Plan.Values;
	// Hysterese: Mindestlaufzeit, ehe ueberhaupt gewechselt wird. Ohne sie wechselt die KI im Sekundentakt
	// zwischen Schwerpunkten - derselbe Fehler, der bei der Deckungssuche und den Wechselstellungen
	// schon einmal abgefangen werden musste.
	if (Plan.Seconds < V.MinimumSeconds)
	{
		return;
	}
	const FAssessment A = Assess(Side);

	// 1) Angriff gescheitert: eigener Kampfwert unter dem Anteil des gegnerischen -> verteidigen
	if (Plan.Role == EMilStrategyRole::Attack && V.bCanAbandon && V.AbandonStrengthRatio > 0.f
		&& A.EnemyValue > 0.f && A.OwnValue < V.AbandonStrengthRatio * A.EnemyValue)
	{
		AbandonAttack(Side);
		return;
	}
	// 2) Hauptstoss festgelaufen: keine Phase in StalledSeconds oder Verluste ueber StalledLossFraction
	const bool bStalledTime = V.StalledSeconds > 0.f && A.SecondsSincePhase >= V.StalledSeconds;
	const bool bStalledLoss = V.StalledLossFraction > 0.f && A.MainEffortLoss >= V.StalledLossFraction;
	if (Plan.Role == EMilStrategyRole::Attack && (bStalledTime || bStalledLoss)
		&& A.WeakestLane != INDEX_NONE && A.WeakestLane != Plan.MainEffortLane)
	{
		ShiftMainEffort(Side, A.WeakestLane);
		return;
	}
	// 3) Verteidiger: Einbruch erkannt -> Gegenstoss mit der Reserve in den betroffenen Streifen.
	// Ohne Reserve bleibt es beim Plan; der Rueckzug auf die zweite Linie ist Sache der Verbands-KI (KA-M7).
	if (Plan.Role == EMilStrategyRole::Defend && A.bBreachDetected && V.bCanCounterAttack)
	{
		const bool bHasReserve = Plan.Assignments.ContainsByPredicate(
			[](const FMilStrategyAssignment& X) { return X.Task == EMilStrategyTask::Reserve; });
		if (bHasReserve)
		{
			int32 Target = Plan.MainEffortLane;
			for (FMilStrategyAssignment& Assignment : Plan.Assignments)
			{
				if (Assignment.Task == EMilStrategyTask::Reserve)
				{
					Assignment.Lane = Target;
					Assignment.Task = EMilStrategyTask::MainEffort;
				}
			}
			++Plan.Changes;
			Plan.Seconds = 0.f;
			if (UMilReportSubsystem* Reports = GetWorld() ? GetWorld()->GetSubsystem<UMilReportSubsystem>() : nullptr)
			{
				const FVector2D At = Plan.Lanes.IsValidIndex(Target) ? Plan.Lanes[Target].End : Plan.Objective;
				Reports->AddReport(Sides[Side].Faction, TEXT("Reserve zum Gegenstoss"), FVector(At.X, At.Y, 0.f),
					EMilReportKind::Reserve);
			}
			UE_LOG(LogMilSimOrg, Log, TEXT("Strategie Seite %d: Einbruch erkannt, Reserve zum Gegenstoss"), Side);
			OnPlanChanged.Broadcast(Side, Plan);
		}
	}
}

void UMilStrategySubsystem::SetupFromScenario(bool bForce)
{
	if (!ScenarioSubsystem || !ScenarioSubsystem->IsBuilt())
	{
		return;
	}
	const FMilScenarioSetup& Setup = ScenarioSubsystem->GetSetup();
	if (Setup.Sides.Num() < 2)
	{
		return;
	}
	// Reihenfolge: zuerst der Angreifer, dann der Verteidiger. Der Verteidiger erfaehrt die Wahl des
	// Angreifers nicht - er waehlt gegen das, was er von der Aufstellung sieht (Kraefteverhaeltnis, Zeit).
	int32 Order[2] = { 0, 1 };
	if (RoleOf(1) == EMilStrategyRole::Attack && RoleOf(0) != EMilStrategyRole::Attack)
	{
		Order[0] = 1;
		Order[1] = 0;
	}
	for (const int32 Side : Order)
	{
		if (bHasPlan[Side] && !bForce)
		{
			continue;
		}
		FString Error;
		const FString& Chosen = Setup.Sides[Side].Strategy;
		if (!Chosen.IsEmpty())
		{
			if (!SetStrategy(Side, Chosen, &Error))
			{
				UE_LOG(LogMilSimOrg, Warning, TEXT("Strategie der Seite %d nicht gesetzt: %s"), Side, *Error);
			}
			continue;
		}
		// Keine Wahl in der Aufstellung: die KI waehlt. Startwert aus der Aufstellung, damit dieselbe
		// Aufstellung dieselbe Wahl ergibt (reproduzierbar); je Seite verschoben, damit nicht beide gleich.
		const int32 Seed = Setup.World.Seed * 31 + Side * 7919;
		if (!ChooseAndSetForAI(Side, Seed))
		{
			UE_LOG(LogMilSimOrg, Verbose, TEXT("Seite %d ohne Strategie (keine Vorlagen eingetragen)"), Side);
		}
	}
	bSetupDone = true;
}

void UMilStrategySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Nach dem Szenarioaufbau die Plaene einmal anlegen (auch nach dem Laden eines Spielstandes)
	if (!bSetupDone && ScenarioSubsystem && ScenarioSubsystem->IsBuilt())
	{
		SetupFromScenario();
	}
	if (DeltaTime <= 0.f)
	{
		return;	// Platzierungsphase bzw. Pause: keine Beurteilung
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!bHasPlan[Side])
		{
			continue;
		}
		Sides[Side].Plan.Seconds += DeltaTime;
		Sides[Side].PhaseSeconds += DeltaTime;
		Sides[Side].AssessTimer += DeltaTime;
		if (Sides[Side].AssessTimer >= AssessInterval)
		{
			Sides[Side].AssessTimer = 0.f;
			UpdatePhase(Side);
			EvaluateStrategy(Side);
		}
	}
}
