#include "System/FIH2LoadingScreenSubsystem.h"

#include "ContentStreaming.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Menu/MenuTheme.h"
#include "MoviePlayer.h"
#include "PipelineStateCache.h"
#include "SFIH2LoadingScreen.h"
#include "ShaderPipelineCache.h"
#include "System/FIH2LoadingScreenSettings.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY(LogFIH2Loading);

#define LOCTEXT_NAMESPACE "FIH2Loading"

namespace FIH2Loading
{
	/** Au-dessus de tout le reste (HUD, menus, menu pause à 50). */
	constexpr int32 OverlayZOrder = 10000;
}

// ------------------------------------------------------------------ Réglages

UFIH2LoadingScreenSettings::UFIH2LoadingScreenSettings()
{
	LoadingText = LOCTEXT("Loading", "Chargement de l'aquarium…");
	ShadersText = LOCTEXT("Shaders", "Préparation des matériaux…");
	TexturesText = LOCTEXT("Textures", "Chargement des textures…");
}

// ------------------------------------------------------------------ Cycle de vie

bool UFIH2LoadingScreenSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void UFIH2LoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// PreLoadMapWithContext est diffusé juste avant PreLoadMap, auquel MoviePlayer est abonné : l'écran est donc
	// toujours prêt quand MoviePlayer décide de l'afficher, quel que soit l'ordre d'abonnement.
	PreLoadHandle = FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this, &UFIH2LoadingScreenSubsystem::HandlePreLoadMap);
	PostLoadHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UFIH2LoadingScreenSubsystem::HandlePostLoadMap);
}

void UFIH2LoadingScreenSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMapWithContext.Remove(PreLoadHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadHandle);
	ClearOverlay();
	bMapLoading = false;
	Super::Deinitialize();
}

bool UFIH2LoadingScreenSubsystem::ShouldShow() const
{
	const UFIH2LoadingScreenSettings* Settings = UFIH2LoadingScreenSettings::Get();
	if (!Settings->bEnabled || IsRunningCommandlet())
	{
		return false;
	}
	return !GIsEditor || Settings->bShowInEditor;
}

TSharedRef<SFIH2LoadingScreen> UFIH2LoadingScreenSubsystem::MakeLoadingWidget() const
{
	// Toutes les valeurs sont copiées ici : le widget ne relit plus aucun UObject (dessiné hors du fil du jeu).
	const UMenuTheme& Theme = UMenuTheme::Get();
	return SNew(SFIH2LoadingScreen)
		.BackgroundColor(Theme.FadeColor)
		.TitleColor(Theme.TextColor)
		.MutedColor(Theme.TextMutedColor)
		.AccentColor(Theme.FocusOutlineColor)
		.Title(Theme.GameTitle)
		.Subtitle(Theme.GameSubtitle)
		.Status(UFIH2LoadingScreenSettings::Get()->LoadingText)
		.TitleSize(Theme.TitleFontSize)
		.SubtitleSize(Theme.SubtitleFontSize)
		.StatusSize(Theme.BodyFontSize);
}

// ------------------------------------------------------------------ Chargement de la carte (MoviePlayer)

void UFIH2LoadingScreenSubsystem::HandlePreLoadMap(const FWorldContext& WorldContext, const FString& MapName)
{
	if (WorldContext.OwningGameInstance != GetGameInstance() || !ShouldShow())
	{
		return;
	}

	// Une attente encore en cours (changement de carte très rapide) est abandonnée : le monde va être détruit.
	ClearOverlay();

	bMapLoading = true;
	LoadStartTime = FPlatformTime::Seconds();
	UE_LOG(LogFIH2Loading, Log, TEXT("Chargement de %s."), *MapName);

	if (IsMoviePlayerEnabled())
	{
		FLoadingScreenAttributes Attributes;
		Attributes.WidgetLoadingScreen = MakeLoadingWidget();
		Attributes.bAutoCompleteWhenLoadingCompletes = true; // la suite (shaders, textures) est gérée par TickWait
		Attributes.bMoviesAreSkippable = false;
		Attributes.bWaitForManualStop = false;
		Attributes.MinimumLoadingScreenDisplayTime = -1.f; // pas de minimum ici : il est appliqué après chargement
		GetMoviePlayer()->SetupLoadingScreen(Attributes);
	}
}

void UFIH2LoadingScreenSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
	if (!bMapLoading)
	{
		return;
	}
	if (!LoadedWorld || LoadedWorld->GetGameInstance() != GetGameInstance())
	{
		// Échec du chargement (monde nul) : rien à attendre.
		if (!LoadedWorld)
		{
			bMapLoading = false;
		}
		return;
	}
	bMapLoading = false;
	UE_LOG(LogFIH2Loading, Log, TEXT("Carte chargée en %.2f s."), FPlatformTime::Seconds() - LoadStartTime);
	BeginWait(LoadedWorld);
}

// ------------------------------------------------------------------ Attente des shaders et des textures

