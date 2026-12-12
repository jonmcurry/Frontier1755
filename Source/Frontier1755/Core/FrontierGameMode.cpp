// Copyright Frontier1755. All Rights Reserved.

#include "Core/FrontierGameMode.h"

#include "Character/FrontierPlayerCharacter.h"
#include "Core/FrontierHUD.h"

AFrontierGameMode::AFrontierGameMode()
{
	DefaultPawnClass = AFrontierPlayerCharacter::StaticClass();
	HUDClass = AFrontierHUD::StaticClass();
}
