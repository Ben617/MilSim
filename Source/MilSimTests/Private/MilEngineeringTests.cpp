#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilCover.h"
#include "MilCoverSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilNavigationUtils.h"
#include "NavigationSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel Pioniere, ENG-M1: Schutz je Bedrohung, Grundriss, Plaetze, anteiliger Schutz im Bau
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilStructureCoreTest, "MilSim.Core.Engineering.Structure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilStructureCoreTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Structure;
	TestTrue(TEXT("Moerser -> Steilfeuer"), ThreatFor(FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Mortar")), true) == EMilStructureThreat::Indirect);
	TestTrue(TEXT("Sprengladung -> Panzerabwehr"), ThreatFor(FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Explosive")), true) == EMilStructureThreat::AntiTank);
	TestTrue(TEXT("Handgranate -> Splitter"), ThreatFor(FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Grenade")), true) == EMilStructureThreat::Fragment);
	TestTrue(TEXT("Gewehr -> Gewehr"), ThreatFor(FGameplayTag(), false) == EMilStructureThreat::Rifle);

	const FVector Center(1000.f, 0.f, 0.f);
	TestTrue(TEXT("Punkt im Grundriss"), Contains(Center, 0.f, FVector2D(100.f, 500.f), FVector(1050.f, 400.f, 0.f)));
	TestFalse(TEXT("Punkt ausserhalb"), Contains(Center, 0.f, FVector2D(100.f, 500.f), FVector(1200.f, 0.f, 0.f)));
	TestTrue(TEXT("Gedreht: 90 Grad"), Contains(Center, 90.f, FVector2D(100.f, 500.f), FVector(1400.f, 50.f, 0.f)));
	FMilStructureSlot Slot;
	Slot.Offset = FVector2D(0.f, 200.f);
	TestTrue(TEXT("Platz gedreht"), SlotLocation(Center, 90.f, Slot).Equals(FVector(800.f, 0.f, 0.f), 0.1f));

	UMilStructureDefinition* Trench = NewObject<UMilStructureDefinition>();
	Trench->Protection.Indirect = 0.3f;
	Trench->UsableFraction = 0.5f;
	TestEqual(TEXT("Fertig: voller Schutz"), DamageFactor(*Trench, EMilStructureThreat::Indirect, 1.f), 0.3f, 0.001f);
	TestEqual(TEXT("Halb gebaut: halber Schutz"), DamageFactor(*Trench, EMilStructureThreat::Indirect, 0.5f), 0.65f, 0.001f);
	TestEqual(TEXT("Unter der Nutzungsgrenze: kein Schutz"), DamageFactor(*Trench, EMilStructureThreat::Indirect, 0.3f), 1.f, 0.001f);
	TestEqual(TEXT("Gewehr ungeschuetzt (Standard 1)"), DamageFactor(*Trench, EMilStructureThreat::Rifle, 1.f), 1.f, 0.001f);
	return true;
}

// ENG-M1: Gruppe im Graben ueberlebt Moerserfeuer deutlich besser als eine Gruppe im offenen Gelaende (gleiche Entfernung)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchIntegrationTest, "MilSim.Game.Integration.Trench",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		// Graben (Testdefinition): 3 m x 12 m, Schutz gegen Steilfeuer/Splitter 0,3
		UMilStructureDefinition* Trench = NewObject<UMilStructureDefinition>();
		Trench->DisplayName = FText::FromString(TEXT("Testgraben"));
		Trench->HalfExtent = FVector2D(150.f, 600.f);
		Trench->Height = 40.f;
		Trench->Protection.Rifle = 0.2f;
		Trench->Protection.Fragment = 0.3f;
		Trench->Protection.Indirect = 0.3f;
		Trench->DirectHitRadius = 50.f; // Volltreffer selten (stabiler Vergleich)
		Trench->MaxHealth = 800.f;
		Trench->StructureDamage.Indirect = 0.1f; // Feldbefestigung: Steilfeuer beschaedigt kaum (ENG-M3)
		for (int32 k = 0; k < 4; ++k)
		{
			FMilStructureSlot& Slot = Trench->Slots.AddDefaulted_GetRef();
			Slot.Offset = FVector2D(0.f, -450.f + 300.f * k);
		}
		const FVector TrenchCenter(6000.f, -3000.f, 0.f), OpenCenter(6000.f, 3000.f, 0.f);
		const int32 StructureIndex = Engineering->RegisterStructure(*Trench, TrenchCenter, 0.f, Red);
		TestTrue(TEXT("Bauwerk angemeldet"), Engineering->GetStructures().IsValidIndex(StructureIndex));

		// Zwei rote Gruppen zu je 8 Soldaten (zaeh), eine im Graben, eine offen; gleiche Entfernung zum Moerser
		TArray<FMilUnitId> RedUnits;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { if (Identity.Faction == Red) { RedUnits.Add(Identity.Id); } }
		if (!TestTrue(TEXT("Mindestens 8 rote Soldaten"), RedUnits.Num() >= 8))
		{
			return true;
		}
		TArray<FMilUnitId> InTrench, InOpen;
		Formations->SetDetached(RedUnits, true);
		for (int32 k = 0; k < 8; ++k)
		{
			const bool bTrench = k < 4;
			(bTrench ? InTrench : InOpen).Add(RedUnits[k]);
			const FVector Base = bTrench ? TrenchCenter : OpenCenter;
			FMilUnitTransform* T = Store.FindTransformMutable(RedUnits[k]);
			T->Location = FVector(Base.X, Base.Y - 450.f + 300.f * (k % 4), T->Location.Z);
			Store.FindPathMutable(RedUnits[k])->Reset();
			Store.FindHealthMutable(RedUnits[k])->Health = Store.FindHealthMutable(RedUnits[k])->MaxHealth = 100000.f;
		}
		for (int32 k = 8; k < RedUnits.Num(); ++k)
		{
			Store.FindTransformMutable(RedUnits[k])->Location = FVector(-9000.f, 9000.f + 200.f * k, 0.f);
		}
		Store.CapturePreviousTransforms();
		Simulation->RunStepsImmediately(12);
		int32 Occupied = 0;
		for (const FMilUnitId U : InTrench) { Occupied += Engineering->GetStructureOfUnit(Store.IndexOf(U)) == StructureIndex ? 1 : 0; }
		TestEqual(TEXT("Vier Soldaten in Stellung"), Occupied, 4);
		TestEqual(TEXT("Offene Gruppe nicht in Stellung"), Engineering->GetStructureOfUnit(Store.IndexOf(InOpen[0])), INDEX_NONE);
		const FVector SlotWorld = MilSim::Structure::SlotLocation(TrenchCenter, 0.f, Trench->Slots[0]);
		TestTrue(TEXT("Plaetze als Deckungspunkte"), World->GetSubsystem<UMilCoverSubsystem>()->GetCoverPoints().ContainsByPredicate(
			[&](const FMilCoverPoint& P) { return FVector::Dist2D(P.Location, SlotWorld) < 10.f; }));

		// Blauer Moersertrupp; je ein Feuerauftrag mit 12 Schuss auf beide Gruppen (offen zuerst)
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamMortar.DA_Org_TeamMortar"));
		if (!TestNotNull(TEXT("Moersertrupp"), Template))
		{
			return true;
		}
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-12000.f, 0.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> TeamUnits;
		Orgs->GetModel().CollectUnitsRecursive(Team, TeamUnits);
		// Alle halten das Feuer (nur das Steilfeuer wirkt; sonst schiessen die zaehen roten Soldaten den Moersertrupp ab)
		for (FMilUnitCombat& UnitCombat : Store.GetCombatMutable())
		{
			UnitCombat.ROE = MilSimTags::ROE_HoldFire;
			UnitCombat.Target = FMilUnitId();
		}
		MilTest::SetCombatEnabled(true);
		auto Health = [&](const TArray<FMilUnitId>& Group) { float Sum = 0.f; for (const FMilUnitId U : Group) { Sum += Store.FindHealth(U)->Health; } return Sum; };
		auto FireOn = [&](const FVector& Target)
		{
			const float Before = Health(InTrench) + Health(InOpen);
			for (const FMilUnitId U : TeamUnits)
			{
				const FMilUnitSecondary* S = Store.FindSecondary(U);
				if (S && S->Weapon)
				{
					AddInfo(FString::Printf(TEXT("Moerser %s: Bestand %d, Auftrag %d, handlungsfaehig %d, Ort %s"), *U.ToString(), S->Ammo,
						S->Mission.RoundsLeft, Store.CanAct(U) ? 1 : 0, *Store.FindTransform(U)->Location.ToCompactString()));
				}
			}
			TestFalse(TEXT("Feuerauftrag angenommen"), Combat->RequestFireMission(Blue, TeamUnits, Target, 12).IsEmpty());
			Simulation->RunStepsImmediately(1400); // Aufbau 15 s + 12 Schuss
			return Before;
		};
		const float OpenBefore = Health(InOpen);
		FireOn(OpenCenter);
		const float OpenLoss = OpenBefore - Health(InOpen);
		const float TrenchBefore = Health(InTrench);
		FireOn(TrenchCenter);
		const float TrenchLoss = TrenchBefore - Health(InTrench);
		AddInfo(FString::Printf(TEXT("Schaden offen %.0f, im Graben %.0f"), OpenLoss, TrenchLoss));
		TestTrue(TEXT("Offene Gruppe getroffen"), OpenLoss > 0.f);
		TestTrue(FString::Printf(TEXT("Graben schuetzt deutlich (%.0f < 0,6 x %.0f)"), TrenchLoss, OpenLoss), TrenchLoss < 0.6f * OpenLoss);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ENG-M2: Pioniertrupp baut einen Graben (nur Pioniere, schneller), eine Gruppe ein Schuetzenloch (jeder); danach Schutz
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBuildIntegrationTest, "MilSim.Game.Integration.Build",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBuildIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const UMilStructureDefinition* TrenchDef = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Trench")));
		const UMilStructureDefinition* FoxholeDef = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Foxhole")));
		if (!TestNotNull(TEXT("Graben-Definition"), TrenchDef) || !TestNotNull(TEXT("Schuetzenloch-Definition"), FoxholeDef))
		{
			return true;
		}
		// Gruppe aus dem Zug (ohne Pioniere): darf kein Graben bauen, aber ein Schuetzenloch
		FMilOrgId Platoon;
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs()) { if (Orgs->GetModel().FindOrg(Root)->Faction == Blue) { Platoon = Root; } }
		TArray<FMilUnitId> Squad;
		Orgs->GetModel().CollectUnitsRecursive(Orgs->GetModel().FindOrg(Platoon)->Children[0], Squad);
		TestFalse(TEXT("Gruppe ohne Pioniere: kein Graben"), Engineering->CanBuild(Squad, *TrenchDef));
		TestTrue(TEXT("Gruppe: Schuetzenloch"), Engineering->CanBuild(Squad, *FoxholeDef));
		// Pioniertrupp
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamPioneer.DA_Org_TeamPioneer"));
		if (!TestNotNull(TEXT("Pioniertrupp"), Template))
		{
			return true;
		}
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, 5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Pioneers;
		Orgs->GetModel().CollectUnitsRecursive(Team, Pioneers);
		TestTrue(TEXT("Pioniertrupp darf Graben bauen"), Engineering->CanBuild(Pioneers, *TrenchDef));

		auto Build = [&](const TArray<FMilUnitId>& Builders, const FGameplayTag& Type, const FVector& Where)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_Build;
			Request.ParameterTag = Type;
			Request.Units = Builders;
			Request.TargetLocation = Where;
			TestTrue(FString::Printf(TEXT("Bauen %s angenommen"), *Type.ToString()), Commands->SubmitRequest(Request).IsAccepted());
		};
		const int32 Before = Engineering->GetStructures().Num();
		Build(Pioneers, TrenchDef->StructureType, FVector(-1000.f, 6000.f, 0.f));
		Build(Squad, FoxholeDef->StructureType, FVector(2000.f, -3000.f, 0.f));
		Simulation->RunStepsImmediately(1);
		if (!TestEqual(TEXT("Zwei Baustellen"), Engineering->GetStructures().Num(), Before + 2))
		{
			return true;
		}
		const int32 TrenchIndex = Before, FoxholeIndex = Before + 1;
		TestTrue(TEXT("Graben im Bau (Fortschritt 0)"), Engineering->IsUnderConstruction(TrenchIndex) && Engineering->GetStructures()[TrenchIndex].BuildProgress < 0.01f);

		// Anzeige des Baufortschritts (2026-11-05): GetBuildSites ist die Abschrift, aus der das HUD
		// seine Leiste zeichnet. Geprueft wird, dass sie den Simulationsstand wiedergibt - und dass sie
		// nach fremder Fraktion filtert, damit die Leiste nichts verraet.
		TArray<FMilBuildSite> Sites;
		Engineering->GetBuildSites(Sites, Blue);
		TestEqual(TEXT("zwei eigene Baustellen in der Anzeige"), Sites.Num(), 2);
		for (const FMilBuildSite& Site : Sites)
		{
			TestTrue(TEXT("Baustelle zeigt auf ein Bauwerk"), Site.Structure == TrenchIndex || Site.Structure == FoxholeIndex);
			TestTrue(TEXT("Fortschritt noch bei 0"), Site.Progress < 0.01f);
			TestTrue(TEXT("Arbeiter zugeteilt"), Site.Workers > 0);
			TestFalse(TEXT("Name nicht leer"), Site.DisplayName.IsEmpty());
		}
		Engineering->GetBuildSites(Sites, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red")));
		TestEqual(TEXT("fremde Fraktion sieht keine Baustelle"), Sites.Num(), 0);
		Engineering->GetBuildSites(Sites);
		TestEqual(TEXT("ohne Filter beide Baustellen"), Sites.Num(), 2);

		int32 Steps = 0, FoxholeDone = -1;
		bool bSawWorkersOnSite = false, bSawProgress = false;
		for (; Steps < 4000 && (Engineering->IsUnderConstruction(TrenchIndex) || Engineering->IsUnderConstruction(FoxholeIndex)); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
			if (FoxholeDone < 0 && !Engineering->IsUnderConstruction(FoxholeIndex))
			{
				FoxholeDone = Steps;
			}
			// Waehrend des Bauens muss die Anzeige mitlaufen: irgendwann stehen Arbeiter am Bauwerk
			// (anfangs laufen sie noch hin) und irgendwann ist der Fortschritt groesser als 0.
			if (!bSawWorkersOnSite || !bSawProgress)
			{
				Engineering->GetBuildSites(Sites, Blue);
				for (const FMilBuildSite& Site : Sites)
				{
					bSawWorkersOnSite |= Site.WorkersOnSite > 0;
					bSawProgress |= Site.Progress > 0.f;
					// Fortschritt und Bauwerkszustand sind dieselbe Zahl, nicht zwei
					TestEqual(TEXT("Anzeige stimmt mit dem Bauwerk ueberein"), Site.Progress,
						Engineering->GetStructures()[Site.Structure].BuildProgress, 0.0001f);
				}
			}
		}
		TestTrue(TEXT("Anzeige hat arbeitende Soldaten am Bauwerk gesehen"), bSawWorkersOnSite);
		TestTrue(TEXT("Anzeige hat Fortschritt zwischen 0 und 1 gesehen"), bSawProgress);
		Engineering->GetBuildSites(Sites, Blue);
		TestEqual(TEXT("fertig: keine Leiste mehr"), Sites.Num(), 0);
		AddInfo(FString::Printf(TEXT("Schuetzenloch nach %.0f s, Graben nach %.0f s"), FoxholeDone / 20.f, Steps / 20.f));
		TestEqual(TEXT("Graben fertig"), Engineering->GetStructures()[TrenchIndex].BuildProgress, 1.f, 0.001f);
		TestEqual(TEXT("Schuetzenloch fertig"), Engineering->GetStructures()[FoxholeIndex].BuildProgress, 1.f, 0.001f);
		TestTrue(TEXT("Graben in angemessener Zeit (< 150 s)"), Steps < 3000);
		// Schutz: ein Pionier im fertigen Graben
		Engineering->UpdateOccupancy();
		int32 InTrench = 0;
		for (const FMilUnitId U : Pioneers) { InTrench += Engineering->GetStructureOfUnit(Store.IndexOf(U)) == TrenchIndex ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Pioniere stehen im Graben (%d)"), InTrench), InTrench > 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Pioniere bringen ihr Baumaterial selbst (Entscheidung des Benutzers 2026-11-09).
// Vorher fuhr die Pioniergruppe den Truppentransport-Lkw (0 m^3, kein zugelassenes Gut): wer im Menue nur
// Pioniere kaufte, bekam kein Bauwerk mit Materialbedarf ueber 0 % hinaus. Der Test stellt genau diese Lage
// her - eine Pioniergruppe, kein Depot, kein Nachschub-Lkw - und verlangt eine fertige Sandsackstellung.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilEngineerTruckIntegrationTest, "MilSim.Game.Integration.EngineerTruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilEngineerTruckIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Material = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"));
		const UMilStructureDefinition* SandbagDef = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Sandbag")));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_PiGrp.DA_Org_PiGrp"));
		if (!TestNotNull(TEXT("Sandsack-Definition"), SandbagDef) || !TestNotNull(TEXT("Pioniergruppe"), Template))
		{
			return true;
		}
		TestTrue(TEXT("Sandsackstellung kostet Material (sonst prueft der Test nichts)"), SandbagDef->BuildMaterial > 0.f);

		const int32 VehiclesBefore = Vehicles->GetStore().Num();
		const FMilOrgId Group = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, 5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Pioneers;
		Orgs->GetModel().CollectUnitsRecursive(Group, Pioneers);
		if (!TestEqual(TEXT("Die Gruppe bringt genau ein Fahrzeug"), Vehicles->GetStore().Num(), VehiclesBefore + 1))
		{
			return true;
		}
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		const int32 TruckIndex = VehiclesBefore;
		TestEqual(TEXT("und zwar den Pionier-Lkw"), VStore.GetDefinitions()[TruckIndex]->GetName(), FString(TEXT("DA_Vehicle_EngineerTruck")));
		const float Before = VStore.GetRuntimes()[TruckIndex].Cargo.Get(Material);
		TestTrue(FString::Printf(TEXT("Pionier-Lkw fuehrt Baumaterial (%.0f)"), Before), Before >= SandbagDef->BuildMaterial);

		// Bauplatz 10 m neben dem Lkw: innerhalb von MaterialRange, aber kein Depot und kein Nachschub-Lkw
		const FVector Site = VStore.GetTransforms()[TruckIndex].Location + FVector(0.f, 1000.f, 0.f);
		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Build;
		Request.ParameterTag = SandbagDef->StructureType;
		Request.Units = Pioneers;
		Request.TargetLocation = Site;
		const int32 StructuresBefore = Engineering->GetStructures().Num();
		TestTrue(TEXT("Bauen angenommen"), Commands->SubmitRequest(Request).IsAccepted());
		Simulation->RunStepsImmediately(1);
		if (!TestEqual(TEXT("Eine Baustelle"), Engineering->GetStructures().Num(), StructuresBefore + 1))
		{
			return true;
		}
		const int32 Index = StructuresBefore;
		int32 Steps = 0;
		bool bEverShort = false;
		TArray<FMilBuildSite> Sites;
		for (; Steps < 4000 && Engineering->IsUnderConstruction(Index); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
			Engineering->GetBuildSites(Sites, Blue);
			for (const FMilBuildSite& S : Sites)
			{
				bEverShort |= S.Structure == Index && S.bMaterialShort;
			}
		}
		TestEqual(TEXT("Sandsackstellung fertig - ohne Depot, ohne Nachschub-Lkw"), Engineering->GetStructures()[Index].BuildProgress, 1.f, 0.001f);
		TestFalse(TEXT("Die Leiste stand nie auf 'Baumaterial fehlt'"), bEverShort);
		TestEqual(TEXT("Material kam aus dem Pionier-Lkw"), VStore.GetRuntimes()[TruckIndex].Cargo.Get(Material),
			Before - SandbagDef->BuildMaterial, 0.01f);
		AddInfo(FString::Printf(TEXT("Sandsackstellung nach %.0f s, Lkw %.0f -> %.0f Einheiten"), Steps / 20.f, Before,
			VStore.GetRuntimes()[TruckIndex].Cargo.Get(Material)));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Z-M1: Bauplatzpruefung der Bauvorschau (frei gueltig, Ueberlappung und ausserhalb des Gelaendes ungueltig) und Bauen mit Ausrichtung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBuildPlacementIntegrationTest, "MilSim.Game.Integration.BuildPlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBuildPlacementIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const UMilStructureDefinition* TrenchDef = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Trench")));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamPioneer.DA_Org_TeamPioneer"));
		if (!TestNotNull(TEXT("Graben-Definition"), TrenchDef) || !TestNotNull(TEXT("Pioniertrupp"), Template))
		{
			return true;
		}
		const FVector Site(-1000.f, 6000.f, 0.f);
		FString Reason;
		TestTrue(TEXT("Freier Platz gueltig"), Engineering->CanPlaceStructure(*TrenchDef, Site, 30.f, &Reason));
		Reason.Reset();
		TestFalse(TEXT("Ausserhalb des Gelaendes ungueltig"), Engineering->CanPlaceStructure(*TrenchDef, FVector(20000.f, 0.f, 0.f), 0.f, &Reason));
		AddInfo(FString::Printf(TEXT("Grund ausserhalb: %s"), *Reason));

		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, 5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Pioneers;
		Orgs->GetModel().CollectUnitsRecursive(Team, Pioneers);
		auto Build = [&](const FVector& Where, float Yaw)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_Build;
			Request.ParameterTag = TrenchDef->StructureType;
			Request.Units = Pioneers;
			Request.TargetLocation = Where;
			Request.bHasTargetYaw = true;
			Request.TargetYaw = Yaw;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
		};
		const int32 Before = Engineering->GetStructures().Num();
		Build(Site, 30.f);
		if (!TestEqual(TEXT("Baustelle angelegt"), Engineering->GetStructures().Num(), Before + 1))
		{
			return true;
		}
		TestEqual(TEXT("Ausrichtung aus der Vorschau"), Engineering->GetStructures()[Before].Yaw, 30.f, 0.5f);
		Reason.Reset();
		TestFalse(TEXT("Ueberlappung ungueltig"), Engineering->CanPlaceStructure(*TrenchDef, Site + FVector(100.f, 50.f, 0.f), 120.f, &Reason));
		AddInfo(FString::Printf(TEXT("Grund Ueberlappung: %s"), *Reason));
		// Anschluss im Linienbau: naechster Abschnitt entlang der Laengsachse ist gueltig
		const FVector Along = FRotator(0.f, 30.f + 90.f, 0.f).Vector() * (2.f * TrenchDef->HalfExtent.Y + 20.f);
		TestTrue(TEXT("Anschlussabschnitt gueltig"), Engineering->CanPlaceStructure(*TrenchDef, Site + Along, 30.f));
		// Ungueltiger Platz per Befehl: keine Baustelle
		Build(Site + FVector(50.f, 0.f, 0.f), 0.f);
		TestEqual(TEXT("Ueberlappender Befehl legt keine Baustelle an"), Engineering->GetStructures().Num(), Before + 1);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ENG-M3: Bunker haelt Steilfeuer, faellt durch eine Sprengladung des Pioniers; Einsturz trifft die Besatzung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBunkerIntegrationTest, "MilSim.Game.Integration.Bunker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBunkerIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>();
		FMilUnitStore& Store = Units->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilStructureDefinition* BunkerDef = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Bunker")));
		if (!TestNotNull(TEXT("Bunker-Definition"), BunkerDef))
		{
			return true;
		}
		const FVector BunkerCenter(4000.f, -4000.f, 0.f);
		const int32 Bunker = Engineering->RegisterStructure(*BunkerDef, BunkerCenter, 180.f, Red);
		// Vier rote Soldaten im Bunker, alle halten das Feuer
		TArray<FMilUnitId> Crew;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { if (Identity.Faction == Red && Crew.Num() < 4) { Crew.Add(Identity.Id); } }
		Formations->SetDetached(Crew, true);
		for (int32 k = 0; k < Crew.Num(); ++k)
		{
			Store.FindTransformMutable(Crew[k])->Location = BunkerCenter + FVector(0.f, -150.f + 100.f * k, 0.f);
			Store.FindPathMutable(Crew[k])->Reset();
		}
		for (FMilUnitCombat& UnitCombat : Store.GetCombatMutable())
		{
			UnitCombat.ROE = MilSimTags::ROE_HoldFire;
			UnitCombat.Target = FMilUnitId();
		}
		Store.CapturePreviousTransforms();
		Simulation->RunStepsImmediately(12);
		TestEqual(TEXT("Besatzung im Bunker"), Engineering->GetStructureOfUnit(Store.IndexOf(Crew[0])), Bunker);
		const float Factor = Engineering->DamageFactor(Store.IndexOf(Crew[0]), EMilStructureThreat::Indirect);
		TestTrue(FString::Printf(TEXT("Starker Schutz gegen Steilfeuer (%.2f)"), Factor), Factor <= 0.2f);

		// 30 Moerser-Einschlaege am Bunker (Sprengschaden 150): Bunker haelt
		for (int32 k = 0; k < 30; ++k)
		{
			Engineering->ApplyExplosion(BunkerCenter + FVector(100.f * (k % 3), 0.f, 0.f), 1500.f, 150.f, EMilStructureThreat::Indirect);
		}
		TestFalse(TEXT("Bunker haelt 30 Moersergranaten"), Engineering->GetStructures()[Bunker].bDestroyed);

		// Pioniertrupp legt eine Sprengladung an den Bunker
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamPioneer.DA_Org_TeamPioneer"));
		if (!TestNotNull(TEXT("Pioniertrupp"), Template))
		{
			return true;
		}
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, BunkerCenter + FVector(-3500.f, 0.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Pioneers;
		Orgs->GetModel().CollectUnitsRecursive(Team, Pioneers);
		FMilCommandRequest Charge;
		Charge.IssuerFaction = Blue;
		Charge.CommandType = MilSimTags::Command_Secondary;
		Charge.ParameterTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Explosive"));
		Charge.Units = Pioneers;
		Charge.TargetLocation = BunkerCenter + FVector(-350.f, 0.f, 0.f); // an der Scharte (Vorderseite nach Westen)
		TestTrue(TEXT("Sprengladung befohlen"), Commands->SubmitRequest(Charge).IsAccepted());
		MilTest::SetCombatEnabled(true);
		float CrewHealthBefore = 0.f;
		for (const FMilUnitId U : Crew) { CrewHealthBefore += Store.FindHealth(U)->Health; }
		int32 Steps = 0;
		for (; Steps < 1600 && !Engineering->GetStructures()[Bunker].bDestroyed; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Bunker nach %.0f s zerstoert"), Steps / 20.f));
		TestTrue(TEXT("Bunker durch Sprengladung zerstoert"), Engineering->GetStructures()[Bunker].bDestroyed);
		float CrewHealthAfter = 0.f;
		for (const FMilUnitId U : Crew) { CrewHealthAfter += Store.FindHealth(U)->Health; }
		TestTrue(FString::Printf(TEXT("Einsturz trifft die Besatzung (%.0f -> %.0f)"), CrewHealthBefore, CrewHealthAfter), CrewHealthAfter < CrewHealthBefore);
		TestEqual(TEXT("Kein Schutz mehr"), Engineering->DamageFactor(Store.IndexOf(Crew[0]), EMilStructureThreat::Indirect), 1.f, 0.001f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ENG-M4: Panzersperre sperrt Fahrzeuge (Umweg), Infanterie passiert; nach dem Sprengen faehrt der Jeep wieder gerade
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilObstacleNavIntegrationTest, "MilSim.Game.Integration.TankTrap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace MilObstacleTest
{
	struct FState
	{
		int32 Structure = INDEX_NONE;
		int32 Frames = 0;
	};

	double PathLength(const FVector& From, const TArray<FVector>& Points)
	{
		double Length = 0.0;
		FVector Previous = From;
		for (const FVector& P : Points)
		{
			Length += FVector::Dist2D(Previous, P);
			Previous = P;
		}
		return Length;
	}

	bool NavigationReady(UWorld* World)
	{
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		// Auch die Warteschlange abwarten: zwischen Aufstellen und Baubeginn ist kein Bau "in Arbeit", das Navmesh aber
		// noch alt (Reihenfolgefehler 2026-11-12, je nach vorherigen Tests)
		return Navigation && !Navigation->IsNavigationBuildInProgress() && !Navigation->HasDirtyAreasQueued();
	}
}

bool FMilObstacleNavIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilObstacleTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	TSharedRef<FState> State = MakeShared<FState>();
	const FVector From(-4000.f, 0.f, 0.f), To(4000.f, 0.f, 0.f);
	// 1) Panzersperre (80 m quer) als fertiges Bauwerk aufstellen
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0 || !NavigationReady(World))
		{
			return false;
		}
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		const UMilStructureDefinition* Base = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.TankTrap")));
		if (!TestNotNull(TEXT("Panzersperre-Definition"), Base))
		{
			return true;
		}
		TestTrue(TEXT("Panzersperre sperrt Fahrzeuge"), Base->ObstacleNav == EMilObstacleNav::VehicleBlocked);
		UMilStructureDefinition* Line = DuplicateObject<UMilStructureDefinition>(Base, GetTransientPackage());
		Line->HalfExtent = FVector2D(100.f, 4000.f);
		AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), FTransform(FVector::ZeroVector));
		Actor->Definition = Line;
		Actor->Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		Actor->FinishSpawning(FTransform(FVector::ZeroVector));
		State->Structure = Actor->GetStructureIndex();
		return true;
	}));
	// 2) Navmesh neu gebaut: Fahrzeugpfad mit Umweg, Infanteriepfad gerade
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, From, To]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		if (++State->Frames < 5 || !NavigationReady(World))
		{
			return false;
		}
		State->Frames = 0;
		TArray<FVector> Vehicle, Infantry;
		const bool bVehicle = MilSim::Navigation::FindPathForAgent(World, From, To, 150.f, 250.f, Vehicle);
		MilSim::Navigation::FindPath(World, From, To, Infantry);
		const double Straight = FVector::Dist2D(From, To);
		const double VehicleLength = bVehicle ? PathLength(From, Vehicle) : TNumericLimits<double>::Max();
		AddInfo(FString::Printf(TEXT("Mit Sperre: Fahrzeug %.0f m (%s), Infanterie %.0f m, Luftlinie %.0f m"), VehicleLength / 100.0,
			bVehicle ? TEXT("Pfad") : TEXT("kein Pfad"), PathLength(From, Infantry) / 100.0, Straight / 100.0));
		TestTrue(TEXT("Fahrzeug muss umfahren (oder kein Weg)"), VehicleLength > 1.5 * Straight);
		TestTrue(TEXT("Infanterie geht gerade durch"), PathLength(From, Infantry) < 1.2 * Straight);
		// Pionier sprengt die Sperre (Sprengschaden einer Ladung)
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		Engineering->ApplyExplosion(FVector(0.f, 0.f, 0.f), 1000.f, 150.f, EMilStructureThreat::AntiTank);
		TestTrue(TEXT("Sperre durch eine Sprengladung zerstoert"), Engineering->GetStructures()[State->Structure].bDestroyed);
		return true;
	}));
	// 3) Navmesh ohne Sperre: Fahrzeug faehrt wieder gerade
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, From, To]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		if (++State->Frames < 5 || !NavigationReady(World))
		{
			return false;
		}
		TArray<FVector> Vehicle;
		const bool bVehicle = MilSim::Navigation::FindPathForAgent(World, From, To, 150.f, 250.f, Vehicle);
		const double Straight = FVector::Dist2D(From, To);
		AddInfo(FString::Printf(TEXT("Nach dem Sprengen: Fahrzeug %.0f m"), bVehicle ? PathLength(From, Vehicle) / 100.0 : -1.0));
		TestTrue(TEXT("Fahrzeug faehrt wieder gerade"), bVehicle && PathLength(From, Vehicle) < 1.2 * Straight);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ENG-M5: Jeep loest im Minenfeld aus (Feld danach bekannt); Pioniere raeumen eine Gasse, ein zweiter Jeep faehrt hindurch
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMinefieldIntegrationTest, "MilSim.Game.Integration.Minefield",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilMinefieldIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilVehicleDefinition* JeepDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Jeep.DA_Vehicle_Jeep"));
		if (!TestNotNull(TEXT("Jeep"), JeepDef))
		{
			return true;
		}
		FMilMinefieldState Field;
		Field.Location = FVector(2000.f, 0.f, 0.f);
		Field.HalfExtent = FVector2D(500.f, 2000.f);
		Field.Faction = Red;
		Field.DensityPerMeter = 0.5f;
		const int32 Minefield = Engineering->RegisterMinefield(Field);
		TestTrue(TEXT("Leger kennt das Feld"), Engineering->IsMinefieldKnownBy(Minefield, Red));
		TestFalse(TEXT("Blau kennt das Feld nicht"), Engineering->IsMinefieldKnownBy(Minefield, Blue));
		int32 Triggers = 0;
		Engineering->OnMineTriggered.AddLambda([&Triggers](int32, FMilVehicleId, const FVector&) { ++Triggers; });

		// Jeep quert das Feld (versetzt, 1 m je Schritt)
		auto Cross = [&](FMilVehicleId Vehicle, const FVector& From, const FVector& To)
		{
			for (int32 k = 0; k <= 60; ++k)
			{
				if (FMilVehicleTransform* T = VStore.FindTransformMutable(Vehicle))
				{
					T->Location = FMath::Lerp(From, To, k / 60.f);
				}
				Simulation->RunStepsImmediately(1);
			}
			Simulation->RunStepsImmediately(12);
		};
		FMilVehicleSpawnParams Params;
		Params.Faction = Blue;
		Params.Location = FVector(-1000.f, -500.f, 0.f);
		const FMilVehicleId JeepA = Vehicles->CreateVehicle(*JeepDef, Params);
		Simulation->RunStepsImmediately(12);
		auto Health = [&](FMilVehicleId V) { float Sum = 0.f; for (const float H : VStore.FindRuntime(V)->ZoneHealth) { Sum += H; } return Sum; };
		const float HealthBefore = Health(JeepA);
		Cross(JeepA, FVector(-1000.f, -500.f, 0.f), FVector(5000.f, -500.f, 0.f));
		TestTrue(FString::Printf(TEXT("Mine ausgeloest (%d)"), Triggers), Triggers >= 1);
		TestTrue(TEXT("Jeep beschaedigt"), VStore.FindState(JeepA)->bDestroyed || Health(JeepA) < HealthBefore);
		TestTrue(TEXT("Blau kennt das Feld nach der Ausloesung"), Engineering->IsMinefieldKnownBy(Minefield, Blue));

		// Pioniertrupp raeumt eine Gasse bei y = +10 m
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamPioneer.DA_Org_TeamPioneer"));
		if (!TestNotNull(TEXT("Pioniertrupp"), Template))
		{
			return true;
		}
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-1500.f, 1000.f, 0.f)), 150.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Pioneers;
		Orgs->GetModel().CollectUnitsRecursive(Team, Pioneers);
		FMilCommandRequest Lane;
		Lane.IssuerFaction = Blue;
		Lane.CommandType = MilSimTags::Command_ClearLane;
		Lane.Units = Pioneers;
		Lane.TargetLocation = FVector(4000.f, 1000.f, 0.f);
		TestTrue(TEXT("Gasse raeumen angenommen"), Commands->SubmitRequest(Lane).IsAccepted());
		int32 Steps = 0;
		Simulation->RunStepsImmediately(2);
		for (; Steps < 3000 && (Engineering->GetMinefields()[Minefield].Lanes.IsEmpty() || Engineering->GetMinefields()[Minefield].Lanes[0].Progress < 1.f); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		if (!TestFalse(TEXT("Gasse angelegt"), Engineering->GetMinefields()[Minefield].Lanes.IsEmpty()))
		{
			return true;
		}
		const FMilMinefieldState::FLane& Cleared = Engineering->GetMinefields()[Minefield].Lanes[0];
		AddInfo(FString::Printf(TEXT("Gasse nach %.0f s geraeumt (%s -> %s)"), Steps / 20.f, *Cleared.Start.ToCompactString(), *Cleared.End.ToCompactString()));
		TestEqual(TEXT("Gasse vollstaendig"), Cleared.Progress, 1.f, 0.001f);
		TestTrue(TEXT("Feldmitte der Gasse geraeumt"), Engineering->IsInClearedLane(Minefield, FMath::Lerp(Cleared.Start, Cleared.End, 0.5f)));

		// Zweiter Jeep faehrt durch die Gasse: keine Ausloesung
		Params.Location = Cleared.Start;
		const FMilVehicleId JeepB = Vehicles->CreateVehicle(*JeepDef, Params);
		Simulation->RunStepsImmediately(12);
		const int32 TriggersBefore = Triggers;
		Cross(JeepB, Cleared.Start, Cleared.End);
		TestEqual(TEXT("Durch die Gasse ohne Ausloesung"), Triggers, TriggersBefore);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ENG-M6: IED zerstoert/beschaedigt einen Jeep; ein EOD-Pionier erkennt eine zweite Sprengfalle (Annaeherung) und entschaerft sie
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilIEDIntegrationTest, "MilSim.Game.Integration.IED",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilIEDIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilVehicleDefinition* JeepDef = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Jeep.DA_Vehicle_Jeep"));
		if (!TestNotNull(TEXT("Jeep"), JeepDef))
		{
			return true;
		}
		int32 Detonations = 0, Defused = 0;
		Engineering->OnIEDDetonated.AddLambda([&Detonations](int32, const FVector&) { ++Detonations; });
		Engineering->OnIEDDefused.AddLambda([&Defused](int32, const FVector&) { ++Defused; });

		// 1) Druckplatten-IED auf der Fahrstrecke
		FMilIEDState Road;
		Road.Location = FVector(2000.f, -6000.f, 0.f);
		Road.Faction = Red;
		Road.Trigger = EMilIEDTrigger::Vehicle;
		const int32 RoadIED = Engineering->RegisterIED(Road);
		TestFalse(TEXT("Blau kennt die Sprengfalle nicht"), Engineering->IsIEDKnownBy(RoadIED, Blue));
		FMilVehicleSpawnParams Params;
		Params.Faction = Blue;
		Params.Location = FVector(-2000.f, -6000.f, 0.f);
		const FMilVehicleId Jeep = Vehicles->CreateVehicle(*JeepDef, Params);
		Simulation->RunStepsImmediately(12);
		auto Health = [&](FMilVehicleId V) { float Sum = 0.f; for (const float H : VStore.FindRuntime(V)->ZoneHealth) { Sum += H; } return Sum; };
		const float Before = Health(Jeep);
		for (int32 k = 0; k <= 80; ++k)
		{
			VStore.FindTransformMutable(Jeep)->Location = FMath::Lerp(FVector(-2000.f, -6000.f, 0.f), FVector(6000.f, -6000.f, 0.f), k / 80.f);
			Simulation->RunStepsImmediately(1);
		}
		Simulation->RunStepsImmediately(12);
		TestEqual(TEXT("IED detoniert"), Detonations, 1);
		TestTrue(TEXT("Jeep schwer getroffen"), VStore.FindState(Jeep)->bDestroyed || Health(Jeep) < 0.7f * Before);

		// 2) Annaeherungs-IED; Pioniertrupp naehert sich, erkennt sie und entschaerft sie
		FMilIEDState Trap;
		Trap.Location = FVector(2000.f, 6000.f, 0.f);
		Trap.Faction = Red;
		Trap.Trigger = EMilIEDTrigger::Proximity;
		const int32 TrapIED = Engineering->RegisterIED(Trap);
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamPioneer.DA_Org_TeamPioneer"));
		if (!TestNotNull(TEXT("Pioniertrupp"), Template))
		{
			return true;
		}
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(500.f, 6000.f, 0.f)), 150.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Pioneers;
		Orgs->GetModel().CollectUnitsRecursive(Team, Pioneers);
		int32 Steps = 0;
		for (; Steps < 400 && !Engineering->IsIEDKnownBy(TrapIED, Blue); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Sprengfalle nach %.1f s erkannt"), Steps / 20.f));
		if (!TestTrue(TEXT("Pioniere erkennen die Sprengfalle (15 m)"), Engineering->IsIEDKnownBy(TrapIED, Blue)))
		{
			return true;
		}
		FMilCommandRequest Defuse;
		Defuse.IssuerFaction = Blue;
		Defuse.CommandType = MilSimTags::Command_Defuse;
		Defuse.Units = Pioneers;
		Defuse.TargetLocation = Trap.Location;
		TestTrue(TEXT("Entschaerfen angenommen"), Commands->SubmitRequest(Defuse).IsAccepted());
		Steps = 0;
		for (; Steps < 1500 && Engineering->GetIEDs()[TrapIED].bActive; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Entschaerft nach %.0f s"), Steps / 20.f));
		TestEqual(TEXT("Sprengfalle entschaerft"), Defused, 1);
		TestEqual(TEXT("Keine weitere Detonation"), Detonations, 1);
		int32 Alive = 0;
		for (const FMilUnitId U : Pioneers) { Alive += Store.CanAct(U) ? 1 : 0; }
		TestEqual(TEXT("Alle Pioniere unversehrt handlungsfaehig"), Alive, Pioneers.Num());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ENG-M7: Wegfindung meidet bekannte Minenfelder; KI graebt sich im Halten ein; KI-Pioniere sprengen eine gegnerische Sperre
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilEngineeringAIIntegrationTest, "MilSim.Game.Integration.EngineeringAI",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilEngineeringAIIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(true);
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
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		// 1) Umweg um ein bekanntes Minenfeld (unbekannt: gerader Weg)
		FMilMinefieldState Field;
		Field.Location = FVector(0.f, -7000.f, 0.f);
		Field.HalfExtent = FVector2D(500.f, 1500.f);
		Field.Faction = Red;
		const int32 Minefield = Engineering->RegisterMinefield(Field);
		TArray<FVector> Path = { FVector(3000.f, -7000.f, 0.f) };
		Engineering->AvoidKnownMinefields(Blue, FVector(-3000.f, -7000.f, 0.f), Path);
		TestEqual(TEXT("Unbekanntes Feld: kein Umweg"), Path.Num(), 1);
		Path = { FVector(3000.f, -7000.f, 0.f) };
		Engineering->AvoidKnownMinefields(Red, FVector(-3000.f, -7000.f, 0.f), Path);
		TestEqual(TEXT("Bekanntes Feld: zwei Umwegpunkte"), Path.Num(), 3);
		bool bOutside = true;
		for (const FVector& P : Path)
		{
			bOutside &= !MilSim::Structure::Contains(Field.Location, 0.f, Field.HalfExtent, P);
		}
		TestTrue(TEXT("Umwegpunkte ausserhalb des Feldes"), bOutside);
		TestTrue(TEXT("Feld bleibt aktiv"), Engineering->GetMinefields()[Minefield].Mines > 0);

		// 2) Rote Gruppe haelt (KI an, Kampf aus) -> graebt sich ein
		FMilOrgId RedOrg;
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs()) { if (Orgs->GetModel().FindOrg(Root)->Faction == Red) { RedOrg = Root; } }
		const int32 Before = Engineering->GetStructures().Num();
		Simulation->RunStepsImmediately(700); // > 2 KI-Takte (10 s)
		bool bRedFoxhole = false;
		for (int32 s = Before; s < Engineering->GetStructures().Num(); ++s)
		{
			bRedFoxhole |= Engineering->GetStructures()[s].Faction == Red;
		}
		TestTrue(TEXT("Rote Gruppe graebt ein Schuetzenloch"), bRedFoxhole);

		// 3) Roter Pioniertrupp neben einer blauen Panzersperre -> Sprengladung, Sperre zerstoert
		const UMilStructureDefinition* TrapDef = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.TankTrap")));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamPioneer.DA_Org_TeamPioneer"));
		if (!TestNotNull(TEXT("Panzersperre"), TrapDef) || !TestNotNull(TEXT("Pioniertrupp"), Template))
		{
			return true;
		}
		const int32 Trap = Engineering->RegisterStructure(*TrapDef, FVector(-5000.f, 6000.f, 0.f), 90.f, Blue);
		const FMilOrgId RedTeam = Orgs->SpawnFromTemplate(*Template, Red, FTransform(FRotator::ZeroRotator, FVector(-1500.f, 6000.f, 0.f)), 200.f);
		// Anmarsch und Legen der Ladung laufen im Kampfsystem: Kampf an, alle halten das Feuer
		Simulation->RunStepsImmediately(1);
		for (FMilUnitCombat& UnitCombat : Units->GetStoreMutable().GetCombatMutable())
		{
			UnitCombat.ROE = MilSimTags::ROE_HoldFire;
			UnitCombat.Target = FMilUnitId();
		}
		MilTest::SetCombatEnabled(true);
		TArray<FMilUnitId> RedPioneers;
		Orgs->GetModel().CollectUnitsRecursive(RedTeam, RedPioneers);
		int32 Steps = 0;
		for (; Steps < 1600 && !Engineering->GetStructures()[Trap].bDestroyed; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
			if (Steps % 200 == 0)
			{
				for (const FMilUnitId U : RedPioneers)
				{
					const FMilUnitSecondary* S = Units->GetStore().FindSecondary(U);
					AddInfo(FString::Printf(TEXT("%.0f s %s: Phase %d, Bestand %d, Ort %s, Auftrag %s"), Steps / 20.f, *U.ToString(), S ? static_cast<int32>(S->Phase) : -1,
						S ? S->Ammo : -1, *Units->GetStore().FindTransform(U)->Location.ToCompactString(), *Units->GetStore().FindOrderState(U)->CurrentCommand.ToString()));
				}
			}
		}
		AddInfo(FString::Printf(TEXT("Sperre nach %.0f s gesprengt"), Steps / 20.f));
		TestTrue(TEXT("KI-Pioniere sprengen die gegnerische Sperre"), Engineering->GetStructures()[Trap].bDestroyed);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// ENG-M7: Uebungskarte Pioniere - Bauwerke, Sperren, Minenfeld, IEDs und Verbaende vorhanden; Besatzung im Bunker geschuetzt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilEngineeringMapTest, "MilSim.Game.Integration.EngineeringMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilEngineeringMapTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Engineering_Test"))))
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
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		const FMilUnitStore& Store = Units->GetStore();
		Simulation->RunStepsImmediately(12);
		TestEqual(TEXT("Bauwerke und Sperren (Draht 2, Panzersperre, Bunker, Graeben 2, Gebaeude)"), Engineering->GetStructures().Num(), 7);
		TestEqual(TEXT("Ein Minenfeld"), Engineering->GetMinefields().Num(), 1);
		TestEqual(TEXT("Zwei IEDs"), Engineering->GetIEDs().Num(), 2);
		int32 Bunker = INDEX_NONE;
		for (int32 s = 0; s < Engineering->GetStructures().Num(); ++s)
		{
			if (Engineering->GetStructures()[s].Definition->StructureType == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Bunker")))
			{
				Bunker = s;
			}
		}
		int32 InBunker = 0;
		for (int32 i = 0; i < Store.Num(); ++i)
		{
			InBunker += Engineering->GetStructureOfUnit(i) == Bunker ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("Rote Soldaten im Bunker (%d)"), InBunker), InBunker >= 1);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
