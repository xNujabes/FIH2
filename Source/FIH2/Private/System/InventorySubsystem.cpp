#include "System/InventorySubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "System/EcosystemSubsystem.h"
#include "System/Interactable.h"
#include "System/LevelConfig.h"

DEFINE_LOG_CATEGORY_STATIC(LogInventory, Log, All);

UInventorySubsystem* UInventorySubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UInventorySubsystem>() : nullptr;
}

bool UInventorySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UInventorySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Lecture différée au premier accès (BeginPlay des acteurs) : l'ordre des OnWorldBeginPlay entre sous-systèmes
	// n'est pas garanti, et la config de UEcosystemSubsystem n'est peut-être pas encore choisie ici.
}

void UInventorySubsystem::EnsureLoaded() const
{
	if (bLoaded)
	{
		return;
	}
	const UEcosystemSubsystem* Eco = UEcosystemSubsystem::Get(this);
	const ULevelConfig* Config = Eco ? Eco->GetLevelConfig() : nullptr;
	if (!Config)
	{
		return; // config pas encore choisie : on réessaiera au prochain accès
	}
	bLoaded = true;
	Entries.Reset();
	Remaining.Reset();

	for (const FInventoryEntry& Entry : Config->Inventory)
	{
		if (!Entry.IsValidEntry())
		{
			UE_LOG(LogInventory, Warning, TEXT("Inventaire de %s : ligne « %s » ignorée (aucune classe)."),
				*Config->GetName(), *Entry.Id.ToString());
			continue;
		}
		if (!Entry.ActorClass->ImplementsInterface(UInteractable::StaticClass()))
		{
			// Posable quand même, mais le joueur ne pourra plus la saisir ensuite.
			UE_LOG(LogInventory, Warning, TEXT("Inventaire de %s : %s n'implémente pas IInteractable."),
				*Config->GetName(), *GetNameSafe(Entry.ActorClass));
		}
		Entries.Add(Entry);
		Remaining.Add(FMath::Max(0, Entry.Quantity));
	}
	UE_LOG(LogInventory, Log, TEXT("Inventaire chargé depuis %s : %d ligne(s)."), *Config->GetName(), Entries.Num());
}

const TArray<FInventoryEntry>& UInventorySubsystem::GetEntries() const
{
	EnsureLoaded();
	return Entries;
}

int32 UInventorySubsystem::GetRemaining(int32 EntryIndex) const
{
	EnsureLoaded();
	return Remaining.IsValidIndex(EntryIndex) ? Remaining[EntryIndex] : 0;
}

bool UInventorySubsystem::Consume(int32 EntryIndex, AActor* PlacedActor)
{
	EnsureLoaded();
	if (!Remaining.IsValidIndex(EntryIndex) || Remaining[EntryIndex] <= 0)
	{
		return false;
	}
	--Remaining[EntryIndex];
	UE_LOG(LogInventory, Log, TEXT("Posé : %s (reste %d)."), *Entries[EntryIndex].Id.ToString(), Remaining[EntryIndex]);
	OnInventoryChanged.Broadcast();
	OnItemPlaced.Broadcast(Entries[EntryIndex].Id, PlacedActor);
	return true;
}
