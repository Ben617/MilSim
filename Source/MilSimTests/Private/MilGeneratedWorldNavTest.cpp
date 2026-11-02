#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "EngineUtils.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest-Befunde S3-2, S3-4 und S3-5 (Benutzer, 2026-11-02): "Pioniere koennen nicht bauen - ausserhalb
// des begehbaren Gelaendes", "Einheiten umgehen das Wasser nicht", "Soldaten haengen beim Absitzen am
// Fahrzeug". Alle drei brauchen ein Navmesh. Dieser Test misst, **wann** in einer zur Laufzeit erzeugten
// Welt eines dort liegt, wo die Einheiten stehen.
//
// Zwei Messungen davor, die den Weg gewiesen haben:
//  - Ohne Nachricht an die Navigation (`FNavigationSystem::UpdateComponentData`) lag auf **keinem** von 81
//    Punkten Navmesh, auch nach zwei Minuten nicht: Der Gelaendeactor steht schon leer in der Welt, und
//    ohne Ausdehnung nimmt die Navigation ihn nicht auf ("Empty bounds, ignoring ProceduralMeshComponent").
//  - Mit der Nachricht, aber ohne Rufer, war die 3 x 3 km grosse Welt erst nach **sechs Minuten** begehbar
//    (79 von 81 Punkten; die beiden uebrigen liegen im Wasser und sollen dort bleiben).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGeneratedWorldNavTest, "MilSim.Game.Integration.GeneratedWorldNav",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGeneratedWorldNavTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	const TSharedRef<FVector> Where = MakeShared<FVector>(FVector::ZeroVector);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Where]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* Worlds = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Worlds || !Orgs || !Simulation)
		{
			return false;
		}
		// Die Welt wie im Spiel erzeugen (Menue -> Szenario -> Weltbauer)
		FMilWorldGenSetup Setup;
		FMilWorldGenReport Report;
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt erzeugt (%s)"), *Reason),
			Worlds->GenerateAndBuild(MilSim::Scenario::MakeGenParams(Setup), &Report, &Reason)))
		{
			return true;
		}
		const UMilWorldDescription* Description = Worlds->GetDescription();
		if (!TestNotNull(TEXT("Weltbeschreibung vorhanden"), Description))
		{
			return true;
		}
		const FVector2D Size = Description->HeightField.SizeCm();
		AddInfo(FString::Printf(TEXT("Welt %.0f x %.0f m, %d Bauwerke, Streaming %s, Navmesh um Rufer %s"),
			Size.X / 100.f, Size.Y / 100.f, Description->Structures.Num(),
			Description->bStreamTerrain ? TEXT("an") : TEXT("aus"),
			Worlds->UsesNavInvokers() ? TEXT("an") : TEXT("aus")));

		// Eine Gruppe in die Mitte stellen: Sie ist der Interessenpunkt, um den das Navmesh entstehen muss.
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gliederung geladen"), Template))
		{
			return true;
		}
		const FVector At(Description->Center.X, Description->Center.Y,
			Worlds->GetHeightAt(FVector(Description->Center.X, Description->Center.Y, 0.f)));
		*Where = At;
		Orgs->SpawnFromTemplate(*Template, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")),
			FTransform(FRotator::ZeroRotator, At), 250.f);
		Simulation->RunStepsImmediately(40);	// Rufer werden im Takt des Weltsystems nachgezogen
		return true;
	}));

	// Das Navmesh entsteht in Hintergrundaufgaben der Engine - es braucht **echte Ticks**, keine
	// Simulationsschritte. Darum eine eigene Stufe, die erst zurueckkehrt, wenn es steht. (Erster Versuch:
	// alles in einer Stufe mit Sleep - die Engine tickte nie, und die Messung war wertlos.)
	{
		const TSharedRef<double> Started = MakeShared<double>(0.0);
		const TSharedRef<int32> LastHit = MakeShared<int32>(-1);
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Started, LastHit, Where]()
		{
			UWorld* W = AutomationCommon::GetAnyGameWorld();
			UMilWorldSubsystem* Worlds = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
			UNavigationSystemV1* Nav = W ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(W) : nullptr;
			const UMilWorldDescription* Description = Worlds ? Worlds->GetDescription() : nullptr;
			if (!Nav || !Description)
			{
				return true;
			}
			if (*Started <= 0.0)
			{
				*Started = FPlatformTime::Seconds();
			}
			const double Waited = FPlatformTime::Seconds() - *Started;
			// Umkreis von 200 m um die Gruppe: der Raum, in dem der Spieler baut, absitzen laesst und marschiert
			int32 Hit = 0, Total = 0;
			for (int32 ix = -2; ix <= 2; ++ix)
			{
				for (int32 iy = -2; iy <= 2; ++iy)
				{
					const FVector Point(Where->X + ix * 10000.f, Where->Y + iy * 10000.f, 0.f);
					FNavLocation Projected;
					++Total;
					Hit += Nav->ProjectPointToNavigation(FVector(Point.X, Point.Y, Worlds->GetHeightAt(Point)),
						Projected, FVector(200.f, 200.f, 2000.f)) ? 1 : 0;
				}
			}
			if (Hit != *LastHit)
			{
				*LastHit = Hit;
				AddInfo(FString::Printf(TEXT("nach %.1f s: %d von %d Punkten begehbar (%d Rufer)"),
					Waited, Hit, Total, Worlds->NumInvokers()));
			}
			// Nicht jeder Punkt **kann** begehbar sein: Wasser und Gebaeude sind es nicht, und das soll so
			// bleiben. Gemessen wird darum, wann der Raum im Wesentlichen steht (vier Fuenftel).
			if (Hit * 5 >= Total * 4 || Waited > 90.0)
			{
				AddInfo(FString::Printf(TEXT("fertig nach %.1f s: %d von %d Punkten im Umkreis von 200 m begehbar"),
					Waited, Hit, Total));
				TestTrue(FString::Printf(TEXT("die Umgebung der Gruppe ist begehbar (%d von %d nach %.1f s)"),
					Hit, Total, Waited), Hit * 5 >= Total * 4);
				// Innerhalb einer halben Minute: Wer eine Welt erzeugt, will gleich spielen koennen.
				TestTrue(FString::Printf(TEXT("und das in weniger als 30 s (%.1f s)"), Waited), Waited < 30.0);
				return true;
			}
			return false;	// weiter warten; die Engine tickt zwischen den Aufrufen
		}));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
