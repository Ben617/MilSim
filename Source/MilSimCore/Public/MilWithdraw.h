#pragma once

#include "CoreMinimal.h"
#include "MilWithdraw.generated.h"

// Ausweichen (Kapitel UT, UT-M9). Rein und ohne Welt testbar: Wie schnell und wie gedeckt ausgewichen wird,
// in welcher Reihenfolge sich eine Schuetzenreihe loest und welche Wege ihre Teile nehmen.

// Varianten des Ausweichens. Wieder keine neuen Befehle, sondern Spielarten desselben.
UENUM(BlueprintType)
enum class EMilWithdrawVariant : uint8
{
	Covered,		// verdeckt: langsam, Deckung nutzend, moeglichst ungesehen
	Fast,			// schnell: laufen, ohne Ruecksicht auf Deckung
	Shielded,		// gedeckt: ein Teil haelt und feuert, waehrend der andere zurueckgeht (Feuer und Bewegung)
	UnderPressure,	// unter Druck: sofort weg, Zusammenhalt zweitrangig
	Infiltrate,		// durchsickern: die Teile nehmen verschiedene Wege und sammeln sich hinten
};

// Wie sich eine Schuetzenreihe loest
UENUM(BlueprintType)
enum class EMilWithdrawPattern : uint8
{
	Funnel,			// Trichter: von der Mitte nach hinten zusammenlaufend
	OutsideFirst,	// Aussen zuerst: die Flanken loesen sich vor der Mitte
	Pack,			// Rudel: alle zugleich, dicht beieinander
	Rally,			// Sammeln: jeder auf eigenem Weg zum Sammelpunkt
};

// Ein Teil der ausweichenden Einheit: wann er losgeht und wohin
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWithdrawStep
{
	GENERATED_BODY()

	// Index des Soldaten in der uebergebenen Reihe
	UPROPERTY(BlueprintReadOnly, Category = "MilSim")
	int32 Member = INDEX_NONE;

	// Wartezeit, bevor dieser Soldat losgeht (Sekunden)
	UPROPERTY(BlueprintReadOnly, Category = "MilSim")
	float DelaySeconds = 0.f;

	// Zielversatz quer zur Ausweichrichtung (cm): So laufen beim Durchsickern nicht alle dieselbe Spur
	UPROPERTY(BlueprintReadOnly, Category = "MilSim")
	float LateralOffsetCm = 0.f;

	// Haelt dieser Soldat zuerst und feuert, waehrend die anderen gehen? (Feuer und Bewegung)
	UPROPERTY(BlueprintReadOnly, Category = "MilSim")
	bool bCovers = false;
};

namespace MilSim::Withdraw
{
	// Faktor auf die Marschgeschwindigkeit
	MILSIMCORE_API float SpeedFactor(EMilWithdrawVariant Variant);

	// Deckung suchen auf dem Weg (verdeckt und gedeckt ja, schnell und unter Druck nein)
	MILSIMCORE_API bool UsesCover(EMilWithdrawVariant Variant);

	// Anteil der Einheit, der zunaechst haelt und Feuerschutz gibt (0 = keiner)
	MILSIMCORE_API float CoveringFraction(EMilWithdrawVariant Variant);

	// Bleibt der Verband zusammen? Unter Druck und beim Durchsickern nicht.
	MILSIMCORE_API bool KeepsFormation(EMilWithdrawVariant Variant);

	// Zur Variante passende Art, die Reihe zu loesen: Wer gedeckt ausweicht, loest sich geordnet;
	// wer durchsickert, geht auf eigenen Wegen.
	MILSIMCORE_API EMilWithdrawPattern PatternFor(EMilWithdrawVariant Variant, bool bHasRallyPoint);

	MILSIMCORE_API const TCHAR* VariantName(EMilWithdrawVariant Variant);
	MILSIMCORE_API const TCHAR* PatternName(EMilWithdrawPattern Pattern);

	// Plant das Loesen einer Reihe: LateralOrder gibt je Soldat seine Lage quer zur Front in cm (links negativ),
	// wie sie in der Formation steht. Liefert je Soldat Wartezeit, Querversatz und ob er Feuerschutz gibt.
	// Spread ist die Breite, auf die sich die Wege beim Durchsickern verteilen (cm).
	MILSIMCORE_API void PlanWithdraw(TConstArrayView<float> LateralOrder, EMilWithdrawVariant Variant,
		EMilWithdrawPattern Pattern, float SpreadCm, TArray<FMilWithdrawStep>& OutSteps);

	// Zeit, die ein haltender Teil deckt, bevor er selbst zurueckgeht
	constexpr float CoveringSeconds = 12.f;
	// Abstand zweier Abgaenge beim geordneten Loesen
	constexpr float StaggerSeconds = 4.f;
}
