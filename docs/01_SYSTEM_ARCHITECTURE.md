# 01 — System Architecture, Contracts & Conventions (`Frontier1755`)

## 1. Engine, Build & Cross-Platform Mandates
- **Engine:** Unreal Engine 5.8+ (C++20).
- **Platforms:** Dual development on macOS (Apple Silicon M5 / Xcode / Metal) & Windows 11 (Visual Studio 2022 / DX12 SM6). Target build: `Win64`.
- **Cross-Platform Rule:** Strictly use UE5 abstraction layers (`FPlatformFileManager`, `IFileManager`, `FPaths`, `FMath`). NEVER `#include <windows.h>`, DirectX headers, or Objective-C++ headers without `#if PLATFORM_WINDOWS` / `#if PLATFORM_MAC` guards.
- **Required Plugins (`Frontier1755.uproject`):** `UnrealMCP` (with All Toolsets), `GameplayAbilities`, `EnhancedInput`, `MotionWarping`, `Niagara`.
- **`Frontier1755.Build.cs` PublicDependencyModuleNames:**
  `Core`, `CoreUObject`, `Engine`, `InputCore`, `EnhancedInput`, `GameplayAbilities`, `GameplayTags`, `GameplayTasks`, `AIModule`, `NavigationSystem`, `MotionWarping`, `Niagara`, `PhysicsCore`.

---

## 2. Collision Channels & Physical Materials (`DefaultEngine.ini`)

### 2.1 Custom Object & Trace Channels
Agents must configure these exact channels in `Config/DefaultEngine.ini` before writing trace logic:
- **`ECC_GameTraceChannel1` (`Trace_WeaponMelee`):** Default `ECR_Ignore`. Blocks `PhysicsBody` (SkeletalMesh limbs) and `WorldStatic` (for wall-clank deflection). Ignores `Pawn` capsule (`ECC_Pawn`) so blade sweeps hit actual body parts, not invisible cylinders.
- **`ECC_GameTraceChannel2` (`Trace_Ballistics`):** Default `ECR_Ignore`. Blocks `PhysicsBody`, `WorldStatic`, `WorldDynamic`. Overlaps `ECC_GameTraceChannel4` (`Obj_FoliageStealth`) so musket balls pass through ferns/brush.
- **`ECC_GameTraceChannel3` (`Trace_VaultCheck`):** Default `ECR_Ignore`. Blocks `WorldStatic` and `WorldDynamic` for obstacle height/depth calculation.
- **`ECC_GameTraceChannel4` (`Obj_FoliageStealth`):** Object channel for tall fern/brush volumes (`Overlap` Pawn, `Ignore` Camera/Visibility).

### 2.2 Physical Materials (`Content/Frontier1755/Physics/`)
Create 5 `UPhysicalMaterial` assets mapped in Project Settings > Physics > Surface Types:
1. `SurfaceType1` = `PM_Flesh` (blood/cloth impact VFX, thud SFX)
2. `SurfaceType2` = `PM_SteelBlade` (spark Niagara burst, metallic parry/clash SFX)
3. `SurfaceType3` = `PM_WoodStock` (wood splinter VFX, dull wood impact SFX)
4. `SurfaceType4` = `PM_Stone` (ricochet spark VFX, stone clink SFX)
5. `SurfaceType5` = `PM_MudEarth` (dirt kickup VFX, damp thud SFX)

---

## 3. Directory & Asset Taxonomy

### 3.1 C++ Source Layout (`Source/Frontier1755/`)
- `Core/` — `FrontierGameplayTags`, `FrontierGameMode`, `FrontierGameInstance`, `FrontierSaveGame`
- `Character/` — `FrontierCharacterBase`, `FrontierPlayerCharacter`, `FrontierMovementComponent`, `FrontierInputBufferComponent`
- `GAS/` — `FrontierAbilitySystemComponent`, `FrontierAttributeSet`, `FrontierGameplayAbility`, `Abilities/GA_*`
- `Combat/` — `FrontierCombatTypes` (enums/structs/delegates), `FrontierWeaponDataAsset`, `FrontierWeaponActor`, `FrontierEquipmentComponent`, `FrontierBallisticsComponent`
- `Animation/` — `FrontierAnimInstance`, `Notifies/AnimNotify_ReloadCheckpoint`, `Notifies/AnimNotifyState_ParryWindow`, `Notifies/AnimNotifyState_MeleeHitTrace`, `Notifies/AnimNotifyState_ComboWindow`
- `Progression/` — `FrontierMasteryComponent`, `FrontierTechniqueDataAsset`, `FrontierBackgroundDataAsset`
- `AI/` — `FrontierAIController`, `FrontierCombatDirectorSubsystem`

