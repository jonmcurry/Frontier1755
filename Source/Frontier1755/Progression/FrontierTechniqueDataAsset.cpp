// Copyright Frontier1755. All Rights Reserved.

#include "Progression/FrontierTechniqueDataAsset.h"

#include "GameplayTagsManager.h"

FPrimaryAssetId UFrontierTechniqueDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(FPrimaryAssetType(TEXT("FrontierTechnique")), GetFName());
}

void UFrontierTechniqueDataAsset::SetTechniqueTagByName(FName InTagName)
{
	TechniqueTag = UGameplayTagsManager::Get().RequestGameplayTag(InTagName, false);
}
