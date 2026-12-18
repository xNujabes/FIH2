#include "System/EcosystemFeedbackSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/Widget.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "Inanimate/Kelp.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "System/EcosystemFeedbackSettings.h"
#include "System/EcosystemSubsystem.h"
#include "System/LevelConfig.h"
#include "UObject/UObjectIterator.h"

DEFINE_LOG_CATEGORY_STATIC(LogEcosystemFeedback, Log, All);

namespace EcosystemFeedback
{
	/** Échelle d'une instance cachée (une instance n'est jamais retirée : le pool garde une taille fixe). */
	constexpr float HiddenScale = 0.0001f;
	/** Fréquence (s) des recherches qui parcourent le monde : cuve, fucus, widgets du HUD. */
	constexpr float RefreshInterval = 1.f;
	/** Écart de trouble sous lequel on ne repousse pas brouillard et matériau au rendu. */
	constexpr float TurbidityApplyEpsilon = 0.002f;
	/** Noms des paramètres du matériau des particules (M_AmbientParticle). */
	const FName ParamColor(TEXT("Color"));
	const FName ParamOpacity(TEXT("Opacity"));
}

bool UEcosystemFeedbackSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UEcosystemFeedbackSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEcosystemFeedbackSubsystem, STATGROUP_Tickables);
}

void UEcosystemFeedbackSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Random.GenerateNewSeed();

	const UEcosystemFeedbackSettings& S = *UEcosystemFeedbackSettings::Get();
	if (!S.bTurbidityEnabled && !S.bAmbientParticlesEnabled)
	{
		return;
	}

	// Acteur transitoire qui porte le post-process et les instances : rien à placer ni à sauver dans la carte.
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AmbientActor = InWorld.SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (AmbientActor)
	{
		USceneComponent* Root = NewObject<USceneComponent>(AmbientActor, TEXT("Root"));
		AmbientActor->SetRootComponent(Root);
		Root->RegisterComponent();
	}

	SetupTurbidity();
	FindWaterBounds();
	SetupParticles();
}

void UEcosystemFeedbackSubsystem::Deinitialize()
{
	// Remet le brouillard de la carte comme il était (utile en PIE, où le monde peut survivre à la partie).
	if (UExponentialHeightFogComponent* FogComp = Fog.Get())
	{
		FogComp->SetFogDensity(BaseFogDensity);
		FogComp->SetFogInscatteringColor(BaseFogColor);
		FogComp->SetVolumetricFogAlbedo(BaseVolumetricAlbedo);
	}
	GaugeWidgets.Reset();
	KelpBubbleCredit.Reset();
	Super::Deinitialize();
}

// ------------------------------------------------------------------------------------------------ Mise en place

void UEcosystemFeedbackSubsystem::FindWaterBounds()
{
	const FName WaterName = UEcosystemFeedbackSettings::Get()->WaterComponentName;
	for (TActorIterator<AActor> It(GetWorld()); It && !WaterBounds.IsValid; ++It)
	{
		TInlineComponentArray<UBoxComponent*> Boxes(*It);
		for (const UBoxComponent* Box : Boxes)
		{
			if (Box && Box->GetFName() == WaterName)
			{
				WaterBounds = Box->Bounds.GetBox();
				break;
			}
		}
	}
}

