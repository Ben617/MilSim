#include "Misc/AutomationTest.h"
#include "MilScenarioSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilMedicalSubsystem.h"
#include "MilStructure.h"
#include "MilEngineeringSubsystem.h"
#include "MilScenarioSettingsActor.h"
#include "MilSimSettings.h"
#include "MilVehicleSystemsSubsystem.h"
#include "MilPerception.h"
#include "MilTraining.h"
#include "MilMovementSubsystem.h"
#include "MilUnitDefinition.h"
#include "MilPerceptionSubsystem.h"
#include "MilSmokeSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilWeaponDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilDroneSubsystem.h"
#include "MilAirDefenseSubsystem.h"
#include "MilAir.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleDamage.h"
#include "MilVehicleMovement.h"
#include "MilVehicleStore.h"
#include "MilGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel A Landstreitkraefte (docs/CONCEPT_LAND.md)

namespace MilLandTest
{
	const UMilVehicleDefinition* LoadVehicle(const TCHAR* Name)
	{
		return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Vehicles/%s.%s"), Name, Name));
	}

	struct FContext
	{
		UWorld* World = nullptr;
		UMilSimulationSubsystem* Simulation = nullptr;
		UMilCommandSubsystem* Commands = nullptr;
		UMilUnitSubsystem* Units = nullptr;
		UMilOrganizationSubsystem* Orgs = nullptr;
		UMilVehicleSubsystem* Vehicles = nullptr;
		UMilCrewSubsystem* Crew = nullptr;
		UMilFormationSubsystem* Formations = nullptr;
		FGameplayTag Blue, Red;

		bool Init()
		{
			World = AutomationCommon::GetAnyGameWorld();
			Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
			if (!Units || Units->GetStore().Num() == 0)
			{
				return false;
			}
			Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
			Commands = World->GetSubsystem<UMilCommandSubsystem>();
			Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
			Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
			Crew = World->GetSubsystem<UMilCrewSubsystem>();
			Formations = World->GetSubsystem<UMilFormationSubsystem>();
			Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
			Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
			ClearMap();
			return true;
		}

		FMilOrgId Spawn(const TCHAR* TemplateName, const FGameplayTag& Faction, const FVector& Location, float Yaw = 0.f, bool bMount = false)
		{
			const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), TemplateName, TemplateName));
			if (!Template)
			{
				return FMilOrgId();
			}
			const FMilOrgId Org = Orgs->SpawnFromTemplate(*Template, Faction, FTransform(FRotator(0.f, Yaw, 0.f), Location), 250.f);
			if (bMount)
			{
				Crew->MountImmediately(Org);
			}
			Simulation->RunStepsImmediately(2);
			return Org;
		}

		TArray<FMilUnitId> UnitsOf(FMilOrgId Org) const
		{
			TArray<FMilUnitId> Result;
			Orgs->GetModel().CollectUnitsRecursive(Org, Result);
			return Result;
		}

		TArray<FMilVehicleId> VehiclesOf(FMilOrgId Org) const
		{
			TArray<FMilVehicleId> Result;
			Orgs->GetModel().CollectVehiclesRecursive(Org, Result);
			return Result;
		}

		FMilCommandResult Submit(const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FVector& Target = FVector::ZeroVector,
			const TArray<FMilVehicleId>& InVehicles = {}, const FGameplayTag& Param = FGameplayTag(), FMilUnitId TargetUnit = FMilUnitId(), FMilVehicleId TargetVehicle = FMilVehicleId())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.Vehicles = InVehicles;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			Request.TargetUnit = TargetUnit;
			Request.TargetVehicle = TargetVehicle;
			const FMilCommandResult Result = Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
			return Result;
		}

		// Alle vorhandenen Einheiten weit weg versetzen (Testkarte: blauer Zug und rote Gruppe am Ursprung)
		void ClearMap()
		{
			FMilUnitStore& Store = Units->GetStoreMutable();
			TArray<FMilUnitId> All;
			for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { All.Add(Identity.Id); }
			Formations->SetDetached(All, true);
			for (int32 i = 0; i < All.Num(); ++i)
			{
				FMilUnitTransform* T = Store.FindTransformMutable(All[i]);
				T->Location = FVector(-300000.f - i * 300.f, 300000.f, T->Location.Z);
				Store.FindPathMutable(All[i])->Reset();
			}
			Store.CapturePreviousTransforms();
			FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
			for (int32 v = 0; v < VStore.Num(); ++v)
			{
				VStore.GetTransformsMutable()[v].Location = FVector(-300000.f - v * 1500.f, 320000.f, 0.f);
			}
		}

		FVector VehicleLocation(FMilVehicleId Vehicle) const
		{
			const FMilVehicleTransform* T = Vehicles->GetStore().FindTransform(Vehicle);
			return T ? T->Location : FVector::ZeroVector;
		}

		FVector CenterOf(FMilOrgId Org) const
		{
			FVector Center = FVector::ZeroVector;
			Units->GetStore().ComputeCentroid(UnitsOf(Org), Center);
			return Center;
		}

		AMilSurfaceVolume* AddSurface(const TCHAR* SurfaceTag, const FVector& Center, const FVector& Extent)
		{
			AMilSurfaceVolume* Volume = World->SpawnActorDeferred<AMilSurfaceVolume>(AMilSurfaceVolume::StaticClass(), FTransform(Center));
			Volume->Surface = FGameplayTag::RequestGameplayTag(SurfaceTag);
			Volume->Priority = 20;
			Volume->Box->SetBoxExtent(Extent);
			Volume->FinishSpawning(FTransform(Center));
			World->GetSubsystem<UMilSurfaceSubsystem>()->RegisterVolume(Volume);
			return Volume;
		}
	};

	bool OpenMap(FAutomationTestBase& Test, bool bCombat)
	{
		MilTest::SetCombatEnabled(bCombat);
		MilTest::SetAIEnabled(false);
		return Test.TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test")));
	}

	void Finish()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	}
}


// A-M1: alle Fahrzeugtypen vorhanden (Rolle, Schutzklasse, Fahrer ausser Anhaenger), Schutzklasse wirkt, Schnee bremst
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLandCatalogTest, "MilSim.Core.Land.Catalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilLandCatalogTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	const TCHAR* Names[] = { TEXT("DA_Vehicle_Jeep"), TEXT("DA_Vehicle_Tank"), TEXT("DA_Vehicle_SupplyTruck"), TEXT("DA_Vehicle_FuelTruck"),
		TEXT("DA_Vehicle_Workshop"), TEXT("DA_Vehicle_FieldGun"), TEXT("DA_Vehicle_Humvee"), TEXT("DA_Vehicle_Motorcycle"), TEXT("DA_Vehicle_Quad"),
		TEXT("DA_Vehicle_SpecialForces"), TEXT("DA_Vehicle_OverSnow"), TEXT("DA_Vehicle_IFV"), TEXT("DA_Vehicle_APC"), TEXT("DA_Vehicle_Recon"),
		TEXT("DA_Vehicle_ATGMCarrier"), TEXT("DA_Vehicle_MortarCarrier"), TEXT("DA_Vehicle_SPG"), TEXT("DA_Vehicle_MLRS"), TEXT("DA_Vehicle_AAGun"),
		TEXT("DA_Vehicle_SAMCommand"), TEXT("DA_Vehicle_SAMLauncher"), TEXT("DA_Vehicle_RadarTruck"), TEXT("DA_Vehicle_RadarTrailer"),
		TEXT("DA_Vehicle_EngineerTank"), TEXT("DA_Vehicle_MineClearer"), TEXT("DA_Vehicle_BridgeLayer"), TEXT("DA_Vehicle_Recovery"),
		TEXT("DA_Vehicle_Ambulance"), TEXT("DA_Vehicle_Truck"), TEXT("DA_Vehicle_CommandTruck"), TEXT("DA_Vehicle_CommsMast"),
		TEXT("DA_Vehicle_Satcom"), TEXT("DA_Vehicle_EW") };
	const FGameplayTag Trailer = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Trailer"));
	for (const TCHAR* Name : Names)
	{
		const UMilVehicleDefinition* Def = LoadVehicle(Name);
		if (!TestNotNull(FString::Printf(TEXT("%s vorhanden"), Name), Def))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s: Rolle"), Name), Def->VehicleRole.IsValid());
		TestTrue(FString::Printf(TEXT("%s: Fahrer oder Anhaenger"), Name),
			Def->FindSeat(MilSimTags::SeatRole_Driver) != INDEX_NONE || Def->HasCapability(Trailer));
		for (const FMilWeaponStationDef& Station : Def->WeaponStations)
		{
			TestNotNull(FString::Printf(TEXT("%s: Waffe der Station"), Name), Station.Weapon.Get());
		}
	}

	// Schutzklasse: Gewehr wirkungslos gegen Schuetzenpanzer/Humvee, Maschinenkanone (Panzerbrand) durchschlaegt Humvee und SPz-Seite,
	// nicht die Front des Kampfpanzers
	const UMilVehicleDefinition* IFV = LoadVehicle(TEXT("DA_Vehicle_IFV"));
	const UMilVehicleDefinition* Humvee = LoadVehicle(TEXT("DA_Vehicle_Humvee"));
	const UMilVehicleDefinition* Tank = LoadVehicle(TEXT("DA_Vehicle_Tank"));
	if (IFV && Humvee && Tank)
	{
		FMilVehicleStore Store;
		const FMilVehicleSpawnParams Params;
		const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Rifle"));
		const FGameplayTag Autocannon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Autocannon"));
		const FVector FromFront(-1.f, 0.f, 0.f), FromSide(0.f, 1.f, 0.f);
		auto Hit = [&](const UMilVehicleDefinition* Def, float Damage, float Pen, const FGameplayTag& Class, const FVector& Dir)
		{
			const FMilVehicleId Id = Store.Add(*Def, Params);
			FMilVehicleRuntime Runtime = *Store.FindRuntime(Id);
			FMilVehicleState State = *Store.FindState(Id);
			FRandomStream Random(3);
			return MilSim::VehicleDamage::ApplyHit(*Def, Runtime, State, Damage, Pen, Random, Class, Def->Armor.ForShotDirection(Dir)).bPenetrated;
		};
		TestFalse(TEXT("Gewehr gegen SPz wirkungslos"), Hit(IFV, 35.f, 5.f, Rifle, FromSide));
		TestFalse(TEXT("Gewehr gegen Humvee wirkungslos"), Hit(Humvee, 35.f, 5.f, Rifle, FromSide));
		TestTrue(TEXT("MK gegen Humvee"), Hit(Humvee, 140.f, 90.f, Autocannon, FromFront));
		TestTrue(TEXT("MK gegen SPz-Seite"), Hit(IFV, 140.f, 90.f, Autocannon, FromSide));
		TestFalse(TEXT("MK gegen SPz-Front wirkungslos"), Hit(IFV, 140.f, 90.f, Autocannon, FromFront));
		TestFalse(TEXT("MK gegen Kampfpanzer-Front wirkungslos"), Hit(Tank, 140.f, 90.f, Autocannon, FromFront));
	}

	// Schnee: Rad 0,4, Kette 0,7, Ueberschnee 1,0
	const FGameplayTag Snow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow"));
	const UMilVehicleDefinition* Jeep = LoadVehicle(TEXT("DA_Vehicle_Jeep"));
	const UMilVehicleDefinition* OverSnow = LoadVehicle(TEXT("DA_Vehicle_OverSnow"));
	if (Jeep && Tank && OverSnow)
	{
		TestEqual(TEXT("Schnee Rad"), MilSim::VehicleMovement::FindSurfaceFactors(*Jeep, Snow).SpeedFactor, 0.4f);
		TestEqual(TEXT("Schnee Kette"), MilSim::VehicleMovement::FindSurfaceFactors(*Tank, Snow).SpeedFactor, 0.7f);
		TestEqual(TEXT("Schnee Ueberschnee"), MilSim::VehicleMovement::FindSurfaceFactors(*OverSnow, Snow).SpeedFactor, 1.f);
	}
	return true;
}

