# Frontier1755 — Living Build Progress Tracker

## Build & Verification Status
- **Last Verified macOS Editor Build (`Frontier1755Editor Mac Development`, UE 5.8.4 / Apple Clang 21.1.6):** `PASS` (`Result: Succeeded`, `0 errors, 0 warnings`)
- **Last Verified macOS Standalone Game Build (`Frontier1755 Mac Development`, `WITH_EDITOR=0` + Xcode PostBuildSync):** `PASS` (`Result: Succeeded`, `0 errors, 0 warnings`)
- **Last Verified Headless Automation Suite (`UnrealEditor-Cmd -NullRHI`):** `PASS` (`18/18 C++ & Map_CombatGym disk read-back tests passed across Milestones 1–4 + HUD/Persistence/Animation/WeaponBPs/GAS+NavMesh, EXIT CODE: 0`)
- **Windows (`Win64` MSVC) Build Status:** `PASS` (`Frontier1755Editor Win64 Development`, UE 5.9 / MSVC 14.44.35230, `Result: Succeeded`, `0 errors`).

---

## Milestone 1: Core C++ Spine, GameplayTags & GAS Attributes — `COMPLETE`

### Completed Files
- [x] `Source/Frontier1755/Frontier1755.Build.cs` (13 required public modules + `ModuleDirectory` include path)
- [x] `Frontier1755.uproject` (`ModelContextProtocol`, `AllToolsets`, `GameplayAbilities`, `MotionWarping`)
- [x] `Config/DefaultEngine.ini` (`Trace_WeaponMelee`, `Trace_Ballistics`, `Trace_VaultCheck`, `Obj_FoliageStealth`, collision profile overrides, `PM_Flesh`..`PM_MudEarth` surface types, `GameMapsSettings`)
- [x] `Source/Frontier1755/Core/FrontierGameplayTags.h` & `.cpp`
- [x] `Source/Frontier1755/Combat/FrontierCombatTypes.h`
- [x] `Source/Frontier1755/GAS/FrontierAttributeSet.h` & `.cpp`
- [x] `Source/Frontier1755/GAS/FrontierAbilitySystemComponent.h` & `.cpp`
- [x] `Source/Frontier1755/Combat/FrontierWeaponDataAsset.h` & `.cpp`
- [x] `Source/Frontier1755/Combat/FrontierWeaponActor.h` & `.cpp`
- [x] `Source/Frontier1755/Combat/FrontierEquipmentComponent.h` & `.cpp`

### Verification Checks
- [x] macOS `Build.sh` compile check passed (`0 errors, 0 warnings`).
- [x] `Frontier1755.Milestone1.EquipmentReloadStagePersistence`: **PASS** — equipping `Slot1` at `CurrentReloadStage = 1`, swapping to `Slot3`, and swapping back to `Slot1` preserves `CurrentReloadStage == 1`.
- [x] `Frontier1755.Milestone1.AttributeSetClampingAndMetaDamage`: **PASS**.

---

## Milestone 2: Character Locomotion, Camera & Input Buffer — `COMPLETE`

### Completed C++ Files
- [x] `Source/Frontier1755/GAS/FrontierGameplayAbility.h` & `.cpp`
- [x] `Source/Frontier1755/Character/FrontierCharacterBase.h` & `.cpp`
- [x] `Source/Frontier1755/Character/FrontierPlayerCharacter.h` & `.cpp`
- [x] `Source/Frontier1755/Character/FrontierMovementComponent.h` & `.cpp`
- [x] `Source/Frontier1755/Character/FrontierInputBufferComponent.h` & `.cpp`
- [x] `Source/Frontier1755/GAS/Abilities/GA_Vault.h` & `.cpp`
- [x] `Source/Frontier1755/GAS/Abilities/GA_Dodge.h` & `.cpp`

