// Aperçu d'un objet tenu depuis l'inventaire (US-45).
// Purement visuel : des meshes statiques sans collision, sans physique, sans IA ni tick. L'objet reste donc
// « inanimé » tant qu'il est tenu ; le vrai acteur n'est créé qu'au moment de poser (voir AMouseController).
// Il est ignoré par la simulation : UEcosystemSubsystem ne suit que AFish, AKelp, AFood et AFishEgg.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InventoryPreviewActor.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS(NotBlueprintable)
class FIH2_API AInventoryPreviewActor : public AActor
{
	GENERATED_BODY()

public:
	AInventoryPreviewActor();

	/**
	 * Construit l'aperçu de ActorClass : reprend ses meshes statiques par défaut (C++ et Blueprint),
	 * ou OverrideMesh s'il est renseigné. Sans mesh trouvé, une sphère sert de repère.
	 * OverlayMaterial (optionnel) signale que l'objet est tenu (même surbrillance que la sélection).
	 */
	void BuildFrom(TSubclassOf<AActor> ActorClass, UStaticMesh* OverrideMesh, const FVector& PreviewScale, UMaterialInterface* OverlayMaterial);

	/** Distance [cm] entre l'origine de l'aperçu et le bas de ses meshes : sert à le poser sur le sol visé sans l'y enfoncer. */
	float GetBottomOffset() const { return BottomOffset; }

private:
	UStaticMeshComponent* AddPreviewMesh(UStaticMesh* Mesh, const FTransform& RelativeTransform);

	float BottomOffset = 0.f;
	FBox LocalBounds = FBox(ForceInit);
};
