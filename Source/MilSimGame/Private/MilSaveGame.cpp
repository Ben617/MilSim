#include "MilSaveGame.h"
#include "MilBattleSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilSeaSubsystem.h"
#include "MilSimLog.h"
#include "MilSimulationSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/ArchiveLoadCompressedProxy.h"
#include "Serialization/ArchiveSaveCompressedProxy.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

namespace
{
	// Reflektierte Datentypen mit SaveGame-Feldern als Bytefolge schreiben bzw. lesen. Nur Felder mit
	// UPROPERTY(SaveGame) sind dabei - Laufzeitkram wie ID-Tabellen bleibt aussen vor und wird neu aufgebaut.
	template <typename T>
	void WriteStructRaw(const T& Value, TArray<uint8>& OutData)
	{
		OutData.Reset();
		FMemoryWriter Writer(OutData, true);
		FObjectAndNameAsStringProxyArchive Archive(Writer, true);
		Archive.ArIsSaveGame = true;
		T* Mutable = const_cast<T*>(&Value);
		T::StaticStruct()->SerializeTaggedProperties(Archive, reinterpret_cast<uint8*>(Mutable), T::StaticStruct(), nullptr);
	}

	template <typename T>
	void ReadStructRaw(const TArray<uint8>& Data, T& OutValue)
	{
		FMemoryReader Reader(Data, true);
		FObjectAndNameAsStringProxyArchive Archive(Reader, true);
		Archive.ArIsSaveGame = true;
		T::StaticStruct()->SerializeTaggedProperties(Archive, reinterpret_cast<uint8*>(&OutValue), T::StaticStruct(), nullptr);
	}

	// Gepackt schreiben bzw. lesen (SL-M5). Faellt das Packen aus, wird ungepackt abgelegt und das Flag bleibt aus.
	template <typename T>
	bool WriteStruct(const T& Value, TArray<uint8>& OutData)
	{
		TArray<uint8> Raw;
		WriteStructRaw(Value, Raw);
		TArray<uint8> Packed;
		FArchiveSaveCompressedProxy Packer(Packed, NAME_Zlib);
		Packer << Raw;
		Packer.Flush();
		if (Packer.IsError() || Packed.IsEmpty() || Packed.Num() >= Raw.Num())
		{
			OutData = MoveTemp(Raw);
			return false;
		}
		OutData = MoveTemp(Packed);
		return true;
	}

	template <typename T>
	void ReadStruct(const TArray<uint8>& Data, T& OutValue, bool bPacked)
	{
		if (!bPacked)
		{
			ReadStructRaw(Data, OutValue);
			return;
		}
		TArray<uint8> Raw;
		{
			FArchiveLoadCompressedProxy Unpacker(Data, NAME_Zlib);
			if (Unpacker.GetError())
			{
				UE_LOG(LogMilSim, Warning, TEXT("Spielstand: Kern liess sich nicht entpacken"));
				return;
			}
			Unpacker << Raw;
		}
		ReadStructRaw(Raw, OutValue);
	}

	// Weltbeschreibung ein- und auspacken (SL-M2). Hier zaehlen alle Felder, nicht nur die mit SaveGame: Die
	// Beschreibung ist ein Datenblatt der Karte, kein laufender Zustand. Das Hoehenfeld macht den Loewenanteil aus
	// (eine 3x3-km-Karte hat rund 560 000 Stuetzstellen) und laesst sich gut packen.
	bool WriteWorld(UMilWorldDescription& World, TArray<uint8>& OutPacked, int32& OutRawBytes)
	{
		TArray<uint8> Raw;
		{
			FMemoryWriter Writer(Raw, true);
			FObjectAndNameAsStringProxyArchive Archive(Writer, true);
			World.Serialize(Archive);
		}
		OutRawBytes = Raw.Num();
		OutPacked.Reset();
		FArchiveSaveCompressedProxy Packer(OutPacked, NAME_Zlib);
		Packer << Raw;
		Packer.Flush();
		return !Packer.IsError() && OutPacked.Num() > 0;
	}

