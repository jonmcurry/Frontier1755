// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/FrontierCombatTypes.h"
#include "FrontierWeaponDataAsset.generated.h"

class AFrontierWeaponActor;
class UAnimMontage;

/**
 * Primary Data Asset defining static identity, visual sockets, combat stats,
 * ranged ballistics, and animation montages for a weapon in Frontier1755.
 */
UCLASS(BlueprintType)
class FRONTIER1755_API UFrontierWeaponDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	EFrontierEquipmentSlot AllowedSlot = EFrontierEquipmentSlot::LongArm;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	EFrontierWeaponCategory Category = EFrontierWeaponCategory::LongRifle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	EFrontierMasterySkill GoverningSkill = EFrontierMasterySkill::Rifle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
	TSubclassOf<AFrontierWeaponActor> WeaponActorClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
	FName EquippedSocketName = TEXT("hand_r"); // e.g., "hand_r"

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals")
	FName HolsteredSocketName = NAME_None; // e.g., "spine_rifle", "pelvis_l"

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float BaseHealthDamage = 40.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Damage")
	float PostureDamage = 30.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Defense")
	float BlockStaminaCost = 22.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Ranged")
	bool bIsFirearm = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Ranged", meta = (EditCondition = "bIsFirearm"))
	float EffectiveRangeCm = 8000.0f; // 80m for Long Rifle, 3500cm for Musket

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Ranged", meta = (EditCondition = "bIsFirearm"))
	float BaseSpreadDegrees = 0.8f; // 0.35 for Rifled, 2.2 for Smoothbore

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Ranged", meta = (EditCondition = "bIsFirearm"))
	float BaseMisfireChance = 0.03f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
	TObjectPtr<UAnimMontage> PrimaryActionMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
	TObjectPtr<UAnimMontage> HeavyActionMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
	TObjectPtr<UAnimMontage> ReloadMontage = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations")
	TObjectPtr<UAnimMontage> EquipMontage = nullptr;
};
