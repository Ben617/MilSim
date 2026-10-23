#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MilWorldEditorLibrary.generated.h"

class UMilWorldDescription;
class UTexture2D;

// Weltbau-Werkzeuge im Editor (Kapitel W, W-M4). Das Formen der Welt selbst (Strassen, Fluesse, Flaechen, Ortschaften,
// Raeume) steht in der Weltbeschreibung (`UMilWorldDescription`, MilSimCore) und ist aus Python erreichbar. Hier liegen
// nur die Schritte, die den Editor brauchen: Beschreibung speichern, Vorschaubild erzeugen und eine spielbare Karte zu
// einer Beschreibung anlegen.
// Aus Python: unreal.MilWorldEditorLibrary.<funktion>(...)
UCLASS()
class MILSIMEDITOR_API UMilWorldEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Beschreibung speichern (nach Aenderungen durch die Werkzeuge)
	UFUNCTION(BlueprintCallable, Category = "MilSim|Weltbau")
	static bool SaveWorld(UMilWorldDescription* Description);

	// Vorschaubild erzeugen und in der Beschreibung eintragen: Draufsicht mit Schummerung (Hoehenfeld), Farbe nach
	// Untergrund, Strassen hell, Aufstellungsraeume blau/rot umrandet. Das Bild wird als Textur neben der Beschreibung
	// gespeichert (T_Preview_<Name>). Liefert die Textur oder nullptr.
	UFUNCTION(BlueprintCallable, Category = "MilSim|Weltbau")
	static UTexture2D* CreatePreview(UMilWorldDescription* Description, int32 Width = 512);

	// Spielbare Karte zu einer Beschreibung anlegen: leere Karte mit Weltbauer-Actor, Licht, Himmel, PlayerStart und
	// NavMeshBoundsVolume ueber die ganze Karte; auf grossen Karten mit groesseren Navmesh-Kacheln. Ersetzt eine
	// vorhandene Karte gleichen Namens nur, wenn bOverwrite gesetzt ist.
	UFUNCTION(BlueprintCallable, Category = "MilSim|Weltbau")
	static bool CreateMapForWorld(UMilWorldDescription* Description, const FString& MapPackagePath, bool bOverwrite = true);
};
