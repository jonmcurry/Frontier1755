# 02 — Gameplay Ability System (GAS), Input Buffer & Animation Spec

## 1. `UFrontierAttributeSet` Exact Formulas & Clamping
All characters (Player & Humanoid AI) own `UFrontierAttributeSet`:

- **Core Attributes:**
  - `Health` (`0.0` to `MaxHealth`, default `100.0`). When `Health <= 0.0f` in `PostGameplayEffectExecute`, grant `State.Combat.Dead` and trigger ragdoll/death montage.
  - `Stamina` (`0.0` to `MaxStamina`, default `100.0`). Regenerates via `GE_StaminaRegen` (`+22.0/s` base; `+8.0/s` when `State.Combat.Blocking` is active) suppressed for `1.1s` after any `StaminaCost` effect (`Status.Stamina.RegenPaused`).
  - `Posture` (`0.0` to `MaxPosture`, default `100.0`). Regenerates at `+15.0/s` when not blocking or taking hits for `2.0s`. When `Posture <= 0.0f`, apply `GE_PostureBroken` (`State.Combat.PostureBroken` for `1.5s`), then reset `Posture = MaxPosture * 0.5f`.
- **Mastery-Driven Multipliers:**
  - `ReloadSpeedMult` (`1.0` to `1.45`, default `1.0`)
  - `AimSwayMult` (`0.35` to `1.0`, default `1.0`)
  - `ParryWindowBonus` (`0.0` to `0.06` seconds, default `0.0`)
- **Meta-Attributes (Server/Local transient, never saved):**
  - `IncomingHealthDamage` — Subtracted from `Health` in `PostGameplayEffectExecute`, then zeroed.
  - `IncomingPostureDamage` — Subtracted from `Posture` in `PostGameplayEffectExecute`, then zeroed.

---

## 2. Canonical GameplayTag Hierarchy (`FrontierGameplayTags.h`)
Register via `UE_DEFINE_GAMEPLAY_TAG`:
- **Input:** `Input.Action.Primary`, `Input.Action.Heavy`, `Input.Action.ParryBlock`, `Input.Action.Dodge`, `Input.Action.Reload`, `Input.Action.JumpVault`, `Input.Action.QuickSwap`
- **States:** `State.Movement.Sprinting`, `State.Movement.Crouching`, `State.Movement.Vaulting`, `State.Movement.Dodging`, `State.Combat.Aiming`, `State.Combat.Attacking`, `State.Combat.ComboWindow`, `State.Combat.Recovery`, `State.Combat.ParryWindow`, `State.Combat.Blocking`, `State.Combat.Reloading`, `State.Combat.PostureBroken`, `State.Combat.Dead`, `State.Weapon.Sheathed`, `State.Weapon.Drawn`
- **Environment & Cooldowns:** `Status.Weather.Rain`, `Status.Powder.Damp`, `Status.ObscuredBySmoke`, `Cooldown.Dodge`, `Cooldown.SmokeFlash`, `Cooldown.WarCry`, `Cooldown.SecondWind`
- **Techniques:** `Tech.IaijutsuDraw`, `Tech.BayonetHook`, `Tech.RunningLoad`, `Tech.OffHandPistolShot`

---

## 3. GAS Ability Cancellation & Blocking Matrix

