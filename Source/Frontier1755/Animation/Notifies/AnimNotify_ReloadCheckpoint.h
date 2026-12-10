// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_ReloadCheckpoint.generated.h"

/**
 * Commits a completed reload checkpoint (1..4) onto the character's UFrontierEquipmentComponent.
 * Mandatory ReloadMontage section names: Reload_Stage1, Reload_Stage2, Reload_Stage3, Reload_Stage4, Misfire_Recover.
 */
UCLASS(meta = (DisplayName = "Frontier Reload Checkpoint"))
class FRONTIER1755_API UAnimNotify_ReloadCheckpoint : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;

	virtual void Notify(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Frontier|Reload", meta = (ClampMin = "1", ClampMax = "4"))
	int32 CompletedStageIndex = 1;
};
