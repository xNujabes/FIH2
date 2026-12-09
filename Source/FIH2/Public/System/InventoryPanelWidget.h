// Panneau d'inventaire limité (US-45), en bas au centre de l'écran.
// Un bouton par ligne de ULevelConfig::Inventory : icône, nom, quantité restante ; grisé à 0.
// Appui sur un bouton : l'objet apparaît déjà tenu sous le curseur (AMouseController::BeginInventoryPlacement).
//   - relâché sans glisser : l'objet reste tenu, un clic dans la cuve le pose ;
//   - glissé puis relâché dans la cuve : il est posé à cet endroit (glisser-déposer).
// Re-cliquer le bouton de l'objet tenu l'annule (rien n'est décompté tant que rien n'est posé).
// L'arbre de widgets est construit en C++ (aucun WBP requis), comme le menu et le panneau du tutoriel.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InventoryPanelWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UInventoryPanelWidget;
class UTextBlock;
class UTexture2D;

/** Un bouton de l'inventaire. Réagit à l'appui (pas au relâchement) pour permettre le glisser-déposer. */
UCLASS()
class FIH2_API UInventorySlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	void Setup(UInventoryPanelWidget* InPanel, int32 InEntryIndex, const FText& InName, UTexture2D* InIcon);
	/** Met à jour la quantité affichée et l'état (grisé à 0, surligné si c'est l'objet tenu). */
	void Refresh(int32 Remaining, bool bIsHeld);

protected:
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void BuildDefaultTree();

	TWeakObjectPtr<UInventoryPanelWidget> Panel;
	int32 EntryIndex = INDEX_NONE;
	bool bAvailable = true;

	UPROPERTY(Transient) TObjectPtr<UBorder> Background;
	UPROPERTY(Transient) TObjectPtr<UImage> IconImage;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CountText;
};

UCLASS()
class FIH2_API UInventoryPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	/** Le curseur est-il sur le panneau ? (Un glisser relâché ici annule au lieu de poser.) */
	bool IsCursorOverPanel() const;

	/** Appelé par un bouton à l'appui gauche. */
	void HandleSlotPressed(int32 EntryIndex);

	/** Recalcule quantités et surbrillance (inventaire ou objet tenu changés). */
	void RefreshSlots();

	// ---------------------------------------------------------------- Style (modifiable dans un WBP enfant)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory|Style")
	FLinearColor SlotColor = FLinearColor(0.02f, 0.05f, 0.08f, 0.82f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory|Style")
	FLinearColor HeldSlotColor = FLinearColor(0.05f, 0.45f, 0.5f, 0.9f);

	/** Opacité d'un bouton épuisé (quantité 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory|Style", meta = (ClampMin = "0", ClampMax = "1"))
	float EmptySlotOpacity = 0.35f;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildDefaultTree();
	void BuildSlots();

	UPROPERTY(Transient) TObjectPtr<UBorder> PanelBorder;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> SlotRow;
	UPROPERTY(Transient) TArray<TObjectPtr<UInventorySlotWidget>> Slots;

	FDelegateHandle InventoryChangedHandle;
	FDelegateHandle PlacementChangedHandle;
};
