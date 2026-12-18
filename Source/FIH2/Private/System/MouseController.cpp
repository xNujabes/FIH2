// Fill out your copyright notice in the Description page of Project Settings.


#include "System/MouseController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Fish/Fish.h"
#include "Inanimate/Kelp.h"
#include "Inanimate/Inanimate.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/MeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "System/Interactable.h"
#include "System/GameplayEvents.h"
#include "Menu/PauseMenu.h"
#include "System/InventoryPanelWidget.h"
#include "System/InventoryPreviewActor.h"
#include "System/InventorySubsystem.h"
#include "System/FIH2PlayerCameraManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"


AMouseController::AMouseController()
{
	PhysicsHandle = CreateDefaultSubobject<UPhysicsHandleComponent>(TEXT("PhysicsHandle"));

	bIsDragging = false;
	GrabbedActor = nullptr;
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;

	// Échap (clavier) et Start (manette) ouvrent / referment le menu pause ; P n'est plus utilisé.
	PauseKeys = { EKeys::Escape, EKeys::Gamepad_Special_Right };

	// Caméra du jeu : garde la vue au-dessus du fond de la cuve (bug « caméra sous le sol »).
	PlayerCameraManagerClass = AFIH2PlayerCameraManager::StaticClass();
}

void AMouseController::BeginPlay()
{
	Super::BeginPlay();
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;

	if (ULocalPlayer* LocalPlayer = Cast<ULocalPlayer>(Player))
	{
		if (UEnhancedInputLocalPlayerSubsystem* InputSystem = LocalPlayer->GetSubsystem<
			UEnhancedInputLocalPlayerSubsystem>())
		{
			if (InputMapping)
			{
				InputSystem->AddMappingContext(InputMapping, 1);
			}
			if (PauseMappingContext)
			{
				InputSystem->AddMappingContext(PauseMappingContext, 2);
			}
		}
	}

	CreateInventoryPanel();
}

void AMouseController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		UE_LOG(LogTemp, Error, TEXT("MouseController: InputComponent n'est pas un EnhancedInputComponent, aucune action liée."));
		return;
	}

	if (ClickAction)
	{
		Input->BindAction(ClickAction, ETriggerEvent::Started, this, &AMouseController::OnMouseClick);
		Input->BindAction(ClickAction, ETriggerEvent::Completed, this, &AMouseController::OnMouseRelease);
	}
	if (LookAction)
	{
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMouseController::OnMouseMoved);
	}

	// Pause : action et contexte créés ici à partir de PauseKeys (aucun asset à tenir à jour). Le contexte est
	// ajouté dans BeginPlay. Menu ouvert, les entrées vont à l'UI seule : c'est le widget qui le referme.
	if (!PauseInputAction)
	{
		PauseInputAction = NewObject<UInputAction>(this, TEXT("IA_Pause_Runtime"));
		PauseInputAction->ValueType = EInputActionValueType::Boolean;
		PauseInputAction->bTriggerWhenPaused = true;
		PauseMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Pause_Runtime"));
		for (const FKey& Key : PauseKeys)
		{
			PauseMappingContext->MapKey(PauseInputAction, Key);
		}
	}
	Input->BindAction(PauseInputAction, ETriggerEvent::Started, this, &AMouseController::TogglePauseMenu);
}

// ------------------------------------------------------------------ Pause

void AMouseController::TogglePauseMenu()
{
	if (PauseMenu)
	{
		ClosePauseMenu();
	}
	else
	{
		OpenPauseMenu();
	}
}

