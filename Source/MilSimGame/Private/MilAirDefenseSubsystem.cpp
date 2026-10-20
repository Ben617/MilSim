#include "MilAirDefenseSubsystem.h"
#include "Engine/World.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"

bool UMilAirDefenseSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UMilAirDefenseSubsystem::ActivateJammer(FMilUnitId Operator, float Seconds, float Range, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const int32 Index = Units ? Units->GetStore().IndexOf(Operator) : INDEX_NONE;
	if (Index == INDEX_NONE || !Units->GetStore().CanAct(Operator))
	{
		return Fail(TEXT("Bediener nicht handlungsfaehig"));
	}
	static const FGameplayTag JammerAbility = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.DroneJammer"), false);
	FGameplayTagContainer Required;
	Required.AddTag(JammerAbility);
	if (!Units->HasAnyAbility(Operator, Required))
	{
		return Fail(TEXT("kein Stoergeraet"));
	}
	if (Range <= 0.f)
	{
		return Fail(TEXT("Wirkradius 0"));
	}
	FMilJammer* Existing = Jammers.FindByPredicate([Operator](const FMilJammer& J) { return J.Operator == Operator; });
	FMilJammer& Jammer = Existing ? *Existing : Jammers.AddDefaulted_GetRef();
	Jammer.Operator = Operator;
	Jammer.Faction = Units->GetStore().GetIdentities()[Index].Faction;
	Jammer.Range = Range;
	Jammer.bTimed = Seconds > 0.f;
	Jammer.SecondsLeft = Seconds;
	UE_LOG(LogMilSim, Log, TEXT("Stoergeraet an: %s, %.0f m"), *Operator.ToString(), Range / 100.f);
	return true;
}

void UMilAirDefenseSubsystem::DeactivateJammer(FMilUnitId Operator)
{
	const int32 Removed = Jammers.RemoveAll([Operator](const FMilJammer& J) { return J.Operator == Operator; });
	if (Removed > 0)
	{
		UE_LOG(LogMilSim, Log, TEXT("Stoergeraet aus: %s"), *Operator.ToString());
	}
}

bool UMilAirDefenseSubsystem::IsJammed(const FGameplayTag& Faction, const FVector& Location) const
{
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!Units)
	{
		return false;
	}
	const FMilUnitStore& Store = Units->GetStore();
	for (const FMilJammer& Jammer : Jammers)
	{
		if (Jammer.Faction == Faction)
		{
			continue;	// das eigene Geraet stoert die eigenen Drohnen nicht (vereinfacht)
		}
		const int32 Index = Store.IndexOf(Jammer.Operator);
		if (Index == INDEX_NONE)
		{
			continue;
		}
		if (FVector::DistSquared(Store.GetTransforms()[Index].Location, Location) <= FMath::Square(Jammer.Range))
		{
			return true;
		}
	}
	return false;
}

void UMilAirDefenseSubsystem::SimulateStep(float StepSeconds)
{
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	for (int32 j = Jammers.Num() - 1; j >= 0; --j)
	{
		FMilJammer& Jammer = Jammers[j];
		if (!Units || !Units->GetStore().CanAct(Jammer.Operator))
		{
			UE_LOG(LogMilSim, Log, TEXT("Stoergeraet aus: Bediener %s ausgefallen"), *Jammer.Operator.ToString());
			Jammers.RemoveAt(j);
			continue;
		}
		if (Jammer.bTimed)
		{
			Jammer.SecondsLeft -= StepSeconds;
			if (Jammer.SecondsLeft <= 0.f)
			{
				UE_LOG(LogMilSim, Log, TEXT("Stoergeraet aus: Laufzeit %s abgelaufen"), *Jammer.Operator.ToString());
				Jammers.RemoveAt(j);
			}
		}
	}
}
