#include "MilPerceptionSubsystem.h"
#include "MilSimLog.h"
#include "MilWeaponDefinition.h"
#include "MilCombatSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleDefinition.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilSimLODSubsystem.h"
#include "MilSimSettings.h"
#include "MilSmokeSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilPosture.h"
#include "MilSpatialGrid.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilWorldSubsystem.h"
#include "MilWorldDescription.h"
#include "MilVehicleMovementSubsystem.h"

static TAutoConsoleVariable<int32> CVarMilShowPerception(
	TEXT("MilSim.Debug.ShowPerception"), 0,
	TEXT("1 = Sichtweite der ausgewaehlten Einheiten (gruen) und Kontakte der Spielerfraktion (rot gesehen, orange gehoert)."));

bool UMilPerceptionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilPerceptionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	SimLODSubsystem = Collection.InitializeDependency<UMilSimLODSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	VehicleMovementSubsystem = Collection.InitializeDependency<UMilVehicleMovementSubsystem>();
	SmokeSubsystem = Collection.InitializeDependency<UMilSmokeSubsystem>();
	UnitSubsystem->OnUnitConditionChanged.AddUObject(this, &UMilPerceptionSubsystem::HandleUnitConditionChanged);
}

void UMilPerceptionSubsystem::Deinitialize()
{
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitConditionChanged.RemoveAll(this);
	}
	Contacts.Reset();
	Super::Deinitialize();
}

void UMilPerceptionSubsystem::HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After)
{
	// Ausgefallene Gegner sind keine Kontakte mehr
	if (After == MilSimTags::Condition_Incapacitated || After == MilSimTags::Condition_Dead || After == MilSimTags::Condition_Captured)
	{
		for (TPair<FGameplayTag, FMilContactList>& Pair : Contacts)
		{
			Pair.Value.Remove(Unit);
		}
	}
}

void UMilPerceptionSubsystem::ReportSeen(const FGameplayTag& ObserverFaction, FMilUnitId Target, const FVector& Location, float RangeRatio)
{
	Contacts.FindOrAdd(ObserverFaction).ReportSeen(Target, Location, Now, RangeRatio);
}

void UMilPerceptionSubsystem::UpdateNightFlares()
{
	if (Now < NextNightFlareTime)
	{
		return;
	}
	NextNightFlareTime = Now + MilSim::Perception::NightFlareIntervalSeconds;
	const UMilScenarioSubsystem* Scenario = GetWorld() ? GetWorld()->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
	UMilCombatSubsystem* Combat = GetWorld() ? GetWorld()->GetSubsystem<UMilCombatSubsystem>() : nullptr;
	if (!Scenario || !Combat || MilSim::Perception::Darkness(Scenario->GetSetup().Options.HourOfDay) < MilSim::Perception::NightHoldFireDarkness)
	{
		return;
	}
	// Traeger einer Leuchtpistole mit Munition, handlungsfaehig, nicht im Fahrzeug - je Seite
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TConstArrayView<FMilUnitSecondary> Secondary = Store.GetSecondary();
	TMap<FGameplayTag, TArray<int32>> Carriers;
	for (int32 i = 0; i < Secondary.Num(); ++i)
	{
		const UMilWeaponDefinition* Weapon = Secondary[i].Weapon;
		if (Weapon && Weapon->Secondary.Effect == EMilSecondaryEffect::Flare && Secondary[i].Ammo > 0 && Secondary[i].Cooldown <= 0.f
			&& MilSim::Health::CanAct(Store.GetHealth()[i]) && !CrewSubsystem->IsInVehicle(i))
		{
			Carriers.FindOrAdd(Store.GetIdentities()[i].Faction).Add(i);
		}
	}
	if (Carriers.IsEmpty())
	{
		return;
	}
	TArray<FGameplayTag> Factions;
	Contacts.GetKeys(Factions);
	Factions.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return A.GetTagName().LexicalLess(B.GetTagName()); });
	TArray<const FMilContact*> Sorted;
	for (const FGameplayTag& Faction : Factions)
	{
		const TArray<int32>* Own = Carriers.Find(Faction);
		if (!Own)
		{
			continue;
		}
		Contacts[Faction].GetSorted(Sorted);
		for (const FMilContact* Contact : Sorted)
		{
			// gehoert, frisch, nicht gesehen und noch nicht beleuchtet
			if (Contact->LastHeardTime < 0.0 || Now - Contact->LastHeardTime > MilSim::Perception::NightFlareHeardSeconds
				|| Contact->IsSeen(Now, SeenMemorySeconds) || IsIlluminated(Contact->Location))
			{
				continue;
			}
			int32 Best = INDEX_NONE;
			float BestDistance = 0.f;
			for (const int32 Carrier : *Own)
			{
				const float Distance = static_cast<float>(FVector::Dist2D(Store.GetTransforms()[Carrier].Location, Contact->Location));
				if (Distance <= Secondary[Carrier].Weapon->Stats.MaxRange && (Best == INDEX_NONE || Distance < BestDistance))
				{
					Best = Carrier;
					BestDistance = Distance;
				}
			}
			if (Best != INDEX_NONE && Combat->OrderSecondary(Best, Contact->Location, FMilVehicleId()))
			{
				++NightFlaresFired;
				UE_LOG(LogMilSim, Verbose, TEXT("NA-M5: Leuchtkugel von %s auf gehoerten Gegner"), *Store.GetIdentities()[Best].Id.ToString());
				break;	// je Seite eine je Durchlauf
			}
		}
	}
}