	bool ReadWorld(const TArray<uint8>& Packed, UMilWorldDescription& OutWorld)
	{
		TArray<uint8> Raw;
		{
			FArchiveLoadCompressedProxy Unpacker(Packed, NAME_Zlib);
			if (Unpacker.GetError())
			{
				return false;
			}
			Unpacker << Raw;
		}
		if (Raw.IsEmpty())
		{
			return false;
		}
		FMemoryReader Reader(Raw, true);
		FObjectAndNameAsStringProxyArchive Archive(Reader, true);
		OutWorld.Serialize(Archive);
		return true;
	}
}

bool UMilSaveGame::Migrate()
{
	if (FormatVersion > CurrentFormatVersion)
	{
		return false;
	}
	if (FormatVersion == CurrentFormatVersion)
	{
		return true;
	}
	// Fassung 0 (Entwicklungsstaende vor SL-M2): Kopfdaten und Kern sind gleich aufgebaut, Welt, Szenario und
	// Subsysteme fehlten noch. Sie bleiben leer - der Stand laedt dann in die Karte, die gerade offen ist.
	UE_LOG(LogMilSim, Log, TEXT("Spielstand aus Fassung %d wird auf Fassung %d gehoben"), FormatVersion, CurrentFormatVersion);
	FormatVersion = CurrentFormatVersion;
	return true;
}

int64 UMilSaveSubsystem::SlotFileSize(const FString& SlotName)
{
	const FString Path = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (SlotName + TEXT(".sav"));
	const int64 Size = IFileManager::Get().FileSize(*Path);
	return Size > 0 ? Size : 0;
}

void UMilSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
}

