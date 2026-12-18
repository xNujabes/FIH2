# FIH2 — Technical Documentation & Project Dossier

---

# 1. Short Technical Documentation

## Game Overview

**FIH2** is a serious, realistic marine ecosystem management game developed in Unreal Engine 5.8 with C++ and Blueprints. The player looks after a patch of temperate seabed (an open piece of ocean, not a closed glass tank) with fish, seaweed and food, and must keep it in balance:

*   Fish (zebra seabream, *Diplodus cervinus*) get hungry over time and starve if nobody feeds them.
*   Seaweed (bladder wrack, *Fucus vesiculosus*) grows, bears air bladders (vesicles), produces oxygen and cleans the water.
*   Vesicles are the fish's food. Those that nobody eats fall, rot and pollute the water.
*   Well-fed fish lay eggs, which hatch into fry that grow into adults.
*   A global imbalance gauge sums up the state of the ecosystem: too high for too long and the level is lost.

In the code and the asset names the seaweed is still called **kelp** (`AKelp`, `BP_Kelp`) and its vesicles **food** or **fruit** (`AFood`, `BP_Food`). The playable area is still called the **tank** (`BP_Tank`).

The player acts with the mouse only: grab, drag and throw objects with physics, select an entity to read its state, and move the camera around the tank.

### Current Status (December 2026)

| Area | Status |
|---|---|
| Level 1: guided tutorial (`Main` map) | Playable from start to finish |
| Free mode with a limited inventory (US-45, US-46) | Playable, unlocked by the tutorial |
| Main menu, level select, settings, save, in-game pause menu | Done |
| Ecosystem simulation, reproduction, win / loss | Done |
| Visual feedback: hungry fish, murky water, O₂ bubbles, pulsing gauge | Done |
| Low poly 3D models (fucus, vesicle, seabream, egg, stones, sand, outer seabed) and material animations | Done |
| Levels 2 and 3 | Listed as "Coming soon" in the level catalogue, no map yet (V2) |
| Audio | Basic placeholder sounds (US-27): looping ambience, object placed, UI click, win, loss, vesicle burst, free mode unlock |
| Predator fish | Empty class (`APredatorFish`), ignored by the simulation (V2) |

---

## Project Structure

```
Source/FIH2/
├── Fish/          Fish pawn, egg, AI controller, predator stub
│   └── AI/        Steering movement component, Behavior Tree tasks
├── Inanimate/     Inanimate base class, kelp (fucus), sand, sand spawner, stone, outer decor scatter
├── Bonus/         Food (fucus vesicle)
├── System/        Player controller, camera manager, ecosystem, ecosystem feedback, tutorial, inventory,
│                  progression, save, interfaces, events, material animation parameters
└── Menu/          Main menu and pause menu: game mode, screens, widgets, theme, tweens, camera, level catalogue
                   (each folder is split into Public/ and Private/)

Content/
├── Map/           M_MainMenu (startup map), Main (level 1 and free mode), L_TestChaos (Chaos test map)
├── Data/          DA_LevelCatalog, DA_LevelConfig_Tutorial, DA_LevelConfig_FreeMode, DA_TutorialSequence,
│                  DA_MenuAmbient, DT_EntitySpawnable + ST_Entities
├── Entities/      BP_Tank, BP_Fish, BP_FishEgg, BP_FishController, BT_Fish, BB_Fish,
│                  BP_Kelp, BP_Food, GC_Food, BP_Sand, BP_Stone
├── System/        BP_GameModeSandbox, BP_MainMenuGameMode, BP_MouseController, IA_* input actions, IMC_Sandbox
├── UI/            WBP_EcosystemHUD, WBP_SpawnEntities, WBP_SpawnButton, icons (loupe, pause)
├── Meshs/
│   ├── Entities/  Fish (SM_Fish_DiplodusCervinus + _Fry), Fucus (A, B, C, Young), Food (vesicle + GC), Egg
│   ├── Decor/     SM_SeabedTank, SM_SeabedOuter, stones, sand grains, seabed materials
│   └── Shared/    T_FIH2_Palette (shared colour palette texture)
├── Material/      Master materials (M_Fish_Master, M_Fucus_Master, egg, vesicle, M_PaletteTint),
│   │              M_SelectionOverlay, M_HungerXRay, M_Invisible
│   ├── Functions/ MF_FishSwim, MF_FucusSway, MF_EggEmbryoIdle (World Position Offset animations)
│   ├── Instances/ MI_* material instances
│   └── Ambient/   M_AmbientParticle, M_AmbientBubble
├── Environnement/ Caustics material
└── Audio/         SC_Master, SC_Music, SC_SFX, SMX_UserSettings, DA_SoundBank, Sounds/ (SW_* placeholder sounds)

SourceArt/         Blender (.blend) and FBX sources, one folder per family (Fish, Fucus, Vesicle, Egg,
│                  Stones, Sand, Seabed, Shared), see SourceArt/README_Meshes.md
└── _Scripts/      fih2_meshgen.py (Blender), ue_build_materials.py, ue_import_meshes.py,
                   ue_build_ambient.py (Unreal editor Python)
```

`SM_Fish_ConvictTang` (and its `M_Fish` material) is the former placeholder fish. It stays in the project but nothing references it any more.

---

## Overall Architecture

Game rules live in **subsystems**, not in actors placed in the level. The entity classes (fish, kelp, food, egg) know almost nothing about the rules: the subsystems find them, read their state and react to their events.

```
                      UFIH2ProgressionSubsystem  (GameInstance: save, settings, level catalogue)
                                         |
              +--------------------------+---------------------------+
              |                                                      |
              v                                                      v
     M_MainMenu                                             Main (level 1)
     AMainMenuGameMode                                      BP_GameModeSandbox
     AMainMenuPlayerController                              AMouseController + BP_Tank (camera pawn)
     UMainMenuRootWidget (screen stack)                     WBP_EcosystemHUD, WBP_SpawnEntities
     AMenuCameraRig                                         UTutorialSubsystem (World)
              |                                                      |
              +-------------> UEcosystemSubsystem (World) <----------+
                              fixed-step simulation, win / loss
                                         |
                    reads state, lays eggs, hatches fry, kills fish
                                         |
        +-------------------+------------+--------------+-------------------+
        v                   v                           v                   v
      AFish  <---  AFishController (BT_Fish)          AKelp  --spawns-->  AFood        AFishEgg
      UFishSteeringMovement                        (physics constraint)  (Chaos break)
```

*   **Maps and game modes:** the game starts on `M_MainMenu` (`GameDefaultMap`), whose `BP_MainMenuGameMode` overrides the global game mode. Playable levels use `BP_GameModeSandbox` (`GlobalDefaultGameMode`). The editor opens on `Main`.
*   **Subsystems:**
    *   `UEcosystemSubsystem` (`UTickableWorldSubsystem`): simulation, reproduction, win / loss.
    *   `UTutorialSubsystem` (`UWorldSubsystem`): guided tutorial, driven by events only.
    *   `UFIH2ProgressionSubsystem` (`UGameInstanceSubsystem`): save, player settings, level catalogue.
    *   `UFIH2WorldBootSubsystem` (`UWorldSubsystem`): tells the progression subsystem when a world starts and when the ecosystem is won.
    *   `UMenuTweenSubsystem`: UI animations for the menu.