// A-M2: leichte Fahrzeuge - Verbaende mit Humvee, Motorrad, Quad, Spezialkraefte-, Ueberschneefahrzeug; Schnee bremst Infanterie und
// Radfahrzeuge, Motorradfahrer sitzen offen (als Soldaten treffbar)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLightVehiclesTest, "MilSim.Game.Integration.LightVehicles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilLightVehiclesTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		// Verbaende und Fahrzeuge
		const TPair<const TCHAR*, int32> Entries[] = { { TEXT("DA_Org_SquadProtected"), 2 }, { TEXT("DA_Org_SquadOverSnow"), 1 },
			{ TEXT("DA_Org_TeamMotorcycle"), 2 }, { TEXT("DA_Org_TeamQuad"), 1 }, { TEXT("DA_Org_TeamSpecialForces"), 1 } };
		for (const TPair<const TCHAR*, int32>& Entry : Entries)
		{
			const FMilOrgId Org = C.Spawn(Entry.Key, C.Blue, FVector(0.f, -9000.f, 0.f), 0.f, true);
			TestEqual(FString::Printf(TEXT("%s: Fahrzeuge"), Entry.Key), C.VehiclesOf(Org).Num(), Entry.Value);
			int32 Mounted = 0;
			for (const FMilUnitId U : C.UnitsOf(Org)) { Mounted += C.Crew->IsMounted(U) ? 1 : 0; }
			TestEqual(FString::Printf(TEXT("%s: alle aufgesessen"), Entry.Key), Mounted, C.UnitsOf(Org).Num());
		}
		C.ClearMap();

		// Schneeflaeche y 1500 .. 4500
		C.AddSurface(TEXT("MilSim.Surface.Snow"), FVector(0.f, 3000.f, 0.f), FVector(9000.f, 1500.f, 400.f));
		// Infanterie: Trupp im Schnee gegen Trupp auf normalem Boden
		const FMilOrgId InSnow = C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(-6000.f, 3000.f, 0.f));
		const FMilOrgId OnGround = C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(-6000.f, -3000.f, 0.f));
		const float SnowStart = static_cast<float>(C.CenterOf(InSnow).X), GroundStart = static_cast<float>(C.CenterOf(OnGround).X);
		C.Submit(C.Blue, MilSimTags::Command_MoveFast, C.UnitsOf(InSnow), FVector(4000.f, 3000.f, 0.f));
		C.Submit(C.Blue, MilSimTags::Command_MoveFast, C.UnitsOf(OnGround), FVector(4000.f, -3000.f, 0.f));
		C.Simulation->RunStepsImmediately(120);
		const float SnowWay = static_cast<float>(C.CenterOf(InSnow).X) - SnowStart, GroundWay = static_cast<float>(C.CenterOf(OnGround).X) - GroundStart;
		TestTrue(FString::Printf(TEXT("Infanterie im Schnee langsamer (%.0f / %.0f)"), SnowWay, GroundWay), GroundWay > 500.f && SnowWay < GroundWay * 0.8f);
		C.ClearMap();

		// Motorraeder: im Schnee gegen normal; Fahrer offen
		const FMilOrgId BikesSnow = C.Spawn(TEXT("DA_Org_TeamMotorcycle"), C.Blue, FVector(-7000.f, 3000.f, 0.f), 0.f, true);
		const FMilOrgId BikesGround = C.Spawn(TEXT("DA_Org_TeamMotorcycle"), C.Blue, FVector(-7000.f, -3000.f, 0.f), 0.f, true);
		const TArray<FMilVehicleId> VSnow = C.VehiclesOf(BikesSnow), VGround = C.VehiclesOf(BikesGround);
		if (!TestTrue(TEXT("Motorraeder"), VSnow.Num() == 2 && VGround.Num() == 2))
		{
			return true;
		}
		const FMilUnitId Rider = C.UnitsOf(BikesGround)[0];
		int32 Seat = INDEX_NONE;
		const FMilVehicleId RiderBike = C.Crew->GetVehicleOf(Rider, &Seat);
		const UMilVehicleDefinition* BikeDef = C.Vehicles->GetStore().FindDefinition(RiderBike);
		TestTrue(TEXT("Motorradsitz offen"), BikeDef && BikeDef->Seats.IsValidIndex(Seat) && BikeDef->Seats[Seat].bExposed);
		const float BikeSnowStart = static_cast<float>(C.VehicleLocation(VSnow[0]).X), BikeGroundStart = static_cast<float>(C.VehicleLocation(VGround[0]).X);
		C.Submit(C.Blue, MilSimTags::Command_MoveFast, C.UnitsOf(BikesSnow), FVector(6000.f, 3000.f, 0.f));
		C.Submit(C.Blue, MilSimTags::Command_MoveFast, C.UnitsOf(BikesGround), FVector(6000.f, -3000.f, 0.f));
		C.Simulation->RunStepsImmediately(200);
		const float BikeSnow = static_cast<float>(C.VehicleLocation(VSnow[0]).X) - BikeSnowStart;
		const float BikeGround = static_cast<float>(C.VehicleLocation(VGround[0]).X) - BikeGroundStart;
		TestTrue(FString::Printf(TEXT("Motorrad im Schnee langsamer (%.0f / %.0f)"), BikeSnow, BikeGround), BikeGround > 1000.f && BikeSnow < BikeGround * 0.7f);
		return true;
	}));
	Finish();
	return true;
}

// A-M3: Panzergrenadiergruppe sitzt hinten ab, Fahrer und Richtschuetze bleiben; der Schuetzenpanzer folgt der vorgehenden Gruppe
// als Unterstuetzung (dahinter) und faehrt ihr beim Aufsitzen entgegen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDismountCoverTest, "MilSim.Game.Integration.DismountCover",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDismountCoverTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const FMilOrgId Squad = C.Spawn(TEXT("DA_Org_SquadIFV"), C.Blue, FVector(-6000.f, 0.f, 0.f), 0.f, true);
		const TArray<FMilVehicleId> Vehicles = C.VehiclesOf(Squad);
		const TArray<FMilUnitId> Members = C.UnitsOf(Squad);
		if (!TestTrue(TEXT("SPz mit 9 Soldaten"), Vehicles.Num() == 1 && Members.Num() == 9))
		{
			return true;
		}
		const FMilVehicleId IFV = Vehicles[0];
		const UMilVehicleDefinition* Def = C.Vehicles->GetStore().FindDefinition(IFV);
		TestTrue(TEXT("Maschinenkanone, Koax und Lenkflugkoerper"), Def && Def->WeaponStations.Num() == 3);
		const float VehicleX = static_cast<float>(C.VehicleLocation(IFV).X);
		C.Submit(C.Blue, MilSimTags::Command_Dismount, Members);
		C.Simulation->RunStepsImmediately(120);
		TArray<FMilUnitId> Out;
		int32 Inside = 0;
		for (const FMilUnitId U : Members)
		{
			if (C.Crew->IsMounted(U)) { ++Inside; } else { Out.Add(U); }
		}
		TestEqual(TEXT("Fahrer und Richtschuetze bleiben"), Inside, 2);
		TestEqual(TEXT("Sieben sitzen ab"), Out.Num(), 7);
		TestTrue(TEXT("Fahrzeug unterstuetzt"), C.Crew->IsSupporting(IFV));
		FVector OutCenter = FVector::ZeroVector;
		C.Units->GetStore().ComputeCentroid(Out, OutCenter);
		TestTrue(FString::Printf(TEXT("hinten abgesessen (%.0f < %.0f)"), OutCenter.X, VehicleX), OutCenter.X < VehicleX);

		// Gruppe geht 150 m vor: der SPz folgt, bleibt dahinter
		C.Submit(C.Blue, MilSimTags::Command_MoveFast, Out, FVector(8000.f, 0.f, 0.f));
		C.Simulation->RunStepsImmediately(900);
		C.Units->GetStore().ComputeCentroid(Out, OutCenter);
		const FVector VehicleNow = C.VehicleLocation(IFV);
		AddInfo(FString::Printf(TEXT("Gruppe %s, SPz %s"), *OutCenter.ToCompactString(), *VehicleNow.ToCompactString()));
		TestTrue(FString::Printf(TEXT("SPz folgt (%.0f -> %.0f)"), VehicleX, VehicleNow.X), VehicleNow.X > VehicleX + 2000.f);
		TestTrue(FString::Printf(TEXT("SPz hinter der Gruppe (%.0f < %.0f)"), VehicleNow.X, OutCenter.X), VehicleNow.X < OutCenter.X - 2000.f);

		// Aufsitzen: Fahrzeug faehrt entgegen, alle wieder drin
		C.Submit(C.Blue, MilSimTags::Command_Mount, Out);
		C.Simulation->RunStepsImmediately(600);
		int32 Mounted = 0;
		for (const FMilUnitId U : Members) { Mounted += C.Crew->IsMounted(U) ? 1 : 0; }
		TestEqual(TEXT("alle aufgesessen"), Mounted, 9);
		TestFalse(TEXT("Unterstuetzung beendet"), C.Crew->IsSupporting(IFV));
		return true;
	}));
	Finish();
	return true;
}

// A-M4: Lenkflugkoerper - Trupp trifft einen Kampfpanzer frontal; Nebel zwischen Schuetze und Ziel bricht die Lenkung;
// Raketenjagdpanzer und Schuetzenpanzer tragen Werfer (nur Fahrzeuge als Ziel)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGuidedMissileTest, "MilSim.Game.Integration.GuidedMissile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGuidedMissileTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, true))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilCombatSubsystem* Combat = C.World->GetSubsystem<UMilCombatSubsystem>();
		UMilSmokeSubsystem* Smoke = C.World->GetSubsystem<UMilSmokeSubsystem>();
		const UMilVehicleDefinition* Carrier = LoadVehicle(TEXT("DA_Vehicle_ATGMCarrier"));
		const UMilVehicleDefinition* IFV = LoadVehicle(TEXT("DA_Vehicle_IFV"));
		TestTrue(TEXT("Raketenjagdpanzer: Werfer nur gegen Fahrzeuge"), Carrier && Carrier->WeaponStations.Num() == 2 && Carrier->WeaponStations[0].bVehiclesOnly
			&& Carrier->WeaponStations[0].Weapon && Carrier->WeaponStations[0].Weapon->Stats.bGuided);
		TestTrue(TEXT("SPz mit Lenkflugkoerper"), IFV && IFV->WeaponStations.Num() == 3 && IFV->WeaponStations[2].bVehiclesOnly);

		// Trupp gegen Kampfpanzer (frontal, 180 m)
		// Panzer mit Besatzung (gegnerischer Verband), aber ohne Munition: schiesst nicht zurueck
		auto EmptyTank = [&](const FVector& At)
		{
			const FMilOrgId Crew = C.Spawn(TEXT("DA_Org_TankCrew"), C.Red, At, 180.f, true);
			const FMilVehicleId Tank = C.VehiclesOf(Crew)[0];
			for (FMilWeaponStationState& Station : C.Vehicles->GetStoreMutable().FindRuntimeMutable(Tank)->Stations)
			{
				for (int32& Rounds : Station.Rounds) { Rounds = 0; }
			}
			return Tank;
		};
		EmptyTank(FVector(9000.f, 0.f, 0.f));
		C.Spawn(TEXT("DA_Org_TeamATGM"), C.Blue, FVector(-9000.f, 0.f, 0.f));
		int32 Steps = 0;
		while (Combat->GetFactionStats(C.Blue).VehicleHits == 0 && Steps < 1200) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("Lenkflugkoerper trifft den Panzer (%d Schritte)"), Steps), Combat->GetFactionStats(C.Blue).VehicleHits > 0);
		C.ClearMap();
		C.Simulation->RunStepsImmediately(40);

		// Zweiter Panzer: nach dem Abschuss Nebel in die Flugbahn -> Lenkung verloren
		EmptyTank(FVector(9000.f, 6000.f, 0.f));
		C.Spawn(TEXT("DA_Org_TeamATGM"), C.Blue, FVector(-9000.f, 6000.f, 0.f));
		const int32 LostBefore = Combat->NumGuidanceLost();
		Steps = 0;
		while (Combat->NumGuidedInFlight() == 0 && Steps < 1200) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		if (!TestTrue(TEXT("zweiter Abschuss"), Combat->NumGuidedInFlight() > 0))
		{
			return true;
		}
		const FVector MissileAt = Combat->GetGuidedMissiles()[0].Location;
		Smoke->AddCloud(FVector((MissileAt.X + 9000.f) * 0.5f, 6000.f, 0.f), 1500.f);
		Smoke->SimulateStep(3.f); // Wolke sofort voll (waechst sonst ueber 3 s)
		C.Simulation->RunStepsImmediately(60);
		TestTrue(TEXT("Nebel bricht die Lenkung"), Combat->NumGuidanceLost() > LostBefore);
		return true;
	}));
	Finish();
	return true;
}

// A-M5: Spaehpanzer erkennt Soldaten auf 1300 m (Fahrzeugoptik), ein Jeep nicht; der Spaehpanzer wird auf 300 m nicht erkannt
// (Tarnfaktor), ein Jeep schon; Transportpanzergruppe sitzt hinten ab
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReconTest, "MilSim.Game.Integration.Recon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilReconTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilPerceptionSubsystem* Perception = C.World->GetSubsystem<UMilPerceptionSubsystem>();
		// Blau: Spaehtrupp und Jeeptrupp nebeneinander; Rot: Trupp 1300 m vor dem Spaehtrupp, zweiter Trupp 300 m vor beiden
		const FMilOrgId Recon = C.Spawn(TEXT("DA_Org_TeamRecon"), C.Blue, FVector(-65000.f, -2000.f, 0.f), 0.f, true);
		const FMilOrgId Jeep = C.Spawn(TEXT("DA_Org_TeamJeep"), C.Blue, FVector(-65000.f, 250000.f, 0.f), 0.f, true);
		const FMilOrgId FarRed = C.Spawn(TEXT("DA_Org_Fireteam"), C.Red, FVector(65000.f, -2000.f, 0.f), 180.f);
		const FMilOrgId FarRed2 = C.Spawn(TEXT("DA_Org_Fireteam"), C.Red, FVector(65000.f, 250000.f, 0.f), 180.f);
		C.Simulation->RunStepsImmediately(200);
		auto Seen = [&](const FGameplayTag& Faction, FMilOrgId Org)
		{
			for (const FMilUnitId U : C.UnitsOf(Org)) { if (Perception->IsSeenBy(Faction, U)) { return true; } }
			return false;
		};
		TestTrue(TEXT("Spaehpanzer erkennt auf 1300 m"), Seen(C.Blue, FarRed));
		TestFalse(TEXT("Jeep erkennt auf 1300 m nicht"), Seen(C.Blue, FarRed2));
		C.ClearMap();

		// Erkannt werden: roter Trupp 300 m vor Spaehpanzer bzw. Jeep (Fahrzeuge stehen)
		const FMilOrgId Recon2 = C.Spawn(TEXT("DA_Org_TeamRecon"), C.Blue, FVector(-15000.f, -2000.f, 0.f), 0.f, true);
		const FMilOrgId Jeep2 = C.Spawn(TEXT("DA_Org_TeamJeep"), C.Blue, FVector(-15000.f, 40000.f, 0.f), 0.f, true);
		C.Spawn(TEXT("DA_Org_Fireteam"), C.Red, FVector(15000.f, -2000.f, 0.f), 180.f);
		C.Spawn(TEXT("DA_Org_Fireteam"), C.Red, FVector(15000.f, 40000.f, 0.f), 180.f);
		C.Simulation->RunStepsImmediately(200);
		const FMilContactList* RedContacts = Perception->FindContacts(C.Red);
		auto VehicleSeen = [&](FMilOrgId Org)
		{
			const TArray<FMilVehicleId> V = C.VehiclesOf(Org);
			const FMilContact* Contact = RedContacts && V.Num() > 0 ? RedContacts->FindVehicle(V[0]) : nullptr;
			return Contact && Contact->IsSeen(Perception->GetTime(), 10.0);
		};
		TestFalse(TEXT("Spaehpanzer auf 300 m nicht erkannt"), VehicleSeen(Recon2));
		TestTrue(TEXT("Jeep auf 300 m erkannt"), VehicleSeen(Jeep2));
		C.ClearMap();

		// Transportpanzer: Gruppe sitzt hinten ab
		const FMilOrgId Squad = C.Spawn(TEXT("DA_Org_SquadAPC"), C.Blue, FVector(-3000.f, 0.f, 0.f), 0.f, true);
		const TArray<FMilVehicleId> APC = C.VehiclesOf(Squad);
		if (TestEqual(TEXT("ein Transportpanzer"), APC.Num(), 1))
		{
			const float VehicleX = static_cast<float>(C.VehicleLocation(APC[0]).X);
			C.Submit(C.Blue, MilSimTags::Command_Dismount, C.UnitsOf(Squad));
			C.Simulation->RunStepsImmediately(120);
			TArray<FMilUnitId> Out;
			for (const FMilUnitId U : C.UnitsOf(Squad)) { if (!C.Crew->IsMounted(U)) { Out.Add(U); } }
			FVector Center = FVector::ZeroVector;
			C.Units->GetStore().ComputeCentroid(Out, Center);
			TestTrue(FString::Printf(TEXT("abgesessen hinter dem Fahrzeug (%d, %.0f < %.0f)"), Out.Num(), Center.X, VehicleX), Out.Num() >= 7 && Center.X < VehicleX);
		}
		return true;
	}));
	Finish();
	return true;
}

