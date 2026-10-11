#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleRepresentation.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Fahrzeuge im PIE (P5-M2): "Gruppe (mot.)" aus dem Template -> 2 Jeeps im Fahrzeugspeicher, der Gruppe zugeordnet,
// voller Tank, Platzhalter-Actors; Auswahl: Verband waehlt Soldaten und Fahrzeuge, Fahrzeug einzeln waehlbar,
// Auswahl ersetzen hebt die Fahrzeuge auf, Kontrollgruppe speichert beide.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleIntegrationTest, "MilSim.Game.Integration.VehiclesP5",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!UnitSys || UnitSys->GetStore().Num() == 0)
		{
			return false;
		}
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		const UMilVehicleRepresentationSubsystem* VehicleReps = World->GetSubsystem<UMilVehicleRepresentationSubsystem>();
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"));
		if (!TestNotNull(TEXT("Template Gruppe (mot.)"), Template))
		{
			return true;
		}
		const int32 Before = Vehicles->GetStore().Num();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FMilOrgId Squad = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, 3000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		const FMilVehicleStore& Store = Vehicles->GetStore();
		TestEqual(TEXT("Zwei Jeeps erzeugt"), Store.Num() - Before, 2);
		const TArray<FMilVehicleId>& SquadVehicles = Orgs->GetModel().FindOrg(Squad)->Vehicles;
		TestEqual(TEXT("Der Gruppe zugeordnet"), SquadVehicles.Num(), 2);
		if (SquadVehicles.Num() < 2)
		{
			return true;
		}
		const FMilVehicleId Jeep = SquadVehicles[0];
		const UMilVehicleDefinition* Definition = Store.FindDefinition(Jeep);
		TestTrue(TEXT("Definition Jeep"), Definition && Definition->Seats.Num() == 5 && Definition->WeaponStations.Num() == 1);
		TestTrue(TEXT("Voller Tank"), Definition && FMath::IsNearlyEqual(Store.FindState(Jeep)->Fuel, Definition->Fuel.Capacity));
		TestEqual(TEXT("Fraktion"), Store.FindIdentity(Jeep)->Faction, Blue);
		TestEqual(TEXT("Gruppe im Speicher"), Store.FindIdentity(Jeep)->Org, Squad);
		TestEqual(TEXT("Leer"), Store.CountOccupants(Jeep), 0);
		TestTrue(TEXT("Jeep hinter der Gruppe"), Store.FindTransform(Jeep)->Location.X < -3000.f);
		TestNotNull(TEXT("Platzhalter-Actor"), VehicleReps->FindActor(Jeep));
		TestTrue(TEXT("Zweiter Jeep daneben"), FVector::Dist2D(Store.FindTransform(SquadVehicles[1])->Location, Store.FindTransform(Jeep)->Location) > 300.f);

		// Auswahl
		AMilPlayerController* PC = Cast<AMilPlayerController>(World->GetFirstPlayerController());
		UMilSelectionComponent* Selection = PC ? PC->GetSelectionComponent() : nullptr;
		if (!TestNotNull(TEXT("Auswahlkomponente"), Selection))
		{
			return true;
		}
		Selection->SelectOrganization(Squad, EMilSelectionMode::Replace);
		TestEqual(TEXT("Verband: 9 Soldaten"), Selection->GetSelection().Num(), 9);
		TestEqual(TEXT("Verband: 2 Fahrzeuge"), Selection->GetSelectedVehicles().Num(), 2);
		Selection->AssignControlGroup(5);
		Selection->SelectVehicles({ Jeep }, EMilSelectionMode::Replace);
		TestTrue(TEXT("Nur das Fahrzeug"), Selection->GetSelection().IsEmpty() && Selection->GetSelectedVehicles().Num() == 1);
		Selection->SelectVehicles({ SquadVehicles[1] }, EMilSelectionMode::Add);
		TestEqual(TEXT("Ergaenzt"), Selection->GetSelectedVehicles().Num(), 2);
		Selection->SelectVehicles({ Jeep }, EMilSelectionMode::Remove);
		TestTrue(TEXT("Entfernt"), Selection->GetSelectedVehicles().Num() == 1 && !Selection->IsVehicleSelected(Jeep));
		TArray<FMilUnitId> One = { Orgs->GetModel().FindOrg(Squad)->Commander };
		Selection->SetSelection(One, EMilSelectionMode::Replace);
		TestTrue(TEXT("Soldat ersetzt Fahrzeugauswahl"), Selection->GetSelectedVehicles().IsEmpty() && Selection->GetSelection().Num() == 1);
		Selection->RecallControlGroup(5, EMilSelectionMode::Replace);
		TestTrue(TEXT("Kontrollgruppe mit Fahrzeugen"), Selection->GetSelection().Num() == 9 && Selection->GetSelectedVehicles().Num() == 2);
		FVector Center;
		TestTrue(TEXT("Mittelpunkt mit Fahrzeugen"), Selection->GetSelectionCentroid(Center));

		// Entfernen: Auswahl und Darstellung bereinigt
		Vehicles->RemoveVehicle(Jeep);
		TestFalse(TEXT("Aus der Gruppe ausgetragen"), Orgs->GetModel().GetOrgOfVehicle(Jeep).IsValid());
		TestFalse(TEXT("Aus Auswahl entfernt"), Selection->IsVehicleSelected(Jeep));
		TestNull(TEXT("Actor entfernt"), VehicleReps->FindActor(Jeep));
		Selection->ClearSelection();
		TestTrue(TEXT("Auswahl leer"), Selection->IsSelectionEmpty());
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
