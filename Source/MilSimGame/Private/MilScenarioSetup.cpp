#include "MilScenarioSetup.h"
#include "HAL/FileManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MilEchelonDefinition.h"
#include "MilOrganizationModel.h"
#include "MilOrgTemplate.h"
#include "MilSimSettings.h"
#include "MilTraining.h"
#include "MilVehicleDefinition.h"

FMilScenarioSetup FMilScenarioSetup::MakeDefault(const FString& MapInfoPath)
{
	FMilScenarioSetup Setup;
	Setup.MapInfo = MapInfoPath;
	Setup.Sides.SetNum(2);
	Setup.Sides[0].Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
	Setup.Sides[1].Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
	Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Attack;
	return Setup;
}

namespace MilSim::Scenario
{
	int32 NextTrainingLevel(int32 Level, int32 NumLevels)
	{
		if (NumLevels <= 0)
		{
			return -1;
		}
		return Level + 1 >= NumLevels ? -1 : FMath::Max(Level + 1, 0);
	}

	int32 NumTrainingLevels(bool bCraft)
	{
		const UMilTrainingDefinition* Training = GetDefault<UMilSimSettings>()->TrainingDefinition.LoadSynchronous();
		return Training ? (bCraft ? Training->CraftLevels.Num() : Training->PhysicalLevels.Num()) : 0;
	}

	FString TrainingLabel(int32 Level, bool bCraft)
	{
		const TCHAR* Prefix = bCraft ? TEXT("Hw") : TEXT("Kp");
		const UMilTrainingDefinition* Training = Level >= 0 ? GetDefault<UMilSimSettings>()->TrainingDefinition.LoadSynchronous() : nullptr;
		FString Name;
		if (Training && bCraft && Training->CraftLevels.IsValidIndex(Level))
		{
			Name = Training->CraftLevels[Level].DisplayName.ToString();
		}
		else if (Training && !bCraft && Training->PhysicalLevels.IsValidIndex(Level))
		{
			Name = Training->PhysicalLevels[Level].DisplayName.ToString();
		}
		else if (Level >= 0)
		{
			Name = FString::Printf(TEXT("Stufe %d"), Level + 1);
		}
		return FString::Printf(TEXT("%s: %s"), Prefix, Level < 0 ? TEXT("Vorgabe") : *Name);
	}

	EMilStrategyRole StrategyRole(const FMilScenarioSetup& Setup, int32 Side)
	{
		if (!Setup.Sides.IsValidIndex(Side))
		{
			return EMilStrategyRole::Defend;
		}
		if (Setup.Sides[Side].AIOrder == EMilScenarioAIOrder::Attack)
		{
			return EMilStrategyRole::Attack;
		}
		// Der Spieler hat keinen KI-Auftrag: Er greift an, wenn die Gegenseite verteidigt.
		const int32 Other = 1 - Side;
		if (Setup.Sides[Side].AIOrder == EMilScenarioAIOrder::None && Setup.Sides.IsValidIndex(Other)
			&& Setup.Sides[Other].AIOrder == EMilScenarioAIOrder::Defend)
		{
			return EMilStrategyRole::Attack;
		}
		return EMilStrategyRole::Defend;
	}

	FMilWorldGenParams MakeGenParams(const FMilWorldGenSetup& Setup)
	{
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		FMilWorldGenParams Params;
		Params.Seed = Setup.Seed;
		Params.SizeMetersX = Setup.SizeMetersX;
		Params.SizeMetersY = Setup.SizeMetersY;
		Params.TerrainKind = Setup.TerrainKind;
		Params.SettlementsPerSqKm = Setup.SettlementsPerSqKm;
		Params.ForestFraction = Setup.ForestFraction;
		Params.SeaFraction = Setup.SeaFraction;	// B-M1: Kueste
		// Groessere Karten gruendlich, kleine fein: Raster und Erosion mit der Flaeche staffeln
		const float Area = (Setup.SizeMetersX / 1000.f) * (Setup.SizeMetersY / 1000.f);
		Params.CellSizeMeters = Area > 25.f ? 16.f : 8.f;
		Params.SurfaceCellSizeMeters = Params.CellSizeMeters * 2.f;
		Params.SettlementBlocks = Settings->GeneratorSettlementBlocks;
		Params.TownBuildings = Settings->GeneratorTownBuildings;	// Kapitel OG
		Params.BridgeDefinition = Settings->GeneratorBridge;
		Params.BridgeDefinitions = Settings->GeneratorBridges;	// Kapitel BR
		Params.FordDefinition = Settings->GeneratorFord;
		Params.HedgeDefinition = Settings->GeneratorHedge;
		return Params;
	}