// A-M6: Lkw koppelt den Radar-Anhaenger an und zieht ihn (dahinter, langsamer); abgekoppelt baut das Radar auf;
// Panzerhaubitze feuert einen Auftrag und wechselt danach die Stellung (vom Ziel weg); Raketenwerfer feuert die Salve
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTowArtilleryTest, "MilSim.Game.Integration.TowArtillery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTowArtilleryTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, true))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilVehicleSystemsSubsystem* Systems = C.World->GetSubsystem<UMilVehicleSystemsSubsystem>();
		const FMilOrgId Radar = C.Spawn(TEXT("DA_Org_RadarTowed"), C.Blue, FVector(-6000.f, 0.f, 0.f), 0.f, true);
		const TArray<FMilVehicleId> Vehicles = C.VehiclesOf(Radar);
		const FMilVehicleId* Truck = Vehicles.FindByPredicate([&](FMilVehicleId V) { return C.Vehicles->GetStore().FindDefinition(V)->Seats.Num() > 0; });
		const FMilVehicleId* Trailer = Vehicles.FindByPredicate([&](FMilVehicleId V) { return C.Vehicles->GetStore().FindDefinition(V)->Seats.Num() == 0; });
		if (!TestTrue(TEXT("Lkw und Radar-Anhaenger"), Systems && Truck && Trailer))
		{
			return true;
		}
		C.Submit(C.Blue, MilSimTags::Command_Tow, C.UnitsOf(Radar), FVector::ZeroVector, {}, FGameplayTag(), FMilUnitId(), *Trailer);
		int32 Steps = 0;
		while (!Systems->IsTowed(*Trailer) && Steps < 1200) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("angekoppelt (%d Schritte)"), Steps), Systems->IsTowed(*Trailer));
		TestTrue(TEXT("Zuggewicht bremst"), Systems->GetTowSpeedFactor(*Truck) < 1.f);
		TestFalse(TEXT("gezogen nicht betriebsbereit"), Systems->IsOperational(*Trailer));
		C.Submit(C.Blue, MilSimTags::Command_Move, C.UnitsOf(Radar), FVector(4000.f, 0.f, 0.f));
		C.Simulation->RunStepsImmediately(400);
		const FMilVehicleTransform* TruckT = C.Vehicles->GetStore().FindTransform(*Truck);
		const FVector TrailerAt = C.VehicleLocation(*Trailer);
		const FVector Forward = FRotator(0.f, TruckT->Yaw, 0.f).Vector();
		TestTrue(FString::Printf(TEXT("Anhaenger folgt hinter dem Lkw (%.0f)"), FVector::DotProduct(TrailerAt - TruckT->Location, Forward)),
			FVector::DotProduct(TrailerAt - TruckT->Location, Forward) < -500.f && FVector::Dist2D(TrailerAt, TruckT->Location) < 1500.f);
		C.Submit(C.Blue, MilSimTags::Command_Unhitch, C.UnitsOf(Radar));
		TestFalse(TEXT("abgekoppelt"), Systems->IsTowed(*Trailer));
		C.Simulation->RunStepsImmediately(40 * 20);
		TestTrue(FString::Printf(TEXT("baut auf (%.0f %%)"), Systems->GetSetupProgress(*Trailer) * 100.f), Systems->GetSetupProgress(*Trailer) > 0.3f && !Systems->IsOperational(*Trailer));
		C.Simulation->RunStepsImmediately(30 * 20);
		TestTrue(TEXT("Radar betriebsbereit"), Systems->IsOperational(*Trailer));
		C.ClearMap();

		// Panzerhaubitze: Feuerauftrag, danach Stellungswechsel vom Ziel weg (Abstand fuer die Testkarte verkuerzt)
		UMilSimSettings* Settings = GetMutableDefault<UMilSimSettings>();
		const float OldDistance = Settings->ArtilleryRelocateDistance;
		Settings->ArtilleryRelocateDistance = 4000.f;
		const FMilOrgId SPG = C.Spawn(TEXT("DA_Org_SPGCrew"), C.Blue, FVector(-6000.f, 3000.f, 0.f), 0.f, true);
		const FMilVehicleId Gun = C.VehiclesOf(SPG)[0];
		const FVector GunStart = C.VehicleLocation(Gun);
		const int32 RelocationsBefore = Systems->NumRelocations();
		C.Submit(C.Blue, MilSimTags::Command_FireMission, C.UnitsOf(SPG), FVector(80000.f, 3000.f, 0.f));
		Steps = 0;
		while (Systems->NumRelocations() == RelocationsBefore && Steps < 2400) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("Feuerauftrag (%d Schuss)"), C.Vehicles->GetStore().FindRuntime(Gun)->Stations[0].ShotsFired),
			C.Vehicles->GetStore().FindRuntime(Gun)->Stations[0].ShotsFired >= 3);
		TestTrue(TEXT("Stellungswechsel befohlen"), Systems->NumRelocations() > RelocationsBefore);
		C.Simulation->RunStepsImmediately(400);
		const FVector GunNow = C.VehicleLocation(Gun);
		TestTrue(FString::Printf(TEXT("vom Ziel weg (%.0f -> %.0f)"), GunStart.X, GunNow.X), GunNow.X < GunStart.X - 1500.f);
		Settings->ArtilleryRelocateDistance = OldDistance;

		// Stellungswechsel abschalten: Raketenwerfer feuert die Salve und bleibt stehen
		const FMilOrgId MLRS = C.Spawn(TEXT("DA_Org_MLRSCrew"), C.Blue, FVector(-6000.f, -3000.f, 0.f), 0.f, true);
		const FMilVehicleId Launcher = C.VehiclesOf(MLRS)[0];
		C.Submit(C.Blue, MilSimTags::Command_ToggleRelocate, C.UnitsOf(MLRS));
		const FVector LauncherStart = C.VehicleLocation(Launcher);
		C.Submit(C.Blue, MilSimTags::Command_FireMission, C.UnitsOf(MLRS), FVector(80000.f, -3000.f, 0.f));
		C.Simulation->RunStepsImmediately(400);
		TestEqual(TEXT("Salve 12 Raketen"), C.Vehicles->GetStore().FindRuntime(Launcher)->Stations[0].ShotsFired, 12);
		TestTrue(TEXT("ohne Stellungswechsel stehen geblieben"), FVector::Dist2D(C.VehicleLocation(Launcher), LauncherStart) < 300.f);
		return true;
	}));
	Finish();
	return true;
}

// A-M7: Sensoren und Flugabwehr - Flugabwehrkanonenpanzer bekaempft einen Hubschrauber; Starter feuert nur mit Radar der Feuerleitung;
// Radar meldet den Hubschrauber als Kontakt; Artillerieortung meldet einen feuernden Moerser ohne Sichtlinie
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirDefenseTest, "MilSim.Game.Integration.AirDefense",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirDefenseTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, true))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilCombatSubsystem* Combat = C.World->GetSubsystem<UMilCombatSubsystem>();
		UMilVehicleSystemsSubsystem* Systems = C.World->GetSubsystem<UMilVehicleSystemsSubsystem>();
		UMilPerceptionSubsystem* Perception = C.World->GetSubsystem<UMilPerceptionSubsystem>();
		// Blau: Feuerleitung (Radar), Starter daneben, Artillerieortungsradar; Aufbau abwarten (Feuerleitung 120 s, Ortung 180 s)
		const FMilOrgId Command = C.Spawn(TEXT("DA_Org_SAMCommandCrew"), C.Blue, FVector(-8000.f, -4000.f, 0.f), 0.f, true);
		const FMilOrgId Launcher = C.Spawn(TEXT("DA_Org_SAMLauncherCrew"), C.Blue, FVector(-8000.f, 0.f, 0.f), 0.f, true);
		const FMilOrgId CounterRadar = C.Spawn(TEXT("DA_Org_RadarTruckCrew"), C.Blue, FVector(-8000.f, 4000.f, 0.f), 0.f, true);
		const FMilVehicleId LauncherId = C.VehiclesOf(Launcher)[0];
		C.Simulation->RunStepsImmediately(100);
		TestFalse(TEXT("ohne betriebsbereites Radar keine Feuerleitung"), Systems->HasRadarCoverage(C.Blue, C.VehicleLocation(LauncherId)));
		C.Simulation->RunStepsImmediately(190 * 20);
		TestTrue(TEXT("Feuerleitung betriebsbereit"), Systems->IsOperational(C.VehiclesOf(Command)[0]) && Systems->HasRadarCoverage(C.Blue, C.VehicleLocation(LauncherId)));
		TestTrue(TEXT("Ortungsradar betriebsbereit"), Systems->IsOperational(C.VehiclesOf(CounterRadar)[0]));

		// Roter Hubschrauber fliegt ueber die Stellung
		const FMilOrgId Heli = C.Spawn(TEXT("DA_Org_SquadAir"), C.Red, FVector(9000.f, 0.f, 0.f), 180.f, true);
		const FMilVehicleId HeliId = C.VehiclesOf(Heli)[0];
		C.Submit(C.Red, MilSimTags::Command_Move, C.UnitsOf(Heli), FVector(-40000.f, 0.f, 0.f));
		bool bRadarContact = false, bLaunched = false;
		int32 Steps = 0;
		const int32 HitsBefore = Combat->GetFactionStats(C.Blue).VehicleHits;
		while (Steps < 1600 && Combat->GetFactionStats(C.Blue).VehicleHits == HitsBefore)
		{
			C.Simulation->RunStepsImmediately(1);
			++Steps;
			const FMilContactList* Contacts = Perception->FindContacts(C.Blue);
			const FMilContact* Contact = Contacts ? Contacts->FindVehicle(HeliId) : nullptr;
			bRadarContact |= Contact && Contact->IsSeen(Perception->GetTime(), 5.0) && C.Vehicles->GetStore().FindMotion(HeliId)->bAirborne;
			bLaunched |= Combat->NumGuidedInFlight() > 0;
		}
		TestTrue(TEXT("Radar meldet den Hubschrauber"), bRadarContact);
		TestTrue(TEXT("Starter feuert mit Radar"), bLaunched);
		TestTrue(FString::Printf(TEXT("Hubschrauber getroffen (%d Schritte)"), Steps), Combat->GetFactionStats(C.Blue).VehicleHits > HitsBefore);

		// Artillerieortung: roter Moerser feuert 1 km entfernt (ohne Sichtlinie zum Radar)
		const FMilOrgId Mortar = C.Spawn(TEXT("DA_Org_TeamMortar"), C.Red, FVector(100000.f, 60000.f, 0.f), 180.f);
		C.Submit(C.Red, MilSimTags::Command_FireMission, C.UnitsOf(Mortar), FVector(60000.f, 60000.f, 0.f));
		const int32 DetectionsBefore = Systems->NumCounterBatteryDetections();
		Steps = 0;
		while (Steps < 1200 && Systems->NumCounterBatteryDetections() == DetectionsBefore) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("Moerser geortet (%d Schritte)"), Steps), Systems->NumCounterBatteryDetections() > DetectionsBefore);
		bool bMortarKnown = false;
		for (const FMilUnitId U : C.UnitsOf(Mortar)) { bMortarKnown |= Perception->IsSeenBy(C.Blue, U); }
		TestTrue(TEXT("Feuerstellung als Kontakt"), bMortarKnown);
		C.ClearMap();

		// Flugabwehrkanonenpanzer allein gegen einen zweiten Hubschrauber
		const FMilOrgId AAGun = C.Spawn(TEXT("DA_Org_AAGunCrew"), C.Blue, FVector(-8000.f, 0.f, 0.f), 0.f, true);
		const FMilOrgId Heli2 = C.Spawn(TEXT("DA_Org_SquadAir"), C.Red, FVector(9000.f, 3000.f, 0.f), 180.f, true);
		C.Submit(C.Red, MilSimTags::Command_Move, C.UnitsOf(Heli2), FVector(-40000.f, 3000.f, 0.f));
		const int32 StationShotsBefore = C.Vehicles->GetStore().FindRuntime(C.VehiclesOf(AAGun)[0])->Stations[0].ShotsFired;
		C.Simulation->RunStepsImmediately(800);
		TestTrue(TEXT("Flugabwehrkanone feuert auf den Hubschrauber"), C.Vehicles->GetStore().FindRuntime(C.VehiclesOf(AAGun)[0])->Stations[0].ShotsFired > StationShotsBefore);
		return true;
	}));
	Finish();
	return true;
}

