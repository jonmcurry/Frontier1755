// Copyright Frontier1755. All Rights Reserved.

#include "Animation/Notifies/AnimNotifyState_ComboWindow.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Character/FrontierInputBufferComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/FrontierGameplayTags.h"

FString UAnimNotifyState_ComboWindow::GetNotifyName_Implementation() const
{
	return TEXT("Frontier Combo Window");
}

void UAnimNotifyState_ComboWindow::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	AActor* OwnerActor = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (!OwnerActor)
	{
		return;
	}

	if (UAbilitySystemComponent* OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor))
	{
		if (!OwnerASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow))
		{
			OwnerASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow);
		}
	}

	if (UFrontierInputBufferComponent* InputBuffer = OwnerActor->FindComponentByClass<UFrontierInputBufferComponent>())
	{
		InputBuffer->ConsumeAndFlushBuffer();
	}
}

void UAnimNotifyState_ComboWindow::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	if (AActor* OwnerActor = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (UAbilitySystemComponent* OwnerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor))
		{
			OwnerASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow);
		}
	}

	Super::NotifyEnd(MeshComp, Animation, EventReference);
}