void UMilPerceptionSubsystem::RefreshGlareSources()
{
	GlareSources.Reset();
	if (!FlareSource)
	{
		FlareSource = GetWorld() ? GetWorld()->GetSubsystem<UMilCombatSubsystem>() : nullptr;
	}
	if (FlareSource)
	{
		for (const UMilCombatSubsystem::FMilMarker& Flare : FlareSource->GetFlares())
		{
			if (Flare.SecondsLeft > 0.f)
			{
				GlareSources.Add(Flare.Location);
			}
		}
	}
	if (const UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr)
	{
		// KG-M6: nur die brennenden (vorher alle Bauwerke je Aufruf - auf 20 x 40 km ueber 160 000, 1,3 ms je Schritt)
		const TConstArrayView<FMilStructureState> Structures = Engineering->GetStructures();
		for (const int32 s : Engineering->GetBurning())
		{
			if (Structures.IsValidIndex(s) && !Structures[s].bDestroyed && Structures[s].Fire > 0.f)
			{
				GlareSources.Add(Structures[s].Location);
			}
		}
	}
}

bool UMilPerceptionSubsystem::IsThermalGlare(const FVector& Location) const
{
	for (const FVector& Source : GlareSources)
	{
		if (FVector::DistSquared2D(Source, Location) <= FMath::Square(MilSim::Perception::ThermalGlareRadius))
		{
			return true;
		}
	}
	return false;
}

bool UMilPerceptionSubsystem::IsIlluminated(const FVector& Location) const
{
	if (!FlareSource)
	{
		FlareSource = GetWorld() ? GetWorld()->GetSubsystem<UMilCombatSubsystem>() : nullptr;	// einmal suchen (Grundlast)
	}
	if (!FlareSource)
	{
		return false;
	}
	for (const UMilCombatSubsystem::FMilMarker& Flare : FlareSource->GetFlares())
	{
		if (Flare.SecondsLeft > 0.f && FVector::DistSquared2D(Flare.Location, Location) <= FMath::Square(Flare.Radius))
		{
			return true;
		}
	}
	return false;
}

void UMilPerceptionSubsystem::ComputeConditions(float OutCondition[3], float OutOptics[3], float* OutPrecipitation, float* OutRevealed) const
{
	if (OutRevealed)
	{
		*OutRevealed = 1.f;
	}
	for (int32 d = 0; d < 3; ++d)
	{
		OutCondition[d] = 1.f;
		if (OutOptics)
		{
			OutOptics[d] = 1.f;
		}
	}
	const UMilScenarioSubsystem* Scenario = GetWorld() ? GetWorld()->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
	if (!Scenario)
	{
		return;
	}
	const FMilScenarioOptions& Options = Scenario->GetSetup().Options;
	if (OutPrecipitation)
	{
		*OutPrecipitation = Options.Precipitation;
	}
	if (OutRevealed)
	{
		*OutRevealed = MilSim::Perception::WeatherFactor(Options.Precipitation, Options.Fog);
	}
	for (int32 d = 0; d < 3; ++d)
	{
		OutCondition[d] = MilSim::Perception::DeviceConditionFactor(static_cast<EMilNightDevice>(d), Options.HourOfDay, Options.Precipitation, Options.Fog);
		if (OutOptics)
		{
			OutOptics[d] = MilSim::Perception::NightOpticsFactor(static_cast<EMilNightDevice>(d), Options.HourOfDay);
		}
	}
}

int32 UMilPerceptionSubsystem::GetSeenLevel(const FGameplayTag& Faction, FMilUnitId Unit) const
{
	const FMilContactList* List = Contacts.Find(Faction);
	const FMilContact* Contact = List ? List->Find(Unit) : nullptr;
	return Contact && Contact->IsSeen(Now, SeenMemorySeconds) ? Contact->Level : -1;
}

int32 UMilPerceptionSubsystem::GetVehicleSeenLevel(const FGameplayTag& Faction, FMilVehicleId Vehicle) const
{
	const FMilContactList* List = Contacts.Find(Faction);
	const FMilContact* Contact = List ? List->FindVehicle(Vehicle) : nullptr;
	return Contact && Contact->IsSeen(Now, SeenMemorySeconds) ? Contact->Level : -1;
}

