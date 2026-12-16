// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "System/Interactable.h"
#include "System/MaterialAnimParams.h"
#include "Inanimate.generated.h"


/**
 * 
 */


UCLASS(Abstract)
class FIH2_API AInanimate : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AInanimate();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* Mesh;

	/**
	 * Variantes de mesh de l'objet (pierres, grains, fucus...). À l'apparition, l'une d'elles est tirée au hasard
	 * et remplace le mesh racine. Vide = le mesh du Blueprint est gardé. La liste vit dans le Blueprint (données).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inanimate|Variants")
	TArray<TObjectPtr<UStaticMesh>> MeshVariants;

	/** Tirer une variante au BeginPlay si aucune n'a été imposée (décocher pour garder le mesh d'un acteur placé à la main). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inanimate|Variants")
	bool bRandomVariantOnBeginPlay = true;

	/** Animation WPO du mesh racine, rejouée par la surbrillance (M_SelectionOverlay). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inanimate|Rendering")
	EMaterialWPOType MaterialWPOType = EMaterialWPOType::None;

	/** Impose une variante (ex. celle montrée dans l'aperçu d'inventaire). À appeler avant BeginPlay pour éviter le tirage. */
	UFUNCTION(BlueprintCallable, Category = "Inanimate|Variants")
	void ApplyMeshVariant(UStaticMesh* Variant);

	/** Tire une variante de la classe (lue sur son objet par défaut) ; nullptr si la classe n'en a pas. */
	static UStaticMesh* PickRandomMeshVariant(TSubclassOf<AActor> ActorClass);

protected:
	virtual void BeginPlay() override;

private:
	/** Vrai dès qu'une variante a été appliquée : BeginPlay n'en tire plus. */
	bool bMeshVariantApplied = false;
};
