// Copyright Frontier1755. All Rights Reserved.

#include "Animation/Notifies/AnimNotify_ReloadCheckpoint.h"

#include "Combat/FrontierEquipmentComponent.h"
#include "Components/SkeletalMeshComponent.h"

FString UAnimNotify_ReloadCheckpoint::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("Reload Checkpoint [Stage %d]"), CompletedStageIndex);
}

void UAnimNotify_ReloadCheckpoint::Notify(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	AActor* OwnerActor = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (!OwnerActor)
	{
		return;
	}

	if (UFrontierEquipmentComponent* EquipmentComp = OwnerActor->FindComponentByClass<UFrontierEquipmentComponent>())
	{
		EquipmentComp->CommitReloadStage(CompletedStageIndex);
	}
}
