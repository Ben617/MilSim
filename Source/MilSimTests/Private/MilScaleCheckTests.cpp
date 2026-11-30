#include "Misc/AutomationTest.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilAnimCatalog.h"
#include "MilGameplayTags.h"
#include "MilPosture.h"
#include "MilRoadActor.h"
#include "MilSimSettings.h"
#include "MilStructure.h"
#include "MilUnitDefinition.h"
#include "MilVegetation.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleModel.h"
#include "MilVisualSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel KG, KG-S1 Massstab pruefen (CONCEPT_MAPSIZE §7): Bildmass (Huellkiste des Modells) und Rechenmass (was die
// Simulation benutzt) jeder Objektart gegen das Bezugsmass aus Data/Art/scale_reference.csv bzw. models.csv und
// structures.csv. Bericht Saved/Reports/Scale.md (sortiert nach Abweichung); der Test schlaegt bei Abweichung ausserhalb
// der Spanne fehl. Gewollte Ausnahmen stehen in der Tabelle (kind "exception": key = Objekt, measure = Mass, note = Grund).
namespace MilScale
{
	struct FRow
	{
		FString Kind, Key, Measure, Source, Note;
		double Min = 0.0, Max = 0.0;
	};

	struct FResult
	{
		FString Kind, Object, Measure, Source;
		double Value = 0.0;		// Meter (bzw. Verhaeltnis bei Vergleichen)
		double Min = 0.0, Max = 0.0;
		FString Exception;		// gesetzt: gewollte Abweichung
		bool Inside() const { return Value >= Min - 1e-6 && Value <= Max + 1e-6; }
		double Deviation() const
		{
			if (Inside()) { return 0.0; }
			const double Edge = Value < Min ? Min : Max;
			return Edge > 1e-9 ? FMath::Abs(Value - Edge) / Edge * 100.0 : 100.0;
		}
	};

	TArray<FString> SplitLine(const FString& Line, TCHAR Separator)
	{
		// einfache CSV-Zerlegung mit Anfuehrungszeichen (models.csv hat Kommas in Feldern)
		TArray<FString> Out;
		FString Cell;
		bool bQuoted = false;
		for (const TCHAR C : Line)
		{
			if (C == TEXT('"')) { bQuoted = !bQuoted; continue; }
			if (C == Separator && !bQuoted) { Out.Add(Cell.TrimStartAndEnd()); Cell.Reset(); continue; }
			Cell.AppendChar(C);
		}
		Out.Add(Cell.TrimStartAndEnd());
		return Out;
	}

	bool LoadRows(const FString& Path, TArray<FRow>& Out)
	{
		TArray<FString> Lines;
		if (!FFileHelper::LoadFileToStringArray(Lines, *Path))
		{
			return false;
		}
		for (int32 i = 1; i < Lines.Num(); ++i)
		{
			const TArray<FString> C = SplitLine(Lines[i], TEXT(';'));
			if (C.Num() < 5 || C[0].IsEmpty() || C[0].StartsWith(TEXT("#")))
			{
				continue;
			}
			FRow& Row = Out.AddDefaulted_GetRef();
			Row.Kind = C[0]; Row.Key = C[1]; Row.Measure = C[2];
			Row.Min = FCString::Atod(*C[3].Replace(TEXT(","), TEXT(".")));
			Row.Max = FCString::Atod(*C[4].Replace(TEXT(","), TEXT(".")));
			Row.Source = C.IsValidIndex(5) ? C[5] : FString();
			Row.Note = C.IsValidIndex(6) ? C[6] : FString();
		}
		return true;
	}

	template <typename T>
	void LoadAll(TArray<T*>& Out)
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
		Registry.SearchAllAssets(true);
		TArray<FAssetData> Assets;
		Registry.GetAssetsByClass(T::StaticClass()->GetClassPathName(), Assets, true);
		Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
		for (const FAssetData& Asset : Assets)
		{
			if (T* Loaded = Cast<T>(Asset.GetAsset()))
			{
				Out.Add(Loaded);
			}
		}
	}
}