	bool ClampWorldArea(FMilWorldGenSetup& Setup, bool bKeepX)
	{
		const float X0 = Setup.SizeMetersX;
		const float Y0 = Setup.SizeMetersY;
		Setup.SizeMetersX = FMath::Clamp(Setup.SizeMetersX, MinWorldSideMeters, MaxWorldSideMeters);
		Setup.SizeMetersY = FMath::Clamp(Setup.SizeMetersY, MinWorldSideMeters, MaxWorldSideMeters);
		const float MaxArea = MaxWorldAreaSqKm * 1e6f;
		if (Setup.SizeMetersX * Setup.SizeMetersY > MaxArea)
		{
			float& Other = bKeepX ? Setup.SizeMetersY : Setup.SizeMetersX;
			const float Kept = bKeepX ? Setup.SizeMetersX : Setup.SizeMetersY;
			Other = FMath::Max(MinWorldSideMeters, FMath::FloorToFloat(MaxArea / Kept));
		}
		return Setup.SizeMetersX != X0 || Setup.SizeMetersY != Y0;
	}

	FWorldEstimate EstimateWorld(const FMilWorldGenSetup& Setup)
	{
		// Aus KG-M1 (Startwert 1, 20 x 40 km): 0,15 Orte/km2 -> 120 Orte / 2 459 Gebaeude, 0,4 -> 320 / 6 358,
		// 2 -> 503 / 19 756 (der Platz begrenzt: hoechstens rund 0,63 Orte je km2). Gebaeude je Ort 20 bei duenner,
		// 39 bei dichtester Besiedlung. Aufbauzeit: Flaechen- und Gebaeudeanteil, angepasst an die Messung.
		FWorldEstimate E;
		E.AreaSqKm = (Setup.SizeMetersX / 1000.f) * (Setup.SizeMetersY / 1000.f);
		const float Density = FMath::Max(Setup.SettlementsPerSqKm, 0.f);
		E.Settlements = FMath::RoundToInt(E.AreaSqKm * FMath::Min(Density, 0.63f));
		const float PerTown = 20.f + 19.f * FMath::Clamp((Density - 0.4f) / 1.6f, 0.f, 1.f);
		E.Buildings = FMath::RoundToInt(E.Settlements * PerTown);
		E.BuildSeconds = 5.f + E.AreaSqKm * MilSim::Scenario::BuildSecondsPerSqKm + E.Buildings * MilSim::Scenario::BuildSecondsPerBuilding;
		return E;
	}

	namespace
	{
		FString SafeName(const FString& Name)
		{
			FString Result = FPaths::MakeValidFileName(Name.TrimStartAndEnd());
			return Result.IsEmpty() ? TEXT("Unbenannt") : Result;
		}

		TArray<FString> ListJson(const FString& Directory)
		{
			TArray<FString> Files;
			IFileManager::Get().FindFiles(Files, *(Directory / TEXT("*.json")), true, false);
			for (FString& File : Files)
			{
				File = FPaths::GetBaseFilename(File);
			}
			Files.Sort();
			return Files;
		}

		const FMilEchelonRules& Rules()
		{
			static FMilEchelonRules Cached;
			static bool bLoaded = false;
			if (!bLoaded)
			{
				bLoaded = true;
				TArray<const UMilEchelonDefinition*> Definitions;
				for (const TSoftObjectPtr<UMilEchelonDefinition>& Soft : GetDefault<UMilSimSettings>()->EchelonDefinitions)
				{
					if (const UMilEchelonDefinition* Definition = Soft.LoadSynchronous())
					{
						Definitions.Add(Definition);
					}
				}
				Cached = UMilEchelonDefinition::BuildRules(Definitions);
			}
			return Cached;
		}