bool UMilSaveSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UMilSaveGame* UMilSaveSubsystem::CreateSnapshot(const FString& DisplayName) const
{
	UMilSaveGame* Save = Cast<UMilSaveGame>(UGameplayStatics::CreateSaveGameObject(UMilSaveGame::StaticClass()));
	if (!Save || !UnitSubsystem || !VehicleSubsystem || !OrganizationSubsystem)
	{
		return nullptr;
	}
	Save->FormatVersion = UMilSaveGame::CurrentFormatVersion;
	Save->DisplayName = DisplayName;
	Save->SavedAt = FDateTime::UtcNow();
	Save->MapPackage = NormalizeMapPackage(GetWorld() ? GetWorld()->GetOutermost()->GetName() : FString());

	// Einheiten und Gliederung als Archiv
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const bool bPackedUnits = WriteStruct(Store, Save->UnitStoreData);
	const bool bPackedOrgs = WriteStruct(OrganizationSubsystem->GetModel(), Save->OrganizationData);
	Save->bCorePacked = bPackedUnits && bPackedOrgs;
	if (bPackedUnits != bPackedOrgs)
	{
		// Beide muessen gleich abgelegt sein, sonst weiss die Ladeseite nicht, was sie vor sich hat.
		Save->bCorePacked = false;
		WriteStructRaw(Store, Save->UnitStoreData);
		WriteStructRaw(OrganizationSubsystem->GetModel(), Save->OrganizationData);
	}
	Save->UnitCount = Store.Num();

	// Fahrzeuge einzeln (kein reflektierter Typ)
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	Save->Vehicles.Reset(VStore.Num());
	for (int32 Index = 0; Index < VStore.Num(); ++Index)
	{
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[Index];
		if (!Definition)
		{
			continue;
		}
		FMilSavedVehicle& Entry = Save->Vehicles.AddDefaulted_GetRef();
		const FMilVehicleIdentity& Identity = VStore.GetIdentities()[Index];
		const FMilVehicleTransform& Transform = VStore.GetTransforms()[Index];
		const FMilVehicleMotion& Motion = VStore.GetMotions()[Index];
		const FMilVehicleState& State = VStore.GetStates()[Index];
		const FMilVehicleRuntime& Runtime = VStore.GetRuntimes()[Index];
		Entry.Id = Identity.Id;
		Entry.Definition = FSoftObjectPath(Definition);
		Entry.Faction = Identity.Faction;
		Entry.Org = Identity.Org;
		Entry.Location = Transform.Location;
		Entry.Yaw = Transform.Yaw;
		Entry.Speed = Motion.Speed;
		Entry.TargetLocation = Motion.TargetLocation;
		Entry.Waypoints = Motion.Waypoints;
		Entry.NextWaypoint = Motion.NextWaypoint;
		Entry.RefinedUpTo = Motion.RefinedUpTo;
		Entry.Altitude = Motion.Altitude;
		Entry.bAirborne = Motion.bAirborne;
		Entry.Fuel = State.Fuel;
		Entry.bEngineOn = State.bEngineOn;
		Entry.bDestroyed = State.bDestroyed;
		Entry.RandomSeed = State.RandomSeed;
		Entry.Carrier = State.Carrier;
		Entry.ZoneHealth = TArray<float>(Runtime.ZoneHealth);
		Entry.Seats = TArray<FMilUnitId>(Runtime.Seats);
		Entry.Countermeasures = Runtime.Countermeasures;
		Entry.SmokeSalvosUsed = Runtime.SmokeSalvosUsed;
		Entry.CamoSeconds = State.CamoSeconds;
		Entry.bCamouflaging = State.bCamouflaging;
		Entry.Heat = State.Heat;
		Entry.bLightsOn = State.bLightsOn;
	}
	Save->VehicleCount = Save->Vehicles.Num();

	// --- SL-M2: Welt und Szenario ---
	UWorld* World = GetWorld();
	if (UMilScenarioSubsystem* Scenario = World ? World->GetSubsystem<UMilScenarioSubsystem>() : nullptr)
	{
		MilSim::Scenario::ToJson(Scenario->GetSetup(), Save->ScenarioJson);
		Scenario->CaptureState(Save->Scenario);
	}
	if (const UMilBattleSubsystem* Battle = World ? World->GetSubsystem<UMilBattleSubsystem>() : nullptr)
	{
		Battle->CaptureState(Save->BattleRequestJson, Save->BattleTrackingJson);	// GS-M5
	}
	if (const UMilGroundMarksSubsystem* GroundMarks = World ? World->GetSubsystem<UMilGroundMarksSubsystem>() : nullptr)
	{
		GroundMarks->CaptureState(Save->GroundMarks);	// ZG-M3/M4
	}
	if (const UMilDebrisSubsystem* Debris = World ? World->GetSubsystem<UMilDebrisSubsystem>() : nullptr)
	{
		Debris->CaptureState(Save->Debris);	// ZG-M9
	}
	if (const UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr)
	{
		Save->SimulatedSteps = Simulation->GetSimulatedSteps();
	}
	if (UMilWorldSubsystem* WorldSystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr)
	{
		// Eine Beschreibung, die als Asset auf der Platte liegt, braucht nur ihren Pfad. Eine zur Laufzeit erzeugte
		// oder im Karteneditor bearbeitete gehoert dagegen vollstaendig in den Spielstand.
		if (UMilWorldDescription* Description = const_cast<UMilWorldDescription*>(WorldSystem->GetDescription()))
		{
			if (Description->IsAsset())
			{
				Save->WorldAssetPath = FSoftObjectPath(Description).ToString();
			}
			else if (WriteWorld(*Description, Save->WorldData, Save->WorldRawBytes))
			{
				Save->bWorldEmbedded = true;
			}
			else
			{
				UE_LOG(LogMilSim, Warning, TEXT("Spielstand: Weltbeschreibung liess sich nicht packen"));
			}
		}
	}

	// --- SL-M3: Subsysteme ---
	int32 StructureCount = 0;
	if (const UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr)
	{
		FMilSavedStructureList List;
		Engineering->CaptureState(List.Items, Save->Minefields, Save->IEDs);
		// KG-M1: gepackt; faellt das Packen aus, ungepackt wie bisher
		if (WriteStruct(List, Save->StructureData))
		{
			Save->bStructuresPacked = true;
			Save->Structures.Reset();
		}
		else
		{
			Save->bStructuresPacked = false;
			Save->StructureData.Reset();
			Save->Structures = MoveTemp(List.Items);
		}
		StructureCount = Save->bStructuresPacked ? List.Items.Num() : Save->Structures.Num();
		Engineering->CaptureTrenchState(Save->TrenchPosts, Save->TrenchAssaults);	// Kapitel GK
	}
	if (const UMilLogisticsSubsystem* Logistics = World ? World->GetSubsystem<UMilLogisticsSubsystem>() : nullptr)
	{
		Logistics->CaptureState(Save->Depots);
	}
	if (const UMilOrderSubsystem* Orders = World ? World->GetSubsystem<UMilOrderSubsystem>() : nullptr)
	{
		Orders->CaptureState(Save->Orders);
	}
	if (const UMilSeaSubsystem* Sea = World ? World->GetSubsystem<UMilSeaSubsystem>() : nullptr)
	{
		Sea->CaptureState(Save->Ships);
	}

	UE_LOG(LogMilSim, Log, TEXT("Spielstand erstellt: %d Einheiten, %d Fahrzeuge, %d Bauwerke, %d Minenfelder, %d Depots, %d Auftraege, Karte %s, Welt %s, %.1f s Gefecht"),
		Save->UnitCount, Save->VehicleCount, StructureCount, Save->Minefields.Num(), Save->Depots.Num(),
		Save->Orders.Num(), *Save->MapPackage,
		Save->bWorldEmbedded ? *FString::Printf(TEXT("eingebettet %d -> %d kB"), Save->WorldRawBytes / 1024, Save->WorldData.Num() / 1024)
			: (Save->WorldAssetPath.IsEmpty() ? TEXT("aus der Karte") : *Save->WorldAssetPath),
		Save->Scenario.Elapsed);
	return Save;
}