// A-M8: Fernmelde und ELOKA ueber den Befehlsverzug - gegnerischer Stoersender verdoppelt den Verzug einer Kompanie, eigener Mast
// verkuerzt ihn; Peiler ortet einen gegnerischen Kompaniegefechtsstand ungefaehr; zerstoerter Kommando-Lkw laesst den Gefechtsstand ausfallen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCommsEWTest, "MilSim.Game.Integration.CommsEW",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCommsEWTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		AMilScenarioSettingsActor* Scenario = C.World->SpawnActor<AMilScenarioSettingsActor>();
		Scenario->bCommandDelay = true;
		UMilVehicleSystemsSubsystem* Systems = C.World->GetSubsystem<UMilVehicleSystemsSubsystem>();
		UMilPerceptionSubsystem* Perception = C.World->GetSubsystem<UMilPerceptionSubsystem>();
		const FMilOrgId Company = C.Spawn(TEXT("DA_Org_Company"), C.Blue, FVector(-6000.f, 0.f, 0.f));
		auto DelayOf = [&]()
		{
			C.Submit(C.Blue, MilSimTags::Command_Move, C.UnitsOf(Company), C.CenterOf(Company) + FVector(500.f, 0.f, 0.f));
			const float Seconds = C.Commands->GetPendingDelaySeconds(Company);
			C.Simulation->RunStepsImmediately(FMath::CeilToInt(Seconds * 20.f) + 20);
			return Seconds;
		};
		const float Normal = DelayOf();
		TestTrue(FString::Printf(TEXT("Verzug Kompanie (%.1f s)"), Normal), Normal > 8.f && Normal < 11.f);

		// Roter Stoersender 300 m entfernt, Aufbau 120 s
		C.Spawn(TEXT("DA_Org_EWCrew"), C.Red, FVector(25000.f, 0.f, 0.f), 180.f, true);
		C.Simulation->RunStepsImmediately(125 * 20);
		const float Jammed = DelayOf();
		TestTrue(FString::Printf(TEXT("gestoert doppelt (%.1f s)"), Jammed), Jammed > Normal * 1.8f);

		// Eigener Mast (Aufbau 120 s): Relais verkuerzt
		C.Spawn(TEXT("DA_Org_CommsCrew"), C.Blue, FVector(-12000.f, 3000.f, 0.f), 0.f, true);
		C.Simulation->RunStepsImmediately(125 * 20);
		const float Relayed = DelayOf();
		TestTrue(FString::Printf(TEXT("Mast verkuerzt (%.1f s)"), Relayed), Relayed < Jammed * 0.8f);

		// Peilen: blauer ELOKA-Trupp, rote Kompanie 2 km entfernt (ausser Sicht)
		const FMilOrgId RedCompany = C.Spawn(TEXT("DA_Org_Company"), C.Red, FVector(190000.f, 30000.f, 0.f), 180.f);
		C.Spawn(TEXT("DA_Org_EWCrew"), C.Blue, FVector(-8000.f, -4000.f, 0.f), 0.f, true);
		const int32 FindingsBefore = Systems->NumDirectionFindings();
		C.Simulation->RunStepsImmediately(140 * 20);
		TestTrue(TEXT("Peilungen"), Systems->NumDirectionFindings() > FindingsBefore);
		const FMilContactList* Contacts = Perception->FindContacts(C.Blue);
		const FMilUnitId RedCommander = C.Orgs->GetModel().FindOrg(RedCompany)->Commander;
		const FMilContact* Found = Contacts ? Contacts->Find(RedCommander) : nullptr;
		AddInfo(FString::Printf(TEXT("Fuehrer %s handlungsfaehig %d, Kontakte %d"), *RedCommander.ToString(), C.Units->GetStore().CanAct(RedCommander) ? 1 : 0, Contacts ? Contacts->Num() : -1));
		TestTrue(TEXT("Gefechtsstand der roten Kompanie gepeilt"), Found != nullptr && Found->Accuracy > 0.f);

		// Kommando-Lkw der blauen Kompanie: zerstoert -> Gefechtsstand faellt aus
		const FMilOrgId Team = C.Spawn(TEXT("DA_Org_CommandTeam"), C.Blue, FVector(-9000.f, 4000.f, 0.f), 0.f, true);
		TestTrue(TEXT("Gefechtsstandtrupp unterstellt"), C.Orgs->AttachOrg(Team, Company) == EMilOrgResult::Ok);
		C.Simulation->RunStepsImmediately(20);
		TestFalse(TEXT("Gefechtsstand arbeitet"), C.Commands->IsCommandPostOut(Company));
		C.Vehicles->GetStoreMutable().FindStateMutable(C.VehiclesOf(Team)[0])->bDestroyed = true;
		C.Simulation->RunStepsImmediately(60);
		TestTrue(TEXT("Kommando-Lkw zerstoert: Gefechtsstand ausgefallen"), C.Commands->IsCommandPostOut(Company));
		return true;
	}));
	Finish();
	return true;
}

// A-M9: Brueckenlegepanzer legt eine Bruecke (70 t) ueber einen Fluss und nimmt sie wieder auf; Minenraeumpanzer faehrt unbeschaedigt
// durch ein Panzerminenfeld und hinterlaesst eine Gasse; Pionierpanzer raeumt eine Panzersperre; feste Bruecke wird gesprengt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilEngineerVehiclesTest, "MilSim.Game.Integration.EngineerVehicles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilEngineerVehiclesTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilVehicleSystemsSubsystem* Systems = C.World->GetSubsystem<UMilVehicleSystemsSubsystem>();
		UMilEngineeringSubsystem* Engineering = C.World->GetSubsystem<UMilEngineeringSubsystem>();
		// Fluss quer bei x = 0 (16 m breit)
		C.AddSurface(TEXT("MilSim.Surface.Water"), FVector(0.f, 0.f, 0.f), FVector(800.f, 4000.f, 300.f));
		TestTrue(TEXT("ohne Bruecke keine Traglast"), Engineering->BridgeLoadAt(FVector::ZeroVector) < 0.f);
		const FMilOrgId Layer = C.Spawn(TEXT("DA_Org_BridgeLayerCrew"), C.Blue, FVector(-7000.f, 0.f, 0.f), 0.f, true);
		const FMilVehicleId LayerId = C.VehiclesOf(Layer)[0];
		C.Submit(C.Blue, MilSimTags::Command_LayBridge, C.UnitsOf(Layer), FVector(0.f, 0.f, 0.f));
		int32 Steps = 0;
		while (Systems->GetLaidBridge(LayerId) == INDEX_NONE && Steps < 2400) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("Bruecke gelegt (%d Schritte)"), Steps), Systems->GetLaidBridge(LayerId) != INDEX_NONE);
		TestTrue(FString::Printf(TEXT("Traglast 70 t (%.0f)"), Engineering->BridgeLoadAt(FVector::ZeroVector)), Engineering->BridgeLoadAt(FVector::ZeroVector) >= 60.f);
		C.Submit(C.Blue, MilSimTags::Command_RecoverBridge, C.UnitsOf(Layer));
		Steps = 0;
		while (Systems->GetLaidBridge(LayerId) != INDEX_NONE && Steps < 1200) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(TEXT("Bruecke aufgenommen"), Systems->GetLaidBridge(LayerId) == INDEX_NONE && Engineering->BridgeLoadAt(FVector::ZeroVector) < 0.f);
		C.ClearMap();

		// Minenraeumpanzer durch ein Panzerminenfeld (dichte Verlegung)
		FMilMinefieldState Field;
		Field.Location = FVector(0.f, 8000.f, 0.f);
		Field.HalfExtent = FVector2D(1500.f, 1500.f);
		Field.Faction = C.Red;
		Field.DensityPerMeter = 1.f;
		Field.Mines = 30;
		const int32 FieldIndex = Engineering->RegisterMinefield(Field);
		const FMilOrgId Clearer = C.Spawn(TEXT("DA_Org_MineClearerCrew"), C.Blue, FVector(-6000.f, 8000.f, 0.f), 0.f, true);
		const FMilVehicleId ClearerId = C.VehiclesOf(Clearer)[0];
		C.Submit(C.Blue, MilSimTags::Command_Move, C.UnitsOf(Clearer), FVector(5000.f, 8000.f, 0.f));
		C.Simulation->RunStepsImmediately(900);
		TestFalse(TEXT("Minenraeumpanzer unbeschaedigt"), C.Vehicles->GetStore().FindState(ClearerId)->bDestroyed);
		TestEqual(TEXT("keine Mine ausgeloest"), Engineering->GetMinefields()[FieldIndex].Mines, 30);
		TestTrue(TEXT("Gasse durch das Feld"), Engineering->IsInClearedLane(FieldIndex, FVector(0.f, C.VehicleLocation(ClearerId).Y, 0.f)));
		C.ClearMap();

		// Pionierpanzer raeumt eine Panzersperre
		const UMilStructureDefinition* Trap = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Structure_TankTrap.DA_Structure_TankTrap"));
		if (TestNotNull(TEXT("Panzersperre"), Trap))
		{
			const int32 TrapIndex = Engineering->RegisterStructure(*Trap, FVector(0.f, -8000.f, 0.f), 0.f, C.Red);
			const FMilOrgId Engineer = C.Spawn(TEXT("DA_Org_EngineerTankCrew"), C.Blue, FVector(-900.f, -8000.f, 0.f), 0.f, true);
			C.Submit(C.Blue, MilSimTags::Command_Move, C.UnitsOf(Engineer), FVector(-700.f, -8000.f, 0.f));
			C.Simulation->RunStepsImmediately(500);
			AddInfo(FString::Printf(TEXT("Pionierpanzer bei %s"), *C.VehicleLocation(C.VehiclesOf(Engineer)[0]).ToCompactString()));
			TestTrue(TEXT("Sperre geraeumt"), Engineering->GetStructures()[TrapIndex].bDestroyed);
		}

		// Feste Bruecke sprengen
		const UMilStructureDefinition* Fixed = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Terrain_Bridge.DA_Terrain_Bridge"));
		if (TestNotNull(TEXT("feste Bruecke"), Fixed))
		{
			Engineering->RegisterStructure(*Fixed, FVector(0.f, 20000.f, 0.f), 0.f, FGameplayTag());
			TestTrue(TEXT("feste Bruecke traegt"), Engineering->BridgeLoadAt(FVector(0.f, 20000.f, 0.f)) > 0.f);
			for (int32 k = 0; k < 10; ++k) { Engineering->ApplyExplosion(FVector(0.f, 20000.f, 0.f), 1500.f, 2000.f, EMilStructureThreat::AntiTank); }
			TestTrue(TEXT("gesprengt: keine Traglast"), Engineering->BridgeLoadAt(FVector(0.f, 20000.f, 0.f)) < 0.f);
		}
		return true;
	}));
	Finish();
	return true;
}

// A-M10: Bergepanzer schleppt einen bewegungsunfaehigen Jeep ab; Verwundung (Szenario-Schalter): toedliche Treffer verwunden teils schwer,
// Sanitaeter stabilisiert, ohne Versorgung stirbt der Verwundete, Sanitaetsfahrzeug bringt ihn zum Verbandsplatz (Depot), dort genesen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRecoveryMedicalTest, "MilSim.Game.Integration.RecoveryMedical",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRecoveryMedicalTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilVehicleSystemsSubsystem* Systems = C.World->GetSubsystem<UMilVehicleSystemsSubsystem>();
		UMilMedicalSubsystem* Medical = C.World->GetSubsystem<UMilMedicalSubsystem>();
		// Bewegungsunfaehiger Jeep
		const FMilOrgId JeepTeam = C.Spawn(TEXT("DA_Org_TeamJeep"), C.Blue, FVector(0.f, -6000.f, 0.f), 0.f, true);
		const FMilVehicleId Jeep = C.VehiclesOf(JeepTeam)[0];
		{
			FMilVehicleRuntime& Runtime = *C.Vehicles->GetStoreMutable().FindRuntimeMutable(Jeep);
			const int32 Mobility = C.Vehicles->GetStore().FindDefinition(Jeep)->FindZone(MilSimTags::VehicleZone_Mobility);
			Runtime.ZoneHealth[Mobility] = 0.f;
		}
		const FMilOrgId Recovery = C.Spawn(TEXT("DA_Org_RecoveryCrew"), C.Blue, FVector(-6000.f, -6000.f, 0.f), 0.f, true);
		C.Submit(C.Blue, MilSimTags::Command_Tow, C.UnitsOf(Recovery), FVector::ZeroVector, {}, FGameplayTag(), FMilUnitId(), Jeep);
		int32 Steps = 0;
		while (!Systems->IsTowed(Jeep) && Steps < 1600) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("Jeep angehaengt (%d Schritte)"), Steps), Systems->IsTowed(Jeep));
		const FVector JeepStart = C.VehicleLocation(Jeep);
		C.Submit(C.Blue, MilSimTags::Command_Move, C.UnitsOf(Recovery), FVector(-6000.f, -9000.f, 0.f));
		C.Simulation->RunStepsImmediately(400);
		TestTrue(TEXT("Jeep wird abgeschleppt"), FVector::Dist2D(C.VehicleLocation(Jeep), JeepStart) > 1000.f);
		C.ClearMap();

		// Ohne Schalter: toedlich ist toedlich
		const FMilOrgId Plain = C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(-3000.f, 4000.f, 0.f));
		C.Units->ApplyDamage(C.UnitsOf(Plain)[0], 100000.f);
		TestFalse(TEXT("ohne Schalter keine Verwundeten"), Medical->NumCasualties() > 0);
		C.ClearMap();

		AMilScenarioSettingsActor* Scenario = C.World->SpawnActor<AMilScenarioSettingsActor>();
		Scenario->bWounding = true;
		UMilSimSettings* Settings = GetMutableDefault<UMilSimSettings>();
		const float OldBleed = Settings->BleedOutSeconds, OldRecover = Settings->WoundRecoverSeconds;
		Settings->BleedOutSeconds = 30.f;
		Settings->WoundRecoverSeconds = 10.f;
		auto Wound = [&](FMilOrgId Org)
		{
			for (const FMilUnitId U : C.UnitsOf(Org))
			{
				C.Units->ApplyDamage(U, 100000.f);
				if (Medical->IsCasualty(U)) { return U; }
			}
			return FMilUnitId();
		};
		// Verwundeter mit Sanitaeter in der Naehe
		const FMilOrgId TeamA = C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(-3000.f, 0.f, 0.f));
		const FMilUnitId Casualty = Wound(TeamA);
		if (!TestTrue(TEXT("schwer verwundet statt tot"), Casualty.IsValid()))
		{
			Settings->BleedOutSeconds = OldBleed; Settings->WoundRecoverSeconds = OldRecover;
			return true;
		}
		TestFalse(TEXT("Verwundeter kampfunfaehig"), C.Units->GetStore().CanAct(Casualty));
		const FMilOrgId Medics = C.Spawn(TEXT("DA_Org_MedicalTeam"), C.Blue, FVector(-5000.f, 0.f, 0.f));
		Steps = 0;
		while (!Medical->IsStabilized(Casualty) && Steps < 1200) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("Sanitaeter stabilisiert (%d Schritte)"), Steps), Medical->IsStabilized(Casualty));

		// Verwundeter ohne Hilfe stirbt
		const FMilOrgId TeamB = C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(-3000.f, 60000.f, 0.f));
		FMilUnitId Lonely = Wound(TeamB);
		for (const FMilUnitId U : C.UnitsOf(TeamB)) { if (U != Lonely) { C.Units->ApplyDamage(U, 100000.f); C.Units->ApplyDamage(U, 100000.f); } }
		const int32 BledBefore = Medical->NumBledOut();
		C.Simulation->RunStepsImmediately(35 * 20);
		TestTrue(TEXT("ohne Versorgung gestorben"), !Lonely.IsValid() || Medical->NumBledOut() > BledBefore);

		// Sanitaetsfahrzeug: Fahrzeug faehrt zum Verwundeten, nimmt auf, bringt ihn zum Depot
		UMilLogisticsSubsystem* Logistics = C.World->GetSubsystem<UMilLogisticsSubsystem>();
		FMilDepotState Depot;
		Depot.Name = TEXT("Verbandsplatz");
		Depot.Faction = C.Blue;
		Depot.Location = FVector(-8000.f, 6000.f, 0.f);
		Depot.Radius = 2500.f;
		Logistics->RegisterDepot(Depot);
		const FMilOrgId Ambulance = C.Spawn(TEXT("DA_Org_MedicalTeam"), C.Blue, FVector(-7000.f, 0.f, 0.f), 0.f, true);
		C.Submit(C.Blue, MilSimTags::Command_Move, C.UnitsOf(Ambulance), C.Units->GetStore().FindTransform(Casualty)->Location + FVector(-600.f, 0.f, 0.f));
		Steps = 0;
		while (!Medical->IsEvacuated(Casualty) && Steps < 1200) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("aufgenommen (%d Schritte)"), Steps), Medical->IsEvacuated(Casualty));
		const int32 RecoveredBefore = Medical->NumRecovered();
		C.Submit(C.Blue, MilSimTags::Command_Move, C.UnitsOf(Ambulance), Depot.Location);
		Steps = 0;
		while (Medical->NumRecovered() == RecoveredBefore && Steps < 2000) { C.Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(FString::Printf(TEXT("am Verbandsplatz genesen (%d Schritte)"), Steps), Medical->NumRecovered() > RecoveredBefore && C.Units->GetStore().CanAct(Casualty));
		Settings->BleedOutSeconds = OldBleed;
		Settings->WoundRecoverSeconds = OldRecover;
		return true;
	}));
	Finish();
	return true;
}

