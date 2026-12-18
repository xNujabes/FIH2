// Fill out your copyright notice in the Description page of Project Settings.


#include "Fish/Fish.h"

#include "Components/SphereComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "System/EcosystemSubsystem.h"
#include "System/LevelConfig.h"
#include "System/MaterialAnimParams.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/PawnMovementComponent.h"
#include "TimerManager.h"


// Sets default values
AFish::AFish()
{
	// Pas de tick d'acteur : le mouvement est géré dans UFishSteeringMovement (son propre tick).
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("Eat Sphere Collision"));
	CollisionSphere->SetupAttachment(RootComponent);

	// Kinematic body: the fish is moved only by UFishSteeringMovement (no physics, no gravity).
	Mesh->SetSimulatePhysics(false);
	Mesh->SetEnableGravity(false);
}

// Called when the game starts or when spawned
void AFish::BeginPlay()
{
	Super::BeginPlay();

	// Guarantee it whatever a Blueprint default says: steering is the only mover.
	SetHeldByPlayer(false);

	// Nage : le matériau du poisson (M_Fish_Master, MF_FishSwim) ondule par World Position Offset. Chaque poisson reçoit
	// une phase aléatoire pour que le banc ne batte pas de la queue à l'unisson (index : System/MaterialAnimParams.h).
	if (Mesh)
	{
		FIH2MaterialCPD::Set(Mesh, FIH2MaterialCPD::SwimPhase, FMath::FRandRange(0.f, 2.f * PI));
		FIH2MaterialCPD::Set(Mesh, FIH2MaterialCPD::WPOType, static_cast<float>(EMaterialWPOType::Fish));
		AdultMesh = Mesh->GetStaticMesh();
	}
	ApplyGrowthMesh();
	// Un seul petit matériau partagé par tous les poissons : chargement synchrone acceptable.
	LoadedHungerOverlay = HungerOverlayMaterial.LoadSynchronous();
	UpdateFamineTint();
	UpdateMaterialAnim();
	GetWorldTimerManager().SetTimer(AnimTimer, this, &AFish::UpdateMaterialAnim, AnimUpdateInterval, true);
}

void AFish::UpdateMaterialAnim()
{
	if (!Mesh)
	{
		return;
	}
	const UPawnMovementComponent* Movement = GetMovementComponent();
	const float MaxSpeed = Movement ? Movement->GetMaxSpeed() : 0.f;
	const float FullSpeed = MaxSpeed * SwimAnimFullSpeedFraction;
	// Affamé (US-06) : la nage du matériau est plus molle, la vitesse réelle ne change pas.
	const float FamineSwim = FamineSwimFactorByHunger.IsValidIndex(Hunger) ? FamineSwimFactorByHunger[Hunger] : 1.f;
	const float SwimTarget = (bIsHeldByPlayer || FullSpeed <= KINDA_SMALL_NUMBER)
		? 0.f
		: FMath::Clamp(GetVelocity().Size() / FullSpeed, 0.f, 1.f) * FamineSwim;
	const float StruggleTarget = bIsHeldByPlayer ? 1.f : 0.f;

	SwimAnim = FMath::FInterpTo(SwimAnim, SwimTarget, AnimUpdateInterval, AnimBlendSpeed);
	StruggleAnim = FMath::FInterpTo(StruggleAnim, StruggleTarget, AnimUpdateInterval, AnimBlendSpeed);
	FIH2MaterialCPD::Set(Mesh, FIH2MaterialCPD::AnimAmount, SwimAnim);
	FIH2MaterialCPD::Set(Mesh, FIH2MaterialCPD::Struggle, StruggleAnim);
	UpdateHungerOverlay();
}

void AFish::UpdateHungerOverlay()
{
	if (!Mesh || !LoadedHungerOverlay)
	{
		return;
	}
	UMaterialInterface* Current = Mesh->GetOverlayMaterial();
	if (Current && GetOverlayBase(Current) != LoadedHungerOverlay)
	{
		return; // overlay d'un autre système : on attend qu'il soit rendu
	}
	UMaterialInterface* Wanted = Hunger <= HungerOverlayMaxHunger ? GetMatchingOverlay(LoadedHungerOverlay) : nullptr;
	if (Current != Wanted)
	{
		Mesh->SetOverlayMaterial(Wanted);
	}
}

