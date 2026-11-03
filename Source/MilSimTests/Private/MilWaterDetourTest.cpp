#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilSimulationSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilTestHelpers.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest-Befund S4-2 (Benutzer, 2026-11-03): "Das Umgehen von Gewaessern funktioniert nur, wenn sie schon
// nah an dem Wasser dran sind, nicht von der Ausgangsposition." Gemessen wird deshalb dieselbe Stelle zweimal:
// einmal aus der Ferne, einmal vom Ufer aus. Die Zahl ist die Strecke, die der geplante Weg im Wasser liegt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWaterDetourFarTest, "MilSim.Game.Integration.WaterDetourFar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	// Entfernung zum naechsten Uebergang (Bruecke oder Furt) der Weltbeschreibung
	double DistanceToCrossing(const UMilWorldDescription& Description, const FVector& At)
	{
		double Nearest = TNumericLimits<double>::Max();
		for (const FMilWorldStructure& Entry : Description.Structures)
		{
			const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
			if (Definition && (Definition->BridgeLoadTons > 0.f || Definition->bFord))
			{
				Nearest = FMath::Min(Nearest, static_cast<double>(FVector2D::Distance(Entry.Location, FVector2D(At.X, At.Y))));
			}
		}
		return Nearest;
	}

	// Strecke, die der Weg im Wasser liegt (alle 2 m abgetastet). CrossingReach > 0 zaehlt nur **offenes**
	// Wasser, also Stellen weiter als CrossingReach von einer Bruecke oder Furt entfernt: Dort hinueberzugehen
	// ist richtig, auch wenn das Bauwerk schmaler ist als das Gewaesser.
	double WetLength(UMilSurfaceSubsystem& Surfaces, const UMilWorldDescription& Description, const FVector& Start,
		const TArray<FVector>& Path, double CrossingReach = 0.0)
	{
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		double Wet = 0.0;
		FVector Last = Start;
		for (const FVector& Point : Path)
		{
			const double Length = FVector::Dist2D(Last, Point);
			const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 200.0));
			for (int32 k = 1; k <= Steps; ++k)
			{
				const FVector At = FMath::Lerp(Last, Point, static_cast<float>(k) / Steps);
				if (Surfaces.GetSurfaceAt(At) == Water
					&& (CrossingReach <= 0.0 || DistanceToCrossing(Description, At) > CrossingReach))
				{
					Wet += Length / Steps;
				}
			}
			Last = Point;
		}
		return Wet;
	}
}

