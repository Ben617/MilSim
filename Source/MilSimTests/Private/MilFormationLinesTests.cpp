#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "MilFormationLayout.h"
#include "MilOrganizationModel.h"

#if WITH_DEV_AUTOMATION_TESTS

// Aufstellung in zwei Linien (Vorgabe des Benutzers 2026-11-09):
//   Kompanie:  1. -> 2. -> 3. -> 4. Zug vorn, der 5. dahinter
//   Bataillon: 2. -> 3. -> 4. -> 5. Kompanie vorn, die 1. dahinter
//   Brigade:   Kampftruppen vorn, alle anderen in der zweiten Linie
// und in jeder Aufstellung bleiben die Zuege/Einheiten zusammen.
//
// Geprueft wird die Rechnung im Kern, ohne Welt: ein Modell mit Verbaenden, die Regel, die Lage jedes Soldaten.

namespace MilLinesTest
{
	using namespace MilSim::Formation;

	FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	struct FWorld
	{
		FMilOrganizationModel Model;
		uint32 NextUnit = 1;
		TMap<FMilOrgId, FString> Names;

		// Verband mit Soldaten direkt darin (erster = Fuehrer)
		FMilOrgId Add(const TCHAR* Name, const TCHAR* Echelon, FMilOrgId Parent, int32 Soldiers, const TCHAR* Branch = nullptr)
		{
			FMilOrgId Id;
			Model.AddOrg(Name, Tag(Echelon), Parent, Id);
			if (Branch)
			{
				Model.SetTemplateInfo(Id, Tag(Branch), Name);
			}
			for (int32 k = 0; k < Soldiers; ++k)
			{
				const FMilUnitId Unit(NextUnit++);
				Model.AssignUnit(Unit, Id);
				if (k == 0)
				{
					Model.SetCommander(Id, Unit);
				}
			}
			Names.Add(Id, Name);
			return Id;
		}
	};

	struct FBlock
	{
		FBox2D Box = FBox2D(ForceInit);
		FVector2D Mean = FVector2D::ZeroVector;
		int32 Count = 0;
	};

	// Aufstellung des Verbandes mit der Regel seiner Ebene; liefert je Unterverband dessen Block
	TMap<FMilOrgId, FBlock> Deploy(const FWorld& W, FMilOrgId Root, const FMilSubunitLineRule& Rule, const FGameplayTagContainer& Combat, bool bInheritBranch = false)
	{
		auto All = [](FMilUnitId) { return true; };
		const FOrgFormation Formation = ComputeOrgFormation(W.Model, Root,
			[&W, Root, &Rule, &Combat, &All, bInheritBranch](FMilOrgId Org)
			{
				FMilFormationParams Params;
				Params.Shape = EMilFormationShape::Line;
				if (Org == Root)
				{
					Params.Spacing = 2000.f;
					Params.DepthSpacing = 500.f;
					Params.bOrderedSubunits = true;
					ComputeRearSubunits(W.Model, Org, Rule, Combat, All, Params.RearSubunits, bInheritBranch);
					Params.bLeaderSubunitRear = true;
				}
				else
				{
					Params.Spacing = 300.f;
				}
				return Params;
			}, All);

		TMap<FMilOrgId, FBlock> Blocks;
		for (const TPair<FMilUnitId, FVector2D>& Pair : Formation.UnitOffsets)
		{
			FBlock& Block = Blocks.FindOrAdd(W.Model.GetOrgOfUnit(Pair.Key));
			Block.Box += Pair.Value;
			Block.Mean += Pair.Value;
			++Block.Count;
		}
		for (TPair<FMilOrgId, FBlock>& Pair : Blocks)
		{
			Pair.Value.Mean /= FMath::Max(1, Pair.Value.Count);
		}
		return Blocks;
	}