		void Accumulate(const UMilOrgTemplate& Template, int32 Factor, FMilForceStrength& Out, int32 Depth)
		{
			if (Depth > 12)
			{
				return; // Schutz gegen Zyklen
			}
			for (const FMilOrgTemplateUnitSlot& Slot : Template.Units)
			{
				Out.Soldiers += Slot.Count * Factor;
			}
			for (const FMilOrgTemplateVehicleSlot& Slot : Template.Vehicles)
			{
				if (Slot.Vehicle)
				{
					Out.Vehicles += Slot.Count * Factor;
					Out.VehiclesByRole.FindOrAdd(Slot.Vehicle->VehicleRole) += Slot.Count * Factor;
					Out.Points += (5.f + Slot.Vehicle->WeightTons) * Slot.Count * Factor;
				}
			}
			for (const FMilOrgTemplateChild& Child : Template.Children)
			{
				if (Child.Template)
				{
					Accumulate(*Child.Template, Factor * Child.Count, Out, Depth + 1);
				}
			}
		}
	}

	bool ToJson(const FMilScenarioSetup& Setup, FString& OutJson)
	{
		return FJsonObjectConverter::UStructToJsonObjectString(Setup, OutJson);
	}

	bool FromJson(const FString& Json, FMilScenarioSetup& OutSetup)
	{
		OutSetup = FMilScenarioSetup();
		return FJsonObjectConverter::JsonObjectStringToUStruct(Json, &OutSetup) && OutSetup.IsValid();
	}

	FString SetupDirectory()
	{
		return FPaths::ProjectSavedDir() / TEXT("MilSim/Setups");
	}

	FString CustomForceDirectory()
	{
		return FPaths::ProjectSavedDir() / TEXT("MilSim/CustomForces");
	}

	bool SaveSetup(const FMilScenarioSetup& Setup, const FString& Name)
	{
		FString Json;
		return ToJson(Setup, Json) && FFileHelper::SaveStringToFile(Json, *(SetupDirectory() / SafeName(Name) + TEXT(".json")), FFileHelper::EEncodingOptions::ForceUTF8);
	}

	bool LoadSetup(const FString& Name, FMilScenarioSetup& OutSetup)
	{
		FString Json;
		return FFileHelper::LoadFileToString(Json, *(SetupDirectory() / SafeName(Name) + TEXT(".json"))) && FromJson(Json, OutSetup);
	}

	TArray<FString> ListSetups()
	{
		return ListJson(SetupDirectory());
	}

	bool SaveCustomForce(const FMilCustomForce& Force)
	{
		FString Json;
		return FJsonObjectConverter::UStructToJsonObjectString(Force, Json)
			&& FFileHelper::SaveStringToFile(Json, *(CustomForceDirectory() / SafeName(Force.Name) + TEXT(".json")), FFileHelper::EEncodingOptions::ForceUTF8);
	}

	bool LoadCustomForce(const FString& Name, FMilCustomForce& OutForce)
	{
		FString Json;
		OutForce = FMilCustomForce();
		return FFileHelper::LoadFileToString(Json, *(CustomForceDirectory() / SafeName(Name) + TEXT(".json")))
			&& FJsonObjectConverter::JsonObjectStringToUStruct(Json, &OutForce);
	}

	TArray<FString> ListCustomForces()
	{
		return ListJson(CustomForceDirectory());
	}

	int32 DeploymentOrder(const UMilOrgTemplate& Template)
	{
		// Gattung bestimmt die Reihe: Kampftruppen vorn, Versorgung hinten (die Reihen fuellen sich von vorn)
		static const TMap<FName, int32> ByBranch = {
			{ TEXT("MilSim.Branch.Armor"), 0 }, { TEXT("MilSim.Branch.Mechanized"), 0 }, { TEXT("MilSim.Branch.Infantry"), 0 },
			{ TEXT("MilSim.Branch.Recon"), 0 }, { TEXT("MilSim.Branch.Engineer"), 1 }, { TEXT("MilSim.Branch.Artillery"), 2 },
			{ TEXT("MilSim.Branch.AirDefense"), 2 }, { TEXT("MilSim.Branch.Command"), 3 }, { TEXT("MilSim.Branch.Signals"), 3 },
			{ TEXT("MilSim.Branch.Logistics"), 4 }, { TEXT("MilSim.Branch.Maintenance"), 4 }, { TEXT("MilSim.Branch.Medical"), 4 } };
		const int32* Found = Template.Branch.IsValid() ? ByBranch.Find(Template.Branch.GetTagName()) : nullptr;
		return Found ? *Found : 1;
	}

