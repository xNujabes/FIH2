// Fill out your copyright notice in the Description page of Project Settings.


#include "FIH2/Public/Inanimate/Inanimate.h"

#include "Engine/StaticMesh.h"

AInanimate::AInanimate()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

void AInanimate::BeginPlay()
{
	// Avant Super::BeginPlay : les classes filles (AKelp) calculent leur ancrage sur les bornes du mesh définitif.
	if (!bMeshVariantApplied && bRandomVariantOnBeginPlay)
	{
		if (UStaticMesh* Variant = PickRandomMeshVariant(GetClass()))
		{
			ApplyMeshVariant(Variant);
		}
	}
	if (MaterialWPOType != EMaterialWPOType::None)
	{
		FIH2MaterialCPD::Set(Mesh, FIH2MaterialCPD::WPOType, static_cast<float>(MaterialWPOType));
	}

	Super::BeginPlay();
}

void AInanimate::ApplyMeshVariant(UStaticMesh* Variant)
{
	if (!Mesh || !Variant)
	{
		return;
	}
	bMeshVariantApplied = true;
	if (Mesh->GetStaticMesh() != Variant)
	{
		Mesh->SetStaticMesh(Variant);
		// Les matériaux du Blueprint visaient l'ancien mesh : chaque variante garde les siens.
		Mesh->EmptyOverrideMaterials();
	}
}

UStaticMesh* AInanimate::PickRandomMeshVariant(TSubclassOf<AActor> ActorClass)
{
	const AInanimate* CDO = ActorClass ? Cast<AInanimate>(ActorClass->GetDefaultObject()) : nullptr;
	if (!CDO)
	{
		return nullptr;
	}
	TArray<UStaticMesh*> Valid;
	for (const TObjectPtr<UStaticMesh>& Variant : CDO->MeshVariants)
	{
		if (Variant)
		{
			Valid.Add(Variant.Get());
		}
	}
	return Valid.Num() > 0 ? Valid[FMath::RandRange(0, Valid.Num() - 1)] : nullptr;
}
