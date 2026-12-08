// Menu pause en jeu (US-32) : Reprendre / Réglages / Recommencer / Menu principal.
// Réutilise la pile d'écrans du menu principal (transitions, réglages, boîte de confirmation) : seuls l'écran
// d'entrée, le voile et le départ du niveau changent. Ouvert et fermé par AMouseController (Échap, P, Start).
// Recommencer (US-23) et Menu principal passent par une confirmation, puis un fondu au noir.

#pragma once

#include "CoreMinimal.h"
#include "Menu/MainMenuRootWidget.h"
#include "Menu/MenuScreens.h"
#include "PauseMenu.generated.h"

class UTextBlock;

/** Racine du menu pause : même pile d'écrans que le menu principal, posée sur la cuve en jeu. */
UCLASS()
class FIH2_API UPauseMenuRootWidget : public UMainMenuRootWidget
{
	GENERATED_BODY()

public:
	/** « Reprendre », Échap ou Start sur l'écran de pause : le contrôleur referme le menu. */
	FSimpleMulticastDelegate OnResumeRequested;

	/** Le niveau va être quitté (recommencer, menu principal) : le contrôleur rend ses entrées de jeu au viewport. */
	FSimpleMulticastDelegate OnLeavingLevel;

	void RequestResume();

	/** Confirmation, puis rechargement de la carte courante : l'écosystème repart de son état de départ. */
	void RequestRestart();

	/** Confirmation, puis retour au menu principal (la sauvegarde est écrite avant). */
	void RequestMainMenu();

protected:
	virtual TSubclassOf<UMenuScreenWidget> GetInitialScreenClass() const override;
	virtual bool ShouldPlayIntroFade() const override { return false; }
	virtual FLinearColor GetBackdropColor() const override;
	virtual void PrepareForLevelChange() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
};

/** Écran d'entrée du menu pause. */
UCLASS()
class FIH2_API UPauseMenuScreen : public UMenuScreenWidget
{
	GENERATED_BODY()

public:
	virtual void OnScreenShown() override;
	/** Échap sur l'écran de pause : reprendre la partie. */
	virtual bool HandleBack() override;

protected:
	virtual void BuildScreen() override;

private:
	UPauseMenuRootWidget* GetPauseRoot() const;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LevelNameText;
};