void UMilSaveSubsystem::GetSavedStructures(const UMilSaveGame& Save, TArray<FMilSavedStructure>& Out)
{
	if (!Save.bStructuresPacked)
	{
		Out = Save.Structures;
		return;
	}
	FMilSavedStructureList List;
	ReadStruct(Save.StructureData, List, true);
	Out = MoveTemp(List.Items);
}

FString UMilSaveSubsystem::NormalizeMapPackage(const FString& Package)
{
	// Im Editor heisst die Vorschaukarte UEDPIE_0_L_Foo; der Spielstand soll zur Karte L_Foo passen.
	FString Result = Package;
	int32 Slash = INDEX_NONE;
	Result.FindLastChar(TEXT('/'), Slash);
	FString Left = Slash == INDEX_NONE ? FString() : Result.Left(Slash + 1);
	FString Name = Slash == INDEX_NONE ? Result : Result.Mid(Slash + 1);
	Name = UWorld::RemovePIEPrefix(Name);
	return Left + Name;
}

bool UMilSaveSubsystem::SaveToSlot(const FString& SlotName, const FString& DisplayName)
{
	UMilSaveGame* Save = CreateSnapshot(DisplayName.IsEmpty() ? SlotName : DisplayName);
	if (!Save)
	{
		return false;
	}
	return UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
}

