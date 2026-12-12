// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Combat/FrontierCombatTypes.h"
#include "FrontierAnimInstance.generated.h"

class AFrontierCharacterBase;
class UAbilitySystemComponent;
class UFrontierEquipmentComponent;
class UFrontierMovementComponent;

/**
 * Canonical C++ Animation Blueprint base class for Frontier1755 Player and Humanoid AI characters
 * (01_SYSTEM_ARCHITECTURE.md Animation/).
 * Caches 8-way strafe direction, ground speed, aim offsets, weapon stance/category, and GAS combat tags
 * on the game thread so AnimGraph BlendSpaces and State Machines run fast, thread-safe property reads.
 */
UCLASS(BlueprintType, Blueprintable)
class FRONTIER1755_API UFrontierAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UFrontierAnimInstance();

	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/**
	 * Synchronizes all cached locomotion, aim-offset, weapon overlay, and GAS combat flags
	 * from InCharacter. Exposed publicly so headless automation tests can evaluate without a SkeletalMesh asset.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Animation")
	void SyncCharacterAnimationState(const AFrontierCharacterBase* InCharacter, float DeltaSeconds);

	// Locomotion BlendSpace & State Machine Variables
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	FVector WorldVelocity = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	float GroundSpeed = 0.0f;

	/** Signed movement angle [-180, +180] relative to character forward vector for 8-way strafe BlendSpaces. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	float StrafeDirectionDegrees = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	bool bShouldMove = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	bool bIsFalling = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	bool bIsInStrafeMode = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	bool bIsSprinting = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	bool bIsCrouching = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	bool bIsVaulting = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Locomotion")
	bool bIsDodging = false;

	// Upper-Body AimOffset Angles
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|AimOffset")
	float AimPitchDegrees = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|AimOffset")
	float AimYawDegrees = 0.0f;

	// GAS Combat State Flags
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Combat")
	bool bIsAiming = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Combat")
	bool bIsAttacking = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Combat")
	bool bIsInComboWindow = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Combat")
	bool bIsInRecovery = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Combat")
	bool bIsBlocking = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Combat")
	bool bIsParryWindowActive = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Combat")
	bool bIsReloading = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Combat")
	bool bIsPostureBroken = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Combat")
	bool bIsDead = false;

	// Weapon Pose Overlay & Staged Reload Variables
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Weapon")
	EFrontierEquipmentSlot ActiveEquipmentSlot = EFrontierEquipmentSlot::LongArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Weapon")
	EFrontierWeaponCategory ActiveWeaponCategory = EFrontierWeaponCategory::LongRifle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Weapon")
	bool bHasEquippedWeapon = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Weapon")
	bool bIsFirearmEquipped = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Weapon")
	bool bIsWeaponDrawn = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Weapon")
	bool bIsWeaponSheathed = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Weapon")
	int32 CurrentReloadStage = 4;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Animation|Weapon")
	float ReloadPlayRateMult = 1.0f;

protected:
	void RefreshCachedCharacterReferences();

	TWeakObjectPtr<AFrontierCharacterBase> CachedFrontierCharacter;
	TWeakObjectPtr<UFrontierMovementComponent> CachedMovementComponent;
	TWeakObjectPtr<UFrontierEquipmentComponent> CachedEquipmentComponent;
	TWeakObjectPtr<UAbilitySystemComponent> CachedASC;
};
