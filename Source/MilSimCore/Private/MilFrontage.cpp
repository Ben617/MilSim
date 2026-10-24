#include "MilFrontage.h"
#include "MilGameplayTags.h"

namespace MilSim::Formation
{
	float FrontageCm(const FGameplayTag& Echelon, EMilFrontageTask Task)
	{
		if (!Echelon.IsValid())
		{
			return 0.f;
		}
		const FString Name = Echelon.ToString();
		const bool bDefend = Task == EMilFrontageTask::Defend;
		// Werte in Metern (unteres Drittel der Spanne), danach in cm
		float Meters = 0.f;
		if (Name.EndsWith(TEXT("Fireteam"))) { Meters = bDefend ? 60.f : 40.f; }		// unter der Gruppe
		else if (Name.EndsWith(TEXT("Squad"))) { Meters = bDefend ? 150.f : 80.f; }
		else if (Name.EndsWith(TEXT("Platoon"))) { Meters = bDefend ? 400.f : 250.f; }
		else if (Name.EndsWith(TEXT("Company"))) { Meters = bDefend ? 1200.f : 700.f; }
		else if (Name.EndsWith(TEXT("Battalion"))) { Meters = bDefend ? 4000.f : 2500.f; }
		else if (Name.EndsWith(TEXT("Brigade"))) { Meters = bDefend ? 12000.f : 7000.f; }
		else if (Name.EndsWith(TEXT("Division"))) { Meters = bDefend ? 40000.f : 25000.f; }
		return Meters * 100.f;
	}

	EMilFrontageTask FrontageTaskFor(const FGameplayTag& CommandType)
	{
		if (!CommandType.IsValid())
		{
			return EMilFrontageTask::Attack;
		}
		// Verteidigen, Halten, Sichern und Verzoegern stehen breiter; alles andere (Angriff, Marsch) enger
		return CommandType == MilSimTags::Command_Defend || CommandType == MilSimTags::Command_Hold
			|| CommandType == MilSimTags::Command_Secure || CommandType == MilSimTags::Command_Delay
			? EMilFrontageTask::Defend : EMilFrontageTask::Attack;
	}
}