bool FMilWaterDetourFarTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	const TSharedRef<FVector> Far = MakeShared<FVector>(FVector::ZeroVector);		// Ausgangsposition weit weg
	const TSharedRef<FVector> Near = MakeShared<FVector>(FVector::ZeroVector);		// dicht am Ufer
	const TSharedRef<FVector> Goal = MakeShared<FVector>(FVector::ZeroVector);		// jenseits des Wassers
	const TSharedRef<bool> bFound = MakeShared<bool>(false);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Far, Near, Goal, bFound]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* Worlds = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilSurfaceSubsystem* Surfaces = W ? W->GetSubsystem<UMilSurfaceSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Worlds || !Surfaces || !Orgs || !Simulation)
		{
			return false;
		}
		FMilWorldGenSetup Setup;
		FMilWorldGenReport Report;
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt erzeugt (%s)"), *Reason),
			Worlds->GenerateAndBuild(MilSim::Scenario::MakeGenParams(Setup), &Report, &Reason)))
		{
			return true;
		}
		const UMilWorldDescription* Description = Worlds->GetDescription();
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		if (!TestTrue(TEXT("die Welt hat Wasser"), Surfaces->HasVolumeWith(Water)))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Welt %.0f x %.0f m, Navmesh um Rufer %s"),
			Description->HeightField.SizeCm().X / 100.f, Description->HeightField.SizeCm().Y / 100.f,
			Worlds->UsesNavInvokers() ? TEXT("an") : TEXT("aus")));

		// Eine Stelle suchen, an der eine Gerade von 2,4 km Laenge durch Wasser fuehrt und beide Enden an Land
		// liegen. Abgetastet wird in Ost-West-Richtung ueber die Karte.
		const FVector2D Origin = Description->OriginCm();
		const FVector2D Size = Description->HeightField.SizeCm();
		auto Land = [&](const FVector2D& At)
		{
			const FVector Point(At.X, At.Y, 0.f);
			return Surfaces->GetSurfaceAt(FVector(At.X, At.Y, Worlds->GetHeightAt(Point))) != Water;
		};
		constexpr float Reach = 120000.f;	// 1,2 km zu jeder Seite
		for (float Y = Origin.Y + Reach; Y < Origin.Y + Size.Y - Reach && !*bFound; Y += 5000.f)
		{
			for (float X = Origin.X + Reach; X < Origin.X + Size.X - Reach && !*bFound; X += 2000.f)
			{
				if (Land(FVector2D(X, Y)) || !Land(FVector2D(X - Reach, Y)) || !Land(FVector2D(X + Reach, Y)))
				{
					continue;
				}
				// Nahpunkt: 150 m vor dem Wasser auf der Startseite
				FVector2D Shore(X - Reach, Y);
				for (float D = Reach; D > 0.f; D -= 1000.f)
				{
					if (!Land(FVector2D(X - D, Y)))
					{
						Shore = FVector2D(X - D - 15000.f, Y);
						break;
					}
				}
				auto Raise = [&](const FVector2D& At)
				{
					return FVector(At.X, At.Y, Worlds->GetHeightAt(FVector(At.X, At.Y, 0.f)));
				};
				*Far = Raise(FVector2D(X - Reach, Y));
				*Near = Raise(Shore);
				*Goal = Raise(FVector2D(X + Reach, Y));
				*bFound = true;
			}
		}
		if (!TestTrue(TEXT("eine Stelle mit Wasser zwischen zwei Ufern gefunden"), *bFound))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Start %.0f m vom Ziel, Nahpunkt %.0f m vom Ziel; die Luftlinie liegt %.0f m im Wasser"),
			FVector::Dist2D(*Far, *Goal) / 100.f, FVector::Dist2D(*Near, *Goal) / 100.f,
			WetLength(*Surfaces, *Description, *Far, { *Goal }) / 100.f));

		// Stimmen Planung und Messung ueberein? Die Wegsuche rechnet gegen die Oberflaechenkarte der
		// Weltbeschreibung, die Messung gegen die Wasserkoerper der laufenden Welt. Weichen sie voneinander ab,
		// ist jede Korrektur an der Planung vergeblich.
		{
			const int32 Steps = 1200;
			int32 Map = 0, Volumes = 0, Both = 0;
			for (int32 k = 0; k <= Steps; ++k)
			{
				const FVector At = FMath::Lerp(*Far, *Goal, static_cast<float>(k) / Steps);
				const bool bMap = Description->SurfaceAt(At) == Water;
				const bool bVolume = Surfaces->GetSurfaceAt(At) == Water;
				Map += bMap ? 1 : 0;
				Volumes += bVolume ? 1 : 0;
				Both += bMap && bVolume ? 1 : 0;
			}
			AddInfo(FString::Printf(TEXT("Wasser auf der Luftlinie: Oberflaechenkarte %d, Wasserkoerper %d, beide %d von %d Punkten"),
				Map, Volumes, Both, Steps + 1));
		}

		// Eine Gruppe an die Ausgangsposition: Sie ist der Rufer, um den das Navmesh entsteht.
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		Orgs->SpawnFromTemplate(*Template, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")),
			FTransform(FRotator::ZeroRotator, *Far), 250.f);
		Simulation->RunStepsImmediately(40);
		return true;
	}));

	// Dem Navmesh um die Gruppe Zeit geben (echte Ticks, darum eine eigene Stufe)
	{
		const TSharedRef<double> Started = MakeShared<double>(0.0);
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Started]()
		{
			if (*Started <= 0.0)
			{
				*Started = FPlatformTime::Seconds();
			}
			return FPlatformTime::Seconds() - *Started > 25.0;
		}));
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Far, Near, Goal, bFound]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilSurfaceSubsystem* Surfaces = W ? W->GetSubsystem<UMilSurfaceSubsystem>() : nullptr;
		if (!Commands || !Surfaces || !*bFound)
		{
			return true;
		}
		// Greift die Grobplanung in beiden Faellen? (Sie ist der Ersatz fuer das fehlende Navmesh.)
		{
			const UMilWorldSubsystem* Worlds = W->GetSubsystem<UMilWorldSubsystem>();
			TArray<FVector> A, B;
			const bool bFar = Worlds->FindCoarsePath(*Far, *Goal, 35.f, A);
			const bool bNear = Worlds->FindCoarsePath(*Near, *Goal, 35.f, B);
			AddInfo(FString::Printf(TEXT("Grobplanung: aus der Ferne %s (%d Punkte), vom Ufer %s (%d Punkte)"),
				bFar ? TEXT("ja") : TEXT("nein"), A.Num(), bNear ? TEXT("ja") : TEXT("nein"), B.Num()));
		}
		const UMilWorldDescription* Description = W->GetSubsystem<UMilWorldSubsystem>()->GetDescription();
		TArray<FVector> FromFar, FromNear;
		Commands->BuildPath(*Far, *Goal, FromFar);
		Commands->BuildPath(*Near, *Goal, FromNear);
		constexpr double CrossingReach = 6000.0;	// 60 m um eine Bruecke oder Furt gelten als Uebergang
		const double WetFar = WetLength(*Surfaces, *Description, *Far, FromFar);
		const double WetNear = WetLength(*Surfaces, *Description, *Near, FromNear);
		const double OpenFar = WetLength(*Surfaces, *Description, *Far, FromFar, CrossingReach);
		const double OpenNear = WetLength(*Surfaces, *Description, *Near, FromNear, CrossingReach);
		const double Straight = WetLength(*Surfaces, *Description, *Far, { *Goal });
		AddInfo(FString::Printf(TEXT("Luftlinie: %.0f m im Wasser"), Straight / 100.f));
		AddInfo(FString::Printf(TEXT("von der Ausgangsposition: %d Wegpunkte, %.0f m im Wasser, davon %.0f m offenes Wasser"),
			FromFar.Num(), WetFar / 100.f, OpenFar / 100.f));
		AddInfo(FString::Printf(TEXT("vom Ufer aus: %d Wegpunkte, %.0f m im Wasser, davon %.0f m offenes Wasser"),
			FromNear.Num(), WetNear / 100.f, OpenNear / 100.f));
		// Gemessen wird das **offene** Wasser: Ein Weg darf einen Fluss an einer Bruecke oder Furt queren, auch
		// wenn das Bauwerk schmaler ist als das Gewaesser (das ist eine Frage der erzeugten Welt, nicht der
		// Wegsuche - siehe S3-7). Durch einen See laufen darf er nicht.
		TestTrue(FString::Printf(TEXT("aus der Ferne kein offenes Wasser (%.0f m)"), OpenFar / 100.f), OpenFar < 2000.0);
		TestTrue(FString::Printf(TEXT("vom Ufer kein offenes Wasser (%.0f m)"), OpenNear / 100.f), OpenNear < 2000.0);
		TestTrue(FString::Printf(TEXT("der geplante Weg ist trockener als die Luftlinie (%.0f statt %.0f m)"),
			WetFar / 100.f, Straight / 100.f), WetFar < Straight * 0.6);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