FGameplayTag UMilPerceptionSubsystem::GetViewerFaction() const
{
	if (!GetDefault<UMilSimSettings>()->bHideUnknownEnemyModels)
	{
		return FGameplayTag();
	}
	const AMilPlayerController* PC = GetWorld() ? Cast<AMilPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr;
	const UMilSelectionComponent* Selection = PC ? PC->GetSelectionComponent() : nullptr;
	return Selection ? Selection->GetPlayerFaction() : FGameplayTag();
}

bool UMilPerceptionSubsystem::ShowUnitModel(const FGameplayTag& Viewer, const FGameplayTag& Target, FMilUnitId Unit) const
{
	if (!Viewer.IsValid() || Target == Viewer)
	{
		return true;
	}
	const FMilContactList* List = Contacts.Find(Viewer);
	return MilSim::Perception::ShowEnemyModel(List ? List->Find(Unit) : nullptr, Now);
}

bool UMilPerceptionSubsystem::ShowVehicleModel(const FGameplayTag& Viewer, const FGameplayTag& Target, FMilVehicleId Vehicle) const
{
	if (!Viewer.IsValid() || Target == Viewer)
	{
		return true;
	}
	const FMilContactList* List = Contacts.Find(Viewer);
	return MilSim::Perception::ShowEnemyModel(List ? List->FindVehicle(Vehicle) : nullptr, Now);
}

bool UMilPerceptionSubsystem::IsBlockedByForest(const FVector& From, const FVector& To) const
{
	const UMilWorldSubsystem* WorldSub = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	const UMilWorldDescription* WorldDesc = WorldSub ? WorldSub->GetDescription() : nullptr;
	static const FGameplayTag ForestTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"), false);
	return WorldDesc && ForestTag.IsValid() && MilSim::Perception::ForestBetweenCm(
		[WorldDesc](const FVector& P) { return WorldDesc->SurfaceAt(P) == ForestTag; }, From, To) > MilSim::Perception::ForestBlockCm;
}

void UMilPerceptionSubsystem::NotifyShot(int32 ShooterIndex)
{
	if (ShooterIndex < 0)
	{
		return;
	}
	if (LastShotTime.Num() <= ShooterIndex)
	{
		const int32 OldNum = LastShotTime.Num();
		LastShotTime.SetNumUninitialized(ShooterIndex + 1);
		for (int32 i = OldNum; i < LastShotTime.Num(); ++i)
		{
			LastShotTime[i] = -1.0;
		}
	}
	LastShotTime[ShooterIndex] = Now;
	if (RecentShooterMask.Num() <= ShooterIndex)
	{
		RecentShooterMask.Add(false, ShooterIndex + 1 - RecentShooterMask.Num());
	}
	if (!RecentShooterMask[ShooterIndex])
	{
		RecentShooterMask[ShooterIndex] = true;
		RecentShooters.Add(ShooterIndex);
	}
}

bool UMilPerceptionSubsystem::HasFiredRecently(int32 UnitIndex) const
{
	return LastShotTime.IsValidIndex(UnitIndex) && LastShotTime[UnitIndex] >= 0.0 && Now - LastShotTime[UnitIndex] <= FiringSignatureSeconds;
}

bool UMilPerceptionSubsystem::IsSeenBy(const FGameplayTag& Faction, FMilUnitId Unit) const
{
	const FMilContactList* List = Contacts.Find(Faction);
	return List && List->IsSeen(Unit, Now, SeenMemorySeconds);
}

void UMilPerceptionSubsystem::SimulateStep(float StepSeconds, const FMilSpatialGrid& Grid, TConstArrayView<uint8> GridGroups)
{
	Now += StepSeconds;
	// Takt aus dem Schrittzaehler der Simulation (Szenariostart setzt ihn zurueck -> reproduzierbar)
	Step = SimLODSubsystem->GetStepIndex();
	UpdateSpotting(Grid, GridGroups);
	UpdateVehicleHearing();
	UpdateNightFlares();	// NA-M5
	if (Step % HearingInterval != 0)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	// Bestehende Ziele gelten als weiter gesehen (Sichtlinie bei der Zielwahl geprueft, Ziel noch in Reichweite)
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const FMilUnitId Target = Store.GetCombat()[i].Target;
		if (Target.IsValid() && MilSim::Health::CanAct(Store.GetHealth()[i]))
		{
			if (const FMilUnitTransform* TargetTransform = Store.FindTransform(Target))
			{
				ReportSeen(Store.GetIdentities()[i].Faction, Target, TargetTransform->Location);
			}
		}
	}
	UpdateHearing();
	for (TPair<FGameplayTag, FMilContactList>& Pair : Contacts)
	{
		Pair.Value.Prune(Now, ForgetSeconds);
	}
}

