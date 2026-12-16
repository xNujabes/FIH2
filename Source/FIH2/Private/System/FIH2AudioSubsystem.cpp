#include "System/FIH2AudioSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Fish/Fish.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "System/FIH2ProjectSettings.h"
#include "System/GameplayEvents.h"
#include "System/InventorySubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogFIH2Audio, Log, All);

namespace
{
	UFIH2AudioSubsystem* GetAudioSubsystem(const UObject* WorldContext)
	{
		const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
		return World ? World->GetSubsystem<UFIH2AudioSubsystem>() : nullptr;
	}
}

void UFIH2AudioSubsystem::PlayCue(const UObject* WorldContext, EFIH2SoundCue Cue)
{
	if (UFIH2AudioSubsystem* Audio = GetAudioSubsystem(WorldContext))
	{
		Audio->PlayCue2D(Cue);
	}
}

void UFIH2AudioSubsystem::PlayCueAtLocation(const UObject* WorldContext, EFIH2SoundCue Cue, FVector Location)
{
	if (UFIH2AudioSubsystem* Audio = GetAudioSubsystem(WorldContext))
	{
		Audio->PlayCueAt(Cue, Location);
	}
}

bool UFIH2AudioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFIH2AudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Banque chargée une fois par carte : quelques petits sons, chargement synchrone acceptable.
	Bank = UFIH2ProjectSettings::Get()->SoundBank.LoadSynchronous();
	if (!Bank)
	{
		// À BRANCHER : renseigner SoundBank dans Project Settings > FIH2 > Audio.
		UE_LOG(LogFIH2Audio, Warning, TEXT("Sons désactivés : aucune SoundBank dans Project Settings > FIH2 > Audio."));
		return;
	}

	if (UInventorySubsystem* Inventory = InWorld.GetSubsystem<UInventorySubsystem>())
	{
		Inventory->OnItemPlaced.AddUniqueDynamic(this, &UFIH2AudioSubsystem::HandleItemPlaced);
	}
	if (UEcosystemSubsystem* Ecosystem = InWorld.GetSubsystem<UEcosystemSubsystem>())
	{
		Ecosystem->OnStateChanged.AddUniqueDynamic(this, &UFIH2AudioSubsystem::HandleEcosystemStateChanged);
	}
	// Une vésicule n'éclate qu'au moment où un poisson la mange (AFood::TriggerEat) : on écoute ce repas.
	FishAteHandle = FGameplayEvents::OnFishAte().AddUObject(this, &UFIH2AudioSubsystem::HandleFishAte);

	StartAmbience();
}

void UFIH2AudioSubsystem::Deinitialize()
{
	// Évènement statique partagé entre les mondes : se désabonner pour ne pas viser un sous-système détruit.
	FGameplayEvents::OnFishAte().Remove(FishAteHandle);
	FishAteHandle.Reset();
	if (AmbienceComponent)
	{
		AmbienceComponent->Stop();
		AmbienceComponent = nullptr;
	}
	Super::Deinitialize();
}

USoundBase* UFIH2AudioSubsystem::ResolveCue(EFIH2SoundCue Cue, const FFIH2SoundCueEntry*& OutEntry, float& OutPitch) const
{
	OutEntry = Bank ? Bank->FindCue(Cue) : nullptr;
	if (!OutEntry)
	{
		return nullptr;
	}
	USoundBase* Sound = OutEntry->Sound.LoadSynchronous();
	const float Spread = OutEntry->PitchRandomRange;
	OutPitch = OutEntry->PitchMultiplier * (Spread > 0.f ? FMath::FRandRange(1.f - Spread, 1.f + Spread) : 1.f);
	return Sound;
}

void UFIH2AudioSubsystem::PlayCue2D(EFIH2SoundCue Cue)
{
	const FFIH2SoundCueEntry* Entry = nullptr;
	float Pitch = 1.f;
	if (USoundBase* Sound = ResolveCue(Cue, Entry, Pitch))
	{
		UGameplayStatics::PlaySound2D(this, Sound, Entry->VolumeMultiplier, Pitch, 0.f, nullptr, nullptr, Entry->bPlayWhenPaused);
	}
}

void UFIH2AudioSubsystem::PlayCueAt(EFIH2SoundCue Cue, const FVector& Location)
{
	const FFIH2SoundCueEntry* Entry = nullptr;
	float Pitch = 1.f;
	if (USoundBase* Sound = ResolveCue(Cue, Entry, Pitch))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, FRotator::ZeroRotator, Entry->VolumeMultiplier, Pitch,
			0.f, Entry->Attenuation.LoadSynchronous());
	}
}

void UFIH2AudioSubsystem::StartAmbience()
{
	const FFIH2SoundCueEntry* Entry = nullptr;
	float Pitch = 1.f;
	USoundBase* Sound = ResolveCue(EFIH2SoundCue::Ambience, Entry, Pitch);
	if (!Sound)
	{
		return;
	}
	// La boucle vient du son lui-même (bLooping sur SW_Amb_Underwater) ; le composant meurt avec la carte.
	AmbienceComponent = UGameplayStatics::CreateSound2D(this, Sound, Entry->VolumeMultiplier, Pitch, 0.f, nullptr,
		/*bPersistAcrossLevelTransition*/ false, /*bAutoDestroy*/ false);
	if (!AmbienceComponent)
	{
		return;
	}
	AmbienceComponent->bIsUISound = Entry->bPlayWhenPaused;
	if (Bank->AmbienceFadeInDuration > 0.f)
	{
		AmbienceComponent->FadeIn(Bank->AmbienceFadeInDuration, 1.f);
	}
	else
	{
		AmbienceComponent->Play();
	}
}

void UFIH2AudioSubsystem::HandleItemPlaced(FName EntryId, AActor* PlacedActor)
{
	if (PlacedActor)
	{
		PlayCueAt(EFIH2SoundCue::ObjectPlaced, PlacedActor->GetActorLocation());
	}
	else
	{
		PlayCue2D(EFIH2SoundCue::ObjectPlaced);
	}
}

void UFIH2AudioSubsystem::HandleEcosystemStateChanged(EEcosystemState NewState)
{
	if (NewState == EEcosystemState::Won)
	{
		PlayCue2D(EFIH2SoundCue::Victory);
	}
	else if (NewState == EEcosystemState::Lost)
	{
		PlayCue2D(EFIH2SoundCue::Defeat);
	}
}

void UFIH2AudioSubsystem::HandleFishAte(AFish* Fish, AActor* Food)
{
	// L'évènement est global : ne réagir qu'aux repas de ce monde (plusieurs mondes possibles en PIE).
	if (Food && Food->GetWorld() == GetWorld())
	{
		PlayCueAt(EFIH2SoundCue::VesicleBurst, Food->GetActorLocation());
	}
}
