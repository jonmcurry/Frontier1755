// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "FrontierCombatTypes.generated.h"

class AActor;
class UFrontierWeaponDataAsset;

// Custom Collision & Trace Channels (matching Config/DefaultEngine.ini)
#define ECC_Trace_WeaponMelee   ECC_GameTraceChannel1
#define ECC_Trace_Ballistics    ECC_GameTraceChannel2
#define ECC_Trace_VaultCheck    ECC_GameTraceChannel3
#define ECC_Obj_FoliageStealth  ECC_GameTraceChannel4

UENUM(BlueprintType)
enum class EFrontierEquipmentSlot : uint8
{
	LongArm      UMETA(DisplayName = "Slot 1: Long Arm"),
	Sidearm      UMETA(DisplayName = "Slot 2: Sidearm"),
	PrimaryMelee UMETA(DisplayName = "Slot 3: Primary Melee"),
	Utility      UMETA(DisplayName = "Slot 4: Utility")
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
struct FRONTIER1755_API FFrontierWeaponInstanceState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Weapon")
	TObjectPtr<UFrontierWeaponDataAsset> WeaponData = nullptr;

	// 0 = Empty, 1 = Primed, 2 = Powder/Ball Seated, 3 = Rammed, 4 = Full-Cock (Ready)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Weapon", meta = (ClampMin = "0", ClampMax = "4"))
	int32 CurrentReloadStage = 4;

	// 0.0 = Dry, 1.0 = Soaked (increases misfire probability)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Weapon", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PowderDampness = 0.0f;

	// 1.0 = Razor sharp / oiled, 0.0 = Rusted / chipped (scales draw speed & posture dmg)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Weapon", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SteelCondition = 1.0f;

	bool IsReadyToFire() const { return CurrentReloadStage >= 4; }
};

// Canonical Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEquipmentSlotChanged, EFrontierEquipmentSlot, NewSlot, const FFrontierWeaponInstanceState&, WeaponState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnReloadStageChanged, EFrontierEquipmentSlot, Slot, int32, NewStage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMasteryUpdated, EFrontierMasterySkill, Skill, float, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPostureBroken, AActor*, BrokenActor);
