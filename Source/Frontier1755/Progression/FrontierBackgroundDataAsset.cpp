// Copyright Frontier1755. All Rights Reserved.

#include "Progression/FrontierBackgroundDataAsset.h"

#include "GameplayTagsManager.h"

FPrimaryAssetId UFrontierBackgroundDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(FPrimaryAssetType(TEXT("FrontierBackground")), GetFName());
}

void UFrontierBackgroundDataAsset::SetInnateTechniquesByTagNames(const TArray<FName>& InTagNames)
{
	InnateTechniqueTags.Reset();
	for (const FName& TagName : InTagNames)
	{
		const FGameplayTag ResolvedTag = UGameplayTagsManager::Get().RequestGameplayTag(TagName, false);
		if (ResolvedTag.IsValid())
		{
			InnateTechniqueTags.AddTag(ResolvedTag);
		}
	}
}