### Completed Editor Assets & Level (`Content/Frontier1755/`)
- [x] `Content/Frontier1755/Input/IMC_Default.uasset` (39 keyboard/mouse + gamepad mappings using UE 5.8 `DefaultKeyMappings` with `SwizzleAxis`/`Negate`/`DeadZone` modifiers)
- [x] `Content/Frontier1755/Input/IA_Move.uasset`, `IA_Look.uasset`, `IA_Sprint.uasset`, `IA_JumpVault.uasset`, `IA_Crouch.uasset`, `IA_Dodge.uasset`, `IA_Aim.uasset`, `IA_PrimaryAction.uasset`, `IA_HeavyAttack.uasset`, `IA_ParryBlock.uasset`, `IA_Reload.uasset`, `IA_Slot1.uasset`..`IA_Slot4.uasset`, `IA_SoftLock.uasset`
- [x] `Content/Frontier1755/Blueprints/Characters/BP_PlayerCharacter.uasset` (inherits `AFrontierPlayerCharacter`, CDO wired to `IMC_Default` + all 16 `IA_*` actions, greybox body + facing visor components attached)
- [x] `Content/Frontier1755/Blueprints/BP_FrontierGameMode.uasset` (`DefaultPawnClass = BP_PlayerCharacter_C`)
- [x] `Content/Frontier1755/Maps/Map_CombatGym.umap` (`Sun_DirectionalLight`, `Ambient_SkyLight`, `CombatGym_SkyAtmosphere`, `CombatGym_HeightFog`, `200m x 200m` `Floor_CombatGym`, `PlayerStart_CombatGym`, and `VaultLog_60cm`, `VaultLog_90cm`, `VaultLog_120cm`; `DefaultGameMode = BP_FrontierGameMode_C`)

### Verification Checks
- [x] `Frontier1755.Milestone2.AimCameraAndStrafeInterpolation`: **PASS** (`135 cm` SpringArm, `62°` FOV, 8-way strafe).
- [x] `Frontier1755.Milestone2.JumpVaultDetectionVsOpenGround`: **PASS**.
- [x] `Frontier1755.Milestone2.InputBufferDodgeOnRecoveryFrame1`: **PASS**.
- [x] Disk read-back verification on `Map_CombatGym.umap`: **PASS** — `UGA_Vault::EvaluateVaultObstacle` returned `can_vault: true` for all 3 vaulting logs (`60 cm`, `90 cm`, `120 cm`), `BP_PlayerCharacter` has all 17 input references bound, and `BP_FrontierGameMode` spawns `BP_PlayerCharacter`.

---

## Milestone 3: Staged Reloads, Ballistics, Melee & Parry Combat — `COMPLETE`

### Completed C++ Files
- [x] `Source/Frontier1755/Animation/Notifies/AnimNotify_ReloadCheckpoint.h` & `.cpp`
- [x] `Source/Frontier1755/Animation/Notifies/AnimNotifyState_ParryWindow.h` & `.cpp`
- [x] `Source/Frontier1755/Animation/Notifies/AnimNotifyState_MeleeHitTrace.h` & `.cpp`
- [x] `Source/Frontier1755/Animation/Notifies/AnimNotifyState_ComboWindow.h` & `.cpp`
- [x] `Source/Frontier1755/Combat/FrontierSmokeVolume.h` & `.cpp` (`AFrontierSmokeVolume` 350 cm black-powder cloud + `Status.ObscuredBySmoke` & `IsSightlineObscuredBySmoke`)
- [x] `Source/Frontier1755/Combat/FrontierBallisticsComponent.h` & `.cpp` (misfire/dampness roll, `AimSwayMult` cone spread, `ECC_Trace_Ballistics` brush penetration, falloff & headshot multiplier, 350 cm smoke spawn)
- [x] `Source/Frontier1755/GAS/Abilities/GA_FireRanged.h` & `.cpp`
- [x] `Source/Frontier1755/GAS/Abilities/GA_ReloadStaged.h` & `.cpp`
- [x] `Source/Frontier1755/GAS/Abilities/GA_MeleePrimary.h` & `.cpp`
- [x] `Source/Frontier1755/GAS/Abilities/GA_MeleeHeavy.h` & `.cpp`
- [x] `Source/Frontier1755/GAS/Abilities/GA_ParryBlock.h` & `.cpp`
- [x] `Source/Frontier1755/GAS/Abilities/GA_QuickSwap.h` & `.cpp`
- [x] `Source/Frontier1755/GAS/Abilities/GA_IaijutsuDraw.h` & `.cpp`

### Newly Exposed `UPROPERTY` Hooks & Architectural Notes
- `AFrontierCharacterBase`: Added default `BallisticsComponent` (`UFrontierBallisticsComponent`), `bGrantDefaultCombatAbilities` (auto-grants all 7 Milestone 3 combat abilities on authority init), and `FallbackCombatHitbox` (`ECC_PhysicsBody` torso capsule active only when `GetMesh()` has no `USkeletalMesh` assigned so greybox characters block `Trace_WeaponMelee` and `Trace_Ballistics` while `ECC_Pawn` capsule continues ignoring both channels).
- `AFrontierPlayerCharacter`: Exposed optional `IA_QuickSwap` `UInputAction` hook and wired direct slot switches (`IA_Slot1`..`IA_Slot4`) to cancel active `State.Combat.Reloading` / `State.Combat.Aiming` cleanly while preserving per-slot reload checkpoints.
- `UFrontierAbilitySystemComponent` & `UFrontierGameplayAbility`: Added `AbilitySpecInputPressed` / `AbilitySpecInputReleased` forwarding (`OnInputTagPressed` / `OnInputTagReleased`) for held abilities (`GA_ParryBlock`, `GA_IaijutsuDraw`) and `CancelFrontierAbilitiesMatchingStateTags` so `CancelAbilitiesWithTag` cancels active abilities owning or currently inside transient combat phases (`State.Combat.Reloading`, `State.Combat.Recovery`).