void AMouseController::OpenPauseMenu()
{
	if (PauseMenu || !IsLocalController())
	{
		return;
	}

	// Un objet tenu est lâché : rien ne doit rester accroché à la souris pendant la pause.
	if (bIsDragging || GrabbedActor)
	{
		OnMouseRelease();
	}
	// Un objet pris dans l'inventaire mais pas encore posé y retourne (rien n'a été décompté).
	CancelInventoryPlacement();
	bClickHeld = false;

	const TSubclassOf<UPauseMenuRootWidget> WidgetClass = PauseMenuClass
		? PauseMenuClass : TSubclassOf<UPauseMenuRootWidget>(UPauseMenuRootWidget::StaticClass());
	PauseMenu = CreateWidget<UPauseMenuRootWidget>(this, WidgetClass);
	if (!PauseMenu)
	{
		return;
	}
	PauseMenu->OnResumeRequested.AddUObject(this, &AMouseController::ClosePauseMenu);
	PauseMenu->OnLeavingLevel.AddUObject(this, &AMouseController::RestoreInputAfterPause);
	PauseMenu->AddToViewport(50); // au-dessus du HUD et du panneau du tutoriel

	// Fige la simulation (UEcosystemSubsystem ne tique pas en pause), la physique, l'IA et les minuteries.
	SetPause(true);

	if (const ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UGameViewportClient* Viewport = LocalPlayer->ViewportClient.Get())
		{
			bPrevIgnoreInput = Viewport->IgnoreInput();
			PrevCaptureMode = Viewport->GetMouseCaptureMode();
			PrevLockMode = Viewport->GetMouseLockMode();
			bPauseInputOverridden = true;
		}
	}
	// « Jeu et UI » plutôt que « UI seulement » : les touches qui n'atteignent pas le menu (focus resté sur le
	// viewport) arrivent quand même à l'action Pause, seule action déclenchable en pause, qui referme le menu.
	// Les autres actions de jeu (clic, caméra) sont bloquées par la pause elle-même.
	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(PauseMenu->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void AMouseController::ClosePauseMenu()
{
	if (!PauseMenu)
	{
		return;
	}
	PauseMenu->OnResumeRequested.RemoveAll(this);
	PauseMenu->OnLeavingLevel.RemoveAll(this);
	PauseMenu->RemoveFromParent();
	PauseMenu = nullptr;

	SetPause(false);
	RestoreInputAfterPause();
}

void AMouseController::RestoreInputAfterPause()
{
	if (!bPauseInputOverridden)
	{
		return;
	}
	bPauseInputOverridden = false;

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UGameViewportClient* Viewport = LocalPlayer ? LocalPlayer->ViewportClient.Get() : nullptr;
	if (!Viewport)
	{
		return;
	}
	Viewport->SetIgnoreInput(bPrevIgnoreInput);
	Viewport->SetMouseCaptureMode(PrevCaptureMode);
	Viewport->SetMouseLockMode(PrevLockMode);
	// Le focus clavier était sur un bouton du menu : il revient au viewport de jeu.
	FSlateApplication::Get().SetAllUserFocusToGameViewport();
}


void AMouseController::OnMouseClick()
{
	// Objet de l'inventaire tenu (après un simple clic sur son bouton) : ce clic dans la cuve le pose.
	// Il ne saisit rien d'autre. Pendant un glisser-déposer, c'est le relâchement qui pose (UpdatePlacement).
	if (IsPlacingFromInventory())
	{
		bClickHeld = false;
		if (!bPlacementPressPending)
		{
			PlaceFromInventory();
		}
		return;
	}

	bClickHeld = true;

	TArray<FHitResult> OutHits;
	FCollisionQueryParams TraceParams = FCollisionQueryParams(FName(TEXT("MouseClick")), true);

	FVector WorldLocation, WorldDirection;
	DeprojectMousePositionToWorld(WorldLocation, WorldDirection);
	FVector TraceEnd = WorldLocation + (WorldDirection * TraceRange);

	GetWorld()->LineTraceMultiByChannel(OutHits, WorldLocation, TraceEnd, ECC_Visibility, TraceParams);

	if (OutHits.Num() > 0)
	{
		for (FHitResult HitResult : OutHits)
		{
			AActor* HitActor = HitResult.GetActor();
			if (HitActor && HitActor->Implements<UInteractable>())
			{
				UPrimitiveComponent* RootComp = Cast<UPrimitiveComponent>(HitActor->GetRootComponent());
				if (!RootComp)
				{
					continue; // rien à saisir sur cet acteur
				}

				GrabbedActor = HitActor;
				ClickHitResult = HitResult; 

				// Fish are kinematic (moved only by FishSteeringMovement): let physics take over while held.
				if (AFish* Fish = Cast<AFish>(GrabbedActor))
				{
					Fish->SetHeldByPlayer(true);
				}
				
				// GetMass() exige une simulation physique active (sinon warning, ex. fruit encore accroché au kelp,
				// qui ne passe en physique qu'au OnGrab). CalculateMass() lit la masse depuis le body setup dans tous les cas.
				const float RawMass = RootComp->IsSimulatingPhysics() ? RootComp->GetMass() : RootComp->CalculateMass();
				const float Mass = FMath::Max(RawMass, KINDA_SMALL_NUMBER);
				
				const float Factor = FMath::Clamp(
					FMath::Pow(50 / Mass, 1.f),
					0.1f, 1.f);

				PhysicsHandle->SetLinearStiffness(BaseStifness.X * Factor);
				PhysicsHandle->SetAngularStiffness(BaseStifness.Y * Factor);
				PhysicsHandle->SetInterpolationSpeed(BaseInterpolationSpeed * Factor);
				
				GrabAlpha = FMath::Clamp(HitResult.Distance / TraceRange, MinGrabAlpha, 1.f);
				SelectActor(GrabbedActor);
				OnActorClicked.Broadcast(GrabbedActor);
				break;
			}
		}
	}

	// Clic dans le vide ou sur un décor non interactable : on ferme le panneau d'infos.
	if (!GrabbedActor)
	{
		ClearSelection();
	}
}

// ============================================================================ Sélection

void AMouseController::SelectActor(AActor* Actor)
{
	if (Actor == SelectedActor)
	{
		return;
	}
	if (SelectedActor)
	{
		SelectedActor->OnEndPlay.RemoveDynamic(this, &AMouseController::HandleSelectedEndPlay);
		RemoveHighlight();
	}

	SelectedActor = Actor;

	if (SelectedActor)
	{
		SelectedActor->OnEndPlay.AddUniqueDynamic(this, &AMouseController::HandleSelectedEndPlay);
		ApplyHighlight(SelectedActor);
		// Abonnement aux changements d'infos uniquement pendant qu'un panneau est ouvert.
		if (!InfoChangedHandle.IsValid())
		{
			InfoChangedHandle = FInteractableEvents::OnInfoChanged().AddUObject(this, &AMouseController::HandleInteractableInfoChanged);
		}
	}
	else if (InfoChangedHandle.IsValid())
	{
		FInteractableEvents::OnInfoChanged().Remove(InfoChangedHandle);
		InfoChangedHandle.Reset();
	}

	OnSelectionChanged.Broadcast(SelectedActor);
	FGameplayEvents::OnActorSelected().Broadcast(SelectedActor);
}

void AMouseController::ClearSelection()
{
	if (SelectedActor)
	{
		SelectActor(nullptr);
	}
}

void AMouseController::HandleInteractableInfoChanged(AActor* Actor)
{
	if (Actor && Actor == SelectedActor)
	{
		OnSelectedInfoChanged.Broadcast(SelectedActor);
	}
}

void AMouseController::HandleSelectedEndPlay(AActor* Actor, EEndPlayReason::Type EndPlayReason)
{
	if (Actor == SelectedActor)
	{
		ClearSelection();
	}
}

void AMouseController::ApplyHighlight(AActor* Actor)
{
	if (!Actor || !SelectionOverlayMaterial)
	{
		return;
	}
	TArray<UMeshComponent*> Meshes;
	Actor->GetComponents<UMeshComponent>(Meshes);
	for (UMeshComponent* MeshComp : Meshes)
	{
		if (!MeshComp || !MeshComp->IsVisible())
		{
			continue;
		}
		SavedOverlays.Add(MeshComp, MeshComp->GetOverlayMaterial());
		// Un poisson (alevin surtout) a ses propres réglages de nage : la surbrillance doit onduler comme lui.
		AFish* Fish = Cast<AFish>(Actor);
		MeshComp->SetOverlayMaterial(Fish ? Fish->GetMatchingOverlay(SelectionOverlayMaterial) : SelectionOverlayMaterial.Get());
	}
}

void AMouseController::RemoveHighlight()
{
	for (const auto& Pair : SavedOverlays)
	{
		if (UMeshComponent* MeshComp = Pair.Key.Get())
		{
			MeshComp->SetOverlayMaterial(Pair.Value.Get());
		}
	}
	SavedOverlays.Reset();
}

void AMouseController::FocusOnSelection()
{
	if (!SelectedActor)
	{
		return;
	}
	FVector Origin, Extent;
	SelectedActor->GetActorBounds(true, Origin, Extent);
	if (StartFocus(Origin, FMath::Max(Extent.Size(), 1.f)))
	{
		FGameplayEvents::OnFocusUsed().Broadcast(SelectedActor);
	}
}

void AMouseController::FocusOnActors(const TArray<AActor*>& Actors)
{
	FBox Bounds(ForceInit);
	for (const AActor* Actor : Actors)
	{
		if (Actor)
		{
			FVector Origin, Extent;
			Actor->GetActorBounds(true, Origin, Extent);
			Bounds += FBox(Origin - Extent, Origin + Extent);
		}
	}
	if (Bounds.IsValid)
	{
		StartFocus(Bounds.GetCenter(), FMath::Max(Bounds.GetExtent().Size(), 1.f));
	}
}

bool AMouseController::StartFocus(const FVector& Origin, float Radius)
{
	APawn* ViewPawn = GetPawn();
	USpringArmComponent* Arm = ViewPawn ? ViewPawn->FindComponentByClass<USpringArmComponent>() : nullptr;
	if (!Arm)
	{
		return false;
	}

	FocusArm = Arm;
	FocusStartLocation = Arm->GetComponentLocation();
	FocusEndLocation = Origin;
	FocusStartArmLength = Arm->TargetArmLength;
	FocusEndArmLength = FMath::Max(FocusMinArmLength, Radius * FocusDistanceFactor);
	FocusElapsed = 0.f;

	if (FocusDuration <= KINDA_SMALL_NUMBER)
	{
		UpdateFocus(0.f);
	}
	return true;
}

void AMouseController::SetPersistentHighlight(AActor* Actor, UMaterialInterface* Material)
{
	if (!Actor)
	{
		return;
	}
	TArray<UMeshComponent*> Meshes;
	Actor->GetComponents<UMeshComponent>(Meshes);
	for (UMeshComponent* MeshComp : Meshes)
	{
		if (!MeshComp)
		{
			continue;
		}
		if (Actor == SelectedActor)
		{
			// La surbrillance de sélection reste ; on change ce qui sera remis à la désélection.
			if (TWeakObjectPtr<UMaterialInterface>* Saved = SavedOverlays.Find(MeshComp))
			{
				*Saved = Material;
			}
		}
		else if (!Material || MeshComp->IsVisible())
		{
			AFish* Fish = Cast<AFish>(Actor);
			MeshComp->SetOverlayMaterial(Fish ? Fish->GetMatchingOverlay(Material) : Material);
		}
	}
}

void AMouseController::UpdateFocus(float DeltaTime)
{
	if (FocusElapsed < 0.f)
	{
		return;
	}
	USpringArmComponent* Arm = FocusArm.Get();
	if (!Arm)
	{
		FocusElapsed = -1.f;
		return;
	}

	FocusElapsed += DeltaTime;
	const float Alpha = FocusDuration > KINDA_SMALL_NUMBER ? FMath::Clamp(FocusElapsed / FocusDuration, 0.f, 1.f) : 1.f;
	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f);

	Arm->SetWorldLocation(FMath::Lerp(FocusStartLocation, FocusEndLocation, Eased));
	Arm->TargetArmLength = FMath::Lerp(FocusStartArmLength, FocusEndArmLength, Eased);

	if (Alpha >= 1.f)
	{
		FocusElapsed = -1.f;
	}
}

