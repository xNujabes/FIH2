#include "Inanimate/DecorScatter.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

ADecorScatter::ADecorScatter()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;
}

void ADecorScatter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

UHierarchicalInstancedStaticMeshComponent* ADecorScatter::GetOrCreateComponent(UStaticMesh* Mesh)
{
	for (UHierarchicalInstancedStaticMeshComponent* Comp : MeshComponents)
	{
		if (IsValid(Comp) && Comp->GetStaticMesh() == Mesh)
		{
			return Comp;
		}
	}
	UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
	// Créé par la construction : détruit et recréé à chaque reconstruction, sans doublon.
	Comp->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Comp->SetStaticMesh(Mesh);
	Comp->SetMobility(EComponentMobility::Static);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetGenerateOverlapEvents(false);
	Comp->SetCanEverAffectNavigation(false);
	Comp->SetupAttachment(RootComponent);
	Comp->RegisterComponent();
	AddInstanceComponent(Comp);
	MeshComponents.Add(Comp);
	return Comp;
}

void ADecorScatter::Rebuild()
{
	// Détruit TOUS les HISM de l'acteur, pas seulement ceux de MeshComponents (transitoire) : ceux relus depuis la
	// carte sauvegardée n'y figurent pas et s'empilaient en doublons à chaque reconstruction.
	TArray<UHierarchicalInstancedStaticMeshComponent*> Existing;
	GetComponents<UHierarchicalInstancedStaticMeshComponent>(Existing);
	for (UHierarchicalInstancedStaticMeshComponent* Comp : Existing)
	{
		if (IsValid(Comp))
		{
			RemoveInstanceComponent(Comp);
			Comp->DestroyComponent();
		}
	}
	MeshComponents.Reset();

	UWorld* World = GetWorld();
	if (!World || OuterHalfExtent <= InnerHalfExtent)
	{
		return;
	}

	FRandomStream Stream(Seed);
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(DecorScatter), true, this);
	const FVector Center = GetActorLocation();

	// Chaque famille tire d'abord toutes ses positions : ajouter une famille ne déplace pas les autres.
	for (int32 LayerIndex = 0; LayerIndex < ScatterLayers.Num(); ++LayerIndex)
	{
		const FDecorScatterLayer& Layer = ScatterLayers[LayerIndex];
		TArray<UStaticMesh*> Meshes;
		for (const TObjectPtr<UStaticMesh>& Mesh : Layer.Meshes)
		{
			if (Mesh)
			{
				Meshes.Add(Mesh.Get());
			}
		}
		if (Meshes.Num() == 0)
		{
			continue;
		}

		FRandomStream LayerStream(Stream.RandHelper(MAX_int32) + LayerIndex);
		for (int32 i = 0; i < Layer.Count; ++i)
		{
			const FVector2D Offset(LayerStream.FRandRange(-OuterHalfExtent, OuterHalfExtent),
				LayerStream.FRandRange(-OuterHalfExtent, OuterHalfExtent));
			UStaticMesh* Mesh = Meshes[LayerStream.RandRange(0, Meshes.Num() - 1)];
			const float Scale = LayerStream.FRandRange(Layer.ScaleRange.X, FMath::Max(Layer.ScaleRange.X, Layer.ScaleRange.Y));
			const float Yaw = LayerStream.FRandRange(0.f, 360.f);

			// Zone de jeu laissée vide.
			if (FMath::Abs(Offset.X) < InnerHalfExtent && FMath::Abs(Offset.Y) < InnerHalfExtent)
			{
				continue;
			}

			const FVector Start = Center + FVector(Offset.X, Offset.Y, TraceHalfHeight);
			const FVector End = Center + FVector(Offset.X, Offset.Y, -TraceHalfHeight);
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, TraceParams))
			{
				continue;
			}

			const FVector Up = Layer.bAlignToGround ? Hit.ImpactNormal : FVector::UpVector;
			FQuat Rot = FQuat::FindBetweenNormals(FVector::UpVector, Up) * FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw));
			const FVector Location = Hit.ImpactPoint - Up * Layer.SinkDepth * Scale;
			const FTransform WorldXf(Rot, Location, FVector(Scale));
			GetOrCreateComponent(Mesh)->AddInstance(WorldXf, /*bWorldSpace*/ true);
		}
	}
}
