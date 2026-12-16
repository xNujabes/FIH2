// Fill out your copyright notice in the Description page of Project Settings.

#include "Bonus/Food.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Fish/Fish.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Inanimate/Kelp.h"
#include "TimerManager.h"
#include "Perception/AIPerceptionStimuliSourceComponent.h"
#include "Perception/AISense_Sight.h"
#include "System/FIH2Log.h"
#include "System/GameplayEvents.h"
#include "System/MaterialAnimParams.h"

AFood::AFood()
{
	PrimaryActorTick.bCanEverTick = false;

	PhysicsProxy = CreateDefaultSubobject<UBoxComponent>(TEXT("FoodPhysicsProxy"));
	SetRootComponent(PhysicsProxy);
	PhysicsProxy->SetSimulatePhysics(true);
	PhysicsProxy->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetupAttachment(PhysicsProxy);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	GeometryCollection = CreateDefaultSubobject<UGeometryCollectionComponent>(TEXT("GeometryCollection"));
	GeometryCollection->SetupAttachment(PhysicsProxy);
	GeometryCollection->SetSimulatePhysics(false);
	GeometryCollection->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GeometryCollection->SetVisibility(false);
	
	StimuliSource = CreateDefaultSubobject<UAIPerceptionStimuliSourceComponent>(TEXT("AIPerceptionStimuliSource"));
	StimuliSource->bAutoRegister = false;
}

void AFood::BeginPlay()
{
	Super::BeginPlay();

	if (PhysicsProxy)
	{
		PhysicsProxy->OnComponentHit.AddDynamic(this, &AFood::OnPhysicsProxyHit);
	}

	CurrentGrowthState = InitialGrowthState;

	if (CurrentGrowthState == EFoodGrowthState::Growing)
	{
		if (GetAttachParentActor())
		{
			StartGrowth();
		}
		else if (!bRequireAttachParentToGrow)
		{
			StartGrowth();
		}
		else if (Cast<AKelp>(GetOwner()))
		{
			// Fruit que le kelp vient de faire apparaître : AttachToKelp suit juste après le SpawnActor.
			// Ne pas passer en Detached ici (physique + mangeable), sinon un poisson le casse dès son apparition.
		}
		else
		{
			// Standalone food placed in level without parent: default to detached physics behavior
			CurrentGrowthState = EFoodGrowthState::Detached;
			if (PhysicsProxy)
			{
				PhysicsProxy->SetCollisionProfileName(TEXT("PhysicsActor"));
				PhysicsProxy->SetSimulatePhysics(true);
				PhysicsProxy->SetNotifyRigidBodyCollision(true);
			}
		}
	}
	else if (CurrentGrowthState == EFoodGrowthState::FullyGrown)
	{
		if (PhysicsProxy)
		{
			PhysicsProxy->SetCollisionProfileName(TEXT("PhysicsActor"));
			PhysicsProxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			PhysicsProxy->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		}
		GetWorldTimerManager().SetTimer(FullyGrownTimerHandle, this, &AFood::DetachFruit, FullyGrownDuration, false);
	}
	else if (CurrentGrowthState == EFoodGrowthState::Detached)
	{
		if (PhysicsProxy)
		{
			PhysicsProxy->SetCollisionProfileName(TEXT("PhysicsActor"));
			PhysicsProxy->SetSimulatePhysics(true);
			PhysicsProxy->SetNotifyRigidBodyCollision(true);
		}

		if (!bDecayStartsOnLanding)
		{
			StartDecay();
		}
		else if (DetachedFallbackDecayDelay > 0.0f)
		{
			GetWorldTimerManager().SetTimer(DetachedFallbackTimerHandle, this, &AFood::StartDecay, DetachedFallbackDecayDelay, false);
		}
	}
	else if (CurrentGrowthState == EFoodGrowthState::Decaying)
	{
		StartDecay();
	}
}

void AFood::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(GrowthTimerHandle);
	GetWorldTimerManager().ClearTimer(FullyGrownTimerHandle);
	GetWorldTimerManager().ClearTimer(DetachedFallbackTimerHandle);
	GetWorldTimerManager().ClearTimer(DecayTimerHandle);
	GetWorldTimerManager().ClearTimer(DecayVisualTimerHandle);

	Super::EndPlay(EndPlayReason);
}

