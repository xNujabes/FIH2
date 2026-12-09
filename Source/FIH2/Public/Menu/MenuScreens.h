// Écrans du menu principal, empilés par UMainMenuRootWidget :
//   UMainMenuScreen (Jouer / Réglages / Quitter), UPlayModeScreen (Campagne / Mode libre),
//   ULevelSelectScreen (cartes des niveaux de la campagne),
//   USettingsScreen (audio, vidéo, jeu), UConfirmDialogScreen (confirmation, avec compte à rebours optionnel).
// Arbres UMG construits en C++ (même technique que UTutorialPanelWidget).

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Containers/Ticker.h"
#include "Menu/LevelCatalog.h"
#include "Menu/MenuButtonWidget.h"
#include "System/FIH2ProgressionSubsystem.h"
#include "System/FIH2SaveGame.h"
#include "MenuScreens.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UMainMenuRootWidget;
class UMenuOptionRowWidget;
class UPanelWidget;
class UTextBlock;
class UVerticalBox;

// ====================================================================== Base

UCLASS(Abstract)
class FIH2_API UMenuScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	void SetRoot(UMainMenuRootWidget* InRoot) { Root = InRoot; }

	/** L'écran devient visible (début de la transition d'entrée). */
	virtual void OnScreenShown();
	/** L'écran n'est plus affiché. */
	virtual void OnScreenHidden() {}
	/** Widget qui reçoit le focus à l'arrivée sur l'écran. */
	virtual UWidget* GetDefaultFocusWidget() const { return DefaultFocus.Get(); }
	/** Échap / bouton B. Renvoie true si l'écran a traité le retour. */
	virtual bool HandleBack();

	/** Attente avant la cascade d'entrée (posée par la racine : la sortie de l'écran précédent doit finir avant). */
	void SetEntryDelay(float InDelay) { EntryDelay = InDelay; }

protected:
	virtual void BuildScreen() {}

	UMainMenuRootWidget* GetRoot() const { return Root.Get(); }

	/** Panneau semi-transparent arrondi du thème. */
	UBorder* MakePanel(FName Name = NAME_None);
	UMenuButtonWidget* MakeButton(const FText& Label, bool bAccent, FName Name = NAME_None);

	/** Entrée en cascade (fondu + glissement) des widgets de StaggerWidgets. */
	void PlayStagger(const FVector2D& FromOffset);

	TArray<TWeakObjectPtr<UWidget>> StaggerWidgets;
	TWeakObjectPtr<UWidget> DefaultFocus;
	float EntryDelay = 0.f;

private:
	TWeakObjectPtr<UMainMenuRootWidget> Root;
};

// ====================================================================== Écran principal

UCLASS()
class FIH2_API UMainMenuScreen : public UMenuScreenWidget
{
	GENERATED_BODY()

public:
	virtual void OnScreenShown() override;
	virtual void OnScreenHidden() override;
	virtual bool HandleBack() override;

protected:
	virtual void BuildScreen() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;
};

// ====================================================================== Sélecteur de niveau

/** Carte de niveau : vignette (ou numéro), nom, description, état. Hérite du comportement de bouton. */
UCLASS()
class FIH2_API ULevelCardWidget : public UMenuButtonWidget
{
	GENERATED_BODY()

public:
	void SetupCard(const FLevelCatalogEntry& Entry, ELevelCardState State, int32 DisplayIndex);

	/** Remplace le texte d'état posé par SetupCard (ex. « Verrouillé : termine le tutoriel », « Débloqué ! »). */
	void SetStateLabel(const FText& Label, const FLinearColor& Color);

protected:
	virtual UWidget* BuildContent() override;
	virtual FVector2D GetDefaultSize() const override;
	virtual bool ShouldContentFill() const override { return true; }

private:
	UPROPERTY(Transient)
	TObjectPtr<UBorder> ThumbnailFrame;

	UPROPERTY(Transient)
	TObjectPtr<UImage> ThumbnailImage;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NumberText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DescriptionText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StateText;
};

UCLASS()
class FIH2_API ULevelSelectScreen : public UMenuScreenWidget
{
	GENERATED_BODY()

public:
	virtual void OnScreenShown() override;

protected:
	virtual void BuildScreen() override;

private:
	void RebuildCards();

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> CardRow;

	UPROPERTY(Transient)
	TObjectPtr<UMenuButtonWidget> BackButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeadingText;
};

// ====================================================================== Choix du mode (bouton « Jouer »)

/**
 * Deux cartes : Campagne (toujours ouverte, mène au sélecteur de niveaux) et Mode libre (entrée bIsFreeMode du
 * catalogue, verrouillée tant que le tutoriel n'est pas complété). Au retour d'un tutoriel réussi pour la première
 * fois, la carte du mode libre joue une animation de déblocage.
 */
UCLASS()
class FIH2_API UPlayModeScreen : public UMenuScreenWidget
{
	GENERATED_BODY()

public:
	virtual void OnScreenShown() override;

protected:
	virtual void BuildScreen() override;

private:
	void RebuildCards();
	void PlayFreeModeUnlock(const FLevelCatalogEntry& Entry);

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> CardRow;