	FGameplayTag DeploymentFormation(const FGameplayTag& Echelon)
	{
		const FString Name = Echelon.ToString();
		// Nur die unterste Ebene (Trupp/Gruppe, nur Soldaten) bekommt den Keil. Alles darueber stellt seine
		// Unterverbaende nebeneinander auf: Formationen wie der Keil loesen die Unterverbaende auf
		// (bFlattenSubunits) und wuerden einen Zug ueber die Front verteilen (Wunsch aus dem Spieltest).
		const bool bSmall = Name.EndsWith(TEXT("Fireteam")) || Name.EndsWith(TEXT("Squad"));
		return FGameplayTag::RequestGameplayTag(bSmall ? TEXT("MilSim.Formation.Wedge") : TEXT("MilSim.Formation.LineOfUnits"), false);
	}

	void ApplyDeploymentFormations(FMilOrganizationModel& Model, FMilOrgId Org)
	{
		// Aufstellung: zusammenhaengende Verbaende bleiben beisammen. Keine Form darf die Unterverbaende aufloesen
		// (bFlattenSubunits), sonst wird z. B. ein Zug ueber die Front verteilt.
		// Breite im Griff behalten: Nur die UNTERSTE Gliederungsebene (ihre Unterverbaende haben selbst keine mehr,
		// also z. B. die Gruppe mit ihren Truppen) stellt hintereinander auf; alles darueber nebeneinander.
		// Stellte jede Ebene nebeneinander auf, wurde ein Zug ueber 100 m breit und zerfiel optisch in Haufen.
		const FMilOrgNode* Node = Model.FindOrg(Org);
		if (!Node || Node->Children.IsEmpty())
		{
			return;	// nur Soldaten: Standardform der Ebene (Trupp im Keil)
		}
		bool bLowestGrouping = true;
		for (const FMilOrgId Child : Node->Children)
		{
			const FMilOrgNode* ChildNode = Model.FindOrg(Child);
			bLowestGrouping &= !ChildNode || ChildNode->Children.IsEmpty();
		}
		Model.SetFormation(Org, FGameplayTag::RequestGameplayTag(
			bLowestGrouping ? TEXT("MilSim.Formation.ColumnOfUnits") : TEXT("MilSim.Formation.LineOfUnits"), false));
		TArray<FMilOrgId> Children = Node->Children; // Kopie: SetFormation kann den Knoten umhaengen
		for (const FMilOrgId Child : Children)
		{
			ApplyDeploymentFormations(Model, Child);
		}
	}

	FMilForceStrength ComputeStrength(const UMilOrgTemplate& Template)
	{
		FMilForceStrength Strength;
		Accumulate(Template, 1, Strength, 0);
		Strength.Points += Strength.Soldiers;
		return Strength;
	}

	FVector2D Footprint(const FMilForceStrength& Strength)
	{
		const double Area = Strength.Soldiers * 25.0 + Strength.Vehicles * 200.0; // m^2
		const double Side = FMath::Max(20.0, FMath::Sqrt(Area));
		return FVector2D(Side / 1.5, Side * 1.5) * 100.0; // flach und breit (quer zur Front)
	}

