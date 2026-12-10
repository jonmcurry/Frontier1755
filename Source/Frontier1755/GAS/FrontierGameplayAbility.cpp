// Copyright Frontier1755. All Rights Reserved.

#include "GAS/FrontierGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "Character/FrontierCharacterBase.h"
#include "Character/FrontierMovementComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "GAS/FrontierAbilitySystemComponent.h"
#include "GAS/FrontierAttributeSet.h"

UFrontierGameplayAbility::UFrontierGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

AFrontierCharacterBase* UFrontierGameplayAbility::GetFrontierCharacterFromActorInfo() const
{
	if (CurrentActorInfo && CurrentActorInfo->AvatarActor.IsValid())
	{
		return Cast<AFrontierCharacterBase>(CurrentActorInfo->AvatarActor.Get());
	}

	return nullptr;
}

UFrontierAbilitySystemComponent* UFrontierGameplayAbility::GetFrontierASCFromActorInfo() const
{
	if (CurrentActorInfo && CurrentActorInfo->AbilitySystemComponent.IsValid())
	{
		return Cast<UFrontierAbilitySystemComponent>(CurrentActorInfo->AbilitySystemComponent.Get());
	}

	return nullptr;
}

UFrontierMovementComponent* UFrontierGameplayAbility::GetFrontierMovementFromActorInfo() const
{
	if (const AFrontierCharacterBase* FrontierChar = GetFrontierCharacterFromActorInfo())
	{
		return FrontierChar->GetFrontierMovementComponent();
	}

	return nullptr;
}

void UFrontierGameplayAbility::PreActivate(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
	const FGameplayEventData* TriggerEventData)
{
	bWasInRecoveryOnPreActivate = false;
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		bWasInRecoveryOnPreActivate = ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery);

		if (CancelAbilitiesWithTag.Num() > 0)
		{
			if (UFrontierAbilitySystemComponent* FrontierASC = Cast<UFrontierAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()))
			{
				FrontierASC->CancelFrontierAbilitiesMatchingStateTags(CancelAbilitiesWithTag, this);
			}
		}
	}

	Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);
}

bool UFrontierGameplayAbility::IsInputTagCurrentlyPressed() const
{
	if (const FGameplayAbilitySpec* Spec = GetCurrentAbilitySpec())
	{
		return Spec->InputPressed;
	}

	return false;
}

bool UFrontierGameplayAbility::MatchesCancelAbilityTags(const FGameplayTagContainer& CancelTags) const
{
	return ActivationOwnedTags.HasAny(CancelTags);
}

bool UFrontierGameplayAbility::CheckCost(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	if (CostGameplayEffectClass || !ActorInfo || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		return true;
	}

	const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	const bool bInRecovery = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
	const float RequiredStamina = StaminaCost + (bInRecovery ? RecoveryCancelExtraStaminaCost : 0.0f);
	if (RequiredStamina <= 0.0f)
	{
		return true;
	}

	const UFrontierAttributeSet* AttrSet = ASC->GetSet<UFrontierAttributeSet>();
	if (!AttrSet)
	{
		return true;
	}

	return AttrSet->GetStamina() >= RequiredStamina;
}

void UFrontierGameplayAbility::ApplyCost(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);

	if (CostGameplayEffectClass || !ActorInfo || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		return;
	}

	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	const bool bInRecovery = bWasInRecoveryOnPreActivate || ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
	const float TotalStaminaCost = StaminaCost + (bInRecovery ? RecoveryCancelExtraStaminaCost : 0.0f);
	if (TotalStaminaCost <= 0.0f)
	{
		return;
	}

	if (const UFrontierAttributeSet* AttrSet = ASC->GetSet<UFrontierAttributeSet>())
	{
		const float NewStamina = FMath::Clamp(AttrSet->GetStamina() - TotalStaminaCost, 0.0f, AttrSet->GetMaxStamina());
		ASC->SetNumericAttributeBase(UFrontierAttributeSet::GetStaminaAttribute(), NewStamina);

		if (UFrontierAbilitySystemComponent* FrontierASC = Cast<UFrontierAbilitySystemComponent>(ASC))
		{
			FrontierASC->NotifyStaminaConsumed();
		}
	}
}

bool UFrontierGameplayAbility::CheckCooldown(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCooldown(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	if (CooldownGameplayTag.IsValid() && ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		if (ActorInfo->AbilitySystemComponent->HasMatchingGameplayTag(CooldownGameplayTag))
		{
			if (OptionalRelevantTags)
			{
				OptionalRelevantTags->AddTag(CooldownGameplayTag);
			}
			return false;
		}
	}

	return true;
}

void UFrontierGameplayAbility::ApplyCooldown(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCooldown(Handle, ActorInfo, ActivationInfo);

	if (CooldownGameplayEffectClass || !CooldownGameplayTag.IsValid() || CooldownDurationSeconds <= 0.0f)
	{
		return;
	}

	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		if (UFrontierAbilitySystemComponent* FrontierASC = Cast<UFrontierAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()))
		{
			FrontierASC->ApplyTimedLooseEffectTag(nullptr, CooldownGameplayTag, CooldownDurationSeconds);
		}
	}
}

void UFrontierGameplayAbility::AddAbilityAssetTag(const FGameplayTag& InTag)
{
	if (!InTag.IsValid())
	{
		return;
	}

	FGameplayTagContainer UpdatedAssetTags = GetAssetTags();
	UpdatedAssetTags.AddTag(InTag);
	SetAssetTags(UpdatedAssetTags);
}