*   **Discovery of entities:** at world start the ecosystem finds the fish, kelp, fruit and eggs once (`TActorIterator`), then follows new ones through the world's actor-spawned event and their `OnEndPlay`.
*   **Events:** systems communicate through native multicast delegates (`FGameplayEvents`, `FInteractableEvents`) instead of holding references to each other.

---

## Game Flow

1.  **Main menu (`M_MainMenu`).** A living tank plays in the background: fish from `DA_MenuAmbient`, with the ecosystem in "ambient" mode (no defeat, no starvation, no reproduction, no asphyxia). The camera drifts slowly and follows the mouse with a light parallax.
2.  **Play.** "Play" opens the mode choice (`UPlayModeScreen`): **Campaign**, always open, leads to the level select (campaign levels only; free mode and "Coming soon" cards are hidden, so at first only the tutorial); **Free mode** is locked until the tutorial is completed.
3.  **Level 1 (`Main`).** The tutorial starts automatically. The HUD shows the three stress bars (pollution, oxygen, hunger), the global gauge, the population, the timer and a defeat warning.
4.  **End of level.** The HUD shows the result and its reason, with a "Back to menu" button. The progression is saved before the menu opens.
5.  **Progression.** Winning the tutorial without "Skip" marks the tutorial and its level as completed in the save.
6.  **Return after a level.** The HUD's "Back to menu" after a win or a loss reopens the mode choice instead of the main screen. The first time the tutorial is completed, the free mode card plays an unlock animation there.
7.  **Free mode (US-46).** A catalogue entry flagged `bIsFreeMode` that reuses the `Main` map with its own `ULevelConfig` (no tutorial, no timed objective, a limited inventory). It requires the tutorial (`RequiredLevelId`). Gauge and extinction defeats stay active; there is no victory. Several entries can share a map: the level select tells `UFIH2ProgressionSubsystem::SetLaunchedLevel` which entry was launched, and "Restart" keeps it.

The **settings screen** has three sections, with "Reset" and "Apply" buttons:

*   **Audio:** master, music and effects volume.
*   **Video:** window mode, resolution, vertical sync, quality preset, frame rate limit. A window mode change asks for confirmation and reverts after a countdown.
*   **Game:** camera sensitivity.

---

## Main Classes / Blueprints / Components

### 1. Player and Camera
*   **`AMouseController` / `BP_MouseController` (`APlayerController`):**
    *   Enhanced Input: `IA_Click` (left mouse button) and `IA_Look` (mouse movement), mapped in `IMC_Sandbox`.
    *   Hosts the `UPhysicsHandleComponent` used to grab and drag objects (see *Interaction System*).
    *   **Selection:** the clicked interactable is highlighted with an overlay material (`M_SelectionOverlay`) on all its meshes. `OnSelectionChanged` and `OnSelectedInfoChanged` feed the info panel.
    *   **Loupe:** `FocusOnSelection` moves the camera pawn's spring arm in front of the selected actor with an eased interpolation. `FocusOnActors` frames a group of actors for the tutorial.
    *   `SetPersistentHighlight` lets the tutorial highlight actors without conflicting with the selection.
    *   **Play area:** a held object (dragged or placed from the inventory) cannot leave the `Water` box of `BP_Tank` (`PlayAreaComponentName`, `PlayAreaMargin` 20 cm).
    *   **Pause (US-32):** Escape or the gamepad Start button opens `UPauseMenuRootWidget` (Resume, Settings, Restart, Main menu). It reuses the main menu's screen stack; Restart (US-23) and Main menu ask for confirmation, then fade to black.
*   **`AFIH2PlayerCameraManager`:** works on the final view, after the spring arm, so it covers moving, zooming, rotating and the loupe.
    *   **Floor:** keeps the camera `FloorMargin` (30 cm) above every component tagged `SupportSurface` or `CameraFloor` (the outer seabed), and above landscapes.
    *   **See-through:** an object the camera is inside (kelp, stone, fish) is hidden for the player's view only. The floor is never hidden.
*   **`BP_Tank` (Pawn):** the camera pawn and the tank itself.
    *   Holds the spring arm and camera.
    *   Handles `IA_Move`, `IA_EnableFreeCam` (right mouse button), `IA_Look` and `IA_Zoom` (mouse wheel). While dragging, the wheel calls `AdjustGrabDistance` instead of zooming.
    *   Free-look rotation, pan speed and zoom speed are multiplied by the player's camera sensitivity (US-38), read every frame from `UFIH2ProgressionSubsystem`.
    *   Holds the water volume and the seabed mesh `SM_SeabedTank`, tagged `SupportSurface` so kelp can anchor to it.

### 2. Fish and AI
*   **`AFish` / `BP_Fish` (`APawn`, `IInteractable`):**
    *   Kinematic static mesh root (`SM_Fish_DiplodusCervinus`, `SM_Fish_DiplodusCervinus_Fry` for fry): only `UFishSteeringMovement` moves it. While the player holds the fish, `SetHeldByPlayer` switches the body to physics.
    *   **Material animation:** swimming, idle and struggling (while held) are World Position Offset in `M_Fish_Master`, through the shared `MF_FishSwim` function. The code drives them through Custom Primitive Data (indices in `MaterialAnimParams.h`, see `SourceArt/README_Meshes.md`). Each fish gets a random phase in Custom Primitive Data 0 so the school does not swim in sync.
    *   `Hunger` is an integer from 0 to 3.
        *   At `SatietyHunger` (3 by default) the fish is sated and refuses food.
        *   `BP_Fish` lowers hunger on a timer and destroys the fish at 0 if `CanStarveToDeath()` allows it.
    *   The "Eat Sphere Collision" overlap calls `IEatable::TriggerEat` on the food.
    *   `GrowthProgress` (0 to 1) tracks a fry's growth. `FFishReproductionSettings` holds the species' breeding, egg and fry settings.
    *   **Hungry look (US-06):** a hungry fish turns red (`FamineTintByHunger`) and beats its tail more weakly (`FamineSwimFactorByHunger`). Its real speed does not change.
        *   While `Hunger` ≤ `HungerOverlayMaxHunger` (1), it blinks red through every other object: `M_HungerXRay` (translucent, unlit, depth test disabled, built by `ue_build_materials.py`) is set as the mesh's overlay material. It never replaces another overlay (selection highlight) and comes back once that one is removed.
    *   **Scale pop:** the ecosystem sets the growth scale with `SetBaseScale`, never `SetActorScale3D`, so a pop can play on top of it. A fry appears at `HatchPopStartFactor` of its size and grows with a small overshoot (`PlayHatchPop`). At maturity, the fish shrinks to `MaturePopStartFactor` and springs back, which hides the switch from the fry mesh to the adult mesh (`PlayMaturePop`).
*   **`AFishController` / `BP_FishController` (`AAIController`):**
    *   `UAIPerceptionComponent` with a sight sense: 1500 radius, 1800 lose radius, 180° peripheral angle.
    *   Runs `BT_Fish`. The Blueprint writes perceived fruit into the blackboard.
*   **`BT_Fish` / `BB_Fish`:**
    *   Blackboard keys: `TargetFood`, `TargetLocation`, `Hunger`, `WaterTankBounds`, `SelfActor`, `IsFleeing` (not used yet).
    *   A hungry fish swims to a perceived fruit. Otherwise it wanders between random points in the tank, with waits in between.