void UEcosystemFeedbackSubsystem::SetupTurbidity()
{
	const UEcosystemFeedbackSettings& S = *UEcosystemFeedbackSettings::Get();
	if (!S.bTurbidityEnabled || !AmbientActor)
	{
		return;
	}

	// Brouillard de la carte : on garde ses valeurs d'origine et on les module (aucun brouillard = image seule).
	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
	{
		if (UExponentialHeightFogComponent* FogComp = It->GetComponent())
		{
			Fog = FogComp;
			BaseFogDensity = FogComp->FogDensity;
			BaseFogColor = FogComp->FogInscatteringLuminance;
			BaseVolumetricAlbedo = FogComp->VolumetricFogAlbedo;
			break;
		}
	}

	TurbidityPostProcess = NewObject<UPostProcessComponent>(AmbientActor, TEXT("TurbidityPostProcess"));
	TurbidityPostProcess->bUnbound = true;
	TurbidityPostProcess->Priority = S.TurbidityPostProcessPriority;
	TurbidityPostProcess->BlendWeight = 0.f;
	FPostProcessSettings& PP = TurbidityPostProcess->Settings;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(S.TurbiditySaturation, S.TurbiditySaturation, S.TurbiditySaturation, 1.f);
	PP.bOverride_ColorContrast = true;
	PP.ColorContrast = FVector4(S.TurbidityContrast, S.TurbidityContrast, S.TurbidityContrast, 1.f);
	PP.bOverride_SceneColorTint = true;
	PP.SceneColorTint = S.TurbiditySceneTint;
	TurbidityPostProcess->SetupAttachment(AmbientActor->GetRootComponent());
	TurbidityPostProcess->RegisterComponent();
}

void UEcosystemFeedbackSubsystem::SetupParticles()
{
	const UEcosystemFeedbackSettings& S = *UEcosystemFeedbackSettings::Get();
	if (!S.bAmbientParticlesEnabled || !AmbientActor || !WaterBounds.IsValid || ParticleInstances || BubbleInstances)
	{
		return;
	}

	UStaticMesh* Mesh = S.ParticleMesh.LoadSynchronous();
	if (!Mesh)
	{
		UE_LOG(LogEcosystemFeedback, Warning, TEXT("Particules d'ambiance : mesh %s introuvable."), *S.ParticleMesh.ToString());
		return;
	}

	auto MakeInstances = [this, Mesh](const TCHAR* Name, UMaterialInterface* Material, int32 Count) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(AmbientActor, Name);
		Ism->SetMobility(EComponentMobility::Movable);
		Ism->SetStaticMesh(Mesh);
		Ism->SetMaterial(0, Material);
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ism->SetCanEverAffectNavigation(false);
		Ism->SetCastShadow(false);
		Ism->bAffectDistanceFieldLighting = false;
		Ism->SetupAttachment(AmbientActor->GetRootComponent());
		Ism->RegisterComponent();
		TArray<FTransform> Hidden;
		Hidden.Init(FTransform(FQuat::Identity, WaterBounds.GetCenter(), FVector(EcosystemFeedback::HiddenScale)), Count);
		Ism->AddInstances(Hidden, false, true);
		return Ism;
	};

	// Particules en suspension : un pool à la taille du plus grand des deux budgets (eau claire / eau trouble).
	const int32 ParticleBudget = FMath::Max(S.SuspendedParticleCount, S.SuspendedParticleCountTurbid);
	UMaterialInterface* ParticleMat = S.SuspendedParticleMaterial.LoadSynchronous();
	if (ParticleBudget > 0 && ParticleMat)
	{
		ParticleMaterial = UMaterialInstanceDynamic::Create(ParticleMat, this);
		ParticleInstances = MakeInstances(TEXT("SuspendedParticles"), ParticleMaterial, ParticleBudget);
		Particles.SetNum(ParticleBudget);
		for (FParticle& P : Particles)
		{
			P.Position = GetViewCenter() + FVector(
				Random.FRandRange(-0.5f, 0.5f), Random.FRandRange(-0.5f, 0.5f), Random.FRandRange(-0.5f, 0.5f)) * S.SuspendedParticleRegionSize;
			P.Direction = Random.GetUnitVector();
			P.Size = Random.FRandRange(S.SuspendedParticleSize.X, S.SuspendedParticleSize.Y);
			P.Phase = Random.FRandRange(0.f, UE_TWO_PI);
		}
	}
	else if (!ParticleMat)
	{
		UE_LOG(LogEcosystemFeedback, Warning, TEXT("Particules d'ambiance : matériau %s introuvable."), *S.SuspendedParticleMaterial.ToString());
	}

	UE_LOG(LogEcosystemFeedback, Log, TEXT("Ambiance de la cuve : volume d'eau %s, %d particules, %d bulles au plus."),
		*WaterBounds.GetSize().ToCompactString(), Particles.Num(), S.MaxBubbles);

	UMaterialInterface* BubbleMat = S.BubbleMaterial.LoadSynchronous();
	if (S.MaxBubbles > 0 && BubbleMat)
	{
		BubbleInstances = MakeInstances(TEXT("Bubbles"), BubbleMat, S.MaxBubbles);
		Bubbles.SetNum(S.MaxBubbles);
	}
	else if (!BubbleMat)
	{
		UE_LOG(LogEcosystemFeedback, Warning, TEXT("Bulles d'O2 : matériau %s introuvable."), *S.BubbleMaterial.ToString());
	}
}

