// Fill out your copyright notice in the Description page of Project Settings.

#include "System/FIH2PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "LandscapeProxy.h"

void AFIH2PlayerCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	Super::UpdateViewTarget(OutVT, DeltaTime);

	if (bKeepAboveFloor)
	{
		KeepAboveFloor(OutVT.POV.Location);
	}
	UpdateSeeThrough(OutVT.POV.Location, OutVT.Target);
}

void AFIH2PlayerCameraManager::KeepAboveFloor(FVector& InOutLocation)
{
	FloorComponents.RemoveAll([](const TWeakObjectPtr<UPrimitiveComponent>& Comp) { return !Comp.IsValid(); });
	// Recherche espacée (FloorSearchInterval) : rattrape aussi un décor chargé après le démarrage.
	RefreshFloorComponents();
	if (FloorComponents.IsEmpty())
	{
		return;
	}

	// Tracé vertical limité aux composants sol : le kelp, les pierres ou les poissons ne comptent pas.
	const FVector Start = InOutLocation + FVector::UpVector * FloorTraceUp;
	const FVector End = InOutLocation - FVector::UpVector * FloorMargin;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FIH2CameraFloor), true);

	float MinZ = -UE_BIG_NUMBER;
	for (const TWeakObjectPtr<UPrimitiveComponent>& WeakComp : FloorComponents)
	{
		FHitResult Hit;
		if (WeakComp->LineTraceComponent(Hit, Start, End, Params))
		{
			MinZ = FMath::Max(MinZ, static_cast<float>(Hit.ImpactPoint.Z) + FloorMargin);
		}
	}

	// Hors de l'emprise du fond (aucun impact) : rien à corriger.
	if (InOutLocation.Z < MinZ)
	{
		InOutLocation.Z = MinZ;
	}
}

void AFIH2PlayerCameraManager::RefreshFloorComponents()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Recherche espacée : pas de parcours du monde à chaque image.
	const double Now = World->GetTimeSeconds();
	if (LastFloorSearchTime >= 0.0 && Now - LastFloorSearchTime < FloorSearchInterval)
	{
		return;
	}
	LastFloorSearchTime = Now;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		TArray<UPrimitiveComponent*> Primitives;
		It->GetComponents<UPrimitiveComponent>(Primitives);
		for (UPrimitiveComponent* Comp : Primitives)
		{
			if (IsFloorComponent(Comp))
			{
				FloorComponents.AddUnique(Comp);
			}
		}
	}
}

bool AFIH2PlayerCameraManager::IsFloorComponent(const UPrimitiveComponent* Comp) const
{
	if (!Comp)
	{
		return false;
	}
	if (FloorComponentTag != NAME_None && Comp->ComponentHasTag(FloorComponentTag))
	{
		return true;
	}
	for (const FName& Tag : ExtraFloorComponentTags)
	{
		if (Tag != NAME_None && Comp->ComponentHasTag(Tag))
		{
			return true;
		}
	}
	// Sol de l'environnement extérieur en Landscape : pris en compte sans tag.
	return bLandscapeIsFloor && Cast<ALandscapeProxy>(Comp->GetOwner()) != nullptr;
}

bool AFIH2PlayerCameraManager::IsFloorActor(const AActor* Actor) const
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& WeakComp : FloorComponents)
	{
		if (WeakComp.IsValid() && WeakComp->GetOwner() == Actor)
		{
			return true;
		}
	}
	return false;
}

void AFIH2PlayerCameraManager::UpdateSeeThrough(const FVector& CameraLocation, const AActor* ViewTargetActor)
{
	APlayerController* PC = GetOwningPlayerController();
	UWorld* World = GetWorld();
	if (!PC || !World)
	{
		return;
	}

	// 1. Objets qui contiennent la caméra en ce moment.
	TArray<AActor*> ActorsAroundCamera;
	if (bSeeThroughObjects && SeeThroughRadius > 0.f)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FIH2CameraSeeThrough), false);
		// La cuve (pion caméra) n'est jamais masquée : elle porte le fond.
		Params.AddIgnoredActor(ViewTargetActor);
		Params.AddIgnoredActor(PC->GetPawn());

		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, CameraLocation, FQuat::Identity,
			FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
			FCollisionShape::MakeSphere(SeeThroughRadius), Params);

		for (const FOverlapResult& Overlap : Overlaps)
		{
			UPrimitiveComponent* Comp = Overlap.GetComponent();
			AActor* Actor = Overlap.GetActor();
			// Le fond reste visible et bloquant.
			if (!Actor || !Comp || IsFloorComponent(Comp) || IsFloorActor(Actor))
			{
				continue;
			}
			ActorsAroundCamera.AddUnique(Actor);
		}
	}

	// 2. Réaffiche les objets que la caméra a quittés (seulement ceux masqués ici).
	for (int32 Index = SeeThroughHiddenActors.Num() - 1; Index >= 0; --Index)
	{
		AActor* Actor = SeeThroughHiddenActors[Index].Get();
		if (!Actor || !ActorsAroundCamera.Contains(Actor))
		{
			if (Actor)
			{
				PC->HiddenActors.Remove(Actor);
			}
			SeeThroughHiddenActors.RemoveAt(Index);
		}
	}

	// 3. Masque les nouveaux objets, pour la vue de ce joueur seulement (pas de changement de collision ni de simulation).
	for (AActor* Actor : ActorsAroundCamera)
	{
		const bool bAlreadyHidden = SeeThroughHiddenActors.ContainsByPredicate(
			[Actor](const TWeakObjectPtr<AActor>& Hidden) { return Hidden.Get() == Actor; });
		if (!bAlreadyHidden)
		{
			PC->HiddenActors.AddUnique(Actor);
			SeeThroughHiddenActors.Add(Actor);
		}
	}
}
