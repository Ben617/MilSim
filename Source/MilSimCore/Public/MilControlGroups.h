#pragma once

#include "CoreMinimal.h"
#include "MilIds.h"
#include "MilControlGroups.generated.h"

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilControlGroup
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MilSim")
	TArray<FMilUnitId> Units;
};

// Kontrollgruppen eines Spielers (lokaler Zustand, Index 0-9 entspricht den Zahlentasten).
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilControlGroups
{
	GENERATED_BODY()

	static constexpr int32 NumGroups = 10;

	FMilControlGroups();

	static bool IsValidIndex(int32 Index) { return Index >= 0 && Index < NumGroups; }

	// Gruppe ersetzen (Strg+Zahl). Eine Einheit darf in mehreren Gruppen sein (ueblich in RTS).
	bool Assign(int32 Index, TConstArrayView<FMilUnitId> Units);

	// Einheiten ergaenzen (Shift+Zahl)
	bool AddTo(int32 Index, TConstArrayView<FMilUnitId> Units);

	// Entfernt eine Einheit aus allen Gruppen (z. B. wenn sie nicht mehr existiert)
	void RemoveUnit(FMilUnitId Unit);

	const TArray<FMilUnitId>& Get(int32 Index) const;

private:
	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TArray<FMilControlGroup> Groups;
};

// Erkennt zweimaliges Druecken derselben Taste innerhalb eines Zeitfensters.
struct MILSIMCORE_API FMilDoubleTapDetector
{
	// Liefert true, wenn dieser Druck ein Doppeldruck ist. Danach beginnt die Erkennung neu.
	bool Register(int32 Key, double NowSeconds, double WindowSeconds);
	void Reset() { LastKey = INDEX_NONE; }

private:
	int32 LastKey = INDEX_NONE;
	double LastTime = 0.0;
};
