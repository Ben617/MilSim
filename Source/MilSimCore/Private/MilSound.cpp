#include "MilSound.h"

FMilSoundParams::FMilSoundParams()
{
	// PLATZHALTER-Werte (TO-M1): Hoerweiten grob nach Waffe; Budgets so, dass nah alles Wichtige einzeln klingt
	Classes.SetNum(static_cast<int32>(EMilSoundClass::Num));
	auto Set = [this](EMilSoundClass Class, float Range, float Full, int32 Voices, float BedWeight)
	{
		FMilSoundClassParams& P = Classes[static_cast<int32>(Class)];
		P.Range = Range;
		P.FullVolumeDistance = Full;
		P.Voices = Voices;
		P.BedWeight = BedWeight;
	};
	Set(EMilSoundClass::SmallArms, 150000.f, 2000.f, 12, 1.f);
	Set(EMilSoundClass::HeavyWeapons, 400000.f, 5000.f, 6, 1.5f);
	Set(EMilSoundClass::Impact, 30000.f, 1500.f, 8, 0.f);
	Set(EMilSoundClass::Explosion, 600000.f, 10000.f, 8, 2.f);
	Set(EMilSoundClass::Vehicle, 60000.f, 3000.f, 8, 0.f);
	Set(EMilSoundClass::Air, 300000.f, 10000.f, 4, 0.f);
	Set(EMilSoundClass::UI, 1.f, 1.f, 4, 0.f);
}

const FMilSoundClassParams& FMilSoundParams::For(EMilSoundClass Class) const
{
	static const FMilSoundClassParams Fallback;
	const int32 Index = static_cast<int32>(Class);
	return Classes.IsValidIndex(Index) ? Classes[Index] : Fallback;
}

namespace MilSim::Sound
{
	float TravelSeconds(float Distance, const FMilSoundParams& Params)
	{
		return Params.SpeedOfSound > 0.f ? FMath::Max(Distance, 0.f) / Params.SpeedOfSound : 0.f;
	}

	float Attenuation(float Distance, const FMilSoundClassParams& Class)
	{
		if (Distance >= Class.Range)
		{
			return 0.f;
		}
		if (Distance <= Class.FullVolumeDistance)
		{
			return 1.f;
		}
		// ~1/Abstand (wie im Freien), zum Rand der Hoerweite hin auf 0 auslaufend
		const float Inverse = Class.FullVolumeDistance / Distance;
		const float Edge = 1.f - (Distance - Class.FullVolumeDistance) / FMath::Max(Class.Range - Class.FullVolumeDistance, 1.f);
		return FMath::Clamp(Inverse * FMath::Sqrt(FMath::Max(Edge, 0.f)), 0.f, 1.f);
	}

	int32 SectorOf(const FVector& Listener, const FVector& Location, int32 Sectors)
	{
		const FVector2D Delta(Location.X - Listener.X, Location.Y - Listener.Y);
		if (Sectors <= 1 || Delta.IsNearlyZero())
		{
			return 0;
		}
		float Angle = FMath::Atan2(static_cast<float>(Delta.Y), static_cast<float>(Delta.X));	// -pi..pi
		if (Angle < 0.f)
		{
			Angle += 2.f * PI;
		}
		const float Width = 2.f * PI / Sectors;
		return FMath::Clamp(FMath::FloorToInt32((Angle + Width * 0.5f) / Width) % Sectors, 0, Sectors - 1);
	}

	void Select(TConstArrayView<FEvent> Events, const FVector& Listener, const FMilSoundParams& Params,
		TConstArrayView<int32> ActiveVoices, TArray<FVoice>& OutVoices, TArray<float>& OutBed)
	{
		OutVoices.Reset();
		const int32 Sectors = FMath::Max(Params.BedSectors, 1);
		OutBed.Init(0.f, Sectors);
		constexpr int32 NumClasses = static_cast<int32>(EMilSoundClass::Num);
		TArray<FVoice> ByClass[NumClasses];
		for (int32 e = 0; e < Events.Num(); ++e)
		{
			const FEvent& Event = Events[e];
			const int32 c = static_cast<int32>(Event.Class);
			if (c < 0 || c >= NumClasses)
			{
				continue;
			}
			// Oberflaeche: nicht raeumlich, volle Lautstaerke
			const float Volume = Event.Class == EMilSoundClass::UI ? 1.f
				: Attenuation(static_cast<float>(FVector::Dist(Listener, Event.Location)), Params.For(Event.Class)) * FMath::Max(Event.Strength, 0.f);
			if (Volume <= 0.001f)
			{
				continue;
			}
			ByClass[c].Add({ e, FMath::Min(Volume, 1.f) });
		}
		for (int32 c = 0; c < NumClasses; ++c)
		{
			TArray<FVoice>& List = ByClass[c];
			if (List.IsEmpty())
			{
				continue;
			}
			// lauteste zuerst (bei Gleichstand das fruehere Ereignis)
			List.Sort([](const FVoice& A, const FVoice& B) { return A.Volume != B.Volume ? A.Volume > B.Volume : A.Event < B.Event; });
			const FMilSoundClassParams& P = Params.For(static_cast<EMilSoundClass>(c));
			const int32 Active = ActiveVoices.IsValidIndex(c) ? ActiveVoices[c] : 0;
			const int32 Free = FMath::Max(P.Voices - Active, 0);
			for (int32 k = 0; k < List.Num(); ++k)
			{
				if (k < Free)
				{
					OutVoices.Add(List[k]);
				}
				else if (P.BedWeight > 0.f && static_cast<EMilSoundClass>(c) != EMilSoundClass::UI)
				{
					OutBed[SectorOf(Listener, Events[List[k].Event].Location, Sectors)] += List[k].Volume * P.BedWeight;
				}
			}
		}
	}

