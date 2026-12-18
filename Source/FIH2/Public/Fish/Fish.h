// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Actor.h"
#include "System/Eatable.h"
#include "System/Interactable.h"
#include "Fish.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHungerChangedDelegate);
class AFish;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFishGrowthProgressChangedDelegate, AFish*, Fish, float, NewProgress);

UENUM(BlueprintType)
enum class EFoodPreferences : uint8
{
	Omnivore UMETA(DisplayName = "Omnivore"),
	Carnivore UMETA(DisplayName = "Carnivore"),
	Herbivore UMETA(DisplayName = "Herbivore"),
	Crab UMETA(DisplayName = "Only eats crabs")
};

class AFishEgg;

/**
 * Reproduction et cycle de vie propres à une espèce de poisson (réglés dans le Blueprint du poisson).
 * UEcosystemSubsystem gère la reproduction mais lit ces valeurs sur chaque poisson.
 */
USTRUCT(BlueprintType)
struct FFishReproductionSettings
{
	GENERATED_BODY()

	/** COOLDOWN_REPRO [s] : délai moyen entre deux pontes pour un adulte nourri. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction", meta = (ClampMin = "5"))
	float ReproCooldown = 100.f;

	/** Variation aléatoire du délai (0,2 = ±20 %). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction", meta = (ClampMin = "0", ClampMax = "0.9"))
	float ReproCooldownJitter = 0.2f;

	/** SEUIL_SATIETE_REPRO : Hunger minimal (0–3) pour qu'un adulte ponde. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction", meta = (ClampMin = "0", ClampMax = "3"))
	int32 ReproMinHunger = 2;

	/** MATURATION_ALEVIN [s] : durée du stade alevin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction|Fry", meta = (ClampMin = "1"))
	float MaturationTime = 30.f;

	/** Échelle de l'alevin à la naissance, relative à l'adulte (grandit jusqu'à 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction|Fry", meta = (ClampMin = "0.1", ClampMax = "1"))
	float FryStartScale = 0.5f;

	/** Hunger (0–3) de l'alevin à la naissance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction|Fry", meta = (ClampMin = "0", ClampMax = "3"))
	int32 FryStartHunger = 2;

	/** Hauteur [cm] au-dessus de l'œuf où apparaît l'alevin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction|Fry", meta = (ClampMin = "0"))
	float FrySpawnDistance = 60.f;

	/** Classe d'œuf pondu (vide = AFishEgg, sphère provisoire). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction|Egg")
	TSubclassOf<AFishEgg> EggClass;

	/** INCUBATION_OEUF [s] */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction|Egg", meta = (ClampMin = "1"))
	float EggIncubationTime = 20.f;

