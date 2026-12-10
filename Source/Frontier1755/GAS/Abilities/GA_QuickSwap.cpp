// Copyright Frontier1755. All Rights Reserved.

#include "GAS/Abilities/GA_QuickSwap.h"

#include "AbilitySystemComponent.h"
#include "Character/FrontierCharacterBase.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Core/FrontierGameplayTags.h"
#include "GameFramework/Character.h"

UGA_QuickSwap::UGA_QuickSwap()
{
	StartupInputTag = FrontierGameplayTags::Input_Action_QuickSwap;
	AddAbilityAssetTag(FrontierGameplayTags::Input_Action_QuickSwap);

	StaminaCost = 0.0f;

	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Movement_Dodging);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_PostureBroken);
	ActivationBlockedTags.AddTag(FrontierGameplayTags::State_Combat_Dead);

	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Reloading);
	CancelAbilitiesWithTag.AddTag(FrontierGameplayTags::State_Combat_Aiming);
}

bool UGA_QuickSwap::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const AActor* AvatarActor = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	const UFrontierEquipmentComponent* EquipmentComp = AvatarActor ? AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>() : nullptr;
	return EquipmentComp != nullptr;
}

void UGA_QuickSwap::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AActor* AvatarActor = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UFrontierEquipmentComponent* EquipmentComp = AvatarActor ? AvatarActor->FindComponentByClass<UFrontierEquipmentComponent>() : nullptr;
	if (!AvatarActor || !EquipmentComp || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (AFrontierCharacterBase* FrontierChar = Cast<AFrontierCharacterBase>(AvatarActor))
	{
		FrontierChar->SetAiming(false);
	}

	if (ActorInfo->AbilitySystemComponent.IsValid())
	{
		UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Reloading);
		}
		if (ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming))
		{
			ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Aiming);
		}
	}

	const bool bSwapped = EquipmentComp->QuickSwapToPreviousSlot();
	if (!bSwapped)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (const UFrontierWeaponDataAsset* NewWeaponData = EquipmentComp->GetActiveWeaponData())
	{
		if (NewWeaponData->EquipMontage)
		{
			if (ACharacter* AvatarCharacter = Cast<ACharacter>(AvatarActor))
			{
				AvatarCharacter->PlayAnimMontage(NewWeaponData->EquipMontage);
			}
		}
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