void AMouseController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (InfoChangedHandle.IsValid())
	{
		FInteractableEvents::OnInfoChanged().Remove(InfoChangedHandle);
		InfoChangedHandle.Reset();
	}
	RemoveHighlight();
	EndPlacement();
	// Changement de carte menu ouvert : le mode « UI seulement » ne doit pas suivre dans la carte suivante.
	RestoreInputAfterPause();
	Super::EndPlay(EndPlayReason);
}

void AMouseController::AdjustGrabDistance(float AxisValue)
{
	if (!bIsDragging && !IsPlacingFromInventory()) return;
	GrabAlpha = FMath::Clamp(GrabAlpha + -AxisValue * GrabScrollSpeed, MinGrabAlpha, 1.f);
}

void AMouseController::OnMouseRelease()
{
	AActor* Released = GrabbedActor;
	
	PhysicsHandle->ReleaseComponent();
	PhysicsHandle->LinearStiffness = BaseStifness.X;
	PhysicsHandle->AngularStiffness = BaseStifness.Y;
	PhysicsHandle->InterpolationSpeed = BaseInterpolationSpeed;
	GrabbedActor = nullptr;
	bIsDragging = false;
	bClickHeld = false;
	
	if (AKelp* Kelp = Cast<AKelp>(Released))
	{
		Kelp->NotifyReleased();
	}

	if (AFish* Fish = Cast<AFish>(Released))
	{
		Fish->SetHeldByPlayer(false);
	}

	if (Released)
	{
		FGameplayEvents::OnActorReleased().Broadcast(Released);
	}
	
}

