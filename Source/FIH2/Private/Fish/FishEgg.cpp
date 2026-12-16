#include "Fish/FishEgg.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Fish/Fish.h"
#include "System/MaterialAnimParams.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AFishEgg::AFishEgg()
{
	PrimaryActorTick.bCanEverTick = false;

	// Mesh provisoire : sphère de base de l'engine.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
	}

	// Physique simple : tombe doucement dans l'eau (amortissement) et peut être saisi à la souris (bloque Visibility).
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetSimulatePhysics(true);
	Mesh->SetEnableGravity(true);
	Mesh->SetLinearDamping(2.f);
	Mesh->SetAngularDamping(2.f);

	// Contenu de la coque : visuel seulement (la sphère de collision reste la coque).
	EmbryoMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EmbryoMesh"));
	EmbryoMesh->SetupAttachment(Mesh);
	EmbryoMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EmbryoMesh->SetGenerateOverlapEvents(false);

	OilMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OilMesh"));
	OilMesh->SetupAttachment(Mesh);
	OilMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OilMesh->SetGenerateOverlapEvents(false);
}

void AFishEgg::BeginPlay()
{
	Super::BeginPlay();
	FIH2MaterialCPD::Set(EmbryoMesh, FIH2MaterialCPD::WPOType, static_cast<float>(EMaterialWPOType::Embryo));
	FIH2MaterialCPD::Set(EmbryoMesh, FIH2MaterialCPD::AnimAmount, 1.f);
}

void AFishEgg::SetHeldVisual(bool bHeld)
{
	if (bHeld == bHeldVisual)
	{
		return;
	}
	bHeldVisual = bHeld;
	FIH2MaterialCPD::Set(EmbryoMesh, FIH2MaterialCPD::AnimAmount, GetEmbryoAnimAmount());
}

float AFishEgg::GetEmbryoAnimAmount() const
{
	return bHeldVisual ? 0.f : FMath::Lerp(1.f, HatchEmbryoAgitation, HatchAnimAlpha);
}

void AFishEgg::StartHatchAnim()
{
	if (HatchAnimTimer.IsValid() || HatchWarningTime <= 0.f)
	{
		return;
	}
	RestScale = GetActorScale3D();
	HatchAnimAlpha = 0.f;
	HatchAnimTime = 0.f;
	GetWorldTimerManager().SetTimer(HatchAnimTimer, this, &AFishEgg::UpdateHatchAnim, HatchAnimStep, true);
}

void AFishEgg::UpdateHatchAnim()
{
	// Cible tirée du temps restant (figée quand l'œuf est tenu, comme l'incubation), suivie à vitesse constante
	// un peu plus rapide que l'incubation : le mouvement reste fluide malgré les pas de simulation.
	const float Target = FMath::Clamp(1.f - IncubationRemaining / HatchWarningTime, 0.f, 1.f);
	HatchAnimAlpha = FMath::FInterpConstantTo(HatchAnimAlpha, Target, HatchAnimStep, 1.5f / HatchWarningTime);
	if (!bHeldVisual)
	{
		HatchAnimTime += HatchAnimStep;
	}

	// Gonflement en douceur (ease-in : il s'accélère vers l'éclosion) et pulsation qui s'amplifie.
	const float Swell = HatchSwellAmount * HatchAnimAlpha * HatchAnimAlpha;
	const float Tremble = HatchTrembleAmount * HatchAnimAlpha * FMath::Sin(2.f * PI * HatchTrembleFrequency * HatchAnimTime);
	SetActorScale3D(RestScale * (1.f + Swell + Tremble));
	FIH2MaterialCPD::Set(EmbryoMesh, FIH2MaterialCPD::AnimAmount, GetEmbryoAnimAmount());
}

void AFishEgg::InitEgg(TSubclassOf<AFish> InFishClass, const FVector& InAdultScale, float InIncubationDuration, bool bInDiesInRedPollution)
{
	bDiesInRedPollution = bInDiesInRedPollution;
	FishClass = InFishClass;
	AdultScale = InAdultScale;
	IncubationDuration = FMath::Max(0.1f, InIncubationDuration);
	IncubationRemaining = IncubationDuration;
}

float AFishEgg::GetIncubationProgress() const
{
	return IncubationDuration > 0.f ? FMath::Clamp(1.f - IncubationRemaining / IncubationDuration, 0.f, 1.f) : 0.f;
}

FText AFishEgg::GetName_Implementation()
{
	return FText::FromString(TEXT("Fish egg"));
}

FText AFishEgg::GetDescription_Implementation()
{
	return FText::FromString(FString::Printf(
		TEXT("Hatches in %.0f s.\nDies if the water gets too polluted."), FMath::Max(0.f, IncubationRemaining)));
}

void AFishEgg::AdvanceIncubation(float DeltaSeconds)
{
	const int32 ShownBefore = FMath::CeilToInt(FMath::Max(0.f, IncubationRemaining));
	IncubationRemaining -= DeltaSeconds;
	if (IncubationRemaining <= HatchWarningTime)
	{
		StartHatchAnim(); // l'œuf est détruit à l'éclosion : le minuteur meurt avec lui
	}
	if (FMath::CeilToInt(FMath::Max(0.f, IncubationRemaining)) != ShownBefore)
	{
		FInteractableEvents::NotifyInfoChanged(this);
	}
}

bool AFishEgg::GetInfoProgress_Implementation(float& OutProgress, FText& OutLabel)
{
	OutProgress = GetIncubationProgress();
	OutLabel = FText::FromString(TEXT("Incubation"));
	return true;
}
