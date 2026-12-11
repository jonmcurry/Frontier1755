# Frontier1755 — Living Build Progress Tracker

## Build & Verification Status
- **Last Verified macOS Editor Build (`Frontier1755Editor Mac Development`, UE 5.8.4 / Apple Clang 21.1.6):** `PASS` (`Result: Succeeded`, `0 errors, 0 warnings`)
- **Last Verified macOS Standalone Game Build (`Frontier1755 Mac Development`, `WITH_EDITOR=0` + Xcode PostBuildSync):** `PASS` (`Result: Succeeded`, `0 errors, 0 warnings`)
- **Last Verified Headless Automation Suite (`UnrealEditor-Cmd -NullRHI`):** `PASS` (`13/13 C++ & Map_CombatGym disk read-back tests passed across Milestones 1–4, EXIT CODE: 0`)
- **Windows (`Win64` MSVC) Build Status:** Pending verification on Windows 11 host (strict C++20 IWYU, `EngineIncludeOrderVersion.Unreal5_8`, zero platform headers, non-shadowed identifiers enforced).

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

## Exact Next Task (`docs/04_VERTICAL_SLICE_BUILD_PLAN.md`)
- **All 4 Vertical Slice Milestones (Milestones 1–4) are `COMPLETE` on macOS!**
- **Optional Next Engineering Steps:**
  1. Configure `git remote add origin <REMOTE_URL>` and push `master` (with Git LFS assets).
  2. Run `Win64` MSVC compile & PIE verification on Windows 11 host (`DX12 SM6`).
  3. Author skeletal character/weapon meshes, `UAnimMontage` assets (with `Reload_Stage1..4`, `UAnimNotifyState_MeleeHitTrace`, `UAnimNotifyState_ParryWindow`, `UAnimNotifyState_ComboWindow`), Niagara black-powder smoke/spark systems, and HUD widgets for Posture/Reload Stage/Campfire background selection.