void AFood::AttachToKelp(AKelp* InKelp, FName InSocketName)
{
	if (!InKelp)
	{
		return;
	}

	AttachParentKelp = InKelp;
	AttachedSocketName = InSocketName;

	// Clear any pending timers
	GetWorldTimerManager().ClearTimer(GrowthTimerHandle);
	GetWorldTimerManager().ClearTimer(FullyGrownTimerHandle);
	GetWorldTimerManager().ClearTimer(DetachedFallbackTimerHandle);
	GetWorldTimerManager().ClearTimer(DecayTimerHandle);

	if (PhysicsProxy)
	{
		PhysicsProxy->SetSimulatePhysics(false);
		// Keep scale absolute so food never inherits kelp's growth scale or stretching
		PhysicsProxy->SetAbsolute(false, false, true);

		if (bInteractableOnlyWhenFullyGrown)
		{
			PhysicsProxy->SetCollisionProfileName(TEXT("NoCollision"));
		}
		else
		{
			PhysicsProxy->SetCollisionProfileName(TEXT("PhysicsActor"));
			PhysicsProxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			PhysicsProxy->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		}

		PhysicsProxy->IgnoreActorWhenMoving(InKelp, true);
	}

	// Attach to kelp's mesh component
	if (InSocketName != NAME_None && InKelp->Mesh && InKelp->Mesh->DoesSocketExist(InSocketName))
	{
		AttachToComponent(InKelp->Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, InSocketName);
	}
	else if (InKelp->Mesh)
	{
		AttachToComponent(InKelp->Mesh, FAttachmentTransformRules::KeepWorldTransform);
	}

	SetActorScale3D(InitialGrowthScale);

	CurrentGrowthState = EFoodGrowthState::Growing;
	StartGrowth();
}

void AFood::StartGrowth()
{
	CurrentGrowthTime = 0.0f;
	SetGrowthState(EFoodGrowthState::Growing);

	if (PhysicsProxy)
	{
		PhysicsProxy->SetAbsolute(false, false, true);
	}
	SetActorScale3D(InitialGrowthScale);

	if (GrowthDuration <= 0.0f)
	{
		if (StimuliSource)
		{
			StimuliSource->RegisterForSense(UAISense_Sight::StaticClass());
		}
		SetActorScale3D(MatureGrowthScale);
		SetGrowthState(EFoodGrowthState::FullyGrown);

		if (PhysicsProxy)
		{
			// Make interactable when fully grown: enable query collision and block ECC_Visibility for mouse trace/grab
			PhysicsProxy->SetCollisionProfileName(TEXT("PhysicsActor"));
			PhysicsProxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			PhysicsProxy->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			if (AttachParentKelp)
			{
				PhysicsProxy->IgnoreActorWhenMoving(AttachParentKelp, true);
			}
		}

		OnFullyGrown.Broadcast(this);
		OnGrowthStateChanged.Broadcast(this, EFoodGrowthState::FullyGrown);
		FInteractableEvents::NotifyInfoChanged(this);
		GetWorldTimerManager().SetTimer(FullyGrownTimerHandle, this, &AFood::DetachFruit, FullyGrownDuration, false);
		return;
	}

	GetWorldTimerManager().SetTimer(GrowthTimerHandle, this, &AFood::UpdateGrowth, GrowthUpdateInterval, true);
}