	FVector2D Footprint(const UMilOrgTemplate& Template)
	{
		// Platzbedarf entlang der tatsaechlichen Aufstellung: Unterverbaende stehen nebeneinander (sie werden nicht
		// aufgeloest), also summieren sich ihre Breiten; die Tiefe ist die groesste Tiefe eines Unterverbandes.
		// Ohne Unterverband (nur Soldaten/Fahrzeuge) bleibt es bei der Flaechenschaetzung.
		if (Template.Children.IsEmpty())
		{
			return Footprint(ComputeStrength(Template));
		}
		constexpr double Gap = 2000.0; // Abstand zwischen Unterverbaenden (Formation "nebeneinander", 20 m)
		double Width = 0.0, Depth = 0.0;
		int32 Count = 0;
		for (const FMilOrgTemplateChild& Child : Template.Children)
		{
			if (!Child.Template)
			{
				continue;
			}
			const FVector2D Sub = Footprint(*Child.Template);
			const int32 Number = FMath::Max(1, Child.Count);
			Width += Number * (Sub.Y + Gap);
			Depth = FMath::Max(Depth, static_cast<double>(Sub.X));
			Count += Number;
		}
		if (Count > 0)
		{
			Width -= Gap;
		}
		// Eigene Einheiten und Fahrzeuge (Fuehrung, Versorgung) stehen dahinter
		FMilForceStrength Own;
		for (const FMilOrgTemplateUnitSlot& Slot : Template.Units)
		{
			Own.Soldiers += FMath::Max(1, Slot.Count);
		}
		for (const FMilOrgTemplateVehicleSlot& Slot : Template.Vehicles)
		{
			Own.Vehicles += FMath::Max(1, Slot.Count);
		}
		if (Own.Soldiers > 0 || Own.Vehicles > 0)
		{
			const FVector2D OwnFootprint = Footprint(Own);
			Depth += Gap + OwnFootprint.X;
			Width = FMath::Max(Width, static_cast<double>(OwnFootprint.Y));
		}
		return FVector2D(Depth, Width);
	}

	void LayoutContiguous(const FMilDeploymentZone& Zone, TConstArrayView<FVector2D> Footprints, TArray<FVector>& OutCenters, TConstArrayView<int32> RowGroups)
	{
		OutCenters.Reset();
		const FTransform Frame(FRotator(0.f, Zone.FacingYaw, 0.f), FVector(Zone.Center.X, Zone.Center.Y, 0.f));
		const double Width = Zone.HalfExtent.Y * 2.0;
		constexpr double Gap = 1000.0; // 10 m zwischen den Verbaenden
		// Reihen bilden: je Reihe so viele Verbaende nebeneinander, wie in die Breite passen
		struct FRow { int32 First = 0; int32 Last = 0; double Width = 0.0; double Depth = 0.0; };
		TArray<FRow> Rows;
		double TotalDepth = 0.0;
		for (int32 Index = 0; Index < Footprints.Num(); )
		{
			FRow& Row = Rows.AddDefaulted_GetRef();
			Row.First = Index;
			int32 End = Index;
			const int32 Group = RowGroups.IsValidIndex(Index) ? RowGroups[Index] : 0;
			while (End < Footprints.Num() && (End == Index || (Row.Width + Gap + Footprints[End].Y <= Width
				&& (!RowGroups.IsValidIndex(End) || RowGroups[End] == Group))))
			{
				Row.Width += (End == Index ? 0.0 : Gap) + Footprints[End].Y;
				Row.Depth = FMath::Max(Row.Depth, static_cast<double>(Footprints[End].X));
				++End;
			}
			Row.Last = End;
			TotalDepth += (Rows.Num() > 1 ? Gap : 0.0) + Row.Depth;
			Index = End;
		}
		// Aufstellen am HINTEREN Rand des Raums (Abstand zum Gegner): der Block endet hinten, die erste Reihe steht vorn im Block.
		// Passt der Block nicht in die Tiefe, beginnt er wie bisher an der Front und reicht nach hinten ueber den Raum hinaus.
		const double Depth = Zone.HalfExtent.X * 2.0;
		double RowFront = TotalDepth >= Depth ? Zone.HalfExtent.X : -Zone.HalfExtent.X + TotalDepth;
		for (const FRow& Row : Rows)
		{
			double Left = -Row.Width * 0.5;
			for (int32 k = Row.First; k < Row.Last; ++k)
			{
				const FVector Local(RowFront - Row.Depth * 0.5, Left + Footprints[k].Y * 0.5, 0.0);
				OutCenters.Add(Frame.TransformPosition(Local));
				Left += Footprints[k].Y + Gap;
			}
			RowFront -= Row.Depth + Gap;
		}
	}