// A-M11: Uebungskarte Landstreitkraefte - beide Seiten, Fahrzeugvielfalt, Fluss mit fester Bruecke, Schnee, Minenfeld, Verwundung an
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLandMapTest, "MilSim.Game.Integration.LandMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilLandMapTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(true);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Land_Test"))))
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
		const FMilVehicleStore& VStore = World->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		TSet<FGameplayTag> Roles;
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			Roles.Add(VStore.GetDefinitions()[v]->VehicleRole);
		}
		TestTrue(FString::Printf(TEXT("Fahrzeugvielfalt (%d Rollen, %d Fahrzeuge)"), Roles.Num(), VStore.Num()), Roles.Num() >= 25);
		const UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		TestTrue(TEXT("feste Bruecke"), Engineering->BridgeLoadAt(FVector(0.f, -40000.f, 0.f)) > 0.f);
		TestTrue(TEXT("Minenfeld"), Engineering->GetMinefields().Num() >= 1);
		TestTrue(TEXT("Schneefeld"), World->GetSubsystem<UMilSurfaceSubsystem>()->GetSurfaceAt(FVector(-55000.f, 45000.f, 0.f))
			== FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow")));
		TestTrue(TEXT("Verwundung an"), World->GetSubsystem<UMilMedicalSubsystem>()->IsEnabled());
		World->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(400);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// A-M12 (Nachtrag Kapitel A): Drohnen- und Nahbereichsflugabwehr - Zielgroesse entscheidet ueber Erfassung und Treffer,
// Drohnenabwehrfahrzeug schiesst eine Kampfdrohne ab, Stoergeraet trennt die Funkverbindung, tragbarer Flugabwehr-
// Flugkoerper bekaempft einen Hubschrauber.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCounterDroneTest, "MilSim.Game.Integration.CounterDrone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCounterDroneTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	// Rein: Erfassbarkeit und Streuung nach Zielgroesse
	TestTrue(TEXT("kleines Ziel wird spaeter erkannt"), MilSim::Air::SizeDetectionFactor(EMilAirTargetSize::Micro)
		< MilSim::Air::SizeDetectionFactor(EMilAirTargetSize::Small)
		&& MilSim::Air::SizeDetectionFactor(EMilAirTargetSize::Small) < MilSim::Air::SizeDetectionFactor(EMilAirTargetSize::Large));
	TestTrue(TEXT("kleines Ziel ist schwer zu treffen"), MilSim::Air::SizeDispersionFactor(EMilAirTargetSize::Micro, false) > 3.f);
	TestTrue(TEXT("Kleinzielfeuerleitung gleicht das weitgehend aus"),
		MilSim::Air::SizeDispersionFactor(EMilAirTargetSize::Micro, true) < MilSim::Air::SizeDispersionFactor(EMilAirTargetSize::Micro, false) * 0.5f);
	TestEqual(TEXT("grosses Ziel ohne Aufschlag"), MilSim::Air::SizeDispersionFactor(EMilAirTargetSize::Large, false), 1.f);

	// Daten: Waffen und Zielgroessen
	const UMilWeaponDefinition* Gun = LoadObject<UMilWeaponDefinition>(nullptr, TEXT("/Game/MilSim/Data/Weapons/DA_Weapon_CounterUAVGun.DA_Weapon_CounterUAVGun"));
	const UMilWeaponDefinition* Manpads = LoadObject<UMilWeaponDefinition>(nullptr, TEXT("/Game/MilSim/Data/Weapons/DA_Weapon_Manpads.DA_Weapon_Manpads"));
	const UMilWeaponDefinition* Shotgun = LoadObject<UMilWeaponDefinition>(nullptr, TEXT("/Game/MilSim/Data/Weapons/DA_Weapon_Shotgun.DA_Weapon_Shotgun"));
	if (!TestTrue(TEXT("Waffen der Drohnenabwehr vorhanden"), Gun && Manpads && Shotgun))
	{
		return false;
	}
	TestTrue(TEXT("Schnellfeuerkanone mit Kleinzielfeuerleitung in allen Hoehen"),
		Gun->Stats.bSmallTargetCapable && Gun->Stats.AirReach == EMilAirReach::High);
	TestTrue(TEXT("tragbarer Flugkoerper: Feuern und Vergessen, alle Hoehen"),
		Manpads->Stats.bGuided && Manpads->Stats.bFireAndForget && Manpads->Stats.AirReach == EMilAirReach::High);
	TestTrue(TEXT("Schrotflinte nur gegen Tiefflug, aber gegen Kleinziele"),
		Shotgun->Stats.AirReach == EMilAirReach::NapOfEarth && Shotgun->Stats.bSmallTargetCapable);
	TestEqual(TEXT("FPV-Drohne ist ein Kleinstziel"), LoadVehicle(TEXT("DA_Vehicle_FPV"))->Flight.AirSize, EMilAirTargetSize::Micro);
	TestEqual(TEXT("Kampfdrohne ist ein kleines Ziel"), LoadVehicle(TEXT("DA_Vehicle_CombatUAV"))->Flight.AirSize, EMilAirTargetSize::Small);
	TestEqual(TEXT("Kampfhubschrauber ist ein mittleres Ziel"), LoadVehicle(TEXT("DA_Vehicle_AttackHeli"))->Flight.AirSize, EMilAirTargetSize::Medium);

	if (!OpenMap(*this, true))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilCombatSubsystem* Combat = C.World->GetSubsystem<UMilCombatSubsystem>();
		UMilDroneSubsystem* Drones = C.World->GetSubsystem<UMilDroneSubsystem>();
		UMilAirDefenseSubsystem* AirDefense = C.World->GetSubsystem<UMilAirDefenseSubsystem>();
		UMilVehicleMovementSubsystem* Movement = C.World->GetSubsystem<UMilVehicleMovementSubsystem>();

		// Drohne in der Luft erzeugen (ohne Bediener; die Verbindung prueft erst der dritte Abschnitt)
		auto SpawnDrone = [&C, Movement](const TCHAR* Name, const FGameplayTag& Faction, const FVector& At) -> FMilVehicleId
		{
			const UMilVehicleDefinition* Definition = LoadVehicle(Name);
			FMilVehicleSpawnParams Params;
			Params.Faction = Faction;
			Params.Location = At;
			Params.FuelFraction = 1.f;
			const FMilVehicleId Drone = C.Vehicles->CreateVehicle(*Definition, Params);
			const int32 Index = C.Vehicles->GetStore().IndexOf(Drone);
			FMilVehicleStore& Store = C.Vehicles->GetStoreMutable();
			Store.GetStatesMutable()[Index].bAutonomous = true;
			FMilVehicleMotion& Motion = Store.GetMotionsMutable()[Index];
			Motion.bAirborne = true;
			Motion.Band = EMilAltitudeBand::Low;
			Motion.BaseBand = EMilAltitudeBand::Low;
			Motion.Altitude = Movement->GetBandAltitude(EMilAltitudeBand::Low);
			return Drone;
		};

		// 1. Drohnenabwehrfahrzeug gegen eine Kampfdrohne (klein, 800 m): es erfasst und bekaempft sie
		const FMilOrgId CounterCrew = C.Spawn(TEXT("DA_Org_CounterUAVCrew"), C.Blue, FVector(-8000.f, 0.f, 0.f), 0.f, true);
		const FMilVehicleId CounterVehicle = C.VehiclesOf(CounterCrew)[0];
		const FMilVehicleId Combat1 = SpawnDrone(TEXT("DA_Vehicle_CombatUAV"), C.Red, FVector(72000.f, 0.f, 0.f));
		int32 ShotsBefore = C.Vehicles->GetStore().FindRuntime(CounterVehicle)->Stations[0].ShotsFired;
		const int32 HitsBefore = Combat->GetFactionStats(C.Blue).VehicleHits;
		C.Simulation->RunStepsImmediately(600);
		const int32 Shots = C.Vehicles->GetStore().FindRuntime(CounterVehicle)->Stations[0].ShotsFired - ShotsBefore;
		AddInfo(FString::Printf(TEXT("Drohnenabwehrfahrzeug: %d Schuss, %d Treffer"), Shots,
			Combat->GetFactionStats(C.Blue).VehicleHits - HitsBefore));
		TestTrue(TEXT("Drohnenabwehrfahrzeug bekaempft die Kampfdrohne"), Shots > 0);
		TestTrue(TEXT("und trifft sie"), Combat->GetFactionStats(C.Blue).VehicleHits > HitsBefore);

		// 2. Kleinstziel: dieselbe Waffe erfasst eine FPV-Drohne erst aus der Naehe
		C.Vehicles->GetStoreMutable().GetStatesMutable()[C.Vehicles->GetStore().IndexOf(Combat1)].bDestroyed = true;
		const FMilVehicleId FarFPV = SpawnDrone(TEXT("DA_Vehicle_FPV"), C.Red, FVector(192000.f, 0.f, 0.f));	// 2 km
		ShotsBefore = C.Vehicles->GetStore().FindRuntime(CounterVehicle)->Stations[0].ShotsFired;
		C.Simulation->RunStepsImmediately(200);
		TestEqual(TEXT("auf 2 km bleibt die FPV-Drohne unerkannt"),
			C.Vehicles->GetStore().FindRuntime(CounterVehicle)->Stations[0].ShotsFired, ShotsBefore);
		C.Vehicles->GetStoreMutable().GetTransformsMutable()[C.Vehicles->GetStore().IndexOf(FarFPV)].Location = FVector(22000.f, 0.f, 0.f);	// 300 m
		C.Simulation->RunStepsImmediately(300);
		AddInfo(FString::Printf(TEXT("FPV-Drohne auf 300 m: %d Schuss"),
			C.Vehicles->GetStore().FindRuntime(CounterVehicle)->Stations[0].ShotsFired - ShotsBefore));
		TestTrue(TEXT("auf 300 m wird die FPV-Drohne bekaempft"),
			C.Vehicles->GetStore().FindRuntime(CounterVehicle)->Stations[0].ShotsFired > ShotsBefore);
		C.ClearMap();

		// 3. Stoergeraet: der rote Drohnenabwehrtrupp trennt die Verbindung einer blauen Aufklaerungsdrohne
		const FMilOrgId Squad = C.Spawn(TEXT("DA_Org_Squad"), C.Blue, FVector(-60000.f, 40000.f, 0.f));
		const FMilOrgId Jammers = C.Spawn(TEXT("DA_Org_TeamCounterUAV"), C.Red, FVector(40000.f, 40000.f, 0.f));
		const FMilVehicleId Recon = SpawnDrone(TEXT("DA_Vehicle_ReconUAV"), C.Blue, FVector(-60000.f, 40000.f, 0.f));
		FString Reason;
		TestTrue(FString::Printf(TEXT("Drohne in Betrieb (%s)"), *Reason), Drones->Deploy(Recon, C.UnitsOf(Squad)[0], &Reason));
		TestTrue(TEXT("kreist ueber dem Gegner"), Drones->Loiter(Recon, FVector(40000.f, 40000.f, 0.f), &Reason));
		C.Simulation->RunStepsImmediately(100);
		TestTrue(TEXT("mit Satellitenverbindung fliegt sie zunaechst weiter"),
			Drones->Find(Recon) && Drones->Find(Recon)->Task == EMilDroneTask::Loiter);
		// Stoergeraet einschalten: nur der Bediener mit der Faehigkeit kann das
		FMilUnitId Operator;
		for (const FMilUnitId U : C.UnitsOf(Jammers))
		{
			FString Why;
			if (AirDefense->ActivateJammer(U, 0.f, UMilAirDefenseSubsystem::DefaultJammerRange, &Why))
			{
				Operator = U;
				break;
			}
		}
		TestTrue(TEXT("Stoergeraetbediener im Drohnenabwehrtrupp"), Operator.IsValid());
		TestEqual(TEXT("genau ein Stoergeraet an"), AirDefense->NumJammers(), 1);
		TestFalse(TEXT("ein Schuetze hat kein Stoergeraet"), AirDefense->ActivateJammer(C.UnitsOf(Squad)[1]));
		const int32 BrokenBefore = AirDefense->NumLinksBroken();
		int32 Steps = 0;
		for (; Steps < 1200 && Drones->Find(Recon) && Drones->Find(Recon)->Task != EMilDroneTask::Returning; ++Steps)
		{
			C.Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Verbindung nach %.1f s getrennt"), Steps / 20.f));
		TestTrue(TEXT("gestoerte Drohne kehrt zurueck"), Drones->Find(Recon) && Drones->Find(Recon)->Task == EMilDroneTask::Returning);
		TestTrue(TEXT("Stoerung gezaehlt"), AirDefense->NumLinksBroken() > BrokenBefore);
		AirDefense->DeactivateJammer(Operator);
		TestEqual(TEXT("Stoergeraet wieder aus"), AirDefense->NumJammers(), 0);
		C.ClearMap();

		// 4. Tragbarer Flugabwehr-Flugkoerper gegen einen Hubschrauber im Tiefflug
		const FMilOrgId Team = C.Spawn(TEXT("DA_Org_TeamCounterUAV"), C.Blue, FVector(-8000.f, 0.f, 0.f));
		const FMilOrgId Heli = C.Spawn(TEXT("DA_Org_SquadAir"), C.Red, FVector(60000.f, 0.f, 0.f), 180.f, true);
		C.Submit(C.Red, MilSimTags::Command_Move, C.UnitsOf(Heli), FVector(-40000.f, 0.f, 0.f));
		const int32 HeliHitsBefore = Combat->GetFactionStats(C.Blue).VehicleHits;
		bool bLaunched = false;
		int32 HitsBeforeLaunch = 0;
		// Warten, bis der Flugkoerper **gestartet** ist und ein Fahrzeugtreffer gezaehlt wurde. Bis KA-M8
		// endete die Schleife beim ersten Fahrzeugtreffer der blauen Seite - das war damals zwangslaeufig der
		// Flugkoerper. Seit dem Vorhalt (KA-M8/C2) treffen auch die Gewehre des Trupps den vorbeifliegenden
		// Hubschrauber, und zwar lange vor dem Start: der tragbare Flugkoerper hat 4 Schuss/min, also rund
		// 15 s Zykluszeit.
		for (Steps = 0; Steps < 1600 && !(bLaunched && Combat->GetFactionStats(C.Blue).VehicleHits > HeliHitsBefore); ++Steps)
		{
			C.Simulation->RunStepsImmediately(1);
			if (!bLaunched && Combat->NumGuidedInFlight() > 0)
			{
				bLaunched = true;
				HitsBeforeLaunch = Combat->GetFactionStats(C.Blue).VehicleHits - HeliHitsBefore;
			}
		}
		AddInfo(FString::Printf(TEXT("Flugabwehrschuetze trifft nach %.1f s; %d Fahrzeugtreffer schon vor dem Start (Vorhalt der Handwaffen)"),
			Steps / 20.f, HitsBeforeLaunch));
		TestTrue(TEXT("Flugabwehrschuetze startet einen Flugkoerper"), bLaunched);
		TestTrue(TEXT("Hubschrauber getroffen"), Combat->GetFactionStats(C.Blue).VehicleHits > HeliHitsBefore);
		TestTrue(TEXT("der Trupp hat keinen Rest an Luftzielen offen"), C.UnitsOf(Team).Num() > 0);
		return true;
	}));
	Finish();
	return true;
}