bool UMilSaveSubsystem::ApplySnapshot(const UMilSaveGame& Save, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason)
	{
		if (OutReason) { *OutReason = Reason; }
		UE_LOG(LogMilSim, Warning, TEXT("Spielstand nicht geladen: %s"), Reason);
		return false;
	};
	if (!UnitSubsystem || !VehicleSubsystem || !OrganizationSubsystem)
	{
		return Fail(TEXT("Systeme fehlen"));
	}
	if (Save.FormatVersion > UMilSaveGame::CurrentFormatVersion)
	{
		return Fail(TEXT("Spielstand stammt aus einer neueren Fassung"));
	}
	UWorld* World = GetWorld();
	const FString CurrentMap = NormalizeMapPackage(World ? World->GetOutermost()->GetName() : FString());
	if (!Save.MapPackage.IsEmpty() && !CurrentMap.IsEmpty() && Save.MapPackage != CurrentMap)
	{
		// Der Kartenwechsel beim Laden kommt mit der Oberflaeche (SL-M4); hier wird nur sauber abgelehnt.
		if (OutReason) { *OutReason = FString::Printf(TEXT("Spielstand gehoert zur Karte %s, offen ist %s"), *Save.MapPackage, *CurrentMap); }
		UE_LOG(LogMilSim, Warning, TEXT("Spielstand nicht geladen: falsche Karte (%s statt %s)"), *Save.MapPackage, *CurrentMap);
		return false;
	}

	// Welt zuerst: Gelaende, Strassen und Bauwerke stehen, bevor Einheiten darauf gesetzt werden.
	if (Save.bWorldEmbedded)
	{
		UMilWorldDescription* Description = NewObject<UMilWorldDescription>(this);
		if (!ReadWorld(Save.WorldData, *Description))
		{
			return Fail(TEXT("Weltbeschreibung im Spielstand ist nicht lesbar"));
		}
		LoadedWorld = Description;
		if (UMilWorldSubsystem* WorldSystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr)
		{
			FString Reason;
			if (!WorldSystem->Build(Description, &Reason))
			{
				return Fail(*FString::Printf(TEXT("Welt liess sich nicht aufbauen: %s"), *Reason));
			}
		}
	}
	else if (!Save.WorldAssetPath.IsEmpty())
	{
		UMilWorldDescription* Description = Cast<UMilWorldDescription>(FSoftObjectPath(Save.WorldAssetPath).TryLoad());
		if (!Description)
		{
			return Fail(TEXT("Weltbeschreibung des Spielstands fehlt"));
		}
		if (UMilWorldSubsystem* WorldSystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr)
		{
			// Schon aufgebaut? Dann bleibt sie stehen - sie kann sich nicht geaendert haben.
			if (WorldSystem->GetDescription() != Description)
			{
				FString Reason;
				if (!WorldSystem->Build(Description, &Reason))
				{
					return Fail(*FString::Printf(TEXT("Welt liess sich nicht aufbauen: %s"), *Reason));
				}
			}
		}
	}

	// Einheiten und Gliederung einlesen, danach die Laufzeittabellen neu aufbauen
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	Store.Reset();
	ReadStruct(Save.UnitStoreData, Store, Save.bCorePacked);
	Store.RebuildAfterLoad();

	FMilOrganizationModel& Model = OrganizationSubsystem->GetModelMutable();
	Model = FMilOrganizationModel();
	ReadStruct(Save.OrganizationData, Model, Save.bCorePacked);

	// Fahrzeuge wiederherstellen
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	VStore.Reset();
	int32 Missing = 0;
	for (const FMilSavedVehicle& Entry : Save.Vehicles)
	{
		const UMilVehicleDefinition* Definition = Cast<UMilVehicleDefinition>(Entry.Definition.TryLoad());
		if (!Definition)
		{
			++Missing;
			continue;
		}
		FMilVehicleIdentity Identity;
		Identity.Id = Entry.Id;
		Identity.Faction = Entry.Faction;
		Identity.Org = Entry.Org;
		FMilVehicleTransform Transform;
		Transform.Location = Entry.Location;
		Transform.Yaw = Entry.Yaw;
		FMilVehicleMotion Motion;
		Motion.Speed = Entry.Speed;
		Motion.TargetLocation = Entry.TargetLocation;
		Motion.Waypoints = Entry.Waypoints;
		Motion.NextWaypoint = Entry.NextWaypoint;
		Motion.RefinedUpTo = Entry.RefinedUpTo;
		Motion.Altitude = Entry.Altitude;
		Motion.bAirborne = Entry.bAirborne;
		FMilVehicleState State;
		State.Fuel = Entry.Fuel;
		State.bEngineOn = Entry.bEngineOn;
		State.bDestroyed = Entry.bDestroyed;
		State.RandomSeed = Entry.RandomSeed;
		State.Carrier = Entry.Carrier;
		State.CamoSeconds = Entry.CamoSeconds;
		State.bCamouflaging = Entry.bCamouflaging;
		State.Heat = Entry.Heat;
		State.bLightsOn = Entry.bLightsOn;
		FMilVehicleRuntime Runtime;
		Runtime.ZoneHealth.Append(Entry.ZoneHealth);
		Runtime.Seats.Append(Entry.Seats);
		Runtime.Stations.SetNum(Definition->WeaponStations.Num());
		Runtime.Countermeasures = Entry.Countermeasures;
		Runtime.SmokeSalvosUsed = Entry.SmokeSalvosUsed;
		VStore.AddLoaded(*Definition, Identity, Transform, Motion, State, Runtime);
	}
	// --- SL-M3: Subsysteme. Erst nach Einheiten und Fahrzeugen, weil die Zuordnung Soldat -> Bauwerk und die
	// Auftraege auf die geladenen Kennungen zeigen.
	// ZG-M9: Truemmer abraeumen; waehrend die Bauwerke ihren Zustand zurueckerhalten, faellt nichts neu
	UMilDebrisSubsystem* Debris = World ? World->GetSubsystem<UMilDebrisSubsystem>() : nullptr;
	if (Debris)
	{
		Debris->BeginRestore();
	}
	if (UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr)
	{
		TArray<FMilSavedStructure> SavedStructures;
		GetSavedStructures(Save, SavedStructures);
		Engineering->RestoreState(SavedStructures, Save.Minefields, Save.IEDs);
		Engineering->RestoreTrenchState(Save.TrenchPosts, Save.TrenchAssaults);	// Kapitel GK
	}
	if (UMilLogisticsSubsystem* Logistics = World ? World->GetSubsystem<UMilLogisticsSubsystem>() : nullptr)
	{
		Logistics->RestoreState(Save.Depots);
	}
	if (UMilSeaSubsystem* Sea = World ? World->GetSubsystem<UMilSeaSubsystem>() : nullptr)
	{
		Sea->RestoreState(Save.Ships);
	}
	if (UMilOrderSubsystem* Orders = World ? World->GetSubsystem<UMilOrderSubsystem>() : nullptr)
	{
		Orders->RestoreState(Save.Orders);
		// Befehlskennungen nachziehen, damit ein neuer Befehl nicht die Kennung eines geladenen Auftrags bekommt
		if (UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>())
		{
			Commands->ReserveCommandIds(Orders->HighestOrderId());
		}
	}

	// Szenario und Takt
	if (UMilScenarioSubsystem* Scenario = World ? World->GetSubsystem<UMilScenarioSubsystem>() : nullptr)
	{
		FMilScenarioSetup Setup;
		if (!Save.ScenarioJson.IsEmpty() && MilSim::Scenario::FromJson(Save.ScenarioJson, Setup))
		{
			Scenario->SetSetupForTest(Setup);
		}
		Scenario->RestoreState(Save.Scenario);
	}
	if (UMilBattleSubsystem* Battle = World ? World->GetSubsystem<UMilBattleSubsystem>() : nullptr)
	{
		Battle->RestoreState(Save.BattleRequestJson, Save.BattleTrackingJson);	// GS-M5
	}
	if (UMilGroundMarksSubsystem* GroundMarks = World ? World->GetSubsystem<UMilGroundMarksSubsystem>() : nullptr)
	{
		GroundMarks->RestoreState(Save.GroundMarks);	// ZG-M3/M4
	}
	if (Debris)
	{
		Debris->RestoreState(Save.Debris);	// ZG-M9: gespeicherte Stuecke eingefroren hinlegen
	}
	if (UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr)
	{
		Simulation->SetSimulatedStepsAfterLoad(Save.SimulatedSteps);
	}

	UE_LOG(LogMilSim, Log, TEXT("Spielstand geladen: %d Einheiten, %d Fahrzeuge, %.1f s Gefecht%s"),
		Store.Num(), VStore.Num(), Save.Scenario.Elapsed,
		Missing > 0 ? *FString::Printf(TEXT(", %d Fahrzeuge ohne Definition"), Missing) : TEXT(""));
	return true;
}