void AMouseController::OnMouseMoved()
{
	if (bClickHeld && GrabbedActor && !bIsDragging)
	{
		bIsDragging = true;

		IInteractable::Execute_OnGrab(GrabbedActor);
		UPrimitiveComponent* RootComp = Cast<UPrimitiveComponent>(GrabbedActor->GetRootComponent());

		if (RootComp)
		{
			// Point saisi, en espace local du composant (sert à mesurer la tension du kelp).
			GrabLocalPoint = RootComp->GetComponentTransform().InverseTransformPosition(ClickHitResult.ImpactPoint);
			PhysicsHandle->GrabComponentAtLocation(RootComp, NAME_None, ClickHitResult.ImpactPoint);
		}
	}
	// La cible du drag est mise à jour à un seul endroit : UpdateDragTarget (appelé à chaque PlayerTick).
}

void AMouseController::UpdateDragTarget(float DeltaTime)
{
	if (!bIsDragging || !PhysicsHandle->GetGrabbedComponent()) return;

	FVector WorldLocation, WorldDirection;
	if (!DeprojectMousePositionToWorld(WorldLocation, WorldDirection)) return;

	const FVector TraceEnd = WorldLocation + WorldDirection * TraceRange;
	FVector Target = FMath::Lerp(WorldLocation, TraceEnd, GrabAlpha);
	
	FHitResult Hit;
	FCollisionQueryParams Params(FName(TEXT("MouseDragTrace")), true);
	Params.AddIgnoredActor(GrabbedActor);
	if (GetWorld()->LineTraceSingleByChannel(Hit, WorldLocation, Target, ECC_Visibility, Params))
	{
		Target = Hit.ImpactPoint;
	}
	// Un objet tenu ne sort jamais de l'eau de la cuve (bug « poisson posé hors de la zone »).
	Target = ClampToPlayArea(Target);

	PhysicsHandle->SetTargetLocation(Target);
	
	if (AKelp* Kelp = Cast<AKelp>(GrabbedActor))
	{
		UPrimitiveComponent* Grabbed = PhysicsHandle->GetGrabbedComponent();
		const FVector GrabWorldPoint = Grabbed->GetComponentTransform().TransformPosition(GrabLocalPoint);
		Kelp->ReportGrabStrain(FVector::Dist(GrabWorldPoint, Target), DeltaTime);
	}
}

