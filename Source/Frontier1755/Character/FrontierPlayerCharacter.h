// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/FrontierCharacterBase.h"
#include "InputActionValue.h"
#include "FrontierPlayerCharacter.generated.h"

class UCameraComponent;
class UFrontierInputBufferComponent;
class UInputAction;
class UInputMappingContext;
class USpringArmComponent;

/**
 * Playable protagonist character for Frontier1755.
 * Owns the over-the-shoulder USpringArmComponent + UCameraComponent dynamic camera rig,
 * UFrontierInputBufferComponent, and EnhancedInput bindings for IMC_Default / IA_*.
 */
UCLASS()
class FRONTIER1755_API AFrontierPlayerCharacter : public AFrontierCharacterBase
{
	GENERATED_BODY()

public:
	explicit AFrontierPlayerCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void Tick(float DeltaSeconds) override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Smoothly interpolates SpringArm TargetArmLength (300 -> 135 cm), SocketOffset, and FOV (90 -> 62 deg). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Camera")
	void UpdateDynamicCameraRig(float DeltaSeconds);

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Components")
	UFrontierInputBufferComponent* GetInputBufferComponent() const { return InputBufferComponent; }

	/** Interacts with the closest AFrontierCampfireActor within InteractionRadiusCm (drying powder and optionally cycling background). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Interaction")
	bool TryInteractWithNearbyCampfire(bool bCycleNextBackground = false);

	// Dynamic Camera Rig Parameters
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Camera")
	float DefaultTargetArmLength = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Camera")
	float AimTargetArmLength = 135.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Camera")
	float DefaultFOV = 90.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Camera")
	float AimFOV = 62.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Camera")
	FVector DefaultSocketOffset = FVector(0.0f, 50.0f, 60.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Camera")
	FVector AimSocketOffset = FVector(0.0f, 65.0f, 65.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|Camera", meta = (ClampMin = "0.1"))
	float CameraAimInterpSpeed = 12.0f;

	// Enhanced Input Assets (wired on BP_PlayerCharacter via Content/Frontier1755/Input/)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputMappingContext> IMC_Default = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	int32 DefaultMappingPriority = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Move = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Look = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Sprint = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_JumpVault = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Crouch = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Dodge = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Aim = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_PrimaryAction = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_HeavyAttack = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_ParryBlock = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Reload = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Slot1 = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Slot2 = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Slot3 = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Slot4 = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_SoftLock = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_QuickSwap = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Input")
	TObjectPtr<UInputAction> IA_Interact = nullptr;

protected:
	void Input_Move(const FInputActionValue& Value);
	void Input_Look(const FInputActionValue& Value);
	void Input_SprintStarted(const FInputActionValue& Value);
	void Input_SprintCompleted(const FInputActionValue& Value);
	void Input_JumpVaultStarted(const FInputActionValue& Value);
	void Input_JumpVaultCompleted(const FInputActionValue& Value);
	void Input_CrouchTriggered(const FInputActionValue& Value);
	void Input_DodgeStarted(const FInputActionValue& Value);
	void Input_AimStarted(const FInputActionValue& Value);
	void Input_AimCompleted(const FInputActionValue& Value);
	void Input_PrimaryActionStarted(const FInputActionValue& Value);
	void Input_PrimaryActionCompleted(const FInputActionValue& Value);
	void Input_HeavyAttackStarted(const FInputActionValue& Value);
	void Input_HeavyAttackCompleted(const FInputActionValue& Value);
	void Input_ParryBlockStarted(const FInputActionValue& Value);
	void Input_ParryBlockCompleted(const FInputActionValue& Value);
	void Input_ReloadStarted(const FInputActionValue& Value);
	void Input_EquipSlot1(const FInputActionValue& Value);
	void Input_EquipSlot2(const FInputActionValue& Value);
	void Input_EquipSlot3(const FInputActionValue& Value);
	void Input_EquipSlot4(const FInputActionValue& Value);
	void Input_SoftLockTriggered(const FInputActionValue& Value);
	void Input_QuickSwapStarted(const FInputActionValue& Value);
	void Input_InteractStarted(const FInputActionValue& Value);
	void HandleDirectEquipSlotInput(EFrontierEquipmentSlot TargetSlot);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<USpringArmComponent> CameraBoom = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UCameraComponent> FollowCamera = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UFrontierInputBufferComponent> InputBufferComponent = nullptr;
};