FVector UEcosystemFeedbackSubsystem::GetViewCenter() const
{
	// Les particules suivent la caméra : la cuve fait des centaines de mètres, en remplir tout le volume coûterait
	// des milliers d'instances pour n'en voir que quelques-unes.
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (const APlayerCameraManager* Camera = PC->PlayerCameraManager)
		{
			// Cube avancé devant la caméra : presque toutes les particules sont dans le champ de vision.
			const float Ahead = UEcosystemFeedbackSettings::Get()->SuspendedParticleRegionAhead * UEcosystemFeedbackSettings::Get()->SuspendedParticleRegionSize;
			return Camera->GetCameraLocation() + Camera->GetCameraRotation().Vector() * Ahead;
		}
	}
	return WaterBounds.GetCenter();
}

// ------------------------------------------------------------------------------------------------ Tick

void UEcosystemFeedbackSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Time += DeltaTime;

	// La cuve peut être le pion apparu après le début du monde : on la cherche encore, une fois par seconde.
	KelpRefreshTimer -= DeltaTime;
	if (!WaterBounds.IsValid && KelpRefreshTimer <= 0.f)
	{
		FindWaterBounds();
		SetupParticles();
	}
	if (KelpRefreshTimer <= 0.f)
	{
		KelpRefreshTimer = EcosystemFeedback::RefreshInterval;
		RefreshKelps();
	}

	UpdateTurbidity(DeltaTime);
	UpdateSuspendedParticles(DeltaTime);
	UpdateBubbles(DeltaTime);
	UpdateGaugePulse(DeltaTime);
}

// ------------------------------------------------------------------------------------------------ US-52 : eau trouble

void UEcosystemFeedbackSubsystem::UpdateTurbidity(float DeltaTime)
{
	const UEcosystemFeedbackSettings& S = *UEcosystemFeedbackSettings::Get();
	const UEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UEcosystemSubsystem>();
	if (!S.bTurbidityEnabled || !Eco)
	{
		return;
	}

	const float Range = FMath::Max(S.TurbidityPollutionFull - S.TurbidityPollutionStart, 1.f);
	const float Target = FMath::Clamp((Eco->GetSnapshot().Pollution - S.TurbidityPollutionStart) / Range, 0.f, 1.f);
	Turbidity = FMath::FInterpTo(Turbidity, Target, DeltaTime, S.TurbidityInterpSpeed);
	if (FMath::Abs(Turbidity - Target) < KINDA_SMALL_NUMBER)
	{
		Turbidity = Target;
	}

	if (TurbidityPostProcess)
	{
		TurbidityPostProcess->BlendWeight = Turbidity;
	}

	// Brouillard et matériau ne sont repoussés au rendu que si le trouble a vraiment changé.
	// (La valeur finale est toujours poussée, même si elle est proche de la précédente.)
	const bool bFirst = LastAppliedTurbidity < 0.f;
	const bool bMoved = FMath::Abs(Turbidity - LastAppliedTurbidity) >= EcosystemFeedback::TurbidityApplyEpsilon;
	const bool bSettled = Turbidity == Target && LastAppliedTurbidity != Turbidity;
	if (!bFirst && !bMoved && !bSettled)
	{
		return;
	}
	LastAppliedTurbidity = Turbidity;

	if (UExponentialHeightFogComponent* FogComp = Fog.Get())
	{
		FogComp->SetFogDensity(BaseFogDensity * FMath::Lerp(1.f, S.TurbidityFogDensityMultiplier, Turbidity));
		const FLinearColor Tint = FMath::Lerp(FLinearColor::White, S.TurbidityFogTint, Turbidity);
		FogComp->SetFogInscatteringColor(BaseFogColor * Tint);
		FogComp->SetVolumetricFogAlbedo((FLinearColor(BaseVolumetricAlbedo) * Tint).ToFColor(true));
	}
	if (ParticleMaterial)
	{
		const FLinearColor Color = FMath::Lerp(S.SuspendedParticleColorClear, S.SuspendedParticleColorTurbid, Turbidity);
		ParticleMaterial->SetVectorParameterValue(EcosystemFeedback::ParamColor, Color);
		ParticleMaterial->SetScalarParameterValue(EcosystemFeedback::ParamOpacity, Color.A);
	}
}

