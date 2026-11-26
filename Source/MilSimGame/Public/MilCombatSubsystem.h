#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilBallistics.h"
#include "MilCover.h"
#include "MilWeaponDefinition.h"
#include "MilSpatialGrid.h"
#include "MilBallisticShell.h"
#include "MilIds.h"
#include "MilCombatSubsystem.generated.h"

class FMilSpatialGrid;
struct FMilGrenadeParams;
class UMilOrganizationSubsystem;
class UMilUnitSubsystem;

// Kampfsimulation im festen Takt (vom UMilSimulationSubsystem):
// Waffenzustand -> Zielsuche (gestaffelt, Sichtlinien-Budget) -> Feuern -> Sofortstrahl bzw. Geschoss -> Schaden.
// Treffer werden analytisch gegen Einheitenzylinder aus Simulationsdaten berechnet (keine Actor-Physik);
// die Umgebung verdeckt ueber Strahltests gegen die Welt (WorldStatic).
// Loesen einer Luft-Boden-Waffe (C-M2): Munition, Anzahl und Abstand der Reihe, Loeseort und Anflugachse, Ziel (Punkt bzw. Fahrzeug),
// markiert (Laser), Fraktion
struct FMilAirRelease
{
	const class UMilAirMunitionDefinition* Munition = nullptr;
	int32 Count = 1;
	float Spacing = 2000.f;			// Abstand in der Reihe (Stock)
	FVector ReleaseLocation = FVector::ZeroVector;
	FVector Direction = FVector(1.f, 0.f, 0.f);
	float Speed = 0.f;				// Geschwindigkeit des Traegers
	FVector Target = FVector::ZeroVector;
	FMilVehicleId TargetVehicle;
	FMilUnitId Shooter;
	bool bMarked = false;			// Ziel mit Laser markiert
	FGameplayTag Faction;
	int32 Seed = 0;
};