### Verification Checks
- [x] macOS `Build.sh` compile check passed for both `Frontier1755Editor` and standalone `Frontier1755` (`0 errors, 0 warnings`).
- [x] `Frontier1755.Milestone3.FireLongRifleSpawnsSmokeAndDischarges`: **PASS** — firing `DA_Wep_LongRifle` spawns `AFrontierSmokeVolume` (`350 cm` radius), obscures sightline, penetrates `FoliageStealth`, and resets `CurrentReloadStage == 0`.
- [x] `Frontier1755.Milestone3.StagedReloadQuickSwapTomahawkAndResumeStage3`: **PASS** — starting reload from stage 0, hitting checkpoint 2, activating `GA_QuickSwap` to `Tomahawk`, swinging, swapping back, and pressing `Reload` resumes montage at `Reload_Stage3`.
- [x] `Frontier1755.Milestone3.ParryDeflectionZeroDefenderDamage45AttackerPosture`: **PASS** — triggering `GA_ParryBlock` within `0.22s` (`0.15s`) of an incoming melee trace deals `0` Health/Stamina/Posture damage to defender and `45.0` Posture damage to attacker, then transitions to sustained `State.Combat.Blocking` until input release.
- [x] `Frontier1755.Milestone3.IaijutsuDrawFromSheathedAndHeavyCleave`: **PASS** — holding `Input.Action.Heavy` while `State.Weapon.Sheathed` charges and executes `GA_IaijutsuDraw` (`32` Stamina, `State.Weapon.Sheathed` -> `State.Weapon.Drawn`, `1.85x` damage); pressing `Input.Action.Heavy` while drawn executes `GA_MeleeHeavy` (`28` Stamina, `1.60x` damage).

---

## Milestone 4: Progression, Backgrounds & Combat Gym (`Map_CombatGym`) — `COMPLETE`

### Completed C++ Files
- [x] `Source/Frontier1755/Progression/FrontierTechniqueDataAsset.h` & `.cpp`
- [x] `Source/Frontier1755/Progression/FrontierBackgroundDataAsset.h` & `.cpp`
- [x] `Source/Frontier1755/Progression/FrontierMasteryComponent.h` & `.cpp`
- [x] `Source/Frontier1755/Progression/FrontierCampfireActor.h` & `.cpp` (`AFrontierCampfireActor` + `AFrontierCreekWaterActor`)
- [x] `Source/Frontier1755/AI/FrontierCombatDirectorSubsystem.h` & `.cpp`
- [x] `Source/Frontier1755/AI/FrontierAIController.h` & `.cpp`
- [x] `Source/Frontier1755/AI/FrontierAICharacter.h` & `.cpp`

### Completed Editor DataAssets, Physical Materials, AI Blueprints & Level (`Content/Frontier1755/`)
- [x] **5 Physical Materials (`Content/Frontier1755/Physics/`):** `PM_Flesh`, `PM_SteelBlade`, `PM_WoodStock`, `PM_Stone`, `PM_MudEarth`
- [x] **7 Weapon DataAssets (`Content/Frontier1755/Data/Weapons/`):** `DA_Wep_LongRifle`, `DA_Wep_BrownBess`, `DA_Wep_AshLongbow`, `DA_Wep_FlintlockPistol`, `DA_Wep_Katana`, `DA_Wep_OfficerSaber`, `DA_Wep_Tomahawk`
- [x] **4 Technique DataAssets (`Content/Frontier1755/Data/Techniques/`):** `DA_Tech_IaijutsuDraw`, `DA_Tech_RunningLoad`, `DA_Tech_BayonetHook`, `DA_Tech_OffHandPistolShot`
- [x] **5 Background DataAssets (`Content/Frontier1755/Data/Backgrounds/`):** `DA_BG_FrontierLonghunter`, `DA_BG_ExiledRonin`, `DA_BG_RedcoatDeserter`, `DA_BG_WoodlandScout`, `DA_BG_FrenchVoyageur`
- [x] **AI Character Blueprints (`Content/Frontier1755/Blueprints/Characters/`):** `BP_AI_BritishRegular` (Brown Bess + Officer Saber) and `BP_AI_WoodlandSkirmisher` (Long Rifle + Tomahawk), plus `BP_PlayerCharacter` wired to `DA_BG_FrontierLonghunter` default background
- [x] **Populated `Content/Frontier1755/Maps/Map_CombatGym.umap`:** `200m x 200m` clearing containing `Creek_ShallowWater`, `VaultLog_60cm`/`90cm`/`120cm`, 3 `FoliageStealth` fern brush volumes (`FernStealth_Patch_West`, `FernStealth_Patch_East`, `FernStealth_Patch_CreekBank`), 1 interactive `Campfire_CombatGym` (`AFrontierCampfireActor` wired to all 5 `DA_BG_*` presets), 2 `BP_AI_BritishRegular` (`AI_BritishRegular_01`, `AI_BritishRegular_02`), and 1 `BP_AI_WoodlandSkirmisher` (`AI_WoodlandSkirmisher_01`)