namespace MilScale
{
	void Run(FAutomationTestBase& Test, UWorld* World);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilScaleCheckTest, "MilSim.Editor.ScaleCheck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilScaleCheckTest::RunTest(const FString& Parameters)
{
	// Spielwelt fuer Darstellungssatz und Strassen-Actors
	if (!AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime")))
	{
		AddError(TEXT("Karte L_World_Runtime nicht geoeffnet"));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		MilScale::Run(*this, AutomationCommon::GetAnyGameWorld());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

void MilScale::Run(FAutomationTestBase& Test, UWorld* World)
{
	using namespace MilScale;
	TArray<FRow> Rows;
	const FString RefPath = FPaths::ProjectDir() / TEXT("Data/Art/scale_reference.csv");
	if (!Test.TestTrue(TEXT("Bezugstabelle gelesen"), LoadRows(RefPath, Rows)))
	{
		return;
	}
	auto FindRow = [&Rows](const FString& Kind, const FString& Key) -> const FRow*
	{
		return Rows.FindByPredicate([&](const FRow& R) { return R.Kind == Kind && R.Key == Key; });
	};
	auto ExceptionFor = [&Rows](const FString& Object, const FString& Measure) -> FString
	{
		const FRow* R = Rows.FindByPredicate([&](const FRow& Row)
		{
			return (Row.Kind == TEXT("exception") || Row.Kind == TEXT("pending")) && Row.Key == Object && Row.Measure == Measure;
		});
		return !R ? FString() : R->Kind == TEXT("pending") ? FString::Printf(TEXT("offen, Rueckfrage KG-S2: %s"), *R->Note)
			: (R->Note.IsEmpty() ? FString(TEXT("Ausnahme")) : R->Note);
	};
	TArray<FResult> Results;
	TArray<FString> Missing;
	auto Add = [&](const FString& Kind, const FString& Object, const FString& Measure, double Value, const FRow& Ref)
	{
		FResult& R = Results.AddDefaulted_GetRef();
		R.Kind = Kind; R.Object = Object; R.Measure = Measure; R.Value = Value; R.Min = Ref.Min; R.Max = Ref.Max; R.Source = Ref.Source;
		R.Exception = ExceptionFor(Object, Measure);
	};

	// 1. Haltungshoehen (Rechenmass) aller Einheitendefinitionen
	TArray<UMilUnitDefinition*> Units;
	LoadAll(Units);
	for (const UMilUnitDefinition* Unit : Units)
	{
		for (const FMilPostureModifiers& P : Unit->Stats.Postures)
		{
			if (const FRow* Ref = FindRow(TEXT("posture"), P.Posture.ToString()))
			{
				Add(TEXT("Haltung"), Unit->GetName(), P.Posture.ToString(), P.Height / 100.0, *Ref);
			}
		}
	}

	// 2. Figuren (Bildmass): statische Figur ueber den Darstellungssatz, Figur mit Skelett ueber den Bewegungskatalog
	UMilVisualSubsystem* Visuals = World ? World->GetSubsystem<UMilVisualSubsystem>() : nullptr;
	if (Visuals)
	{
		if (const FRow* Ref = FindRow(TEXT("figure"), TEXT("MilSim.Visual.Soldier")))
		{
			if (UStaticMesh* Figure = Visuals->ResolveMesh(MilSimTags::Visual_Soldier))
			{
				Add(TEXT("Figur"), Figure->GetName(), TEXT("height"), Figure->GetBoundingBox().GetSize().Z / 100.0, *Ref);
			}
			else
			{
				Missing.Add(TEXT("Figur MilSim.Visual.Soldier: kein Modell"));
			}
		}
		// 3. Bewuchs: Hoehe des Modells bei mittlerer Skalierung der Regel
		for (const FMilVegetationRule& Rule : GetDefault<UMilSimSettings>()->VegetationRules)
		{
			const FRow* Ref = FindRow(TEXT("vegetation"), Rule.Visual.ToString());
			UStaticMesh* Mesh = Visuals->ResolveMesh(Rule.Visual);
			if (!Ref || !Mesh)
			{
				Missing.AddUnique(FString::Printf(TEXT("Bewuchs %s: %s"), *Rule.Visual.ToString(), !Ref ? TEXT("kein Bezug") : TEXT("kein Modell")));
				continue;
			}
			const double Mid = (Rule.MinScale + Rule.MaxScale) * 0.5;
			Add(TEXT("Bewuchs"), FString::Printf(TEXT("%s (%s, Skalierung %.2f)"), *Rule.Visual.ToString(), *Rule.Surface.ToString(), Mid),
				TEXT("height"), Mesh->GetBoundingBox().GetSize().Z / 100.0 * Mid, *Ref);
		}
	}
	else
	{
		Test.AddWarning(TEXT("Karte L_World_Runtime nicht offen - Figuren und Bewuchs ungeprueft"));
	}
	if (const FRow* Ref = FindRow(TEXT("figure"), TEXT("AnimCatalog")))
	{
		const UMilAnimCatalog* Catalog = GetDefault<UMilSimSettings>()->AnimCatalog.LoadSynchronous();
		if (USkeletalMesh* Skeletal = Catalog ? Catalog->Mesh.LoadSynchronous() : nullptr)
		{
			Add(TEXT("Figur"), Skeletal->GetName(), TEXT("height"), Skeletal->GetImportedBounds().GetBox().GetSize().Z / 100.0, *Ref);
		}
	}

	// 4. Bauwerke: Geschosshoehe aller Gebaeude, einzelne Masse aus der Tabelle, Modell gegen Rechenmass
	TArray<UMilStructureDefinition*> Structures;
	LoadAll(Structures);
	const FRow* FloorRef = FindRow(TEXT("building"), TEXT("FloorHeight"));
	const FRow* HallRef = FindRow(TEXT("building"), TEXT("HallHeight"));
	const FRow* ModelTolerance = FindRow(TEXT("tolerance"), TEXT("structure_model"));
	const UMilVehicleModelCatalog* StructureModels = GetDefault<UMilSimSettings>()->StructureModels.LoadSynchronous();
	for (const UMilStructureDefinition* S : Structures)
	{
		const FString Name = S->GetName();
		if (FloorRef && S->Floors > 1)
		{
			Add(TEXT("Gebaeude"), Name, TEXT("FloorHeight"), S->FloorHeight / 100.0, *FloorRef);
		}
		else if (HallRef && S->Floors == 1)
		{
			Add(TEXT("Gebaeude"), Name, TEXT("HallHeight"), S->FloorHeight / 100.0, *HallRef);
		}
		if (const FRow* Ref = FindRow(TEXT("structure"), Name))
		{
			const double Value = Ref->Measure == TEXT("dig") ? S->DigDepth / 100.0 : S->GetTotalHeight() / 100.0;
			Add(TEXT("Bauwerk"), Name, Ref->Measure, Value, *Ref);
		}
		const FMilVehicleModel* Entry = StructureModels ? StructureModels->Find(S->GetFName()) : nullptr;
		UStaticMesh* Model = Entry ? Entry->Hull.LoadSynchronous() : nullptr;
		if (ModelTolerance && Model)
		{
			// Modell liegt in X/Y wie der Grundriss (HalfExtent), Hoehe ueber Grund; Gruben gehen nach unten (nur Grundriss)
			const FVector Size = Model->GetBoundingBox().GetSize();
			const double SimX = S->HalfExtent.X * 2.0, SimY = S->HalfExtent.Y * 2.0;
			if (SimX >= 100.0) { Add(TEXT("Bauwerksmodell"), Name, TEXT("Laenge/Rechenmass"), Size.X / SimX, *ModelTolerance); }
			if (SimY >= 100.0) { Add(TEXT("Bauwerksmodell"), Name, TEXT("Breite/Rechenmass"), Size.Y / SimY, *ModelTolerance); }
		}
	}

	// 5. Strassen: Standardbreite je Klasse (Rechenmass); Leitpfosten 1,0 m (fest im Code, siehe Bericht)
	if (World)
	{
		const TPair<EMilRoadClass, const TCHAR*> Classes[] = { { EMilRoadClass::Highway, TEXT("Highway") }, { EMilRoadClass::Main, TEXT("Main") },
			{ EMilRoadClass::Town, TEXT("Town") }, { EMilRoadClass::Track, TEXT("Track") } };
		for (const TPair<EMilRoadClass, const TCHAR*>& Class : Classes)
		{
			const FRow* Ref = FindRow(TEXT("road"), Class.Value);
			AMilRoadActor* Probe = World->SpawnActorDeferred<AMilRoadActor>(AMilRoadActor::StaticClass(), FTransform::Identity);
			if (Ref && Probe)
			{
				Probe->RoadClass = Class.Key;
				Add(TEXT("Strasse"), Class.Value, TEXT("width"), Probe->GetWidth() / 100.0, *Ref);
			}
			if (Probe)
			{
				Probe->Destroy();
			}
		}
	}

	// 6. Fahrzeuge: Rechenmass Dimensions gegen models.csv (Bildmass gegen models.csv prueft die Modellpruefung, 5 %)
	if (const FRow* Tolerance = FindRow(TEXT("tolerance"), TEXT("vehicle_dimensions")))
	{
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectDir() / TEXT("Data/Art/Vehicles/models.csv")));
		TMap<FString, FVector> Reference;
		TMap<FString, double> GunLength;
		TSet<FString> Helicopters;
		for (int32 i = 1; i < Lines.Num(); ++i)
		{
			const TArray<FString> C = SplitLine(Lines[i], TEXT(','));
			if (C.Num() > 7)
			{
				Reference.Add(C[0], FVector(FCString::Atod(*C[2]), FCString::Atod(*C[3]), FCString::Atod(*C[4])) * 100.0);
				GunLength.Add(C[0], FCString::Atod(*C[7]) * 100.0);
				if (C[1] == TEXT("heli"))
				{
					Helicopters.Add(C[0]);
				}
			}
		}
		const FRow* GunRef = FindRow(TEXT("tolerance"), TEXT("vehicle_length_gun"));
		const FRow* HeliLength = FindRow(TEXT("tolerance"), TEXT("heli_length"));
		const FRow* HeliWidth = FindRow(TEXT("tolerance"), TEXT("heli_width"));
		TArray<UMilVehicleDefinition*> Vehicles;
		LoadAll(Vehicles);
		for (const UMilVehicleDefinition* V : Vehicles)
		{
			const FVector* Ref = Reference.Find(V->GetName());
			if (!Ref)
			{
				Missing.Add(FString::Printf(TEXT("Fahrzeug %s: nicht in models.csv"), *V->GetName()));
				continue;
			}
			const TCHAR* Axes[] = { TEXT("Laenge"), TEXT("Breite"), TEXT("Hoehe") };
			const bool bHeli = Helicopters.Contains(V->GetName());
			const double Gun = GunLength.FindRef(V->GetName());
			for (int32 a = 0; a < 3; ++a)
			{
				if ((*Ref)[a] <= 1.0)
				{
					continue;
				}
				FRow Range = *Tolerance;
				if (bHeli && a == 0 && HeliLength) { Range = *HeliLength; }
				if (bHeli && a == 1 && HeliWidth) { Range = *HeliWidth; }
				if (!bHeli && a == 0 && Gun > 0.0 && GunRef)
				{
					// Laenge zwischen Wanne und Wanne + Rohr (der Rohrueberstand haengt von der Turmlage ab)
					Range.Max = GunRef->Max * ((*Ref)[a] + Gun) / (*Ref)[a];
					Range.Source = GunRef->Source;
				}
				Add(TEXT("Fahrzeug"), V->GetName(), FString::Printf(TEXT("%s/models.csv"), Axes[a]), V->Dimensions[a] / (*Ref)[a], Range);
			}
		}
	}

	// Bericht
	Results.Sort([](const FResult& A, const FResult& B) { return A.Deviation() > B.Deviation(); });
	int32 Outside = 0, Excepted = 0, Pending = 0;
	FString Report = TEXT("# Massstab (KG-S1)\n\nBezug: `Data/Art/scale_reference.csv`, `Data/Art/Vehicles/models.csv`. Werte in Metern, bei Vergleichen das Verhaeltnis.\n")
		TEXT("Leitpfosten: 0,75 m Koerper + 0,25 m Band = 1,0 m (fest in `AMilRoadActor::BuildFurniture`, Richtlinie 1,0 m) - passt.\n\n")
		TEXT("| Abweichung | Art | Objekt | Mass | Wert | Spanne | Bezug |\n|---|---|---|---|---|---|---|\n");
	for (const FResult& R : Results)
	{
		const bool bOut = !R.Inside();
		Outside += bOut && R.Exception.IsEmpty() ? 1 : 0;
		Excepted += bOut && !R.Exception.IsEmpty() ? 1 : 0;
		Pending += bOut && R.Exception.StartsWith(TEXT("offen")) ? 1 : 0;
		Report += FString::Printf(TEXT("| %s | %s | %s | %s | %.2f | %.2f-%.2f | %s |\n"),
			!bOut ? TEXT("-") : *FString::Printf(TEXT("%.0f %%%s"), R.Deviation(), R.Exception.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" (Ausnahme: %s)"), *R.Exception)),
			*R.Kind, *R.Object, *R.Measure, R.Value, R.Min, R.Max, *R.Source);
	}
	if (!Missing.IsEmpty())
	{
		Report += TEXT("\n## Ohne Bezug oder Modell\n\n");
		for (const FString& M : Missing) { Report += FString::Printf(TEXT("- %s\n"), *M); }
	}
	Report += FString::Printf(TEXT("\n%d Werte, %d ausserhalb der Spanne: %d gewollte Ausnahmen, %d offen (Rechenmass, Rueckfrage KG-S2), %d Fehler.\n"),
		Results.Num(), Outside + Excepted, Excepted - Pending, Pending, Outside);
	const FString ReportPath = FPaths::ProjectSavedDir() / TEXT("Reports/Scale.md");
	FFileHelper::SaveStringToFile(Report, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	Test.AddInfo(FString::Printf(TEXT("Massstab: %d Werte, %d ausserhalb (%d Ausnahmen), Bericht %s"), Results.Num(), Outside + Excepted, Excepted,
		*FPaths::ConvertRelativePathToFull(ReportPath)));
	for (const FResult& R : Results)
	{
		if (!R.Inside() && R.Exception.IsEmpty())
		{
			Test.AddError(FString::Printf(TEXT("Massstab: %s %s %s = %.2f ausserhalb %.2f-%.2f (%.0f %%)"), *R.Kind, *R.Object, *R.Measure, R.Value, R.Min, R.Max, R.Deviation()));
		}
	}
	Test.TestTrue(TEXT("Werte geprueft"), Results.Num() > 20);
}

#endif
