// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Combat/FrontierCombatTypes.h"
#include "GameFramework/Character.h"
#include "FrontierCharacterBase.generated.h"

class UAbilitySystemComponent;
class UCapsuleComponent;
class UFrontierAbilitySystemComponent;
class UFrontierAttributeSet;
class UFrontierBallisticsComponent;
class UFrontierEquipmentComponent;
class UFrontierMasteryComponent;
class UFrontierMovementComponent;
class UGameplayAbility;
class UGameplayEffect;
class UGroomComponent;
class UMotionWarpingComponent;
class UStaticMeshComponent;

/**
 * Shared base character for Frontier1755 Player and Humanoid AI pawns.
 * Owns GAS (UFrontierAbilitySystemComponent + UFrontierAttributeSet),
 * UFrontierEquipmentComponent, UFrontierMovementComponent, and UMotionWarpingComponent.
 */
UCLASS()
class FRONTIER1755_API AFrontierCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	explicit AFrontierCharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void BeginPlay() override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	/** Idempotently initializes AbilityActorInfo and grants default/startup abilities and effects. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|GAS")
	void InitializeAbilitySystem();

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UFrontierAbilitySystemComponent* GetFrontierAbilitySystemComponent() const { return AbilitySystemComponent; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UFrontierAttributeSet* GetFrontierAttributeSet() const { return AttributeSet; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UFrontierEquipmentComponent* GetEquipmentComponent() const { return EquipmentComponent; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UFrontierBallisticsComponent* GetBallisticsComponent() const { return BallisticsComponent; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UFrontierMasteryComponent* GetMasteryComponent() const { return MasteryComponent; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UCapsuleComponent* GetFallbackCombatHitbox() const { return FallbackCombatHitbox; }

	/** Enables FallbackCombatHitbox (ECC_PhysicsBody) only when GetMesh() has no SkeletalMesh asset assigned. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	void RefreshCombatHitboxCollision();

	/** Binds MetaHuman modular face, outfit, grooms, and colonial headgear to GetMesh() so mocap drives the entire character. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Visuals")
	void RefreshMetaHumanAttachment();

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UFrontierMovementComponent* GetFrontierMovementComponent() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UMotionWarpingComponent* GetMotionWarpingComponent() const { return MotionWarpingComponent; }

	/** Toggles State.Combat.Aiming and switches UFrontierMovementComponent between 8-way strafe and free locomotion. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Locomotion")
	virtual void SetAiming(bool bNewAiming);

	UFUNCTION(BlueprintPure, Category = "Frontier|Locomotion")
	bool IsAiming() const { return bIsAiming; }

	/** Toggles combat soft-lock strafe orientation. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Locomotion")
	virtual void SetSoftLockActive(bool bNewSoftLock);

	UFUNCTION(BlueprintPure, Category = "Frontier|Locomotion")
	bool IsSoftLockActive() const { return bIsSoftLocked; }

	UFUNCTION(BlueprintCallable, Category = "Frontier|Locomotion")
	virtual void StartSprinting();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Locomotion")
	virtual void StopSprinting();

	/**
	 * Attempts GA_Vault if a vaultable obstacle is within 120 cm on Trace_VaultCheck;
	 * otherwise triggers normal Jump() in open ground. Returns true if GA_Vault activated.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Locomotion")
	bool HandleJumpOrVault();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Identity")
	EFrontierFaction Faction = EFrontierFaction::Neutral;

	/** Automatically grants UGA_Vault and UGA_Dodge on initialization if not already listed in StartupAbilities. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|GAS")
	bool bGrantDefaultLocomotionAbilities = true;

	/** Automatically grants Milestone 3 ranged, staged-reload, melee, parry, quick-swap, and Iaijutsu abilities. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|GAS")
	bool bGrantDefaultCombatAbilities = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|GAS")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|GAS")
	TArray<TSubclassOf<UGameplayEffect>> StartupEffects;

protected:
	void RefreshMovementStrafeState();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UFrontierAbilitySystemComponent> AbilitySystemComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UFrontierAttributeSet> AttributeSet = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UFrontierEquipmentComponent> EquipmentComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UFrontierBallisticsComponent> BallisticsComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UFrontierMasteryComponent> MasteryComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UMotionWarpingComponent> MotionWarpingComponent = nullptr;

	/** Narrow ECC_PhysicsBody hitbox active only in greybox mode when GetMesh() lacks a USkeletalMesh asset. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UCapsuleComponent> FallbackCombatHitbox = nullptr;

	/** Optional hyperrealistic MetaHuman Face SkeletalMesh driven by GetMesh() via LeaderPose. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Visuals")
	TObjectPtr<USkeletalMeshComponent> MetaHumanFaceMesh = nullptr;

	/** Optional hyperrealistic MetaHuman Outfit SkeletalMesh driven by GetMesh() via LeaderPose. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Visuals")
	TObjectPtr<USkeletalMeshComponent> MetaHumanOutfitMesh = nullptr;

	/** MetaHuman strand grooms bound directly to MetaHumanFaceMesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Visuals")
	TObjectPtr<UGroomComponent> MetaHumanHairGroom = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Visuals")
	TObjectPtr<UGroomComponent> MetaHumanBeardGroom = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Visuals")
	TObjectPtr<UGroomComponent> MetaHumanEyebrowsGroom = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Visuals")
	TObjectPtr<UGroomComponent> MetaHumanEyelashesGroom = nullptr;

	/** Optional 1755 colonial headgear (Tricorn, Redcoat Mitre, Ranger Hood) attached to the head bone. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Visuals")
	TObjectPtr<UStaticMeshComponent> ColonialHatMesh = nullptr;

	bool bAbilitiesInitialized = false;
	bool bIsAiming = false;
	bool bIsSoftLocked = false;
};