void AFood::UpdateGrowth()
{
	const int32 PercentBefore = FMath::FloorToInt(FMath::Clamp(CurrentGrowthTime / GrowthDuration, 0.0f, 1.0f) * 100.0f);
	CurrentGrowthTime += GrowthUpdateInterval;
	const float Alpha = FMath::Clamp(CurrentGrowthTime / GrowthDuration, 0.0f, 1.0f);
	SetActorScale3D(FMath::Lerp(InitialGrowthScale, MatureGrowthScale, Alpha));

	// Panneau d'infos : une notification par point de pourcentage, pas à chaque pas du timer (0,05 s).
	if (Alpha < 1.0f && FMath::FloorToInt(Alpha * 100.0f) != PercentBefore)
	{
		FInteractableEvents::NotifyInfoChanged(this);
	}

	if (Alpha >= 1.0f)
	{
		GetWorldTimerManager().ClearTimer(GrowthTimerHandle);
		SetGrowthState(EFoodGrowthState::FullyGrown);
		SetActorScale3D(MatureGrowthScale);

		if (PhysicsProxy)
		{
			// Make interactable when fully grown: enable query collision and block ECC_Visibility for mouse trace/grab
			PhysicsProxy->SetCollisionProfileName(TEXT("PhysicsActor"));
			PhysicsProxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			PhysicsProxy->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			if (AttachParentKelp)
			{
				PhysicsProxy->IgnoreActorWhenMoving(AttachParentKelp, true);
			}
		}
		
		if (StimuliSource)
		{
			StimuliSource->RegisterForSense(UAISense_Sight::StaticClass());
		}

		OnFullyGrown.Broadcast(this);
		OnGrowthStateChanged.Broadcast(this, EFoodGrowthState::FullyGrown);
		FInteractableEvents::NotifyInfoChanged(this);

		GetWorldTimerManager().SetTimer(FullyGrownTimerHandle, this, &AFood::DetachFruit, FullyGrownDuration, false);
	}
}

void AFood::DetachFruit()
{
	if (bIsEaten)
	{
		return;
	}

	if (CurrentGrowthState != EFoodGrowthState::Growing && CurrentGrowthState != EFoodGrowthState::FullyGrown)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(GrowthTimerHandle);
	GetWorldTimerManager().ClearTimer(FullyGrownTimerHandle);

	// Un fruit détaché pendant sa croissance (ex. saisi au clic) garde sa taille du moment, au lieu de sauter à
	// MatureGrowthScale. L'échelle de la racine est absolue tant qu'il est attaché : c'est déjà son échelle monde.
	const FVector DetachedScale = (CurrentGrowthState == EFoodGrowthState::Growing) ? GetActorScale3D() : MatureGrowthScale;

	// Détacher AVANT de retirer l'échelle absolue : sinon l'échelle relative est réinterprétée dans l'espace du kelp
	// (échelle non uniforme, ex. 1 x 1 x 15) et, si le kelp est penché, la transformation du fruit se cisaille.
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	if (PhysicsProxy)
	{
		PhysicsProxy->SetAbsolute(false, false, false);
	}
	SetActorScale3D(DetachedScale);

	if (PhysicsProxy)
	{
		PhysicsProxy->SetCollisionProfileName(TEXT("PhysicsActor"));
		PhysicsProxy->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		PhysicsProxy->SetSimulatePhysics(true);
		PhysicsProxy->SetNotifyRigidBodyCollision(true);

		if (AttachParentKelp)
		{
			PhysicsProxy->IgnoreActorWhenMoving(AttachParentKelp, false);
		}
	}

	SetGrowthState(EFoodGrowthState::Detached);
	OnDetached.Broadcast(this);
	OnGrowthStateChanged.Broadcast(this, EFoodGrowthState::Detached);
	FInteractableEvents::NotifyInfoChanged(this);

	if (!bDecayStartsOnLanding)
	{
		StartDecay();
	}
	else if (DetachedFallbackDecayDelay > 0.0f)
	{
		GetWorldTimerManager().SetTimer(DetachedFallbackTimerHandle, this, &AFood::StartDecay, DetachedFallbackDecayDelay, false);
	}
}

void AFood::OnPhysicsProxyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (CurrentGrowthState == EFoodGrowthState::Detached && bDecayStartsOnLanding && !bIsEaten)
	{
		// Avoid triggering landing decay when colliding with the kelp it just detached from
		if (OtherActor && OtherActor == AttachParentKelp)
		{
			return;
		}

		StartDecay();
	}
}

void AFood::StartDecay()
{
	if (CurrentGrowthState == EFoodGrowthState::Decaying || bIsEaten)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(DetachedFallbackTimerHandle);

	SetGrowthState(EFoodGrowthState::Decaying);

	// TODO: Decaying food increases environment pollution (notify pollution manager / subsystem)

	OnDecayStarted.Broadcast(this);
	OnGrowthStateChanged.Broadcast(this, EFoodGrowthState::Decaying);
	FInteractableEvents::NotifyInfoChanged(this);

	if (DecayDuration <= 0.0f)
	{
		HandleDecayExpired();
	}
	else
	{
		GetWorldTimerManager().SetTimer(DecayTimerHandle, this, &AFood::HandleDecayExpired, DecayDuration, false);
		// Le fruit brunit progressivement jusqu'à sa disparition.
		UpdateDecayVisual();
		GetWorldTimerManager().SetTimer(DecayVisualTimerHandle, this, &AFood::UpdateDecayVisual, DecayVisualUpdateInterval, true);
	}
}

