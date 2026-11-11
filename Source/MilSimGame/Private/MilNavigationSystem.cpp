#include "MilNavigationSystem.h"
#include "MilSimLog.h"
#include "NavMesh/RecastNavMesh.h"

void UMilNavigationSystem::SetGenerateOnlyAroundInvokers(bool bEnabled)
{
	bGenerateNavigationOnlyAroundNavigationInvokers = bEnabled;
	OnGenerateNavigationOnlyAroundNavigationInvokersChanged();
}

void UMilNavigationSystem::ConfigureInvokerNavMesh(float TileSizeCm, float VehicleCellSizeCm, float VehicleAgentRadiusCm)
{
	// Erst das Flag: Der Generator, den RebuildAll unten neu anlegt, fragt es beim Anlegen ab und stellt dann nur
	// die Kacheln um die Rufer in die Warteschlange. In der anderen Reihenfolge stellt er die ganze Flaeche der
	// Navigationsgrenzen ein (gemessen: 195 000 Auftraege auf der 10-km-Grundkarte).
	bGenerateNavigationOnlyAroundNavigationInvokers = true;
	FFloatProperty* TileProperty = FindFProperty<FFloatProperty>(ARecastNavMesh::StaticClass(), TEXT("TileSizeUU"));
	// Die Engine fuehrt hoechstens rund eine Million Kacheln je Navmesh (darueber kappt sie und meldet einen
	// Fehler). Sie zaehlt dabei nicht die Flaeche, sondern ein Quadrat ueber die doppelte laengste Seite der
	// Navigationsgrenzen (gemessen: 20 x 40 km -> 4,7 Millionen Kacheln bei 37 m). Auf sehr grossen Karten muss
	// die Kachel darum wachsen.
	double LongestSide = 0.0;
	for (const FNavigationBounds& Bounds : GetNavigationBounds())
	{
		const FVector Size = Bounds.AreaBox.GetSize();
		LongestSide = FMath::Max(LongestSide, FMath::Max(Size.X, Size.Y));
	}
	constexpr double MaxTiles = 600000.0;
	const float MinTileForBounds = static_cast<float>(2.0 * LongestSide / FMath::Sqrt(MaxTiles));
	for (ANavigationData* Data : NavDataSet)
	{
		ARecastNavMesh* Recast = Cast<ARecastNavMesh>(Data);
		if (!Recast)
		{
			continue;
		}
		bool bChanged = false;
		if (VehicleCellSizeCm > 0.f && Recast->AgentRadius >= VehicleAgentRadiusCm - 1.f)
		{
			for (uint8 Resolution = 0; Resolution < static_cast<uint8>(ENavigationDataResolution::MAX); ++Resolution)
			{
				if (!FMath::IsNearlyEqual(Recast->GetCellSize(static_cast<ENavigationDataResolution>(Resolution)), VehicleCellSizeCm))
				{
					Recast->SetCellSize(static_cast<ENavigationDataResolution>(Resolution), VehicleCellSizeCm);
					bChanged = true;
				}
			}
		}
		if (TileSizeCm > 0.f && TileProperty)
		{
			// TileSizeUU ist in der Engine geschuetzt - ueber die Reflexion setzen (wie der Editor es tut);
			// die Kachel muss ein ganzes Vielfaches der Zelle sein
			const float Cell = Recast->GetCellSize(ENavigationDataResolution::Default);
			const float Wanted = FMath::Max(1.f, FMath::CeilToFloat(FMath::Max(TileSizeCm, MinTileForBounds) / Cell)) * Cell;
			if (!FMath::IsNearlyEqual(TileProperty->GetPropertyValue_InContainer(Recast), Wanted, 0.5f))
			{
				TileProperty->SetPropertyValue_InContainer(Recast, Wanted);
				bChanged = true;
			}
		}
		if (bChanged)
		{
			Recast->RebuildAll();
			UE_LOG(LogMilSim, Log, TEXT("Navmesh %s: Kacheln %.0f cm, Zellen %.0f cm"), *Recast->GetName(),
				Recast->GetTileSizeUU(), Recast->GetCellSize(ENavigationDataResolution::Default));
		}
	}
	OnGenerateNavigationOnlyAroundNavigationInvokersChanged();
}