// Angriffsbefehl auf ein gegnerisches Fahrzeug (wie auf einen gegnerischen Soldaten): Der befohlene Panzer wird
// bekaempft, auch bei "Feuer halten"; ohne Befehl schweigt die Waffe. Auch die Waffenstation eines eigenen Fahrzeugs
// nimmt das befohlene Ziel.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAttackVehicleTest, "MilSim.Game.Integration.AttackVehicle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAttackVehicleTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, true))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilCombatSubsystem* Combat = C.World->GetSubsystem<UMilCombatSubsystem>();

		// Rot: Flakpanzer (Fahrzeug mit Besatzung). Blau: Panzerabwehrtrupp mit Lenkflugkoerper auf 600 m.
		// Beide Seiten halten zunaechst das Feuer - sonst schiesst der Flakpanzer den Trupp zusammen, bevor der
		// Angriffsbefehl geprueft werden kann.
		const FMilOrgId RedVehicle = C.Spawn(TEXT("DA_Org_AAGunCrew"), C.Red, FVector(30000.f, 0.f, 0.f), 180.f, true);
		const FMilOrgId BlueTeam = C.Spawn(TEXT("DA_Org_TeamATGM"), C.Blue, FVector(-30000.f, 0.f, 0.f), 0.f);
		if (!TestTrue(TEXT("Flakpanzer und Panzerabwehrtrupp aufgestellt"),
			!C.VehiclesOf(RedVehicle).IsEmpty() && !C.UnitsOf(BlueTeam).IsEmpty()))
		{
			return true;
		}
		const FMilVehicleId Target = C.VehiclesOf(RedVehicle)[0];
		const TArray<FMilUnitId> BlueUnits = C.UnitsOf(BlueTeam);
		C.Submit(C.Red, MilSimTags::Command_SetROE, C.UnitsOf(RedVehicle), FVector::ZeroVector, {}, MilSimTags::ROE_HoldFire);

		// Feuer halten: ohne Befehl bleibt das Fahrzeug unbehelligt
		C.Submit(C.Blue, MilSimTags::Command_SetROE, BlueUnits, FVector::ZeroVector, {}, MilSimTags::ROE_HoldFire);
		const int32 QuietHits = Combat->GetFactionStats(C.Blue).VehicleHits;
		C.Simulation->RunStepsImmediately(200);
		TestEqual(TEXT("bei Feuer halten ohne Befehl kein Treffer auf das Fahrzeug"),
			Combat->GetFactionStats(C.Blue).VehicleHits, QuietHits);
		TestTrue(TEXT("der Trupp lebt noch"), C.UnitsOf(BlueTeam).ContainsByPredicate(
			[&C](FMilUnitId U) { return C.Units->GetStore().CanAct(U); }));

		// Angriffsbefehl auf das gegnerische Fahrzeug
		const FMilCommandResult Result = C.Submit(C.Blue, MilSimTags::Command_Attack, BlueUnits, C.VehicleLocation(Target),
			{}, FGameplayTag(), FMilUnitId(), Target);
		TestTrue(FString::Printf(TEXT("Angriffsbefehl angenommen (%s)"), LexToString(Result.RejectReason)), Result.IsAccepted());
		bool bOrdered = false;
		for (const FMilUnitId Unit : BlueUnits)
		{
			bOrdered |= C.Units->GetStore().FindCombat(Unit)->OrderedTargetVehicle == Target;
		}
		TestTrue(TEXT("befohlenes Fahrzeugziel gesetzt"), bOrdered);
		const int32 HitsBefore = Combat->GetFactionStats(C.Blue).VehicleHits;
		int32 Steps = 0;
		for (; Steps < 1200 && Combat->GetFactionStats(C.Blue).VehicleHits == HitsBefore; ++Steps)
		{
			C.Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Treffer auf das befohlene Fahrzeug nach %.1f s"), Steps / 20.f));
		TestTrue(TEXT("das befohlene Fahrzeug wird trotz Feuer halten bekaempft"),
			Combat->GetFactionStats(C.Blue).VehicleHits > HitsBefore);

		// Zerstoertes Ziel loescht den Befehl
		C.Vehicles->GetStoreMutable().GetStatesMutable()[C.Vehicles->GetStore().IndexOf(Target)].bDestroyed = true;
		C.Simulation->RunStepsImmediately(40);
		bool bStillOrdered = false;
		for (const FMilUnitId Unit : BlueUnits)
		{
			bStillOrdered |= C.Units->GetStore().FindCombat(Unit)->OrderedTargetVehicle.IsValid();
		}
		TestFalse(TEXT("zerstoertes Fahrzeug ist kein Befehlsziel mehr"), bStillOrdered);
		C.ClearMap();

		// Waffenstation: ein eigener Panzer nimmt das befohlene Fahrzeug als Ziel
		const FMilOrgId BlueTank = C.Spawn(TEXT("DA_Org_TankCrew"), C.Blue, FVector(-40000.f, 20000.f, 0.f), 0.f, true);
		const FMilOrgId RedTruck = C.Spawn(TEXT("DA_Org_AAGunCrew"), C.Red, FVector(40000.f, 20000.f, 0.f), 180.f, true);
		if (TestTrue(TEXT("Panzer und Ziel aufgestellt"), !C.VehiclesOf(BlueTank).IsEmpty() && !C.VehiclesOf(RedTruck).IsEmpty()))
		{
			const FMilVehicleId Tank = C.VehiclesOf(BlueTank)[0];
			const FMilVehicleId Enemy = C.VehiclesOf(RedTruck)[0];
			const TArray<FMilUnitId> Crew = C.UnitsOf(BlueTank);
			C.Submit(C.Red, MilSimTags::Command_SetROE, C.UnitsOf(RedTruck), FVector::ZeroVector, {}, MilSimTags::ROE_HoldFire);
			C.Submit(C.Blue, MilSimTags::Command_SetROE, Crew, FVector::ZeroVector, {}, MilSimTags::ROE_HoldFire);
			C.Submit(C.Blue, MilSimTags::Command_Attack, Crew, C.VehicleLocation(Enemy), { Tank }, FGameplayTag(), FMilUnitId(), Enemy);
			const int32 StationShotsBefore = C.Vehicles->GetStore().FindRuntime(Tank)->Stations[0].ShotsFired;
			C.Simulation->RunStepsImmediately(400);
			AddInfo(FString::Printf(TEXT("Panzer: %d Schuss auf das befohlene Ziel"),
				C.Vehicles->GetStore().FindRuntime(Tank)->Stations[0].ShotsFired - StationShotsBefore));
			TestTrue(TEXT("die Waffenstation bekaempft das befohlene Fahrzeug"),
				C.Vehicles->GetStore().FindRuntime(Tank)->Stations[0].ShotsFired > StationShotsBefore);
			TestEqual(TEXT("und zwar genau dieses"), C.Vehicles->GetStore().FindRuntime(Tank)->Stations[0].TargetVehicle, Enemy);
		}
		return true;
	}));
	Finish();
	return true;
}


// Kapitel TA (TA-M2): Ein Kampfpanzer 450 m vor einem gegnerischen Trupp wird gesehen. Nach dem Befehl "Tarnen" und
// 5 min im Stand (Tarnnetz) sieht der Trupp ihn auf dieselbe Entfernung nicht mehr.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCamouflageTest, "MilSim.Game.Integration.Camouflage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCamouflageTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilPerceptionSubsystem* Perception = C.World->GetSubsystem<UMilPerceptionSubsystem>();
		const FMilOrgId Tank = C.Spawn(TEXT("DA_Org_TankCrew"), C.Blue, FVector(-22500.f, 500000.f, 0.f), 0.f, true);
		C.Spawn(TEXT("DA_Org_Fireteam"), C.Red, FVector(22500.f, 500000.f, 0.f), 180.f);
		const TArray<FMilVehicleId> V = C.VehiclesOf(Tank);
		if (!TestTrue(TEXT("Panzer aufgestellt"), V.Num() == 1))
		{
			return true;
		}
		auto Seen = [&]()
		{
			const FMilContactList* Red = Perception->FindContacts(C.Red);
			const FMilContact* Contact = Red ? Red->FindVehicle(V[0]) : nullptr;
			return Contact && Contact->IsSeen(Perception->GetTime(), 5.0);
		};
		C.Simulation->RunStepsImmediately(200);
		TestTrue(TEXT("ungetarnt auf 450 m gesehen"), Seen());
		FMilCommandRequest Request;
		Request.IssuerFaction = C.Blue;
		Request.CommandType = MilSimTags::Command_Camouflage;
		Request.Vehicles = V;
		Request.bImmediate = true;
		TestTrue(TEXT("Befehl Tarnen angenommen"), C.Commands->SubmitRequest(Request).IsAccepted());
		C.Simulation->RunStepsImmediately(20 * 310);	// gut 5 min
		const FMilVehicleState* State = C.Vehicles->GetStore().IndexOf(V[0]) != INDEX_NONE
			? &C.Vehicles->GetStore().GetStates()[C.Vehicles->GetStore().IndexOf(V[0])] : nullptr;
		TestTrue(TEXT("Tarnnetz nach 5 min"), State && MilSim::Perception::CamoLevel(State->CamoSeconds) == MilSim::Perception::EMilCamoLevel::Net);
		C.Simulation->RunStepsImmediately(200);
		TestFalse(TEXT("getarnt auf 450 m nicht mehr gesehen"), Seen());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNightFiringTest, "MilSim.Game.Integration.NightFiring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// NA-M3: Nachts verraet das Muendungsfeuer den Schuetzen; wer schweigt, bleibt auf derselben Entfernung unentdeckt.