void UMilSaveSubsystem::RequestSave(const FString& SlotName, const FString& DisplayName)
{
	PendingSlot = SlotName;
	PendingDisplayName = DisplayName;
	bPendingSave = true;
}

bool UMilSaveSubsystem::ProcessPendingSave()
{
	if (!bPendingSave)
	{
		return false;
	}
	bPendingSave = false;
	const bool bOk = SaveToSlot(PendingSlot, PendingDisplayName);
	if (!bOk)
	{
		UE_LOG(LogMilSim, Warning, TEXT("Spielstand \"%s\" liess sich nicht schreiben"), *PendingSlot);
	}
	return bOk;
}

bool UMilSaveSubsystem::LoadFromSlot(const FString& SlotName, FString* OutReason)
{
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		if (OutReason) { *OutReason = TEXT("Spielstand nicht gefunden"); }
		return false;
	}
	UMilSaveGame* Save = Cast<UMilSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Save)
	{
		if (OutReason) { *OutReason = TEXT("Spielstand nicht lesbar"); }
		return false;
	}
	if (!Save->Migrate())
	{
		if (OutReason) { *OutReason = TEXT("Spielstand stammt aus einer neueren Fassung"); }
		return false;
	}
	return ApplySnapshot(*Save, OutReason);
}

bool UMilSaveSubsystem::SlotExists(const FString& SlotName)
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, 0);
}

