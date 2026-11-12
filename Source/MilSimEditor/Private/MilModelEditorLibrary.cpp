#include "MilModelEditorLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "EditorAssetLibrary.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "MilSimLog.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"

UStaticMesh* UMilModelEditorLibrary::BuildBaseBodyAsset(const FMilBaseBodySpec& Spec, const FString& PackagePath, UMaterialInterface* Material)
{
	FMilBaseBodyMesh Body;
	MilSim::BaseBody::Build(Spec, Body);
	if (Body.Indices.IsEmpty())
	{
		UE_LOG(LogMilSim, Error, TEXT("Grundkoerper %s: leer"), *Spec.Id.ToString());
		return nullptr;
	}

	// Vorhandenes Asset ersetzen (der Grundkoerper ist erzeugt, nie von Hand bearbeitet)
	if (UEditorAssetLibrary::DoesAssetExist(PackagePath) && !UEditorAssetLibrary::DeleteAsset(PackagePath))
	{
		UE_LOG(LogMilSim, Error, TEXT("Grundkoerper %s: vorhandenes Asset %s laesst sich nicht ersetzen"), *Spec.Id.ToString(), *PackagePath);
		return nullptr;
	}
	UPackage* Package = CreatePackage(*PackagePath);
	const FName AssetName(*FPackageName::GetShortName(PackagePath));
	UStaticMesh* Mesh = NewObject<UStaticMesh>(Package, AssetName, RF_Public | RF_Standalone);

	// Dreiecksnetz -> MeshDescription (flach: je Dreieck eigene Eckpunkte, Normalen vorgegeben)
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	UVs.SetNumChannels(1);
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Body");
	Description.ReserveNewVertices(Body.Positions.Num());
	Description.ReserveNewVertexInstances(Body.Positions.Num());
	Description.ReserveNewTriangles(Body.NumTriangles());
	for (int32 t = 0; t + 2 < Body.Indices.Num(); t += 3)
	{
		TArray<FVertexInstanceID, TFixedAllocator<3>> Corners;
		for (int32 k = 0; k < 3; ++k)
		{
			const int32 Index = Body.Indices[t + k];
			const FVertexID Vertex = Description.CreateVertex();
			Positions[Vertex] = Body.Positions[Index];
			const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
			Normals[Instance] = Body.Normals[Index];
			UVs.Set(Instance, 0, Body.UVs[Index]);
			Corners.Add(Instance);
		}
		Description.CreateTriangle(Group, Corners);
	}

	Mesh->GetStaticMaterials().Add(FStaticMaterial(Material, TEXT("Body"), TEXT("Body")));
	FStaticMeshSourceModel& Source = Mesh->AddSourceModel();
	Source.BuildSettings.bRecomputeNormals = false;
	Source.BuildSettings.bRecomputeTangents = true;
	Source.BuildSettings.bGenerateLightmapUVs = false;
	Mesh->CreateMeshDescription(0, MoveTemp(Description));
	Mesh->CommitMeshDescription(0);
	Mesh->GetNaniteSettings().bEnabled = true;
	for (const FMilModelSocket& Socket : Body.Sockets)
	{
		UStaticMeshSocket* MeshSocket = NewObject<UStaticMeshSocket>(Mesh);
		MeshSocket->SocketName = Socket.Name;
		MeshSocket->RelativeLocation = Socket.Location;
		Mesh->AddSocket(MeshSocket);
	}
	Mesh->Build(/*bSilent*/ true);
	Mesh->PostEditChange();
	FAssetRegistryModule::AssetCreated(Mesh);
	Package->MarkPackageDirty();
	if (!UEditorAssetLibrary::SaveLoadedAsset(Mesh, /*bOnlyIfIsDirty*/ false))
	{
		UE_LOG(LogMilSim, Error, TEXT("Grundkoerper %s: Speichern fehlgeschlagen"), *Spec.Id.ToString());
		return nullptr;
	}
	return Mesh;
}

FMilModelMeasure UMilModelEditorLibrary::InspectStaticMesh(UStaticMesh* Mesh, bool bLicensed)
{
	FMilModelMeasure Out;
	if (!Mesh)
	{
		return Out;
	}
	const FBox Box = Mesh->GetBoundingBox();
	Out.BoundsMin = Box.Min;
	Out.BoundsMax = Box.Max;
	for (const UStaticMeshSocket* Socket : Mesh->Sockets)
	{
		if (Socket)
		{
			FMilModelSocket Entry;
			Entry.Name = Socket->SocketName;
			Entry.Location = Socket->RelativeLocation;
			Out.Sockets.Add(Entry);
		}
	}
	// Darstellungsdaten: bei Nanite das Rueckfallmodell; die Quellgeometrie zaehlt die Beschreibung unten
	Out.Triangles = Mesh->GetNumTriangles(0);
	Out.FallbackTriangles = Out.Triangles;
	Out.MaterialSlots = Mesh->GetStaticMaterials().Num();
	Out.bNanite = Mesh->GetNaniteSettings().bEnabled;
	Out.bLicensed = bLicensed;

	// Texeldichte aus der Quellgeometrie (UV-Kanal 0)
	if (const FMeshDescription* Description = Mesh->GetMeshDescription(0))
	{
		Out.Triangles = Description->Triangles().Num();
		FStaticMeshConstAttributes Attributes(*Description);
		const TVertexAttributesConstRef<FVector3f> Positions = Attributes.GetVertexPositions();
		const TVertexInstanceAttributesConstRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
		if (UVs.GetNumChannels() > 0)
		{
			TArray<FVector3f> P;
			TArray<FVector2f> T;
			TArray<int32> I;
			for (const FTriangleID Triangle : Description->Triangles().GetElementIDs())
			{
				for (const FVertexInstanceID Instance : Description->GetTriangleVertexInstances(Triangle))
				{
					I.Add(P.Num());
					P.Add(Positions[Description->GetVertexInstanceVertex(Instance)]);
					T.Add(UVs.Get(Instance, 0));
				}
			}
			Out.TexelDensity = MilSim::ModelCheck::TexelDensity(P, T, I);
		}
	}
	return Out;
}

FMilModelCheckResult UMilModelEditorLibrary::CheckModel(const FMilModelMeasure& Measure, const FMilBaseBodySpec& Spec)
{
	return MilSim::ModelCheck::Check(Measure, Spec, FMilModelLimits());
}