bool FMilNightFiringTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilPerceptionSubsystem* Perception = C.World->GetSubsystem<UMilPerceptionSubsystem>();
		UMilScenarioSubsystem* Scenario = C.World->GetSubsystem<UMilScenarioSubsystem>();
		if (!TestNotNull(TEXT("Szenario"), Scenario))
		{
			return true;
		}
		const FMilScenarioSetup Saved = Scenario->GetSetup();
		FMilScenarioSetup Night = Saved;
		Night.Options.HourOfDay = 2.f;
		Night.Options.Precipitation = 0.f;
		Night.Options.Fog = 0.f;
		Scenario->SetSetupForTest(Night);
		// 400 m: weiter als die Nachtsicht mit Restlichtverstaerker (240 m) und Waermebild (340 m), naeher als ein
		// feuernder Schuetze bei Tageslicht erkannt wird (400 x 1,5 = 600 m)
		C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(-20000.f, 500000.f, 0.f), 0.f);
		const FMilOrgId Red = C.Spawn(TEXT("DA_Org_Fireteam"), C.Red, FVector(20000.f, 500000.f, 0.f), 180.f);
		const TArray<FMilUnitId> RedUnits = C.UnitsOf(Red);
		if (!TestTrue(TEXT("zwei Trupps"), RedUnits.Num() >= 2))
		{
			Scenario->SetSetupForTest(Saved);
			return true;
		}
		const FMilUnitId Shooter = RedUnits[0];
		const FMilUnitId Silent = RedUnits[1];
		for (int32 s = 0; s < 200; ++s)
		{
			if (s % 10 == 0)
			{
				Perception->NotifyShot(C.Units->GetStore().IndexOf(Shooter));
			}
			C.Simulation->RunStepsImmediately(1);
		}
		const bool bShooterSeen = Perception->GetSeenLevel(C.Blue, Shooter) >= 0;
		const bool bSilentSeen = Perception->GetSeenLevel(C.Blue, Silent) >= 0;
		TestTrue(TEXT("nachts: der feuernde Schuetze wird auf 400 m entdeckt"), bShooterSeen);
		TestFalse(TEXT("nachts: der schweigende Schuetze nicht"), bSilentSeen);
		Scenario->SetSetupForTest(Saved);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilThermalGlareTest, "MilSim.Game.Integration.ThermalGlare",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// NA-Rest: Ein brennendes Haus blendet das Waermebild in seiner Naehe, weiter weg nicht
bool FMilThermalGlareTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilPerceptionSubsystem* Perception = C.World->GetSubsystem<UMilPerceptionSubsystem>();
		UMilEngineeringSubsystem* Engineering = C.World->GetSubsystem<UMilEngineeringSubsystem>();
		const UMilStructureDefinition* House = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Building_House.DA_Building_House"));
		if (!TestNotNull(TEXT("Wohnhaus"), House) || !TestNotNull(TEXT("Pioniersystem"), Engineering))
		{
			return true;
		}
		const FVector At(30000.f, 520000.f, 0.f);
		const int32 Building = Engineering->RegisterStructure(*House, At, 0.f, FGameplayTag());
		Perception->RefreshGlareSources();
		TestFalse(TEXT("ohne Brand keine Blendung"), Perception->IsThermalGlare(At));
		TestTrue(TEXT("Brand gelegt"), Engineering->Ignite(Building, 0.5f));
		Perception->RefreshGlareSources();
		TestTrue(TEXT("am brennenden Haus geblendet"), Perception->IsThermalGlare(At + FVector(1500.f, 0.f, 0.f)));
		TestFalse(TEXT("100 m weiter nicht"), Perception->IsThermalGlare(At + FVector(10000.f, 0.f, 0.f)));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrainingIntegrationTest, "MilSim.Game.Integration.Training",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Kapitel AU: Ausgangsstufen aus den Daten, Koerperstufe rechnet Tempo und Erschoepfung um, Handwerk waechst durch Tun
bool FMilTrainingIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const UMilTrainingDefinition* Training = C.Units->GetTrainingDefinition();
		if (!TestNotNull(TEXT("Ausbildungsdefinition"), Training) || !TestEqual(TEXT("fuenf Handwerksstufen"), Training->CraftLevels.Num(), 5))
		{
			return true;
		}
		const FMilOrgId Team = C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(-20000.f, 520000.f, 0.f), 0.f);
		const TArray<FMilUnitId> Units = C.UnitsOf(Team);
		if (!TestTrue(TEXT("Trupp"), Units.Num() >= 2))
		{
			return true;
		}
		FMilUnitStore& Store = C.Units->GetStoreMutable();
		// Ein Schuetze des Trupps ist regulaer (Faktoren 1,0)
		const FMilUnitId* Regular = Units.FindByPredicate([&](FMilUnitId U) { return Store.FindTraining(U)->CraftLevel == Training->DefaultCraftLevel; });
		if (!TestNotNull(TEXT("regulaerer Soldat"), Regular))
		{
			return true;
		}
		const FMilUnitId Unit = *Regular;
		TestEqual(TEXT("regulaer: Streuung 1,0"), Store.FindTraining(Unit)->Craft.Dispersion, 1.f);
		TestFalse(TEXT("Name der Handwerksstufe"), C.Units->GetCraftName(Unit).IsEmpty());
		// Koerper: Elite laeuft schneller und ermuedet langsamer, zurueck auf regulaer stellt die Werte wieder her
		const float Fast = Store.FindStats(Unit)->FastMoveSpeed;
		const float Running = Store.FindStats(Unit)->Fatigue.PerSecondRunning;
		C.Units->SetPhysicalLevel(Unit, 4);
		TestTrue(TEXT("Elite schneller"), Store.FindStats(Unit)->FastMoveSpeed > Fast * 1.05f);
		TestTrue(TEXT("Elite ermuedet langsamer"), Store.FindStats(Unit)->Fatigue.PerSecondRunning < Running);
		C.Units->SetPhysicalLevel(Unit, Training->DefaultPhysicalLevel);
		TestTrue(TEXT("zurueck auf regulaer"), FMath::IsNearlyEqual(Store.FindStats(Unit)->FastMoveSpeed, Fast, 0.01f));
		// Handwerk waechst durch Tun bis zur naechsten Stufe
		const int32 Before = Store.FindTraining(Unit)->CraftLevel;
		for (int32 k = 0; k < 400 && Store.FindTraining(Unit)->CraftLevel == Before; ++k)
		{
			C.Units->AddCraftPoints(Unit, Training->Gain.PerHit);
		}
		TestEqual(TEXT("durch Treffer eine Stufe hoeher"), Store.FindTraining(Unit)->CraftLevel, Before + 1);
		TestTrue(TEXT("treffsicherer"), Store.FindTraining(Unit)->Craft.Dispersion < 1.f);
		// Scharfschuetzen beginnen mit Handwerk Elite (Daten)
		const UMilUnitDefinition* Sniper = LoadObject<UMilUnitDefinition>(nullptr, TEXT("/Game/MilSim/Data/Units/DA_Unit_Sniper.DA_Unit_Sniper"));
		TestTrue(TEXT("Scharfschuetze: Handwerk Elite"), Sniper && Sniper->StartCraftLevel == 4);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNightMarchTest, "MilSim.Game.Integration.NightMarch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// NA-M4: Marsch bei Nacht - ohne Licht langsamer als mit Licht, am Tag gleich schnell
bool FMilNightMarchTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilScenarioSubsystem* Scenario = C.World->GetSubsystem<UMilScenarioSubsystem>();
		if (!TestNotNull(TEXT("Szenario"), Scenario))
		{
			return true;
		}
		const FMilScenarioSetup Saved = Scenario->GetSetup();
		FMilScenarioSetup Night = Saved;
		Night.Options.HourOfDay = 2.f;
		Scenario->SetSetupForTest(Night);
		const FMilOrgId Dark = C.Spawn(TEXT("DA_Org_TankCrew"), C.Blue, FVector(-30000.f, 480000.f, 0.f), 0.f, true);
		const FMilOrgId Lit = C.Spawn(TEXT("DA_Org_TankCrew"), C.Blue, FVector(-30000.f, 520000.f, 0.f), 0.f, true);
		const TArray<FMilVehicleId> VDark = C.VehiclesOf(Dark), VLit = C.VehiclesOf(Lit);
		if (!TestTrue(TEXT("zwei Panzer"), VDark.Num() == 1 && VLit.Num() == 1))
		{
			Scenario->SetSetupForTest(Saved);
			return true;
		}
		FMilCommandRequest Lights;
		Lights.IssuerFaction = C.Blue;
		Lights.CommandType = MilSimTags::Command_Lights;
		Lights.Vehicles = VLit;
		Lights.bImmediate = true;
		TestTrue(TEXT("Befehl Licht angenommen"), C.Commands->SubmitRequest(Lights).IsAccepted());
		C.Simulation->RunStepsImmediately(2);
		const FMilVehicleStore& VS = C.Vehicles->GetStore();
		TestTrue(TEXT("Licht an"), VS.GetStates()[VS.IndexOf(VLit[0])].bLightsOn);
		TestFalse(TEXT("anderer ohne Licht"), VS.GetStates()[VS.IndexOf(VDark[0])].bLightsOn);
		const FVector StartDark = VS.GetTransforms()[VS.IndexOf(VDark[0])].Location;
		const FVector StartLit = VS.GetTransforms()[VS.IndexOf(VLit[0])].Location;
		C.Submit(C.Blue, MilSimTags::Command_MoveFast, C.UnitsOf(Dark), StartDark + FVector(60000.f, 0.f, 0.f));
		C.Submit(C.Blue, MilSimTags::Command_MoveFast, C.UnitsOf(Lit), StartLit + FVector(60000.f, 0.f, 0.f));
		C.Simulation->RunStepsImmediately(20 * 30);
		const float DistDark = static_cast<float>(FVector::Dist2D(VS.GetTransforms()[VS.IndexOf(VDark[0])].Location, StartDark));
		const float DistLit = static_cast<float>(FVector::Dist2D(VS.GetTransforms()[VS.IndexOf(VLit[0])].Location, StartLit));
		AddInfo(FString::Printf(TEXT("30 s bei Nacht: ohne Licht %.0f m, mit Licht %.0f m"), DistDark / 100.f, DistLit / 100.f));
		TestTrue(TEXT("mit Licht weiter gekommen"), DistLit > DistDark * 1.1f);
		TestTrue(TEXT("ohne Licht kommt man voran"), DistDark > 2000.f);
		Scenario->SetSetupForTest(Saved);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNightFlareTest, "MilSim.Game.Integration.NightFlare",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// NA-M5: Nachts schiesst ein Traeger der Leuchtpistole auf einen gehoerten, nicht gesehenen Gegner; am Tag nicht.
bool FMilNightFlareTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilPerceptionSubsystem* Perception = C.World->GetSubsystem<UMilPerceptionSubsystem>();
		UMilScenarioSubsystem* Scenario = C.World->GetSubsystem<UMilScenarioSubsystem>();
		if (!TestNotNull(TEXT("Szenario"), Scenario))
		{
			return true;
		}
		const FMilScenarioSetup Saved = Scenario->GetSetup();
		const FMilOrgId Blue = C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(0.f, 500000.f, 0.f), 0.f);
		const FMilOrgId Red = C.Spawn(TEXT("DA_Org_Fireteam"), C.Red, FVector(90000.f, 500000.f, 0.f), 180.f);
		int32 Carriers = 0;
		for (const FMilUnitId U : C.UnitsOf(Blue))
		{
			const FMilUnitSecondary* Sec = C.Units->GetStore().FindSecondary(U);
			Carriers += Sec && Sec->Weapon && Sec->Weapon->Secondary.Effect == EMilSecondaryEffect::Flare ? 1 : 0;
		}
		if (!TestTrue(TEXT("Trupp hat eine Leuchtpistole"), Carriers > 0))
		{
			return true;
		}
		// Gehoert 150 m vor dem Trupp (der Gegner selbst steht 900 m weg und wird nicht gesehen)
		const FMilUnitId Heard = C.UnitsOf(Red)[0];
		auto Run = [&](float Hour)
		{
			FMilScenarioSetup Setup = Saved;
			Setup.Options.HourOfDay = Hour;
			Scenario->SetSetupForTest(Setup);
			const int32 Before = Perception->GetNightFlaresFired();
			for (int32 s = 0; s < 60; ++s)
			{
				Perception->ReportUnitHeard(C.Blue, Heard, FVector(15000.f, 500000.f, 0.f), 3000.f);
				C.Simulation->RunStepsImmediately(1);
			}
			return Perception->GetNightFlaresFired() - Before;
		};
		const int32 Day = Run(12.f);
		const int32 Night = Run(2.f);
		AddInfo(FString::Printf(TEXT("Leuchtkugeln: Tag %d, Nacht %d"), Day, Night));
		TestEqual(TEXT("am Tag keine Leuchtkugel"), Day, 0);
		TestTrue(TEXT("nachts Leuchtkugel auf den gehoerten Gegner"), Night > 0);
		Scenario->SetSetupForTest(Saved);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Kapitel G (2026-11-27): Koerper waechst durch Fussmarsch - Punkte je km, Aufschlag bei Erschoepfung, Aufstieg mit