| Ability Class | Input Tag | Stamina Cost | Activation Blocked Tags | Cancels Abilities With Tags |
| :--- | :--- | :--- | :--- | :--- |
| `GA_FireRanged` | `Input.Action.Primary` | `0` | `State.Combat.Reloading`, `State.Combat.Dodging`, `State.Combat.PostureBroken`, `State.Combat.Dead` | None |
| `GA_ReloadStaged` | `Input.Action.Reload` | `0` | `State.Combat.Attacking`, `State.Combat.Dodging`, `State.Combat.Blocking`, `State.Combat.PostureBroken`, `State.Movement.Sprinting` (unless `Tech.RunningLoad`) | None |
| `GA_MeleePrimary` | `Input.Action.Primary` | `12` | `State.Combat.Dodging`, `State.Combat.Reloading`, `State.Combat.PostureBroken`, `State.Combat.Recovery` (unless `State.Combat.ComboWindow`) | None |
| `GA_MeleeHeavy` | `Input.Action.Heavy` | `28` | `State.Combat.Dodging`, `State.Combat.Reloading`, `State.Combat.PostureBroken`, `State.Combat.Recovery` | None |
| `GA_IaijutsuDraw` | `Input.Action.Heavy` (Hold while `State.Weapon.Sheathed`) | `32` | `State.Combat.Dodging`, `State.Combat.PostureBroken` | None |
| `GA_ParryBlock` | `Input.Action.ParryBlock` | `0` (drain on hit) | `State.Combat.Dodging`, `State.Combat.PostureBroken`, `State.Combat.Attacking` (active swing frames) | `State.Combat.Reloading`, `State.Combat.Recovery` (`+10` cancel Stamina cost) |
| `GA_Dodge` | `Input.Action.Dodge` | `22` | `Cooldown.Dodge`, `State.Combat.PostureBroken`, `State.Combat.Vaulting` | `State.Combat.Reloading`, `State.Combat.Recovery` (`+10` cancel Stamina cost), `State.Combat.Aiming` |
| `GA_Vault` | `Input.Action.JumpVault` | `15` | `State.Combat.Dodging`, `State.Combat.PostureBroken`, `State.Combat.Attacking` | `State.Combat.Reloading`, `State.Combat.Aiming` |
| `GA_QuickSwap` | `Input.Action.QuickSwap` | `0` | `State.Combat.Dodging`, `State.Combat.PostureBroken` | `State.Combat.Reloading`, `State.Combat.Aiming` |

---

## 4. Input Buffer Component (`UFrontierInputBufferComponent`)
- **Buffer Duration:** `0.18s` FIFO single-slot buffer.
- **Behavior:** If the player presses `Input.Action.Primary`, `Input.Action.Heavy`, `Input.Action.ParryBlock`, or `Input.Action.Dodge` while blocked by active attack frames, store the `FGameplayTag` + timestamp.
- When `State.Combat.ComboWindow` opens or `State.Combat.Attacking` ends, immediately attempt `TryActivateAbilitiesByTag` for the buffered tag if `GetWorld()->GetTimeSeconds() - BufferedTime <= 0.18f`, then clear buffer.

---

## 5. Animation & AnimNotify Contracts (`Source/Frontier1755/Animation/`)

1. **`UAnimNotify_ReloadCheckpoint`:**
   - Property: `UPROPERTY(EditAnywhere) int32 CompletedStageIndex;` (`1`..`4`).
   - Execution: Calls `EquipmentComponent->CommitReloadStage(CompletedStageIndex)`.
   - **Mandatory Montage Section Names:** `Reload_Stage1`, `Reload_Stage2`, `Reload_Stage3`, `Reload_Stage4`, `Misfire_Recover`. When `GA_ReloadStaged` activates, it reads `CurrentReloadStage` and calls `Montage_JumpToSection(FName(*FString::Printf(TEXT("Reload_Stage%d"), CurrentReloadStage + 1)))`.
2. **`UAnimNotifyState_ParryWindow`:**
   - `NotifyBegin`: Adds `State.Combat.ParryWindow` (extended dynamically by `AttributeSet->GetParryWindowBonus()`).
   - `NotifyEnd`: Removes `State.Combat.ParryWindow`.
3. **`UAnimNotifyState_MeleeHitTrace`:**
   - Queries active `AFrontierWeaponActor` sockets `TraceStart` and `TraceEnd` every tick during the notify window using `UKismetSystemLibrary::SphereTraceMulti` (`Radius = 12.0f`, channel `Trace_WeaponMelee`).
   - Maintains `TSet<AActor*> HitActorsThisWindow` so each target is struck at most once per swing.
   - **Parry Resolution Order:** If struck target has `State.Combat.ParryWindow` AND dot product between target forward vector and attacker direction `> 0.35f` (frontal `140°` arc):
     - Trigger **Parry Deflection**: Target takes `0` Health/Stamina damage; Attacker takes `45.0f` Posture damage; play `PM_SteelBlade` spark VFX + deflect montage on attacker.
   - Else if target has `State.Combat.Blocking` in frontal arc:
     - Target takes `0` Health damage, `WeaponData->BlockStaminaCost` Stamina damage, and `WeaponData->PostureDamage * 0.6f` Posture damage.
   - Else:
     - Apply `GE_DamageHealth` (`WeaponData->BaseHealthDamage`) and `GE_DamagePosture` (`WeaponData->PostureDamage`).
4. **`UAnimNotifyState_ComboWindow`:**
   - Grants `State.Combat.ComboWindow` and flushes `UFrontierInputBufferComponent`.