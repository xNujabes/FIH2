// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"
#include "MouseController.generated.h"

// AI Given solution 
class AInventoryPreviewActor;
class UInventoryPanelWidget;
class UPauseMenuRootWidget;
class UPhysicsHandleComponent;
class UInputAction;
class UMaterialInterface;
class UMeshComponent;
class USpringArmComponent;
/**
 * 
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnActorClicked, AActor*, ClickedActor);
UCLASS()
class FIH2_API AMouseController : public APlayerController
{
	GENERATED_BODY()

public:
	AMouseController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* InputMapping;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* ClickAction;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* LookAction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	UPhysicsHandleComponent* PhysicsHandle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	float TraceRange = 2500.f;
	
	UPROPERTY(BlueprintAssignable, BlueprintCallable, Category = "Interaction")
	FOnActorClicked OnActorClicked;

	// ---------------------------------------------------------------- Sélection
	/** Émis quand la sélection change. NewSelection = nullptr : plus rien de sélectionné (fermer le panneau). */
	UPROPERTY(BlueprintAssignable, Category = "Selection")
	FOnActorClicked OnSelectionChanged;

	/** Émis quand les infos de l'acteur sélectionné changent (jamais quand rien n'est sélectionné). */
	UPROPERTY(BlueprintAssignable, Category = "Selection")
	FOnActorClicked OnSelectedInfoChanged;

	/** Matériau de surbrillance appliqué en « overlay » sur les meshes de l'acteur sélectionné (vide = pas de surbrillance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection")
	TObjectPtr<UMaterialInterface> SelectionOverlayMaterial;

	/** FOCUS_DUREE [s] : durée du déplacement de caméra de la loupe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection|Focus", meta = (ClampMin = "0"))
	float FocusDuration = 0.6f;

	/** FOCUS_DISTANCE_FACTEUR : distance caméra = rayon des bornes de l'acteur × ce facteur. [1–6] (avant : 4) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection|Focus", meta = (ClampMin = "0.5"))
	float FocusDistanceFactor = 2.5f;

	/** FOCUS_DISTANCE_MIN [cm] : distance caméra minimale (petits objets, ex. un poisson). [50–400] (avant : 300) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Selection|Focus", meta = (ClampMin = "0"))
	float FocusMinArmLength = 120.f;

	UFUNCTION(BlueprintCallable, Category = "Selection")
	void SelectActor(AActor* Actor);

	UFUNCTION(BlueprintCallable, Category = "Selection")
	void ClearSelection();

	UFUNCTION(BlueprintPure, Category = "Selection")
	AActor* GetSelectedActor() const { return SelectedActor; }

	/** Loupe : amène la caméra (bras de caméra du pion) juste devant l'acteur sélectionné, sans changer l'angle de vue. */
	UFUNCTION(BlueprintCallable, Category = "Selection")
	void FocusOnSelection();

	/** Cadre la caméra sur un groupe d'acteurs, sans changer l'angle (tutoriel). N'émet pas OnFocusUsed, réservé à la loupe. */
	void FocusOnActors(const TArray<AActor*>& Actors);

	/**
	 * Surbrillance posée par un autre système (tutoriel). Material nullptr = la retirer.
	 * Si l'acteur est sélectionné, la surbrillance de sélection reste et c'est ce qui sera restauré à la désélection
	 * qui est mis à jour : la sélection ne peut plus « figer » une surbrillance de tutoriel.
	 */
	void SetPersistentHighlight(AActor* Actor, UMaterialInterface* Material);
	
	UPROPERTY(EditAnywhere, Category="Interaction") 
	float GrabScrollSpeed = 0.05f;
	
	UPROPERTY(EditAnywhere, Category="Interaction")
	float MinGrabAlpha = 0.02f;
	
	UPROPERTY(EditAnywhere, Category="Interaction")
	float BaseInterpolationSpeed = 50.f;
	
	// index 0 : linear, index 1 : angular
	UPROPERTY(EditAnywhere, Category="Interaction")
	FVector2D BaseStifness = FVector2D(750, 1500);

	float GrabAlpha = 0.5f;
	bool bIsDragging;
	bool bClickHeld;
	AActor* GrabbedActor;
	
	FHitResult ClickHitResult;
	
	FVector GrabLocalPoint = FVector::ZeroVector;
	
	// ---------------------------------------------------------------- Pause (US-32)
	/** Widget du menu pause (vide = UPauseMenuRootWidget natif, arbre construit en C++). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause")
	TSubclassOf<UPauseMenuRootWidget> PauseMenuClass;

	/** Touches qui ouvrent le menu pause (lues au démarrage). En PIE, Échap arrête la partie : changer le raccourci « Stop » de l'éditeur pour tester. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pause")
	TArray<FKey> PauseKeys;

	/** Met le jeu en pause (simulation, physique, IA, minuteries) et affiche le menu pause. */
	UFUNCTION(BlueprintCallable, Category = "Pause")
	void OpenPauseMenu();

	/** Referme le menu pause et reprend la partie. */
	UFUNCTION(BlueprintCallable, Category = "Pause")
	void ClosePauseMenu();

	UFUNCTION(BlueprintCallable, Category = "Pause")
	void TogglePauseMenu();

	UFUNCTION(BlueprintPure, Category = "Pause")
	bool IsPauseMenuOpen() const { return PauseMenu != nullptr; }

	// ---------------------------------------------------------------- Inventaire limité (US-45)
	/** Panneau d'inventaire (vide = UInventoryPanelWidget natif). Créé seulement si le niveau a un inventaire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	TSubclassOf<UInventoryPanelWidget> InventoryPanelClass;

	/** PLACEMENT_SEUIL_GLISSER = 8 px [4–20] : au-delà, un appui relâché dans la cuve est un glisser-déposer (pose immédiate). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "0"))
	float PlacementDragThreshold = 8.f;

	/** PLACEMENT_DISTANCE_DEPART = 0,35 × TraceRange [0,1–0,8] : distance de l'objet tenu au départ (molette pour l'ajuster). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "0.02", ClampMax = "1"))
	float PlacementStartAlpha = 0.35f;

	/** PLACEMENT_VITESSE_SUIVI = 20 /s [5–40] : lissage de l'objet tenu derrière le curseur. 0 = collé au curseur. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "0"))
	float PlacementFollowSpeed = 20.f;

	// ---------------------------------------------------------------- Zone de jeu
	/** ZONE_COMPOSANT : nom du composant boîte du pion (BP_Tank) qui délimite l'eau de la cuve.
	 *  Un objet tenu (glissé ou posé depuis l'inventaire) ne peut pas en sortir. Vide = pas de limite. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|Zone")
	FName PlayAreaComponentName = TEXT("Water");

	/** ZONE_MARGE [cm] : distance minimale entre l'objet tenu et les bords de la zone. [0–100] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|Zone", meta = (ClampMin = "0"))
	float PlayAreaMargin = 20.f;

	/**
	 * Fait apparaître l'objet de la ligne EntryIndex déjà tenu sous le curseur (aperçu inanimé).
	 * Rien n'est décompté avant la pose. false si la ligne est épuisée ou si le menu pause est ouvert.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool BeginInventoryPlacement(int32 EntryIndex);

	/** Range l'objet tenu sans le poser (quantité inchangée). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void CancelInventoryPlacement();

	/** Ligne d'inventaire actuellement tenue (INDEX_NONE si aucune). */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetPlacingEntryIndex() const { return PlacingEntryIndex; }

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsPlacingFromInventory() const { return PlacingEntryIndex != INDEX_NONE; }

	/** Natif : un objet est pris, posé ou rangé (le panneau met à jour sa surbrillance). */
	FSimpleMulticastDelegate OnPlacementChanged;

	UFUNCTION(BlueprintCallable) void AdjustGrabDistance(float AxisValue);
	/** Vrai pendant un glisser ou quand un objet de l'inventaire est tenu : BP_Tank envoie alors la molette à AdjustGrabDistance. */
	UFUNCTION(BlueprintPure) bool GetIsDragging() const { return bIsDragging || IsPlacingFromInventory(); }
	
	void UpdateDragTarget(float DeltaTime);
	void UpdateFocus(float DeltaTime);
	void OnMouseClick();
	void OnMouseRelease();
	void OnMouseMoved();
	virtual void PlayerTick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<AActor> SelectedActor;

	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuRootWidget> PauseMenu;

	// Inventaire (US-45)
	UPROPERTY(Transient)
	TObjectPtr<UInventoryPanelWidget> InventoryPanel;

	UPROPERTY(Transient)
	TObjectPtr<AInventoryPreviewActor> PlacementPreview;

	int32 PlacingEntryIndex = INDEX_NONE;
	/** Variante de mesh tirée pour l'objet en main (AInanimate::MeshVariants) : l'aperçu et l'objet posé l'utilisent. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> PlacingVariantMesh;
	/** Le bouton gauche est encore enfoncé depuis l'appui sur l'inventaire : son relâchement décide clic ou glisser-déposer. */
	bool bPlacementPressPending = false;
	/** Premier placement de l'aperçu : collé au curseur, sans lissage. */
	bool bPlacementSnap = true;
	FVector2D PlacementPressPosition = FVector2D::ZeroVector;

	void CreateInventoryPanel();
	void UpdatePlacement(float DeltaTime);
	/** Point visé par le curseur pour l'objet tenu (même règle que le glisser : rayon × GrabAlpha, coupé par le décor). */
	bool ComputePlacementTarget(FVector& OutLocation) const;
	/** Ramène un point dans la zone de jeu (boîte d'eau du pion, réduite de PlayAreaMargin). Sans zone : inchangé. */
	FVector ClampToPlayArea(const FVector& Location) const;
	/** Pose l'objet tenu : crée le vrai acteur (qui s'anime), décompte l'inventaire. Définitif. */
	void PlaceFromInventory();
	/** Détruit l'aperçu et oublie la ligne tenue. */
	void EndPlacement();

	/** Action « pause » créée à l'exécution depuis PauseKeys (déclenchable jeu en pause). */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PauseInputAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> PauseMappingContext;

	/** État du viewport avant le menu pause (le mode « UI seulement » est porté par le viewport, pas par le contrôleur). */
	bool bPauseInputOverridden = false;
	bool bPrevIgnoreInput = false;
	EMouseCaptureMode PrevCaptureMode = EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown;
	EMouseLockMode PrevLockMode = EMouseLockMode::LockOnCapture;

	/** Rend au viewport les entrées de jeu d'avant la pause. Sans effet la 2e fois. */
	void RestoreInputAfterPause();

	/** Overlays d'origine des meshes surlignés, restaurés à la désélection. */
	TMap<TWeakObjectPtr<UMeshComponent>, TWeakObjectPtr<UMaterialInterface>> SavedOverlays;

	FDelegateHandle InfoChangedHandle;

	// Interpolation de la loupe
	TWeakObjectPtr<USpringArmComponent> FocusArm;
	FVector FocusStartLocation = FVector::ZeroVector;
	FVector FocusEndLocation = FVector::ZeroVector;
	float FocusStartArmLength = 0.f;
	float FocusEndArmLength = 0.f;
	float FocusElapsed = -1.f; // < 0 : pas de focus en cours

	void ApplyHighlight(AActor* Actor);
	void RemoveHighlight();
	/** Lance l'interpolation de la caméra vers Origin. Retourne false sans bras de caméra. */
	bool StartFocus(const FVector& Origin, float Radius);
	void HandleInteractableInfoChanged(AActor* Actor);

	UFUNCTION()
	void HandleSelectedEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason);
};