// ------------------------------------------------------------------------------------------------ US-53 : particules et bulles

void UEcosystemFeedbackSubsystem::UpdateSuspendedParticles(float DeltaTime)
{
	if (!ParticleInstances || Particles.Num() == 0)
	{
		return;
	}
	const UEcosystemFeedbackSettings& S = *UEcosystemFeedbackSettings::Get();

	// Plus l'eau est trouble, plus il y a de particules visibles (US-52).
	const int32 Visible = FMath::Clamp(FMath::RoundToInt(FMath::Lerp(
		static_cast<float>(S.SuspendedParticleCount), static_cast<float>(S.SuspendedParticleCountTurbid), Turbidity)), 0, Particles.Num());

	const FVector Center = GetViewCenter();
	const float Half = 0.5f * S.SuspendedParticleRegionSize;
	TransformScratch.SetNum(Particles.Num(), EAllowShrinking::No);
	for (int32 i = 0; i < Particles.Num(); ++i)
	{
		FParticle& P = Particles[i];
		// Dérive lente qui tourne doucement, plus un léger balancement vertical.
		P.Direction = (P.Direction + Random.GetUnitVector() * (0.4f * DeltaTime)).GetSafeNormal();
		P.Position += P.Direction * (S.SuspendedParticleDriftSpeed * DeltaTime);
		P.Position.Z += FMath::Sin(Time * 0.5f + P.Phase) * (0.5f * S.SuspendedParticleDriftSpeed * DeltaTime);

		// Sortie du cube autour de la caméra : réapparaît du côté opposé (densité constante quand la caméra bouge).
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			if (P.Position[Axis] < Center[Axis] - Half) { P.Position[Axis] += 2.f * Half; }
			else if (P.Position[Axis] > Center[Axis] + Half) { P.Position[Axis] -= 2.f * Half; }
		}

		// Hors de l'eau (caméra près d'une vitre ou de la surface) : la particule est cachée, pas déplacée.
		const float Scale = i < Visible && WaterBounds.IsInsideOrOn(P.Position) ? P.Size / S.ParticleMeshDiameter : EcosystemFeedback::HiddenScale;
		TransformScratch[i] = FTransform(FQuat::Identity, P.Position, FVector(Scale));
	}
	ParticleInstances->BatchUpdateInstancesTransforms(0, TransformScratch, true, true, true);
}

void UEcosystemFeedbackSubsystem::RefreshKelps()
{
	for (auto It = KelpBubbleCredit.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid()) { It.RemoveCurrent(); }
	}
	for (TActorIterator<AKelp> It(GetWorld()); It; ++It)
	{
		// Crédit de départ aléatoire : les fucus d'une même carte n'émettent pas tous en même temps.
		if (!KelpBubbleCredit.Contains(*It))
		{
			KelpBubbleCredit.Add(*It, Random.FRand());
		}
	}
}

