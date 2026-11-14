#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilSound.h"
#include "MilSoundSubsystem.h"
#include "MilAudioSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "Engine/GameInstance.h"
#include "MilTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

// TO-M1: Auswahl als reine Funktion - Schalllaufzeit, Abstandsdaempfung, Richtung, Stimmenbudget je Klasse mit
// Zusammenfassung ins Bett, schon klingende Stimmen, Oberflaeche nie im Bett, Bett-Pegel klingt ab
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSoundSelectTest, "MilSim.Core.Sound.Select",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSoundSelectTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Sound;
	using FSoundEvent = MilSim::Sound::FEvent;
	const FMilSoundParams Params;
	TestEqual(TEXT("1 s fuer 343 m"), TravelSeconds(34300.f, Params), 1.f, 0.001f);
	TestEqual(TEXT("2 km: knapp 6 s"), TravelSeconds(200000.f, Params), 5.83f, 0.01f);
	const FMilSoundClassParams& Rifle = Params.For(EMilSoundClass::SmallArms);
	TestEqual(TEXT("nah voll"), Attenuation(1000.f, Rifle), 1.f);
	TestTrue(TEXT("faellt mit dem Abstand"), Attenuation(10000.f, Rifle) < Attenuation(5000.f, Rifle) && Attenuation(5000.f, Rifle) < 1.f);
	TestEqual(TEXT("ausser Hoerweite still"), Attenuation(Rifle.Range + 1.f, Rifle), 0.f);
	TestEqual(TEXT("Richtung +X"), SectorOf(FVector::ZeroVector, FVector(1000.f, 0.f, 0.f), 8), 0);
	TestEqual(TEXT("Richtung +Y"), SectorOf(FVector::ZeroVector, FVector(0.f, 1000.f, 0.f), 8), 2);
	TestEqual(TEXT("Richtung -X"), SectorOf(FVector::ZeroVector, FVector(-1000.f, 0.f, 0.f), 8), 4);

	// 30 Gewehrschuesse 50 m vor dem Hoerer, eine Explosion 1 km entfernt, ein Klick
	TArray<FSoundEvent> Events;
	for (int32 k = 0; k < 30; ++k)
	{
		Events.Add(FSoundEvent{ EMilSoundClass::SmallArms, FVector(5000.f, k * 10.f, 0.f), 0.5f, TEXT("Rifle") });
	}
	Events.Add(FSoundEvent{ EMilSoundClass::Explosion, FVector(0.f, -100000.f, 0.f), 1.5f, TEXT("ExplosionLarge") });
	Events.Add(FSoundEvent{ EMilSoundClass::UI, FVector::ZeroVector, 1.f, TEXT("Click") });
	TArray<FVoice> Voices;
	TArray<float> Bed;
	Select(Events, FVector::ZeroVector, Params, {}, Voices, Bed);
	int32 Rifles = 0, Explosions = 0, Clicks = 0;
	for (const FVoice& V : Voices)
	{
		const EMilSoundClass C = Events[V.Event].Class;
		Rifles += C == EMilSoundClass::SmallArms ? 1 : 0;
		Explosions += C == EMilSoundClass::Explosion ? 1 : 0;
		Clicks += C == EMilSoundClass::UI ? 1 : 0;
	}
	TestEqual(TEXT("Gewehre: Stimmenbudget (12)"), Rifles, Rifle.Voices);
	TestEqual(TEXT("die ferne Explosion klingt"), Explosions, 1);
	TestEqual(TEXT("der Klick klingt"), Clicks, 1);
	TestTrue(TEXT("der Rest der Schuesse ins Bett vorn (+X)"), Bed.IsValidIndex(0) && Bed[0] > 0.f);
	float Elsewhere = 0.f;
	for (int32 s = 1; s < Bed.Num(); ++s) { Elsewhere += Bed[s]; }
	TestEqual(TEXT("sonst nichts im Bett (Explosion gespielt, Klick nie)"), Elsewhere, 0.f);
	// schon klingende Stimmen zaehlen gegen das Budget
	TArray<int32> ActiveVoices;
	ActiveVoices.Init(0, static_cast<int32>(EMilSoundClass::Num));
	ActiveVoices[static_cast<int32>(EMilSoundClass::SmallArms)] = 10;
	Select(Events, FVector::ZeroVector, Params, ActiveVoices, Voices, Bed);
	Rifles = 0;
	for (const FVoice& V : Voices) { Rifles += Events[V.Event].Class == EMilSoundClass::SmallArms ? 1 : 0; }
	TestEqual(TEXT("mit 10 klingenden nur noch 2 neue"), Rifles, 2);

	// Bett: gleiche Rate -> Pegel naehert sich der Rate; ohne Ereignisse klingt er ab
	TArray<float> Level;
	TArray<float> Added;
	Added.Init(0.f, Params.BedSectors);
	Added[0] = 0.5f;	// je Takt (0,05 s) -> 10 je Sekunde
	for (int32 k = 0; k < 400; ++k) { AdvanceBed(Level, Added, 0.05f, Params); }
	TestEqual(TEXT("Bett-Pegel = Rate"), Level[0], 10.f, 0.2f);
	TestEqual(TEXT("voll laut"), BedVolume(Level[0], Params), 1.f);
	Added[0] = 0.f;
	for (int32 k = 0; k < 30; ++k) { AdvanceBed(Level, Added, 0.05f, Params); }
	TestEqual(TEXT("nach einer Halbwertszeit (1,5 s) halb"), Level[0], 5.f, 0.3f);
	return true;
}