UCLASS()
class MILSIMGAME_API UMilCombatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	struct FFactionStats
	{
		int32 ShotsFired = 0;
		int32 EnemyHits = 0;
		int32 FriendlyHits = 0;
		int32 FriendlyBlocked = 0; // Schuesse unterlassen, weil Eigene in der Schussbahn standen (P4-M7)
		int32 VehicleHits = 0;     // Treffer auf gegnerische Fahrzeuge mit Wirkung (P5-M5)
		int32 VehicleHitsNoEffect = 0; // ohne Durchschlag
		int32 VehiclesDestroyed = 0;
		int32 AirStrikeCasualties = 0;	// durch Luft-Boden-Waffen (C-M2)
		int32 StationShots = 0;    // Schuesse aus Waffenstationen
		int32 GrenadesThrown = 0;  // N-M4
		int32 GrenadeCasualties = 0;
		int32 CloseCombats = 0;    // N-M5: aufgeloeste Nahkaempfe (als Angreifer)
		int32 CloseCombatWins = 0;
		int32 Surrenders = 0;      // N-M6: Gegner, die sich ergeben haben
		int32 SecondaryShots = 0;  // E-M6: Schuesse aus Zusatzwaffen (Panzerfaust, Granatpistole, Signal, Leuchtkugel)
		int32 ChargesPlaced = 0;   // E-M6: gelegte Sprengladungen
		int32 SecondaryCasualties = 0;
		int32 FireMissions = 0;    // E-M8: angenommene Feueranforderungen
		int32 IndirectShots = 0;   // E-M8: Schuss aus Moerser bzw. Geschuetz
	};

	// Leuchtkugel bzw. Signalmarke (E-M6)
	struct FMilMarker
	{
		FVector Location = FVector::ZeroVector;
		float SecondsLeft = 0.f;
		float Radius = 0.f;
		FGameplayTag Faction;
	};

	// Handgranate werfen (N-M4): Bestand, Wurfpause, Reichweite; nie mit Eigenen (auch dem Werfer) im Splitterradius
	bool ThrowGrenade(int32 ThrowerIndex, const FVector& Target);
	// Nebelhandgranate (Z-M2): Bestand, Wurfpause; weiter entfernte Ziele so weit wie moeglich in Zielrichtung; keine Feuerdisziplin noetig
	bool ThrowSmoke(int32 ThrowerIndex, const FVector& Target);
	// Zusatzwaffe (E-M6): Auftrag an einen Soldaten - Ziel Fahrzeug (Panzerfaust, Sprengladung) bzw. Ort; false, wenn nicht moeglich
	bool OrderSecondary(int32 UnitIndex, const FVector& Location, FMilVehicleId TargetVehicle);
	// Feueranforderung (E-M8): naechste feuerbereite Steilfeuerwaffe der Fraktion (Moerser eines Soldaten bzw. Geschuetz eines
	// Fahrzeugs) in Reichweite, erreichbar fuer die Anfordernden (Funker oder Rufweite); Rounds <= 0 = Standard der Waffe.
	// Liefert eine Beschreibung des Schuetzen (leer = keiner)
	// Sprengfalle (ENG-M6): Sprengwirkung am Ort (Soldaten, Fahrzeuge im Radius, Bauwerke) mit Effekt; liefert die Ausfaelle
	int32 DetonateAt(const FVector& Location, float BlastDamage, float LethalRadius, float FragRadius, const FGameplayTag& Faction);
	// Mine/Sprengfalle (ENG-M5): Treffer von unten auf ein Fahrzeug ueber das Schadensmodell
	void ApplyMineHit(int32 VehicleIndex, float Damage, float Penetration, const FGameplayTag& LayerFaction)
	{
		ApplyVehicleHit(VehicleIndex, Damage, Penetration, LayerFaction, FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Explosive"), false),
			FVector(0.f, 0.f, 1.f));
	}
	// Gewaehlte Waffe (K-M6): PreferredUnit (Moerserschuetze) bzw. PreferredVehicle (Geschuetz) - nur diese, wenn gueltig
	// FU-M1: bDirect = Anforderung des Spielers aus dem Panel Feuerunterstuetzung - ohne Anfordernde, ohne Ruf-/Funkweite
	FString RequestFireMission(const FGameplayTag& Faction, TConstArrayView<FMilUnitId> Requesters, const FVector& Target, int32 Rounds = 0,
		FMilUnitId PreferredUnit = FMilUnitId(), FMilVehicleId PreferredVehicle = FMilVehicleId(), bool bSmoke = false, bool bDirect = false);
	// FU-M1: Feuer einstellen - beendet den Feuerauftrag der Waffe (Moerserschuetze bzw. alle Stationen des Fahrzeugs); false = keiner lief
	bool CeaseFire(const FGameplayTag& Faction, FMilUnitId Unit, FMilVehicleId Vehicle);
	// Steilfeuerwaffen der Fraktion, die die Anfordernden erreichen (Funker oder Rufweite), mit Bestand (K-M4/K-M6);
	// mit Target nur solche in Reichweite, sortiert wie bei der Vergabe (frei vor beschaeftigt, dann naechste zum Ziel)
	struct FFireSupportOption
	{
		FMilUnitId Unit;			// Moerserschuetze (sonst ungueltig)
		FMilVehicleId Vehicle;		// Geschuetzfahrzeug (sonst ungueltig)
		int32 Station = INDEX_NONE;
		FString Name;				// z. B. "Moerser 60 mm"
		float Distance = 0.f;		// zum Ziel (ohne Ziel: zum ersten Anfordernden)
		bool bBusy = false;			// schon im Feuerauftrag
		int32 Ammo = 0;
		int32 UnitIndex = INDEX_NONE, VehicleIndex = INDEX_NONE; // intern
	};
	void CollectFireSupport(const FGameplayTag& Faction, TConstArrayView<FMilUnitId> Requesters, const FVector* Target, TArray<FFireSupportOption>& OutOptions,
		bool bDirect = false) const;
	// Lage der Feueraufträge (Spieltest 2026-11-13): je Steilfeuerwaffe der Auswahl (Moerserschuetze bzw. Geschuetz, in dem
	// ein ausgewaehlter Soldat sitzt) eine Zeile mit Zustand. Nur Anzeige, rechnet nichts in der Simulation.
	struct FFireSupportStatus
	{
		FString Name;				// Waffe, bei Geschuetzen mit Fahrzeugtyp
		FString State;				// frei, baut auf, wartet, feuert, ausser Reichweite ...
		int32 RoundsFired = 0, RoundsTotal = 0;
		int32 Ammo = 0;
		bool bActive = false;
		bool bSmoke = false;
		FVector Target = FVector::ZeroVector;
		float Distance = 0.f;		// zum Ziel
		// FU-M1 (Panel Feuerunterstuetzung): Waffe, Ort und Reichweite
		FMilUnitId Unit;			// Moerserschuetze (sonst ungueltig)
		FMilVehicleId Vehicle;		// Geschuetzfahrzeug (sonst ungueltig)
		FVector Location = FVector::ZeroVector;
		float MinRange = 0.f, MaxRange = 0.f;
		bool bReady = false;		// handlungsfaehig, mit Bestand
	};
	void GetFireSupportStatus(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> SelectedVehicles, TArray<FFireSupportStatus>& Out) const;
	// K7-3: laufende Feuerauftraege aller Steilfeuerwaffen einer Seite (Anzeige ohne Geschuetz in der Auswahl)
	void GetActiveFireMissions(const FGameplayTag& Faction, TArray<FFireSupportStatus>& Out) const;
	// FU-M1: alle Steilfeuerwaffen einer Seite (Panel Feuerunterstuetzung), unabhaengig von der Auswahl
	void GetAllFireSupport(const FGameplayTag& Faction, TArray<FFireSupportStatus>& Out) const;
	// Letzte Feueranforderung (Anzeige im HUD): Fraktion, Text, Weltzeit
	struct FFireMissionReport { FGameplayTag Faction; FString Text; double Time = -1.0; };
	const FFireMissionReport& GetLastFireMissionReport() const { return LastFireMissionReport; }
	// Passt die Zusatzwaffe zum Ziel (Fahrzeug bzw. Ort) und zur gewuenschten Kategorie (leer = beliebig)?
	static bool SecondaryFits(const UMilWeaponDefinition& Weapon, bool bVehicleTarget, const FGameplayTag& WeaponClass);
	TConstArrayView<FMilMarker> GetFlares() const { return Flares; }
	TConstArrayView<FMilMarker> GetSignalMarkers() const { return SignalMarkers; }
	int32 NumChargesArmed() const { return Charges.Num(); }
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FMilFlareEvent, const FVector& /*Location*/, float /*Radius*/, float /*Seconds*/);
	FMilFlareEvent OnFlare;
	DECLARE_MULTICAST_DELEGATE_TwoParams(FMilSignalEvent, const FVector& /*Location*/, float /*Seconds*/);
	FMilSignalEvent OnSignal;
	// Nahkampf (N-M5): Soldat stuermt auf den Gegner ein (MaxDistance: Befehl bis ChargeDistance, automatisch TriggerDistance)
	bool StartCloseCombat(int32 AttackerIndex, FMilUnitId Target, float MaxDistance);
	// Nahkampf zwischen zwei Soldaten aufloesen (N-M5; H-M3 Haeuserkampf): Staerken, Ueberzahl, Folgen (Ausfall, Gefangennahme, Wunden)
	int32 ResolveCloseCombat(int32 AttackerIndex, int32 DefenderIndex, int32 Attackers, bool bFlank, float DefenderFactor = 1.f);
	// Einbruch (N-M7): diese Einheiten werfen Handgranaten auf Gegner in Deckung und gehen auf kurze Distanz in den Nahkampf
	void SetCloseAssault(TConstArrayView<FMilUnitId> Units, bool bEnabled);
	// Je Einheitenindex: 1 = im Nahkampf-Ansturm (folgt nicht der Formation, keine Abstandshaltung)
	TConstArrayView<uint8> GetCloseCombatMask() const { return CloseCombatMask; }
	int32 NumGrenadesInFlight() const { return Grenades.Num(); }
	// Flugbahn der Handgranaten im Flug (Darstellung/Tests)
	void GetGrenadePositions(TArray<FVector>& Out) const { Out.Reset(); for (const FMilGrenade& G : Grenades) { Out.Add(G.Shell.Position); } }
	// Explosion (E-M4: Effekt in der Darstellung): Ort, Wirkungsradius
	DECLARE_MULTICAST_DELEGATE_TwoParams(FMilExplosionEvent, const FVector& /*Location*/, float /*Radius*/);
	FMilExplosionEvent OnExplosion;
	// Abschuss eines berechneten Geschosses (Moerser, Geschuetz, Zusatzwaffen): Muendung, Zielpunkt (Debug-Anzeige)
	DECLARE_MULTICAST_DELEGATE_TwoParams(FMilShellLaunchEvent, const FVector& /*Muzzle*/, const FVector& /*Aim*/);
	FMilShellLaunchEvent OnShellLaunched;
	// Kapitel FX (FX-M2/M3): Schuesse und Einschlaege des Schritts fuer die Darstellung. Nur gesammelt, wenn jemand
	// zuhoert (das Effektsystem); einmal am Ende jedes Schritts gesendet.
	enum class EFxHit : uint8 { None, World, Unit, Vehicle };
	struct FFxShot
	{
		FVector From = FVector::ZeroVector;		// Muendung (bMuzzle) bzw. Abschussort
		FVector To = FVector::ZeroVector;		// Ende der Bahn (Einschlag bzw. Zielpunkt eines fliegenden Geschosses)
		FVector Velocity = FVector::ZeroVector;	// Geschossgeschwindigkeit (Leuchtspur)
		FGameplayTag WeaponClass;
		EFxHit Hit = EFxHit::None;
		bool bMuzzle = true;	// Abschuss: Muendungsfeuer und Leuchtspur
		bool bImpact = true;	// Einschlag am Ende
		FMilUnitId Shooter;		// Schuetze zu Fuss (Kapitel AN: Muendungsfeuer an der Waffe der Figur); Bordwaffen: ungueltig
	};
	DECLARE_MULTICAST_DELEGATE_OneParam(FMilFxShotsEvent, TConstArrayView<FFxShot> /*Shots*/);
	// Kapitel AN: Handgranate geworfen (Darstellung: Wurfbewegung)
	DECLARE_MULTICAST_DELEGATE_OneParam(FMilGrenadeThrownEvent, FMilUnitId /*Thrower*/);
	FMilGrenadeThrownEvent OnGrenadeThrown;
	FMilFxShotsEvent OnFxShots;

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Grid: Raumraster ueber Einheitenindizes (Stand letzter Schritt; nur Vorauswahl, exakte Tests mit aktuellen Daten)
	// GridGroups (optional, je Einheitenindex): Gruppe im Raster (Fraktion) -> Zielsuche fragt nur fremde Gruppen ab
	void SimulateStep(float StepSeconds, const FMilSpatialGrid& Grid, TConstArrayView<uint8> GridGroups = {});

	// Debug-Leuchtspuren (CVar MilSim.Debug.ShowShots), einmal pro Frame
	void DrawDebug() const;

	FFactionStats GetFactionStats(const FGameplayTag& Faction) const;
	int32 NumProjectilesInFlight() const { return Projectiles.Num(); }

	// Lenkflugkoerper (A-M4)
	struct FGuidedMissile
	{
		FVector Location = FVector::ZeroVector;
		FVector Aim = FVector::ZeroVector;
		FMilVehicleId TargetVehicle;
		FMilUnitId Shooter;
		FMilVehicleId ShooterVehicle;
		FGameplayTag Faction;
		FGameplayTag WeaponClass;
		float Speed = 20000.f;
		float Damage = 0.f;
		float Penetration = 0.f;
		float Remaining = 0.f;		// hoechstens noch so weit
		bool bGuided = true;
		bool bFireAndForget = false;
		bool bDecoyChecked = false;	// Taeuschkoerper (C-M1): einmal je Flugkoerper
		int32 Seed = 0;
	};
	int32 NumGuidedInFlight() const { return Missiles.Num(); }
	TConstArrayView<FGuidedMissile> GetGuidedMissiles() const { return Missiles; }
	int32 NumGuidanceLost() const { return GuidanceLost; }
	int32 NumDecoyedMissiles() const { return DecoyedMissiles; }	// durch Taeuschkoerper abgelenkt (C-M1)
	int32 NumInterceptedMissiles() const { return InterceptedMissiles; }	// von der Nahbereichsabwehr abgeschossen (B-M5)
	// Artillerieortung (A-M7): Abschuesse von Steilfeuerwaffen im letzten Schritt
	struct FIndirectLaunch { FVector Muzzle = FVector::ZeroVector; FGameplayTag Faction; FMilUnitId Shooter; FMilVehicleId ShooterVehicle; };
	TConstArrayView<FIndirectLaunch> GetRecentLaunches() const { return RecentLaunches; }

