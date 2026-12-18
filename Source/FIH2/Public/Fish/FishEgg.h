// Œuf de poisson (D-09) : pondu par un adulte, il tombe sur le sable puis éclot en alevin.
// L'incubation est pilotée par UEcosystemSubsystem (pause quand le joueur le tient, mort en pollution rouge : D-10).
// Le mesh par défaut est une sphère de base : remplacer par un Blueprint BP_FishEgg pour le rendu final.

#pragma once

#include "CoreMinimal.h"
#include "Inanimate/Inanimate.h"
#include "FishEgg.generated.h"

class AFish;

UCLASS()
class FIH2_API AFishEgg : public AInanimate
{
	GENERATED_BODY()

public:
	AFishEgg();

	/** Embryon visible dans la coque (mesh choisi dans BP_FishEgg) : il bouge en idle par son matériau (MF_EggEmbryoIdle). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> EmbryoMesh;

	/** Goutte d'huile (vésicule vitelline) dans la coque, sans animation. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> OilMesh;

	/** Œuf tenu par le joueur : l'embryon se fige (comme l'incubation). Sans effet si l'état ne change pas. */
	void SetHeldVisual(bool bHeld);

	/** Classe du poisson qui sortira de l'œuf (celle du parent). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Egg")
	TSubclassOf<AFish> FishClass;

	/** Échelle adulte du parent : l'alevin grandira jusqu'à elle. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Egg")
	FVector AdultScale = FVector::OneVector;

	/** Durée totale d'incubation [s]. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Egg")
	float IncubationDuration = 0.f;

	/** Temps restant avant l'éclosion [s] (décrémenté par le sous-système d'écosystème). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Egg")
	float IncubationRemaining = 0.f;

	/** Copie de la règle de l'espèce : l'œuf meurt si la pollution est en zone rouge. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Egg")
	bool bDiesInRedPollution = true;

	/** Initialise l'œuf juste après la ponte. */
	void InitEgg(TSubclassOf<AFish> InFishClass, const FVector& InAdultScale, float InIncubationDuration, bool bInDiesInRedPollution = true);

	/** 0 à la ponte, 1 à l'éclosion. */
	UFUNCTION(BlueprintPure, Category = "Egg")
	float GetIncubationProgress() const;

	virtual FText GetName_Implementation() override;
	virtual FText GetDescription_Implementation() override;
	virtual bool GetInfoProgress_Implementation(float& OutProgress, FText& OutLabel) override;

	/** Fait avancer l'incubation ; prévient le panneau d'infos quand la seconde affichée change. */
	void AdvanceIncubation(float DeltaSeconds);

	// ------------------------------------------------------------ Annonce de l'éclosion (animation)
	/** ECLOSION_ANNONCE_DUREE [s] [0–10] : avant l'éclosion, l'œuf gonfle et l'embryon s'agite pendant ce temps. 0 = désactivé. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Egg|Anim", meta = (ClampMin = "0", ClampMax = "10"))
	float HatchWarningTime = 3.f;

	/** ECLOSION_GONFLEMENT [0–0,6] : gonflement de la coque juste avant l'éclosion (0,2 = +20 %). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Egg|Anim", meta = (ClampMin = "0", ClampMax = "0.6"))
	float HatchSwellAmount = 0.2f;

	/** ECLOSION_TREMBLEMENT [0–0,15] : pulsation de la coque qui s'ajoute au gonflement (fraction de l'échelle). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Egg|Anim", meta = (ClampMin = "0", ClampMax = "0.15"))
	float HatchTrembleAmount = 0.04f;

	/** ECLOSION_TREMBLEMENT_FREQ [Hz] [1–15] : fréquence de cette pulsation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Egg|Anim", meta = (ClampMin = "1", ClampMax = "15"))
	float HatchTrembleFrequency = 6.f;

	/** ECLOSION_AGITATION_EMBRYON [1–4] : amplitude de l'idle de l'embryon juste avant l'éclosion (1 = idle normal). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Egg|Anim", meta = (ClampMin = "1", ClampMax = "4"))
	float HatchEmbryoAgitation = 2.f;

	/** ECLOSION_PAS [s] [0,01–0,1] : pas de mise à jour de l'annonce (l'incubation avance par pas de simulation, plus grossiers). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Egg|Anim", meta = (ClampMin = "0.01", ClampMax = "0.1"))
	float HatchAnimStep = 0.03f;

protected:
	virtual void BeginPlay() override;

private:
	bool bHeldVisual = false;

	FTimerHandle HatchAnimTimer;
	/** Échelle de l'œuf avant l'annonce. */
	FVector RestScale = FVector::OneVector;
	/** Avancement lissé de l'annonce : 0 au début, 1 à l'éclosion. */
	float HatchAnimAlpha = 0.f;
	float HatchAnimTime = 0.f;

	void StartHatchAnim();
	void UpdateHatchAnim();
	/** Amplitude de l'idle de l'embryon : 0 si tenu, sinon de 1 à HatchEmbryoAgitation selon l'annonce. */
	float GetEmbryoAnimAmount() const;
};
