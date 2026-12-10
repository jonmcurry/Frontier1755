// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "FrontierInputBufferComponent.generated.h"

class UAbilitySystemComponent;

/**
 * 0.18s single-slot FIFO combat action input buffer.
 * Captures Input.Action.Primary, Heavy, ParryBlock, and Dodge presses blocked during active
 * combat frames and immediately flushes them on Frame 1 of ComboWindow or Recovery transitions.
 */
UCLASS(ClassGroup = (Frontier), meta = (BlueprintSpawnableComponent))
class FRONTIER1755_API UFrontierInputBufferComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr float CanonicalBufferDurationSeconds = 0.18f;

	UFrontierInputBufferComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Binds combat state tag listeners onto the target ASC (called automatically on BeginPlay). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|InputBuffer")
	void BindToAbilitySystem(UAbilitySystemComponent* InASC);

	/**
	 * Attempts immediate ability activation for InputTag; if blocked by active attack/recovery
	 * frames and InputTag is bufferable, stores InputTag + world timestamp in the 0.18s buffer.
	 */
	UFUNCTION(BlueprintCallable, Category = "Frontier|InputBuffer")
	bool HandleActionInput(const FGameplayTag& InputTag);

	/** Explicitly records an InputTag and current timestamp in the single-slot buffer. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|InputBuffer")
	void BufferInput(const FGameplayTag& InputTag);

	/** Attempts to activate the buffered input if still within the 0.18s window, then clears the slot. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|InputBuffer")
	bool ConsumeAndFlushBuffer();

	/** Clears any stored buffered input tag. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|InputBuffer")
	void ClearBuffer();

	UFUNCTION(BlueprintPure, Category = "Frontier|InputBuffer")
	bool HasValidBufferedInput() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|InputBuffer")
	FGameplayTag GetBufferedInputTag() const { return BufferedTag; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Frontier|InputBuffer", meta = (ClampMin = "0.01"))
	float BufferDurationSeconds = CanonicalBufferDurationSeconds;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|InputBuffer")
	FGameplayTagContainer BufferableInputTags;

private:
	void OnComboWindowTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	void OnAttackingTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	void OnRecoveryTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	void UnbindFromAbilitySystem();
	double GetCurrentWorldTimeSeconds() const;

	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	FDelegateHandle ComboWindowDelegateHandle;
	FDelegateHandle AttackingDelegateHandle;
	FDelegateHandle RecoveryDelegateHandle;

	FGameplayTag BufferedTag;
	double BufferedWorldTime = -100.0;
};