### Newly Exposed `UPROPERTY` Hooks & Architectural Notes
- `AFrontierCharacterBase`: Added default `MasteryComponent` (`UFrontierMasteryComponent`).
- `AFrontierPlayerCharacter`: Added `IA_Interact` `UInputAction` hook and `TryInteractWithNearbyCampfire(bool bCycleNextBackground)`.
- `UFrontierEquipmentComponent`: Added `ClearAllSlots()` for clean loadout replacement during Campfire `DA_BG_*` hot-swaps.
- `AFrontierSmokeVolume`: Added `RefreshObscuredActorsInRadius()` so firing inside a `350 cm` black-powder cloud immediately applies `Status.ObscuredBySmoke` to overlapping pawns.

### Verification Checks
- [x] macOS `Build.sh` compile check passed for both `Frontier1755Editor` and standalone `Frontier1755` (`0 errors, 0 warnings`).
- [x] `Frontier1755.Milestone4.RifleSmokeVolumeBreaksAISightline`: **PASS** — firing a rifle spawns `AFrontierSmokeVolume`, grants `Status.ObscuredBySmoke`, and breaks `AFrontierAIController` sightline (`SightObscuredSearching`).
- [x] `Frontier1755.Milestone4.CampfireResetsPowderDampnessAndHotSwaps5Backgrounds`: **PASS** — interacting with `AFrontierCampfireActor` resets `PowderDampness == 0.0f` (`Status.Powder.Damp` cleared) and hot-swaps loadouts, mastery skills, and innate `Tech.*` tags across all 5 `DA_BG_*` presets.
- [x] `Frontier1755.Milestone4.CombatDirectorSingleMeleeTokenAndFlankPerimeter`: **PASS** — `UFrontierCombatDirectorSubsystem` limits simultaneous melee rushers strictly to `1` active attacker token while flanking AI hold distributed `420 cm` perimeter positions, automatically promoting 1 flanker if the active rusher is posture-broken.
- [x] `Frontier1755.Milestone4.CombatGymDiskAssetsAndLevelReadBack`: **PASS** — verified all 7 `DA_Wep_*`, all 5 `DA_BG_*`, `BP_AI_BritishRegular`, `BP_AI_WoodlandSkirmisher`, and `Map_CombatGym` actors from disk.

---

## Vertical Slice Playability Polish (`Map_CombatGym` HUD & Input Wiring) — `COMPLETE`

### Completed C++ & Editor Assets
- [x] `Source/Frontier1755/Core/FrontierHUD.h` & `.cpp` (`AFrontierHUD` + `FFrontierHUDStatusSnapshot`: Health/Posture/Stamina bars, 4-stage reload checkpoint pips, Powder Dampness & Gunsmoke stealth badges, active Background & Mastery multipliers, dynamic ballistic spread reticle, and `[E]` Campfire interaction prompt)
- [x] `Source/Frontier1755/Character/FrontierPlayerCharacter.cpp` (pressing `R` with a non-reloading melee weapon toggles `SheatheActiveWeapon()` / `DrawActiveWeapon()` to enter `State.Weapon.Sheathed` for `GA_IaijutsuDraw`)
- [x] `Content/Frontier1755/Input/IA_Interact.uasset` & `Content/Frontier1755/Input/IA_QuickSwap.uasset` (added to `IMC_Default.uasset` on `E` / `Q` + Gamepad buttons, with all `IA_Move` / `IA_Look` `InputModifier` subobjects outered directly to `IMC_Default` passing `AssetCheck` with `0` errors)
- [x] `Content/Frontier1755/Blueprints/Characters/BP_PlayerCharacter.uasset` (`IA_Interact` and `IA_QuickSwap` bound on CDO)
- [x] `Content/Frontier1755/Blueprints/BP_FrontierGameMode.uasset` (`HUDClass = AFrontierHUD`)
- [x] `Frontier1755.VerticalSlice.HUDStatusAndInteractInputWiring`: **PASS** (`14/14` total automation tests passing)

