// Décor dispersé hors de la cuve jouable (pierres, fucus de fond) en Hierarchical Instanced Static Meshes.
// Un seul acteur, un composant HISM par mesh : des centaines d'objets pour quelques draw calls.
// Purement visuel : pas de collision, pas de simulation, jamais compté par l'écosystème.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DecorScatter.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

/** Une famille d'objets dispersés (ex. les 5 pierres), avec sa densité et sa plage d'échelle. */
USTRUCT(BlueprintType)
struct FDecorScatterLayer
{
	GENERATED_BODY()

	/** Variantes tirées au hasard pour chaque instance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor")
	TArray<TObjectPtr<UStaticMesh>> Meshes;

	/** DECOR_NOMBRE : nombre d'instances visé [0–2000] (les points hors sol ou dans la zone exclue sont abandonnés). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "0", UIMax = "2000"))
	int32 Count = 60;

	/** DECOR_ECHELLE : échelle uniforme min et max de chaque instance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "0.01"))
	FVector2D ScaleRange = FVector2D(0.8, 1.6);

	/** Incline l'instance selon la pente du sol (pierres) ; sinon elle reste verticale (fucus). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor")
	bool bAlignToGround = true;

	/** Enfoncement [cm, avant échelle] dans le sol, pour que la base ne flotte pas. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "0"))
	float SinkDepth = 10.f;
};

UCLASS()
class FIH2_API ADecorScatter : public AActor
{
	GENERATED_BODY()

public:
	ADecorScatter();

	/** Familles d'objets à disperser (données : à régler dans l'instance placée ou un Blueprint enfant). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor")
	TArray<FDecorScatterLayer> ScatterLayers;

	/** DECOR_RAYON_EXT [cm] : demi-côté du carré où l'on disperse, centré sur l'acteur. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "100"))
	float OuterHalfExtent = 30000.f;

	/** DECOR_RAYON_INT [cm] : demi-côté du carré laissé vide (la cuve jouable et sa bordure). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "0"))
	float InnerHalfExtent = 9800.f;

	/** Hauteur [cm] au-dessus et au-dessous de l'acteur du tracé qui cherche le sol. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor", meta = (ClampMin = "100"))
	float TraceHalfHeight = 20000.f;

	/** Graine : même valeur = même disposition (le décor ne change pas d'une ouverture de la carte à l'autre). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decor")
	int32 Seed = 1;

	/** Reconstruit les instances (bouton dans le panneau Détails). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Decor")
	void Rebuild();

	virtual void OnConstruction(const FTransform& Transform) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Decor")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> MeshComponents;

	UHierarchicalInstancedStaticMeshComponent* GetOrCreateComponent(UStaticMesh* Mesh);
};