void UMilPerceptionSubsystem::UpdateSpotting(const FMilSpatialGrid& /*Grid*/, TConstArrayView<uint8> /*GridGroups*/)
{
	SpotTracesLastStep = 0;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	// Tageszeit und Wetter (UT-M5): gelten fuer alle Beobachter gleich, deshalb einmal je Durchlauf bestimmt
	// NA-M1: je Geraetestufe (keine, Restlichtverstaerker, Waermebild) ein Faktor und der Abschlag der Stufen am Kontakt
	float DeviceCondition[3];
	float DeviceOptics[3];
	float Precipitation = 0.f;
	float Revealed = 1.f;	// NA-M3: feuernd oder beleuchtet - nur Wetter
	ComputeConditions(DeviceCondition, DeviceOptics, &Precipitation, &Revealed);
	RefreshGlareSources();	// NA-Rest: Blendung im Waermebild
	const UMilScenarioSubsystem* SpotScenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>();
	const float SpotHour = SpotScenario ? SpotScenario->GetSetup().Options.HourOfDay : 12.f;	// NA-Rest: Generation
	// TA-M3: Wald aus der Bodenkarte der Weltbeschreibung (ohne Weltbeschreibung - Testkarten - kein Wald)
	const UMilWorldSubsystem* WorldSub = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
	const UMilWorldDescription* WorldDesc = WorldSub ? WorldSub->GetDescription() : nullptr;
	static const FGameplayTag ForestTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Forest"), false);
	auto IsForest = [WorldDesc](const FVector& P) { return WorldDesc && ForestTag.IsValid() && WorldDesc->SurfaceAt(P) == ForestTag; };
	auto ForestBlocks = [&IsForest, WorldDesc](const FVector& From, const FVector& To)
	{
		return WorldDesc && MilSim::Perception::ForestBetweenCm(IsForest, From, To) > MilSim::Perception::ForestBlockCm;
	};
	// TA-M1: Sichtbarkeit der Fahrzeuge als Ziel (Silhouette x Staub), einmal je Durchlauf fuer alle
	{
		const FMilVehicleStore& VS = VehicleSubsystem->GetStore();
		static const FGameplayTag Road = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road"), false);
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		static const FGameplayTag Snow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow"), false);
		static const FGameplayTag Mud = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud"), false);
		const UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
		VehicleVisibility.SetNumUninitialized(VS.Num());
		VehicleThermalVisibility.SetNumUninitialized(VS.Num());
		for (int32 v = 0; v < VS.Num(); ++v)
		{
			const UMilVehicleDefinition* Definition = VS.GetDefinitions()[v];
			float Visibility = Definition ? MilSim::Perception::VehicleSilhouetteFactor(Definition->Dimensions) : 1.f;
			const float Speed = VS.GetMotions()[v].Speed;
			if (Definition && Definition->Category == EMilVehicleCategory::Land && FMath::Abs(Speed) >= MilSim::Perception::DustMinSpeedCm && Movement)
			{
				const FGameplayTag Surface = Movement->GetSurface(v);	// die Bewegung kennt den Boden schon (keine neue Abfrage)
				const bool bNoDust = Surface == Road || Surface == Water || Surface == Snow || Surface == Mud;
				Visibility *= MilSim::Perception::DustFactor(Speed, bNoDust, Precipitation);
			}
			// TA-M3: Fahrzeug im Wald
			const float Silhouette = Definition ? MilSim::Perception::VehicleSilhouetteFactor(Definition->Dimensions) : 1.f;
			float Forest = 1.f;
			if (IsForest(VS.GetTransforms()[v].Location))
			{
				Visibility *= MilSim::Perception::ForestTargetFactor;
				Forest = MilSim::Perception::ForestTargetFactor;
			}
			// TA-M2: Tarnung (im Stand voll, in Fahrt nur noch Zweige)
			const MilSim::Perception::EMilCamoLevel Camo = MilSim::Perception::CamoLevel(VS.GetStates()[v].CamoSeconds);
			Visibility *= MilSim::Perception::CamoFactor(Camo, FMath::Abs(Speed) > 50.f);
			VehicleVisibility[v] = Visibility;
			// NA-M2: im Waermebild zaehlt die Waerme statt Staub und gewoehnlichem Netz; Luft- und Seefahrzeuge gelten heiss
			const bool bLand = Definition && Definition->Category == EMilVehicleCategory::Land;
			VehicleThermalVisibility[v] = Silhouette * Forest
				* MilSim::Perception::ThermalSignatureFactor(bLand ? VS.GetStates()[v].Heat : 1.f)
				* (bLand ? MilSim::Perception::ThermalCamoFactor(Camo, FMath::Abs(Speed) > 50.f, Definition->bMultispectralCamo) : 1.f);
		}
	}
	const TConstArrayView<FMilOrgId> Roots = SimLODSubsystem->GetRoots();
	const TConstArrayView<FMilOrgRelevanceInput> Inputs = SimLODSubsystem->GetRootInputs();
	TArray<TPair<float, int32>> Candidates;
	TMap<int32, float> CandidateRatio;	// TA-M5: Entfernung / Erkennungsreichweite je Kandidat
	for (int32 r = 0; r < Roots.Num() && r < Inputs.Num(); ++r)
	{
		// Gestaffelt: jeder Verband einmal je SpotInterval Schritte
		if ((Step + r) % SpotInterval != 0 || !Inputs[r].bValid)
		{
			continue;
		}
		const TConstArrayView<int32> Members = SimLODSubsystem->GetRootUnitIndices(r);
		TArray<int32, TInlineAllocator<64>> Active;
		for (const int32 Index : Members)
		{
			if (Store.GetIdentities().IsValidIndex(Index) && MilSim::Health::CanAct(Store.GetHealth()[Index]))
			{
				Active.Add(Index);
			}
		}
		if (Active.IsEmpty())
		{
			continue;
		}
		// Beobachter reihum (alle Positionen des Verbandes kommen nacheinander dran)
		int32& Round = SpotRound.FindOrAdd(Roots[r]);
		const int32 Observer = Active[Round % Active.Num()];
		++Round;
		float SightRange = Store.GetStats()[Observer].Perception.SightRange * Store.GetExperience()[Observer].Factors.Detection; // Erfahrung (N-M2)
		// Aufgesessen (A-M5): Optik des Fahrzeugs (Sichtweite der Definition) und Augenhoehe ueber dem Dach bzw. Mast
		float EyeHeight = 150.f;
		EMilNightDevice Device = Store.GetStats()[Observer].Perception.NightDevice;	// NA-M1
		uint8 ThermalGeneration = Store.GetStats()[Observer].Perception.ThermalGeneration;	// NA-Rest
		float Optics = 1.f;	// TA-M5: Fahrzeugoptik, Waermebild bzw. Mast lassen weiter erkennen und identifizieren
		{
			const FMilVehicleId ObserverVehicle = CrewSubsystem->GetVehicleOf(Store.GetIdentities()[Observer].Id);
			if (const UMilVehicleDefinition* VehicleDef = ObserverVehicle.IsValid() ? VehicleSubsystem->GetStore().FindDefinition(ObserverVehicle) : nullptr)
			{
				SightRange = FMath::Max(SightRange, VehicleDef->Perception.SightRange * Store.GetExperience()[Observer].Factors.Detection);
				// AU-M3: Mast nur im Stand (in Fahrt eingefahren), Waermebild der Besatzung bei Nacht und Nebel
				const int32 VehicleIndex = VehicleSubsystem->GetStore().IndexOf(ObserverVehicle);
				const bool bVehicleMoving = VehicleIndex != INDEX_NONE && FMath::Abs(VehicleSubsystem->GetStore().GetMotions()[VehicleIndex].Speed) > 50.f;
				EyeHeight = VehicleDef->Dimensions.Z + (bVehicleMoving ? 0.f : VehicleDef->MastHeight);
				// NA-M1: das bessere Geraet von Soldat und Fahrzeug (Waermebild der Besatzung, sonst die Stufe der Definition)
				const EMilNightDevice VehicleDevice = VehicleDef->bThermalSight ? EMilNightDevice::Thermal : VehicleDef->Perception.NightDevice;
				if (VehicleDevice == EMilNightDevice::Thermal)
				{
					ThermalGeneration = Device == EMilNightDevice::Thermal
						? FMath::Max(ThermalGeneration, VehicleDef->Perception.ThermalGeneration) : VehicleDef->Perception.ThermalGeneration;
				}
				Device = MilSim::Perception::BetterDevice(Device, VehicleDevice);
				Optics = MilSim::Perception::VehicleOpticsFactor;
			}
		}
		const float ObserverCondition = DeviceCondition[FMath::Clamp(static_cast<int32>(Device), 0, 2)]	// Tageszeit, Wetter, Geraet
			* MilSim::Perception::NightGenerationFactor(Device, ThermalGeneration, SpotHour);	// NA-Rest: Generation
		// NA-Rest: Blendung - ein Ziel am Brand oder an der Leuchtkugel sieht man im Waermebild nur wie mit Restlichtverstaerker
		const bool bGlareCheck = Device == EMilNightDevice::Thermal && !GlareSources.IsEmpty();
		const float GlareCondition = FMath::Min(ObserverCondition, DeviceCondition[static_cast<int32>(EMilNightDevice::Intensifier)]);
		Optics *= DeviceOptics[FMath::Clamp(static_cast<int32>(Device), 0, 2)];
		const float SearchRadius = SightRange * MaxSignatureFactor;
		if (SimLODSubsystem->GetEnemyDistance(Observer) > SearchRadius)
		{
			continue;
		}
		const FGameplayTag& Faction = Store.GetIdentities()[Observer].Faction;
		const FVector ObserverLocation = Store.GetTransforms()[Observer].Location;
		// Blickfeld (UT-M5) gilt nur, solange der Beobachter **marschiert**: Wer unterwegs ist, schaut nach
		// vorn und uebersieht die Flanke eher. Wer steht, beobachtet seinen Sektor und dreht dabei den Kopf -
		// sein Koerper-Yaw ist dann keine Blickrichtung, und ein Kegel darauf machte stehende Posten blind.
		const bool bObserverMoving = Store.GetMovements()[Observer].Velocity.SizeSquared2D() > FMath::Square(30.f);
		const FVector2D Observer2D(ObserverLocation);
		const FMilContactList* Known = Contacts.Find(Faction);
		// Gegnerische Verbaende in Reichweite (Schwerpunkt/Radius), je Verband reihum drei noch nicht frisch gesehene Soldaten
		Candidates.Reset();
		CandidateRatio.Reset();
		for (int32 e = 0; e < Roots.Num() && e < Inputs.Num(); ++e)
		{
			const FMilOrgRelevanceInput& Enemy = Inputs[e];
			if (!Enemy.bValid || Enemy.Faction == Faction
				|| FVector2D::Distance(Enemy.Center, Observer2D) - Enemy.Radius > SearchRadius)
			{
				continue;
			}
			const TConstArrayView<int32> EnemyMembers = SimLODSubsystem->GetRootUnitIndices(e);
			if (EnemyMembers.IsEmpty())
			{
				continue;
			}
			for (int32 Try = 0; Try < 3; ++Try)
			{
				const int32 j = EnemyMembers[(Round * 3 + Try + r) % EnemyMembers.Num()];
				if (!Store.GetIdentities().IsValidIndex(j) || !MilSim::Health::CanAct(Store.GetHealth()[j]) || CrewSubsystem->IsHiddenInVehicle(j)
					|| (Known && Known->IsSeen(Store.GetIdentities()[j].Id, Now, SeenMemorySeconds * 0.5)))
				{
					continue;
				}
				const FMilUnitStats& TargetStats = Store.GetStats()[j];
				const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
				const float Visibility = Store.GetCurrentPostureModifiers(j).VisibilityFactor
					* (Engineering ? Engineering->ConcealmentFactor(j) : 1.f) // Tarnung (H-M5)
					* (IsForest(Store.GetTransforms()[j].Location) ? MilSim::Perception::ForestTargetFactor : 1.f); // TA-M3: im Wald
				const bool bMoving = Store.GetMovements()[j].Velocity.SizeSquared2D() > FMath::Square(30.f);
				const bool bFiring = HasFiredRecently(j);
				float Detection = MilSim::Perception::DetectionRange(SightRange, Visibility, bMoving, bFiring, TargetStats.Perception);
				// Blickfeld (UT-M5): Wer marschiert und zur Seite oder nach hinten schaut, erkennt spaeter.
				if (bObserverMoving)
				{
					Detection *= MilSim::Perception::ViewConeFactor(Store.GetTransforms()[Observer].Yaw,
						Store.GetTransforms()[j].Location - ObserverLocation, Store.GetStats()[Observer].Perception);
				}
				// Tageszeit und Wetter (UT-M5), Geraet (NA-M1); Muendungsfeuer und Leuchtkugel heben die Dunkelheit auf (NA-M3)
				const float TargetCondition = bGlareCheck && IsThermalGlare(Store.GetTransforms()[j].Location) ? GlareCondition : ObserverCondition;
				Detection *= TargetCondition < Revealed && (bFiring || IsIlluminated(Store.GetTransforms()[j].Location))
					? MilSim::Perception::RevealedCondition(TargetCondition, Revealed) : TargetCondition;
				const float Distance = static_cast<float>(FVector::Dist(ObserverLocation, Store.GetTransforms()[j].Location));
				if (Distance <= Detection)
				{
					Candidates.Add({ Distance, j });
					CandidateRatio.Add(j, Distance / FMath::Max(1.f, Detection * Optics));
				}
			}
		}
		Candidates.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
		const FVector Eye = ObserverLocation + FVector(0.f, 0.f, EyeHeight);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MilSpotting), false);
		// Gegnerische Fahrzeuge (P5-M4): wenige Objekte -> alle pruefen, die nicht frisch gesehen sind
		const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
		int32 VehicleTraces = 0;
		for (int32 v = 0; v < VStore.Num() && VehicleTraces < MaxSpotTraces; ++v)
		{
			const FMilVehicleIdentity& VehicleIdentity = VStore.GetIdentities()[v];
			const FMilContact* KnownVehicle = Known ? Known->FindVehicle(VehicleIdentity.Id) : nullptr;
			if (VehicleIdentity.Faction == Faction || (KnownVehicle && KnownVehicle->IsSeen(Now, SeenMemorySeconds * 0.5)))
			{
				continue;
			}
			const FVector VehicleLocation = VStore.GetTransforms()[v].Location;
			const bool bMoving = FMath::Abs(VStore.GetMotions()[v].Speed) > 50.f;
			// NA-Rest: Blendung - am Brand bzw. an der Leuchtkugel zaehlt nicht die Waermesignatur, sondern das Restlicht
			const bool bVehicleGlare = bGlareCheck && IsThermalGlare(VehicleLocation);
			const EMilNightDevice TargetDevice = bVehicleGlare ? EMilNightDevice::Intensifier : Device;
			const float VehicleCondition = bVehicleGlare ? GlareCondition : ObserverCondition;
			float Detection = MilSim::Perception::DetectionRange(SightRange, GetVehicleVisibility(v, TargetDevice),
				bMoving, false, VStore.GetDefinitions()[v]->Perception);	// TA-M1: Silhouette und Staub statt fest 1,0
			if (bObserverMoving)
			{
				Detection *= MilSim::Perception::ViewConeFactor(Store.GetTransforms()[Observer].Yaw,
					VStore.GetTransforms()[v].Location - ObserverLocation, Store.GetStats()[Observer].Perception);
			}
			// NA-M1: Geraet des Beobachters auch gegen Fahrzeuge (vorher immer bloses Auge); NA-M3: Leuchtkugel;
			// NA-M4: ein Fahrzeug mit Licht ist bei Dunkelheit weithin zu sehen
			const bool bLights = VStore.GetStates()[v].bLightsOn;
			Detection *= VehicleCondition < Revealed && (bLights || IsIlluminated(VehicleLocation))
				? MilSim::Perception::RevealedCondition(VehicleCondition, Revealed) * (bLights ? MilSim::Perception::LightsSignatureFactor : 1.f)
				: VehicleCondition;
			if (FVector::Dist(ObserverLocation, VehicleLocation) > Detection)
			{
				continue;
			}
			FHitResult VehicleHit;
			++SpotTracesLastStep;
			++VehicleTraces;
			const FVector VehicleCenter = VehicleLocation + FVector(0.f, 0.f, VStore.GetDefinitions()[v]->Dimensions.Z * 0.6f);
			if (!SmokeSubsystem->BlocksSight(Eye, VehicleCenter) && !ForestBlocks(Eye, VehicleCenter)
				&& !GetWorld()->LineTraceSingleByChannel(VehicleHit, Eye, VehicleCenter, ECC_WorldStatic, Params))
			{
				Contacts.FindOrAdd(Faction).ReportVehicleSeen(VehicleIdentity.Id, VehicleLocation, Now,
					static_cast<float>(FVector::Dist(ObserverLocation, VehicleLocation)) / FMath::Max(1.f, Detection * Optics));	// TA-M5
			}
		}
		for (int32 k = 0; k < Candidates.Num() && k < MaxSpotTraces; ++k)
		{
			const int32 j = Candidates[k].Value;
			const FVector Target = Store.GetTransforms()[j].Location + FVector(0.f, 0.f, 80.f);
			FHitResult Hit;
			++SpotTracesLastStep;
			if (!SmokeSubsystem->BlocksSight(Eye, Target) && !ForestBlocks(Eye, Target)
				&& !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_WorldStatic, Params))
			{
				const float* Ratio = CandidateRatio.Find(j);
				ReportSeen(Faction, Store.GetIdentities()[j].Id, Store.GetTransforms()[j].Location, Ratio ? *Ratio : 0.f);
			}
		}
	}
}