*   **`UFishSteeringMovement` (`UFloatingPawnMovement`):** turns the desired direction into safe movement.
    *   Sweeps a sphere (`ProbeRadius` 40) up to `AvoidanceDistance` (300) along the desired direction, against `ObstacleObjectTypes` (`WorldStatic` by default).
    *   If the way is blocked, it tests 8 whiskers around the desired direction and keeps the free one closest to the direction that slides along the obstacle.
    *   A bonus for the side chosen on the previous frame (`AvoidanceStickiness`) stops the fish from flip-flopping in front of a wall.
    *   Steering ramps up as the obstacle gets closer (`FullAvoidanceFraction`). Rotation uses `FMath::RInterpTo`.
*   **`UBTT_FindRandomLocation`:** picks a random point within `SearchRadius` (1500) and `MaxZOffset` (500).
    *   The point stays inside the tank volume (`WaterTankBounds`) and at least `MinHeightAboveGround` (150) above the seabed.
    *   It keeps `ClearanceRadius` (60) of free space around the point and can require a clear path to it.
*   **`UBTT_SwimToward`:** latent task with per-instance memory (`FSwimTaskMemory`).
    *   Follows an actor or a location until `AcceptanceRadius` (100).
    *   Fails on an optional `Timeout`, or when the fish covers less than `StuckMinDistance` in `StuckCheckTime`.
*   **`AFishEgg` / `BP_FishEgg` (`AInanimate`):** egg laid by an adult.
    *   The ecosystem drives the incubation. It pauses while the player holds the egg, and the egg dies if pollution is in the red zone.
    *   The info panel shows the incubation progress.
    *   **Hatching warning:** during the last `HatchWarningTime` seconds (3 s) the shell swells (`HatchSwellAmount`), pulses (`HatchTrembleAmount`) and the embryo moves more (`HatchEmbryoAgitation`). It freezes while the egg is held, like the incubation.
*   **`APredatorFish`:** empty subclass of `AFish`, kept for a future level.

### 3. Plants, Food and Decor
*   **`AInanimate` (abstract):** `AActor` + `IInteractable` with a static mesh root. Base of every non-living entity.
*   **`AInanimate::MeshVariants`:** a variant mesh is picked at random when the actor appears (kelp, stone, sand). For an item placed from the inventory it is picked as soon as the item is taken, so the preview shows the mesh that will be placed.
*   **`AKelp` / `BP_Kelp` (fucus):**
    *   **Meshes:** `SM_Fucus_A`, `_B`, `_C` when mature, `SM_Fucus_Young` while growing. The fronds sway in the material (`M_Fucus_Master`, `MF_FucusSway`). The collision is a box around the solid stem only, and the vesicles grow on the `Fruit_0` to `Fruit_2` sockets at the top of that stem.
    *   **Growth:** grows from `InitialScale` to `MatureScale` in `GrowthDuration` (20 s by default).
    *   **Fruit:** once mature, it bears fruit (`AFood`) on sockets or offsets, one every `SpawnInterval` (10 s), up to `MaxFruitCount` (3).
    *   **Anchoring:** a physics constraint holds it to a support surface (a component tagged `SupportSurface`, or an actor implementing `ISupportSurface`). An upright spring keeps it standing.
    *   **Uprooting:** pulling a grabbed kelp builds up strain. Above `DetachStrainThreshold` for `DetachHoldTime` it is uprooted. After release it tries to anchor again (`ReattachRetryDelay`).
    *   **Spawn placement:** when it spawns, it traces down and is placed directly on the seabed. A body falling onto a slope could go through triangle collision.
    *   **Planting:** a kelp placed or released by the player does not jump onto its anchor. Its body turns kinematic and slides and straightens to its anchored pose in `PlantDuration` (0.45 s, ease-out), then the joint is created (`FinishAttach`). Level decor anchors at once.
    *   **Anchoring animation:** when it anchors, its frond sway starts at `AttachSwayPeak` (3×) and settles back to normal in `AttachSwayDuration` (1.6 s), through Custom Primitive Data 6 (`AnimEnabled`). Kelp that anchors during the first `AttachAnimMinWorldTime` second (level decor) does not play it.
*   **`AFood` / `BP_Food` (`IBreakable`, `IEatable`), the fucus vesicle:**
    *   **Components:** a `UBoxComponent` physics proxy as root, a Chaos `UGeometryCollectionComponent` (`GC_FucusVesicle`, fragments shown with `M_FoodFragments`), and an AI perception stimuli source.
    *   **Rot:** the decay is shown by the `Rot` parameter of a dynamic material instance on each slot.
    *   **Lifecycle:**
        1.  *Growing* on the kelp (10 s).
        2.  *FullyGrown*: registered to AI sight and grabbable. It falls off on its own after 30 s.
        3.  *Detached*: falls.
        4.  *Decaying*: starts when it lands (or 15 s after detaching, as a fallback) and pollutes. The fruit is destroyed 15 s later.
    *   **Eating:** a fish restores its hunger, `FGameplayEvents::OnFishAte` fires, and the fruit breaks into Chaos fragments before being removed. A sated fish does not eat.
*   **`ASand` / `BP_Sand`, `AStone` / `BP_Stone`:** simple physics props.
*   **`ASandSpawner`:** spawns the sand grains at runtime on a non-overlapping grid, traces the ground under each cell and skips blocked cells.
*   **`ADecorScatter`:** scatters the decor outside the playable area (stones, background fucus) on `SM_SeabedOuter` with Hierarchical Instanced Static Meshes: one component per mesh, hundreds of objects for a few draw calls. Purely visual: no collision, no simulation, never counted by the ecosystem. Each layer (`FDecorScatterLayer`) sets its meshes, count, scale range, ground alignment and sink depth.

### 4. Simulation and Tutorial
*   **`UEcosystemSubsystem`:** see *Ecosystem Simulation*.
*   **`ULevelConfig` (Data Asset):** every gameplay value of a level: mission, gauge, pollution, oxygen, hunger, reproduction, debug.
*   **`UTutorialSubsystem`, `UTutorialSequence`, `UTutorialPanelWidget`:** see *Guided Tutorial*.

### 5. Menu, Progression and Save
*   **`UFIH2ProgressionSubsystem`:**
    *   Loads or creates the save slot `FIH2_Profile` (`UFIH2SaveGame`, format version 1). An unreadable file or an unknown version gives a fresh profile. Out-of-range values are clamped.
    *   Stores the completed tutorial and levels, plus the audio and game settings. Video settings stay in `UGameUserSettings`.
    *   Pushes the player's volumes through `SMX_UserSettings` at the start of every world.
