// Copyright Frontier1755. All Rights Reserved.

#include "GAS/Abilities/GA_ParryBlock.h"

#include "AbilitySystemComponent.h"
#include "Character/FrontierCharacterBase.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "Frontier1755.h"
#include "GAS/FrontierAttributeSet.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

UGA_ParryBlock::UGA_ParryBlock()
{
	StartupInputTag = FrontierGameplayTags::Input_Action_ParryBlock;
	AddAbilityAssetTag(FrontierGameplayTags::Input_Action_ParryBlock);

	StaminaCost = 0.0f;
	RecoveryCancelExtraStaminaCost = 10.0f;

	ActivationOwnedTags.AddTag(FrontierGameplayTags::State_Combat_Blocking);

	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Vaulting);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Attacking);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Blocking);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Dead);

	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Reloading);
	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Recovery);
	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Aiming);
}

float UGA_ParryBlock::GetEffectiveParryWindowSeconds() const
{
	float BonusSeconds = 0.0f;
	if (CurrentActorInfo && CurrentActorInfo->AbilitySystemComponent.IsValid())
	{
		if (const UFrontierAttributeSet* AttrSet = CurrentActorInfo->AbilitySystemComponent->GetSet<UFrontierAttributeSet>())
		{
			BonusSeconds = FMath::Max(0.0f, AttrSet->GetParryWindowBonus());
		}
	}

	return FMath::Max(BaseParryWindowSeconds + BonusSeconds, 0.05f);
}

void UGA_ParryBlock::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AActor* AvatarActor = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UAbilitySystemComponent* ASC = (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
		? ActorInfo->AbilitySystemComponent.Get()
		: nullptr;

	if (!AvatarActor || !ASC || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (AFrontierCharacterBase* FrontierChar = Cast<AFrontierCharacterBase>(AvatarActor))
	{
		FrontierChar->SetAiming(false);
		FrontierChar->StopSprinting();
	}

	if (UFrontierEquipmentComponent* EquipmentComp = AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		if (!EquipmentComp->IsWeaponDrawn())
		{
			EquipmentComp->DrawActiveWeapon();
		}
	}

	if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery))
	{
		ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
	}
	if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading))
	{
		ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Reloading);
	}
	if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming))
	{
		ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Aiming);
	}

	bReleaseRequestedDuringParryWindow = false;
	bParryWindowActive = true;

	if (!ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow))
	{
		ASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow);
	}
	bOwnsParryWindowTag = true;

	if (ParryBlockMontage)
	{
		if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
		{
			AvatarCharacter->PlayAnimMontage(ParryBlockMontage);
		}
	}

	const float EffectiveParryWindow = GetEffectiveParryWindowSeconds();
	UE_LOG(LogFrontier1755, Log, TEXT("GA_ParryBlock activated on %s | ParryWindow=%.3fs | CancelledRecovery=%d"),
		*GetNameSafe(AvatarActor),
		EffectiveParryWindow,
		bWasInRecoveryOnPreActivate ? 1 : 0);

	if (UWorld* World = AvatarActor->GetWorld())
	{
		World->GetTimerManager().SetTimer(
			ParryWindowTimerHandle,
			this,
			&UGA_ParryBlock::OnParryWindowExpired,
			EffectiveParryWindow,
			false);
	}
}

void UGA_ParryBlock::OnInputTagReleased()
{
	if (bParryWindowActive)
	{
		bReleaseRequestedDuringParryWindow = true;
		return;
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGA_ParryBlock::OnParryWindowExpired()
{
	bParryWindowActive = false;

	UAbilitySystemComponent* ASC = (CurrentActorInfo && CurrentActorInfo->AbilitySystemComponent.IsValid())
		? CurrentActorInfo->AbilitySystemComponent.Get()
		: nullptr;
	ClearParryWindowTag(ASC);

	if (bReleaseRequestedDuringParryWindow || !IsInputTagCurrentlyPressed())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UGA_ParryBlock::ClearParryWindowTag(UAbilitySystemComponent* InASC)
{
	if (!bOwnsParryWindowTag)
	{
		return;
	}

	bOwnsParryWindowTag = false;
	if (InASC && InASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow))
	{
		InASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow);
	}
}

void UGA_ParryBlock::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility,
	bool bWasCancelled)
{
	bParryWindowActive = false;
	bReleaseRequestedDuringParryWindow = false;

	if (ActorInfo && ActorInfo->AvatarActor.IsValid())
	{
		AActor* AvatarActor = ActorInfo->AvatarActor.Get();
		if (UWorld* World = AvatarActor->GetWorld())
		{
			World->GetTimerManager().ClearTimer(ParryWindowTimerHandle);
		}

		if (ParryBlockMontage)
		{
			if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
			{
				AvatarCharacter->StopAnimMontage(ParryBlockMontage);
			}
		}
	}

	UAbilitySystemComponent* ASC = (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
		? ActorInfo->AbilitySystemComponent.Get()
		: nullptr;
	ClearParryWindowTag(ASC);

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