---

## Architecture Parity Item 1: Core Persistence & Game Flow (`Core/`) — `COMPLETE`

### Completed C++ & Config Files
- [x] `Source/Frontier1755/Core/FrontierSaveGame.h` & `.cpp` (`UFrontierSaveGame` + `FFrontierSavedWeaponSlot` — excludes transient damage meta-attributes)
- [x] `Source/Frontier1755/Core/FrontierGameInstance.h` & `.cpp` (`UFrontierGameInstance` cross-platform `SaveCharacterProgressToSlot` / `LoadCharacterProgressFromSlot`)
- [x] `Source/Frontier1755/Core/FrontierGameMode.h` & `.cpp` (`AFrontierGameMode` C++ base class; `BP_FrontierGameMode` reparented onto `AFrontierGameMode`)
- [x] `Config/DefaultEngine.ini` (`GameInstanceClass=/Script/Frontier1755.FrontierGameInstance`) & `Config/DefaultGame.ini` (`GameplayCueNotifyPaths=/Game/Frontier1755/GAS`)
- [x] `Frontier1755.Core.SaveLoadRoundTripAndGameModeParity`: **PASS** (`15/15` total automation tests passing)

---

## Architecture Parity Item 2: Native Animation Bridge (`Animation/`) — `COMPLETE`

### Completed C++ Files
- [x] `Source/Frontier1755/Animation/FrontierAnimInstance.h` & `.cpp` (`UFrontierAnimInstance`: game-thread caching of `GroundSpeed`, signed `StrafeDirectionDegrees` `[-180, +180]`, `AimPitchDegrees`/`AimYawDegrees`, weapon category/slot/reload-stage overlay variables, and all GAS locomotion & combat state flags)
- [x] `Frontier1755.Animation.FrontierAnimInstanceStateSync`: **PASS** (`16/16` total automation tests passing)

---

## Architecture Parity Item 3: Visible Greybox Weapon Blueprints (`Blueprints/Weapons/`) — `COMPLETE`

### Completed C++ & Editor Assets
- [x] `Source/Frontier1755/Combat/FrontierWeaponActor.h` & `.cpp` (`ResolveGreyboxSocketRelativeTransform` maps `"hand_r"`, `"hand_l"`, `"spine_rifle"`, `"spine_bow"`, `"pelvis_l"`, and `"pelvis_r"` to distinct hand, diagonal back-sling, left-hip scabbard, and right-belt offsets when a character lacks an imported `USkeletalMesh`, while preserving exact named socket attachment whenever a skeleton socket exists)
- [x] `Source/Frontier1755/Combat/FrontierEquipmentComponent.cpp` (`ResolveOwnerAttachComponent` falls back to upright `RootComponent` when `GetMesh()->GetSkeletalMeshAsset() == nullptr`)
- [x] **7 Greybox Weapon Blueprints (`Content/Frontier1755/Blueprints/Weapons/`):** `BP_Weapon_LongRifle`, `BP_Weapon_BrownBess` (with offset socket bayonet), `BP_Weapon_AshLongbow`, `BP_Weapon_FlintlockPistol`, `BP_Weapon_Katana`, `BP_Weapon_OfficerSaber`, and `BP_Weapon_Tomahawk` — each with multi-part `/Engine/BasicShapes/` 3D silhouettes (`NoCollision`) and wired as `WeaponActorClass` across all 7 `DA_Wep_*` DataAssets
- [x] `Frontier1755.Weapons.GreyboxWeaponBlueprintsAndAttachmentParity`: **PASS** (`17/17` total automation tests passing)

---

## Architecture Parity Item 4: Canonical GAS Blueprints (`GAS/`) & `Map_CombatGym` NavMesh — `COMPLETE`