namespace
{
	/** Nom du paramètre de pourriture de M_FucusVesicle (SourceArt/_Scripts/ue_build_materials.py, build_vesicle). */
	const FName RotParameterName(TEXT("Rot"));

	/** Écrit la pourriture [0–1] dans une instance dynamique de chaque slot de matériau du composant. */
	void SetRotOnMaterials(UPrimitiveComponent* Component, float RotAlpha)
	{
		if (!Component)
		{
			return;
		}
		for (int32 i = 0; i < Component->GetNumMaterials(); ++i)
		{
			// Réutilise la MID déjà posée sur le slot (CreateAndSetMaterialInstanceDynamic n'en recrée pas).
			if (UMaterialInstanceDynamic* MID = Component->CreateAndSetMaterialInstanceDynamic(i))
			{
				MID->SetScalarParameterValue(RotParameterName, RotAlpha);
			}
		}
	}
}

void AFood::UpdateDecayVisual()
{
	const float Elapsed = GetWorldTimerManager().GetTimerElapsed(DecayTimerHandle);
	const float DecayAlpha = (DecayDuration > 0.0f && Elapsed >= 0.0f) ? FMath::Clamp(Elapsed / DecayDuration, 0.0f, 1.0f) : 1.0f;
	// Instance dynamique de matériau sur le fruit ET sur ses fragments (GeometryCollection) : un fruit pourri qui
	// éclate donne des morceaux pourris. Le paramètre est un scalaire classique de M_FucusVesicle, pas un CPD.
	SetRotOnMaterials(Mesh, DecayAlpha);
	SetRotOnMaterials(GeometryCollection, DecayAlpha);
}

void AFood::HandleDecayExpired()
{
	GetWorldTimerManager().ClearTimer(DecayVisualTimerHandle);
	if (!bIsEaten)
	{
		Destroy();
	}
}

void AFood::SetGrowthState(EFoodGrowthState NewState)
{
	CurrentGrowthState = NewState;
}

AKelp* AFood::GetAttachParentKelp() const
{
	return AttachParentKelp;
}

void AFood::TriggerEat_Implementation(AActor* EatInstigator, FVector HitLocation, float DamageAmount)
{
	if (bIsEaten)
	{
		return;
	}

	if (CurrentGrowthState == EFoodGrowthState::Growing && !bCanBeEatenWhileGrowing)
	{
		return;
	}

	AFish* FishInstigator = Cast<AFish>(EatInstigator);
	if (FishInstigator && FishInstigator->IsSated())
	{
		// Q-02 (option A) : un poisson rassasié ne mange pas. Le fruit reste dans le bac (et pourrira s'il n'est pas mangé).
		return;
	}

	if (FishInstigator)
	{
		bIsEaten = true;

		// Stop being seen: no fish should pick this (now invisible) food as a target anymore.
		if (StimuliSource)
		{
			StimuliSource->UnregisterFromPerceptionSystem();
		}

		// Clear all active timers
		GetWorldTimerManager().ClearTimer(GrowthTimerHandle);
		GetWorldTimerManager().ClearTimer(FullyGrownTimerHandle);
		GetWorldTimerManager().ClearTimer(DetachedFallbackTimerHandle);
		GetWorldTimerManager().ClearTimer(DecayTimerHandle);
		GetWorldTimerManager().ClearTimer(DecayVisualTimerHandle);

		// If eaten while still attached to Kelp, detach cleanly and notify listeners
		if (GetAttachParentActor())
		{
			DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			OnDetached.Broadcast(this);
		}

		FishInstigator->AddHunger(FMath::RoundToInt(HungerRestoreAmount));
		FGameplayEvents::OnFishAte().Broadcast(FishInstigator, this);
		Mesh->SetVisibility(false);
		PhysicsProxy->SetSimulatePhysics(false);
		PhysicsProxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Execute_TriggerBreak(this, EatInstigator, HitLocation, DamageAmount);
		
		SetLifeSpan(EatenLifeSpan); 
	}
}

