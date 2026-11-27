#include "MilBattleContract.h"
#include "JsonObjectConverter.h"
#include "Misc/SecureHash.h"
#include "Policies/PrettyJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"

namespace MilSim::BattleContract
{
	namespace
	{
		template <typename T>
		bool Write(const T& Value, FString& OutJson)
		{
			return FJsonObjectConverter::UStructToJsonObjectString(Value, OutJson, 0, 0, 0, nullptr, true);
		}

		template <typename T>
		bool Read(const FString& Json, T& OutValue, FString* OutError, const TCHAR* What)
		{
			auto Fail = [OutError](const FString& Reason) { if (OutError) { *OutError = Reason; } return false; };
			T Parsed;
			if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Parsed, 0, 0))
			{
				return Fail(FString::Printf(TEXT("%s: kein gueltiges JSON"), What));
			}
			if (Parsed.Schema > SchemaVersion)
			{
				return Fail(FString::Printf(TEXT("%s: Schemaversion %d ist neuer als dieser Stand (%d)"), What, Parsed.Schema, SchemaVersion));
			}
			if (Parsed.Schema < 1)
			{
				return Fail(FString::Printf(TEXT("%s: Schemaversion fehlt"), What));
			}
			// Migration aelterer Versionen: hier, sobald es Version 2 gibt (Version 1 ist die erste)
			OutValue = MoveTemp(Parsed);
			return true;
		}

		// Additive Felder (nach Schemaversion 1 hinzugekommen) zaehlen in der Pruefsumme nur, wenn sie vom Vorgabewert
		// abweichen - sonst passte die Pruefsumme eines Dokuments, das ohne sie versiegelt wurde, nicht mehr.
		void StripAdditiveDefaults(const TSharedRef<FJsonObject>& Object)
		{
			static const TPair<const TCHAR*, double> Defaults[] = {
				{ TEXT("craftTraining"), -1.0 }, { TEXT("physicalTraining"), -1.0 },	// Kapitel G, Anfrage
				{ TEXT("craftDelta"), 0.0 }, { TEXT("physicalDelta"), 0.0 },			// Kapitel G, Ergebnis
			};
			const TArray<TSharedPtr<FJsonValue>>* Formations = nullptr;
			if (!Object->TryGetArrayField(TEXT("formations"), Formations))
			{
				return;
			}
			for (const TSharedPtr<FJsonValue>& Value : *Formations)
			{
				const TSharedPtr<FJsonObject>* Formation = nullptr;
				if (!Value.IsValid() || !Value->TryGetObject(Formation) || !Formation->IsValid())
				{
					continue;
				}
				for (const TPair<const TCHAR*, double>& Field : Defaults)
				{
					double Number = 0.0;
					if ((*Formation)->TryGetNumberField(Field.Key, Number) && Number == Field.Value)
					{
						(*Formation)->RemoveField(Field.Key);
					}
				}
			}
		}

		template <typename T>
		FString Hash(T Copy)
		{
			Copy.ContentHash.Reset();
			// wie Write (UStructToJsonObjectString, lesbar formatiert), nur ohne additive Felder im Vorgabewert
			const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
			FJsonObjectConverter::UStructToJsonObject(T::StaticStruct(), &Copy, Object, 0, 0);
			StripAdditiveDefaults(Object);
			FString Json;
			const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Json, 0);
			FJsonSerializer::Serialize(Object, Writer);
			Writer->Close();
			const FTCHARToUTF8 Utf8(*Json);
			return FSHA1::HashBuffer(Utf8.Get(), Utf8.Length()).ToString();
		}

		bool NonNegative(double Value) { return Value >= 0.0; }
	}

	bool ToJson(const FMilBattleRequest& Request, FString& OutJson) { return Write(Request, OutJson); }
	bool ToJson(const FMilBattleResult& Result, FString& OutJson) { return Write(Result, OutJson); }
	bool FromJson(const FString& Json, FMilBattleRequest& OutRequest, FString* OutError) { return Read(Json, OutRequest, OutError, TEXT("Gefechtsanfrage")); }
	bool FromJson(const FString& Json, FMilBattleResult& OutResult, FString* OutError) { return Read(Json, OutResult, OutError, TEXT("Gefechtsergebnis")); }

	FString ComputeHash(const FMilBattleRequest& Request) { return Hash(Request); }
	FString ComputeHash(const FMilBattleResult& Result) { return Hash(Result); }
	void Seal(FMilBattleRequest& Request) { Request.ContentHash = ComputeHash(Request); }
	void Seal(FMilBattleResult& Result) { Result.ContentHash = ComputeHash(Result); }

	void TopLevelFormations(const FMilBattleRequest& Request, TArray<int32>& OutIndices)
	{
		OutIndices.Reset();
		TSet<FName> Ids;
		for (const FMilBattleFormation& Formation : Request.Formations)
		{
			Ids.Add(Formation.FormationId);
		}
		for (int32 i = 0; i < Request.Formations.Num(); ++i)
		{
			const FName Parent = Request.Formations[i].ParentFormationId;
			if (Parent.IsNone() || !Ids.Contains(Parent))
			{
				OutIndices.Add(i);
			}
		}
	}

	bool Validate(const FMilBattleRequest& Request, TArray<FString>& OutProblems)
	{
		const int32 Before = OutProblems.Num();
		if (Request.Schema < 1 || Request.Schema > SchemaVersion)
		{
			OutProblems.Add(FString::Printf(TEXT("Schemaversion %d unbekannt"), Request.Schema));
		}
		if (Request.RequestId.IsNone())
		{
			OutProblems.Add(TEXT("RequestId fehlt"));
		}
		if (Request.Sides.Num() != 2)
		{
			OutProblems.Add(FString::Printf(TEXT("genau zwei Seiten noetig (%d)"), Request.Sides.Num()));
		}
		const bool bHasMap = !Request.Map.MapInfo.IsEmpty() || !Request.Map.MapAssetPath.IsEmpty();
		if (!bHasMap && (Request.Map.SizeMetersX < 500.f || Request.Map.SizeMetersY < 500.f))
		{
			OutProblems.Add(TEXT("erzeugte Karte kleiner als 500 m"));
		}
		TSet<FName> Ids;
		int32 PerSide[2] = { 0, 0 };
		TArray<int32> Top;
		TopLevelFormations(Request, Top);
		for (int32 i = 0; i < Request.Formations.Num(); ++i)
		{
			const FMilBattleFormation& F = Request.Formations[i];
			const FString Name = F.FormationId.IsNone() ? FString::Printf(TEXT("Verband %d"), i) : F.FormationId.ToString();
			if (F.FormationId.IsNone())
			{
				OutProblems.Add(FString::Printf(TEXT("%s: FormationId fehlt"), *Name));
			}
			else if (Ids.Contains(F.FormationId))
			{
				OutProblems.Add(FString::Printf(TEXT("%s: FormationId doppelt"), *Name));
			}
			Ids.Add(F.FormationId);
			if (!Request.Sides.IsValidIndex(F.Side))
			{
				OutProblems.Add(FString::Printf(TEXT("%s: Seite %d gibt es nicht"), *Name, F.Side));
			}
			else if (F.Side < 2 && Top.Contains(i))
			{
				++PerSide[F.Side];
			}
			if (Top.Contains(i) && F.TacticalTemplateId.IsNone())
			{
				OutProblems.Add(FString::Printf(TEXT("%s: TacticalTemplateId fehlt (Zuordnung zur Gliederung des Gefechts)"), *Name));
			}
			for (const FMilBattlePersonnel& P : F.Personnel)
			{
				if (P.Deployable < 0 || P.Wounded < 0)
				{
					OutProblems.Add(FString::Printf(TEXT("%s: negative Personalzahl (%s)"), *Name, *P.CategoryId.ToString()));
				}
			}
			for (const FMilBattleSystem& S : F.Systems)
			{
				if (S.Operational < 0 || S.Damaged < 0)
				{
					OutProblems.Add(FString::Printf(TEXT("%s: negative Systemzahl (%s)"), *Name, *S.SystemId.ToString()));
				}
			}
			for (const FMilBattleSupply& S : F.Supply)
			{
				if (!NonNegative(S.Available))
				{
					OutProblems.Add(FString::Printf(TEXT("%s: negativer Vorrat (%s)"), *Name, *S.ResourceId.ToString()));
				}
			}
		}
		if (Request.Sides.Num() == 2 && (PerSide[0] == 0 || PerSide[1] == 0))
		{
			OutProblems.Add(TEXT("jede Seite braucht mindestens einen Verband"));
		}
		if (!Request.ContentHash.IsEmpty() && Request.ContentHash != ComputeHash(Request))
		{
			OutProblems.Add(TEXT("Pruefsumme passt nicht zum Inhalt"));
		}
		return OutProblems.Num() == Before;
	}

	bool Validate(const FMilBattleResult& Result, const FMilBattleRequest* Request, TArray<FString>& OutProblems)
	{
		const int32 Before = OutProblems.Num();
		if (Result.Schema < 1 || Result.Schema > SchemaVersion)
		{
			OutProblems.Add(FString::Printf(TEXT("Schemaversion %d unbekannt"), Result.Schema));
		}
		if (Result.ResultId.IsNone() || Result.RequestId.IsNone())
		{
			OutProblems.Add(TEXT("ResultId bzw. RequestId fehlt"));
		}
		if (Request)
		{
			if (Result.RequestId != Request->RequestId || Result.PackageId != Request->PackageId || Result.PackageHash != Request->PackageHash)
			{
				OutProblems.Add(TEXT("Ergebnis gehoert nicht zu dieser Anfrage (RequestId, PackageId bzw. PackageHash)"));
			}
			for (const FMilBattleFormationResult& F : Result.Formations)
			{
				const FMilBattleFormation* Source = Request->Formations.FindByPredicate([&F](const FMilBattleFormation& C) { return C.FormationId == F.FormationId; });
				if (!Source)
				{
					OutProblems.Add(FString::Printf(TEXT("%s: Verband war nicht in der Anfrage"), *F.FormationId.ToString()));
					continue;
				}
				// Verluste hoechstens so hoch wie der Bestand der Anfrage
				for (const FMilBattlePersonnelLoss& L : F.PersonnelLosses)
				{
					const FMilBattlePersonnel* P = Source->Personnel.FindByPredicate([&L](const FMilBattlePersonnel& C) { return C.CategoryId == L.CategoryId; });
					if (!P || L.Killed + L.Wounded + L.Missing + L.Captured > P->Deployable)
					{
						OutProblems.Add(FString::Printf(TEXT("%s: Personalverluste %s ohne Bestand oder ueber dem Bestand"), *F.FormationId.ToString(), *L.CategoryId.ToString()));
					}
				}
				for (const FMilBattleSystemLoss& L : F.SystemLosses)
				{
					const FMilBattleSystem* S = Source->Systems.FindByPredicate([&L](const FMilBattleSystem& C) { return C.SystemId == L.SystemId; });
					if (!S || L.Destroyed < 0 || L.Damaged < 0 || L.Abandoned < 0 || L.Destroyed + L.Damaged + L.Abandoned > S->Operational)
					{
						OutProblems.Add(FString::Printf(TEXT("%s: Systemverluste %s ohne Bestand oder ueber dem Bestand"), *F.FormationId.ToString(), *L.SystemId.ToString()));
					}
				}
				for (const FMilBattleConsumption& U : F.Consumption)
				{
					const FMilBattleSupply* S = Source->Supply.FindByPredicate([&U](const FMilBattleSupply& C) { return C.ResourceId == U.ResourceId; });
					if (!S || U.Consumed < 0.0 || U.Consumed > S->Available + UE_KINDA_SMALL_NUMBER
						|| (S->MaximumConsumption >= 0.0 && U.Consumed > S->MaximumConsumption + UE_KINDA_SMALL_NUMBER))
					{
						OutProblems.Add(FString::Printf(TEXT("%s: Verbrauch %s ohne Vorrat oder ueber Vorrat bzw. Freigabe"), *F.FormationId.ToString(), *U.ResourceId.ToString()));
					}
				}
			}
			for (const FMilBattleInfrastructureEffect& E : Result.Infrastructure)
			{
				if (!Request->InfrastructureObjectIds.Contains(E.ObjectId))
				{
					OutProblems.Add(FString::Printf(TEXT("%s: Infrastruktur war nicht in der Anfrage"), *E.ObjectId.ToString()));
				}
			}
			if (Result.WinningSide >= Request->Sides.Num())
			{
				OutProblems.Add(FString::Printf(TEXT("Siegerseite %d gibt es nicht"), Result.WinningSide));
			}
		}
		for (const FMilBattleInfrastructureEffect& E : Result.Infrastructure)
		{
			if (E.ObjectId.IsNone() || !FMath::IsFinite(E.DamageFraction) || E.DamageFraction < 0.f || E.DamageFraction > 1.f || E.Explanation.TrimStartAndEnd().IsEmpty())
			{
				OutProblems.Add(FString::Printf(TEXT("%s: Infrastrukturwirkung braucht ID, Anteil 0..1 und Erklaerung"), *E.ObjectId.ToString()));
			}
		}
		if (!FMath::IsFinite(Result.TerritorialShiftKm))
		{
			OutProblems.Add(TEXT("Raumgewinn ist keine Zahl"));
		}
		for (const FMilBattleFormationResult& F : Result.Formations)
		{
			for (const FMilBattlePersonnelLoss& L : F.PersonnelLosses)
			{
				if (L.Killed < 0 || L.Wounded < 0 || L.Missing < 0 || L.Captured < 0)
				{
					OutProblems.Add(FString::Printf(TEXT("%s: negative Verluste (%s)"), *F.FormationId.ToString(), *L.CategoryId.ToString()));
				}
			}
			if (!FMath::IsFinite(F.MoraleDelta) || F.MoraleDelta < -1.f || F.MoraleDelta > 1.f
				|| !FMath::IsFinite(F.ExperienceDelta) || F.ExperienceDelta < 0.f || F.ExperienceDelta > 1.f || !FMath::IsFinite(F.DisplacementKm))
			{
				OutProblems.Add(FString::Printf(TEXT("%s: Moral -1..1, Erfahrung 0..1 und Verschiebung als Zahl erwartet"), *F.FormationId.ToString()));
			}
			if (!FMath::IsFinite(F.CraftDelta) || F.CraftDelta < 0.f || F.CraftDelta > 1.f
				|| !FMath::IsFinite(F.PhysicalDelta) || F.PhysicalDelta < 0.f || F.PhysicalDelta > 1.f)
			{
				OutProblems.Add(FString::Printf(TEXT("%s: Ausbildungszuwachs 0..1 erwartet"), *F.FormationId.ToString()));
			}
		}
		if (!Result.ContentHash.IsEmpty() && Result.ContentHash != ComputeHash(Result))
		{
			OutProblems.Add(TEXT("Pruefsumme passt nicht zum Inhalt"));
		}
		return OutProblems.Num() == Before;
	}

	namespace
	{
		constexpr double MetersPerDegree = 111320.0;
	}

	FVector2D GeoToLocal(const FMilBattleGeoPoint& Center, const FMilBattleGeoPoint& Point)
	{
		const double North = (Point.Latitude - Center.Latitude) * MetersPerDegree;
		const double East = (Point.Longitude - Center.Longitude) * MetersPerDegree * FMath::Cos(FMath::DegreesToRadians(Center.Latitude));
		return FVector2D(North * 100.0, East * 100.0);
	}

	FMilBattleGeoPoint LocalToGeo(const FMilBattleGeoPoint& Center, const FVector2D& LocalCm)
	{
		FMilBattleGeoPoint Out;
		Out.Latitude = Center.Latitude + LocalCm.X / 100.0 / MetersPerDegree;
		const double CosLat = FMath::Max(1e-6, FMath::Cos(FMath::DegreesToRadians(Center.Latitude)));
		Out.Longitude = Center.Longitude + LocalCm.Y / 100.0 / (MetersPerDegree * CosLat);
		return Out;
	}
}
