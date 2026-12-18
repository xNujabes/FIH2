// Retours visuels de l'écosystème, sans rien à placer dans les cartes (réglages : UEcosystemFeedbackSettings).
//  - US-52 : l'eau se trouble avec la pollution (brouillard de la carte plus dense et plus vert-brun,
//            image désaturée par un post-process transitoire, particules plus nombreuses et plus brunes).
//  - US-53 : particules en suspension dans la cuve et bulles d'O₂ des fucus matures ancrés.
//  - US-55 : la jauge globale du HUD pulse tant qu'elle est dans la zone de défaite, plus vite quand la défaite approche.
// Lit seulement l'écosystème (GetSnapshot) : ne modifie aucune règle de la simulation.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EcosystemFeedbackSubsystem.generated.h"

class AActor;
class AKelp;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UWidget;

UCLASS()
class FIH2_API UEcosystemFeedbackSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// USubsystem / UTickableWorldSubsystem
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Trouble actuel de l'eau (0 = claire, 1 = maximal), lissé. */
	UFUNCTION(BlueprintPure, Category = "Ecosystem|Feedback")
	float GetTurbidity() const { return Turbidity; }

private:
	struct FParticle
	{
		FVector Position = FVector::ZeroVector;
		FVector Direction = FVector::ForwardVector;
		float Size = 1.f;
		float Phase = 0.f;
	};

	struct FBubble
	{
		FVector Position = FVector::ZeroVector;
		float Size = 0.f;
		float Speed = 0.f;
		float Phase = 0.f;
		/** Hauteur déjà montée (cm). */
		float Risen = 0.f;
		bool bAlive = false;
	};

	void FindWaterBounds();
	void SetupTurbidity();
	void SetupParticles();
	void UpdateTurbidity(float DeltaTime);
	void UpdateSuspendedParticles(float DeltaTime);
	void UpdateBubbles(float DeltaTime);
	void UpdateGaugePulse(float DeltaTime);
	void RefreshKelps();
	void RefreshGaugeWidgets();
	/** Position de la caméra du joueur (centre du cube de particules) ; centre de la cuve à défaut. */
	FVector GetViewCenter() const;

	/** Volume d'eau de la cuve (invalide = pas de cuve : particules et bulles désactivées). */
	FBox WaterBounds = FBox(ForceInit);
	FRandomStream Random;
	float Time = 0.f;

	// US-52
	float Turbidity = 0.f;
	/** Dernier trouble poussé au brouillard et au matériau (-1 = jamais). */
	float LastAppliedTurbidity = -1.f;
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	float BaseFogDensity = 0.f;
	FLinearColor BaseFogColor = FLinearColor::Black;
	FColor BaseVolumetricAlbedo = FColor::White;
	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> TurbidityPostProcess;

	// US-53
	UPROPERTY(Transient)
	TObjectPtr<AActor> AmbientActor;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> ParticleInstances;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> BubbleInstances;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ParticleMaterial;
	TArray<FParticle> Particles;
	TArray<FBubble> Bubbles;
	TArray<FTransform> TransformScratch;
	TMap<TWeakObjectPtr<AKelp>, float> KelpBubbleCredit;
	float KelpRefreshTimer = 0.f;
	bool bLoggedFirstBubble = false;

	// US-55
	TArray<TWeakObjectPtr<UWidget>> GaugeWidgets;
	TArray<FVector2D> GaugeWidgetBaseScale;
	TArray<float> GaugeWidgetBaseOpacity;
	float GaugeWidgetSearchTimer = 0.f;
	float PulsePhase = 0.f;
	float PulseBlend = 0.f;
	bool bPulseApplied = false;
};