void UEcosystemFeedbackSubsystem::UpdateBubbles(float DeltaTime)
{
	if (!BubbleInstances || Bubbles.Num() == 0)
	{
		return;
	}
	const UEcosystemFeedbackSettings& S = *UEcosystemFeedbackSettings::Get();

	// Émission : chaque fucus mature et ancré produit de l'O₂, donc des bulles (nombre de bulles ~ O₂ produit).
	for (TPair<TWeakObjectPtr<AKelp>, float>& Pair : KelpBubbleCredit)
	{
		const AKelp* Kelp = Pair.Key.Get();
		if (!Kelp || !Kelp->IsMature() || !Kelp->IsAttached())
		{
			continue;
		}
		Pair.Value = FMath::Min(Pair.Value + S.BubblesPerSecondPerKelp * DeltaTime, 2.f);
		while (Pair.Value >= 1.f)
		{
			Pair.Value -= 1.f;
			FBubble* Free = Bubbles.FindByPredicate([](const FBubble& B) { return !B.bAlive; });
			if (!Free)
			{
				break; // Budget plein : la bulle est perdue, pas mise en attente.
			}
			const FBox KelpBox = Kelp->GetComponentsBoundingBox(true);
			const FVector Center = KelpBox.GetCenter();
			const FVector Extent = KelpBox.GetExtent();
			const float Height = FMath::Lerp(S.BubbleEmitHeight.X, S.BubbleEmitHeight.Y, Random.FRand());
			FVector Start(
				Center.X + Random.FRandRange(-0.3f, 0.3f) * Extent.X,
				Center.Y + Random.FRandRange(-0.3f, 0.3f) * Extent.Y,
				KelpBox.Min.Z + Height * KelpBox.GetSize().Z);
			Start = WaterBounds.GetClosestPointTo(Start);

			Free->bAlive = true;
			Free->Position = Start;
			Free->Size = Random.FRandRange(S.BubbleSize.X, S.BubbleSize.Y);
			Free->Speed = Random.FRandRange(S.BubbleRiseSpeed.X, S.BubbleRiseSpeed.Y);
			Free->Phase = Random.FRandRange(0.f, UE_TWO_PI);
			Free->Risen = 0.f;
			if (!bLoggedFirstBubble)
			{
				bLoggedFirstBubble = true;
				UE_LOG(LogEcosystemFeedback, Log, TEXT("Première bulle d'O2 émise par %s."), *GetNameSafe(Kelp));
			}
		}
	}

	// Montée : une bulle disparaît en touchant la surface (haut du volume d'eau).
	TransformScratch.SetNum(Bubbles.Num(), EAllowShrinking::No);
	const float Omega = UE_TWO_PI * S.BubbleWobble.Y;
	for (int32 i = 0; i < Bubbles.Num(); ++i)
	{
		FBubble& B = Bubbles[i];
		if (B.bAlive)
		{
			B.Position.Z += B.Speed * DeltaTime;
			B.Risen += B.Speed * DeltaTime;
			// Disparaît à la surface, ou après BULLES_MONTEE_MAX (elle se dissout : la cuve est trop haute pour la suivre).
			if (B.Position.Z + 0.5f * B.Size >= WaterBounds.Max.Z || B.Risen >= S.BubbleMaxRise)
			{
				B.bAlive = false;
			}
		}
		if (!B.bAlive)
		{
			TransformScratch[i] = FTransform(FQuat::Identity, WaterBounds.GetCenter(), FVector(EcosystemFeedback::HiddenScale));
			continue;
		}
		const FVector Wobble(
			S.BubbleWobble.X * FMath::Sin(Omega * Time + B.Phase),
			0.5f * S.BubbleWobble.X * FMath::Cos(Omega * 0.7f * Time + B.Phase),
			0.f);
		// Rétrécit sur le dernier quart de sa montée, pour ne pas disparaître d'un coup.
		const float Fade = FMath::Clamp((S.BubbleMaxRise - B.Risen) / (0.25f * S.BubbleMaxRise), 0.f, 1.f);
		TransformScratch[i] = FTransform(FQuat::Identity, B.Position + Wobble, FVector(FMath::Max(B.Size * Fade / S.ParticleMeshDiameter, EcosystemFeedback::HiddenScale)));
	}
	BubbleInstances->BatchUpdateInstancesTransforms(0, TransformScratch, true, true, true);
}

// ------------------------------------------------------------------------------------------------ US-55 : jauge qui pulse

