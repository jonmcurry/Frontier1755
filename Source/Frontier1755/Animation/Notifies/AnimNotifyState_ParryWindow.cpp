// Copyright Frontier1755. All Rights Reserved.

#include "Animation/Notifies/AnimNotifyState_ParryWindow.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "GAS/FrontierAbilitySystemComponent.h"
#include "GAS/FrontierAttributeSet.h"

FString UAnimNotifyState_ParryWindow::GetNotifyName_Implementation() const
{
	return TEXT("Frontier Parry Window");
}

void UAnimNotifyState_ParryWindow::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	AActor* OwnerActor = MeshComp ? MeshComp->GetOwner() : nullptr;
	UAbilitySystemComponent* OwnerASC = OwnerActor ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor) : nullptr;
	if (!OwnerASC)
	{
		return;
	}

	if (!OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow))
	{
		OwnerASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow);
	}
}

void UAnimNotifyState_ParryWindow::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	AActor* OwnerActor = MeshComp ? MeshComp->GetOwner() : nullptr;
	UAbilitySystemComponent* OwnerASC = OwnerActor ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor) : nullptr;
	if (OwnerASC)
	{
		OwnerASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow);

		float ParryBonusSeconds = 0.0f;
		if (const UFrontierAttributeSet* AttrSet = OwnerASC->GetSet<UFrontierAttributeSet>())
		{
			ParryBonusSeconds = AttrSet->GetParryWindowBonus();
		}

		if (ParryBonusSeconds > KINDA_SMALL_NUMBER &&
			!OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
		{
			if (UFrontierAbilitySystemComponent* FrontierASC = Cast<UFrontierAbilitySystemComponent>(OwnerASC))
			{
				FrontierASC->ApplyTimedLooseEffectTag(nullptr, FrontierGameplayTags::State_Combat_ParryWindow, ParryBonusSeconds);
			}
		}
	}

	Super::NotifyEnd(MeshComp, Animation, EventReference);
}