void UMilPerceptionSubsystem::UpdateHearing()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TConstArrayView<FMilOrgId> Roots = SimLODSubsystem->GetRoots();
	const TConstArrayView<FMilOrgRelevanceInput> Inputs = SimLODSubsystem->GetRootInputs();
	RecentShooters.Sort();
	for (const int32 Shooter : RecentShooters)
	{
		if (!Store.GetIdentities().IsValidIndex(Shooter))
		{
			continue;
		}
		const FMilUnitIdentity& Identity = Store.GetIdentities()[Shooter];
		const FVector Source = Store.GetTransforms()[Shooter].Location;
		const float NoiseRange = Store.GetWeaponStats()[Shooter].ShotNoiseRange;
		// Je fremder Fraktion: naechster gueltiger Verband innerhalb der Hoerweite (Rand)
		TMap<FGameplayTag, float> NearestByFaction;
		for (int32 r = 0; r < Roots.Num() && r < Inputs.Num(); ++r)
		{
			const FMilOrgRelevanceInput& Input = Inputs[r];
			if (!Input.bValid || Input.Faction == Identity.Faction)
			{
				continue;
			}
			const float EdgeDistance = FMath::Max(0.f, static_cast<float>(FVector2D::Distance(Input.Center, FVector2D(Source))) - Input.Radius);
			if (EdgeDistance <= NoiseRange)
			{
				float& Nearest = NearestByFaction.FindOrAdd(Input.Faction, TNumericLimits<float>::Max());
				Nearest = FMath::Min(Nearest, EdgeDistance);
			}
		}
		for (const TPair<FGameplayTag, float>& Pair : NearestByFaction)
		{
			const float Accuracy = MilSim::Perception::HearingAccuracy(Pair.Value);
			const uint32 Seed = HashCombine(GetTypeHash(Identity.Id), static_cast<uint32>(Step));
			Contacts.FindOrAdd(Pair.Key).ReportHeard(Identity.Id, MilSim::Perception::HeardLocation(Source, Accuracy, Seed), Accuracy, Now, SeenMemorySeconds);
		}
	}
	for (const int32 Shooter : RecentShooters)
	{
		RecentShooterMask[Shooter] = false;
	}
	RecentShooters.Reset();

}