// TO-M1 im Spiel: Ereignisse aus dem Kampfsystem (Explosion) und direkt gemeldete Schuesse laufen durch Schalllaufzeit

// TO-M4: Motoren - Budget je Klasse (Vehicle 8, Air 4), Rest je Art als Gruppe, Last hebt Tonhoehe und Lautstaerke
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSoundEnginesTest, "MilSim.Core.Sound.Engines",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSoundEnginesTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Sound;
	const FMilSoundParams Params;
	TestTrue(TEXT("Vollgas hoeher und lauter"), EnginePitch(1.f) > EnginePitch(0.f) && EngineLevel(1.f) > EngineLevel(0.f));
	TestEqual(TEXT("Rotor ist Luft"), EngineClass(EMilEngineKind::Rotor), EMilSoundClass::Air);
	TestEqual(TEXT("Kette ist Fahrzeug"), EngineClass(EMilEngineKind::Tracked), EMilSoundClass::Vehicle);
	TArray<FEngineSource> Sources;
	// 20 Panzer in 50..240 m, 3 Radfahrzeuge in 300 m, 6 Hubschrauber in 1 km, einer ausser Hoerweite
	for (int32 k = 0; k < 20; ++k)
	{
		Sources.Add({ static_cast<uint32>(k + 1), EMilEngineKind::Tracked, FVector(5000.f + k * 1000.f, 0.f, 0.f), 0.5f, 1.f });
	}
	for (int32 k = 0; k < 3; ++k)
	{
		Sources.Add({ static_cast<uint32>(100 + k), EMilEngineKind::Wheeled, FVector(0.f, 30000.f + k * 100.f, 0.f), 0.8f, 0.7f });
	}
	for (int32 k = 0; k < 6; ++k)
	{
		Sources.Add({ static_cast<uint32>(200 + k), EMilEngineKind::Rotor, FVector(-100000.f, k * 1000.f, 5000.f), 0.7f, 1.2f });
	}
	Sources.Add({ 999u, EMilEngineKind::Tracked, FVector(900000.f, 0.f, 0.f), 1.f, 1.f });
	TArray<FEngineVoice> Voices;
	TArray<FEngineGroup> Groups;
	SelectEngines(Sources, FVector::ZeroVector, Params, Voices, Groups);
	int32 Ground = 0, Air = 0;
	for (const FEngineVoice& V : Voices)
	{
		(EngineClass(Sources[V.Source].Kind) == EMilSoundClass::Air ? Air : Ground)++;
	}
	TestEqual(TEXT("Bodenmotoren: Budget 8"), Ground, Params.For(EMilSoundClass::Vehicle).Voices);
	TestEqual(TEXT("Luft: Budget 4"), Air, Params.For(EMilSoundClass::Air).Voices);
	TestEqual(TEXT("naechster Panzer klingt einzeln"), Sources[Voices[0].Source].Id, 1u);
	int32 Grouped = 0;
	for (const FEngineGroup& G : Groups)
	{
		Grouped += G.Count;
		TestTrue(TEXT("Gruppe hoerbar und begrenzt"), G.Volume > 0.f && G.Volume <= 1.f);
	}
	TestEqual(TEXT("Rest gruppiert, Unhoerbares faellt weg"), Voices.Num() + Grouped, Sources.Num() - 1);
	const FEngineGroup* Rotors = Groups.FindByPredicate([](const FEngineGroup& G) { return G.Kind == EMilEngineKind::Rotor; });
	TestTrue(TEXT("zwei Hubschrauber als Gruppe"), Rotors && Rotors->Count == 2 && Rotors->Location.X < -90000.f);
	return true;
}