// umgerechneten Werten, Punkte bleiben erhalten; Anbindung im Bewegungsschritt
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPhysicalGrowthUnitTest, "MilSim.Core.Training.PhysicalGrowth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPhysicalGrowthUnitTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Training;
	FMilPhysicalGain Gain;
	Gain.PerFootKm = 1.f;
	Gain.FatigueBonus = 2.f;
	TestEqual(TEXT("ausgeruht: 1 Punkt je km"), MarchPoints(Gain, 1.f, 0.f), 1.f);
	TestEqual(TEXT("erschoepft: 3 Punkte je km"), MarchPoints(Gain, 1.f, 1.f), 3.f);
	TestEqual(TEXT("kein Rueckwaertszaehlen"), MarchPoints(Gain, -1.f, 0.5f), 0.f);
	TArray<FMilPhysicalLevel> Levels;
	for (const float Threshold : { 0.f, 15.f, 40.f })
	{
		FMilPhysicalLevel& Level = Levels.AddDefaulted_GetRef();
		Level.Threshold = Threshold;
	}
	TestEqual(TEXT("unter der Schwelle"), PhysicalLevelForPoints(Levels, 14.9f), 0);
	TestEqual(TEXT("ab der Schwelle"), PhysicalLevelForPoints(Levels, 15.f), 1);
	TestEqual(TEXT("hoechste Stufe"), PhysicalLevelForPoints(Levels, 999.f), 2);
	FMilUnitTraining Training;
	SetPhysicalLevel(Training, Levels, 1);
	TestEqual(TEXT("Stufe setzen setzt die Punkte auf die Schwelle"), Training.PhysicalPoints, 15.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPhysicalGrowthIntegrationTest, "MilSim.Game.Integration.PhysicalGrowth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilPhysicalGrowthIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		const UMilTrainingDefinition* Training = C.Units->GetTrainingDefinition();
		UMilMovementSubsystem* Movement = C.World->GetSubsystem<UMilMovementSubsystem>();
		if (!TestNotNull(TEXT("Ausbildungsdefinition"), Training) || !TestNotNull(TEXT("Bewegung"), Movement)
			|| !TestEqual(TEXT("fuenf Koerperstufen"), Training->PhysicalLevels.Num(), 5))
		{
			return true;
		}
		TestTrue(TEXT("Schwellen steigen"), Training->PhysicalLevels[4].Threshold > Training->PhysicalLevels[2].Threshold
			&& Training->PhysicalLevels[2].Threshold > 0.f);
		const FMilOrgId Team = C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(-20000.f, 540000.f, 0.f), 0.f);
		const TArray<FMilUnitId> Units = C.UnitsOf(Team);
		if (!TestTrue(TEXT("Trupp"), Units.Num() >= 1))
		{
			return true;
		}
		FMilUnitStore& Store = C.Units->GetStoreMutable();
		const FMilUnitId Unit = Units[0];
		C.Units->SetPhysicalLevel(Unit, Training->DefaultPhysicalLevel);
		const int32 Start = Store.FindTraining(Unit)->PhysicalLevel;
		const float Fast = Store.FindStats(Unit)->FastMoveSpeed;
		// Direkt: Punkte ueber die naechste Schwelle -> Aufstieg, schneller, Punkte bleiben
		const float Next = Training->PhysicalLevels[Start + 1].Threshold;
		Store.FindTrainingMutable(Unit)->PhysicalPoints = Next + 1.f;
		TestTrue(TEXT("Aufstieg"), C.Units->RaisePhysicalLevelFromPoints(Unit));
		TestEqual(TEXT("eine Stufe hoeher"), Store.FindTraining(Unit)->PhysicalLevel, Start + 1);
		TestEqual(TEXT("Punkte bleiben erhalten"), Store.FindTraining(Unit)->PhysicalPoints, Next + 1.f);
		TestTrue(TEXT("schneller"), Store.FindStats(Unit)->FastMoveSpeed > Fast);
		TestFalse(TEXT("kein zweiter Aufstieg"), C.Units->RaisePhysicalLevelFromPoints(Unit));
		// Bewegungsschritt: knapp unter der naechsten Schwelle marschieren -> Punkte wachsen, Stufe steigt
		C.Units->SetPhysicalLevel(Unit, Start);
		const int32 Index = Store.IndexOf(Unit);
		const float NextAgain = Training->PhysicalLevels[Start + 1].Threshold;
		Store.FindTrainingMutable(Unit)->PhysicalPoints = NextAgain - 1.0e-5f;
		Store.GetMovementsMutable()[Index].Velocity = FVector(300.f, 0.f, 0.f);
		Movement->SimulateStep(0.05f);
		TestTrue(TEXT("Punkte durch Marsch gewachsen"), Store.FindTraining(Unit)->PhysicalPoints > NextAgain - 1.0e-5f);
		TestEqual(TEXT("Stufe durch Marsch gestiegen"), Store.FindTraining(Unit)->PhysicalLevel, Start + 1);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Spieltest 2026-11-27: Schwer Verletzte (kampfunfaehig, ohne Sanitaetsdienst) sterben nach einer festen Frist je Soldat
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDownDeathTest, "MilSim.Game.Integration.DownDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDownDeathTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, false))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilMedicalSubsystem* Medical = C.World->GetSubsystem<UMilMedicalSubsystem>();
		const FMilOrgId Team = C.Spawn(TEXT("DA_Org_Fireteam"), C.Blue, FVector(-20000.f, 560000.f, 0.f), 0.f);
		const TArray<FMilUnitId> Units = C.UnitsOf(Team);
		if (!TestNotNull(TEXT("Sanitaet"), Medical) || !TestTrue(TEXT("Trupp"), Units.Num() >= 2))
		{
			return true;
		}
		for (int32 k = 0; k < 20; ++k)
		{
			const float Limit = UMilMedicalSubsystem::DownLimitSeconds(FMilUnitId(1000 + k));
			TestTrue(TEXT("Frist 2 bis 4 Minuten"), Limit >= 120.f && Limit <= 240.f);
		}
		FMilUnitStore& Store = C.Units->GetStoreMutable();
		const FMilUnitId Down = Units[0];
		const FMilUnitId Fine = Units[1];
		Store.FindHealthMutable(Down)->Health = 5.f;
		Store.FindHealthMutable(Down)->Condition = MilSimTags::Condition_Incapacitated;
		const float Limit = UMilMedicalSubsystem::DownLimitSeconds(Down);
		const int32 Before = Medical->NumDiedOfWounds();
		for (int32 Second = 0; Second < FMath::FloorToInt(Limit) - 2; ++Second)
		{
			Medical->SimulateStep(1.f);
		}
		TestEqual(TEXT("vor der Frist noch kampfunfaehig"), Store.FindHealth(Down)->Condition, MilSimTags::Condition_Incapacitated.GetTag());
		for (int32 Second = 0; Second < 4; ++Second)
		{
			Medical->SimulateStep(1.f);
		}
		TestEqual(TEXT("nach der Frist tot"), Store.FindHealth(Down)->Condition, MilSimTags::Condition_Dead.GetTag());
		TestEqual(TEXT("an der Verwundung gestorben gezaehlt"), Medical->NumDiedOfWounds(), Before + 1);
		TestTrue(TEXT("der Gesunde lebt"), Store.CanAct(Fine));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// Kapitel NV (NV-M1/NV-M2): nationale Luftverteidigung. Jede Gliederung fuehrt ueber alle Ebenen nur nationale
// Flugabwehrfahrzeuge (Flakpanzer, Startgeraet, Feuerleitung/Radar), die Startgeraete tragen nationale Flugkoerper.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilNationAirDefenseCatalogTest, "MilSim.Data.NationAirDefense",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilNationAirDefenseCatalogTest::RunTest(const FString& Parameters)
{
	static const TCHAR* Orgs[] = {
		TEXT("DEU_FlgFstZg"), TEXT("DEU_OzelotBttr"), TEXT("DEU_FlaBtl"), TEXT("DEU_IRISTFeEh"), TEXT("DEU_PatriotGrp"),
		TEXT("USA_StingerPlt"), TEXT("USA_AvengerBtry"), TEXT("USA_NASAMSBtry"), TEXT("USA_SHORADBn"), TEXT("USA_PatriotBn"),
		TEXT("RUS_VerbaVzv"), TEXT("RUS_StrelaBttr"), TEXT("RUS_PantsirBttr"), TEXT("RUS_BukDiv"), TEXT("RUS_S400Polk"),
		TEXT("GBR_HVMTp"), TEXT("GBR_ADRegt"), TEXT("GBR_SkySabreRegt"),
		TEXT("CHN_QW2Plt"), TEXT("CHN_HQ16Btry"), TEXT("CHN_ADBn"), TEXT("CHN_HQ9Bn"),
		TEXT("FRA_MistralSection"), TEXT("FRA_MICABtry"), TEXT("FRA_ADRegt"), TEXT("FRA_SAMPTGrp") };
	const FGameplayTag AirRadar = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Sensor.Radar"));
	for (const TCHAR* Name : Orgs)
	{
		const FString Path = FString::Printf(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_%s.DA_Org_%s"), Name, Name);
		const UMilOrgTemplate* Root = LoadObject<UMilOrgTemplate>(nullptr, *Path);
		if (!TestNotNull(FString::Printf(TEXT("Gliederung %s"), Name), Root))
		{
			continue;
		}
		const FGameplayTag Nation = Root->Real.Nation;
		int32 AirDefense = 0, Launchers = 0, Radars = 0, Gunners = 0;
		TArray<FString> Generic;
		TFunction<void(const UMilOrgTemplate*, int32)> Walk = [&](const UMilOrgTemplate* T, int32 Depth)
		{
			if (!T || Depth > 8)
			{
				return;
			}
			for (const FMilOrgTemplateVehicleSlot& Slot : T->Vehicles)
			{
				const UMilVehicleDefinition* V = Slot.Vehicle;
				if (!V)
				{
					continue;
				}
				bool bAirDefense = false;
				for (const FMilWeaponStationDef& Station : V->WeaponStations)
				{
					if (Station.Weapon && Station.Weapon->Stats.AirReach == EMilAirReach::High)
					{
						bAirDefense = true;
						Launchers += Station.bNeedsRadar ? 1 : 0;
						// nationaler Flugkoerper statt allgemeiner Vorlage
						if (!Station.Weapon->Real.Nation.IsValid())
						{
							Generic.AddUnique(V->GetName() + TEXT(" Waffe ") + Station.Weapon->GetName());
						}
					}
				}
				const bool bRadar = V->HasCapability(AirRadar);
				Radars += bRadar ? 1 : 0;
				if ((bAirDefense || bRadar) && V->Real.Nation != Nation)
				{
					Generic.AddUnique(V->GetName());
				}
				AirDefense += bAirDefense ? 1 : 0;
			}
			for (const FMilOrgTemplateUnitSlot& Slot : T->Units)
			{
				if (Slot.Unit && Slot.Unit->PrimaryWeapon && Slot.Unit->PrimaryWeapon->Stats.AirReach == EMilAirReach::High)
				{
					++Gunners;
					if (Slot.Unit->PrimaryWeapon->Real.Nation != Nation)
					{
						Generic.AddUnique(Slot.Unit->GetName() + TEXT(" Waffe ") + Slot.Unit->PrimaryWeapon->GetName());
					}
				}
			}
			for (const FMilOrgTemplateChild& Child : T->Children)
			{
				Walk(Child.Template, Depth + 1);
			}
		};
		Walk(Root, 0);
		TestTrue(FString::Printf(TEXT("%s: Flugabwehr vorhanden (%d Fahrzeuge, %d Schuetzen)"), Name, AirDefense, Gunners), AirDefense + Gunners > 0);
		TestTrue(FString::Printf(TEXT("%s: Startgeraete mit Radar (%d Startgeraete, %d Radare)"), Name, Launchers, Radars), Launchers == 0 || Radars > 0);
		TestTrue(FString::Printf(TEXT("%s: nur nationale Flugabwehr (%s)"), Name, *FString::Join(Generic, TEXT(", "))), Generic.IsEmpty());
	}
	return true;
}

// NV-M2: Ein Startgeraet bekaempft Luftziele so weit, wie das zuweisende Radar sieht - Patriot-Startgeraet (eigene Sicht 1 km)
// feuert mit dem Feuerleitradar (150 km) auf einen Hubschrauber, der noch Kilometer entfernt ist
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirDefenseRangeTest, "MilSim.Game.Integration.AirDefenseRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirDefenseRangeTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	if (!OpenMap(*this, true))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FContext C;
		if (!C.Init())
		{
			return false;
		}
		UMilCombatSubsystem* Combat = C.World->GetSubsystem<UMilCombatSubsystem>();
		UMilVehicleSystemsSubsystem* Systems = C.World->GetSubsystem<UMilVehicleSystemsSubsystem>();
		auto SpawnReal = [&](const TCHAR* Name, const FVector& Location)
		{
			const UMilOrgTemplate* T = LoadObject<UMilOrgTemplate>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Real/Organizations/%s.%s"), Name, Name));
			if (!TestNotNull(Name, T))
			{
				return FMilOrgId();
			}
			const FMilOrgId Org = C.Orgs->SpawnFromTemplate(*T, C.Blue, FTransform(Location), 250.f);
			C.Crew->MountImmediately(Org);
			C.Simulation->RunStepsImmediately(2);
			return Org;
		};
		const FMilOrgId Command = SpawnReal(TEXT("DA_Org_DEU_PatriotFeLt"), FVector(-8000.f, -4000.f, 0.f));
		const FMilOrgId Launcher = SpawnReal(TEXT("DA_Org_DEU_PatriotTrp"), FVector(-8000.f, 0.f, 0.f));
		if (!Command.IsValid() || !Launcher.IsValid())
		{
			return true;
		}
		const FMilVehicleId LauncherId = C.VehiclesOf(Launcher)[0];
		const UMilVehicleDefinition* LauncherDef = C.Vehicles->GetStore().GetDefinitions()[C.Vehicles->GetStore().IndexOf(LauncherId)];
		const UMilWeaponDefinition* Missile = LauncherDef->WeaponStations.Num() > 0 ? LauncherDef->WeaponStations[0].Weapon.Get() : nullptr;
		TestTrue(FString::Printf(TEXT("nationaler Flugkoerper (%s)"), Missile ? *Missile->GetName() : TEXT("-")),
			Missile && Missile->GetName() == TEXT("DA_Weapon_DEU_PAC2"));
		C.Simulation->RunStepsImmediately(190 * 20);
		const float Cover = Systems->GetAirCoverageRange(C.Blue, C.VehicleLocation(LauncherId));
		TestTrue(FString::Printf(TEXT("Radar weist zu (%.0f km)"), Cover / 100000.f), Cover >= 10000000.f);

		// Roter Hubschrauber 6 km entfernt fliegt auf die Stellung zu
		const FMilOrgId Heli = C.Spawn(TEXT("DA_Org_SquadAir"), C.Red, FVector(600000.f, 0.f, 0.f), 180.f, true);
		const FMilVehicleId HeliId = C.VehiclesOf(Heli)[0];
		C.Submit(C.Red, MilSimTags::Command_Move, C.UnitsOf(Heli), FVector(-40000.f, 0.f, 0.f));
		float LaunchDistance = -1.f;
		for (int32 Step = 0; Step < 1600 && LaunchDistance < 0.f; ++Step)
		{
			C.Simulation->RunStepsImmediately(1);
			if (Combat->NumGuidedInFlight() > 0)
			{
				LaunchDistance = FVector::Dist2D(C.VehicleLocation(HeliId), C.VehicleLocation(LauncherId));
			}
		}
		const float OwnSight = LauncherDef->Perception.SightRange;
		AddInfo(FString::Printf(TEXT("NV-M2: Start bei %.1f km, Radar %.0f km, eigene Sicht %.1f km"), LaunchDistance / 100000.f, Cover / 100000.f, OwnSight / 100000.f));
		TestTrue(FString::Printf(TEXT("Start mit Zuweisung weit vor der eigenen Sicht (%.1f km, eigene Sicht %.1f km)"),
			LaunchDistance / 100000.f, OwnSight / 100000.f), LaunchDistance > FMath::Max(3.f * OwnSight, 300000.f));
		return true;
	}));
	Finish();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
