#pragma once

#include "CoreMinimal.h"
#include "NavAreas/NavArea.h"
#include "NavAreas/NavArea_Null.h"
#include "MilNavAreas.generated.h"

// Navmesh-Flaechen fuer Sperren (Kapitel Pioniere, ENG-M4). Agenten laut DefaultEngine.ini: 0 = Infantry, 1 = Vehicle.

// Nur fuer Fahrzeuge gesperrt (Panzersperre, Barrikade); auf dem Infanterie-Navmesh wird die Flaeche verworfen
UCLASS(Config = Engine)
class MILSIMGAME_API UMilNavArea_VehicleBlocked : public UNavArea_Null
{
	GENERATED_BODY()

public:
	UMilNavArea_VehicleBlocked(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};

// Stacheldraht: fuer alle passierbar, aber teuer (Wegfindung meidet ihn)
UCLASS(Config = Engine)
class MILSIMGAME_API UMilNavArea_Wire : public UNavArea
{
	GENERATED_BODY()

public:
	UMilNavArea_Wire(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
};
