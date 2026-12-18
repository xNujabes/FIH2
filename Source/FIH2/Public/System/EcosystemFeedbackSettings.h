// Réglages des retours visuels de l'écosystème (Project Settings > Game > FIH2 Feedback), stockés dans DefaultGame.ini.
// US-52 : eau qui se trouble avec la pollution. US-53 : particules en suspension et bulles d'O₂ des fucus.
// US-55 : jauge globale qui pulse quand elle entre dans la zone de défaite.
// Toutes les valeurs sont modifiables sans recompiler ; le nom MAJUSCULE de chaque commentaire est celui de la doc.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "EcosystemFeedbackSettings.generated.h"

class UMaterialInterface;
class UStaticMesh;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "FIH2 Feedback"))
class FIH2_API UEcosystemFeedbackSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UEcosystemFeedbackSettings* Get() { return GetDefault<UEcosystemFeedbackSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// ---------------------------------------------------------------- Cuve
	/** Nom du composant boîte de la cuve (BP_Tank) qui délimite l'eau : particules et bulles y restent. */
	UPROPERTY(Config, EditAnywhere, Category = "Tank")
	FName WaterComponentName = TEXT("Water");

	// ---------------------------------------------------------------- US-52 : eau trouble
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity")
	bool bTurbidityEnabled = true;

	/** TURBIDITE_POLLUTION_DEBUT : pollution (0–100) où l'eau commence à se troubler. [0–60] */
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity", meta = (ClampMin = "0", ClampMax = "100"))
	float TurbidityPollutionStart = 20.f;

	/** TURBIDITE_POLLUTION_MAX : pollution où le trouble est maximal. [40–100] */
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity", meta = (ClampMin = "1", ClampMax = "100"))
	float TurbidityPollutionFull = 80.f;

	/** TURBIDITE_LISSAGE : vitesse de suivi (1/s) ; la pollution change par pas de 0,5 s, le trouble suit en douceur. [0,1–3] */
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity", meta = (ClampMin = "0.05"))
	float TurbidityInterpSpeed = 0.6f;

	/** TURBIDITE_BROUILLARD_MULT : densité du brouillard de la carte multipliée par ce facteur au trouble maximal. [1–4] */
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity", meta = (ClampMin = "1"))
	float TurbidityFogDensityMultiplier = 2.f;

	/** TURBIDITE_TEINTE_BROUILLARD : couleur du brouillard multipliée par cette teinte au maximum (moins de bleu = vert-brun). */
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity")
	FLinearColor TurbidityFogTint = FLinearColor(0.95f, 1.f, 0.5f);

	/** TURBIDITE_SATURATION : saturation de l'image au trouble maximal (1 = inchangée). [0,4–1] */
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity", meta = (ClampMin = "0", ClampMax = "2"))
	float TurbiditySaturation = 0.7f;

	/** TURBIDITE_CONTRASTE : contraste de l'image au trouble maximal (1 = inchangé). [0,7–1] */
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity", meta = (ClampMin = "0", ClampMax = "2"))
	float TurbidityContrast = 0.9f;

	/** TURBIDITE_TEINTE_IMAGE : teinte de l'image au trouble maximal (blanc = inchangée). */
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity")
	FLinearColor TurbiditySceneTint = FLinearColor(0.95f, 1.f, 0.8f);

	/** Priorité du post-process de trouble, au-dessus des volumes de la carte. */
	UPROPERTY(Config, EditAnywhere, Category = "Turbidity")
	float TurbidityPostProcessPriority = 10.f;

	// ---------------------------------------------------------------- US-53 : particules et bulles
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	bool bAmbientParticlesEnabled = true;