	UPROPERTY(Transient)
	TObjectPtr<UMenuButtonWidget> BackButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeadingText;

	UPROPERTY(Transient)
	TObjectPtr<ULevelCardWidget> FreeModeCard;
};

// ====================================================================== Réglages

UCLASS()
class FIH2_API USettingsScreen : public UMenuScreenWidget
{
	GENERATED_BODY()

public:
	virtual void OnScreenShown() override;
	virtual void OnScreenHidden() override;
	virtual bool HandleBack() override;

protected:
	virtual void BuildScreen() override;

private:
	/** Message d'état à afficher (texte + succès / avertissement). */
	struct FStatusMessage
	{
		FText Text;
		bool bIsWarning = false;
	};

	UMenuOptionRowWidget* AddRow(UVerticalBox* List, FName Name);
	void AddSectionTitle(UVerticalBox* List, const FText& Title);

	/** Relit les réglages courants (sauvegarde + UGameUserSettings) et met les lignes à jour. */
	void RefreshFromSettings();
	void HandleUserSettingChanged();
	void HandleApply();
	void HandleReset();

	/**
	 * Applique et enregistre la vidéo. Renvoie true si un nouveau mode d'affichage attend la confirmation du joueur :
	 * le message d'état est alors posé par la boîte de confirmation (voir PendingStatus).
	 * ConfirmedStatus : message affiché au retour si le joueur conserve le nouveau mode.
	 */
	bool ApplyVideoSettings(const FStatusMessage& ConfirmedStatus);

	/** Enregistre la sauvegarde du profil. Renvoie le message à afficher (succès ou échec de l'écriture). */
	FStatusMessage SaveUserSettings(const FText& SuccessText) const;

	/** Fondu d'apparition, maintien, puis fondu de disparition du message d'état (durées dans UMenuTheme). */
	void ShowStatus(const FStatusMessage& Status, float Delay = 0.f);
	/** Cache le message d'état tout de suite (changement d'écran). */
	void HideStatus();

	/** Message d'état sous la liste, au-dessus des boutons. Invisible (opacité 0) au repos : la mise en page ne bouge pas. */
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;

	/** Message posé pendant la boîte de confirmation vidéo, affiché quand l'écran des réglages revient. */
	TOptional<FStatusMessage> PendingStatus;

	UPROPERTY(Transient) TObjectPtr<UMenuOptionRowWidget> MasterRow;
	UPROPERTY(Transient) TObjectPtr<UMenuOptionRowWidget> MusicRow;
	UPROPERTY(Transient) TObjectPtr<UMenuOptionRowWidget> SfxRow;
	UPROPERTY(Transient) TObjectPtr<UMenuOptionRowWidget> WindowModeRow;
	UPROPERTY(Transient) TObjectPtr<UMenuOptionRowWidget> ResolutionRow;
	UPROPERTY(Transient) TObjectPtr<UMenuOptionRowWidget> VSyncRow;
	UPROPERTY(Transient) TObjectPtr<UMenuOptionRowWidget> QualityRow;
	UPROPERTY(Transient) TObjectPtr<UMenuOptionRowWidget> FrameRateRow;
	UPROPERTY(Transient) TObjectPtr<UMenuOptionRowWidget> SensitivityRow;

	/** Valeurs proposées par les lignes de choix (même ordre que leurs options). */
	TArray<FIntPoint> Resolutions;
	TArray<int32> QualityLevels;
	TArray<int32> FrameRates;
};

// ====================================================================== Confirmation

UCLASS()
class FIH2_API UConfirmDialogScreen : public UMenuScreenWidget
{
	GENERATED_BODY()

public:
	/**
	 * Prépare la boîte de dialogue avant son affichage.
	 * AutoCancelSeconds > 0 : compte à rebours, puis annulation automatique (confirmation d'un mode vidéo).
	 */
	void Configure(const FText& Title, const FText& Message, const FText& ConfirmLabel, const FText& CancelLabel,
		TFunction<void()> InOnConfirm, TFunction<void()> InOnCancel, float AutoCancelSeconds);

	virtual void OnScreenShown() override;
	virtual void OnScreenHidden() override;
	virtual bool HandleBack() override;

protected:
	virtual void BuildScreen() override;
	virtual void NativeDestruct() override;

private:
	void StopCountdown();
	void Resolve(bool bConfirmed);
	void HandleCountdownTick();
	void RefreshCountdownText();

	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CountdownText;
	UPROPERTY(Transient) TObjectPtr<UMenuButtonWidget> ConfirmButton;
	UPROPERTY(Transient) TObjectPtr<UMenuButtonWidget> CancelButton;

	TFunction<void()> OnConfirm;
	TFunction<void()> OnCancel;
	int32 SecondsRemaining = 0;
	bool bResolved = false;
	/** Ticker du moteur, pas une minuterie du monde : le compte à rebours avance aussi quand le jeu est en pause. */
	FTSTicker::FDelegateHandle CountdownTicker;
};
