// Sons de base (US-27) : joue les évènements de UFIH2SoundBank.
// Écoute les évènements existants (pose d'objet, fin de partie, poisson qui mange) pour ne rien ajouter
// dans les classes de simulation. Les menus appellent PlayCue directement (clic, déblocage du mode libre).
// Les boutons des widgets Blueprint listés dans Project Settings > FIH2 > Audio (HUD) reçoivent le clic ici.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "System/EcosystemSubsystem.h"
#include "System/FIH2SoundBank.h"
#include "FIH2AudioSubsystem.generated.h"

class AActor;
class AFish;
class UAudioComponent;
class UButton;
class UUserWidget;

UCLASS()
class FIH2_API UFIH2AudioSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Joue un évènement sonore en 2D (interface, jingles). Sans effet hors monde de jeu ou si l'évènement est muet. */
	UFUNCTION(BlueprintCallable, Category = "FIH2|Audio", meta = (WorldContext = "WorldContext"))
	static void PlayCue(const UObject* WorldContext, EFIH2SoundCue Cue);

	/** Joue un évènement sonore à une position du monde (spatialisé). */
	UFUNCTION(BlueprintCallable, Category = "FIH2|Audio", meta = (WorldContext = "WorldContext"))
	static void PlayCueAtLocation(const UObject* WorldContext, EFIH2SoundCue Cue, FVector Location);

	// UWorldSubsystem
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	/** Son et hauteur tirée pour une lecture ; nullptr si l'évènement est muet. */
	USoundBase* ResolveCue(EFIH2SoundCue Cue, const FFIH2SoundCueEntry*& OutEntry, float& OutPitch) const;

	void PlayCue2D(EFIH2SoundCue Cue);
	void PlayCueAt(EFIH2SoundCue Cue, const FVector& Location);
	void StartAmbience();

	UFUNCTION()
	void HandleItemPlaced(FName EntryId, AActor* PlacedActor);

	UFUNCTION()
	void HandleEcosystemStateChanged(EEcosystemState NewState);

	void HandleFishAte(AFish* Fish, AActor* Food);

	/** Cherche les widgets de ClickSoundWidgetClasses affichés et branche le clic sur leurs boutons (une seule fois par bouton). */
	void BindClickSoundsOnWidgets();
	/** Branche le clic sur les boutons d'un widget, y compris ceux des widgets imbriqués (ex. WBP_SpawnButton). */
	void BindClickSoundsRecursive(UUserWidget* Widget, int32 Depth);

	UFUNCTION()
	void HandleBlueprintButtonClicked();

	/** Classes chargées depuis ClickSoundWidgetClasses. */
	UPROPERTY(Transient)
	TArray<TSubclassOf<UUserWidget>> ClickSoundClasses;

	/** Boutons déjà branchés : évite de reparcourir leur widget à chaque recherche. */
	TSet<TWeakObjectPtr<UButton>> BoundButtons;

	FTimerHandle ClickScanTimer;

	/** Banque chargée au début de la carte (nullptr si Project Settings > FIH2 > Audio > SoundBank est vide). */
	UPROPERTY(Transient)
	TObjectPtr<UFIH2SoundBank> Bank;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AmbienceComponent;

	FDelegateHandle FishAteHandle;
};