	// Zusammenhalt: kein Block ragt in einen anderen. Das ist die Forderung "die Zuege bleiben zusammen" als Zahl.
	int32 CountOverlaps(const TMap<FMilOrgId, FBlock>& Blocks)
	{
		int32 Overlaps = 0;
		for (const TPair<FMilOrgId, FBlock>& A : Blocks)
		{
			for (const TPair<FMilOrgId, FBlock>& B : Blocks)
			{
				Overlaps += A.Key.Value < B.Key.Value && A.Value.Box.Intersect(B.Value.Box) ? 1 : 0;
			}
		}
		return Overlaps;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationTwoLinesTest, "MilSim.Core.Formation.TwoLines",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationTwoLinesTest::RunTest(const FString& Parameters)
{
	using namespace MilLinesTest;
	FGameplayTagContainer Combat;
	Combat.AddTag(Tag(TEXT("MilSim.Branch.Infantry")));
	Combat.AddTag(Tag(TEXT("MilSim.Branch.Mechanized")));
	Combat.AddTag(Tag(TEXT("MilSim.Branch.Armor")));

	// --- 0. Die Regel fuer sich -------------------------------------------------------------------
	{
		const FGameplayTag Inf = Tag(TEXT("MilSim.Branch.Infantry"));
		const FGameplayTag Log = Tag(TEXT("MilSim.Branch.Logistics"));
		TArray<bool> Rear;
		FMilSubunitLineRule Company;
		Company.MaxFront = 4;
		SelectRearSubunits(Company, { Inf, Inf, Inf }, Combat, Rear);
		TestFalse(TEXT("drei Zuege: keiner hinten"), Rear.Contains(true));
		SelectRearSubunits(Company, { Inf, Inf, Inf, Inf, Inf, Inf }, Combat, Rear);
		TestTrue(TEXT("sechs Zuege: der 5. und 6. hinten"), !Rear[3] && Rear[4] && Rear[5]);

		FMilSubunitLineRule Brigade;
		Brigade.bRearNonCombat = true;
		SelectRearSubunits(Brigade, { Log, Log }, Combat, Rear);
		TestFalse(TEXT("nur Unterstuetzung: keine leere vordere Linie, alle vorn"), Rear.Contains(true));
	}

	// --- 1. Kompanie: 1. bis 4. Zug vorn in Reihenfolge, der 5. dahinter ---------------------------
	{
		FWorld W;
		const FMilOrgId Kp = W.Add(TEXT("Kp"), TEXT("MilSim.Echelon.Company"), FMilOrgId(), 0);
		const FMilOrgId Trp = W.Add(TEXT("KpTrp"), TEXT("MilSim.Echelon.Fireteam"), Kp, 3);
		FMilOrgId Zg[5];
		for (int32 k = 0; k < 5; ++k)
		{
			Zg[k] = W.Add(*FString::Printf(TEXT("%d. Zg"), k + 1), TEXT("MilSim.Echelon.Platoon"), Kp, 8, TEXT("MilSim.Branch.Infantry"));
		}
		FMilSubunitLineRule Rule;
		Rule.MaxFront = 4;
		const TMap<FMilOrgId, FBlock> B = Deploy(W, Kp, Rule, Combat);
		if (TestEqual(TEXT("Kompanie: sechs Bloecke (Trupp und fuenf Zuege)"), B.Num(), 6))
		{
			for (int32 k = 1; k < 4; ++k)
			{
				TestEqual(*FString::Printf(TEXT("%d. Zug auf der Linie des 1."), k + 1), (float)B[Zg[k]].Mean.X, (float)B[Zg[0]].Mean.X, 1.f);
				TestTrue(*FString::Printf(TEXT("%d. Zug rechts vom %d."), k + 1, k), B[Zg[k]].Box.Min.Y > B[Zg[k - 1]].Box.Max.Y);
			}
			TestTrue(TEXT("5. Zug hinter der vorderen Linie"), B[Zg[4]].Box.Max.X < B[Zg[0]].Box.Min.X);
			TestTrue(TEXT("Kompanietrupp hinter der vorderen Linie"), B[Trp].Box.Max.X < B[Zg[0]].Box.Min.X);
			TestEqual(TEXT("Kompanie: kein Block ragt in einen anderen"), CountOverlaps(B), 0);
			for (int32 k = 0; k < 5; ++k)
			{
				TestEqual(*FString::Printf(TEXT("%d. Zug vollzaehlig in seinem Block"), k + 1), B[Zg[k]].Count, 8);
			}
			AddInfo(FString::Printf(TEXT("Kompanie: vordere Linie %.0f m breit, 5. Zug %.0f m dahinter"),
				(B[Zg[3]].Box.Max.Y - B[Zg[0]].Box.Min.Y) / 100.f, (B[Zg[0]].Mean.X - B[Zg[4]].Mean.X) / 100.f));
		}

		// Mit nur drei Zuegen stehen alle vorn; nur der Kompanietrupp steht dahinter
		FWorld W3;
		const FMilOrgId Kp3 = W3.Add(TEXT("Kp"), TEXT("MilSim.Echelon.Company"), FMilOrgId(), 0);
		const FMilOrgId Trp3 = W3.Add(TEXT("KpTrp"), TEXT("MilSim.Echelon.Fireteam"), Kp3, 3);
		FMilOrgId Zg3[3];
		for (int32 k = 0; k < 3; ++k)
		{
			Zg3[k] = W3.Add(TEXT("Zg"), TEXT("MilSim.Echelon.Platoon"), Kp3, 8, TEXT("MilSim.Branch.Infantry"));
		}
		const TMap<FMilOrgId, FBlock> B3 = Deploy(W3, Kp3, Rule, Combat);
		TestTrue(TEXT("drei Zuege: alle auf einer Linie"), FMath::IsNearlyEqual(B3[Zg3[0]].Mean.X, B3[Zg3[2]].Mean.X, 1.0));
		TestTrue(TEXT("drei Zuege: Kompanietrupp dahinter"), B3[Trp3].Box.Max.X < B3[Zg3[0]].Box.Min.X);
		TestEqual(TEXT("drei Zuege: keine Ueberlappung"), CountOverlaps(B3), 0);
	}

	// --- 2. Bataillon: 2. bis 5. Kompanie vorn, die 1. dahinter -----------------------------------
	{
		FWorld W;
		const FMilOrgId Btl = W.Add(TEXT("Btl"), TEXT("MilSim.Echelon.Battalion"), FMilOrgId(), 0);
		const FMilOrgId Staff = W.Add(TEXT("BtlFue"), TEXT("MilSim.Echelon.Fireteam"), Btl, 3);
		FMilOrgId Kp[5];
		for (int32 k = 0; k < 5; ++k)
		{
			Kp[k] = W.Add(*FString::Printf(TEXT("%d. Kp"), k + 1), TEXT("MilSim.Echelon.Company"), Btl, 10,
				k == 0 ? TEXT("MilSim.Branch.Command") : TEXT("MilSim.Branch.Infantry"));
		}
		FMilSubunitLineRule Rule;
		Rule.RearFirst = 1;
		const TMap<FMilOrgId, FBlock> B = Deploy(W, Btl, Rule, Combat);
		if (TestEqual(TEXT("Bataillon: sechs Bloecke"), B.Num(), 6))
		{
			for (int32 k = 2; k < 5; ++k)
			{
				TestEqual(*FString::Printf(TEXT("%d. Kp auf der Linie der 2."), k + 1), (float)B[Kp[k]].Mean.X, (float)B[Kp[1]].Mean.X, 1.f);
				TestTrue(*FString::Printf(TEXT("%d. Kp rechts von der %d."), k + 1, k), B[Kp[k]].Box.Min.Y > B[Kp[k - 1]].Box.Max.Y);
			}
			TestTrue(TEXT("1. Kp hinter der vorderen Linie"), B[Kp[0]].Box.Max.X < B[Kp[1]].Box.Min.X);
			TestTrue(TEXT("Bataillonsfuehrung hinter der vorderen Linie"), B[Staff].Box.Max.X < B[Kp[1]].Box.Min.X);
			TestEqual(TEXT("Bataillon: kein Block ragt in einen anderen"), CountOverlaps(B), 0);
		}
	}

	// --- 3. Brigade: Kampftruppen vorn, alle anderen zweite Linie ---------------------------------
	{
		FWorld W;
		const FMilOrgId Brig = W.Add(TEXT("Brig"), TEXT("MilSim.Echelon.Brigade"), FMilOrgId(), 0);
		const FMilOrgId Staff = W.Add(TEXT("StabsKp"), TEXT("MilSim.Echelon.Company"), Brig, 6, TEXT("MilSim.Branch.Command"));
		// absichtlich gemischt gereiht: die Gattung entscheidet, nicht die Stelle in der Liste
		const FMilOrgId Gren1 = W.Add(TEXT("PzGrenBtl 1"), TEXT("MilSim.Echelon.Battalion"), Brig, 12, TEXT("MilSim.Branch.Mechanized"));
		const FMilOrgId Recon = W.Add(TEXT("AufklKp"), TEXT("MilSim.Echelon.Company"), Brig, 8, TEXT("MilSim.Branch.Recon"));
		const FMilOrgId Gren2 = W.Add(TEXT("PzGrenBtl 2"), TEXT("MilSim.Echelon.Battalion"), Brig, 12, TEXT("MilSim.Branch.Mechanized"));
		const FMilOrgId Arty = W.Add(TEXT("ArtBtl"), TEXT("MilSim.Echelon.Battalion"), Brig, 10, TEXT("MilSim.Branch.Artillery"));
		const FMilOrgId Tank = W.Add(TEXT("PzBtl"), TEXT("MilSim.Echelon.Battalion"), Brig, 12, TEXT("MilSim.Branch.Armor"));
		const FMilOrgId Supply = W.Add(TEXT("VersBtl"), TEXT("MilSim.Echelon.Battalion"), Brig, 10, TEXT("MilSim.Branch.Logistics"));
		FMilSubunitLineRule Rule;
		Rule.bRearNonCombat = true;
		const TMap<FMilOrgId, FBlock> B = Deploy(W, Brig, Rule, Combat);
		if (TestEqual(TEXT("Brigade: sieben Bloecke"), B.Num(), 7))
		{
			const double FrontBack = FMath::Min3(B[Gren1].Box.Min.X, B[Gren2].Box.Min.X, B[Tank].Box.Min.X);
			TestTrue(TEXT("Kampftruppen auf einer Linie"), FMath::IsNearlyEqual(B[Gren1].Mean.X, B[Gren2].Mean.X, 1.0)
				&& FMath::IsNearlyEqual(B[Gren1].Mean.X, B[Tank].Mean.X, 1.0));
			TestTrue(TEXT("Kampftruppen in ihrer Reihenfolge"), B[Gren1].Box.Max.Y < B[Gren2].Box.Min.Y && B[Gren2].Box.Max.Y < B[Tank].Box.Min.Y);
			for (const FMilOrgId Other : { Staff, Recon, Arty, Supply })
			{
				TestTrue(*FString::Printf(TEXT("%s in der zweiten Linie"), *W.Names[Other]), B[Other].Box.Max.X < FrontBack);
			}
			TestTrue(TEXT("zweite Linie ist EINE Linie"), FMath::IsNearlyEqual(B[Recon].Mean.X, B[Supply].Mean.X, 1.0));
			TestEqual(TEXT("Brigade: kein Block ragt in einen anderen"), CountOverlaps(B), 0);
		}
	}

	// --- 4. Ohne Regel bleibt es bei einer Linie (keine Ebene wird ungefragt umgestellt) ----------
	{
		FWorld W;
		const FMilOrgId Zg = W.Add(TEXT("Zg"), TEXT("MilSim.Echelon.Platoon"), FMilOrgId(), 0);
		const FMilOrgId Trp = W.Add(TEXT("ZgTrp"), TEXT("MilSim.Echelon.Fireteam"), Zg, 2);
		FMilOrgId Grp[3];
		for (int32 k = 0; k < 3; ++k)
		{
			Grp[k] = W.Add(TEXT("Grp"), TEXT("MilSim.Echelon.Squad"), Zg, 6, TEXT("MilSim.Branch.Infantry"));
		}
		auto All = [](FMilUnitId) { return true; };
		const FOrgFormation Formation = ComputeOrgFormation(W.Model, Zg, [Zg](FMilOrgId Org)
		{
			FMilFormationParams Params;
			Params.Shape = EMilFormationShape::Line;
			Params.Spacing = Org == Zg ? 2000.f : 300.f;
			Params.bOrderedSubunits = Org == Zg;
			return Params;
		}, All);
		double MinX = TNumericLimits<double>::Max(), MaxX = -TNumericLimits<double>::Max();
		for (const TPair<FMilUnitId, FVector2D>& Pair : Formation.UnitOffsets)
		{
			MinX = FMath::Min(MinX, Pair.Value.X);
			MaxX = FMath::Max(MaxX, Pair.Value.X);
		}
		TestTrue(TEXT("ohne Regel: alles auf einer Linie"), MaxX - MinX < 1.0);
	}

	// --- 5. Gefechtsgliederung (K8-2, Sichttest 2026-12-02): nur Kampftruppen in der Linie --------
	// Die Zuege einer Jaegerkompanie tragen oft keine eigene Gattung: sie erben die der Kompanie.
	{
		FWorld W;
		const FMilOrgId Kp = W.Add(TEXT("JgKp"), TEXT("MilSim.Echelon.Company"), FMilOrgId(), 0, TEXT("MilSim.Branch.Infantry"));
		const FMilOrgId KpTrp = W.Add(TEXT("KpTrp"), TEXT("MilSim.Echelon.Squad"), Kp, 4);
		FMilOrgId Zg[3];
		for (int32 k = 0; k < 3; ++k)
		{
			Zg[k] = W.Add(TEXT("Zg"), TEXT("MilSim.Echelon.Platoon"), Kp, 6);
		}
		const FMilOrgId Mrs = W.Add(TEXT("MrsZg"), TEXT("MilSim.Echelon.Platoon"), Kp, 4, TEXT("MilSim.Branch.Artillery"));
		const FMilOrgId San = W.Add(TEXT("SanTrp"), TEXT("MilSim.Echelon.Squad"), Kp, 2, TEXT("MilSim.Branch.Medical"));
		FMilSubunitLineRule Rule;
		Rule.bRearNonCombat = true;
		auto All = [](FMilUnitId) { return true; };
		TArray<FMilOrgId> Rear;
		ComputeRearSubunits(W.Model, Kp, Rule, Combat, All, Rear, true);
		TestEqual(TEXT("Gefechtsgliederung: Moerser und Sanitaet hinten"), Rear.Num(), 2);
		TestTrue(TEXT("Gefechtsgliederung: Moerserzug hinten"), Rear.Contains(Mrs));
		TestTrue(TEXT("Gefechtsgliederung: Sanitaetstrupp hinten"), Rear.Contains(San));
		for (int32 k = 0; k < 3; ++k)
		{
			TestFalse(TEXT("Gefechtsgliederung: Jaegerzug (Gattung geerbt) vorn"), Rear.Contains(Zg[k]));
		}
		TestFalse(TEXT("Gefechtsgliederung: Fuehrungselement zaehlt nicht mit"), Rear.Contains(KpTrp));
		const TMap<FMilOrgId, FBlock> B = Deploy(W, Kp, Rule, Combat, true);
		if (TestEqual(TEXT("Gefechtsgliederung: sechs Bloecke"), B.Num(), 6))
		{
			const double FrontBack = FMath::Min3(B[Zg[0]].Box.Min.X, B[Zg[1]].Box.Min.X, B[Zg[2]].Box.Min.X);
			for (const FMilOrgId Other : { Mrs, San })
			{
				TestTrue(*FString::Printf(TEXT("%s in der zweiten Linie"), *W.Names[Other]), B[Other].Box.Max.X < FrontBack);
			}
			TestEqual(TEXT("Gefechtsgliederung: kein Block ragt in einen anderen"), CountOverlaps(B), 0);
		}
	}
	return true;
}

#endif
