// Écran de chargement : couvre le noir du démarrage, les changements de carte, et les premières images d'une carte
// tant que les shaders (PSO) et les textures ne sont pas prêts.
//
// Deux temps :
//  1. Pendant le chargement bloquant de la carte (PreLoadMap -> PostLoadMap) : MoviePlayer affiche le widget sur
//     son propre fil, le jeu étant figé par le chargement.
//  2. Après le chargement : le même widget est posé au-dessus du viewport et reste affiché jusqu'à ce que plus aucun
//     shader ni texture ne soit en attente (ou jusqu'à CHARGEMENT_ATTENTE_MAX), puis s'efface en fondu. Le monde est
//     mis en pause pendant ce temps (option), pour que la jauge ne tourne pas derrière l'écran.
//
// Aucun branchement dans les cartes ou les menus : tout passe par les délégués PreLoadMap / PostLoadMap du moteur.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FIH2LoadingScreenSubsystem.generated.h"

class APlayerController;
class SFIH2LoadingScreen;
class UGameViewportClient;
struct FWorldContext;

DECLARE_LOG_CATEGORY_EXTERN(LogFIH2Loading, Log, All);

UCLASS()
class FIH2_API UFIH2LoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Vrai tant que l'écran de chargement couvre le jeu (chargement ou attente des shaders/textures). */
	UFUNCTION(BlueprintPure, Category = "FIH2|Loading")
	bool IsLoadingScreenVisible() const { return bMapLoading || OverlayWidget.IsValid(); }

private:
	void HandlePreLoadMap(const FWorldContext& WorldContext, const FString& MapName);
	void HandlePostLoadMap(UWorld* LoadedWorld);

	/** Tique sur le ticker du moteur (tourne aussi quand le monde est en pause). */
	bool TickWait(float DeltaTime);

	void BeginWait(UWorld* World);
	void BeginFadeOut();
	/** Rend la main au joueur : enlève la pause et le blocage des entrées posés par l'écran. */
	void ReleaseWorld();
	/** Enlève le widget du viewport et remet tout à zéro (sans fondu). */
	void ClearOverlay();

	bool ShouldShow() const;
	TSharedRef<SFIH2LoadingScreen> MakeLoadingWidget() const;

	/** Chargement de carte en cours (entre PreLoadMap et PostLoadMap). */
	bool bMapLoading = false;
	/** Début du changement de carte (FPlatformTime::Seconds), pour CHARGEMENT_DUREE_MIN. */
	double LoadStartTime = 0.0;
	/** Début de l'attente après chargement. */
	double WaitStartTime = 0.0;
	/** Temps écoulé sans rien en attente (CHARGEMENT_STABILITE). */
	float StableElapsed = 0.f;
	/** Fondu de sortie en cours : temps écoulé, négatif s'il n'a pas commencé. */
	float FadeElapsed = -1.f;

	TSharedPtr<SFIH2LoadingScreen> OverlayWidget;
	TWeakObjectPtr<UGameViewportClient> OverlayViewport;
	TWeakObjectPtr<APlayerController> PausedController;
	bool bInputOverridden = false;
	bool bPrevIgnoreInput = false;

	FTSTicker::FDelegateHandle TickerHandle;
	FDelegateHandle PreLoadHandle;
	FDelegateHandle PostLoadHandle;
};
