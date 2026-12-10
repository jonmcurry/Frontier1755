// Copyright Frontier1755. All Rights Reserved.

#include "Combat/FrontierWeaponDataAsset.h"

FPrimaryAssetId UFrontierWeaponDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(FPrimaryAssetType(TEXT("FrontierWeapon")), GetFName());
}
