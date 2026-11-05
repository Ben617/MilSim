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
}
