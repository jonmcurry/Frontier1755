// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FrontierGameMode.generated.h"

/**
 * Canonical C++ GameMode base class for Frontier1755 (01_SYSTEM_ARCHITECTURE.md Core/).
 * Defaults to AFrontierPlayerCharacter and AFrontierHUD (subclassed by BP_FrontierGameMode).
 */
UCLASS()
class FRONTIER1755_API AFrontierGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFrontierGameMode();
};