	/** Mesh d'une particule ou d'une bulle (sphère de 100 cm de diamètre : l'échelle se calcule là-dessus). */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	TSoftObjectPtr<UStaticMesh> ParticleMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));

	/** Diamètre (cm) du mesh de particule à l'échelle 1. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles", meta = (ClampMin = "1"))
	float ParticleMeshDiameter = 100.f;

	/** Matériau des particules en suspension (paramètres « Color » et « Opacity »). */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	TSoftObjectPtr<UMaterialInterface> SuspendedParticleMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Material/Ambient/M_AmbientParticle.M_AmbientParticle")));

	/** PARTICULES_ZONE : côté (cm) du cube centré sur la caméra où vivent les particules (la cuve fait ~210 x 210 x 100 m). [2000–8000] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles", meta = (ClampMin = "500"))
	float SuspendedParticleRegionSize = 4000.f;

	/** PARTICULES_AVANCE : décalage du cube devant la caméra, en fraction de son côté (0 = centré sur la caméra). [0–0,5] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles", meta = (ClampMin = "0", ClampMax = "1"))
	float SuspendedParticleRegionAhead = 0.4f;

	/** PARTICULES_NOMBRE : particules visibles en eau claire. [0–300] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles", meta = (ClampMin = "0", ClampMax = "1000"))
	int32 SuspendedParticleCount = 150;

	/** PARTICULES_NOMBRE_TROUBLE : particules visibles au trouble maximal (US-52). Budget : le plus grand des deux. [0–500] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles", meta = (ClampMin = "0", ClampMax = "1000"))
	int32 SuspendedParticleCountTurbid = 350;

	/** PARTICULES_TAILLE : diamètre min / max (cm). [4–20] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	FVector2D SuspendedParticleSize = FVector2D(6.f, 14.f);

	/** PARTICULES_VITESSE : vitesse de dérive (cm/s, temps réel). [5–60] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles", meta = (ClampMin = "0"))
	float SuspendedParticleDriftSpeed = 20.f;

	/** PARTICULES_COULEUR_CLAIRE / _TROUBLE : couleur, alpha = opacité. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	FLinearColor SuspendedParticleColorClear = FLinearColor(0.8f, 0.9f, 1.f, 0.35f);

	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	FLinearColor SuspendedParticleColorTurbid = FLinearColor(0.45f, 0.42f, 0.22f, 0.5f);

	/** Matériau des bulles d'O₂. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	TSoftObjectPtr<UMaterialInterface> BubbleMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Material/Ambient/M_AmbientBubble.M_AmbientBubble")));

	/** BULLES_PAR_SECONDE_PAR_FUCUS : bulles émises par un fucus mature ancré ; plus de fucus = plus d'O₂ = plus de bulles. [0–4] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles", meta = (ClampMin = "0"))
	float BubblesPerSecondPerKelp = 0.8f;

	/** BULLES_MAX : budget de bulles à l'écran. [0–200] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles", meta = (ClampMin = "0", ClampMax = "500"))
	int32 MaxBubbles = 60;

	/** BULLES_TAILLE : diamètre min / max (cm). [8–40] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	FVector2D BubbleSize = FVector2D(12.f, 28.f);

	/** BULLES_VITESSE : vitesse de montée min / max (cm/s). [80–400] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	FVector2D BubbleRiseSpeed = FVector2D(150.f, 250.f);

	/** BULLES_MONTEE_MAX : hauteur (cm) après laquelle une bulle se dissout, même loin de la surface. [500–5000] */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles", meta = (ClampMin = "100"))
	float BubbleMaxRise = 1500.f;

	/** BULLES_OSCILLATION : amplitude (cm) et fréquence (Hz) du zigzag d'une bulle. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	FVector2D BubbleWobble = FVector2D(12.f, 1.2f);

	/** BULLES_HAUTEUR_EMISSION : bande de hauteur du fucus (0 = pied, 1 = sommet) d'où partent les bulles. */
	UPROPERTY(Config, EditAnywhere, Category = "Ambient Particles")
	FVector2D BubbleEmitHeight = FVector2D(0.4f, 1.f);

	// ---------------------------------------------------------------- US-55 : jauge qui pulse
	UPROPERTY(Config, EditAnywhere, Category = "Gauge Pulse")
	bool bGaugePulseEnabled = true;

	/** Widgets du HUD (par nom, dans WBP_EcosystemHUD) qui pulsent : la barre de la jauge globale et sa valeur. */
	UPROPERTY(Config, EditAnywhere, Category = "Gauge Pulse")
	TArray<FName> GaugePulseWidgetNames = { TEXT("SB_BarGauge"), TEXT("Txt_GaugeValue") };

	/** JAUGE_PULSE_SEUIL : jauge D à partir de laquelle elle pulse ; < 0 = seuil de défaite du niveau (DefeatGaugeThreshold). */
	UPROPERTY(Config, EditAnywhere, Category = "Gauge Pulse")
	float GaugePulseThreshold = -1.f;

	/** JAUGE_PULSE_FREQ : fréquence (Hz) à l'entrée dans la zone, puis quand le timer de défaite est plein. [0,5–4] */
	UPROPERTY(Config, EditAnywhere, Category = "Gauge Pulse")
	FVector2D GaugePulseFrequency = FVector2D(1.f, 2.5f);

	/** JAUGE_PULSE_ECHELLE : agrandissement au sommet du battement (0,06 = +6 %). [0–0,2] */
	UPROPERTY(Config, EditAnywhere, Category = "Gauge Pulse", meta = (ClampMin = "0", ClampMax = "0.5"))
	float GaugePulseScale = 0.06f;

	/** JAUGE_PULSE_OPACITE_MIN : opacité au creux du battement. [0,4–1] */
	UPROPERTY(Config, EditAnywhere, Category = "Gauge Pulse", meta = (ClampMin = "0", ClampMax = "1"))
	float GaugePulseMinOpacity = 0.6f;

	/** Vitesse (1/s) d'apparition et de disparition du battement, pour ne pas couper net. */
	UPROPERTY(Config, EditAnywhere, Category = "Gauge Pulse", meta = (ClampMin = "0.1"))
	float GaugePulseFadeSpeed = 4.f;
};