	/** D-10 : l'œuf meurt si la pollution est en zone rouge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction|Egg")
	bool bEggDiesInRedPollution = true;

	/** Échelle monde de l'œuf (sphère de base = 100 cm : 0,8 = 80 cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction|Egg", meta = (ClampMin = "0.01"))
	float EggScale = 0.8f;

	/** Distance [cm] sous le parent où l'œuf est pondu (toujours remonté au-dessus du sol). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reproduction|Egg", meta = (ClampMin = "0"))
	float EggDropOffset = 60.f;
};

UCLASS()
class FIH2_API AFish : public APawn, public IInteractable
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AFish();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	USphereComponent* CollisionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* Mesh;
	

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	virtual void PossessedBy(AController* NewController) override;

	UPROPERTY(BlueprintAssignable, BlueprintCallable, Category = "AI|Hunger")
	FOnHungerChangedDelegate OnHungerChanged;

	UPROPERTY(BlueprintReadOnly, VisibleInstanceOnly, Category = "Fish|Status")
	int Hunger = 1;

	UPROPERTY(BlueprintReadOnly, VisibleInstanceOnly, Category = "Fish|Status")
	bool bIsStimulated = false;

	UPROPERTY(BlueprintReadOnly, VisibleInstanceOnly, Category = "Fish|Movement")
	bool bIsHeldByPlayer = false;
	
	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Fish|Status")
	EFoodPreferences FoodPreferences = EFoodPreferences::Herbivore;

	/**
	 * SEUIL_SATIETE (0–3) : à partir de cette faim, le poisson est rassasié et ne mange plus (Q-02, option A).
	 * La nourriture qu'il ignore finit par pourrir et polluer. Garder BT_Fish cohérent (décorateur « Hunger < 3 »).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Status", meta = (ClampMin = "1", ClampMax = "3"))
	int32 SatietyHunger = 3;

	/** Mesh de l'alevin (même longueur que l'adulte) ; vide = le mesh adulte sert aussi à l'alevin. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Growth")
	TObjectPtr<UStaticMesh> FryMesh;

	/**
	 * ANIM_NAGE_VITESSE_PLEINE : fraction de la vitesse max (UFishSteeringMovement) à partir de laquelle le matériau
	 * joue la nage complète ; en dessous, il mélange idle et nage.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0.05", ClampMax = "1"))
	float SwimAnimFullSpeedFraction = 0.6f;

	/** ANIM_FONDU [1/s] : vitesse de transition idle ↔ nage ↔ se débat. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0.5", ClampMax = "20"))
	float AnimBlendSpeed = 4.f;

	/** ANIM_PAS [s] : intervalle de mise à jour des paramètres d'animation du matériau. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0.02", ClampMax = "0.5"))
	float AnimUpdateInterval = 0.1f;

	/** FAMINE_TEINTE par niveau de faim (index = Hunger 0..3) : 0 = couleur normale, 1 = rouge de famine. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim")
	TArray<float> FamineTintByHunger = {1.f, 0.5f, 0.f, 0.f};

	/**
	 * FAMINE_NAGE_FACTEUR par niveau de faim (index = Hunger 0..3) [0,2–1] : multiplie l'amplitude de nage du matériau.
	 * Un poisson affamé bat mollement de la queue (US-06). Visuel seulement : la vitesse réelle ne change pas.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim")
	TArray<float> FamineSwimFactorByHunger = {0.45f, 0.75f, 1.f, 1.f};

	/**
	 * Overlay du poisson affamé (US-06) : rouge clignotant, visible à travers les autres objets (M_HungerXRay, construit
	 * par SourceArt/_Scripts/ue_build_materials.py). Vide ou introuvable = pas d'overlay.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim")
	TSoftObjectPtr<UMaterialInterface> HungerOverlayMaterial = TSoftObjectPtr<UMaterialInterface>(
		FSoftObjectPath(TEXT("/Game/Material/M_HungerXRay.M_HungerXRay")));

	/** FAMINE_XRAY_SEUIL (0–3) : l'overlay clignote tant que Hunger est inférieur ou égal à ce seuil. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0", ClampMax = "3"))
	int32 HungerOverlayMaxHunger = 1;

	/**
	 * Paramètres de nage (MF_FishSwim) recopiés du matériau du poisson vers ses overlays (sélection, faim).
	 * Sans cela, l'overlay ondule avec les valeurs par défaut alors que l'alevin (MI_..._Fry) a les siennes : la
	 * surbrillance se décolle du corps. Garder aligné sur build_mf_fish() dans ue_build_materials.py.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim")
	TArray<FName> OverlaySyncedSwimParams = {
		TEXT("IdleAmp"), TEXT("SwimAmp"), TEXT("StruggleAmp"), TEXT("HeadTwist"), TEXT("HeadSway"), TEXT("BodyMaskPow"),
		TEXT("IdleFreq"), TEXT("SwimFreq"), TEXT("StruggleFreq"), TEXT("WaveK"), TEXT("FinAmp"), TEXT("FinFreq"), TEXT("BobAmp")};

	/** ECLOSION_POP_ECHELLE_DEPART [0,05–1] : à l'éclosion, l'alevin apparaît à cette fraction de sa taille puis grandit d'un coup. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0.05", ClampMax = "1"))
	float HatchPopStartFactor = 0.2f;

	/** ECLOSION_POP_DUREE [s] [0,1–2] : durée de cette apparition. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0.1", ClampMax = "2"))
	float HatchPopDuration = 0.6f;

	/** MATURATION_POP_ECHELLE_DEPART [0,5–1] : au passage alevin → adulte, le poisson se contracte à cette fraction puis reprend sa taille. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0.5", ClampMax = "1"))
	float MaturePopStartFactor = 0.85f;

	/** MATURATION_POP_DUREE [s] [0,1–2] : durée de ce passage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0.1", ClampMax = "2"))
	float MaturePopDuration = 0.45f;

	/** POP_DEPASSEMENT [0–4] : dépassement de la taille finale en fin de pop (0 = aucun, 1,7 = rebond net). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0", ClampMax = "4"))
	float PopOvershoot = 1.7f;

	/** POP_PAS [s] [0,01–0,05] : pas de mise à jour du pop (plus fin que ANIM_PAS pour rester fluide). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Anim", meta = (ClampMin = "0.01", ClampMax = "0.05"))
	float PopStepInterval = 0.02f;

	/** Croissance de l'alevin : 0 à la naissance, 1 = adulte (piloté par UEcosystemSubsystem, comme le kelp). */
	UPROPERTY(BlueprintReadOnly, VisibleInstanceOnly, Category = "Fish|Growth")
	float GrowthProgress = 1.f;

public:
	/** Émis quand la croissance de l'alevin avance (au plus une fois par point de pourcentage). */
	UPROPERTY(BlueprintAssignable, Category = "Fish|Growth")
	FOnFishGrowthProgressChangedDelegate OnGrowthProgressChanged;

