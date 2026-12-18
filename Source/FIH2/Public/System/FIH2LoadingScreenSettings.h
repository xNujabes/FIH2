// Réglages de l'écran de chargement (Project Settings > Game > FIH2 - Chargement), stockés dans DefaultGame.ini.
// Toutes les durées sont en secondes réelles. Les couleurs et tailles de texte viennent du thème du menu (UMenuTheme).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "FIH2LoadingScreenSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "FIH2 - Chargement"))
class FIH2_API UFIH2LoadingScreenSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UFIH2LoadingScreenSettings* Get() { return GetDefault<UFIH2LoadingScreenSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Affiche l'écran de chargement à chaque changement de carte (démarrage, menu, niveaux, recommencer). */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen")
	bool bEnabled = true;

	/** Faux (défaut) : pas d'écran de chargement en PIE, où les shaders et textures sont déjà prêts. */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen")
	bool bShowInEditor = false;

	/**
	 * CHARGEMENT_DUREE_MIN [s] [0–5] : durée minimale d'affichage, comptée depuis le début du changement de carte.
	 * Évite un écran qui clignote quand la carte est déjà en mémoire.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen", meta = (ClampMin = "0", ClampMax = "5", Units = "s"))
	float MinDisplayTime = 1.f;

	/**
	 * CHARGEMENT_ATTENTE_MAX [s] [3–60] : après le chargement de la carte, attente maximale des shaders et textures.
	 * Au premier lancement, la compilation des shaders par le pilote peut prendre plusieurs secondes ; au-delà de
	 * cette limite le jeu démarre quand même (un objet peut alors apparaître avec un peu de retard).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen", meta = (ClampMin = "3", ClampMax = "60", Units = "s"))
	float MaxPostLoadWait = 20.f;

	/**
	 * CHARGEMENT_STABILITE [s] [0–2] : durée pendant laquelle plus rien ne doit être en attente avant de lever
	 * l'écran (les demandes de shaders et de textures arrivent par vagues sur les premières images).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen", meta = (ClampMin = "0", ClampMax = "2", Units = "s"))
	float StableTime = 0.3f;

	/** CHARGEMENT_FONDU_SORTIE [s] [0–2] : fondu de l'écran de chargement vers le jeu. */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen", meta = (ClampMin = "0", ClampMax = "2", Units = "s"))
	float FadeOutDuration = 0.4f;

	/** Attend la fin de la préparation des shaders (PSO) : sinon les objets apparaissent un à un, sans matériau. */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen")
	bool bWaitForShaders = true;

	/** Attend la fin du chargement des textures en pleine résolution (sinon elles sont floues quelques instants). */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen")
	bool bWaitForTextureStreaming = true;

	/** Fige le monde (simulation, poissons, minuteries) tant que l'écran est affiché : la jauge ne bouge pas. */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen")
	bool bPauseWhileWaiting = true;

	/** Texte pendant le chargement de la carte. */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen")
	FText LoadingText;

	/** Texte pendant la préparation des shaders (surtout au premier lancement). */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen")
	FText ShadersText;

	/** Texte pendant le chargement des textures. */
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen")
	FText TexturesText;

	UFIH2LoadingScreenSettings();
};