*   **`UFIH2AudioSubsystem` (World) and `UFIH2SoundBank` (`DA_SoundBank`):** basic sounds.
    *   The bank maps each `EFIH2SoundCue` to a sound, a volume, a pitch and a random pitch range. Changing a sound needs no code.
    *   Starts the looping ambience at the start of every world, and listens to existing events: `UInventorySubsystem::OnItemPlaced` (object placed), `UEcosystemSubsystem::OnStateChanged` (win, loss), `FGameplayEvents::OnFishAte` (vesicle burst, at the fruit's position).
    *   Menu buttons, tutorial buttons and the free mode unlock call `UFIH2AudioSubsystem::PlayCue` directly.
    *   Buttons of Blueprint widgets listed in Project Settings > FIH2 > Audio > `ClickSoundWidgetClasses` (`WBP_EcosystemHUD`, `WBP_SpawnEntities` and their nested widgets) get the click from the subsystem, with no Blueprint change. It looks for new buttons every `ClickSoundScanInterval` seconds and binds each button once.
    *   The ambience uses `SC_Music`, every other sound `SC_SFX`, so the player's volume sliders apply.
*   **`ULevelCatalog` (`DA_LevelCatalog`):** one entry per level card.
    *   Fields: stable Id, name, description, thumbnail, map, `ULevelConfig`, sort order, required level, tutorial flag, "coming soon" flag.
    *   Adding a level needs no code.
*   **`UFIH2ProjectSettings` (Project Settings > Game > FIH2):** save slot, level catalogue, main menu map, menu theme, sound mix, sound classes and sound bank, default player settings.
    *   `bSkippedTutorialCountsAsCompleted` decides whether "Skip" still counts as completing the tutorial.
*   **`AMainMenuGameMode` / `AMainMenuPlayerController`:**
    *   No pawn; the view comes from `AMenuCameraRig`. Input is UI-only.
    *   The player controller restores the game input mode before a level opens.
*   **`UMainMenuRootWidget` and its screens:**
    *   Screens: `UMainMenuScreen`, `ULevelSelectScreen` + `ULevelCardWidget`, `USettingsScreen` + `UMenuOptionRowWidget`, `UConfirmDialogScreen`.
    *   The widget tree is built in C++, so no WBP is needed.
    *   Screen stack with slide and fade transitions. Input is locked during transitions.
    *   Launching a level fades to black and shows a loading indicator.
*   **`UMenuTheme`:** palette, sizes and animation timings, with a "deep reef" style: night blue and turquoise, coral accent.
*   **`UMenuTweenSubsystem`:** light UI tweens (opacity, translation, scale, rotation, easings including overshoot, endless loops).
    *   A ticker is registered only while a tween runs.
    *   Tweens use real time, so game pause and time dilation do not affect them.
*   **`AMenuCameraRig`:** slow Lissajous drift, sway, and mouse parallax for the menu camera.
*   **`UMenuAmbientConfig` (`DA_MenuAmbient`):** menu tank population (class, count, scale range) and spawn area.
*   **Loading screen (`UFIH2LoadingScreenSubsystem`, GameInstance):** covers every map change (startup, menu, levels, restart) with no change in the maps or menus.
    *   During the blocking map load, `MoviePlayer` draws `SFIH2LoadingScreen` (pure Slate, menu theme colours) on its own thread.
    *   After the load, the same widget stays on top of the viewport until no shader (PSO precache) and no texture mip is pending for `StableTime`, then fades out. It never waits longer than `MaxPostLoadWait`. The world is paused and viewport input is ignored meanwhile, so the gauge does not move behind the screen.
    *   Settings: **Project Settings > Game > FIH2 - Chargement** (`UFIH2LoadingScreenSettings`). Off in PIE by default.
    *   Engine startup (before the game window exists) shows `Content/Splash/Splash.bmp`, made by `SourceArt/_Scripts/make_splash.py` and staged automatically on Windows.

### 6. Interfaces and Events
*   **`IInteractable`:** `OnHover`, `OnGrab`, `OnDropped`, `OnThrown(FVector)`, `GetName`, `GetDescription`, and `GetInfoProgress` (a progress bar for growth or incubation).
*   **`IEatable`:** `TriggerEat(AActor*, FVector, float)` and `IsEdible()`.
*   **`IBreakable`:** `TriggerBreak(AActor*, FVector, float)`.
*   **`ISupportSurface`:** `CanSupportAttachment(AActor*, const FHitResult&)`.
*   **`FInteractableEvents::OnInfoChanged`:** an interactable calls it when its displayed info changes. The controller listens only while something is selected.
*   **`FGameplayEvents`:** `OnFishAte`, `OnActorSelected`, `OnActorReleased`, `OnFocusUsed`, `OnEggLaid`, `OnEggHatched`, `OnEggDied`.
*   **Log categories** (`FIH2Log.h`): `LogKelp`, `LogFood`, `LogSand`. The ecosystem logs to `LogEcosystem`.

---

## Ecosystem Simulation

`UEcosystemSubsystem` runs a fixed-step simulation (`SimTick`, 0.5 s), decoupled from the frame rate. Frame time is accumulated, with the accumulator capped at 5 s. The simulation starts only when at least one fish is tracked; predators are not counted.

The numbers below are the defaults of `ULevelConfig` and `FFishReproductionSettings`. Each level and species can change them without recompiling.

**Each step:**

1.  **Counts:** adults, fry, starving fish (`Hunger` ≤ `StarvingHungerMax`, 0), mature kelp, rotting fruit.
2.  **Pollution** (0–100):

    $$\Delta P = \big(0.05 \cdot \text{rotting fruit} + 0.15 \cdot \text{corpses} - 0.03 - 0.02 \cdot \text{mature kelp}\big) \cdot dt$$

    A fish that died of hunger or asphyxia leaves a "virtual corpse" that pollutes for 60 s.
3.  **Oxygen** (0–100, starts at 90):

    $$\Delta O = \big(0.3 + 0.12 \cdot \text{mature kelp} - 0.10 \cdot (\text{adults} + 0.5 \cdot \text{fry}) - 0.004 \cdot P\big) \cdot dt$$

4.  **Asphyxia:** below 15 oxygen, each fish has a 2 % chance per second to die.
5.  **Eggs:** incubate for 20 s (paused while the player holds them), die when pollution is in the red zone, then hatch into a fry.
6.  **Stress and global gauge:**
    *   Stress values: pollution = P, oxygen = 100 − O, hunger = percentage of starving fish.
    *   Zones: green below 40, yellow below 70, red at 70 and above.
    *   The global gauge D is a weighted average whose weights depend on each stress's zone (0.5 green, 1 yellow, 2 red):

    $$D = \frac{\sum c_{zone} \cdot \text{stress}}{\sum c_{zone}}$$

7.  **Reproduction:** each adult with `Hunger` ≥ 2, when there are at least 2 adults, lays an egg every 100 s ± 20 %.
    *   The timer slows down as the gauge rises (factor `1 − D / 50`): a stressed tank stops breeding.
    *   The total number of adults, fry and eggs is capped at 40.
    *   A fry grows from half size to adult size in 30 s.
8.  **End conditions:**
    *   **Gauge loss:** while D ≥ 50, a defeat timer rises; below 50 it goes down at half speed. The level is lost at 30 s.
    *   **Extinction:** fewer than 2 adults, no fry and no egg for 15 s.
    *   **Timed objective (if enabled):** at 300 s the level is won with at least 5 adults, lost otherwise.
9.  **Output:** an `FEcosystemSnapshot` is broadcast through `OnUpdated` for the HUD. `OnStateChanged` fires once on win or loss. Outside Shipping builds, the state can also be printed on screen (`bShowDebugHUD`).

**Config lookup:**

1.  The `ULevelConfig` of the level's catalogue entry.
2.  Otherwise `/Game/Data/DA_LevelConfig_Tutorial`.
3.  Otherwise the code defaults.

`DA_LevelConfig_Tutorial` turns off the timed objective (the tutorial's last step decides the victory) and the debug text.

---

## Ecosystem Feedback (US-52, US-53, US-55)

`UEcosystemFeedbackSubsystem` (`UTickableWorldSubsystem`, game and PIE worlds) turns the ecosystem state into visual feedback. It only reads `UEcosystemSubsystem::GetSnapshot()` and never changes the rules. Nothing is placed in the maps: it spawns one transient actor that holds a post-process component and two instanced static mesh components. Every value lives in **Project Settings > Game > FIH2 Feedback** (`UEcosystemFeedbackSettings`, `DefaultGame.ini`).

*   **Murky water (US-52):** above `TurbidityPollutionStart` (20) pollution the water clouds, up to `TurbidityPollutionFull` (80). The turbidity follows pollution smoothly (`TurbidityInterpSpeed`).
    *   The map's `ExponentialHeightFog` gets denser (up to ×`TurbidityFogDensityMultiplier`, 2) and greener-browner (`TurbidityFogTint`). Its original values are restored when the world ends.
    *   An unbound post-process (priority 10) blends in lower saturation and contrast and a tint.
    *   Suspended particles become more numerous and browner.
*   **Ambient particles and O₂ bubbles (US-53):**
    *   Suspended particles live in a 40 m cube placed just ahead of the camera, since the tank is about 210 × 210 × 100 m. They drift slowly, wrap around the cube and hide outside the water. 150 in clear water, 350 at full turbidity.
    *   Each mature, anchored kelp (fucus) releases `BubblesPerSecondPerKelp` (0.8) bubbles from the upper part of its fronds, so more kelp means more oxygen and more bubbles. A bubble rises with a slight zigzag and dissolves after `BubbleMaxRise` (15 m) or at the surface. At most `MaxBubbles` (60) at once.
    *   Materials: `/Game/Material/Ambient/M_AmbientParticle` (parameters `Color`, `Opacity`) and `M_AmbientBubble`, built by `SourceArt/_Scripts/ue_build_ambient.py`. The folder and `/Engine/BasicShapes` are in `DirectoriesToAlwaysCook`, because only the settings reference them.
*   **Pulsing gauge (US-55):** while the global gauge is at or above the level's `DefeatGaugeThreshold` (50 by default, `GaugePulseThreshold` can override it), `SB_BarGauge` and `Txt_GaugeValue` of `WBP_EcosystemHUD` pulse in scale (+6 %) and opacity. The beat goes from 1 Hz to 2.5 Hz as the defeat timer fills, and fades in and out instead of stopping abruptly. The widgets are found by name, so renaming them in the WBP needs the same change in the settings.

---

## Guided Tutorial (Level 1)

`UTutorialSubsystem` plays a `UTutorialSequence` (`DA_TutorialSequence`) step by step, without any Tick:

*   It reacts to `FGameplayEvents`, to the camera input actions, to the ecosystem steps and to timers.
*   Its panel, `UTutorialPanelWidget`, is built in C++. A WBP child can restyle it.

Before the final step, defeat and starvation are turned off so the player cannot lose while learning.

Default sequence:

| # | Message (summary) | Condition to continue |
|---|---|---|
| 0 | Welcome | "Next" button |
| 1 | Move the camera | `IA_Move`, `IA_EnableFreeCam` or `IA_Zoom` triggered |
| 2 | Click a fish | A fish is selected |
| 3 | Use the loupe | Loupe used |
| 4 | Watch the fish | 15 s delay |
| 5 | The hunger gauge | Hunger reaches yellow (fish hunger forced to 0; 60 s timeout) |
| 6 | Feed a fish | A fish eats a fruit the player dropped (120 s timeout) |
| 7 | Bring the far kelp closer | `TutoKelpFar` kelp within 1500 cm of `TutoKelpNear` (highlight + camera framing; 90 s timeout) |
| 8 | Wait for an egg | An egg is laid (breeding timers shortened to 8 s) |
| 9 | Incubation | The egg hatches (camera on the egg) |
| 10 | Select the fry | The fry is selected (60 s timeout) |
| 11 | Keep the balance | Keep the gauge out of the red for 60 s |

*   **Starting hunger per level:** `ULevelConfig::StartFishHunger` (-1 = `BP_Fish`'s value) is given to the level's fish and to fish placed from the inventory, not to fry. Free mode uses 3 (sated); hunger then drops as usual.
*   **Main menu fish:** the menu forces `ULevelConfig::bHungerDecayEnabled` to false and spawns its fish at 3/3: `AFish::SetHunger` and `AddHunger` ignore any decrease, so they never starve or blink.
*   **Starting hunger:** when the tutorial starts, every fish gets `StartFishHunger` (2 of 3, so it does not blink red; -1 keeps `BP_Fish`'s 1).
*   **Step options:** a step can highlight tagged actors, frame the camera on them, force the fish's hunger, shorten breeding timers, or use a timeout so the player never gets stuck.
*   **Lost egg:** if the followed egg dies, the tutorial goes back to the "wait for an egg" step.
*   **Final step:** it turns defeat and starvation back on. Going into the red resets the countdown, with a message.
*   **Skip:** "Skip tutorial" jumps straight to the final step. A skipped tutorial does not count as completed, unless `bSkippedTutorialCountsAsCompleted` is set.

---

## Interaction System

The interaction loop is built around direct physics manipulation with the mouse: click, grab, drag, release.

```
[Left mouse button pressed]  (IA_Click, Started)
         │
         ▼
[AMouseController::OnMouseClick()]
         ├─► DeprojectMousePositionToWorld()
         ├─► LineTraceMultiByChannel(ECC_Visibility, TraceRange = 2500)
         │
         ├─── first hit actor implementing UInteractable
         │       ├─► GrabbedActor = HitActor, SelectActor() (overlay highlight, info panel)
         │       ├─► fish: SetHeldByPlayer(true) (body switches to physics)
         │       └─► handle stiffness and interpolation speed scaled by the object's mass
         │
         └─── nothing interactable ───► ClearSelection()

[Mouse moves while the button is held]  (IA_Look)
         └─► first move starts the drag: IInteractable::Execute_OnGrab(), GrabComponentAtLocation()

[Every PlayerTick]
         ├─► UpdateDragTarget(): target = point on the mouse ray at GrabAlpha × TraceRange
         │      (mouse wheel → AdjustGrabDistance changes GrabAlpha),
         │      cut short by a trace so the object is not pushed into the scene;
         │      a grabbed kelp receives the pull strain
         └─► UpdateFocus(): eased loupe camera move

[Left mouse button released]  (IA_Click, Completed)
         └─► OnMouseRelease(): ReleaseComponent() (the body keeps its momentum),
             kelp tries to anchor again, fish back to kinematic,
             FGameplayEvents::OnActorReleased
```

*   The drag starts on the first mouse move, not on the click. A simple click only selects.
*   A light object (mass ≤ 50) follows the cursor at full stiffness. A heavier one is proportionally softer, down to 10 %.
*   Spawning: `WBP_SpawnEntities` lists the rows of `DT_EntitySpawnable` (fish, kelp, sand, stone) and spawns the chosen class. The same widget holds the selection panel and its loupe button.

### Limited Inventory (US-45)

*   **Data:** `ULevelConfig::Inventory` lists what the player may place in the level (`FInventoryEntry`: Id, name, actor class, quantity, icon, optional preview mesh and scale). An empty list means no inventory panel (the tutorial has none).
*   **`UInventorySubsystem` (World):** reads the list once and keeps the remaining quantities. An item is counted only when it is placed, and a placed item never goes back to the inventory. Fish born in the tank (eggs, fry) never use the inventory.
*   **`UInventoryPanelWidget`:** bottom-centre panel built in C++, one button per entry with its remaining quantity, greyed out at 0. Created by `AMouseController` only when the level has an inventory.
*   **Taking and placing (`AMouseController`):**
    *   Pressing a button spawns an `AInventoryPreviewActor` under the cursor: static meshes only, no collision, physics, AI or tick, so the item stays inert while held and the simulation ignores it.
    *   Click then release on the button: the item stays held and the next click in the tank places it. Press, drag into the tank and release: the item is placed where it is dropped. Clicking the held item's button again, or dragging back onto the panel, puts it back.
    *   The mouse wheel changes the distance, as when dragging. Opening the pause menu puts the held item back.
    *   Placing spawns the real actor at the preview's location, which starts living at once (a kelp anchors and grows, a fish swims), then `UInventorySubsystem::Consume` counts it.

---

## Physics Systems

The game combines **Chaos Physics**, a **Physics Handle** for the player, **physics constraints** for the kelp and **kinematic steering** for the fish.

### 1. Physics Handle Spring Dynamics
`UPhysicsHandleComponent` pulls the held body with linear and angular springs. It does not teleport the object, so a dragged object still collides with the scene and keeps its momentum when released. The stiffness depends on the mass (see above).

### 2. Kinematic Fish, Physical When Held
Fish are kinematic bodies moved only by `UFishSteeringMovement`, which sweeps them and slides them along surfaces. Gravity is always off. When the player grabs a fish, its body simulates physics for the time of the drag. On release it goes back to kinematic.

### 3. Physics Proxy for Chaos Destruction
A Chaos `GeometryCollectionComponent` (`GC_Food`) cannot be held by a `UPhysicsHandleComponent` out of the box. `AFood` therefore uses a **physics proxy**:

*   A `UBoxComponent` (`PhysicsProxy`) is the root, simulates physics and uses the `PhysicsActor` collision profile.
*   It receives the drag forces and the hits; its landing hit starts the decay.
*   When the fruit is eaten, the geometry collection is detached, starts simulating, and is broken by a radial impulse and an external strain (`BreakImpulseRadius`, `BreakExternalStrain`).

### 4. Kelp Anchoring
*   **Anchor:** a `UPhysicsConstraintComponent` locks the kelp's base on the seabed.
*   **Upright spring:** a torque (`UprightStrength`, `UprightDamping`) brings the plant back upright.
*   **Uprooting:** the controller sends the distance between the grabbed point and the drag target as strain. Sustained strain breaks the constraint.

### 5. Seabed Placement
Objects that belong on the seabed trace down to find the ground instead of falling onto it:

*   kelp is placed on the ground when it spawns,
*   a newly laid egg is kept above the ground under its parent,
*   each sand grain is placed on the ground under its grid cell.

An object falling onto a slope could go through the seabed's triangle collision.

### 6. Collision Setup
Two custom collision profiles and channels are defined in `DefaultEngine.ini`:

*   `Debris`: object channel.
*   `Tool`: trace channel.

---

## Data-Driven Configuration

| Asset / setting | Class | What it controls |
|---|---|---|
| `DA_LevelCatalog` | `ULevelCatalog` | Level cards, maps, configs, unlock order |
| `DA_LevelConfig_Tutorial` | `ULevelConfig` | Ecosystem rules and mission of level 1 |
| `DA_LevelConfig_FreeMode` | `ULevelConfig` | Free mode rules and its limited inventory |
| `DA_TutorialSequence` | `UTutorialSequence` | Tutorial steps, messages, conditions |
| `DA_MenuAmbient` | `UMenuAmbientConfig` | Menu background population |
| `DT_EntitySpawnable` | `ST_Entities` rows | Entities offered in the spawn panel |
| `ULevelConfig::Inventory` | `FInventoryEntry` rows | Items the player can place in a level, with their quantities |
| `BP_Fish` class defaults | `FFishReproductionSettings` | Breeding, egg and fry of the species |
| Project Settings > Game > FIH2 | `UFIH2ProjectSettings` | Save slot, catalogue, menu map, theme, audio routing, default settings |
| Project Settings > Game > FIH2 Feedback | `UEcosystemFeedbackSettings` | Murky water, ambient particles and bubbles, pulsing gauge |
| Project Settings > Game > FIH2 - Chargement | `UFIH2LoadingScreenSettings` | Loading screen timings, what it waits for, texts |
| `AFIH2PlayerCameraManager` defaults | `CAMERA_*` properties | Camera floor and see-through |
| `ADecorScatter` instance in the level | `FDecorScatterLayer` rows | Outer decor meshes, counts and scales |

---

## 3D Art Pipeline

All the V1 models are low poly and generated by code, not sculpted by hand. The full conventions, triangle budgets and import scales are in [`SourceArt/README_Meshes.md`](SourceArt/README_Meshes.md).

1.  **Blender:** `SourceArt/_Scripts/fih2_meshgen.py` builds each family procedurally (`build_fucus`, `build_vesicle`, `build_stones`, `build_fish`, `build_egg`, `build_sand`, `build_seabed_outer`, `build_all`), saves the `.blend` and exports one FBX per mesh. Every shape value lives in dictionaries at the top of each section. It was written and run from Claude through a Blender MCP server (see *AI Statement of Intent*).
2.  **Shared palette:** every face points at one cell of `T_FIH2_Palette` (64 × 64, nearest filtering, no mips), so all meshes share one texture. Vertex colours carry the animation masks (tail amplitude, fin flutter, frond sway and phase).
3.  **Unreal:** `ue_build_materials.py` builds the WPO material functions, master materials and instances; `ue_import_meshes.py` imports the FBX with their scale, materials and collisions; `ue_build_ambient.py` builds the ambient particle and bubble materials. The scripts can be re-run at any time.
4.  **Animation in materials:** fish swimming, egg embryo idle and fucus sway are World Position Offset, driven by Custom Primitive Data. Starvation tint and highlight are material parameters. No skeleton is needed for V1.

The game keeps the scale of the old placeholders: the import scales each family so that no gameplay setting had to change.

---

## Main Technical Choices

### 1. Interface-Driven Architecture (`UInterface`)
*   **Decision:** interaction goes through `IInteractable`, `IBreakable`, `IEatable` and `ISupportSurface` rather than casts to concrete classes.
*   **Rationale:** no cyclic dependencies between the player controller, the AI and the entities. A new entity becomes grabbable, breakable, edible or a support just by implementing the matching interface.

### 2. Native C++ AI Steering vs. 3D Navigation Plugins
*   **Decision:** custom Behavior Tree tasks (`UBTT_SwimToward`, `UBTT_FindRandomLocation`) and a custom `UFloatingPawnMovement` (`UFishSteeringMovement`), instead of a third-party 3D pathfinding plugin.
*   **Rationale:** a small footprint, no plugin dependency risk in UE 5.8, and no navigation data to bake for a 3D water volume.

### 3. Instance Task Memory
*   **Decision:** `UBTT_SwimToward` stores its per-fish state with `GetInstanceMemorySize()` and `CastInstanceNodeMemory<FSwimTaskMemory>`.
*   **Rationale:** no heap allocation per tick, and every fish running the same Behavior Tree has its own isolated state.

### 4. Subsystems for Game Rules
*   **Decision:** the simulation, the tutorial and the progression are subsystems.
*   **Rationale:** nothing to place in a level, a lifetime tied to the world or the game instance, and entity classes that stay free of rule code. The main menu reuses the same ecosystem in "ambient" mode just by changing its config and switches.

### 5. Fixed-Step Simulation
*   **Decision:** the ecosystem advances in fixed steps of `SimTick` seconds through an accumulator.
*   **Rationale:** the same rules and results at any frame rate, and a cost that does not grow with the frame rate.

### 6. Native Event Bus
*   **Decision:** `FGameplayEvents` and `FInteractableEvents` are global native multicast delegates.
*   **Rationale:** the tutorial and the info panel observe the player and the entities without referencing their classes. A broadcast with no listener costs almost nothing, and listeners subscribe only while they need to.

### 7. Data-Driven Content
*   **Decision:** levels, level rules, the tutorial, the menu background, the spawnable entities and the species settings are all data assets or data tables.
*   **Rationale:** balancing and content changes need no recompilation, and adding a level or a spawnable entity needs no code.

### 8. Menu Built in C++
*   **Decision:** the menu and tutorial widget trees are built in C++, with an optional theme data asset and optional WBP child classes.
*   **Rationale:** the menu works with no Blueprint asset, all its visual values live in one theme, and its animations run on a lightweight tween subsystem instead of widget ticks.

---

## Known Limitations

*   **Audio:** the sounds are placeholders (`SourceArt/Audio`, imported by `SourceArt/_Scripts/ue_import_sounds.py`). A Blueprint widget missing from `ClickSoundWidgetClasses` has silent buttons; a C++ widget added there would click twice.
*   **Level loading:** `OpenLevel` loads the map synchronously. The loading screen stays animated because `MoviePlayer` draws it on its own thread; a truly asynchronous load would need seamless travel with a transition map.
*   **Content:** levels 2 and 3 are catalogue cards only. `APredatorFish` is empty. The `IsFleeing` blackboard key and `EFoodPreferences` are not used yet.
*   **Hunger in Blueprint:** hunger decay and starvation death live in `BP_Fish`, while the rest of the fish logic is in C++.
*   **Unused placeholder:** `SM_Fish_ConvictTang` and `M_Fish` are no longer referenced and could be removed.
*   **Tests:** there are no automated tests yet.

---
---

# 2. AI Statement of Intent

## AI Statement of Intent

**Project:** FIH2 Sandbox Prototype  
**Author / Developer:** William Pinel, GTECH MSc1  
**Target Environment:** Unreal Engine 5.8

### Introduction & Context
Throughout the development of the **FIH2** sandbox prototype, artificial intelligence tools were strategically incorporated into the engineering workflow. This statement formally details the specific tools utilized, the exact areas of application, the engineering rationale, the methodologies employed, the tangible benefits realized, and the architectural limitations encountered during development.

**Timeline.** From September to late November 2026 the core systems (mouse dragging, Chaos destruction, kelp, simulation, tutorial, menu) were written by the developer, with Gemini as a technical advisor and Claude as a design and ecology advisor. From 8 December 2026 Claude was also used directly on the code: 51 of the repository's 92 commits carry a `Co-Authored-By: Claude` line, delivered through 5 pull requests that the developer reviewed and merged.

---

### 1. The Tools Used

*   **Google Gemini (Advanced):** Utilized for deep analysis of Unreal Engine engine-level source patterns, component lifecycle workflows, and documentation synthesis, also used for the generation of this documentation reviewed by user.
*   **Anthropic Claude (Claude projects and Claude Code):** Used as a coding assistant and project assistant for the later features (inventory, free mode, visual feedback, camera fixes), for keeping this documentation up to date, and for preparing commits and pull requests that were previewed and approved by the developer before being pushed. Commits made with its help carry a `Co-Authored-By: Claude` line.
    *   The Claude project was set up as a small virtual team of seven roles: game designer, marine biologist, simulation engineer, tech lead, art director, QA tester and producer. Each role answers in its own field, disagreements are settled by fixed priorities (V1 scope first, then feasibility, readability, ecological accuracy), and every decision, assumption and open question is numbered (D-xx, H-xx, Q-xx). The developer makes every final decision.
*   **Nano Banana (Google's Gemini image model):** Used to generate the low poly reference sheets of the 3D models (fucus, vesicle, seabream, egg, stones), from prompts written with Claude (`art/prompts-fiches-modeles-3d.md` in the project files).
*   **Blender MCP (Model Context Protocol), as seen in class:** An MCP server that connects Claude to a running Blender instance. Claude can inspect the scene, create and edit objects and run Python inside Blender, so a model is built from a conversation instead of by hand.
*   **Unreal Engine MCP (EngineWire plugin):** The same protocol connected to the Unreal editor, enabled on 10 November 2026 (`bEnableNativeMCP=True` in `Config/DefaultGame.ini`). Used to run the editor Python import scripts and to edit Blueprints and data assets.

---

### 2. Where AI Was Used in the Project
AI assistance was targeted at technical, algorithmic, ecological and art production problem spaces:
*   **Controller Interaction Architecture:** Drafting the mouse deprojection and `UPhysicsHandleComponent` integration within `AMouseController`.
*   **Physics Proxy Pattern Conception:** Resolving attachment incompatibilities between Unreal Engine's Chaos `GeometryCollectionComponent` and `UPhysicsHandleComponent` inside `AFood` via a dedicated `UBoxComponent` physics proxy.
*   **AI Navigation & Vector Math:** Formulating the 3D whisker raycast sensor array and spherical rotation interpolation logic implemented in `UFishSteeringMovement::CalculateAvoidance`.
*   **Behavior Tree Task Scaffolding:** Generating the boilerplate structure for `UBTTaskNode` instance memory (`FSwimTaskMemory`) and latent execution overrides (`ExecuteTask`, `TickTask`) in `UBTT_SwimToward`.
*   **3D Model Generation with the Blender MCP:** All the V1 low poly models (fucus A, B, C and young, vesicle, zebra seabream and its fry, egg, five stones, sand grains, outer seabed) were produced through the Blender MCP. Instead of asking a text-to-3D generator for a finished mesh, Claude wrote `SourceArt/_Scripts/fih2_meshgen.py`, a procedural generator, ran it in Blender through the MCP, checked the result (triangle count, manifold surfaces, pivots, sockets) and adjusted the parameters. The inputs were the art direction decisions (temperate biome, *Fucus vesiculosus*, *Diplodus cervinus*) and the reference sheets in the project's art prompts.
*   **User Interface (entirely written with Claude):** the whole UI was written with Claude: the main menu and its screens (`UMainMenuRootWidget`, level select, settings, confirmation dialog), the theme and tween subsystem, the pause menu, the tutorial panel, the inventory panel and the HUD feedback. The developer supervised every step and already knew the underlying concepts (UMG widgets, screen stacks, input modes, save settings), so the AI was used to write faster, not to learn them. Everything else in the project was co-developed: the developer wrote, directed or corrected the code alongside the AI.
*   **Ecosystem Model and Formulas:** The simulation formulas (pollution, oxygen, asphyxia, reproduction, global gauge) were proposed by the marine biologist and simulation engineer roles of the Claude team, based on the real behaviour of the species, with each value marked as established, probable or invented for gameplay. The developer chose the values, and every one of them stays editable in `ULevelConfig`.
*   **Art Direction and Species Choice:** The temperate biome, the zebra seabream (*Diplodus cervinus*) and the bladder wrack (*Fucus vesiculosus*, whose air bladders become the fish's food) came out of discussions with the art director and biologist roles, then were validated by the developer.
*   **Production and Bug Fixing:** Turning the backlog into user stories (Notion), keeping the V1 / V2 scope, and fixing in batches the bugs the developer found while playing and logged with a BUG status in Notion (pull request #4).
*   **Unreal Import Pipeline:** Writing the editor Python scripts that build the World Position Offset materials and import the FBX files with the right scale, materials and collisions (`ue_build_materials.py`, `ue_import_meshes.py`, `ue_build_ambient.py`).

---

### 3. Why It Was Used
Developing an interactive 3D sandbox in modern Unreal Engine involves navigating extensive C++ API surfaces, complex reflection requirements, and specialized physics subsystems. AI was adopted to:
*   Accelerate the prototyping cycle by minimizing time spent searching through thousands of engine header declarations.
*   Rapidly overcome subtle syntax and linking hurdles inherent to Unreal's Enhanced Input, Behavior Tree, and Chaos Physics modules.
*   Explore alternative design patterns for 3D navigation where standard engine 2D navigation meshes were fundamentally inapplicable.
*   Understand issue with my code and how to fix it.
*   Produce consistent 3D assets quickly without a dedicated 3D artist. The first plan was image-to-3D: feed the Nano Banana reference sheets to a generator (Meshy, Tripo or Hyper3D Rodin, which the Blender MCP can call), then clean the result in Blender. Those generators were not enabled, so the models were scripted through the Blender MCP instead. This turned out to be a better fit: a script gives control over things the game relies on, such as clean edge loops for the swimming animation, vertex colour masks for the material animations, a shared palette texture, triangle budgets, pivots and sockets.

---

### 4. How It Was Used
AI was treated as an on-demand technical pair programmer and architectural advisor. Typical usage patterns included:
*   **Interactive Architecture Brainstorming:** Presenting engine requirements (e.g., "How to drag non-static actors in 3D using mouse cursor deprojection without losing physics collision?") to evaluate candidate solutions.
*   **Targeted Refactoring:** Providing initial C++ function implementations to optimize vector math or eliminate potential null-pointer dereferences in line trace routines.
*   **Compiler & Linker Error Diagnostics:** Submitting verbose Unreal Build Tool (UBT) linker errors (such as missing module dependencies like `GeometryCollectionEngine` or `AIModule`) to rapidly identify missing `Build.cs` inclusions.
*   **Conversational 3D Modelling Loop (Blender MCP):** describe the asset and its constraints, let Claude generate or change the script, run it in Blender through the MCP, look at the render and the statistics, then ask for corrections (for example a solid stem to carry the vesicles, or a fry modelled at the same nominal length as the adult so the switch does not jump in size). Every value stays in the script, so any asset can be rebuilt with one call.
*   **Rules Imposed on the AI:** a local instruction file (kept out of the repository) and the Claude project settings fix the rules: a preview of the files and of the commit message, then an explicit "OK" from the developer before any commit; one logical change per commit, in Conventional Commits format, citing the decisions (D-xx) it applies; no commit on `main`, only branches and pull requests; data-driven code with named parameters (for example `CAMERA_SOL_MARGE` in `AFIH2PlayerCameraManager`) and no magic numbers; old and new values written in the commit body whenever a balance setting changes.
*   **Playtest Loop:** the developer played each build, reported problems with screenshots and Notion tickets, and the fixes went back through the same preview and approval steps.

---

### 5. Benefits Obtained
*   **Substantial Time Savings:** The developer estimates that the AI tools saved at least one full week of working hours over the project, mostly on engine API lookup, boilerplate, 3D modelling and documentation.
*   **Robust Architectural Design:** Facilitated the clean separation of concerns through Unreal Interfaces (`IInteractable`, `IBreakable`, `IEatable`), keeping codebase coupling low.
*   **Optimized Algorithmic Solutions:** Produced clean, readable vector avoidance math in `FishSteeringMovement` that ran efficiently without requiring external plugins.
*   **Reproducible Art Assets:** the 3D models come from one versioned script, so a shape, a size or a colour can be changed and every mesh re-exported in minutes, with the same conventions for all of them.

---

### 6. Limitations Encountered
While highly beneficial, AI assistance presented several notable limitations:
*   **Contextual Blindness to Chaos Destruction:** The AI initially recommended directly grabbing a `UGeometryCollectionComponent` with `UPhysicsHandleComponent`, which is unsupported out-of-the-box in Chaos; manual human analysis was required to diagnose the root issue and devise the `PhysicsProxy` surrogate pattern.
*   **Visual Judgement in 3D:** through the Blender MCP the AI only sees screenshots and numbers. Proportions, silhouettes and how a model reads in the game had to be checked by the developer in Blender and in Unreal, and several iterations were needed (fucus fronds, vesicle placement, fish fins).
*   **Procedural Style Limits:** scripted low poly modelling suits seaweed, stones and simple fish, but would be slow for organic shapes with fine detail or for skeletal animation; those stay for a later version.
*   **Engine Specifics:** scale between Blender and Unreal, collision of thin meshes and the behaviour of geometry collections still needed in-editor testing and manual fixes.
*   **No View of the Running Game:** the AI cannot play the game or watch it run in the editor, and it does not compile the project itself. Compilation, play-in-editor tests and visual checks were done locally by the developer, and screenshots from those tests were often needed to locate a problem.
*   **Unreal Build Pitfalls:** some AI-written code broke the unity build (two helper functions with the same name in anonymous namespaces of different `.cpp` files), and Live Coding cannot handle new `UCLASS` or `USTRUCT` types, so a full editor rebuild was needed.
*   **Context Lost Between Sessions:** each AI session starts without the previous one's context. A local instruction file and a project memory (decisions, conventions, paths) had to be kept up to date so that the rules and choices were not forgotten.
*   **Invented Data Risk:** ecological figures from an AI can sound precise without being sourced. Each value was therefore labelled with a certainty level, and the values invented for gameplay are kept separate from established facts.


---

### Mandatory Closing Declaration
I hereby declare that all AI-assisted code, architectural concepts, and technical implementations in this project have been comprehensively reviewed, manually verified, debugged, and tested within the Unreal Engine 5.8 environment. No AI-generated code was incorporated blindly or without deep inspection. Every system, component, and design choice remains thoroughly understood, validated for runtime stability and performance, and fully explainable by the developer.

Signed: William Pinel

