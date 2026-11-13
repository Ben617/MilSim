#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilEffectSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilFxSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilSmokeSubsystem.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel FX (FX-M2 bis FX-M5): Die Ereignisse der Simulation kommen im Effektsystem an. Gefecht -> Muendungsfeuer
// und Einschlaege; Explosion -> Feuerball, Rauch, Truemmer statt Ring; zerstoertes Fahrzeug -> Brand; Nebelwolke ->
// Rauchballen statt Kugeln; brennendes Gebaeude -> Flammen statt Quader.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFxEventsTest, "MilSim.Game.Integration.FxEvents",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFxEventsTest::RunTest(const FString& Parameters)
{
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilFxSubsystem* Fx = World->GetSubsystem<UMilFxSubsystem>();
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		if (!TestNotNull(TEXT("Effektsystem"), Fx) || !TestTrue(TEXT("Effektkatalog geladen"), Fx->IsActive()))
		{
			return true;
		}
		using MilSim::Fx::FParticle;
		auto Count = [&](EMilFxLayer Layer) { return Fx->GetPool().NumIn(Layer); };
		const UMilFxCatalog* Catalog = Fx->GetCatalog();
		TestNotNull(TEXT("Muendungsfeuer Gewehr"), Catalog->FindEffect(Catalog->FindWeapon(FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Rifle"))).Muzzle));
		TestNotNull(TEXT("Einschlag Strasse"), Catalog->FindEffect(Catalog->FindImpact(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road")))));
		TestTrue(TEXT("Rueckfall fuer unbekannte Waffenklasse"), !Catalog->FindWeapon(FGameplayTag()).Muzzle.IsNone());

		// ---- Gefecht: zwei Trupps auf 60 m
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilOrgTemplate* Fireteam = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Fireteam.DA_Org_Fireteam"));
		if (!TestNotNull(TEXT("Trupp"), Fireteam))
		{
			return true;
		}
		Orgs->SpawnFromTemplate(*Fireteam, Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, 6000.f, 0.f)), 200.f);
		Orgs->SpawnFromTemplate(*Fireteam, Red, FTransform(FRotator(0.f, 180.f, 0.f), FVector(3000.f, 6000.f, 0.f)), 200.f);
		const int32 PlayedBefore = Fx->NumPlayed();
		int32 MaxAdditive = 0, MaxTranslucent = 0;
		for (int32 k = 0; k < 300; ++k)
		{
			Simulation->RunStepsImmediately(1);
			MaxAdditive = FMath::Max(MaxAdditive, Count(EMilFxLayer::Additive));
			MaxTranslucent = FMath::Max(MaxTranslucent, Count(EMilFxLayer::Translucent));
			Fx->Advance(0.05f);
		}
		AddInfo(FString::Printf(TEXT("Gefecht: %d Effekte, hoechstens %d leuchtende und %d deckende Teilchen"),
			Fx->NumPlayed() - PlayedBefore, MaxAdditive, MaxTranslucent));
		TestTrue(TEXT("Gefecht erzeugt Effekte"), Fx->NumPlayed() - PlayedBefore > 10);
		TestTrue(TEXT("Muendungsfeuer (leuchtend)"), MaxAdditive > 0);
		TestTrue(TEXT("Rauch bzw. Staub (deckend)"), MaxTranslucent > 0);

		// ---- Explosion: Feuerball, Rauch, Truemmer - kein Ring mehr
		Fx->Advance(30.f);	// Pool leeren
		Combat->DetonateAt(FVector(0.f, -6000.f, 0.f), 300.f, 300.f, 1500.f, FGameplayTag());
		TestTrue(TEXT("Explosion: Feuerball"), Count(EMilFxLayer::Additive) > 0);
		TestTrue(TEXT("Explosion: Rauch und Staub"), Count(EMilFxLayer::Translucent) > 0);
		TestTrue(TEXT("Explosion: Truemmer"), Count(EMilFxLayer::Debris) > 0);
		int32 Rings = 0;
		for (TActorIterator<AMilExplosionRingActor> It(World); It; ++It) { ++Rings; }
		TestEqual(TEXT("kein Platzhalter-Ring"), Rings, 0);

		// ---- Nebelwolke: Rauchballen
		Fx->Advance(30.f);
		UMilSmokeSubsystem* Smoke = World->GetSubsystem<UMilSmokeSubsystem>();
		Smoke->AddCloud(FVector(-6000.f, -6000.f, 0.f), 1200.f);
		for (int32 k = 0; k < 40; ++k) { Smoke->SimulateStep(0.1f); }
		Fx->EmitContinuous(0.25f);
		TestTrue(TEXT("Nebelwolke als Rauch"), Count(EMilFxLayer::Translucent) > 0);

		// ---- Brennendes Haus: Flammen
		Fx->Advance(30.f);
		const UMilStructureDefinition* House = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Building_House.DA_Building_House"));
		if (TestNotNull(TEXT("Haus"), House))
		{
			const FTransform Transform(FRotator::ZeroRotator, FVector(6000.f, -6000.f, House->GetTotalHeight() * 0.5f));
			AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
			Actor->Definition = House;
			Actor->FinishSpawning(Transform);
			TestTrue(TEXT("Brand gelegt"), Engineering->Ignite(Actor->GetStructureIndex(), 0.6f));
			Fx->Advance(30.f);
			Fx->EmitContinuous(0.25f);
			TestTrue(TEXT("Gebaeudebrand: Flammen"), Count(EMilFxLayer::Additive) > 0);
		}

		// ---- Zerstoertes Fahrzeug: Verpuffung, dann Brand
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		const UMilOrgTemplate* SquadMot = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (TestNotNull(TEXT("Mot. Gruppe"), SquadMot))
		{
			Fx->EmitContinuous(0.25f);	// erster Blick auf die Fahrzeuge
			const FMilOrgId Mot = Orgs->SpawnFromTemplate(*SquadMot, Blue, FTransform(FVector(-6000.f, 3000.f, 0.f)), 250.f);
			Simulation->RunStepsImmediately(2);
			const FMilVehicleId Jeep = Orgs->GetModel().FindOrg(Mot)->Vehicles[0];
			Combat->ApplyVehicleHit(Vehicles->GetStore().IndexOf(Jeep), 1.0e6f, 1.0e6f, Red);
			TestTrue(TEXT("Fahrzeug zerstoert"), Vehicles->GetStore().GetStates()[Vehicles->GetStore().IndexOf(Jeep)].bDestroyed);
			Fx->Advance(30.f);
			Fx->EmitContinuous(0.25f);
			TestTrue(TEXT("Wrack verfolgt"), Fx->NumTrackedWrecks() > 0);
			TestTrue(TEXT("Wrack brennt"), Count(EMilFxLayer::Additive) > 0);
		}

		// ---- Budget: volle Saetze nehmen nichts mehr auf, Rest wird gezaehlt
		Fx->Advance(30.f);
		for (int32 k = 0; k < 2000; ++k)
		{
			Fx->Play(TEXT("Explosion.Ground"), FVector(0.f, 0.f, 0.f), FVector::UpVector, 3.f);
		}
		TestTrue(TEXT("Budget haelt"), Count(EMilFxLayer::Translucent) <= Catalog->MaxParticles);
		TestTrue(TEXT("Ueberschuss verworfen"), Fx->GetPool().NumDropped() > 0);
		Fx->Advance(30.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