void AMouseController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateDragTarget(DeltaTime);
	UpdatePlacement(DeltaTime);
	UpdateFocus(DeltaTime);
}

// ============================================================================ Inventaire limité (US-45)

void AMouseController::CreateInventoryPanel()
{
	if (!IsLocalController() || InventoryPanel)
	{
		return;
	}
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	if (!Inventory || !Inventory->HasInventory())
	{
		return; // niveau sans inventaire (tutoriel) : pas de panneau
	}
	const TSubclassOf<UInventoryPanelWidget> WidgetClass = InventoryPanelClass
		? InventoryPanelClass : TSubclassOf<UInventoryPanelWidget>(UInventoryPanelWidget::StaticClass());
	InventoryPanel = CreateWidget<UInventoryPanelWidget>(this, WidgetClass);
	if (InventoryPanel)
	{
		InventoryPanel->AddToViewport(5); // sous le menu pause (50)
	}
}

bool AMouseController::BeginInventoryPlacement(int32 EntryIndex)
{
	UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	if (IsPauseMenuOpen() || !Inventory || !Inventory->CanTake(EntryIndex) || !GetWorld())
	{
		return false;
	}

	// Une seule chose en main : l'objet saisi dans la cuve est lâché, un autre objet d'inventaire est rangé.
	if (bIsDragging || GrabbedActor)
	{
		OnMouseRelease();
	}
	EndPlacement();

	const FInventoryEntry& Entry = Inventory->GetEntries()[EntryIndex];
	const float CameraYaw = PlayerCameraManager ? PlayerCameraManager->GetCameraRotation().Yaw : 0.f;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	PlacementPreview = GetWorld()->SpawnActor<AInventoryPreviewActor>(
		AInventoryPreviewActor::StaticClass(), FVector::ZeroVector, FRotator(0.f, CameraYaw, 0.f), Params);
	if (!PlacementPreview)
	{
		return false;
	}
	// Objets à variantes (pierres, grains, fucus) : la variante est tirée maintenant, pour que l'aperçu montre l'objet qui sera posé.
	PlacingVariantMesh = AInanimate::PickRandomMeshVariant(Entry.ActorClass);
	PlacementPreview->BuildFrom(Entry.ActorClass, Entry.PreviewMesh, Entry.PreviewScale, SelectionOverlayMaterial, PlacingVariantMesh);
	PlacementPreview->SetActorHiddenInGame(true); // montré dès qu'un point valide est visé

	PlacingEntryIndex = EntryIndex;
	bPlacementSnap = true;
	GrabAlpha = FMath::Clamp(PlacementStartAlpha, MinGrabAlpha, 1.f);
	bPlacementPressPending = FSlateApplication::IsInitialized()
		&& FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton);
	PlacementPressPosition = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetCursorPos() : FVector2D::ZeroVector;

	OnPlacementChanged.Broadcast();
	return true;
}