### 3.2 Content Folder & Prefix Standard (`Content/Frontier1755/`)
- `Blueprints/Characters/` (`BP_PlayerCharacter`, `BP_AI_BritishRegular`, `BP_AI_WoodlandSkirmisher`)
- `Blueprints/Weapons/` (`BP_Weapon_LongRifle`, `BP_Weapon_BrownBess`, `BP_Weapon_Tomahawk`, `BP_Weapon_Katana`, `BP_Weapon_FlintlockPistol`)
- `GAS/Abilities/` (`BP_GA_*`), `GAS/Effects/` (`GE_DamageHealth`, `GE_DamagePosture`, `GE_StaminaCost`, `GE_WetPowder`)
- `Input/` (`IMC_Default`, `IA_Move`, `IA_Look`, `IA_Sprint`, `IA_JumpVault`, `IA_Crouch`, `IA_Dodge`, `IA_Aim`, `IA_PrimaryAction`, `IA_HeavyAttack`, `IA_ParryBlock`, `IA_Reload`, `IA_Slot1`..`IA_Slot4`, `IA_SoftLock`)
- `Data/Weapons/` (`DA_Wep_*`), `Data/Backgrounds/` (`DA_BG_*`), `Data/Techniques/` (`DA_Tech_*`)
- `Maps/` (`Map_CombatGym`)

---

## 4. Canonical C++ Types, Structs & Delegates (`FrontierCombatTypes.h`)

```cpp
UENUM(BlueprintType)
enum class EFrontierEquipmentSlot : uint8
{
    LongArm     UMETA(DisplayName = "Slot 1: Long Arm"),
    Sidearm     UMETA(DisplayName = "Slot 2: Sidearm"),
    PrimaryMelee UMETA(DisplayName = "Slot 3: Primary Melee"),
    Utility     UMETA(DisplayName = "Slot 4: Utility")
};

UENUM(BlueprintType)
enum class EFrontierWeaponCategory : uint8
{
    LongRifle,
    SmoothboreMusket,
    Bow,
    FlintlockPistol,
    Blade,          // Katana, Wakizashi, Saber
    TomahawkClub    // Tomahawk, War Club, Knife
};

UENUM(BlueprintType)
enum class EFrontierMasterySkill : uint8
{
    Rifle,
    Musket,
    Bow,
    Pistol,
    Blades,
    TomahawkClub,
    Woodcraft
};

UENUM(BlueprintType)
enum class EFrontierFaction : uint8
{
    Player,
    British,
    French,
    Indigenous,
    ColonialMilitia,
    Neutral
};

USTRUCT(BlueprintType)
struct FFrontierWeaponInstanceState
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TObjectPtr<class UFrontierWeaponDataAsset> WeaponData = nullptr;

    // 0 = Empty, 1 = Primed, 2 = Powder/Ball Seated, 3 = Rammed, 4 = Full-Cock (Ready)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0", ClampMax = "4"))
    int32 CurrentReloadStage = 4;

    // 0.0 = Dry, 1.0 = Soaked (increases misfire probability)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float PowderDampness = 0.0f;

    // 1.0 = Razor sharp / oiled, 0.0 = Rusted / chipped (scales draw speed & posture dmg)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float SteelCondition = 1.0f;

    bool IsReadyToFire() const { return CurrentReloadStage >= 4; }
};

// Canonical Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEquipmentSlotChanged, EFrontierEquipmentSlot, NewSlot, const FFrontierWeaponInstanceState&, WeaponState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnReloadStageChanged, EFrontierEquipmentSlot, Slot, int32, NewStage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMasteryUpdated, EFrontierMasterySkill, Skill, float, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPostureBroken, AActor*, BrokenActor);