### Completed C++, Config & Editor Assets
- [x] `Source/Frontier1755/Core/FrontierGameplayTags.h` & `.cpp` (`FrontierGameplayTags::Data_Magnitude` for `SetByCaller` `GE_*` magnitudes)
- [x] `Source/Frontier1755/Character/FrontierCharacterBase.cpp` (`HasStartupAbilitySubclass` `IsChildOf` check so `BP_GA_*` entries in `StartupAbilities` supersede rather than duplicate default native `UGA_*` abilities)
- [x] `Source/Frontier1755/Combat/FrontierBallisticsComponent.h` & `.cpp` (`StaminaCostEffectClass` + automatic `SetByCaller` `Data.Magnitude` routing through `GE_DamageHealth`, `GE_DamagePosture`, and `GE_StaminaCost`)
- [x] `Source/Frontier1755/GAS/FrontierAbilitySystemComponent.h` & `.cpp` (`ConfigureInstantSetByCallerEffectCDO`, `ConfigureTagGrantingEffectCDO`, and `#if WITH_EDITOR` `ConfigureVolumeBoxBrush` with `Target.bBuildEditor` `UnrealEd` private dependency in `Frontier1755.Build.cs`)
- [x] **6 Canonical GameplayEffect Blueprints (`Content/Frontier1755/GAS/Effects/`):** `GE_DamageHealth`, `GE_DamagePosture`, `GE_StaminaCost` (`Instant` `SetByCaller` `Data.Magnitude`), `GE_WetPowder` (`Infinite` -> `Status.Powder.Damp`), `GE_PostureBroken` (`1.5s` `HasDuration` -> `State.Combat.PostureBroken`), and `GE_StaminaRegenPaused` (`1.1s` `HasDuration` -> `Status.Stamina.RegenPaused`)
- [x] **9 Canonical GameplayAbility Blueprints (`Content/Frontier1755/GAS/Abilities/`):** `BP_GA_Vault`, `BP_GA_Dodge`, `BP_GA_FireRanged`, `BP_GA_ReloadStaged`, `BP_GA_MeleePrimary`, `BP_GA_MeleeHeavy`, `BP_GA_ParryBlock`, `BP_GA_QuickSwap`, and `BP_GA_IaijutsuDraw` — all wired into `StartupAbilities` (alongside `GE_*` bindings on `AbilitySystemComponent` & `BallisticsComponent`) across `BP_PlayerCharacter`, `BP_AI_BritishRegular`, and `BP_AI_WoodlandSkirmisher`
- [x] **`Map_CombatGym` Navigation Bounds & Dynamic RecastNavMesh:** `NavMeshBounds_CombatGym` (`ANavMeshBoundsVolume`, `210m x 210m x 16m` box brush covering the full `200m x 200m` clearing) + `[/Script/NavigationSystem.RecastNavMesh] RuntimeGeneration=Dynamic` in `Config/DefaultEngine.ini`
- [x] `Frontier1755.GAS.CanonicalGASBlueprintsAndCombatGymNavMesh`: **PASS** (`18/18` total automation tests passing)

---

## Visual Upgrade Pass: Procedural 3D Sculpted Meshes & Master PBR Materials (`Content/Frontier1755/Art/`) — `COMPLETE`

### Completed Config, Materials, Sculpted Meshes & Level Dressing
- [x] `Frontier1755.uproject`: Enabled Editor-only `GeometryScripting` plugin (`TargetAllowList: ["Editor"]`, zero standalone runtime dependency).
- [x] **Master Procedural PBR Shader & 18 Instances (`Content/Frontier1755/Art/Materials/`):** `M_Frontier_MasterPBR` (3D `GradientALU` UV noise BaseColor/Roughness variation, Metallic, dual-noise tangent-space micro-bump `MP_NORMAL`, noise-modulated `MP_EMISSIVE_COLOR`, compiled under `METAL_SM6` with `0` errors) + 18 `UMaterialInstanceConstant` assets (`MI_PBR_ForestTurf`, `MI_PBR_RipplingWater`, `MI_PBR_GraniteStone`, `MI_PBR_RoughBark`, `MI_PBR_PineFoliage`, `MI_PBR_FernFoliage`, `MI_PBR_WalnutWood`, `MI_PBR_ForgedSteel`, `MI_PBR_TarnishedBrass`, `MI_PBR_Coat_Indigo`, `MI_PBR_Coat_Redcoat`, `MI_PBR_Coat_RangerGreen`, `MI_PBR_Coat_RoninCharcoal`, `MI_PBR_LeatherDark`, `MI_PBR_LeatherBuff`, `MI_PBR_SkinTone`, `MI_PBR_GlowingEmbers`, `MI_PBR_Gunsmoke`).
- [x] **27 Procedural Sculpted Static Meshes (`Content/Frontier1755/Art/Meshes/`):**
  - **Characters & 1755 Headgear (8):** `SM_Char_Longhunter`, `SM_Hat_Tricorn`, `SM_Char_BritishRegular`, `SM_Hat_RedcoatMitre`, `SM_Char_WoodlandSkirmisher`, `SM_Hat_RangerHood`, `SM_Char_ExiledRonin`, `SM_Hat_RoninKasa` — wired onto `BP_PlayerCharacter`, `BP_AI_BritishRegular`, and `BP_AI_WoodlandSkirmisher` (with legacy Milestone 2 material overrides and visor box removed).
  - **Weapons (14 paired multi-material meshes):** Sculpted `Stock`/`Barrel`, `Grip`/`Barrel`, `Stave`/`String`, `Hilt`/`Blade`, and `Haft`/`Head` pairs wired onto all 7 `BP_Weapon_*` Blueprints (`NoCollision`).
  - **Environment (5):** `SM_Env_PineTree`, `SM_Env_Boulder`, `SM_Env_FallenLog`, `SM_Env_FernCluster`, `SM_Env_CampfireHearth` — dressed into `Map_CombatGym.umap` (36 Eastern White Pines, 12 Granite Boulders, 33 Fern Clusters, 3 Fallen Tree Trunks over gameplay `VaultLog_*` collision boxes, stone-ring campfire hearth, and front-3/4 `DirectionalLight` + `SkyLight` bounce).