	/** Reproduction, œuf et alevin de cette espèce (lus par UEcosystemSubsystem). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fish|Reproduction")
	FFishReproductionSettings Reproduction;

protected:


public:

	UFUNCTION(BlueprintPure, Category = "Fish|Status")
	int GetHunger() const;

	UFUNCTION(BlueprintCallable, Category = "Fish|Status")
	void SetHunger(int32 NewHunger);

	UFUNCTION(BlueprintCallable, Category = "Fish|Status")
	void AddHunger(int32 AddedHunger);


	UFUNCTION(BlueprintPure, Category = "Fish|Status")
	bool IsStimulated() const;

	/**
	 * Le poisson peut-il mourir de faim maintenant ? Faux pendant le tutoriel guidé (UEcosystemSubsystem::IsStarvationEnabled).
	 * BP_Fish le teste avant de détruire un poisson arrivé à 0 de faim.
	 */
	UFUNCTION(BlueprintPure, Category = "Fish|Status")
	bool CanStarveToDeath() const;

	/** Faim figée par la config du niveau (ULevelConfig::bHungerDecayEnabled faux, ex. menu) : toute baisse est ignorée. */
	UFUNCTION(BlueprintPure, Category = "Fish|Status")
	bool IsHungerDecayBlocked() const;

	/** Rassasié : ne mange plus tant que sa faim n'est pas redescendue sous SatietyHunger. */
	UFUNCTION(BlueprintPure, Category = "Fish|Status")
	bool IsSated() const { return Hunger >= SatietyHunger; }

	/**
	 * A fish is kinematic and moves ONLY through its UFishSteeringMovement.
	 * The player controller calls this while the fish is held with the physics handle: the body then simulates
	 * physics so it can be dragged (steering stands aside). When released, the fish is kinematic again.
	 */
	UFUNCTION(BlueprintCallable, Category = "Fish|Movement")
	void SetHeldByPlayer(bool bHeld);

	UFUNCTION(BlueprintPure, Category = "Fish|Movement")
	bool IsHeldByPlayer() const { return bIsHeldByPlayer; }

	UFUNCTION(BlueprintCallable, Category = "Fish|Status")
	void SetIsStimulated(bool bNewStimulated);
	
	UFUNCTION(BlueprintPure, Category = "Fish|Growth")
	float GetGrowthProgress() const { return GrowthProgress; }