UMaterialInterface* AFish::GetOverlayBase(UMaterialInterface* Overlay) const
{
	for (const auto& Pair : MatchingOverlays)
	{
		if (Pair.Value == Overlay)
		{
			return Pair.Key;
		}
	}
	return Overlay;
}

UMaterialInterface* AFish::GetMatchingOverlay(UMaterialInterface* Base)
{
	if (!Base || !Mesh)
	{
		return Base;
	}
	Base = GetOverlayBase(Base); // une variante déjà posée : repartir de l'overlay d'origine
	if (const TObjectPtr<UMaterialInterface>* Found = MatchingOverlays.Find(Base))
	{
		return *Found;
	}
	UMaterialInterface* Source = Mesh->GetMaterial(0);
	UMaterialInstanceDynamic* Variant = nullptr;
	if (Source)
	{
		for (const FName& Param : OverlaySyncedSwimParams)
		{
			float SourceValue = 0.f;
			float BaseValue = 0.f;
			// Seuls les paramètres présents des deux côtés et différents sont recopiés.
			if (!Source->GetScalarParameterValue(FHashedMaterialParameterInfo(Param), SourceValue)
				|| !Base->GetScalarParameterValue(FHashedMaterialParameterInfo(Param), BaseValue)
				|| FMath::IsNearlyEqual(SourceValue, BaseValue))
			{
				continue;
			}
			if (!Variant)
			{
				Variant = UMaterialInstanceDynamic::Create(Base, this);
			}
			Variant->SetScalarParameterValue(Param, SourceValue);
		}
	}
	UMaterialInterface* Result = Variant ? static_cast<UMaterialInterface*>(Variant) : Base;
	MatchingOverlays.Add(Base, Result);
	return Result;
}

void AFish::UpdateFamineTint()
{
	const float Tint = FamineTintByHunger.IsValidIndex(Hunger) ? FamineTintByHunger[Hunger] : 0.f;
	FIH2MaterialCPD::Set(Mesh, FIH2MaterialCPD::Tint, Tint);
}

void AFish::ApplyGrowthMesh()
{
	if (!Mesh || !AdultMesh || !FryMesh)
	{
		return;
	}
	UStaticMesh* Wanted = IsAdult() ? AdultMesh.Get() : FryMesh.Get();
	if (Mesh->GetStaticMesh() != Wanted)
	{
		Mesh->SetStaticMesh(Wanted);
		// Nouveau matériau (alevin ↔ adulte) : les variantes d'overlay sont recalculées, l'overlay posé suit.
		UMaterialInterface* CurrentOverlay = Mesh->GetOverlayMaterial();
		UMaterialInterface* CurrentBase = CurrentOverlay ? GetOverlayBase(CurrentOverlay) : nullptr;
		const bool bOurs = CurrentOverlay && CurrentOverlay != CurrentBase;
		MatchingOverlays.Reset();
		if (bOurs)
		{
			Mesh->SetOverlayMaterial(GetMatchingOverlay(CurrentBase));
		}
	}
}

void AFish::SetBaseScale(const FVector& InScale)
{
	BaseScale = InScale;
	bHasBaseScale = true;
	SetActorScale3D(BaseScale * GetPopFactor());
}

void AFish::PlayScalePop(float FromFactor, float Duration)
{
	if (!bHasBaseScale)
	{
		BaseScale = GetActorScale3D();
		bHasBaseScale = true;
	}
	PopFromFactor = FromFactor;
	PopDuration = FMath::Max(Duration, KINDA_SMALL_NUMBER);
	PopElapsed = 0.f;
	SetActorScale3D(BaseScale * GetPopFactor());
	GetWorldTimerManager().SetTimer(PopTimer, this, &AFish::UpdateScalePop, PopStepInterval, true);
}

void AFish::UpdateScalePop()
{
	PopElapsed += PopStepInterval;
	if (PopElapsed >= PopDuration)
	{
		PopDuration = 0.f;
		GetWorldTimerManager().ClearTimer(PopTimer);
	}
	SetActorScale3D(BaseScale * GetPopFactor());
}

