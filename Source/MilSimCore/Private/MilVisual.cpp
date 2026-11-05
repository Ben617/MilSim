#include "MilVisual.h"

namespace MilSim::Visual
{
	int32 SlotForLevel(EMilRepresentationLevel Level)
	{
		switch (Level)
		{
		case EMilRepresentationLevel::Actor:		return 0;
		case EMilRepresentationLevel::Instanced:	return 1;
		default:									return INDEX_NONE;
		}
	}

	FChoice Choose(TConstArrayView<bool> MeshPresent, EMilRepresentationLevel Level, bool bAnyContentExpected)
	{
		FChoice Out;

		const int32 Slot = SlotForLevel(Level);
		if (Slot == INDEX_NONE)
		{
			// Stufe Hidden: nichts zeichnen. Kein Platzhalter, kein Fehlen.
			Out.bHidden = true;
			return Out;
		}

		Out.RequestedIndex = Slot;

		// Gewuenschter Platz vorhanden
		if (MeshPresent.IsValidIndex(Slot) && MeshPresent[Slot])
		{
			Out.MeshIndex = Slot;
			return Out;
		}

		// Auf den anderen Platz ausweichen, statt auf den Platzhalter zurueckzufallen
		for (int32 Other = 0; Other < NumSlots; ++Other)
		{
			if (Other == Slot)
			{
				continue;
			}
			if (MeshPresent.IsValidIndex(Other) && MeshPresent[Other])
			{
				Out.MeshIndex = Other;
				// Der angeforderte Platz fehlt - das ist eine Luecke im Satz und wird gemeldet,
				// auch wenn das Bild dank Ausweichen stimmt.
				Out.bMissing = true;
				return Out;
			}
		}

		// Kein Inhalt: Platzhalter. Nur melden, wenn der Satz ueberhaupt Inhalte fuehren soll -
		// sonst wuerde heute jede Einheit in jedem Frame eine Meldung erzeugen.
		Out.bPlaceholder = true;
		Out.bMissing = bAnyContentExpected;
		return Out;
	}

	FTransform PartTransform(const FMilPlaceholderPart& Part, const FVector& OverallSize)
	{
		// Lage: Anteil der Gesamtgroesse. z = 0 ist der Boden, also der Actor-Ursprung.
		const FVector Location(
			Part.Center.X * OverallSize.X,
			Part.Center.Y * OverallSize.Y,
			Part.Center.Z * OverallSize.Z);

		// Skalierung: Anteil der Gesamtgroesse, geteilt durch die Groesse des Grundkoerpers
		const FVector Scale(
			Part.Size.X * OverallSize.X / BaseShapeSize,
			Part.Size.Y * OverallSize.Y / BaseShapeSize,
			Part.Size.Z * OverallSize.Z / BaseShapeSize);

		return FTransform(Part.Rotation, Location, Scale);
	}

	void BuildDrawGroups(TConstArrayView<FMilPlaceholderPart> Parts, TArray<FDrawGroup>& OutGroups)
	{
		OutGroups.Reset();
		for (int32 Index = 0; Index < Parts.Num(); ++Index)
		{
			const FMilPlaceholderPart& Part = Parts[Index];
			if (Part.Shape == EMilPlaceholderShape::None)
			{
				continue;	// Teil ohne Form: uebersprungen, nicht als Gruppe gezaehlt
			}

			FDrawGroup* Found = OutGroups.FindByPredicate([&Part](const FDrawGroup& G)
			{
				return G.Shape == Part.Shape && G.ColorGroup == Part.ColorGroup;
			});
			if (!Found)
			{
				Found = &OutGroups.AddDefaulted_GetRef();
				Found->Shape = Part.Shape;
				Found->ColorGroup = Part.ColorGroup;
			}
			Found->Parts.Add(Index);
		}
	}

	int32 CountDrawGroups(TConstArrayView<FMilPlaceholderPart> Parts)
	{
		TArray<FDrawGroup> Groups;
		BuildDrawGroups(Parts, Groups);
		return Groups.Num();
	}
}
