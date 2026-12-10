# Frontier1755 — Living Build Progress Tracker

## Build & Verification Status
- **Last Verified macOS Editor Build (`Frontier1755Editor Mac Development`, UE 5.8.4 / Apple Clang 21.1.6):** `PASS` (`Result: Succeeded`, `0 errors, 0 warnings`)
- **Last Verified macOS Standalone Game Build (`Frontier1755 Mac Development`, `WITH_EDITOR=0` + Xcode PostBuildSync):** `PASS` (`Result: Succeeded`, `0 errors, 0 warnings`)
- **Last Verified Headless Automation Suite (`UnrealEditor-Cmd -NullRHI`):** `PASS` (`9/9 C++ tests passed across Milestones 1–3, EXIT CODE: 0`)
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

## Exact Next Task (`docs/04_VERTICAL_SLICE_BUILD_PLAN.md`)
- **Milestone 4: Progression, Backgrounds & Combat Gym (`Map_CombatGym`)**
  1. `Source/Frontier1755/Progression/FrontierMasteryComponent.h/.cpp` & `FrontierBackgroundDataAsset.h/.cpp` (plus `FrontierTechniqueDataAsset.h/.cpp` per `01_SYSTEM_ARCHITECTURE.md`)
  2. `Source/Frontier1755/AI/FrontierAIController.h/.cpp` & `FrontierCombatDirectorSubsystem.h/.cpp`
  3. DataAssets for all 5 Backgrounds (`DA_BG_*`) and 7 Weapons (`DA_Wep_*`)
  4. Populate `Map_CombatGym` (`200m x 200m` clearing with creek, vault logs, fern stealth volumes, 1 interactive Campfire actor, 2 `BP_AI_BritishRegular`, and 1 `BP_AI_WoodlandSkirmisher`) and verify smoke sightline break, campfire powder drying / background hot-swap, and 1-attacker melee director token gating