bool AFood::IsEdible() const
{
	return !bIsEaten && !IsActorBeingDestroyed();
}

void AFood::TriggerBreak_Implementation(AActor* BreakInstigator, FVector HitLocation, float DamageAmount)
{
	if (GeometryCollection)
	{
		// Échelle monde attendue des fragments (échelle du fruit x échelle relative du GC), réappliquée après le
		// détachement pour qu'une transformation déformée par un parent non uniforme ne passe pas aux morceaux.
		// Fruit encore sur le kelp et mûr : échelle de maturité ; sinon (en croissance, ou détaché avec sa taille du moment) : échelle actuelle.
		const FVector FruitScale = (CurrentGrowthState == EFoodGrowthState::FullyGrown) ? MatureGrowthScale : GetActorScale3D();
		const FVector FragmentScale = FruitScale * GeometryCollection->GetRelativeScale3D();
		GeometryCollection->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		GeometryCollection->SetWorldScale3D(FragmentScale);
		GeometryCollection->SetVisibility(true);
		GeometryCollection->SetCollisionProfileName(TEXT("Destructible"));
		GeometryCollection->SetSimulatePhysics(true);
		
		AFood* RawThis = this;
		GetWorldTimerManager().SetTimerForNextTick([RawThis, HitLocation, DamageAmount]()
		{
			UE_LOG(LogFood, Verbose, TEXT("TriggerBreak Timer expired"));
			if (!IsValid(RawThis) || !RawThis->GeometryCollection) return;
			RawThis->GeometryCollection->AddRadialImpulse(
				HitLocation, RawThis->BreakImpulseRadius, DamageAmount,
				ERadialImpulseFalloff::RIF_Linear, true);
			RawThis->GeometryCollection->ApplyExternalStrain(
				RawThis->StrainItemIndex,
				HitLocation,
				RawThis->BreakImpulseRadius,
				0,
				RawThis->BreakPropagationFactor,
				RawThis->BreakExternalStrain);
			
			UE_LOG(LogFood, Verbose, TEXT("Impulses should have been done"));
		});
	}
}

void AFood::OnHover_Implementation()
{
}

void AFood::OnGrab_Implementation()
{
	// Detach immediately if grabbed while attached to kelp so physics simulation starts for PhysicsHandle
	if (CurrentGrowthState == EFoodGrowthState::FullyGrown || CurrentGrowthState == EFoodGrowthState::Growing)
	{
		DetachFruit();
	}
}

void AFood::OnDropped_Implementation()
{
	if (PhysicsProxy)
	{
		PhysicsProxy->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	}
}

void AFood::OnThrown_Implementation(FVector ThrowVelocity)
{
	if (PhysicsProxy)
	{
		PhysicsProxy->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		PhysicsProxy->SetPhysicsLinearVelocity(ThrowVelocity);
	}
	
	
}

FText AFood::GetName_Implementation()
{
	return FText::FromString("Kelp Fruit");
}

FText AFood::GetDescription_Implementation()
{
	FString StateStr;
	switch(CurrentGrowthState) 
	{
	case EFoodGrowthState::Growing:
		StateStr = FString::Printf(TEXT("Growing (%d%%)"),
			FMath::FloorToInt(FMath::Clamp(CurrentGrowthTime / GrowthDuration, 0.0f, 1.0f) * 100.0f));
		break;
	case EFoodGrowthState::FullyGrown: StateStr = TEXT("Fresh"); break;
	case EFoodGrowthState::Detached: StateStr = TEXT("Dropped"); break;
	case EFoodGrowthState::Decaying: StateStr = TEXT("Decaying"); break;
	default: StateStr = TEXT("Unknown"); break;
	}

	FString Desc = FString::Printf(TEXT("State: %s\nNutrition: +%.1f Hunger"), *StateStr, HungerRestoreAmount);
	return FText::FromString(Desc);
}

bool AFood::GetInfoProgress_Implementation(float& OutProgress, FText& OutLabel)
{
	if (CurrentGrowthState != EFoodGrowthState::Growing)
	{
		return false;
	}
	OutProgress = FMath::Clamp(CurrentGrowthTime / GrowthDuration, 0.0f, 1.0f);
	OutLabel = FText::FromString(TEXT("Growth"));
	return true;
}
