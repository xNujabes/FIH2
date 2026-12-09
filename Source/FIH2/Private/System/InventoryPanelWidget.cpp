#include "System/InventoryPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "System/InventorySubsystem.h"
#include "System/MouseController.h"

#define LOCTEXT_NAMESPACE "FIH2Inventory"

namespace
{
	// Tailles du panneau [px à l'échelle DPI 1]. Valeurs d'interface, pas d'équilibre.
	constexpr float SlotWidth = 104.f;
	constexpr float SlotHeight = 112.f;
	constexpr float IconSize = 48.f;

	void SetInventoryFontSize(UTextBlock* Text, int32 Size)
	{
		if (!Text)
		{
			return;
		}
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Text->SetFont(Font);
	}
}

// ============================================================================ Bouton

bool UInventorySlotWidget::Initialize()
{
	const bool bSuperInitialized = Super::Initialize();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultTree();
	}
	return bSuperInitialized;
}

void UInventorySlotWidget::BuildDefaultTree()
{
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SlotSize"));
	Size->SetWidthOverride(SlotWidth);
	Size->SetHeightOverride(SlotHeight);
	WidgetTree->RootWidget = Size;

	Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetPadding(FMargin(6.f));
	Background->SetHorizontalAlignment(HAlign_Fill);
	Background->SetVerticalAlignment(VAlign_Fill);
	Size->SetContent(Background);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Background->SetContent(Column);

	IconImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Icon"));
	IconImage->SetDesiredSizeOverride(FVector2D(IconSize, IconSize));
	if (UVerticalBoxSlot* IconSlot = Column->AddChildToVerticalBox(IconImage))
	{
		IconSlot->SetHorizontalAlignment(HAlign_Center);
	}

	NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Name"));
	SetInventoryFontSize(NameText, 12);
	NameText->SetJustification(ETextJustify::Center);
	NameText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* NameSlot = Column->AddChildToVerticalBox(NameText))
	{
		NameSlot->SetHorizontalAlignment(HAlign_Center);
		NameSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	}

	CountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Count"));
	SetInventoryFontSize(CountText, 16);
	CountText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* CountSlot = Column->AddChildToVerticalBox(CountText))
	{
		CountSlot->SetHorizontalAlignment(HAlign_Center);
		CountSlot->SetVerticalAlignment(VAlign_Bottom);
		CountSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
}

void UInventorySlotWidget::Setup(UInventoryPanelWidget* InPanel, int32 InEntryIndex, const FText& InName, UTexture2D* InIcon)
{
	Panel = InPanel;
	EntryIndex = InEntryIndex;
	if (NameText)
	{
		NameText->SetText(InName);
	}
	if (IconImage)
	{
		if (InIcon)
		{
			IconImage->SetBrushFromTexture(InIcon);
			IconImage->SetDesiredSizeOverride(FVector2D(IconSize, IconSize));
			IconImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			IconImage->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UInventorySlotWidget::Refresh(int32 Remaining, bool bIsHeld)
{
	bAvailable = Remaining > 0;
	const UInventoryPanelWidget* PanelPtr = Panel.Get();
	if (CountText)
	{
		CountText->SetText(FText::Format(LOCTEXT("SlotCount", "× {0}"), FText::AsNumber(Remaining)));
	}
	if (Background && PanelPtr)
	{
		Background->SetBrushColor(bIsHeld ? PanelPtr->HeldSlotColor : PanelPtr->SlotColor);
	}
	SetRenderOpacity(bAvailable || bIsHeld ? 1.f : (PanelPtr ? PanelPtr->EmptySlotOpacity : 0.35f));
	SetToolTipText(bAvailable ? FText::GetEmpty() : LOCTEXT("SlotEmpty", "Épuisé"));
}

FReply UInventorySlotWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	if (UInventoryPanelWidget* PanelPtr = Panel.Get())
	{
		PanelPtr->HandleSlotPressed(EntryIndex);
	}
	// Géré sans capturer la souris : le relâchement est suivi par le contrôleur (glisser-déposer vers la cuve).
	return FReply::Handled();
}

// ============================================================================ Panneau

bool UInventoryPanelWidget::Initialize()
{
	const bool bSuperInitialized = Super::Initialize();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultTree();
	}
	return bSuperInitialized;
}

void UInventoryPanelWidget::BuildDefaultTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible); // ne bloque pas les clics sur la cuve
	WidgetTree->RootWidget = Root;

	// Bas-centre : le bas-gauche est au HUD, le bas-droite au panneau d'infos, le haut au tutoriel.
	PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	PanelBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.35f));
	PanelBorder->SetPadding(FMargin(10.f, 8.f));
	if (UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(PanelBorder))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PanelSlot->SetPosition(FVector2D(0.f, -24.f));
		PanelSlot->SetAutoSize(true);
	}

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	PanelBorder->SetContent(Column);

	UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Hint"));
	Hint->SetText(LOCTEXT("PanelHint", "Clic : prendre, puis clic dans la cuve pour poser (ou glisser-déposer). Molette : distance. Un objet posé est définitif."));
	SetInventoryFontSize(Hint, 11);
	Hint->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.8f, 0.85f, 1.f)));
	if (UVerticalBoxSlot* HintSlot = Column->AddChildToVerticalBox(Hint))
	{
		HintSlot->SetHorizontalAlignment(HAlign_Center);
		HintSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}

	SlotRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SlotRow"));
	if (UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(SlotRow))
	{
		RowSlot->SetHorizontalAlignment(HAlign_Center);
	}
}

void UInventoryPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BuildSlots();

	if (UInventorySubsystem* Inventory = UInventorySubsystem::Get(this))
	{
		InventoryChangedHandle = Inventory->OnInventoryChanged.AddUObject(this, &UInventoryPanelWidget::RefreshSlots);
	}
	if (AMouseController* Controller = Cast<AMouseController>(GetOwningPlayer()))
	{
		PlacementChangedHandle = Controller->OnPlacementChanged.AddUObject(this, &UInventoryPanelWidget::RefreshSlots);
	}
	RefreshSlots();
}

void UInventoryPanelWidget::NativeDestruct()
{
	if (UInventorySubsystem* Inventory = UInventorySubsystem::Get(this))
	{
		Inventory->OnInventoryChanged.Remove(InventoryChangedHandle);
	}
	if (AMouseController* Controller = Cast<AMouseController>(GetOwningPlayer()))
	{
		Controller->OnPlacementChanged.Remove(PlacementChangedHandle);
	}
	InventoryChangedHandle.Reset();
	PlacementChangedHandle.Reset();
	Super::NativeDestruct();
}

void UInventoryPanelWidget::BuildSlots()
{
	if (!SlotRow)
	{
		return;
	}
	SlotRow->ClearChildren();
	Slots.Reset();

	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	if (!Inventory)
	{
		return;
	}
	const TArray<FInventoryEntry>& Entries = Inventory->GetEntries();
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const FInventoryEntry& Entry = Entries[Index];
		UInventorySlotWidget* SlotWidget = CreateWidget<UInventorySlotWidget>(GetOwningPlayer(), UInventorySlotWidget::StaticClass());
		if (!SlotWidget)
		{
			Slots.Add(nullptr); // garde l'alignement index de bouton = index de ligne
			continue;
		}
		const FText Name = Entry.DisplayName.IsEmpty() ? FText::FromName(Entry.Id) : Entry.DisplayName;
		SlotWidget->Setup(this, Index, Name, Entry.Icon.LoadSynchronous());
		if (UHorizontalBoxSlot* RowSlot = SlotRow->AddChildToHorizontalBox(SlotWidget))
		{
			RowSlot->SetPadding(FMargin(4.f, 0.f));
		}
		Slots.Add(SlotWidget);
	}
}

void UInventoryPanelWidget::RefreshSlots()
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const AMouseController* Controller = Cast<AMouseController>(GetOwningPlayer());
	const int32 HeldIndex = Controller ? Controller->GetPlacingEntryIndex() : INDEX_NONE;
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (UInventorySlotWidget* SlotWidget = Slots[Index])
		{
			SlotWidget->Refresh(Inventory ? Inventory->GetRemaining(Index) : 0, Index == HeldIndex);
		}
	}
}

bool UInventoryPanelWidget::IsCursorOverPanel() const
{
	return PanelBorder && PanelBorder->IsHovered();
}

void UInventoryPanelWidget::HandleSlotPressed(int32 EntryIndex)
{
	AMouseController* Controller = Cast<AMouseController>(GetOwningPlayer());
	if (!Controller)
	{
		return;
	}
	// Re-clic sur l'objet déjà tenu : on le range (rien n'a été décompté).
	if (Controller->GetPlacingEntryIndex() == EntryIndex)
	{
		Controller->CancelInventoryPlacement();
		return;
	}
	Controller->BeginInventoryPlacement(EntryIndex);
}

#undef LOCTEXT_NAMESPACE