	UFUNCTION(BlueprintPure, Category = "Fish|Growth")
	bool IsAdult() const { return GrowthProgress >= 1.f; }

	/** Fixe la croissance (0–1). Diffuse OnGrowthProgressChanged seulement si le pourcentage entier change. */
	UFUNCTION(BlueprintCallable, Category = "Fish|Growth")
	void SetGrowthProgress(float InProgress);

	/**
	 * Échelle de croissance posée par l'écosystème (alevin → adulte). L'échelle affichée est cette base multipliée
	 * par le pop en cours : passer par ici plutôt que SetActorScale3D pour ne pas écraser l'animation.
	 */
	void SetBaseScale(const FVector& InScale);

	/** Apparition à l'éclosion : l'alevin part de HatchPopStartFactor et grandit avec un léger rebond. */
	UFUNCTION(BlueprintCallable, Category = "Fish|Anim")
	void PlayHatchPop() { PlayScalePop(HatchPopStartFactor, HatchPopDuration); }

	/** Passage à l'adulte : contraction puis retour à la taille avec rebond (masque le changement de mesh). */
	UFUNCTION(BlueprintCallable, Category = "Fish|Anim")
	void PlayMaturePop() { PlayScalePop(MaturePopStartFactor, MaturePopDuration); }

	/**
	 * Variante d'un overlay (surbrillance, faim) qui ondule exactement comme ce poisson : instance dynamique de Base
	 * avec les paramètres de nage du matériau actuel du mesh (alevin ou adulte). Mise en cache ; Base si rien à recopier.
	 */
	UMaterialInterface* GetMatchingOverlay(UMaterialInterface* Base);

private:
	/** Mesh adulte (celui du Blueprint), mémorisé au BeginPlay pour basculer alevin ↔ adulte. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> AdultMesh;

	FTimerHandle AnimTimer;
	FTimerHandle PopTimer;
	/** HungerOverlayMaterial chargé au BeginPlay. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LoadedHungerOverlay;

	/** Overlays recopiés pour le mesh actuel (clé : overlay d'origine). Vidé au passage alevin → adulte. */
	UPROPERTY(Transient)
	TMap<TObjectPtr<UMaterialInterface>, TObjectPtr<UMaterialInterface>> MatchingOverlays;

	/** Overlay d'origine d'un overlay posé (lui-même, ou le parent d'une variante de MatchingOverlays). */
	UMaterialInterface* GetOverlayBase(UMaterialInterface* Overlay) const;
	/** Échelle de croissance (voir SetBaseScale) ; captée sur l'acteur si elle n'a jamais été posée. */
	FVector BaseScale = FVector::OneVector;
	bool bHasBaseScale = false;
	float PopFromFactor = 1.f;
	float PopDuration = 0.f;
	float PopElapsed = 0.f;
	float SwimAnim = 0.f;
	float StruggleAnim = 0.f;

	/** Nage / se débat : lissés à partir de la vitesse et de l'état « tenu ». */
	void UpdateMaterialAnim();
	/** Teinte de famine selon Hunger. */
	void UpdateFamineTint();
	/** Mesh alevin tant que la croissance n'est pas finie, adulte ensuite. */
	void ApplyGrowthMesh();
	/**
	 * Pose ou retire l'overlay de faim. Ne remplace jamais un autre overlay (surbrillance de sélection, tutoriel) :
	 * appelé à chaque pas d'animation, il reprend la main dès que la sélection rend l'overlay.
	 */
	void UpdateHungerOverlay();
	/** Lance un pop d'échelle de FromFactor × base vers la base, en Duration secondes. */
	void PlayScalePop(float FromFactor, float Duration);
	void UpdateScalePop();
	/** Facteur du pop à l'instant courant (1 hors pop). */
	float GetPopFactor() const;

public:

	virtual FText GetName_Implementation() override;
	virtual FText GetDescription_Implementation() override;
	virtual bool GetInfoProgress_Implementation(float& OutProgress, FText& OutLabel) override;
};
