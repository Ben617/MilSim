#include "MilRoomFight.h"

namespace MilSim::RoomFight
{
	void Exchange(int32 Entering, int32 Defenders, const FMilRoomFightParams& Params, bool bStairs,
		float AttackerAccuracy, float DefenderAccuracy, FRandomStream& Random,
		TArray<FHit>& OutDefenderHits, TArray<FHit>& OutAttackerHits)
	{
		OutDefenderHits.Reset();
		OutAttackerHits.Reset();
		if (Entering <= 0 || Defenders <= 0)
		{
			return;
		}
		// Die Verteidiger schiessen zuerst, jeder auf einen der Eintretenden (reihum, damit die Treffer nicht
		// alle auf dem ersten landen). Im Treppenhaus zielt er auf einen Aufgang, den er kennt.
		const float DefenderChance = FMath::Clamp(Params.DefenderHitChance * DefenderAccuracy
			* (bStairs ? Params.StairDefenderFactor : 1.f), 0.f, 1.f);
		TArray<bool> Down;
		Down.Init(false, Entering);
		for (int32 d = 0; d < Defenders; ++d)
		{
			const int32 Victim = d % Entering;
			if (Random.FRand() < DefenderChance)
			{
				OutDefenderHits.Add({ d, Victim });
				Down[Victim] = true;
			}
		}
		// Erwiderung: nur wer nicht getroffen wurde
		const float AttackerChance = FMath::Clamp(Params.AttackerHitChance * AttackerAccuracy, 0.f, 1.f);
		for (int32 a = 0; a < Entering; ++a)
		{
			if (Down[a])
			{
				continue;
			}
			if (Random.FRand() < AttackerChance)
			{
				OutAttackerHits.Add({ a, a % Defenders });
			}
		}
	}
}