private:
	struct FShotTrace
	{
		FVector Start = FVector::ZeroVector;
		FVector End = FVector::ZeroVector;
		bool bHitUnit = false;
		double Time = 0.0;
	};

	void PrepareStepData();
	void UpdateTargets(float StepSeconds, const FMilSpatialGrid& Grid);
	void FireWeapons(const FMilSpatialGrid& Grid);
	void ResolveShot(int32 Shooter, const FVector& Aim, const FMilSpatialGrid& Grid);
	// Schuss mit fertiger Streuung abgeben: Sofortstrahl oder Geschoss (Einheiten und Fahrzeuge)
	void FireRound(const FVector& Muzzle, const FVector& Direction, float Distance, const FMilWeaponStats& Weapon, float Damage, float Penetration,
		int32 ShooterIndex, FMilVehicleId ShooterVehicle, const FGameplayTag& Faction, const FMilSpatialGrid& Grid);
	// Waffenstationen der Fahrzeuge (P5-M5): Bediener, Ziel, Schwenken, Feuer
	void UpdateStations(float StepSeconds, const FMilSpatialGrid& Grid);
public:
	// Luft-Boden-Waffen (C-M2): eine Reihe bzw. Salve loesen; liefert die Zahl der geloesten Waffen
	int32 ReleaseAirMunition(const struct FMilAirRelease& Release);
	int32 NumAirMunitionsInFlight() const { return AirMunitions.Num(); }

	// Treffer auf ein Fahrzeug (Index im Fahrzeugspeicher); auch fuer Luft-Boden-Waffen und Tests
	void ApplyVehicleHit(int32 VehicleIndex, float Damage, float Penetration, const FGameplayTag& ShooterFaction,
		const FGameplayTag& WeaponClass = FGameplayTag(), const FVector& ShotDirection = FVector::ZeroVector);
