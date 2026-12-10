// Copyright Frontier1755. All Rights Reserved.

#include "Character/FrontierInputBufferComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"
#include "GAS/FrontierAbilitySystemComponent.h"

UFrontierInputBufferComponent::UFrontierInputBufferComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	BufferableInputTags.AddTag(FrontierGameplayTags::Input_Action_Primary);
	BufferableInputTags.AddTag(FrontierGameplayTags::Input_Action_Heavy);
	BufferableInputTags.AddTag(FrontierGameplayTags::Input_Action_ParryBlock);
	BufferableInputTags.AddTag(FrontierGameplayTags::Input_Action_Dodge);
}

void UFrontierInputBufferComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* OwnerActor = GetOwner())
	{
		if (UAbilitySystemComponent* OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor))
		{
			BindToAbilitySystem(OwnerASC);
		}
	}
}

void UFrontierInputBufferComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromAbilitySystem();
	Super::EndPlay(EndPlayReason);
}

void UFrontierInputBufferComponent::BindToAbilitySystem(UAbilitySystemComponent* InASC)
{
	if (BoundASC.Get() == InASC)
	{
		return;
	}

	UnbindFromAbilitySystem();

	if (!InASC)
	{
		return;
	}

	BoundASC = InASC;

	ComboWindowDelegateHandle = InASC->RegisterGameplayTagEvent(
		FrontierGameplayTags::State_Combat_ComboWindow,
		EGameplayTagEventType::NewOrRemoved).AddUObject(this, &UFrontierInputBufferComponent::OnComboWindowTagChanged);

	AttackingDelegateHandle = InASC->RegisterGameplayTagEvent(
		FrontierGameplayTags::State_Combat_Attacking,
		EGameplayTagEventType::NewOrRemoved).AddUObject(this, &UFrontierInputBufferComponent::OnAttackingTagChanged);

	RecoveryDelegateHandle = InASC->RegisterGameplayTagEvent(
		FrontierGameplayTags::State_Combat_Recovery,
		EGameplayTagEventType::NewOrRemoved).AddUObject(this, &UFrontierInputBufferComponent::OnRecoveryTagChanged);
}

void UFrontierInputBufferComponent::UnbindFromAbilitySystem()
{
	if (UAbilitySystemComponent* ExistingASC = BoundASC.Get())
	{
		if (ComboWindowDelegateHandle.IsValid())
		{
			ExistingASC->RegisterGameplayTagEvent(
				FrontierGameplayTags::State_Combat_ComboWindow,
				EGameplayTagEventType::NewOrRemoved).Remove(ComboWindowDelegateHandle);
		}
		if (AttackingDelegateHandle.IsValid())
		{
			ExistingASC->RegisterGameplayTagEvent(
				FrontierGameplayTags::State_Combat_Attacking,
				EGameplayTagEventType::NewOrRemoved).Remove(AttackingDelegateHandle);
		}
		if (RecoveryDelegateHandle.IsValid())
		{
			ExistingASC->RegisterGameplayTagEvent(
				FrontierGameplayTags::State_Combat_Recovery,
				EGameplayTagEventType::NewOrRemoved).Remove(RecoveryDelegateHandle);
		}
	}

	ComboWindowDelegateHandle.Reset();
	AttackingDelegateHandle.Reset();
	RecoveryDelegateHandle.Reset();
	BoundASC.Reset();
}

bool UFrontierInputBufferComponent::HandleActionInput(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return false;
	}

	UAbilitySystemComponent* OwnerASC = BoundASC.Get();
	if (!OwnerASC && GetOwner())
	{
		OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
		if (OwnerASC)
		{
			BindToAbilitySystem(OwnerASC);
		}
	}

	if (!OwnerASC)
	{
		return false;
	}

	bool bActivatedImmediately = false;
	if (UFrontierAbilitySystemComponent* FrontierASC = Cast<UFrontierAbilitySystemComponent>(OwnerASC))
	{
		FrontierASC->SetInputTagPressedState(InputTag, true);
		bActivatedImmediately = FrontierASC->TryActivateAbilityByInputTag(InputTag);
	}
	else
	{
		bActivatedImmediately = OwnerASC->TryActivateAbilitiesByTag(FGameplayTagContainer(InputTag));
	}

	if (bActivatedImmediately)
	{
		ClearBuffer();
		return true;
	}

	// Store in 0.18s single-slot FIFO buffer if blocked by active attack or recovery frames
	const bool bIsBufferable = BufferableInputTags.HasTagExact(InputTag);
	const bool bBlockedByCombatFrames =
		OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking) ||
		OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery);

	if (bIsBufferable && bBlockedByCombatFrames)
	{
		BufferInput(InputTag);
	}

	return false;
}

