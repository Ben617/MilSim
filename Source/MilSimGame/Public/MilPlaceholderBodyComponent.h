#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameplayTagContainer.h"
#include "MilVisual.h"
#include "MilPlaceholderBodyComponent.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMilVisualSet;
class UMilVisualSubsystem;

// Zusammengesetzter Platzhalterkoerper (GR-M3).
//
// Zeichnet einen Platzhalter aus mehreren Grundkoerpern - ein Soldat aus Beinen, Rumpf, Kopf und
// Waffe, ein Fahrzeug aus Rumpf, Aufbau und Turm - und bleibt dabei billig: je Paar
// (Form, Farbgruppe) EINE Instanzkomponente, nicht je Teil eine. Fuenf Teile in zwei Gruppen
// kosten zwei Zeichenaufrufe, nicht fuenf. Welche Teile es gibt, steht im Darstellungssatz; diese
// Komponente kennt keine Koerperteile.
//
// Warum eine eigene Komponente und kein Code in jedem Actor: Soldat und Fahrzeug brauchen
// dasselbe, und die Zahl der Zeichenaufrufe ist eine Budgetfrage, die an einer Stelle gehoeren.
//
// Groesse: die Teile liegen im Einheitsrahmen (Anteil der Gesamtgroesse), deshalb aendert
// SetOverallSize die Haltung eines Soldaten, ohne den Satz anzufassen.
UCLASS(ClassGroup = (MilSim), meta = (BlueprintSpawnableComponent))
class MILSIMGAME_API UMilPlaceholderBodyComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UMilPlaceholderBodyComponent();

	// Baut den Koerper aus dem Satz zum Schluessel. Liefert false, wenn der Satz keine Teile fuehrt -
	// dann bleibt die bisherige Darstellung der aufrufenden Klasse zustaendig (einfacher Platzhalter).
	bool Build(UMilVisualSubsystem* Visual, const FGameplayTag& Key, const FVector& OverallSize);

	// true, sobald Build einen zusammengesetzten Koerper erzeugt hat
	bool IsBuilt() const { return Groups.Num() > 0; }

	// Neue Gesamtgroesse: alle Instanzen werden neu gelegt (Haltungswechsel des Soldaten)
	void SetOverallSize(const FVector& OverallSize);
	const FVector& GetOverallSize() const { return CurrentSize; }

	// Grundfarbe: gilt fuer jede Farbgruppe, die KEINE eigene Farbe im Satz fuehrt. Das ist die
	// Fraktionsfarbe - sie erscheint damit nur noch an Abzeichen und nicht am ganzen Koerper.
	void SetBaseColor(const FLinearColor& Color);

	// Toenung ueber ALLE Gruppen (Zustand des Soldaten, zerstoertes Fahrzeug). Multiplikativ, damit
	// sie unabhaengig von der Farbe jeder Gruppe wirkt: ein Gefallener wird dunkel, ohne dass der Satz
	// seine Farben verliert. Werte ueber 1 hellen auf (gefangen).
	void SetTint(const FLinearColor& Tint);

	// Farbe, die eine Farbgruppe tatsaechlich bekommt (ohne Toenung). Fuer Teile, die NICHT als
	// Instanz im Koerper liegen, aber zu ihm gehoeren - der Fahrzeugturm dreht sich und ist darum
	// eine eigene Komponente, soll aber die Farbe der Wanne tragen.
	FLinearColor ResolveGroupColor(int32 ColorGroup) const;

	// Farbe einer einzelnen Gruppe ausdruecklich setzen (z. B. Ausruestung immer dunkel)
	void SetGroupColor(int32 ColorGroup, const FLinearColor& Color);

	// Zahl der Zeichenaufrufe dieses Koerpers (= Zahl der Gruppen). Fuer Tests und Messung.
	int32 GetDrawGroupCount() const { return Groups.Num(); }
	int32 GetPartCount() const { return PartCount; }

private:
	void RefreshTransforms();
	void ApplyGroupColor(int32 GroupIndex);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Groups;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> GroupMaterials;

	// Zu jeder Gruppe: Farbgruppe und die Teile, die darin als Instanzen liegen
	TArray<int32> GroupColorIndex;
	TArray<TArray<int32>> GroupParts;

	// Kopie der Teile aus dem Satz: der Satz kann entladen werden, die Darstellung bleibt
	TArray<FMilPlaceholderPart> Parts;

	FVector CurrentSize = FVector(100.f);
	FLinearColor BaseColor = FLinearColor::White;
	FLinearColor TintColor = FLinearColor::White;
	// Nur ausdruecklich gesetzte Gruppenfarben. Eine Zuordnung und kein Feld: bei einem Feld waeren
	// alle niedrigeren Gruppen versehentlich "gesetzt" (und damit schwarz).
	TMap<int32, FLinearColor> ExplicitGroupColors;
	int32 PartCount = 0;
};