void UMilPerceptionSubsystem::UpdateVehicleHearing()
{
	// Motorgeraeusch (P5-M4): Hoerweite nach Fahrzustand und Untergrund, je fremder Fraktion naechster Verband
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const TConstArrayView<FMilOrgId> Roots = SimLODSubsystem->GetRoots();
	const TConstArrayView<FMilOrgRelevanceInput> Inputs = SimLODSubsystem->GetRootInputs();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		if ((v + Step) % HearingInterval != 0)
		{
			continue; // gestaffelt: jedes Fahrzeug einmal je Sekunde (P5-M9)
		}
		const float NoiseRange = VehicleMovementSubsystem->GetNoiseRange(v);
		if (NoiseRange <= 0.f)
		{
			continue;
		}
		const FMilVehicleIdentity& VehicleIdentity = VStore.GetIdentities()[v];
		const FVector Source = VStore.GetTransforms()[v].Location;
		TMap<FGameplayTag, float> NearestByFaction;
		for (int32 r = 0; r < Roots.Num() && r < Inputs.Num(); ++r)
		{
			const FMilOrgRelevanceInput& Input = Inputs[r];
			if (!Input.bValid || Input.Faction == VehicleIdentity.Faction)
			{
				continue;
			}
			const float EdgeDistance = FMath::Max(0.f, static_cast<float>(FVector2D::Distance(Input.Center, FVector2D(Source))) - Input.Radius);
			if (EdgeDistance <= NoiseRange)
			{
				float& Nearest = NearestByFaction.FindOrAdd(Input.Faction, TNumericLimits<float>::Max());
				Nearest = FMath::Min(Nearest, EdgeDistance);
			}
		}
		for (const TPair<FGameplayTag, float>& Pair : NearestByFaction)
		{
			const float Accuracy = MilSim::Perception::HearingAccuracy(Pair.Value);
			const uint32 Seed = HashCombine(GetTypeHash(VehicleIdentity.Id) ^ 0x9E3779B9u, static_cast<uint32>(Step));
			Contacts.FindOrAdd(Pair.Key).ReportVehicleHeard(VehicleIdentity.Id, MilSim::Perception::HeardLocation(Source, Accuracy, Seed), Accuracy, Now, SeenMemorySeconds);
		}
	}
}