	bool FindShipBerth(TFunctionRef<float(const FVector&)> DepthAt, const FVector& From, float DraftCm, float ClearanceCm,
		float MaxRadiusCm, FVector& OutLocation)
	{
		const float Need = FMath::Max(DraftCm, 1.f);
		auto Fits = [&](const FVector& At)
		{
			for (const FVector2D Offset : { FVector2D(0.0, 0.0), FVector2D(ClearanceCm, 0.0), FVector2D(-ClearanceCm, 0.0),
				FVector2D(0.0, ClearanceCm), FVector2D(0.0, -ClearanceCm) })
			{
				if (DepthAt(FVector(At.X + Offset.X, At.Y + Offset.Y, At.Z)) < Need)
				{
					return false;
				}
			}
			return true;
		};
		if (Fits(From))
		{
			OutLocation = From;
			return true;
		}
		// Ringe alle 10 m, ab 200 m Abstand im Raster von 5 % des Radius - sonst kostet eine Suche ueber 30 km Millionen Abfragen
		for (float Radius = 1000.f; Radius <= MaxRadiusCm; Radius += FMath::Max(1000.f, Radius * 0.05f))
		{
			const float Step = FMath::Max(1000.f, Radius * 0.05f);
			const int32 Steps = FMath::Max(8, FMath::CeilToInt(2.f * PI * Radius / Step));
			for (int32 k = 0; k < Steps; ++k)
			{
				const float Angle = 2.f * PI * k / Steps;
				const FVector Candidate = From + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;
				if (Fits(Candidate))
				{
					OutLocation = Candidate;
					return true;
				}
			}
		}
		return false;
	}

	bool ValidateCustomForce(const FMilCustomForce& Force, FString* OutError)
	{
		auto Fail = [OutError](const FString& Message) { if (OutError) { *OutError = Message; } return false; };
		if (Force.Name.TrimStartAndEnd().IsEmpty() || Force.ShortName.TrimStartAndEnd().IsEmpty())
		{
			return Fail(TEXT("Name und Kurzname fehlen"));
		}
		if (!Force.Echelon.IsValid())
		{
			return Fail(TEXT("Ebene fehlt"));
		}
		if (Force.Children.IsEmpty())
		{
			return Fail(TEXT("kein Unterverband"));
		}
		for (const FMilCustomForceChild& Child : Force.Children)
		{
			const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, *Child.Template);
			if (!Template)
			{
				return Fail(FString::Printf(TEXT("Unterverband fehlt: %s"), *Child.Template));
			}
			if (!Rules().IsEmpty() && !Rules().IsChildAllowed(Force.Echelon, Template->Echelon))
			{
				return Fail(FString::Printf(TEXT("%s (%s) passt nicht unter %s"), *Template->ShortName, *Template->Echelon.ToString(), *Force.Echelon.ToString()));
			}
		}
		return true;
	}

	UMilOrgTemplate* BuildCustomTemplate(const FMilCustomForce& Force, UObject* Outer, FString* OutError)
	{
		if (!ValidateCustomForce(Force, OutError))
		{
			return nullptr;
		}
		UMilOrgTemplate* Template = NewObject<UMilOrgTemplate>(Outer ? Outer : GetTransientPackage(), NAME_None, RF_Transient);
		Template->Echelon = Force.Echelon;
		Template->DisplayName = FText::FromString(Force.Name);
		Template->ShortName = Force.ShortName;
		Template->Branch = Force.Branch;
		Template->CatalogFaction = Force.Faction;
		Template->Description = FText::FromString(TEXT("Eigene Gliederung (Baukasten)"));
		for (const FMilCustomForceChild& Child : Force.Children)
		{
			FMilOrgTemplateChild& Entry = Template->Children.AddDefaulted_GetRef();
			Entry.Template = LoadObject<UMilOrgTemplate>(nullptr, *Child.Template);
			Entry.Count = FMath::Max(1, Child.Count);
			Entry.DoctrineRole = Child.Role;
		}
		return Template;
	}

	const UMilOrgTemplate* ResolveTemplate(const FMilScenarioForce& Force, UObject* Outer, FString* OutError)
	{
		if (!Force.CustomForce.IsEmpty())
		{
			FMilCustomForce Custom;
			if (!LoadCustomForce(Force.CustomForce, Custom))
			{
				if (OutError)
				{
					*OutError = FString::Printf(TEXT("eigene Gliederung fehlt: %s"), *Force.CustomForce);
				}
				return nullptr;
			}
			return BuildCustomTemplate(Custom, Outer, OutError);
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, *Force.Template);
		if (!Template && OutError)
		{
			*OutError = FString::Printf(TEXT("Template fehlt: %s"), *Force.Template);
		}
		return Template;
	}
}