- [x] **Offscreen Metal GPU Showcase Capture (`Saved/Captures/`):** 5 `1920x1080` PNG stills (`01..05_*_1080p.png`) + `8.0s` `1280x720` `30 FPS` H.264 `.mp4` (`Frontier1755_GameplayShowcase.mp4`).

---

## Visual Upgrade Pass (Option A): CC0 Photoscanned Forest Kit & UE 5.9 Scene Assembly — `COMPLETE`

### Completed Scripts, Assets, C++ Visuals & Level Dressing
- [x] **CC0 Forest Kit & License Manifest (`Scripts/fetch_cc0_forest_kit.py`, `docs/CC0_ASSET_LICENSES.md`):** Downloaded 203 MD5-verified Poly Haven CC0 1.0 files (`2.23 GB`: 14 photoscanned `.fbx` models, 7 2K PBR texture sets with DirectX normals, and `misty_pines_2k.hdr`).
- [x] **Terrain Heightmap & Weightmaps (`Scripts/generate_combatgym_terrain.py`):** Generated 505×505 16-bit `Map_CombatGym_Heightmap.png` + 4 layer weightmaps (`Weight_ForestFloor.png`, `Weight_LeafLitter.png`, `Weight_MudBank.png`, `Weight_CreekBed.png`) in `Content/Frontier1755/Art/Terrain/`.
- [x] **Automated UE 5.9 Import, Shaders & Scene Script (`Scripts/upgrade_frontier_visuals.py`):**
  - Imported all 14 CC0 models as Nanite Static Meshes (`SM_CC0_*`) with `PreserveArea` on foliage, plus 2K PBR texture sets and `T_HDRI_MistyPines`.
  - Built 4 UE5 Master Materials (`M_Frontier_CC0_PropMaster` with `VertexNormalWS.Z` top-moss blending, `M_Frontier_CC0_FoliageMaster` `TwoSidedFoliage`, `M_Frontier_ForestGround_Auto` world-aligned 3-layer forest floor, and `M_Frontier_CreekWater_SLW` `SingleLayerWater`).
  - Imported `SK_Longhunter.fbx` (`SK_Longhunter`) and wired it onto `BP_PlayerCharacter`.
  - Dressed `Map_CombatGym.umap` with dense CC0 spruce/pine canopy, saplings, shrubs, creekside ferns, mossy boulders, fallen logs over `VaultLog_*`, stone-ring campfire + firewood, `SingleLayerWater` creek, back-lit `Sun_DirectionalLight`, Volumetric `ExponentialHeightFog`, and `PostProcess_FrontierCinematic`.