bool UMilSaveSubsystem::DeleteSlot(const FString& SlotName)
{
	return UGameplayStatics::DeleteGameInSlot(SlotName, 0);
}

FString UMilSaveSubsystem::MakeSlotName(const FString& DisplayName)
{
	// Zeitstempel im Platznamen: beliebig viele benannte Staende, und keiner ueberschreibt versehentlich einen
	// anderen (Entscheidung des Benutzers 2026-10-26).
	FString Clean = DisplayName;
	for (const TCHAR Bad : { TEXT('/'), TEXT('\\'), TEXT(':'), TEXT('*'), TEXT('?'), TEXT('"'), TEXT('<'), TEXT('>'), TEXT('|'), TEXT(' ') })
	{
		Clean.ReplaceCharInline(Bad, TEXT('_'));
	}
	if (Clean.IsEmpty())
	{
		Clean = TEXT("Spielstand");
	}
	return FString::Printf(TEXT("%s_%s"), *Clean, *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
}

TArray<FMilSaveSlotInfo> UMilSaveSubsystem::ListSlots()
{
	TArray<FMilSaveSlotInfo> Result;
	const FString Directory = FPaths::ProjectSavedDir() / TEXT("SaveGames");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Directory / TEXT("*.sav")), true, false);
	for (const FString& File : Files)
	{
		const FString SlotName = FPaths::GetBaseFilename(File);
		const UMilSaveGame* Save = Cast<UMilSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
		if (!Save)
		{
			continue;	// fremde oder beschaedigte Datei - sie gehoert nicht in die Liste
		}
		FMilSaveSlotInfo& Info = Result.AddDefaulted_GetRef();
		Info.SlotName = SlotName;
		Info.DisplayName = Save->DisplayName.IsEmpty() ? SlotName : Save->DisplayName;
		Info.MapPackage = Save->MapPackage;
		Info.SavedAt = Save->SavedAt;
		Info.UnitCount = Save->UnitCount;
		Info.VehicleCount = Save->VehicleCount;
		Info.Elapsed = Save->Scenario.Elapsed;
		Info.bAutoSave = SlotName.StartsWith(AutoSavePrefix);
	}
	Result.Sort([](const FMilSaveSlotInfo& A, const FMilSaveSlotInfo& B) { return A.SavedAt > B.SavedAt; });
	return Result;
}

bool UMilSaveSubsystem::SaveAutoSave()
{
	// Vor dem Beenden: Die Simulation laeuft hier nicht mehr weiter, deshalb sofort und nicht erst am Taktende.
	return SaveToSlot(AutoSaveSlot, TEXT("Autostand (vor dem Beenden)"));
}
