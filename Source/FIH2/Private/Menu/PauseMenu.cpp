#include "Menu/PauseMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Menu/LevelCatalog.h"
#include "Menu/MenuTheme.h"
#include "MenuWidgetHelpers.h"
#include "System/FIH2ProgressionSubsystem.h"

#define LOCTEXT_NAMESPACE "FIH2Menu"

DEFINE_LOG_CATEGORY_STATIC(LogFIH2Pause, Log, All);

// ====================================================================== Racine

TSubclassOf<UMenuScreenWidget> UPauseMenuRootWidget::GetInitialScreenClass() const
{
	return UPauseMenuScreen::StaticClass();
}

FLinearColor UPauseMenuRootWidget::GetBackdropColor() const
{
	return UMenuTheme::Get().PauseBackdropColor;
}

void UPauseMenuRootWidget::PrepareForLevelChange()
{
	OnLeavingLevel.Broadcast();
}

FReply UPauseMenuRootWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Start (manette) referme aussi la pause. Échap est traité par la racine (retour) : sur l'écran de pause,
	// UPauseMenuScreen::HandleBack reprend la partie ; dans un sous-écran (Réglages), il revient à la pause.
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Gamepad_Special_Right)
	{
		if (!InKeyEvent.IsRepeat() && Cast<UPauseMenuScreen>(GetCurrentScreen()))
		{
			RequestResume();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UPauseMenuRootWidget::RequestResume()
{
	if (IsInputLocked())
	{
		return;
	}
	OnResumeRequested.Broadcast();
}

void UPauseMenuRootWidget::RequestRestart()
{
	TWeakObjectPtr<UPauseMenuRootWidget> WeakThis(this);
	ShowConfirm(
		LOCTEXT("RestartTitle", "Recommencer le niveau ?"),
		LOCTEXT("RestartMessage", "L'aquarium repart de son état de départ. Tout ce qui s'est passé depuis le début du niveau sera perdu."),
		LOCTEXT("RestartConfirm", "Recommencer"),
		LOCTEXT("RestartCancel", "Annuler"),
		[WeakThis]()
		{
			if (!WeakThis.IsValid())
			{
				return;
			}
			// Nom court de la carte courante (sans le préfixe PIE) : rechargement complet, simulation comprise.
			const FString MapName = UGameplayStatics::GetCurrentLevelName(WeakThis.Get(), true);
			UE_LOG(LogFIH2Pause, Log, TEXT("Recommencer : rechargement de %s."), *MapName);
			WeakThis->LaunchWithFade([WeakThis, MapName]()
			{
				if (WeakThis.IsValid())
				{
					UGameplayStatics::OpenLevel(WeakThis.Get(), FName(*MapName));
				}
			});
		});
}

void UPauseMenuRootWidget::RequestMainMenu()
{
	TWeakObjectPtr<UPauseMenuRootWidget> WeakThis(this);
	ShowConfirm(
		LOCTEXT("LeaveTitle", "Retourner au menu principal ?"),
		LOCTEXT("LeaveMessage", "La partie en cours sera perdue. Votre progression et vos réglages restent enregistrés."),
		LOCTEXT("LeaveConfirm", "Menu principal"),
		LOCTEXT("LeaveCancel", "Rester"),
		[WeakThis]()
		{
			if (!WeakThis.IsValid())
			{
				return;
			}
			WeakThis->LaunchWithFade([WeakThis]()
			{
				if (!WeakThis.IsValid())
				{
					return;
				}
				if (UFIH2ProgressionSubsystem* Progression = UFIH2ProgressionSubsystem::Get(WeakThis.Get()))
				{
					Progression->ReturnToMainMenu(WeakThis.Get());
				}
			});
		});
}

// ====================================================================== Écran de pause

UPauseMenuRootWidget* UPauseMenuScreen::GetPauseRoot() const
{
	return Cast<UPauseMenuRootWidget>(GetRoot());
}

void UPauseMenuScreen::BuildScreen()
{
	const UMenuTheme& Theme = UMenuTheme::Get();

	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = RootOverlay;

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
	PanelSize->SetWidthOverride(Theme.PauseMenuWidth);
	if (UOverlaySlot* PanelSlot = RootOverlay->AddChildToOverlay(PanelSize))
	{
		PanelSlot->SetHorizontalAlignment(HAlign_Center);
		PanelSlot->SetVerticalAlignment(VAlign_Center);
	}

	UBorder* Panel = MakePanel(TEXT("Panel"));
	PanelSize->SetContent(Panel);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Panel->SetContent(Column);

	UTextBlock* Heading = FIH2Menu::MakeText(WidgetTree, LOCTEXT("PauseHeading", "Pause"), Theme.HeadingFontSize, Theme.TextColor, true, TEXT("HeadingText"));
	if (UVerticalBoxSlot* HeadingSlot = Column->AddChildToVerticalBox(Heading))
	{
		HeadingSlot->SetHorizontalAlignment(HAlign_Center);
	}

	// Nom du niveau, rempli à l'affichage (vide hors catalogue).
	LevelNameText = FIH2Menu::MakeText(WidgetTree, FText::GetEmpty(), Theme.BodyFontSize, Theme.TextMutedColor, false, TEXT("LevelNameText"));
	if (UVerticalBoxSlot* LevelSlot = Column->AddChildToVerticalBox(LevelNameText))
	{
		LevelSlot->SetHorizontalAlignment(HAlign_Center);
		LevelSlot->SetPadding(FMargin(0.f, 0.f, 0.f, Theme.PanelPadding * 0.75f));
	}

	auto AddButton = [this, Column, &Theme](const FText& Label, bool bAccent, FName Name) -> UMenuButtonWidget*
	{
		UMenuButtonWidget* Button = MakeButton(Label, bAccent, Name);
		if (UVerticalBoxSlot* ButtonSlot = Column->AddChildToVerticalBox(Button))
		{
			ButtonSlot->SetHorizontalAlignment(HAlign_Center);
			ButtonSlot->SetPadding(FMargin(0.f, 0.f, 0.f, Theme.ButtonSpacing));
		}
		StaggerWidgets.Add(Button);
		return Button;
	};

	UMenuButtonWidget* ResumeButton = AddButton(LOCTEXT("Resume", "Reprendre"), true, TEXT("ResumeButton"));
	UMenuButtonWidget* SettingsButton = AddButton(LOCTEXT("PauseSettings", "Réglages"), false, TEXT("SettingsButton"));
	UMenuButtonWidget* RestartButton = AddButton(LOCTEXT("Restart", "Recommencer"), false, TEXT("RestartButton"));
	UMenuButtonWidget* MenuButton = AddButton(LOCTEXT("MainMenu", "Menu principal"), false, TEXT("MainMenuButton"));

	ResumeButton->OnClicked.AddWeakLambda(this, [this]()
	{
		if (UPauseMenuRootWidget* PauseRoot = GetPauseRoot()) { PauseRoot->RequestResume(); }
	});
	SettingsButton->OnClicked.AddWeakLambda(this, [this]()
	{
		if (UMainMenuRootWidget* RootWidget = GetRoot()) { RootWidget->PushScreen(USettingsScreen::StaticClass()); }
	});
	RestartButton->OnClicked.AddWeakLambda(this, [this]()
	{
		if (UPauseMenuRootWidget* PauseRoot = GetPauseRoot()) { PauseRoot->RequestRestart(); }
	});
	MenuButton->OnClicked.AddWeakLambda(this, [this]()
	{
		if (UPauseMenuRootWidget* PauseRoot = GetPauseRoot()) { PauseRoot->RequestMainMenu(); }
	});

	DefaultFocus = ResumeButton->GetFocusTarget();
}

void UPauseMenuScreen::OnScreenShown()
{
	if (LevelNameText)
	{
		const UFIH2ProgressionSubsystem* Progression = UFIH2ProgressionSubsystem::Get(this);
		const ULevelCatalog* Catalog = Progression ? Progression->GetCatalog() : nullptr;
		const FLevelCatalogEntry* Entry = Catalog ? Catalog->FindEntryForWorld(GetWorld()) : nullptr;
		LevelNameText->SetText(Entry ? Entry->DisplayName : FText::GetEmpty());
		LevelNameText->SetVisibility(Entry ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	PlayStagger(FVector2D(0.f, UMenuTheme::Get().EntryOffset));
}

bool UPauseMenuScreen::HandleBack()
{
	if (UPauseMenuRootWidget* PauseRoot = GetPauseRoot())
	{
		PauseRoot->RequestResume();
		return true;
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