void AMouseController::CancelInventoryPlacement()
{
	if (!IsPlacingFromInventory())
	{
		return;
	}
	EndPlacement();
	OnPlacementChanged.Broadcast();
}

void AMouseController::EndPlacement()
{
	if (PlacementPreview)
	{
		PlacementPreview->Destroy();
		PlacementPreview = nullptr;
	}
	PlacingEntryIndex = INDEX_NONE;
	bPlacementPressPending = false;
}

bool AMouseController::ComputePlacementTarget(FVector& OutLocation) const
{
	FVector WorldLocation, WorldDirection;
	if (!DeprojectMousePositionToWorld(WorldLocation, WorldDirection))
	{
		return false;
	}
	OutLocation = WorldLocation + WorldDirection * (TraceRange * GrabAlpha);

	FHitResult Hit;
	FCollisionQueryParams Params(FName(TEXT("InventoryPlacementTrace")), true);
	Params.AddIgnoredActor(PlacementPreview);
	if (GetWorld()->LineTraceSingleByChannel(Hit, WorldLocation, OutLocation, ECC_Visibility, Params))
	{
		// Décor plus proche que la distance voulue : l'objet est posé contre lui, sans s'y enfoncer.
		const float Offset = PlacementPreview ? PlacementPreview->GetBottomOffset() : 0.f;
		OutLocation = Hit.ImpactPoint + Hit.ImpactNormal * Offset;
	}
	// L'objet de l'inventaire est posé dans l'eau de la cuve, jamais dehors.
	OutLocation = ClampToPlayArea(OutLocation);
	return true;
}

