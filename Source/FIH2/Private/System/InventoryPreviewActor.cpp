#include "System/InventoryPreviewActor.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "System/MaterialAnimParams.h"

namespace
{
	/** Repère de secours quand la classe n'a aucun mesh statique (et qu'aucun PreviewMesh n'est renseigné). */
	const TCHAR* FallbackMeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
}

AInventoryPreviewActor::AInventoryPreviewActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* AInventoryPreviewActor::AddPreviewMesh(UStaticMesh* Mesh, const FTransform& RelativeTransform)
{
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
	Comp->SetStaticMesh(Mesh);
	Comp->SetMobility(EComponentMobility::Movable);
	// Inanimé : ni collision (les tracés de la souris le traversent), ni physique, ni ombre portée parasite.
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetSimulatePhysics(false);
	Comp->SetGenerateOverlapEvents(false);
	Comp->SetupAttachment(RootComponent);
	Comp->SetRelativeTransform(RelativeTransform);
	Comp->RegisterComponent();
	AddInstanceComponent(Comp);
	// Tenu = inanimé : le WPO des matériaux (nage, ondulation, idle de l'embryon) est coupé.
	FIH2MaterialCPD::Set(Comp, FIH2MaterialCPD::AnimEnabled, 0.f);

	LocalBounds += Mesh->GetBoundingBox().TransformBy(RelativeTransform);
	return Comp;
}

void AInventoryPreviewActor::BuildFrom(TSubclassOf<AActor> ActorClass, UStaticMesh* OverrideMesh, const FVector& PreviewScale, UMaterialInterface* OverlayMaterial,
	UStaticMesh* RootMeshVariant)
{
	LocalBounds = FBox(ForceInit);
	TArray<UStaticMeshComponent*> Built;

	if (OverrideMesh)
	{
		Built.Add(AddPreviewMesh(OverrideMesh, FTransform::Identity));
	}
	else if (ActorClass)
	{
		const AActor* CDO = ActorClass->GetDefaultObject<AActor>();
		const USceneComponent* CDORoot = CDO ? CDO->GetRootComponent() : nullptr;
		// Rotation et échelle de la racine de la classe : le vrai acteur les aura aussi une fois posé
		// (SpawnActor compose la transformation de la racine du modèle avec celle demandée).
		const FTransform RootTransform = CDORoot
			? FTransform(CDORoot->GetRelativeRotation(), FVector::ZeroVector, CDORoot->GetRelativeScale3D())
			: FTransform::Identity;

		// 1) Composants natifs (C++) du CDO, réglages du Blueprint compris (mesh choisi dans BP_Fish, etc.).
		TArray<UStaticMeshComponent*> NativeMeshes;
		if (CDO)
		{
			CDO->GetComponents<UStaticMeshComponent>(NativeMeshes);
		}
		for (const UStaticMeshComponent* Template : NativeMeshes)
		{
			if (!Template || !Template->GetStaticMesh() || !Template->IsVisible())
			{
				continue;
			}
			// Transformation relative à la racine : on remonte la chaîne d'attache (la racine elle-même = identité).
			FTransform Relative = Template == CDORoot ? FTransform::Identity : Template->GetRelativeTransform();
			for (const USceneComponent* Parent = Template->GetAttachParent(); Parent && Parent != CDORoot; Parent = Parent->GetAttachParent())
			{
				Relative = Relative * Parent->GetRelativeTransform();
			}
			Relative = Relative * RootTransform;
			// La racine peut recevoir la variante tirée ; elle garde alors ses propres matériaux.
			const bool bUseVariant = RootMeshVariant && Template == CDORoot;
			if (UStaticMeshComponent* Comp = AddPreviewMesh(bUseVariant ? RootMeshVariant : Template->GetStaticMesh().Get(), Relative))
			{
				for (int32 Index = 0; !bUseVariant && Index < Template->GetNumMaterials(); ++Index)
				{
					Comp->SetMaterial(Index, Template->GetMaterial(Index));
				}
				Built.Add(Comp);
			}
		}

		// 2) Composants ajoutés dans les Blueprints (Simple Construction Script), de la classe et de ses parents.
		for (UClass* Class = ActorClass; Class; Class = Class->GetSuperClass())
		{
			const UBlueprintGeneratedClass* BPClass = Cast<UBlueprintGeneratedClass>(Class);
			const USimpleConstructionScript* SCS = BPClass ? BPClass->SimpleConstructionScript.Get() : nullptr;
			if (!SCS)
			{
				continue;
			}
			for (USCS_Node* Node : SCS->GetAllNodes())
			{
				const UStaticMeshComponent* Template = Node ? Cast<UStaticMeshComponent>(Node->ComponentTemplate) : nullptr;
				if (!Template || !Template->GetStaticMesh() || !Template->IsVisible())
				{
					continue;
				}
				FTransform Relative = Template->GetRelativeTransform();
				for (USCS_Node* ParentNode = SCS->FindParentNode(Node); ParentNode; ParentNode = SCS->FindParentNode(ParentNode))
				{
					if (const USceneComponent* ParentTemplate = Cast<USceneComponent>(ParentNode->ComponentTemplate))
					{
						Relative = Relative * ParentTemplate->GetRelativeTransform();
					}
				}
				Relative = Relative * RootTransform;
				if (UStaticMeshComponent* Comp = AddPreviewMesh(Template->GetStaticMesh(), Relative))
				{
					for (int32 Index = 0; Index < Template->GetNumMaterials(); ++Index)
					{
						Comp->SetMaterial(Index, Template->GetMaterial(Index));
					}
					Built.Add(Comp);
				}
			}
		}
	}

	if (Built.Num() == 0)
	{
		Built.Add(AddPreviewMesh(LoadObject<UStaticMesh>(nullptr, FallbackMeshPath), FTransform::Identity));
	}

	if (OverlayMaterial)
	{
		for (UStaticMeshComponent* Comp : Built)
		{
			if (Comp)
			{
				Comp->SetOverlayMaterial(OverlayMaterial);
			}
		}
	}

	SetActorScale3D(PreviewScale);
	BottomOffset = LocalBounds.IsValid ? FMath::Max(0.f, -LocalBounds.Min.Z * PreviewScale.Z) : 0.f;
}
