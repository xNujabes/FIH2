// Sous-système d'inventaire limité (US-45).
// Lit la liste du niveau dans ULevelConfig::Inventory (via UEcosystemSubsystem) et tient les quantités restantes.
// Il ne pose rien lui-même : AMouseController affiche l'aperçu tenu et demande Consume() au moment de poser.
// Règles : un objet n'est décompté qu'une fois posé ; un objet posé ne revient jamais ; les poissons nés en jeu
// (œufs, alevins) ne passent pas par ici et ne consomment donc rien.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "System/InventoryTypes.h"
#include "InventorySubsystem.generated.h"

class AActor;

DECLARE_MULTICAST_DELEGATE(FOnInventoryChangedNative);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInventoryItemPlaced, FName, EntryId, AActor*, PlacedActor);

UCLASS()
class FIH2_API UInventorySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Raccourci : le sous-système du monde de WorldContext (nullptr hors monde de jeu). */
	static UInventorySubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Lignes valides de l'inventaire du niveau (classe renseignée), dans l'ordre du Data Asset. */
	const TArray<FInventoryEntry>& GetEntries() const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetEntryCount() const { return GetEntries().Num(); }

	/** Le niveau a-t-il un inventaire ? (Le tutoriel n'en a pas.) */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool HasInventory() const { return GetEntries().Num() > 0; }

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetRemaining(int32 EntryIndex) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool CanTake(int32 EntryIndex) const { return GetRemaining(EntryIndex) > 0; }

	/** Décompte un exemplaire posé (appelé par le contrôleur au moment de poser). false si plus rien. */
	bool Consume(int32 EntryIndex, AActor* PlacedActor);

	/** Natif : quantités changées (le panneau se rafraîchit). */
	FOnInventoryChangedNative OnInventoryChanged;

	/** Un objet vient d'être posé depuis l'inventaire (point d'accroche : sons, tutoriel, statistiques). */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FOnInventoryItemPlaced OnItemPlaced;

private:
	/** Lit la liste dans la config du niveau, une seule fois (la config est connue dès le début du monde). */
	void EnsureLoaded() const;

	mutable bool bLoaded = false;
	mutable TArray<FInventoryEntry> Entries;
	mutable TArray<int32> Remaining;
};