FVector AMouseController::ClampToPlayArea(const FVector& Location) const
{
	const APawn* ViewPawn = GetPawn();
	if (!ViewPawn || PlayAreaComponentName == NAME_None)
	{
		return Location;
	}

	TArray<UBoxComponent*> Boxes;
	ViewPawn->GetComponents<UBoxComponent>(Boxes);
	for (const UBoxComponent* Box : Boxes)
	{
		if (Box && Box->GetFName() == PlayAreaComponentName)
		{
			// Boîte d'eau réduite de la marge (sans s'inverser si la marge dépasse la demi-taille).
			const FBox Area = Box->Bounds.GetBox();
			const FVector Margin = FVector(PlayAreaMargin).ComponentMin(Area.GetExtent());
			return FBox(Area.Min + Margin, Area.Max - Margin).GetClosestPointTo(Location);
		}
	}
	return Location;
}

void AMouseController::UpdatePlacement(float DeltaTime)
{
	if (!IsPlacingFromInventory())
	{
		return;
	}
	if (!PlacementPreview)
	{
		CancelInventoryPlacement();
		return;
	}

	FVector Target;
	if (ComputePlacementTarget(Target))
	{
		const FVector Current = PlacementPreview->GetActorLocation();
		const FVector NewLocation = (bPlacementSnap || PlacementFollowSpeed <= 0.f)
			? Target : FMath::VInterpTo(Current, Target, DeltaTime, PlacementFollowSpeed);
		PlacementPreview->SetActorLocation(NewLocation);
		PlacementPreview->SetActorHiddenInGame(false);
		bPlacementSnap = false;
	}

	// Relâchement de l'appui fait sur l'inventaire : clic simple (on garde l'objet) ou glisser-déposer (on pose).
	if (bPlacementPressPending)
	{
		const bool bStillDown = FSlateApplication::IsInitialized()
			&& FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton);
		if (!bStillDown)
		{
			bPlacementPressPending = false;
			const FVector2D CursorNow = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetCursorPos() : PlacementPressPosition;
			const bool bDragged = FVector2D::Distance(CursorNow, PlacementPressPosition) >= PlacementDragThreshold;
			const bool bOverPanel = InventoryPanel && InventoryPanel->IsCursorOverPanel();
			if (bDragged && bOverPanel)
			{
				CancelInventoryPlacement(); // glissé puis ramené sur l'inventaire : rangé
			}
			else if (bDragged && !bPlacementSnap)
			{
				PlaceFromInventory(); // glisser-déposer dans la cuve
			}
			// Sinon : simple clic, l'objet reste tenu jusqu'au prochain clic dans la cuve.
		}
	}
}

void AMouseController::PlaceFromInventory()
{
	UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const int32 EntryIndex = PlacingEntryIndex;
	if (!Inventory || !PlacementPreview || !Inventory->CanTake(EntryIndex))
	{
		CancelInventoryPlacement();
		return;
	}

	const FInventoryEntry& Entry = Inventory->GetEntries()[EntryIndex];
	// Pose à l'emplacement de l'aperçu. Échelle 1 : l'acteur garde l'échelle de sa classe (un kelp repart petit et pousse).
	const FVector Location = PlacementPreview->GetActorLocation();
	const FRotator Rotation = PlacementPreview->GetActorRotation();
	UStaticMesh* Variant = PlacingVariantMesh;
	PlacingVariantMesh = nullptr;
	EndPlacement();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	// La variante de l'aperçu est imposée avant BeginPlay : l'objet posé est celui que le joueur avait en main.
	if (Variant)
	{
		Params.CustomPreSpawnInitialization = [Variant](AActor* Spawned)
		{
			if (AInanimate* Inanimate = Cast<AInanimate>(Spawned))
			{
				Inanimate->ApplyMeshVariant(Variant);
			}
		};
	}
	AActor* Placed = GetWorld()->SpawnActor<AActor>(Entry.ActorClass, Location, Rotation, Params);
	if (!Placed)
	{
		UE_LOG(LogTemp, Warning, TEXT("Inventaire : impossible de poser %s."), *GetNameSafe(Entry.ActorClass));
		OnPlacementChanged.Broadcast();
		return;
	}
	// Définitif : décompté ici, jamais rendu à l'inventaire.
	Inventory->Consume(EntryIndex, Placed);
	OnPlacementChanged.Broadcast();
}