- [x] **Minimalist HUD & Campfire Flicker (`FrontierHUD.h/.cpp`, `FrontierCampfireActor.h/.cpp`):** Restyled `AFrontierHUD` to a clean bottom-left `HP`/`POSTURE`/`STAMINA` panel (with optional `bShowExtendedTelemetry`) and added organic 30 Hz multi-sine firelight flicker to `AFrontierCampfireActor`.
- [x] **Hyperrealistic MetaHuman Characters + Optical Mocap + Foot IK (`Scripts/build_frontier_metahumans.py`, `Scripts/wire_metahumans_and_mocap.py`):**
  - Enabled UE 5.9 `MetaHumanCharacter`, `MetaHumanSDK`, `HairStrands`, `RigLogic`, `IKRig`, `ControlRig`, `AnimationLocomotionLibrary`, and `AnimationWarping` in `Frontier1755.uproject`.
  - Generated & assembled 3 hyperrealistic 1755 MetaHumans locally via UE 5.9's `MetaHumanCharacterEditorSubsystem` (`MH_Longhunter`, `MH_BritishRegular`, `MH_WoodlandSkirmisher`) with 2K baked Virtual Texture skin/pore/normal/subsurface maps, strand/card hair & beard grooms, and weathered buckskin/redcoat/ranger-green PBR cloth materials.
  - Imported all 128 UE 5.9 optical motion-capture animations + `CR_Mannequin_FootIK` into `Content/Characters/Mannequins/` and linked bidirectional `CompatibleSkeletons` with `metahuman_base_skel` so `ABP_Unarmed` (Idle breathing, 8-way Walk/Jog, Jump/Fall/Land, Foot IK) and `ABP_Face` drive all 3 MetaHumans natively.
  - Extended `AFrontierCharacterBase` (`FrontierCharacterBase.h/.cpp`, `HairStrandsCore` in `Frontier1755.Build.cs`) with native modular MetaHuman Face/Outfit/Groom components and updated `AFrontierWeaponActor::AttachToCharacterSocket` for native UE5/MetaHuman `hand_r`, `hand_l`, `spine_03`, and `pelvis` weapon bone attachment.
  - Removed competing `CC0_WoodlandSkyFill` directional light (`ForwardShadingPriority = 1` on `Sun_DirectionalLight`) to eliminate the UE5 on-screen warning banner.
  - Verified via Win64 UE 5.9 compile (`0` errors), 1080p renders (`Saved/Captures/CombatGym_Verify.png` & `Saved/Captures/CombatGym_CharacterCloseUp.png`), and `18/18` headless automation tests (`EXIT CODE: 0`).
- [x] **Precision Scene Rebuild & Visual Verification (`Scripts/build_spruce_trees_obj.py`, `Scripts/rebuild_frontier_scene.py`, `Scripts/capture_combatgym_preview.py`):**
  - Split-imported 12 multi-variant Poly Haven CC0 kits (`combine_meshes = False`, 1:1 scale) into `Content/Frontier1755/Art/CC0/SplitMeshes/` and generated 3 full-skirted conical Eastern spruce trees (`SM_Frontier_Spruce_A/B/C`) mapped to 2K photoscanned `pine_bark` + `fir_tree_01_twig` textures.
  - Rebuilt & compiled Nanite-enabled master materials (`M_Frontier_CC0_FoliageMaster`, `M_Frontier_ForestGround_Auto`, `M_Frontier_Riverbed_Wet`, `M_Frontier_CreekWater_SLW` translucent shallow stream, `M_Frontier_CampfireAsh`, `M_Frontier_CampfireSmoke`).
  - Fixed `BP_PlayerCharacter` so `SK_Longhunter` stands upright at `1.78×` scale (`178 cm`, `yaw = -90°`) using its 4K embroidered buckskin material (`tripo_mat_4afc0669`) with legacy blue coat/hat proxies hidden.
  - Re-composed `Map_CombatGym.umap` along the true `+X` spawn vista (`PlayerStart` → stone-ring campfire with ash, embers & rising smoke → mossy fallen logs → shimmering shallow rocky creek → delicate creekside ferns & mossy boulders → well-spaced conical Eastern spruce forest) with balanced filmic exposure and verified `1920x1080` render (`Saved/Captures/CombatGym_Verify.png`) + `18/18` UE 5.9 automation tests passing (`EXIT CODE: 0`).

---

## Architecture & Vertical Slice Completion Summary (`100% Engineering Parity`)
All 4 vertical-slice milestones in `docs/04_VERTICAL_SLICE_BUILD_PLAN.md`, all 31 C++ header/source pairs, and all 4 Architecture Parity items in `docs/01_SYSTEM_ARCHITECTURE.md` are **`COMPLETE` (`0` engineering items remaining, `18/18` headless automation tests passing)**.

### External / Host-Dependent Follow-Ups
- [x] `git remote origin` configured (`https://github.com/jonmcurry/Frontier1755.git`) and pushed with Git LFS enabled for `.uasset`/`.umap` files.
- [ ] Optional future art polish: swap MetaHuman default garments for dedicated 18th-century fringed buckskin coat/tricorn cloth assets, import optional sculpted Landscape relief (`Content/Frontier1755/Art/Terrain/`), and upgrade campfire smoke cards to animated Niagara flame/smoke emitters.
