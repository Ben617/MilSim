#include "MilPlaceholderBodyComponent.h"

#include "MilVisualSet.h"
#include "MilVisualSubsystem.h"
#include "MilSimLog.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

UMilPlaceholderBodyComponent::UMilPlaceholderBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UMilPlaceholderBodyComponent::Build(UMilVisualSubsystem* Visual, const FGameplayTag& Key, const FVector& OverallSize)
{
	if (IsBuilt())
	{
		// Schon gebaut (Actor aus dem Pool): nur die Groesse nachziehen
		SetOverallSize(OverallSize);
		return true;
	}

	if (!Visual)
	{
		return false;
	}

	const UMilVisualSet* Set = Visual->FindSet(Key);
	if (!Set || Set->PlaceholderParts.IsEmpty())
	{
		// Kein Satz oder keine Teile: der einfache Platzhalter bleibt zustaendig.
		return false;
	}

	Parts = Set->PlaceholderParts;
	PartCount = Parts.Num();
	CurrentSize = OverallSize.IsNearlyZero() ? Set->PlaceholderPartsSize : OverallSize;

	TArray<MilSim::Visual::FDrawGroup> DrawGroups;
	MilSim::Visual::BuildDrawGroups(Parts, DrawGroups);
	if (DrawGroups.IsEmpty())
	{
		Parts.Reset();
		PartCount = 0;
		return false;
	}

	AActor* Owner = GetOwner();
	for (int32 g = 0; g < DrawGroups.Num(); ++g)
	{
		const MilSim::Visual::FDrawGroup& Group = DrawGroups[g];
		UStaticMesh* Mesh = Visual->GetPlaceholderMesh(Group.Shape);
		if (!Mesh)
		{
			continue;
		}

		UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(
			Owner, *FString::Printf(TEXT("%s_Placeholder%d"), *GetName(), g));
		Component->SetStaticMesh(Mesh);
		Component->SetupAttachment(this);
		// Platzhalter: keine Kollision und kein Einfluss auf die Navigation. Die Kollision fuer
		// Auswahl und Klick-Trace bleibt dort, wo sie vor GR-M3 war - an der Komponente des Actors.
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(bCastShadows);
		Component->RegisterComponent();

		if (UMaterialInterface* Material = MaterialOverride ? MaterialOverride.Get() : Visual->GetPlaceholderMaterial())
		{
			Component->SetMaterial(0, Material);
		}
		GroupMaterials.Add(Component->CreateDynamicMaterialInstance(0));

		Groups.Add(Component);
		GroupColorIndex.Add(Group.ColorGroup);
		GroupParts.Add(Group.Parts);
	}

	if (Groups.IsEmpty())
	{
		Parts.Reset();
		PartCount = 0;
		return false;
	}

	RefreshTransforms();
	SetBaseColor(BaseColor);

	UE_LOG(LogMilSimVisual, Verbose,
		TEXT("Platzhalterkoerper '%s': %d Teile in %d Zeichengruppen."),
		*Key.ToString(), PartCount, Groups.Num());
	return true;
}

void UMilPlaceholderBodyComponent::RefreshTransforms()
{
	for (int32 g = 0; g < Groups.Num(); ++g)
	{
		UInstancedStaticMeshComponent* Component = Groups[g];
		if (!Component)
		{
			continue;
		}

		const TArray<int32>& Indices = GroupParts[g];
		const bool bFirstFill = Component->GetInstanceCount() != Indices.Num();
		if (bFirstFill)
		{
			Component->ClearInstances();
		}
		for (int32 k = 0; k < Indices.Num(); ++k)
		{
			const FTransform T = MilSim::Visual::PartTransform(Parts[Indices[k]], CurrentSize);
			if (bFirstFill)
			{
				Component->AddInstance(T);
			}
			else
			{
				// Haltungswechsel: nur die Instanzen umlegen, keine Komponente neu bauen
				Component->UpdateInstanceTransform(k, T, /*bWorldSpace*/ false, /*bMarkRenderStateDirty*/ k == Indices.Num() - 1);
			}
		}
	}
}

void UMilPlaceholderBodyComponent::SetOverallSize(const FVector& OverallSize)
{
	if (OverallSize.Equals(CurrentSize, 0.01f) || OverallSize.IsNearlyZero())
	{
		return;
	}
	CurrentSize = OverallSize;
	RefreshTransforms();
}