float AFish::GetPopFactor() const
{
	if (PopDuration <= 0.f)
	{
		return 1.f;
	}
	// Ease-out « back » : monte vite, dépasse légèrement la taille finale, puis s'y pose.
	const float T = FMath::Clamp(PopElapsed / PopDuration, 0.f, 1.f) - 1.f;
	const float Ease = 1.f + (PopOvershoot + 1.f) * T * T * T + PopOvershoot * T * T;
	return FMath::Lerp(PopFromFactor, 1.f, Ease);
}

void AFish::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	OnHungerChanged.Broadcast();
}



int AFish::GetHunger() const
{
	return Hunger;
}

void AFish::SetHunger(int32 NewHunger)
{
	if (NewHunger < Hunger && IsHungerDecayBlocked())
	{
		return;
	}
	Hunger = FMath::Clamp(NewHunger, 0, 3);
	UpdateFamineTint();
	OnHungerChanged.Broadcast();
	FInteractableEvents::NotifyInfoChanged(this);
}

void AFish::AddHunger(int32 AddedHunger)
{
	if (AddedHunger < 0 && IsHungerDecayBlocked())
	{
		return;
	}
	Hunger = FMath::Clamp(Hunger + AddedHunger, 0, 3);
	UpdateFamineTint();
	OnHungerChanged.Broadcast();
	FInteractableEvents::NotifyInfoChanged(this);
}


void AFish::SetHeldByPlayer(bool bHeld)
{
	bIsHeldByPlayer = bHeld;

	if (Mesh)
	{
		// Physics only while the player drags the fish; otherwise kinematic, driven by UFishSteeringMovement.
		Mesh->SetSimulatePhysics(bHeld);
		Mesh->SetEnableGravity(false);
	}
}

bool AFish::CanStarveToDeath() const
{
	const UEcosystemSubsystem* Eco = UEcosystemSubsystem::Get(this);
	return !Eco || Eco->IsStarvationEnabled();
}

bool AFish::IsHungerDecayBlocked() const
{
	const UEcosystemSubsystem* Eco = UEcosystemSubsystem::Get(this);
	const ULevelConfig* Config = Eco ? Eco->GetLevelConfig() : nullptr;
	return Config && !Config->bHungerDecayEnabled;
}

bool AFish::IsStimulated() const
{
	return bIsStimulated;
}

void AFish::SetIsStimulated(bool bNewStimulated)
{
	if (bIsStimulated == bNewStimulated)
	{
		return;
	}
	bIsStimulated = bNewStimulated;
	FInteractableEvents::NotifyInfoChanged(this);
}

void AFish::SetGrowthProgress(float InProgress)
{
	const float NewProgress = FMath::Clamp(InProgress, 0.f, 1.f);
	const bool bPercentChanged = FMath::FloorToInt(NewProgress * 100.f) != FMath::FloorToInt(GrowthProgress * 100.f);
	const bool bWasAdult = IsAdult();
	GrowthProgress = NewProgress;
	if (bWasAdult != IsAdult())
	{
		ApplyGrowthMesh();
	}
	if (bPercentChanged)
	{
		OnGrowthProgressChanged.Broadcast(this, GrowthProgress);
		FInteractableEvents::NotifyInfoChanged(this);
	}
}

bool AFish::GetInfoProgress_Implementation(float& OutProgress, FText& OutLabel)
{
	if (IsAdult())
	{
		return false;
	}
	OutProgress = GrowthProgress;
	OutLabel = FText::FromString(TEXT("Growth"));
	return true;
}

FText AFish::GetName_Implementation()
{
	return FText::FromString("Fish");
}

FText AFish::GetDescription_Implementation()
{
	FString StimulatedStr = bIsStimulated ? TEXT("Yes") : TEXT("No");
	const FString StageStr = IsAdult()
		? FString(TEXT("Adult"))
		: FString::Printf(TEXT("Fry (%d%%)"), FMath::FloorToInt(GrowthProgress * 100.f));
	FString Desc = FString::Printf(TEXT("Stage: %s\nHunger Level: %d\nStimulated: %s"), *StageStr, Hunger, *StimulatedStr);
    
	return FText::FromString(Desc);
}