void UFrontierInputBufferComponent::BufferInput(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	// Single-slot FIFO: keep an unexpired queued input in front; overwrite if empty or expired
	if (!HasValidBufferedInput())
	{
		BufferedTag = InputTag;
		BufferedWorldTime = GetCurrentWorldTimeSeconds();

		UE_LOG(LogFrontier1755, Verbose, TEXT("InputBuffer stored '%s' at t=%.3f."),
			*BufferedTag.ToString(), BufferedWorldTime);
	}
}

bool UFrontierInputBufferComponent::ConsumeAndFlushBuffer()
{
	if (!BufferedTag.IsValid())
	{
		return false;
	}

	const double CurrentTime = GetCurrentWorldTimeSeconds();
	const double AgeSeconds = CurrentTime - BufferedWorldTime;
	if (AgeSeconds > static_cast<double>(BufferDurationSeconds))
	{
		ClearBuffer();
		return false;
	}

	UAbilitySystemComponent* OwnerASC = BoundASC.Get();
	if (!OwnerASC && GetOwner())
	{
		OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	}

	if (!OwnerASC)
	{
		ClearBuffer();
		return false;
	}

	const FGameplayTag TagToActivate = BufferedTag;

	bool bActivated = false;
	if (UFrontierAbilitySystemComponent* FrontierASC = Cast<UFrontierAbilitySystemComponent>(OwnerASC))
	{
		bActivated = FrontierASC->TryActivateAbilityByInputTag(TagToActivate);
	}
	else
	{
		bActivated = OwnerASC->TryActivateAbilitiesByTag(FGameplayTagContainer(TagToActivate));
	}

	if (bActivated)
	{
		UE_LOG(LogFrontier1755, Log, TEXT("InputBuffer flushed '%s' after %.3fs (window=%.2fs)."),
			*TagToActivate.ToString(), AgeSeconds, BufferDurationSeconds);
		ClearBuffer();
		return true;
	}

	// Clear if all combat frame gates have ended so buffered input never lingers into exploration
	const bool bStillInCombatGate =
		OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking) ||
		OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery);

	if (!bStillInCombatGate)
	{
		ClearBuffer();
	}

	return false;
}

void UFrontierInputBufferComponent::ClearBuffer()
{
	BufferedTag = FGameplayTag();
	BufferedWorldTime = -100.0;
}

bool UFrontierInputBufferComponent::HasValidBufferedInput() const
{
	if (!BufferedTag.IsValid())
	{
		return false;
	}

	const double AgeSeconds = GetCurrentWorldTimeSeconds() - BufferedWorldTime;
	return AgeSeconds >= 0.0 && AgeSeconds <= static_cast<double>(BufferDurationSeconds);
}

void UFrontierInputBufferComponent::OnComboWindowTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (NewCount > 0)
	{
		ConsumeAndFlushBuffer();
	}
}

void UFrontierInputBufferComponent::OnAttackingTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (NewCount == 0)
	{
		ConsumeAndFlushBuffer();
	}
}

void UFrontierInputBufferComponent::OnRecoveryTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	// Flush both on Frame 1 of Recovery (for cancel-capable abilities like GA_Dodge / GA_ParryBlock)
	// and when Recovery ends (for abilities blocked by Recovery like GA_MeleeHeavy).
	ConsumeAndFlushBuffer();
}

double UFrontierInputBufferComponent::GetCurrentWorldTimeSeconds() const
{
	if (const UWorld* World = GetWorld())
	{
		return World->GetTimeSeconds();
	}

	return 0.0;
}