private:
	// Naechstes Fahrzeug entlang eines Strahls (INDEX_NONE, wenn keins vor MaxDistance)
	int32 TraceVehicles(const FVector& Origin, const FVector& Direction, float MaxDistance, FMilVehicleId Exclude, float& OutDistance) const;
	FVector GetVehicleAimPoint(int32 VehicleIndex) const;
	// Vorhalt (KA-M8/C2): Zielpunkt eines fahrenden bzw. fliegenden Fahrzeugs dort, wo es beim Einschlag steht.
	// `ProjectileSpeed` ist die Geschossgeschwindigkeit der Waffe (0 = kein Vorhalt, wie bisher).
	FVector GetVehicleLeadPoint(int32 VehicleIndex, const FVector& Muzzle, float ProjectileSpeed) const;
	// Flugabwehr (A-M12): Kann die Waffe das Fahrzeug als Luftziel ueberhaupt bekaempfen (Hoehenstufe) und wird es auf
	// dieser Entfernung erkannt (Hoehenstufe und Zielgroesse)? Fahrzeuge am Boden gehen unveraendert durch.
	bool CanEngageAirTarget(int32 VehicleIndex, EMilAirReach Reach, float Distance, float SightRange) const;
	// Streuungsaufschlag gegen kleine Luftziele (A-M12); 1 gegen Bodenziele
	float AirTargetDispersion(FMilVehicleId Target, bool bSmallTargetCapable) const;
	void StepProjectiles(float StepSeconds, const FMilSpatialGrid& Grid);
	// Lenkflugkoerper (A-M4)
	bool LaunchGuided(const FVector& Muzzle, const FMilWeaponStats& Weapon, float Damage, float Penetration, int32 ShooterIndex, FMilVehicleId ShooterVehicle,
		FMilVehicleId Target, const FGameplayTag& Faction);
	void StepGuided(float StepSeconds);
	TArray<FGuidedMissile> Missiles;
	int32 GuidanceLost = 0;
	int32 DecoyedMissiles = 0;
	int32 InterceptedMissiles = 0;	// B-M5: von der Nahbereichsabwehr abgeschossen
	TArray<FIndirectLaunch> RecentLaunches;
	// Einheit entlang eines Strahls treffen; liefert true bei Einheitentreffer
	bool TraceAndHit(const FVector& Origin, const FVector& Direction, float MaxDistance, int32 ExcludeIndex,
		const FGameplayTag& ShooterFaction, float Damage, const FMilSpatialGrid& Grid, FVector& OutEnd, float& OutBlockedAt,
		float Penetration = 5.f, FMilVehicleId ExcludeVehicle = FMilVehicleId(), const FGameplayTag& WeaponClass = FGameplayTag());
