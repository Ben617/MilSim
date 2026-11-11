#include "MilRouteRefine.h"

namespace MilSim::Route
{
	int32 Refine(const FVector& Location, TArray<FVector>& Waypoints, int32 NextWaypoint, int32& RefinedUpTo,
		const FRefineParams& Params, FLegQuery Query)
	{
		if (RefinedUpTo == INDEX_NONE)
		{
			return 0;
		}
		int32 Changed = 0;
		TArray<FVector> Points;
		for (int32 Queries = 0; Queries < Params.MaxQueries; ++Queries)
		{
			RefinedUpTo = FMath::Max(RefinedUpTo, FMath::Max(0, NextWaypoint));
			if (!Waypoints.IsValidIndex(RefinedUpTo))
			{
				RefinedUpTo = INDEX_NONE;	// alles geprueft bzw. der Weg ist zu Ende
				break;
			}
			// Der ungepruefte Abschnitt beginnt am letzten geprueften Wegpunkt - oder an der Einheit selbst
			const bool bFromUnit = RefinedUpTo <= NextWaypoint;
			const FVector From = bFromUnit ? Location : Waypoints[RefinedUpTo - 1];
			if (!bFromUnit && FVector::Dist2D(Location, From) > Params.Lookahead)
			{
				break;	// weit genug voraus geprueft
			}
			FVector To = Waypoints[RefinedUpTo];
			const double Length = FVector::Dist2D(From, To);
			const bool bSplit = Length > Params.MaxLeg;
			if (bSplit)
			{
				To = From + (To - From) * (Params.MaxLeg / Length);
			}
			Points.Reset();
			const ELeg Leg = Query(From, To, Points);
			if (Leg == ELeg::Unknown)
			{
				break;	// spaeter erneut
			}
			if (Leg == ELeg::Clear || Points.IsEmpty())
			{
				if (bSplit)
				{
					Waypoints.Insert(To, RefinedUpTo);	// Teilpunkt auf der Geraden; der Rest wird beim naechsten Mal geprueft
					++Changed;
				}
				++RefinedUpTo;
				continue;
			}
			// Umweg einsetzen. Er endet am Ziel des Abschnitts - oder, wenn das selbst im Hindernis liegt (ein
			// Rasterpunkt mitten im Haus), am naechsten begehbaren Punkt. Ein Zwischenpunkt des Grobwegs wird darum
			// durch das Ende des Umwegs **ersetzt**. Nur der letzte Wegpunkt bleibt stehen: Das Ziel des Auftrags
			// soll genau erreicht werden.
			const bool bFinal = !bSplit && RefinedUpTo == Waypoints.Num() - 1;
			if (bFinal)
			{
				Points.Pop(EAllowShrinking::No);
			}
			else if (!bSplit)
			{
				Waypoints.RemoveAt(RefinedUpTo, EAllowShrinking::No);
			}
			if (!Points.IsEmpty())
			{
				Waypoints.Insert(Points.GetData(), Points.Num(), RefinedUpTo);
			}
			RefinedUpTo += Points.Num() + (bFinal ? 1 : 0);
			++Changed;
		}
		return Changed;
	}
}