// und Auswahl; ohne Tongeraet zaehlt das Tonsystem nur mit
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSoundSubsystemTest, "MilSim.Game.Integration.Sound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSoundSubsystemTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilSoundSubsystem* Sound = World ? World->GetSubsystem<UMilSoundSubsystem>() : nullptr;
		UMilCombatSubsystem* Combat = World ? World->GetSubsystem<UMilCombatSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Sound || !Combat || !Simulation)
		{
			return false;
		}
		Sound->SetListenerOverride(FVector::ZeroVector);
		Sound->ResetStats();
		// Explosion 1,7 km entfernt: erst nach ~5 s Schalllaufzeit faellig
		Combat->DetonateAt(FVector(170000.f, 0.f, 0.f), 300.f, 300.f, 1200.f, FGameplayTag());
		TestEqual(TEXT("gemeldet und eingereiht"), Sound->NumPending(), 1);
		auto Run = [&](float Seconds)
		{
			const int32 Steps = FMath::CeilToInt32(Seconds / Simulation->GetClock().GetStepSeconds());
			for (int32 k = 0; k < Steps; ++k)
			{
				Simulation->RunStepsImmediately(1);
				Sound->Process(Simulation->GetClock().GetStepSeconds());
			}
		};
		Run(3.f);
		TestEqual(TEXT("nach 3 s noch unterwegs"), Sound->GetStats().Played[static_cast<int32>(EMilSoundClass::Explosion)], 0);
		Run(3.f);
		TestEqual(TEXT("nach 6 s gehoert"), Sound->GetStats().Played[static_cast<int32>(EMilSoundClass::Explosion)], 1);
		// 40 Gewehrschuesse 30 m entfernt in einem Takt: 12 einzeln, der Rest ins Bett
		for (int32 k = 0; k < 40; ++k)
		{
			Sound->Report({ EMilSoundClass::SmallArms, FVector(3000.f, k * 20.f, 0.f), 0.5f, TEXT("MilSim.WeaponClass.Rifle") });
		}
		Run(0.2f);
		TestEqual(TEXT("Stimmenbudget Handwaffen"), Sound->GetStats().Played[static_cast<int32>(EMilSoundClass::SmallArms)],
			Sound->GetParams().For(EMilSoundClass::SmallArms).Voices);
		TestTrue(FString::Printf(TEXT("Rest im Bett (%d)"), Sound->GetStats().Bedded), Sound->GetStats().Bedded >= 20);
		TestTrue(TEXT("Bett vorn hat Pegel"), Sound->GetBedLevels().IsValidIndex(0) && Sound->GetBedLevels()[0] > 0.f);
		// ausser Hoerweite: gar nicht eingereiht
		const int32 Before = Sound->GetStats().Inaudible;
		Sound->Report({ EMilSoundClass::SmallArms, FVector(900000.f, 0.f, 0.f), 0.5f, TEXT("MilSim.WeaponClass.Rifle") });
		TestEqual(TEXT("9 km: unhoerbar"), Sound->GetStats().Inaudible, Before + 1);
		// TO-M3: Oberflaechenton aus - entfaellt und wird gezaehlt, der Gefechtston bleibt unberuehrt
		UMilAudioSubsystem* Audio = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UMilAudioSubsystem>() : nullptr;
		if (TestNotNull(TEXT("Mischung vorhanden"), Audio))
		{
			Run(5.f);	// Stimmen des Gewehrtests auslaufen lassen
			const FMilAudioLevels Saved = Audio->GetLevels();
			FMilAudioLevels Off = Saved;
			Off.bUISounds = false;
			Audio->SetLevels(Off);
			const int32 UIBefore = Sound->GetStats().Played[static_cast<int32>(EMilSoundClass::UI)];
			const int32 ArmsBefore = Sound->GetStats().Played[static_cast<int32>(EMilSoundClass::SmallArms)];
			const int32 Suppressed = Sound->GetStats().UISuppressed;
			Sound->PlayUI(EMilUISound::Click);
			Sound->Report({ EMilSoundClass::SmallArms, FVector(3000.f, 0.f, 0.f), 0.5f, TEXT("MilSim.WeaponClass.Rifle") });
			Run(1.f);
			TestEqual(TEXT("Oberflaeche aus: entfallen"), Sound->GetStats().UISuppressed, Suppressed + 1);
			TestEqual(TEXT("Oberflaeche aus: nichts gespielt"), Sound->GetStats().Played[static_cast<int32>(EMilSoundClass::UI)], UIBefore);
			TestEqual(TEXT("Gefechtston unveraendert"), Sound->GetStats().Played[static_cast<int32>(EMilSoundClass::SmallArms)], ArmsBefore + 1);
			Audio->SetLevels(Saved);
			Sound->PlayUI(EMilUISound::Select);
			Run(0.1f);
			TestEqual(TEXT("Oberflaeche an: gespielt"), Sound->GetStats().Played[static_cast<int32>(EMilSoundClass::UI)], UIBefore + 1);
		}
		// TO-M4: 12 fahrende Panzer 50..160 m entfernt: 8 einzeln, 4 als Gruppe; stehende schweigen
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		const UMilVehicleDefinition* TankDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Tank.DA_Vehicle_Tank"));
		if (TestTrue(TEXT("Panzer"), Vehicles && TankDef))
		{
			const FVector Origin(-250000.f, 250000.f, 0.f);
			Sound->SetListenerOverride(Origin);
			TArray<FMilVehicleId> Tanks;
			for (int32 k = 0; k < 13; ++k)
			{
				FMilVehicleSpawnParams Spawn;
				Spawn.Location = Origin + FVector(5000.f + k * 1000.f, 0.f, 0.f);
				Tanks.Add(Vehicles->CreateVehicle(*TankDef, Spawn));
			}
			FMilVehicleStore& Store = Vehicles->GetStoreMutable();
			for (int32 k = 0; k < 12; ++k)	// der letzte steht
			{
				const int32 Index = Store.IndexOf(Tanks[k]);
				if (Index != INDEX_NONE)
				{
					Store.GetMotionsMutable()[Index].Speed = 800.f;
				}
			}
			Sound->RefreshEngines();
			const UMilSoundSubsystem::FStats& S = Sound->GetStats();
			TestTrue(FString::Printf(TEXT("Motoren gefunden (%d)"), S.EngineSources), S.EngineSources >= 12);
			TestEqual(TEXT("Motoren einzeln"), S.EngineVoices, Sound->GetParams().For(EMilSoundClass::Vehicle).Voices);
			TestEqual(TEXT("Rest als Gruppe"), S.EngineVoices + S.EngineGrouped, S.EngineSources);
			for (const FMilVehicleId Tank : Tanks)
			{
				Vehicles->RemoveVehicle(Tank);
			}
			Sound->RefreshEngines();
			Sound->SetListenerOverride(FVector::ZeroVector);
		}
		Sound->ClearListenerOverride();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
