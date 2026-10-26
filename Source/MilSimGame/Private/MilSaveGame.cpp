#include "MilSaveGame.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

namespace
{
	// Reflektierte Datentypen mit SaveGame-Feldern als Bytefolge schreiben bzw. lesen. Nur Felder mit
	// UPROPERTY(SaveGame) sind dabei - Laufzeitkram wie ID-Tabellen bleibt aussen vor und wird neu aufgebaut.
	template <typename T>
	void WriteStruct(const T& Value, TArray<uint8>& OutData)
	{
		OutData.Reset();
		FMemoryWriter Writer(OutData, true);
		FObjectAndNameAsStringProxyArchive Archive(Writer, true);
		Archive.ArIsSaveGame = true;
		T* Mutable = const_cast<T*>(&Value);
		T::StaticStruct()->SerializeTaggedProperties(Archive, reinterpret_cast<uint8*>(Mutable), T::StaticStruct(), nullptr);
	}

	template <typename T>
	void ReadStruct(const TArray<uint8>& Data, T& OutValue)
	{
		FMemoryReader Reader(Data, true);
		FObjectAndNameAsStringProxyArchive Archive(Reader, true);
		Archive.ArIsSaveGame = true;
		T::StaticStruct()->SerializeTaggedProperties(Archive, reinterpret_cast<uint8*>(&OutValue), T::StaticStruct(), nullptr);
	}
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
	Save->MapPackage = GetWorld() ? GetWorld()->GetOutermost()->GetName() : FString();

	// Einheiten und Gliederung als Archiv
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	WriteStruct(Store, Save->UnitStoreData);
	WriteStruct(OrganizationSubsystem->GetModel(), Save->OrganizationData);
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
	}
	Save->VehicleCount = Save->Vehicles.Num();
	UE_LOG(LogMilSim, Log, TEXT("Spielstand erstellt: %d Einheiten, %d Fahrzeuge, Karte %s"),
		Save->UnitCount, Save->VehicleCount, *Save->MapPackage);
	return Save;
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

	// Einheiten und Gliederung einlesen, danach die Laufzeittabellen neu aufbauen
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	Store.Reset();
	ReadStruct(Save.UnitStoreData, Store);
	Store.RebuildAfterLoad();

	FMilOrganizationModel& Model = OrganizationSubsystem->GetModelMutable();
	Model = FMilOrganizationModel();
	ReadStruct(Save.OrganizationData, Model);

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
		Motion.Altitude = Entry.Altitude;
		Motion.bAirborne = Entry.bAirborne;
		FMilVehicleState State;
		State.Fuel = Entry.Fuel;
		State.bEngineOn = Entry.bEngineOn;
		State.bDestroyed = Entry.bDestroyed;
		State.RandomSeed = Entry.RandomSeed;
		State.Carrier = Entry.Carrier;
		FMilVehicleRuntime Runtime;
		Runtime.ZoneHealth.Append(Entry.ZoneHealth);
		Runtime.Seats.Append(Entry.Seats);
		Runtime.Stations.SetNum(Definition->WeaponStations.Num());
		Runtime.Countermeasures = Entry.Countermeasures;
		Runtime.SmokeSalvosUsed = Entry.SmokeSalvosUsed;
		VStore.AddLoaded(*Definition, Identity, Transform, Motion, State, Runtime);
	}
	UE_LOG(LogMilSim, Log, TEXT("Spielstand geladen: %d Einheiten, %d Fahrzeuge%s"),
		Store.Num(), VStore.Num(), Missing > 0 ? *FString::Printf(TEXT(", %d Fahrzeuge ohne Definition"), Missing) : TEXT(""));
	return true;
}

bool UMilSaveSubsystem::LoadFromSlot(const FString& SlotName, FString* OutReason)
{
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		if (OutReason) { *OutReason = TEXT("Spielstand nicht gefunden"); }
		return false;
	}
	const UMilSaveGame* Save = Cast<UMilSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Save)
	{
		if (OutReason) { *OutReason = TEXT("Spielstand nicht lesbar"); }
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