public:
	// Sichtlinie gegen die Welt (Gelaende, Bauwerke); Rauch (Z-M2) sperrt sie zusaetzlich, ausser bSmokeBlocks = false
	// (Splitterdeckung). Oeffentlich fuer Abnahmen (W-M2: Hinterhang verdeckt).
	bool HasLineOfSight(const FVector& From, const FVector& To, bool bSmokeBlocks = true) const;
private:
	float TraceWorld(const FVector& From, const FVector& Direction, float MaxDistance) const;
	// Teildeckung (KA-M3): freier Koerperanteil der Einheit gegen einen Schuss von Origin (1 = voller Koerper)
	float ExposureOf(int32 Index, const FVector& Origin) const;
	// Zielpunkt auf einer Einheit: Mitte des freien Koerperanteils - wer hinter einer Fensterbruestung steht,
	// wird nicht auf Bauchhoehe beschossen, sondern dort, wo er zu sehen ist
	FVector GetUnitAimPoint(int32 Index, const FVector& Origin) const;
	// S-M2: freie Strecke bis zum ersten echten Hindernis; Fenster und Tueren laesst der Strahl hinter sich
	float TraceThroughOpenings(const FVector& From, const FVector& To, struct FCollisionQueryParams& Params) const;
	void AddTrace(const FVector& Start, const FVector& End, bool bHitUnit);

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilSimLODSubsystem> SimLODSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilPerceptionSubsystem> PerceptionSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilCoverSubsystem> CoverSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilWorldSubsystem> WorldSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilEngineeringSubsystem> EngineeringSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilSmokeSubsystem> SmokeSubsystem;

	TArray<FMilProjectile> Projectiles;
	TArray<FShotTrace> Traces;
	TArray<FFxShot> FxShots;
	EFxHit LastFxHit = EFxHit::None;	// Ergebnis des letzten TraceAndHit fuer die Darstellung
	TMap<FGameplayTag, FFactionStats> Stats;

	// Je Schritt aufbereitete Daten (Index = Einheitenindex)
	TArray<FVector> Bases;
	TArray<float> Radii;
	TArray<float> Heights;
	// Grundlast 2: Sichtbarkeit der Haltung je Schritt einmal nachgeschlagen (FindModifiers sucht in Stats.Postures je Einheit)
	TArray<float> PostureVisibility;
	// Im Kampfschritt koennen Einheiten hinzukommen (aussteigende Besatzung): deren Index liegt hinter dem Feld
	float PostureVisibilityOf(int32 Index) const;
	// Kapitel AU: Handwerkspunkte fuer einen Schuss bzw. Treffer
	void AddCraftForShot(int32 UnitIndex, bool bHit);
	// Teildeckung (KA-M3): Deckungspunkt je Einheit, die an einer Deckung angekommen ist (Schutzrichtung,
	// freier Anteil, Schussfeld), dazu ein Arbeitsfeld fuer die Trefferrechnung (Vorgabe 1 = voller Koerper)
	TArray<FMilCoverPoint> CoverShields;
	TArray<uint8> HasCoverShield;
	mutable TArray<float> ExposureScratch;
	TMap<FMilOrgId, FMilUnitId> FocusTargets;
	TArray<int32> QueryScratch;
	// Feuerdisziplin (Formationskapitel): nach "eigene Leute in der Schusslinie" erst nach FriendlyBlockSteps erneut pruefen
	// (tief gegliederte Formationen wie die Schuetzenreihe pruefen sonst jeden Schritt), Zaehler je Einheitenindex
	TArray<uint8> FriendlyBlockSteps;
	static constexpr uint8 FriendlyBlockRecheckSteps = 10;
	// Fahrzeuge (P5-M9): Raumraster ueber Fahrzeugindizes (je Schritt), groesste halbe Diagonale als Rand
	FMilSpatialGrid VehicleGrid = FMilSpatialGrid(5000.f);
	TArray<FVector> VehiclePositions;
	mutable TArray<int32> VehicleQueryScratch;
	float MaxVehicleHalfDiagonal = 0.f;
	int32 LineOfSightBudget = 0;
	TConstArrayView<uint8> CurrentGridGroups;
	const FMilSpatialGrid* UnitGridForBlast = nullptr;	// Raster des laufenden Schritts (Sprengwirkung)

	// Zaehler fuer die Messstatistik (je Schritt zurueckgesetzt)
	mutable int32 NumLineOfSightTraces = 0;
	mutable int32 NumShotTraces = 0;
	int32 NumTargetSearches = 0;
	int32 NumTargetSearchesDeferred = 0;

	// Parameter (Phase 2 fest; spaeter in Einstellungen/Daten)
	float SearchInterval = 0.5f;
	// P3-M6: 128 -> 512 (mit 5 000 Soldaten wurden ~230 faellige Suchen je Schritt verschoben; Traces kosten ~2 us)
	int32 MaxLineOfSightTracesPerStep = 512;
	int32 MaxCandidatesPerSearch = 8;
	// Kapitel Leistung (L-M2): so viele Suchen in Folge nur das bisherige Ziel bestaetigen, dann vollstaendig
	static constexpr uint8 MaxRetainedSearches = 2;
	float MovingDispersionFactor = 2.f;

	// Feuerarten (T-M2)
	float CurrentStepSeconds = 0.05f;

	// Handgranaten (N-M4) und Nahkampf (N-M5)
	struct FMilGrenade
	{
		FVector Target = FVector::ZeroVector;	// Explosionsort (nach dem Aufschlag)
		float SecondsLeft = 0.f;				// hoechstens so lange im Flug
		FMilUnitId Thrower;
		FGameplayTag Faction;
		MilSim::Shell::FState Shell;			// Flugbahn (E-M3)
		const UMilWeaponDefinition* Weapon = nullptr;	// Zusatzwaffe (E-M6); nullptr = Handgranate
		int32 HitVehicle = INDEX_NONE;			// Volltreffer auf ein Fahrzeug (Index)
		FMilVehicleId ShooterVehicle;			// abgefeuert von diesem Fahrzeug (Geschuetz): nicht treffbar
		float TraceCeilingZ = TNumericLimits<float>::Max();	// darueber keine Strahltests (E-M10, hoch fliegende Granaten)
		bool bSmoke = false;					// Z-M2: Nebelhandgranate bzw. Nebelgeschoss
	};
	// Gelegte Sprengladung (E-M6): folgt dem Fahrzeug, an dem sie liegt
	struct FMilCharge
	{
		FVector Location = FVector::ZeroVector;
		FMilVehicleId Vehicle;
		float FuseLeft = 0.f;
		FMilUnitId Placer;
		FGameplayTag Faction;
		const UMilWeaponDefinition* Weapon = nullptr;
	};
	TArray<FMilCharge> Charges;
	FFireMissionReport LastFireMissionReport;
	TArray<FMilMarker> Flares;
	TArray<FMilMarker> SignalMarkers;
	int32 SecondaryStepCounter = 0;
	static constexpr int32 SecondaryAutoInterval = 10;	// selbststaendige Zielpruefung je Soldat alle 0,5 s
	static constexpr int32 FlareRevealInterval = 10;		// Leuchtkugel meldet Gegner alle 0,5 s
	void UpdateSecondary(float StepSeconds, const FMilSpatialGrid& Grid);
	bool FindAutoSecondaryTarget(int32 UnitIndex, const FMilSpatialGrid& Grid, FVector& OutLocation, FMilVehicleId& OutVehicle);
	bool FireSecondary(int32 UnitIndex);
	FString RequestFireMissionInternal(const FGameplayTag& Faction, TConstArrayView<FMilUnitId> Requesters, const FVector& Target, int32 Rounds,
		FMilUnitId PreferredUnit, FMilVehicleId PreferredVehicle, bool bSmoke, bool bDirect);
	// Geschoss einer Waffe abfeuern (Streuung DispersionScale x Waffe x Entfernung); false = ausser Reichweite
	bool LaunchShell(const FVector& Muzzle, FVector Aim, const UMilWeaponDefinition& Weapon, float DispersionScale, int32& InOutSeed,
		FMilUnitId Shooter, const FGameplayTag& Faction, FMilVehicleId ShooterVehicle = FMilVehicleId(), bool bSmoke = false);
	// Steilfeuer (E-M8): Moerser eines Soldaten bzw. Geschuetz; Streuungsfaktor fuer den naechsten Schuss
	void UpdateMortar(int32 UnitIndex, float StepSeconds);
	float MissionDispersion(const FMilFireMission& Mission, const FMilSecondaryWeaponParams& P, const FGameplayTag& Faction) const;
	// Batteriesalve (KA-M8): Indizes der Rohre, die den Auftrag mit uebernehmen - das gewaehlte Rohr und die
	// freien Rohre im selben Elternverband (Geschwistertrupps). Reihenfolge wie in `Candidates`.
	TArray<int32> CollectBattery(TConstArrayView<FFireSupportOption> Candidates, int32 LeadIndex) const;
	bool HasMortarCrew(int32 UnitIndex, const FMilSecondaryWeaponParams& P) const;
	void ExplodeSecondary(const FMilGrenade& Shell, const FMilSpatialGrid& Grid);
	void DetonateCharge(const FMilCharge& Charge, const FMilSpatialGrid& Grid);
	// Sprengwirkung auf Soldaten (und Fahrzeuge, wenn VehicleClass gesetzt); Gegner ausgeschaltet bzw. Getroffene
	int32 ApplyBlast(const FVector& Location, const FMilGrenadeParams& Params, const FGameplayTag& Faction, const FGameplayTag& VehicleClass,
		int32 SkipVehicle, int32* OutDamaged = nullptr);
	bool HasFriendlyNear(const FGameplayTag& Faction, const FVector& Location, float Radius, int32 IgnoreIndex) const;
	// Direkte Bewegung (Nahkampf-Ansturm, Sprengladung): bis Reach an Target heran; true = angekommen
	bool MoveDirect(int32 UnitIndex, const FVector& Target, float Reach, float StepSeconds);
	// Luft-Boden-Waffe im Flug (C-M2)
	struct FMilAirWeapon
	{
		const class UMilAirMunitionDefinition* Munition = nullptr;
		FVector Location = FVector::ZeroVector;
		FVector Target = FVector::ZeroVector;
		FMilVehicleId TargetVehicle;
		FMilUnitId Shooter;
		FGameplayTag Faction;
		float SecondsLeft = 0.f;
		float TotalSeconds = 1.f;
		float Progress = 0.f;
		int32 Seed = 0;
	};
	TArray<FMilAirWeapon> AirMunitions;
	void StepAirMunitions(float StepSeconds, const FMilSpatialGrid& Grid);
	void ExplodeAirMunition(const FMilAirWeapon& Weapon, const FMilSpatialGrid& Grid);

	TArray<FMilGrenade> Grenades;
	TArray<uint8> CloseCombatMask;
	TArray<uint8> CloseAssaultMask;
	void StepGrenades(float StepSeconds, const FMilSpatialGrid& Grid);
	void Explode(const FMilGrenade& Grenade, const FMilSpatialGrid& Grid);
	void UpdateCloseCombat(float StepSeconds);
	void UpdateCloseAssault(const FMilSpatialGrid& Grid);
	// Schaden nach Trefferzone und Koerperschutz (E-M2); wuerfelt mit dem Zufall des Getroffenen
	float ProtectDamage(int32 VictimIndex, float Damage, float Penetration, bool bFragment);
public:
	// Niederhalten auf einen Ort: Abstand der Schuesse je Soldat; Bereich um ein Ziel ohne Sicht
	static constexpr float SuppressAreaInterval = 2.5f;
	static constexpr float SuppressAreaRadius = 800.f;
	// Unterdruecken: Dauer und Kadenz (Abklingzeit x Faktor)
	static constexpr float NeutralizeSeconds = 8.f;
	static constexpr float NeutralizeCadenceFactor = 0.5f;
private:
	float WoundedDispersionFactor = 1.5f;
	float DownedBodyHeight = 40.f;
};
