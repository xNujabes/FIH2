// Inventaire limité d'un niveau (US-45) : types de données partagés par la config du niveau,
// le sous-système d'inventaire, le contrôleur et le panneau d'inventaire.
// Tout est éditable dans le Data Asset du niveau (ULevelConfig::Inventory) : aucun code à toucher pour changer
// la liste ou les quantités, en niveau comme en mode libre (US-46).

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "UObject/SoftObjectPtr.h"
#include "InventoryTypes.generated.h"

class AActor;
class UStaticMesh;
class UTexture2D;

/** Une ligne d'inventaire : un objet ou une entité plaçable, en quantité limitée. */
USTRUCT(BlueprintType)
struct FIH2_API FInventoryEntry
{
	GENERATED_BODY()

	/** Identifiant stable de la ligne (ex. Fish, Kelp, Stone). Sert aux logs et aux futurs déblocages (US-48). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	FName Id;

	/** Nom affiché dans le panneau d'inventaire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	FText DisplayName;

	/** Classe posée dans la cuve (BP_Fish, BP_Kelp, BP_Stone...). Doit implémenter IInteractable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	TSubclassOf<AActor> ActorClass;

	/** QUANTITE_<ID> : nombre d'exemplaires plaçables dans la partie. Un objet posé ne revient jamais. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ClampMin = "0", UIMax = "50"))
	int32 Quantity = 1;

	/** Icône du bouton (vide = le nom seul est affiché). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	TSoftObjectPtr<UTexture2D> Icon;

	/**
	 * Aperçu tenu sous le curseur. Vide = reprend les meshes statiques de la classe (cas général).
	 * À renseigner pour une classe sans mesh statique (ex. un fruit en Geometry Collection).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory|Preview")
	TObjectPtr<UStaticMesh> PreviewMesh;

	/** Échelle de l'aperçu (ex. un kelp apparaît petit puis pousse : aperçu à son échelle de départ). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory|Preview")
	FVector PreviewScale = FVector::OneVector;

	bool IsValidEntry() const { return ActorClass != nullptr; }
};
