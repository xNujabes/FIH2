// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Inanimate/Inanimate.h"
#include "Kelp.generated.h"

class AFood;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnKelpMaturedDelegate, AKelp*, Kelp);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnKelpGrowthProgressChangedDelegate, AKelp*, Kelp, float, NewProgress);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnKelpFruitSpawnedDelegate, AKelp*, Kelp, AFood*, SpawnedFruit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnKelpFruitDetachedDelegate, AKelp*, Kelp, AFood*, DetachedFruit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnKelpSupportChangedDelegate, AKelp*, Kelp);

UCLASS()
class FIH2_API AKelp : public AInanimate
{
	GENERATED_BODY()

public:
	AKelp();
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Growth", meta = (ClampMin = "0.1"))
	float GrowthDuration = 20.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Growth", meta = (ClampMin = "0.01"))
	float GrowthUpdateInterval = 0.1f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kelp|Growth")
	float GrowthProgress = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Growth")
	FVector InitialScale = FVector(0.2f, 0.2f, 0.05f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Growth")
	FVector MatureScale = FVector(1.0f, 1.0f, 1.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Growth")
	bool bScaleHeightOnly = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Growth")
	bool bStartMature = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kelp|Growth")
	bool bIsMature = false;
	
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Spawning")
	TSubclassOf<AFood> FruitClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Spawning")
	TArray<TSubclassOf<AFood>> FruitClasses;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Spawning", meta = (ClampMin = "1"))
	int32 MaxFruitCount = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Spawning", meta = (ClampMin = "0.1"))
	float SpawnInterval = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Spawning", meta = (ClampMin = "0.0"))
	float InitialSpawnDelay = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Spawning")
	TArray<FName> FruitSocketNames;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Spawning")
	TArray<FVector> FruitSpawnOffsets;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Spawning")
	FVector DefaultFruitSpawnOffset = FVector(0.0f, 0.0f, 150.0f);
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Kelp|Spawning")
	TArray<AFood*> ActiveFruits;
	
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kelp|Support")
	UPhysicsConstraintComponent* AttachConstraint;
	/** KELP_BASE_DECALAGE [cm, repère local du mesh, avant échelle] : décalage ajouté au point de base.
	 *  Avec bAutoBaseFromMeshBounds, il s'ajoute au bas des bornes du mesh ; sinon il désigne seul la base. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Support")
	FVector BaseLocalOffset = FVector::ZeroVector;
	/** KELP_BASE_AUTO : la base d'attache est le centre de la face inférieure des bornes du mesh (pas son pivot).
	 *  Le kelp s'ancre au sol par le pied, même si le pivot du modèle est au milieu (ex. cube temporaire). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Support")
	bool bAutoBaseFromMeshBounds = true;
	/** KELP_ENFONCEMENT [cm, monde] : profondeur à laquelle le pied du kelp est planté sous le sol,
	 *  pour ne plus voir le bout de la tige. [0–50] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Support", meta = (ClampMin = "0"))
	float AnchorDepth = 10.f;
	/** KELP_REANCRAGE_CONTINU : un kelp non attaché (et non tenu) réessaie de s'ancrer toutes les ReattachRetryDelay secondes
	 *  jusqu'à y parvenir, au lieu de rester couché au sol. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Support")
	bool bRetryAttachUntilAnchored = true;
	UPROPERTY(EditAnywhere, Category = "Kelp|Support")
	TEnumAsByte<ECollisionChannel> AttachTraceChannel = ECC_Visibility;
	UPROPERTY(EditAnywhere, Category = "Kelp|Support")
	float AttachTraceUp = 10.f;
	UPROPERTY(EditAnywhere, Category = "Kelp|Support")
	float AttachTraceDown = 30.f;
	UPROPERTY(EditAnywhere, Category = "Kelp|Support")
	float DetachStrainThreshold = 40.f;
	UPROPERTY(EditAnywhere, Category = "Kelp|Support")
	float DetachHoldTime = 0.4f;
	UPROPERTY(EditAnywhere, Category = "Kelp|Support")
	float StrainRecoveryMultiplier = 2.f;
	/** Délai (s) après le relâchement avant une nouvelle tentative d'attache, si le kelp n'est toujours pas attaché. 0 = désactivé. */
	UPROPERTY(EditAnywhere, Category = "Kelp|Support", meta = (ClampMin = "0.0"))
	float ReattachRetryDelay = 3.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kelp|Support")
	bool bIsAttached = false;
	/** Tag de composant qui rend une surface d'attache valide sans rendre tout l'acteur support
	 *  (ex. le composant SM_SeabedTank de BP_Tank, mais pas ses murs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kelp|Support")
	FName SupportComponentTag = TEXT("SupportSurface");
	/** Tentatives d'attache après l'apparition, espacées de ReattachRetryDelay : un kelp posé au-dessus du sol tombe puis s'attache. 0 = aucune. */
	UPROPERTY(EditAnywhere, Category = "Kelp|Support", meta = (ClampMin = "0"))
	int32 SpawnAttachRetries = 10;
	/** Au démarrage : hauteur [cm] au-dessus de la base d'où part le tracé (rattrape un kelp placé légèrement sous le relief). */
	UPROPERTY(EditAnywhere, Category = "Kelp|Support", meta = (ClampMin = "0"))
	float SpawnAttachTraceUp = 500.f;
	/** Au démarrage : profondeur [cm] du tracé sous la base. Le kelp est posé directement sur le sol trouvé, sans tomber
	 *  (un corps qui tombe sur une pente peut traverser une collision en triangles). */
	UPROPERTY(EditAnywhere, Category = "Kelp|Support", meta = (ClampMin = "0"))
	float SpawnAttachTraceDown = 5000.f;


	// ------------------------------------------------------------ Animation d'attache
	/** KELP_ATTACHE_OSCILLATION_PIC [1–6] : à l'ancrage, l'ondulation du fucus part de ce multiple et revient à 1 (le kelp « se pose »). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kelp|Anim", meta = (ClampMin = "1", ClampMax = "6"))
	float AttachSwayPeak = 3.f;

	/** KELP_ATTACHE_OSCILLATION_DUREE [s] [0,2–4] : durée du retour à l'ondulation normale. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kelp|Anim", meta = (ClampMin = "0.2", ClampMax = "4"))
	float AttachSwayDuration = 1.6f;

	/** KELP_ATTACHE_DELAI_DEMARRAGE [s] [0–5] : pas d'animation pour les kelps qui s'ancrent avant ce temps de jeu (décor du niveau). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kelp|Anim", meta = (ClampMin = "0", ClampMax = "5"))
	float AttachAnimMinWorldTime = 1.f;

	/** KELP_ATTACHE_PAS [s] [0,01–0,1] : pas de mise à jour de l'animation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kelp|Anim", meta = (ClampMin = "0.01", ClampMax = "0.1"))
	float AttachSwayStep = 0.03f;

	/**
	 * KELP_PLANTATION_DUREE [s] [0–1,5] : le kelp glisse et se redresse jusqu'à son point d'ancrage au lieu d'y être
	 * téléporté, puis le joint est créé. 0 = ancrage instantané. Jamais pour le décor (voir AttachAnimMinWorldTime).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kelp|Anim", meta = (ClampMin = "0", ClampMax = "1.5"))
	float PlantDuration = 0.45f;

	/** KELP_PLANTATION_PAS [s] [0,005–0,05] : pas de mise à jour de la plantation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kelp|Anim", meta = (ClampMin = "0.005", ClampMax = "0.05"))
	float PlantStep = 0.016f;

	UPROPERTY(BlueprintAssignable, Category = "Kelp|Events")
	FOnKelpMaturedDelegate OnKelpMatured;
	UPROPERTY(BlueprintAssignable, Category = "Kelp|Events")
	FOnKelpGrowthProgressChangedDelegate OnGrowthProgressChanged;
	UPROPERTY(BlueprintAssignable, Category = "Kelp|Events")
	FOnKelpFruitSpawnedDelegate OnFruitSpawned;
	UPROPERTY(BlueprintAssignable, Category = "Kelp|Events")
	FOnKelpFruitDetachedDelegate OnFruitDetached;
	UPROPERTY(BlueprintAssignable, Category = "Kelp|Events")
	FOnKelpSupportChangedDelegate OnAttachedToSupport;
	UPROPERTY(BlueprintAssignable, Category = "Kelp|Events")
	FOnKelpSupportChangedDelegate OnDetachedFromSupport;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Upright", meta = (ClampMin = "0.0"))
	float UprightStrength = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kelp|Upright", meta = (ClampMin = "0.0"))
	float UprightDamping = 9.f;

	UFUNCTION(BlueprintCallable, Category = "Kelp|Growth")
	void StartGrowth();
	UFUNCTION(BlueprintCallable, Category = "Kelp|Growth")
	void SetGrowthProgress(float InProgress);
	UFUNCTION(BlueprintPure, Category = "Kelp|Growth")
	float GetGrowthProgress() const { return GrowthProgress; }
	UFUNCTION(BlueprintPure, Category = "Kelp|Growth")
	bool IsMature() const { return bIsMature; }
	UFUNCTION(BlueprintPure, Category = "Kelp|Spawning")
	int32 GetActiveFruitCount() const;
	UFUNCTION(BlueprintPure, Category = "Kelp|Spawning")
	TSubclassOf<AFood> GetFruitClassToSpawn() const;
	UFUNCTION(BlueprintCallable, Category = "Kelp|Spawning")
	bool TrySpawnFruit();
	
	
	UFUNCTION(BlueprintCallable, Category = "Kelp|Support")
	bool TryAttach();
	UFUNCTION(BlueprintCallable, Category = "Kelp|Support")
	void Detach();
	UFUNCTION(BlueprintPure, Category = "Kelp|Support")
	bool IsAttached() const { return bIsAttached; }
	/** Point de base du kelp dans le repère local du mesh (avant échelle) : bas des bornes du mesh + BaseLocalOffset. */
	UFUNCTION(BlueprintPure, Category = "Kelp|Support")
	FVector GetBaseLocalPoint() const;

	/** Called by the controller every frame while the kelp is grabbed. */
	void ReportGrabStrain(float Strain, float DeltaTime);
	/** Called by the controller when the player lets go. */
	void NotifyReleased();
	
	virtual FText GetName_Implementation() override;
	virtual FText GetDescription_Implementation() override;
	virtual bool GetInfoProgress_Implementation(float& OutProgress, FText& OutLabel) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	
	void UpdateGrowth();
	void OnMatured();
	void StartFruitSpawning();
	void HandleSpawnFruitTimer();
	bool GetAvailableSpawnTransform(FName& OutSocketName, FTransform& OutTransform);
	UFUNCTION()
	void HandleFruitDetached(AFood* DetachedFruit);
	UFUNCTION()
	void HandleFruitDestroyed(AActor* DestroyedActor);

private:
	FTimerHandle GrowthTimerHandle;
	FTimerHandle FruitSpawnTimerHandle;
	FTimerHandle ReattachTimerHandle;
	void HandleReattachRetry();

	FTimerHandle AttachSwayTimer;
	float AttachSwayElapsed = 0.f;

	// Plantation : le corps passe en cinématique et rejoint sa pose d'ancrage, puis le joint est créé (FinishAttach).
	FTimerHandle PlantTimer;
	bool bIsPlanting = false;
	float PlantElapsed = 0.f;
	FVector PlantStartLocation = FVector::ZeroVector;
	FQuat PlantStartRotation = FQuat::Identity;
	FRotator PlantTargetRotation = FRotator::ZeroRotator;
	FVector PlantAnchorPoint = FVector::ZeroVector;
	TWeakObjectPtr<AActor> PlantSupportActor;
	TWeakObjectPtr<UPrimitiveComponent> PlantSupportComp;
	void UpdatePlanting();
	/** Pose debout, base sur AnchorPoint, puis joint rigide. Faux si le joint n'a pas pu être créé. */
	bool FinishAttach(AActor* SupportActor, UPrimitiveComponent* SupportComp, const FVector& AnchorPoint, const FRotator& Rotation);
	/** Position de l'acteur qui place la base sur AnchorPoint avec Rotation et l'échelle actuelle. */
	FVector GetAnchoredLocation(const FVector& AnchorPoint, const FRotator& Rotation) const;
	/** Ondulation renforcée qui retombe (CPD AnimEnabled du fucus) : le kelp qui vient de s'ancrer oscille puis se calme. */
	void PlayAttachSway();
	void UpdateAttachSway();
	/** Tracé d'attache avec des distances explicites [cm, avant échelle du mesh pour TryAttach()]. bScaleBySize : multiplier par l'échelle Z du mesh. */
	bool TryAttachWithTrace(float TraceUp, float TraceDown, bool bScaleBySize);
	/** Change l'échelle du kelp. Attaché : la base reste sur le point d'ancrage (le joint est recréé), sinon l'échelle se fait autour du pivot. */
	void ApplyScaleKeepingBase(const FVector& NewScale);
	float CurrentGrowthTime = 0.0f;

	float StrainTimer = 0.f;
	TWeakObjectPtr<AActor> AttachedSupport;
	/** Composant support du joint d'attache (pour recréer le joint pendant la croissance). */
	TWeakObjectPtr<UPrimitiveComponent> AttachedSupportComp;
	/** Point d'ancrage au sol [monde], où se trouve la base du kelp attaché. */
	FVector AnchorWorldPoint = FVector::ZeroVector;
	/** Tentatives d'attache restantes depuis l'apparition (voir SpawnAttachRetries). */
	int32 SpawnAttachAttemptsLeft = 0;
	
	// TODO: Kelp produces oxygen (integrate with ecosystem / oxygen manager)
};
