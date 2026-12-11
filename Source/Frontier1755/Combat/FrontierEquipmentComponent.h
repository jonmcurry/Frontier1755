// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/FrontierCombatTypes.h"
#include "FrontierEquipmentComponent.generated.h"

class AFrontierWeaponActor;
class UFrontierWeaponDataAsset;
class USceneComponent;

/**
 * Manages the 4-slot equipment loadout (LongArm, Sidearm, PrimaryMelee, Utility),
 * persistent per-slot FFrontierWeaponInstanceState (staged reloads, powder dampness,
 * steel condition), and spawned equipped/holstered AFrontierWeaponActor attachments.
 */
UCLASS(ClassGroup = (Frontier), meta = (BlueprintSpawnableComponent))
class FRONTIER1755_API UFrontierEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFrontierEquipmentComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Registers a weapon data asset into a slot with an initial reload stage (0..4). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void AssignWeaponToSlot(EFrontierEquipmentSlot InSlot, UFrontierWeaponDataAsset* InWeaponData, int32 InInitialReloadStage = 4);

	/** Destroys spawned weapon actors and clears all slot assignments (used before applying a new background loadout). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void ClearAllSlots();

	/** Directly writes the full instance state for a given equipment slot. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void SetSlotInstanceState(EFrontierEquipmentSlot InSlot, const FFrontierWeaponInstanceState& InState);

	/** Retrieves the stored instance state for a slot if populated. */
	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	bool GetSlotInstanceState(EFrontierEquipmentSlot InSlot, FFrontierWeaponInstanceState& OutState) const;

	/** Returns true if the slot exists in the loadout map. */
	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	bool HasWeaponInSlot(EFrontierEquipmentSlot InSlot) const;

	/**
	 * Equips TargetSlot, holstering the previously active weapon WITHOUT resetting its
	 * FFrontierWeaponInstanceState (preserving CurrentReloadStage, PowderDampness, and SteelCondition).
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	bool EquipSlot(EFrontierEquipmentSlot TargetSlot);

	/** Convenience 1-based slot selector (1 = LongArm, 2 = Sidearm, 3 = PrimaryMelee, 4 = Utility). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	bool EquipSlotByNumber(int32 InSlotNumber);

	/** Swaps back to the previously active equipment slot (used by GA_QuickSwap). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	bool QuickSwapToPreviousSlot();

	/** Moves the active weapon to its holstered socket and grants State.Weapon.Sheathed. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void SheatheActiveWeapon();

	/** Moves the active weapon to its equipped hand socket and grants State.Weapon.Drawn. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void DrawActiveWeapon();

	/**
	 * Called by UAnimNotify_ReloadCheckpoint to commit a completed reload stage (1..4)
	 * on the currently active slot so interrupted reloads resume from the last checkpoint.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void CommitReloadStage(int32 CompletedStageIndex);

	/** Explicitly sets CurrentReloadStage (clamped 0..4) for a specific slot. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void SetReloadStageForSlot(EFrontierEquipmentSlot InSlot, int32 InNewStage);

	/** Resets the active weapon's CurrentReloadStage to 0 upon firing. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void ConsumeChargeOnFire();

	/** Sets PowderDampness (clamped 0.0..1.0) across firearm slots and syncs Status.Powder.Damp. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void SetPowderDampnessForAllSlots(float InNewDampness);

	/** Resets PowderDampness = 0.0f across all slots (e.g., Campfire interaction). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void DryAllPowder();

	/** Updates SteelCondition (clamped 0.0..1.0) for a given slot. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Equipment")
	void SetSteelConditionForSlot(EFrontierEquipmentSlot InSlot, float InNewCondition);

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	EFrontierEquipmentSlot GetActiveSlot() const { return ActiveSlot; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	EFrontierEquipmentSlot GetPreviousSlot() const { return PreviousSlot; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	bool IsWeaponDrawn() const { return bIsWeaponDrawn; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	AFrontierWeaponActor* GetActiveWeaponActor() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	AFrontierWeaponActor* GetWeaponActorForSlot(EFrontierEquipmentSlot InSlot) const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	UFrontierWeaponDataAsset* GetActiveWeaponData() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	FFrontierWeaponInstanceState GetActiveWeaponState() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	int32 GetCurrentReloadStage() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	int32 GetReloadStageForSlot(EFrontierEquipmentSlot InSlot) const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Equipment")
	bool IsActiveWeaponReadyToFire() const;

	const FFrontierWeaponInstanceState* FindSlotInstanceState(EFrontierEquipmentSlot InSlot) const;

	UPROPERTY(BlueprintAssignable, Category = "Frontier|Equipment")
	FOnEquipmentSlotChanged OnEquipmentSlotChanged;

	UPROPERTY(BlueprintAssignable, Category = "Frontier|Equipment")
	FOnReloadStageChanged OnReloadStageChanged;

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frontier|Equipment")
	TMap<EFrontierEquipmentSlot, FFrontierWeaponInstanceState> SlotStates;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Frontier|Equipment")
	EFrontierEquipmentSlot ActiveSlot = EFrontierEquipmentSlot::LongArm;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Frontier|Equipment")
	EFrontierEquipmentSlot PreviousSlot = EFrontierEquipmentSlot::PrimaryMelee;

	UPROPERTY(Transient)
	TMap<EFrontierEquipmentSlot, TObjectPtr<AFrontierWeaponActor>> SpawnedWeaponActors;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Frontier|Equipment")
	bool bHasActiveSlotEquipped = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Frontier|Equipment")
	bool bIsWeaponDrawn = false;

private:
	USceneComponent* ResolveOwnerAttachComponent() const;
	AFrontierWeaponActor* EnsureWeaponActorForSlot(EFrontierEquipmentSlot InSlot);
	void UpdateWeaponAttachmentForSlot(EFrontierEquipmentSlot InSlot, bool bAttachEquipped);
	void SyncWeaponDrawnGameplayTags(bool bNewDrawnState);
	void SyncPowderDampnessGameplayTag();
};