void UEcosystemFeedbackSubsystem::RefreshGaugeWidgets()
{
	GaugeWidgets.Reset();
	GaugeWidgetBaseScale.Reset();
	GaugeWidgetBaseOpacity.Reset();

	const UWorld* World = GetWorld();
	const TArray<FName>& Names = UEcosystemFeedbackSettings::Get()->GaugePulseWidgetNames;
	for (TObjectIterator<UUserWidget> It; It; ++It)
	{
		UUserWidget* Hud = *It;
		if (!Hud || Hud->GetWorld() != World || Hud->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) || !Hud->IsInViewport())
		{
			continue;
		}
		for (const FName& Name : Names)
		{
			if (UWidget* Child = Hud->GetWidgetFromName(Name))
			{
				GaugeWidgets.Add(Child);
				GaugeWidgetBaseScale.Add(Child->GetRenderTransform().Scale);
				GaugeWidgetBaseOpacity.Add(Child->GetRenderOpacity());
			}
		}
	}
}

void UEcosystemFeedbackSubsystem::UpdateGaugePulse(float DeltaTime)
{
	const UEcosystemFeedbackSettings& S = *UEcosystemFeedbackSettings::Get();
	const UEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UEcosystemSubsystem>();
	if (!S.bGaugePulseEnabled || !Eco || S.GaugePulseWidgetNames.Num() == 0)
	{
		return;
	}

	// Le HUD est créé par les Blueprints du niveau : on le retrouve par le nom de ses widgets, une fois par seconde
	// tant qu'il manque (ou après sa reconstruction).
	const bool bLost = GaugeWidgets.Num() == 0 || GaugeWidgets.ContainsByPredicate([](const TWeakObjectPtr<UWidget>& W) { return !W.IsValid(); });
	GaugeWidgetSearchTimer -= DeltaTime;
	if (bLost && GaugeWidgetSearchTimer <= 0.f)
	{
		GaugeWidgetSearchTimer = EcosystemFeedback::RefreshInterval;
		RefreshGaugeWidgets();
		bPulseApplied = false;
	}
	if (GaugeWidgets.Num() == 0)
	{
		return;
	}

	const FEcosystemSnapshot& Snap = Eco->GetSnapshot();
	const ULevelConfig* Config = Eco->GetLevelConfig();
	const float Threshold = S.GaugePulseThreshold >= 0.f ? S.GaugePulseThreshold : (Config ? Config->DefeatGaugeThreshold : 50.f);
	const bool bActive = Snap.State == EEcosystemState::Playing && Snap.Gauge >= Threshold;

	if (bActive && PulseBlend <= 0.f)
	{
		PulsePhase = 0.f; // Le battement part du repos : pas de saut à l'entrée dans la zone.
	}
	PulseBlend = FMath::FInterpConstantTo(PulseBlend, bActive ? 1.f : 0.f, DeltaTime, S.GaugePulseFadeSpeed);
	if (PulseBlend <= 0.f && !bPulseApplied)
	{
		return;
	}

	// Plus le timer de défaite se remplit, plus le battement accélère.
	const float DefeatProgress = Snap.DefeatDuration > 0.f ? FMath::Clamp(Snap.DefeatTimer / Snap.DefeatDuration, 0.f, 1.f) : 0.f;
	PulsePhase = FMath::Fmod(PulsePhase + DeltaTime * FMath::Lerp(S.GaugePulseFrequency.X, S.GaugePulseFrequency.Y, DefeatProgress), 1.f);
	const float Beat = (0.5f - 0.5f * FMath::Cos(UE_TWO_PI * PulsePhase)) * PulseBlend;

	for (int32 i = 0; i < GaugeWidgets.Num(); ++i)
	{
		if (UWidget* W = GaugeWidgets[i].Get())
		{
			W->SetRenderScale(GaugeWidgetBaseScale[i] * (1.f + S.GaugePulseScale * Beat));
			W->SetRenderOpacity(GaugeWidgetBaseOpacity[i] * FMath::Lerp(1.f, S.GaugePulseMinOpacity, Beat));
		}
	}
	bPulseApplied = PulseBlend > 0.f;
}