void UFIH2LoadingScreenSubsystem::BeginWait(UWorld* World)
{
	UGameViewportClient* Viewport = World->GetGameViewport();
	if (!Viewport)
	{
		return;
	}

	// Le moteur enlève les widgets du viewport à chaque changement de carte : le widget est posé après chargement.
	// Rien n'est dessiné entre la fin de MoviePlayer et cet ajout (tout se passe dans le même LoadMap).
	OverlayWidget = MakeLoadingWidget();
	OverlayViewport = Viewport;
	Viewport->AddViewportWidgetContent(OverlayWidget.ToSharedRef(), FIH2Loading::OverlayZOrder);

	// Les touches n'atteignent pas le jeu pendant l'attente (Échap ouvrirait le menu pause sous l'écran).
	bPrevIgnoreInput = Viewport->IgnoreInput();
	Viewport->SetIgnoreInput(true);
	bInputOverridden = true;

	// Monde figé : la simulation et la jauge ne tournent pas derrière l'écran. Le rendu, lui, continue : c'est lui
	// qui déclenche la préparation des shaders et le calcul des textures à charger.
	if (UFIH2LoadingScreenSettings::Get()->bPauseWhileWaiting)
	{
		APlayerController* Controller = World->GetFirstPlayerController();
		if (Controller && !Controller->IsPaused() && Controller->SetPause(true))
		{
			PausedController = Controller;
		}
	}

	WaitStartTime = FPlatformTime::Seconds();
	StableElapsed = 0.f;
	FadeElapsed = -1.f;
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UFIH2LoadingScreenSubsystem::TickWait));
}

bool UFIH2LoadingScreenSubsystem::TickWait(float DeltaTime)
{
	if (!OverlayWidget.IsValid())
	{
		TickerHandle.Reset();
		return false;
	}
	const UFIH2LoadingScreenSettings* Settings = UFIH2LoadingScreenSettings::Get();

	// Fondu de sortie.
	if (FadeElapsed >= 0.f)
	{
		FadeElapsed += DeltaTime;
		const float Alpha = Settings->FadeOutDuration > 0.f
			? 1.f - FMath::Clamp(FadeElapsed / Settings->FadeOutDuration, 0.f, 1.f) : 0.f;
		OverlayWidget->SetRenderOpacity(FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f));
		if (Alpha <= 0.f)
		{
			TickerHandle.Reset(); // le ticker s'arrête par le « return false » : ClearOverlay n'a pas à l'enlever
			ClearOverlay();
			return false;
		}
		return true;
	}

	const int32 PendingShaders = Settings->bWaitForShaders
		? static_cast<int32>(PipelineStateCache::NumActivePrecacheRequests() + FShaderPipelineCache::NumPrecompilesRemaining())
		: 0;
	const int32 PendingTextures = Settings->bWaitForTextureStreaming
		? IStreamingManager::Get().GetNumWantingResources()
		: 0;

	if (PendingShaders > 0)
	{
		OverlayWidget->SetStatus(Settings->ShadersText);
	}
	else if (PendingTextures > 0)
	{
		OverlayWidget->SetStatus(Settings->TexturesText);
	}
	StableElapsed = (PendingShaders == 0 && PendingTextures == 0) ? StableElapsed + DeltaTime : 0.f;

	const double Now = FPlatformTime::Seconds();
	const bool bMinTimeReached = Now - LoadStartTime >= Settings->MinDisplayTime;
	const bool bReady = StableElapsed >= Settings->StableTime;
	const bool bTimedOut = Now - WaitStartTime >= Settings->MaxPostLoadWait;
	if ((bReady && bMinTimeReached) || bTimedOut)
	{
		UE_LOG(LogFIH2Loading, Log, TEXT("Écran levé après %.2f s d'attente (shaders en attente : %d, textures : %d%s)."),
			Now - WaitStartTime, PendingShaders, PendingTextures, bTimedOut ? TEXT(", délai maximal atteint") : TEXT(""));
		BeginFadeOut();
	}
	return true;
}

void UFIH2LoadingScreenSubsystem::BeginFadeOut()
{
	// Le jeu reprend dès le début du fondu : le joueur voit la cuve s'animer en apparaissant.
	ReleaseWorld();
	FadeElapsed = 0.f;
}

void UFIH2LoadingScreenSubsystem::ReleaseWorld()
{
	if (APlayerController* Controller = PausedController.Get())
	{
		Controller->SetPause(false);
	}
	PausedController.Reset();

	if (bInputOverridden)
	{
		if (UGameViewportClient* Viewport = OverlayViewport.Get())
		{
			Viewport->SetIgnoreInput(bPrevIgnoreInput);
		}
		bInputOverridden = false;
	}
}

void UFIH2LoadingScreenSubsystem::ClearOverlay()
{
	ReleaseWorld();
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle.Reset();
	}
	if (OverlayWidget.IsValid())
	{
		if (UGameViewportClient* Viewport = OverlayViewport.Get())
		{
			Viewport->RemoveViewportWidgetContent(OverlayWidget.ToSharedRef());
		}
	}
	OverlayWidget.Reset();
	OverlayViewport.Reset();
	FadeElapsed = -1.f;
}

#undef LOCTEXT_NAMESPACE