	void AdvanceBed(TArray<float>& InOutLevel, TConstArrayView<float> Added, float DeltaSeconds, const FMilSoundParams& Params)
	{
		const int32 Sectors = FMath::Max(Params.BedSectors, 1);
		if (InOutLevel.Num() != Sectors)
		{
			InOutLevel.Init(0.f, Sectors);
		}
		const float Decay = FMath::Pow(0.5f, FMath::Max(DeltaSeconds, 0.f) / FMath::Max(Params.BedHalfLife, 0.05f));
		for (int32 s = 0; s < Sectors; ++s)
		{
			// Beitraege dieses Takts als Rate je Sekunde; der Pegel ist ihr gleitendes Mittel (bei gleicher Rate = die Rate)
			const float Rate = (Added.IsValidIndex(s) ? Added[s] : 0.f) / FMath::Max(DeltaSeconds, 1e-3f);
			InOutLevel[s] = InOutLevel[s] * Decay + Rate * (1.f - Decay);
		}
	}

	float BedVolume(float Level, const FMilSoundParams& Params)
	{
		return FMath::Clamp(Level / FMath::Max(Params.BedFullLevel, 0.01f), 0.f, 1.f);
	}

	EMilSoundClass EngineClass(EMilEngineKind Kind)
	{
		return Kind == EMilEngineKind::Rotor || Kind == EMilEngineKind::Jet || Kind == EMilEngineKind::Drone ? EMilSoundClass::Air : EMilSoundClass::Vehicle;
	}

	float EnginePitch(float Load)
	{
		return 0.75f + 0.55f * FMath::Clamp(Load, 0.f, 1.f);
	}

	float EngineLevel(float Load)
	{
		return 0.45f + 0.55f * FMath::Clamp(Load, 0.f, 1.f);
	}

	void SelectEngines(TConstArrayView<FEngineSource> Sources, const FVector& Listener, const FMilSoundParams& Params,
		TArray<FEngineVoice>& OutVoices, TArray<FEngineGroup>& OutGroups)
	{
		OutVoices.Reset();
		OutGroups.Reset();
		struct FCandidate
		{
			int32 Source;
			float Volume;
		};
		TArray<FCandidate> ByClass[2];	// 0 = Vehicle, 1 = Air
		for (int32 k = 0; k < Sources.Num(); ++k)
		{
			const FEngineSource& Source = Sources[k];
			const EMilSoundClass Class = EngineClass(Source.Kind);
			const float Volume = Source.Strength * EngineLevel(Source.Load)
				* Attenuation(static_cast<float>(FVector::Dist(Listener, Source.Location)), Params.For(Class));
			if (Volume > 0.005f)
			{
				ByClass[Class == EMilSoundClass::Air ? 1 : 0].Add({ k, Volume });
			}
		}
		const int32 Kinds = static_cast<int32>(EMilEngineKind::Num);
		TArray<float> SumSq, SumW, SumPitch;
		TArray<FVector> SumLoc;
		TArray<int32> Count;
		SumSq.Init(0.f, Kinds);
		SumW.Init(0.f, Kinds);
		SumPitch.Init(0.f, Kinds);
		SumLoc.Init(FVector::ZeroVector, Kinds);
		Count.Init(0, Kinds);
		for (int32 c = 0; c < 2; ++c)
		{
			TArray<FCandidate>& List = ByClass[c];
			// stabil sortieren: gleich laute behalten ihre Reihenfolge (kein Springen der Schleifen)
			List.StableSort([](const FCandidate& A, const FCandidate& B) { return A.Volume > B.Volume; });
			const int32 Budget = Params.For(c == 1 ? EMilSoundClass::Air : EMilSoundClass::Vehicle).Voices;
			for (int32 n = 0; n < List.Num(); ++n)
			{
				const FEngineSource& Source = Sources[List[n].Source];
				if (n < Budget)
				{
					OutVoices.Add({ List[n].Source, FMath::Min(List[n].Volume, 1.f), EnginePitch(Source.Load) });
					continue;
				}
				const int32 K = static_cast<int32>(Source.Kind);
				const float V = List[n].Volume;
				SumSq[K] += V * V;
				SumW[K] += V;
				SumLoc[K] += Source.Location * V;
				SumPitch[K] += EnginePitch(Source.Load) * V;
				++Count[K];
			}
		}
		for (int32 K = 0; K < Kinds; ++K)
		{
			if (Count[K] > 0 && SumW[K] > 0.f)
			{
				FEngineGroup Group;
				Group.Kind = static_cast<EMilEngineKind>(K);
				Group.Location = SumLoc[K] / SumW[K];
				Group.Volume = FMath::Min(FMath::Sqrt(SumSq[K]), 1.f);
				Group.Pitch = SumPitch[K] / SumW[K];
				Group.Count = Count[K];
				OutGroups.Add(Group);
			}
		}
	}
}
