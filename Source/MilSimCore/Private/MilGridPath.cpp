#include "MilGridPath.h"

namespace MilSim::GridPath
{
	namespace
	{
		float Octile(const FIntPoint& A, const FIntPoint& B)
		{
			const int32 DX = FMath::Abs(A.X - B.X);
			const int32 DY = FMath::Abs(A.Y - B.Y);
			return static_cast<float>(FMath::Max(DX, DY)) + (UE_SQRT_2 - 1.f) * static_cast<float>(FMath::Min(DX, DY));
		}
	}

	bool FindPath(const FIntPoint& Start, const FIntPoint& Goal, TFunctionRef<bool(const FIntPoint&)> Passable, int32 MaxNodes, TArray<FIntPoint>& OutCells)
	{
		OutCells.Reset();
		if (!Passable(Start) || !Passable(Goal))
		{
			return false;
		}
		struct FNode { float G = 0.f; FIntPoint Parent; bool bClosed = false; };
		TMap<FIntPoint, FNode> Nodes;
		// Offene Liste als einfacher Heap ueber (F, Einfuegezaehler) -> deterministisch
		struct FOpen { float F; int32 Order; FIntPoint Cell; };
		TArray<FOpen> Open;
		auto Less = [](const FOpen& A, const FOpen& B) { return A.F != B.F ? A.F < B.F : A.Order < B.Order; };
		int32 Order = 0;
		Nodes.Add(Start, FNode{ 0.f, Start, false });
		Open.HeapPush({ Octile(Start, Goal), Order++, Start }, Less);
		static const FIntPoint Offsets[] = { {1,0}, {-1,0}, {0,1}, {0,-1}, {1,1}, {1,-1}, {-1,1}, {-1,-1} };
		int32 Expanded = 0;
		while (!Open.IsEmpty() && Expanded < MaxNodes)
		{
			FOpen Current;
			Open.HeapPop(Current, Less);
			FNode& CurrentNode = Nodes.FindChecked(Current.Cell);
			if (CurrentNode.bClosed)
			{
				continue;
			}
			CurrentNode.bClosed = true;
			++Expanded;
			if (Current.Cell == Goal)
			{
				for (FIntPoint Cell = Goal; ; Cell = Nodes.FindChecked(Cell).Parent)
				{
					OutCells.Insert(Cell, 0);
					if (Cell == Start)
					{
						break;
					}
				}
				return true;
			}
			const float BaseG = CurrentNode.G;
			for (const FIntPoint& Offset : Offsets)
			{
				const FIntPoint Next = Current.Cell + Offset;
				if (!Passable(Next))
				{
					continue;
				}
				// Diagonal nur, wenn beide Nachbarn frei sind (keine Ecken schneiden)
				if (Offset.X != 0 && Offset.Y != 0 && (!Passable(FIntPoint(Current.Cell.X + Offset.X, Current.Cell.Y)) || !Passable(FIntPoint(Current.Cell.X, Current.Cell.Y + Offset.Y))))
				{
					continue;
				}
				const float G = BaseG + ((Offset.X != 0 && Offset.Y != 0) ? UE_SQRT_2 : 1.f);
				FNode* NextNode = Nodes.Find(Next);
				if (NextNode && (NextNode->bClosed || NextNode->G <= G))
				{
					continue;
				}
				Nodes.Add(Next, FNode{ G, Current.Cell, false });
				Open.HeapPush({ G + Octile(Next, Goal), Order++, Next }, Less);
			}
		}
		return false;
	}