void UMilPlaceholderBodyComponent::ApplyGroupColor(int32 GroupIndex)
{
	if (!GroupMaterials.IsValidIndex(GroupIndex) || !GroupMaterials[GroupIndex])
	{
		return;
	}

	FLinearColor Color = ResolveGroupColor(GroupColorIndex[GroupIndex]);
	// Helligkeit des ersten Teils der Gruppe gilt fuer die Gruppe - alle Teile einer Gruppe teilen
	// zwangslaeufig ein Material, und genau das macht die Gruppe billig.
	const TArray<int32>& Indices = GroupParts[GroupIndex];
	if (Indices.Num() > 0)
	{
		Color *= Parts[Indices[0]].Brightness;
	}
	// Toenung zuletzt: sie soll jede Farbe treffen, auch die eigenen aus dem Satz
	Color *= TintColor;
	Color.A = 1.f;
	GroupMaterials[GroupIndex]->SetVectorParameterValue(TEXT("Color"), Color);
}

void UMilPlaceholderBodyComponent::SetBaseColor(const FLinearColor& Color)
{
	BaseColor = Color;
	for (int32 g = 0; g < Groups.Num(); ++g)
	{
		ApplyGroupColor(g);
	}
}

FLinearColor UMilPlaceholderBodyComponent::ResolveGroupColor(int32 ColorGroup) const
{
	// Rangfolge: ausdruecklich gesetzt (SetGroupColor) > eigene Farbe im Satz > Grundfarbe.
	// Die eigene Farbe kommt vom ersten Teil der Gruppe, wie die Helligkeit.
	if (const FLinearColor* Explicit = ExplicitGroupColors.Find(ColorGroup))
	{
		return *Explicit;
	}
	for (int32 g = 0; g < GroupColorIndex.Num(); ++g)
	{
		if (GroupColorIndex[g] != ColorGroup || GroupParts[g].IsEmpty())
		{
			continue;
		}
		const FMilPlaceholderPart& First = Parts[GroupParts[g][0]];
		if (First.bUseOwnColor)
		{
			return First.OwnColor;
		}
		break;
	}
	return BaseColor;
}

void UMilPlaceholderBodyComponent::SetTint(const FLinearColor& Tint)
{
	if (Tint.Equals(TintColor, 0.001f))
	{
		return;
	}
	TintColor = Tint;
	for (int32 g = 0; g < Groups.Num(); ++g)
	{
		ApplyGroupColor(g);
	}
}

void UMilPlaceholderBodyComponent::SetScalarParameter(FName Name, float Value)
{
	for (UMaterialInstanceDynamic* Material : GroupMaterials)
	{
		if (Material)
		{
			Material->SetScalarParameterValue(Name, Value);
		}
	}
}

void UMilPlaceholderBodyComponent::SetVectorParameter(FName Name, const FLinearColor& Value)
{
	for (UMaterialInstanceDynamic* Material : GroupMaterials)
	{
		if (Material)
		{
			Material->SetVectorParameterValue(Name, Value);
		}
	}
}

void UMilPlaceholderBodyComponent::SetTextureParameter(FName Name, UTexture* Value)
{
	for (UMaterialInstanceDynamic* Material : GroupMaterials)
	{
		if (Material)
		{
			Material->SetTextureParameterValue(Name, Value);
		}
	}
}

void UMilPlaceholderBodyComponent::SetScalarParameterByOwnColor(FName Name, float OwnColorValue, float OtherValue)
{
	for (int32 g = 0; g < Groups.Num(); ++g)
	{
		if (!GroupMaterials.IsValidIndex(g) || !GroupMaterials[g] || GroupParts[g].IsEmpty())
		{
			continue;
		}
		const bool bOwn = Parts[GroupParts[g][0]].bUseOwnColor;
		GroupMaterials[g]->SetScalarParameterValue(Name, bOwn ? OwnColorValue : OtherValue);
	}
}

void UMilPlaceholderBodyComponent::SetGroupColor(int32 ColorGroup, const FLinearColor& Color)
{
	if (ColorGroup < 0)
	{
		return;
	}
	ExplicitGroupColors.Add(ColorGroup, Color);
	for (int32 g = 0; g < Groups.Num(); ++g)
	{
		if (GroupColorIndex[g] == ColorGroup)
		{
			ApplyGroupColor(g);
		}
	}
}