void UMilPerceptionSubsystem::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	if (CVarMilShowPerception.GetValueOnGameThread() == 0)
	{
		return;
	}
	UWorld* World = GetWorld();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	if (const AMilPlayerController* PC = World ? Cast<AMilPlayerController>(World->GetFirstPlayerController()) : nullptr)
	{
		if (const UMilSelectionComponent* Selection = PC->GetSelectionComponent())
		{
			int32 Drawn = 0;
			for (const FMilUnitId Unit : Selection->GetSelection().GetUnits())
			{
				const FMilUnitTransform* Transform = Store.FindTransform(Unit);
				const FMilUnitStats* Stats = Store.FindStats(Unit);
				if (Transform && Stats && ++Drawn <= 30)
				{
					DrawDebugCircle(World, Transform->Location + FVector(0, 0, 30), Stats->Perception.SightRange, 64, FColor(60, 200, 60),
						false, -1.f, 0, 8.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
				}
			}
		}
	}
	if (const FMilContactList* List = Contacts.Find(GetDefault<UMilSimSettings>()->DefaultPlayerFaction))
	{
		TArray<const FMilContact*> Sorted;
		List->GetSorted(Sorted);
		for (const FMilContact* Contact : Sorted)
		{
			if (Contact->IsSeen(Now, SeenMemorySeconds))
			{
				DrawDebugBox(World, Contact->Location + FVector(0, 0, 220), FVector(40.f), FColor::Red, false, -1.f, 0, 4.f);
			}
			else
			{
				DrawDebugCircle(World, Contact->Location + FVector(0, 0, 40), FMath::Max(200.f, Contact->Accuracy), 32, FColor::Orange,
					false, -1.f, 0, 6.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
			}
		}
	}
#endif
}