	bool FindPathWeighted(const FIntPoint& Start, const FIntPoint& Goal, TFunctionRef<float(const FIntPoint&)> Cost,
		int32 MaxNodes, TArray<FIntPoint>& OutCells)
	{
		OutCells.Reset();
		if (Cost(Start) <= 0.f || Cost(Goal) <= 0.f)
		{
			return false;
		}
		struct FNode { float G = 0.f; FIntPoint Parent; bool bClosed = false; };
		TMap<FIntPoint, FNode> Nodes;
		struct FOpen { float F; int32 Order; FIntPoint Cell; };
		TArray<FOpen> Open;
		auto Less = [](const FOpen& A, const FOpen& B) { return A.F != B.F ? A.F < B.F : A.Order < B.Order; };
		int32 Order = 0;
		Nodes.Add(Start, FNode{ 0.f, Start, false });
		Open.HeapPush({ Octile(Start, Goal), Order++, Start }, Less);
		static const FIntPoint Offsets[] = { {1,0}, {-1,0}, {0,1}, {0,-1}, {1,1}, {1,-1}, {-1,1}, {-1,-1} };
		int32 Expanded = 0;
		while (!Open.IsEmpty() && Expanded < MaxNodes)
		{
			FOpen Current;
			Open.HeapPop(Current, Less);
			FNode& CurrentNode = Nodes.FindChecked(Current.Cell);
			if (CurrentNode.bClosed)
			{
				continue;
			}
			CurrentNode.bClosed = true;
			++Expanded;
			if (Current.Cell == Goal)
			{
				for (FIntPoint Cell = Goal; ; Cell = Nodes.FindChecked(Cell).Parent)
				{
					OutCells.Insert(Cell, 0);
					if (Cell == Start)
					{
						break;
					}
				}
				return true;
			}
			const float BaseG = CurrentNode.G;
			for (const FIntPoint& Offset : Offsets)
			{
				const FIntPoint Next = Current.Cell + Offset;
				const float StepCost = Cost(Next);
				if (StepCost <= 0.f)
				{
					continue;
				}
				// Diagonal nur, wenn beide Nachbarn passierbar sind (keine Ecken schneiden)
				if (Offset.X != 0 && Offset.Y != 0
					&& (Cost(FIntPoint(Current.Cell.X + Offset.X, Current.Cell.Y)) <= 0.f || Cost(FIntPoint(Current.Cell.X, Current.Cell.Y + Offset.Y)) <= 0.f))
				{
					continue;
				}
				const float G = BaseG + StepCost * ((Offset.X != 0 && Offset.Y != 0) ? UE_SQRT_2 : 1.f);
				FNode* NextNode = Nodes.Find(Next);
				if (NextNode && (NextNode->bClosed || NextNode->G <= G))
				{
					continue;
				}
				Nodes.Add(Next, FNode{ G, Current.Cell, false });
				Open.HeapPush({ G + Octile(Next, Goal), Order++, Next }, Less);
			}
		}
		return false;
	}

	bool IsLineClear(const FIntPoint& A, const FIntPoint& B, TFunctionRef<bool(const FIntPoint&)> Passable)
	{
		// Bresenham mit Pruefung beider Nachbarn bei Diagonalschritten
		int32 X = A.X, Y = A.Y;
		const int32 DX = FMath::Abs(B.X - A.X), DY = -FMath::Abs(B.Y - A.Y);
		const int32 SX = A.X < B.X ? 1 : -1, SY = A.Y < B.Y ? 1 : -1;
		int32 Error = DX + DY;
		while (true)
		{
			if (!Passable(FIntPoint(X, Y)))
			{
				return false;
			}
			if (X == B.X && Y == B.Y)
			{
				return true;
			}
			const int32 E2 = 2 * Error;
			const bool bStepX = E2 >= DY;
			const bool bStepY = E2 <= DX;
			if (bStepX && bStepY && (!Passable(FIntPoint(X + SX, Y)) || !Passable(FIntPoint(X, Y + SY))))
			{
				return false;
			}
			if (bStepX) { Error += DY; X += SX; }
			if (bStepY) { Error += DX; Y += SY; }
		}
	}

	void Smooth(TArray<FIntPoint>& InOutCells, TFunctionRef<bool(const FIntPoint&)> Passable)
	{
		if (InOutCells.Num() <= 2)
		{
			return;
		}
		TArray<FIntPoint> Result = { InOutCells[0] };
		int32 Anchor = 0;
		for (int32 i = 2; i < InOutCells.Num(); ++i)
		{
			if (!IsLineClear(InOutCells[Anchor], InOutCells[i], Passable))
			{
				Result.Add(InOutCells[i - 1]);
				Anchor = i - 1;
			}
		}
		Result.Add(InOutCells.Last());
		InOutCells = MoveTemp(Result);
	}

	bool FindNearestPassable(const FIntPoint& From, int32 MaxRadius, TFunctionRef<bool(const FIntPoint&)> Passable, FIntPoint& OutCell)
	{
		if (Passable(From))
		{
			OutCell = From;
			return true;
		}
		for (int32 R = 1; R <= MaxRadius; ++R)
		{
			// Ring um From: kleinster Abstand zuerst, Gleichstand nach Lage (deterministisch)
			TArray<FIntPoint> Ring;
			for (int32 X = -R; X <= R; ++X)
			{
				Ring.Add(From + FIntPoint(X, -R));
				Ring.Add(From + FIntPoint(X, R));
			}
			for (int32 Y = -R + 1; Y <= R - 1; ++Y)
			{
				Ring.Add(From + FIntPoint(-R, Y));
				Ring.Add(From + FIntPoint(R, Y));
			}
			Ring.Sort([&From](const FIntPoint& A, const FIntPoint& B)
			{
				const int64 DA = FMath::Square<int64>(A.X - From.X) + FMath::Square<int64>(A.Y - From.Y);
				const int64 DB = FMath::Square<int64>(B.X - From.X) + FMath::Square<int64>(B.Y - From.Y);
				return DA != DB ? DA < DB : (A.X != B.X ? A.X < B.X : A.Y < B.Y);
			});
			for (const FIntPoint& Cell : Ring)
			{
				if (Passable(Cell))
				{
					OutCell = Cell;
					return true;
				}
			}
		}
		return false;
	}
}
