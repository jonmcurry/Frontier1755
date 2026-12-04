# 04 — Sequenced Build Plan & Verification Protocol

Agents MUST execute milestones strictly in order. Do not begin Milestone N+1 until Milestone N compiles with zero errors and passes all Verification Checks.

---

## Milestone 1: Core C++ Spine, GameplayTags & GAS Attributes
- **Model:** `Carbon (High)`
- **Files to Create:**
  1. `Source/Frontier1755/Core/FrontierGameplayTags.h/.cpp`
  2. `Source/Frontier1755/Combat/FrontierCombatTypes.h`
  3. `Source/Frontier1755/GAS/FrontierAttributeSet.h/.cpp`
  4. `Source/Frontier1755/GAS/FrontierAbilitySystemComponent.h/.cpp`
  5. `Source/Frontier1755/Combat/FrontierWeaponDataAsset.h/.cpp`
  6. `Source/Frontier1755/Combat/FrontierWeaponActor.h/.cpp`
  7. `Source/Frontier1755/Combat/FrontierEquipmentComponent.h/.cpp`
- **Verification Criteria (Pass/Fail):**
  - [ ] Project compiles cleanly on both macOS (Xcode) and Windows (MSVC) with zero warnings treated as errors.
  - [ ] `UFrontierEquipmentComponent` unit-tested or debug-logged: equipping `Slot1` at `CurrentReloadStage = 1`, swapping to `Slot3`, and swapping back to `Slot1` preserves `CurrentReloadStage == 1`.

---

## Milestone 2: Character Locomotion, Camera & Input Buffer
- **Model:** `Carbon (High)` for C++ classes, `Neon (Medium)` for `IMC_Default` & `BP_PlayerCharacter` wiring via Unreal MCP.
- **Files to Create:**
  1. `Source/Frontier1755/Character/FrontierCharacterBase.h/.cpp`
  2. `Source/Frontier1755/Character/FrontierPlayerCharacter.h/.cpp`
  3. `Source/Frontier1755/Character/FrontierMovementComponent.h/.cpp`
  4. `Source/Frontier1755/Character/FrontierInputBufferComponent.h/.cpp`
  5. `Source/Frontier1755/GAS/Abilities/GA_Vault.h/.cpp` & `GA_Dodge.h/.cpp`
- **Verification Criteria (Pass/Fail):**
  - [ ] Holding `Aim` smoothly interpolates SpringArm to `135 cm` / `62°` FOV and switches character to 8-way strafe.
  - [ ] Pressing `JumpVault` within `120 cm` of a `90 cm` greybox log triggers `GA_Vault`; pressing in open ground triggers normal jump.
  - [ ] Pressing `Dodge` during the last `0.15s` of an attack recovery executes `GA_Dodge` on frame 1 of recovery via `UFrontierInputBufferComponent`.

---

## Milestone 3: Staged Reloads, Ballistics, Melee & Parry Combat
- **Model:** `Hydrogen (High)` for AnimNotifies & GameplayAbilities, `Carbon (High)` for `UFrontierBallisticsComponent`.
- **Files to Create:**
  1. `Source/Frontier1755/Animation/Notifies/AnimNotify_ReloadCheckpoint.h/.cpp`
  2. `Source/Frontier1755/Animation/Notifies/AnimNotifyState_ParryWindow.h/.cpp`
  3. `Source/Frontier1755/Animation/Notifies/AnimNotifyState_MeleeHitTrace.h/.cpp`
  4. `Source/Frontier1755/Animation/Notifies/AnimNotifyState_ComboWindow.h/.cpp`
  5. `Source/Frontier1755/Combat/FrontierBallisticsComponent.h/.cpp`
  6. `Source/Frontier1755/GAS/Abilities/GA_FireRanged.h/.cpp`, `GA_ReloadStaged.h/.cpp`, `GA_MeleePrimary.h/.cpp`, `GA_MeleeHeavy.h/.cpp`, `GA_ParryBlock.h/.cpp`, `GA_QuickSwap.h/.cpp`, `GA_IaijutsuDraw.h/.cpp`
- **Verification Criteria (Pass/Fail):**
  - [ ] Firing `DA_Wep_LongRifle` spawns `AFrontierSmokeVolume` (`350 cm` radius) and sets `CurrentReloadStage = 0`.
  - [ ] Starting reload, hitting checkpoint 2, activating `GA_QuickSwap` to `Tomahawk`, swinging, swapping back, and pressing `Reload` resumes montage at `Reload_Stage3`.
  - [ ] Triggering `GA_ParryBlock` within `0.22s` of an incoming melee trace deals `0` damage to defender and `45` Posture damage to attacker.

---

## Milestone 4: Progression, Backgrounds & Combat Gym (`Map_CombatGym`)
- **Model:** `Neon (High)` + `Hydrogen (High)` via Unreal MCP.
- **Files & Assets to Create:**
  1. `Source/Frontier1755/Progression/FrontierMasteryComponent.h/.cpp` & `FrontierBackgroundDataAsset.h/.cpp`
  2. `Source/Frontier1755/AI/FrontierAIController.h/.cpp` & `FrontierCombatDirectorSubsystem.h/.cpp`
  3. DataAssets for all 5 Backgrounds (`DA_BG_*`) and 7 Weapons (`DA_Wep_*`).
  4. `Map_CombatGym` (`200m x 200m` clearing with creek, vault logs, fern stealth volumes, 1 interactive Campfire actor, 2 `BP_AI_BritishRegular`, and 1 `BP_AI_WoodlandSkirmisher`).
- **Verification Criteria (Pass/Fail):**
  - [ ] Firing a rifle inside `AFrontierSmokeVolume` breaks AI sightline (`Status.ObscuredBySmoke`).
  - [ ] Interacting with the Campfire actor resets `PowderDampness = 0.0f` and allows hot-swapping between all 5 `DA_BG_*` presets.
  - [ ] `FrontierCombatDirectorSubsystem` limits simultaneous melee rushers to 1 active attacker token while flanking AI hold perimeter.s