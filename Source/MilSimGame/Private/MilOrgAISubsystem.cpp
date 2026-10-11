#include "MilOrgAISubsystem.h"
#include "HAL/IConsoleManager.h"
#include "MilCommandSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

static TAutoConsoleVariable<int32> CVarMilAIEnabled(
	TEXT("MilSim.AI.Enabled"), 1,
	TEXT("0 = Verbands-KI der nicht vom Spieler gefuehrten Fraktionen abgeschaltet."));

bool UMilOrgAISubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilOrgAISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	CommandSubsystem = Collection.InitializeDependency<UMilCommandSubsystem>();
	CoverSubsystem = Collection.InitializeDependency<UMilCoverSubsystem>();

	if (const UMilOrgAIDefinition* Definition = GetDefault<UMilSimSettings>()->DefaultOrgAI.LoadSynchronous())
	{
		Params = Definition->Params;
	}
	else
	{
		UE_LOG(LogMilSimOrg, Warning, TEXT("Keine KI-Definition (DefaultOrgAI) - Standardwerte."));
	}
}

void UMilOrgAISubsystem::Deinitialize()
{
	Memories.Reset();
	Super::Deinitialize();
}

bool UMilOrgAISubsystem::GetOrgState(FMilOrgId Org, EMilOrgAIState& OutState) const
{
	if (const FMilOrgAIMemory* Memory = Memories.Find(Org))
	{
		OutState = Memory->State;
		return true;
	}
	return false;
}

void UMilOrgAISubsystem::SimulateStep(float StepSeconds)
{
	if (CVarMilAIEnabled.GetValueOnGameThread() == 0)
	{
		return;
	}
	DecisionTimer += StepSeconds;
	if (DecisionTimer < Params.DecisionInterval)
	{
		return;
	}
	const float Elapsed = DecisionTimer;
	DecisionTimer = 0.f;

	const FGameplayTag PlayerFaction = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
	for (const FMilOrgId Root : OrganizationSubsystem->GetModel().GetRootOrgs())
	{
		const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Root);
		if (Node && Node->Faction.IsValid() && Node->Faction != PlayerFaction)
		{
			DecideFor(Root, Memories.FindOrAdd(Root), Elapsed);
		}
	}
}

void UMilOrgAISubsystem::DecideFor(FMilOrgId Org, FMilOrgAIMemory& Memory, float DeltaSeconds)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Org);
	TArray<FMilUnitId> Units;
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, Units);
	if (Memory.InitialUnits == 0)
	{
		Memory.InitialUnits = Units.Num();
	}

	// Wahrnehmung aus dem Simulationszustand
	FMilOrgAIPerception Perception;
	Perception.InitialUnits = Memory.InitialUnits;
	TArray<FMilUnitId> Active;
	TSet<FMilUnitId> KnownEnemies;
	int32 EnemyCount = 0;
	for (const FMilUnitId Unit : Units)
	{
		if (!Store.CanAct(Unit))
		{
			continue;
		}
		Active.Add(Unit);
		Perception.OwnCentroid += Store.FindTransform(Unit)->Location;
		Perception.bMoving |= Store.FindOrderState(Unit)->CurrentCommand.IsValid();
		const FMilUnitId Target = Store.FindCombat(Unit)->Target;
		if (const FMilUnitTransform* TargetTransform = Store.FindTransform(Target))
		{
			Perception.bContact = true;
			Perception.EnemyCentroid += TargetTransform->Location;
			++EnemyCount;
			KnownEnemies.Add(Target);
		}
	}
	Perception.ActiveUnits = Active.Num();
	if (Active.IsEmpty())
	{
		return;
	}
	Perception.OwnCentroid /= Active.Num();
	Perception.EnemyCentroid = EnemyCount > 0 ? Perception.EnemyCentroid / EnemyCount : Perception.OwnCentroid;
	Perception.KnownEnemies = KnownEnemies.Num();
	// Bekannte Bedrohung der eigenen Fraktion (Gefahrenkarte, P4-M7) im Unterstuetzungsradius
	if (const FMilThreatMap* Threats = CoverSubsystem->FindThreatMap(Node->Faction))
	{
		Perception.bThreatNearby = Threats->ThreatCenter(Perception.OwnCentroid, Params.SupportRadius, Perception.ThreatCenter);
		Perception.ThreatCenter.Z = Perception.OwnCentroid.Z;
	}

	const EMilOrgAIState Before = Memory.State;
	const FMilOrgAIActions Actions = MilSim::OrgAI::Decide(Memory, Perception, Params, DeltaSeconds);
	if (Memory.State != Before)
	{
		UE_LOG(LogMilSimOrg, Log, TEXT("KI %s '%s': %s -> %s (aktiv %d/%d, Gegner %d)"), *Org.ToString(), *Node->Name,
			LexToString(Before), LexToString(Memory.State), Perception.ActiveUnits, Perception.InitialUnits, Perception.KnownEnemies);
	}

	// Befehle ueber den normalen Befehlsweg (Absender = Fraktion des Verbandes)
	auto Submit = [&](const FGameplayTag& Type, const FGameplayTag& Parameter, const FVector& Target)
	{
		FMilCommandRequest Request;
		Request.IssuerFaction = Node->Faction;
		Request.CommandType = Type;
		Request.ParameterTag = Parameter;
		Request.TargetLocation = Target;
		Request.Units = Active;
		CommandSubsystem->SubmitRequest(Request);
	};
	if (Actions.bSetROE)
	{
		Submit(MilSimTags::Command_SetROE, Actions.ROE, FVector::ZeroVector);
	}
	if (Actions.bSetPosture)
	{
		Submit(MilSimTags::Command_SetPosture, Actions.Posture, FVector::ZeroVector);
	}
	if (Actions.bMove)
	{
		Submit(Actions.bMoveFast ? MilSimTags::Command_MoveFast : MilSimTags::Command_Move, FGameplayTag(), Actions.MoveTarget);
	}
	if (Actions.bOrder)
	{
		// Auftrag (Angriff, Halten, Bewegen); Verbaende mit Doktrin werden dabei als Befehlskette zerlegt
		Submit(Actions.OrderType, FGameplayTag(), Actions.OrderTarget);
	}
}
