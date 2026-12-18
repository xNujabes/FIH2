// Banque de sons du jeu : associe chaque évènement sonore (EFIH2SoundCue) à un son et à ses réglages.
// Changer un son = modifier DA_SoundBank (aucun code). Référencée dans Project Settings > FIH2 > Audio.
// Le volume joueur (Général / Musique / Effets) passe par la SoundClass de chaque son (SC_Music ou SC_SFX).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FIH2SoundBank.generated.h"

class USoundBase;
class USoundAttenuation;

/** Évènements sonores du jeu. Ajouter un son = ajouter une valeur ici, puis une ligne dans DA_SoundBank. */
UENUM(BlueprintType)
enum class EFIH2SoundCue : uint8
{
	/** Fond sonore sous-marin en boucle, lancé au début de chaque carte (menu et niveaux). */
	Ambience,
	/** Un objet ou une entité de l'inventaire est posé dans la cuve. */
	ObjectPlaced,
	/** Clic sur un bouton du menu ou du HUD. */
	UIClick,
	/** Le niveau est réussi. */
	Victory,
	/** Le niveau est perdu. */
	Defeat,
	/** Une vésicule de fucus éclate (mangée par un poisson). Joué à sa position. */
	VesicleBurst,
	/** Déblocage du mode libre (animation de la carte dans le choix du mode). */
	FreeModeUnlock
};

USTRUCT(BlueprintType)
struct FFIH2SoundCueEntry
{
	GENERATED_BODY()

	/** Son à jouer (vide = évènement muet). Sa SoundClass (SC_Music / SC_SFX) décide du curseur de volume qui le règle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	TSoftObjectPtr<USoundBase> Sound;

	/** VOLUME_SON [0–2] : multiplicateur appliqué en plus des volumes du joueur. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0", UIMax = "2"))
	float VolumeMultiplier = 1.f;

	/** HAUTEUR_SON [0,5–2] : multiplicateur de hauteur (pitch). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.1", UIMin = "0.5", UIMax = "2"))
	float PitchMultiplier = 1.f;

	/** VARIATION_HAUTEUR [0–0,3] : écart aléatoire de hauteur (±) à chaque lecture, pour éviter la répétition. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0", ClampMax = "0.5"))
	float PitchRandomRange = 0.f;

	/** Vrai : le son continue pendant la pause (interface, ambiance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	bool bPlayWhenPaused = true;

	/** Atténuation des sons joués à une position (vide = pas d'atténuation par la distance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	TSoftObjectPtr<USoundAttenuation> Attenuation;
};

UCLASS(BlueprintType)
class FIH2_API UFIH2SoundBank : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Un réglage par évènement. Un évènement absent de la table est muet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	TMap<EFIH2SoundCue, FFIH2SoundCueEntry> Cues;

	/** DUREE_FONDU_AMBIANCE [s] [0–5] : fondu d'entrée de l'ambiance au début de la carte. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ambience", meta = (ClampMin = "0", UIMax = "5"))
	float AmbienceFadeInDuration = 1.5f;

	const FFIH2SoundCueEntry* FindCue(EFIH2SoundCue Cue) const { return Cues.Find(Cue); }
};
