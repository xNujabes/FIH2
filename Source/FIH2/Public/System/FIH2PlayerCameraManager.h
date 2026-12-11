// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "FIH2PlayerCameraManager.generated.h"

class UPrimitiveComponent;

/**
 * Gestionnaire de caméra du jeu.
 * - Sol : empêche la caméra de passer sous le fond de la cuve (le fond reste bloquant).
 * - Traversée : quand la caméra est dans un objet (kelp, pierre, poisson...), cet objet est masqué
 *   pour la vue du joueur seulement, afin de voir à travers. Le fond n'est jamais masqué.
 *
 * Le contrôle se fait sur la vue finale (après le bras de caméra de BP_Tank), donc il couvre
 * le déplacement, le zoom, la rotation et la loupe. Le sol est repéré par un tag de composant
 * (le même que celui qui sert d'attache au kelp), pas par un nom d'acteur en dur.
 */
UCLASS()
class FIH2_API AFIH2PlayerCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

public:
	/** CAMERA_SOL_ACTIF : garde la caméra au-dessus du fond. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sol")
	bool bKeepAboveFloor = true;

	/** CAMERA_SOL_TAG : tag des composants qui comptent comme sol (SM_SeabedTank de BP_Tank). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sol")
	FName FloorComponentTag = TEXT("SupportSurface");

	/** CAMERA_SOL_TAGS_DECOR : tags supplémentaires de composants qui bloquent la caméra sans servir d'attache au kelp
	 *  (ex. le sol de l'environnement extérieur : lui ajouter le tag de composant « CameraFloor »). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sol")
	TArray<FName> ExtraFloorComponentTags = { TEXT("CameraFloor") };

	/** CAMERA_SOL_PAYSAGE : les Landscapes comptent aussi comme sol (sans tag à poser). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sol")
	bool bLandscapeIsFloor = true;

	/** CAMERA_SOL_MARGE [cm] : hauteur minimale de la caméra au-dessus du fond. [0–200] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sol", meta = (ClampMin = "0"))
	float FloorMargin = 30.f;

	/** CAMERA_SOL_TRACE_HAUT [cm] : hauteur au-dessus de la caméra d'où part le tracé vers le fond
	 *  (assez grand pour retrouver le fond même quand la caméra est déjà passée dessous). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sol", meta = (ClampMin = "0"))
	float FloorTraceUp = 100000.f;

	/** CAMERA_SOL_RECHERCHE [s] : intervalle entre deux recherches des composants sol (décor chargé en cours de partie). [0,5–5] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Sol", meta = (ClampMin = "0.1"))
	float FloorSearchInterval = 1.f;

	/** CAMERA_TRAVERSEE_ACTIVE : masque (vue du joueur seulement) les objets dans lesquels se trouve la caméra. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Traversee")
	bool bSeeThroughObjects = true;

	/** CAMERA_TRAVERSEE_RAYON [cm] : rayon de la sphère autour de la caméra qui détecte les objets à masquer. [0–100] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Traversee", meta = (ClampMin = "0"))
	float SeeThroughRadius = 15.f;

protected:
	virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;

private:
	/** Remonte la position de la caméra au-dessus du fond si besoin. */
	void KeepAboveFloor(FVector& InOutLocation);
	/** Recherche les composants portant FloorComponentTag dans le monde. */
	void RefreshFloorComponents();
	/** Masque les objets qui contiennent la caméra et réaffiche ceux qu'elle a quittés. */
	void UpdateSeeThrough(const FVector& CameraLocation, const AActor* ViewTargetActor);
	/** Vrai si l'acteur porte un composant sol (il n'est jamais masqué). */
	bool IsFloorActor(const AActor* Actor) const;
	/** Vrai si le composant compte comme sol (tag du fond, tag décor ou Landscape). */
	bool IsFloorComponent(const UPrimitiveComponent* Comp) const;

	TArray<TWeakObjectPtr<UPrimitiveComponent>> FloorComponents;
	double LastFloorSearchTime = -1.0;

	/** Acteurs que ce gestionnaire a ajoutés à HiddenActors du contrôleur (pour ne retirer que les siens). */
	TArray<TWeakObjectPtr<AActor>> SeeThroughHiddenActors;
};
