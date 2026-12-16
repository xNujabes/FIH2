// Paramètres d'animation des matériaux (World Position Offset), passés par Custom Primitive Data (CPD).
// Les index doivent rester alignés sur SourceArt/_Scripts/ue_build_materials.py (dictionnaire CPD).

#pragma once

#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"
#include "MaterialAnimParams.generated.h"

/** Animation WPO portée par un mesh : M_SelectionOverlay la rejoue pour que la surbrillance colle au mesh animé. */
UENUM(BlueprintType)
enum class EMaterialWPOType : uint8
{
	None = 0 UMETA(DisplayName = "Aucune"),
	Fish = 1 UMETA(DisplayName = "Poisson (MF_FishSwim)"),
	Fucus = 2 UMETA(DisplayName = "Fucus (MF_FucusSway)"),
	Embryo = 3 UMETA(DisplayName = "Embryon d'œuf (MF_EggEmbryoIdle)")
};

namespace FIH2MaterialCPD
{
	/** Phase de nage aléatoire [rad], pour que le banc ne batte pas de la queue à l'unisson. */
	constexpr int32 SwimPhase = 0;
	/** Poisson : 0 = idle, 1 = nage. Œuf : 1 = l'embryon bouge, 0 = en pause (œuf tenu). */
	constexpr int32 AnimAmount = 1;
	/** Poisson : 0..1, se débat (tenu par le joueur). Œuf : 1 = coque morte (opaque). */
	constexpr int32 Struggle = 2;
	/** Poisson : 0..1, teinte de famine. (La pourriture de la vésicule passe par une MID, paramètre Rot.) */
	constexpr int32 Tint = 3;
	/** 0..1, émissif de surbrillance (réservé). */
	constexpr int32 Highlight = 4;
	/** EMaterialWPOType, lu par M_SelectionOverlay. */
	constexpr int32 WPOType = 5;
	/** 1 = animé, 0 = figé (objet tenu depuis l'inventaire : il reste inanimé tant qu'il n'est pas posé). */
	constexpr int32 AnimEnabled = 6;
	constexpr int32 Count = 7;

	/** Valeur par défaut d'un index : identique aux valeurs par défaut des paramètres des matériaux. */
	inline float DefaultValue(int32 Index)
	{
		return (Index == AnimAmount || Index == AnimEnabled) ? 1.f : 0.f;
	}

	/**
	 * Écrit une valeur. Le tableau CPD du composant est d'abord complété avec les valeurs par défaut :
	 * sans cela, écrire l'index 5 remplirait les index manquants avec 0 (poisson figé, embryon immobile).
	 */
	inline void Set(UPrimitiveComponent* Component, int32 Index, float Value)
	{
		if (!Component || Index < 0 || Index >= Count)
		{
			return;
		}
		for (int32 i = Component->GetCustomPrimitiveData().Data.Num(); i < Count; ++i)
		{
			Component->SetCustomPrimitiveDataFloat(i, DefaultValue(i));
		}
		Component->SetCustomPrimitiveDataFloat(Index, Value);
	}

	inline float Get(const UPrimitiveComponent* Component, int32 Index)
	{
		if (!Component)
		{
			return DefaultValue(Index);
		}
		const TArray<float>& Data = Component->GetCustomPrimitiveData().Data;
		return Data.IsValidIndex(Index) ? Data[Index] : DefaultValue(Index);
	}
}
