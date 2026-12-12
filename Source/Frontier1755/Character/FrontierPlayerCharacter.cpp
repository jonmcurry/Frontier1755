// Copyright Frontier1755. All Rights Reserved.

#include "Character/FrontierPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Character/FrontierInputBufferComponent.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Core/FrontierGameplayTags.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GAS/FrontierAbilitySystemComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "Progression/FrontierCampfireActor.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FrontierMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GAS/FrontierAttributeSet.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#endif

AFrontierPlayerCharacter::AFrontierPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	Faction = EFrontierFaction::Player;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = DefaultTargetArmLength;
	CameraBoom->SocketOffset = DefaultSocketOffset;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(DefaultFOV);

	InputBufferComponent = CreateDefaultSubobject<UFrontierInputBufferComponent>(TEXT("InputBufferComponent"));
}

void AFrontierPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateDynamicCameraRig(DeltaSeconds);
}

void AFrontierPlayerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();

	if (!IMC_Default)
	{
		return;
	}

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				InputSubsystem->AddMappingContext(IMC_Default, DefaultMappingPriority);
			}
		}
	}
}

void AFrontierPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		return;
	}

	if (IA_Move)
	{
		EnhancedInput->BindAction(IA_Move, ETriggerEvent::Triggered, this, &AFrontierPlayerCharacter::Input_Move);
	}
	if (IA_Look)
	{
		EnhancedInput->BindAction(IA_Look, ETriggerEvent::Triggered, this, &AFrontierPlayerCharacter::Input_Look);
	}
	if (IA_Sprint)
	{
		EnhancedInput->BindAction(IA_Sprint, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_SprintStarted);
		EnhancedInput->BindAction(IA_Sprint, ETriggerEvent::Completed, this, &AFrontierPlayerCharacter::Input_SprintCompleted);
		EnhancedInput->BindAction(IA_Sprint, ETriggerEvent::Canceled, this, &AFrontierPlayerCharacter::Input_SprintCompleted);
	}
	if (IA_JumpVault)
	{
		EnhancedInput->BindAction(IA_JumpVault, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_JumpVaultStarted);
		EnhancedInput->BindAction(IA_JumpVault, ETriggerEvent::Completed, this, &AFrontierPlayerCharacter::Input_JumpVaultCompleted);
	}
	if (IA_Crouch)
	{
		EnhancedInput->BindAction(IA_Crouch, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_CrouchTriggered);
	}
	if (IA_Dodge)
	{
		EnhancedInput->BindAction(IA_Dodge, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_DodgeStarted);
	}
	if (IA_Aim)
	{
		EnhancedInput->BindAction(IA_Aim, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_AimStarted);
		EnhancedInput->BindAction(IA_Aim, ETriggerEvent::Completed, this, &AFrontierPlayerCharacter::Input_AimCompleted);
		EnhancedInput->BindAction(IA_Aim, ETriggerEvent::Canceled, this, &AFrontierPlayerCharacter::Input_AimCompleted);
	}
	if (IA_PrimaryAction)
	{
		EnhancedInput->BindAction(IA_PrimaryAction, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_PrimaryActionStarted);
		EnhancedInput->BindAction(IA_PrimaryAction, ETriggerEvent::Completed, this, &AFrontierPlayerCharacter::Input_PrimaryActionCompleted);
		EnhancedInput->BindAction(IA_PrimaryAction, ETriggerEvent::Canceled, this, &AFrontierPlayerCharacter::Input_PrimaryActionCompleted);
	}
	if (IA_HeavyAttack)
	{
		EnhancedInput->BindAction(IA_HeavyAttack, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_HeavyAttackStarted);
		EnhancedInput->BindAction(IA_HeavyAttack, ETriggerEvent::Completed, this, &AFrontierPlayerCharacter::Input_HeavyAttackCompleted);
		EnhancedInput->BindAction(IA_HeavyAttack, ETriggerEvent::Canceled, this, &AFrontierPlayerCharacter::Input_HeavyAttackCompleted);
	}
	if (IA_ParryBlock)
	{
		EnhancedInput->BindAction(IA_ParryBlock, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_ParryBlockStarted);
		EnhancedInput->BindAction(IA_ParryBlock, ETriggerEvent::Completed, this, &AFrontierPlayerCharacter::Input_ParryBlockCompleted);
		EnhancedInput->BindAction(IA_ParryBlock, ETriggerEvent::Canceled, this, &AFrontierPlayerCharacter::Input_ParryBlockCompleted);
	}
	if (IA_Reload)
	{
		EnhancedInput->BindAction(IA_Reload, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_ReloadStarted);
	}
	if (IA_Slot1)
	{
		EnhancedInput->BindAction(IA_Slot1, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_EquipSlot1);
	}
	if (IA_Slot2)
	{
		EnhancedInput->BindAction(IA_Slot2, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_EquipSlot2);
	}
	if (IA_Slot3)
	{
		EnhancedInput->BindAction(IA_Slot3, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_EquipSlot3);
	}
	if (IA_Slot4)
	{
		EnhancedInput->BindAction(IA_Slot4, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_EquipSlot4);
	}
	if (IA_SoftLock)
	{
		EnhancedInput->BindAction(IA_SoftLock, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_SoftLockTriggered);
	}
	if (IA_QuickSwap)
	{
		EnhancedInput->BindAction(IA_QuickSwap, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_QuickSwapStarted);
	}
	if (IA_Interact)
	{
		EnhancedInput->BindAction(IA_Interact, ETriggerEvent::Started, this, &AFrontierPlayerCharacter::Input_InteractStarted);
	}
}

void AFrontierPlayerCharacter::UpdateDynamicCameraRig(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f)
	{
		return;
	}

	const bool bAimActive = IsAiming() ||
		(AbilitySystemComponent && AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming));

	const float DesiredArmLength = bAimActive ? AimTargetArmLength : DefaultTargetArmLength;
	const float DesiredFOV = bAimActive ? AimFOV : DefaultFOV;
	const FVector DesiredSocketOffset = bAimActive ? AimSocketOffset : DefaultSocketOffset;

	if (CameraBoom)
	{
		CameraBoom->TargetArmLength = FMath::FInterpTo(
			CameraBoom->TargetArmLength,
			DesiredArmLength,
			DeltaSeconds,
			CameraAimInterpSpeed);

		CameraBoom->SocketOffset = FMath::VInterpTo(
			CameraBoom->SocketOffset,
			DesiredSocketOffset,
			DeltaSeconds,
			CameraAimInterpSpeed);
	}

	if (FollowCamera)
	{
		const float NewFOV = FMath::FInterpTo(
			FollowCamera->FieldOfView,
			DesiredFOV,
			DeltaSeconds,
			CameraAimInterpSpeed);
		FollowCamera->SetFieldOfView(NewFOV);
	}
}

void AFrontierPlayerCharacter::Input_Move(const FInputActionValue& Value)
{
	if (!Controller)
	{
		return;
	}

	const FVector2D MovementVector = Value.Get<FVector2D>();
	const FRotator ControlRot = Controller->GetControlRotation();
	const FRotator YawRot(0.0f, ControlRot.Yaw, 0.0f);

	const FVector ForwardDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector RightDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);

	AddMovementInput(ForwardDir, MovementVector.Y);
	AddMovementInput(RightDir, MovementVector.X);
}

void AFrontierPlayerCharacter::Input_Look(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	AddControllerYawInput(LookAxisVector.X);
	AddControllerPitchInput(LookAxisVector.Y);
}

void AFrontierPlayerCharacter::Input_SprintStarted(const FInputActionValue& Value)
{
	StartSprinting();
}

void AFrontierPlayerCharacter::Input_SprintCompleted(const FInputActionValue& Value)
{
	StopSprinting();
}

void AFrontierPlayerCharacter::Input_JumpVaultStarted(const FInputActionValue& Value)
{
	HandleJumpOrVault();
}

void AFrontierPlayerCharacter::Input_JumpVaultCompleted(const FInputActionValue& Value)
{
	StopJumping();
}

void AFrontierPlayerCharacter::Input_CrouchTriggered(const FInputActionValue& Value)
{
	if (bIsCrouched)
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}

void AFrontierPlayerCharacter::Input_DodgeStarted(const FInputActionValue& Value)
{
	if (InputBufferComponent)
	{
		InputBufferComponent->HandleActionInput(FrontierGameplayTags::Input_Action_Dodge);
	}
	else if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagPressed(FrontierGameplayTags::Input_Action_Dodge);
	}
}

void AFrontierPlayerCharacter::Input_AimStarted(const FInputActionValue& Value)
{
	SetAiming(true);
}

void AFrontierPlayerCharacter::Input_AimCompleted(const FInputActionValue& Value)
{
	SetAiming(false);
}

void AFrontierPlayerCharacter::Input_PrimaryActionStarted(const FInputActionValue& Value)
{
	if (InputBufferComponent)
	{
		InputBufferComponent->HandleActionInput(FrontierGameplayTags::Input_Action_Primary);
	}
	else if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagPressed(FrontierGameplayTags::Input_Action_Primary);
	}
}

void AFrontierPlayerCharacter::Input_PrimaryActionCompleted(const FInputActionValue& Value)
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagReleased(FrontierGameplayTags::Input_Action_Primary);
	}
}

void AFrontierPlayerCharacter::Input_HeavyAttackStarted(const FInputActionValue& Value)
{
	if (InputBufferComponent)
	{
		InputBufferComponent->HandleActionInput(FrontierGameplayTags::Input_Action_Heavy);
	}
	else if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagPressed(FrontierGameplayTags::Input_Action_Heavy);
	}
}

void AFrontierPlayerCharacter::Input_HeavyAttackCompleted(const FInputActionValue& Value)
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagReleased(FrontierGameplayTags::Input_Action_Heavy);
	}
}

void AFrontierPlayerCharacter::Input_ParryBlockStarted(const FInputActionValue& Value)
{
	if (InputBufferComponent)
	{
		InputBufferComponent->HandleActionInput(FrontierGameplayTags::Input_Action_ParryBlock);
	}
	else if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagPressed(FrontierGameplayTags::Input_Action_ParryBlock);
	}
}

void AFrontierPlayerCharacter::Input_ParryBlockCompleted(const FInputActionValue& Value)
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagReleased(FrontierGameplayTags::Input_Action_ParryBlock);
	}
}

void AFrontierPlayerCharacter::Input_ReloadStarted(const FInputActionValue& Value)
{
	// When holding a melee weapon that does not use ranged reloads, R toggles Sheathe / Draw (enabling Iaijutsu stance)
	if (EquipmentComponent)
	{
		if (const UFrontierWeaponDataAsset* ActiveWeapon = EquipmentComponent->GetActiveWeaponData())
		{
			const bool bUsesReload = ActiveWeapon->bIsFirearm || (ActiveWeapon->Category == EFrontierWeaponCategory::Bow);
			if (!bUsesReload)
			{
				const bool bBusyInCombat = AbilitySystemComponent && (
					AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking) ||
					AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery) ||
					AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking) ||
					AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Dodging) ||
					AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken) ||
					AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead));

				if (!bBusyInCombat)
				{
					if (EquipmentComponent->IsWeaponDrawn())
					{
						EquipmentComponent->SheatheActiveWeapon();
					}
					else
					{
						EquipmentComponent->DrawActiveWeapon();
					}
				}
				return;
			}
		}
	}

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagPressed(FrontierGameplayTags::Input_Action_Reload);
	}
}

void AFrontierPlayerCharacter::Input_EquipSlot1(const FInputActionValue& Value)
{
	HandleDirectEquipSlotInput(EFrontierEquipmentSlot::LongArm);
}

void AFrontierPlayerCharacter::Input_EquipSlot2(const FInputActionValue& Value)
{
	HandleDirectEquipSlotInput(EFrontierEquipmentSlot::Sidearm);
}

void AFrontierPlayerCharacter::Input_EquipSlot3(const FInputActionValue& Value)
{
	HandleDirectEquipSlotInput(EFrontierEquipmentSlot::PrimaryMelee);
}

void AFrontierPlayerCharacter::Input_EquipSlot4(const FInputActionValue& Value)
{
	HandleDirectEquipSlotInput(EFrontierEquipmentSlot::Utility);
}

void AFrontierPlayerCharacter::Input_SoftLockTriggered(const FInputActionValue& Value)
{
	SetSoftLockActive(!IsSoftLockActive());
}

void AFrontierPlayerCharacter::Input_QuickSwapStarted(const FInputActionValue& Value)
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AbilityInputTagPressed(FrontierGameplayTags::Input_Action_QuickSwap);
	}
}

void AFrontierPlayerCharacter::Input_InteractStarted(const FInputActionValue& Value)
{
	TryInteractWithNearbyCampfire(true);
}

bool AFrontierPlayerCharacter::TryInteractWithNearbyCampfire(bool bCycleNextBackground)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	AFrontierCampfireActor* ClosestCampfire = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();

	for (TActorIterator<AFrontierCampfireActor> It(World); It; ++It)
	{
		AFrontierCampfireActor* Campfire = *It;
		if (!IsValid(Campfire))
		{
			continue;
		}

		const float MaxReach = Campfire->InteractionRadiusCm + 50.0f;
		const float DistSq = FVector::DistSquared(GetActorLocation(), Campfire->GetActorLocation());
		if (DistSq <= FMath::Square(MaxReach) && DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			ClosestCampfire = Campfire;
		}
	}

	if (!ClosestCampfire)
	{
		return false;
	}

	if (bCycleNextBackground && ClosestCampfire->GetBackgroundPresetCount() > 0)
	{
		return ClosestCampfire->CycleAndApplyNextBackground(this) != nullptr;
	}

	return ClosestCampfire->InteractWithCampfire(this);
}

void AFrontierPlayerCharacter::HandleDirectEquipSlotInput(EFrontierEquipmentSlot TargetSlot)
{
	if (!EquipmentComponent || !EquipmentComponent->HasWeaponInSlot(TargetSlot))
	{
		return;
	}

	if (AbilitySystemComponent)
	{
		if (AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Dodging) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
		{
			return;
		}

		if (EquipmentComponent->GetActiveSlot() != TargetSlot)
		{
			SetAiming(false);
			FGameplayTagContainer CancelTags;
			CancelTags.AddTag(FrontierGameplayTags::State_Combat_Reloading);
			CancelTags.AddTag(FrontierGameplayTags::State_Combat_Aiming);
			AbilitySystemComponent->CancelFrontierAbilitiesMatchingStateTags(CancelTags);
		}
	}

	EquipmentComponent->EquipSlot(TargetSlot);
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierAimCameraAndStrafeTest,
	"Frontier1755.Milestone2.AimCameraAndStrafeInterpolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierAimCameraAndStrafeTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM2AimTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	PlayerChar->InitializeAbilitySystem();

	UFrontierMovementComponent* MoveComp = PlayerChar->GetFrontierMovementComponent();
	USpringArmComponent* Boom = PlayerChar->GetCameraBoom();
	UCameraComponent* Camera = PlayerChar->GetFollowCamera();

	TestFalse(TEXT("Initially not in 8-way strafe"), MoveComp->IsInStrafeMode());
	TestTrue(TEXT("Initially orienting rotation to movement"), MoveComp->bOrientRotationToMovement);
	TestEqual(TEXT("Initial SpringArm length == 300 cm"), Boom->TargetArmLength, 300.0f);
	TestEqual(TEXT("Initial Camera FOV == 90 deg"), Camera->FieldOfView, 90.0f);

	// Hold Aim
	PlayerChar->SetAiming(true);
	TestTrue(TEXT("Aiming switches movement to 8-way strafe"), MoveComp->IsInStrafeMode());
	TestFalse(TEXT("8-way strafe disables bOrientRotationToMovement"), MoveComp->bOrientRotationToMovement);
	TestTrue(TEXT("8-way strafe enables bUseControllerDesiredRotation"), MoveComp->bUseControllerDesiredRotation);
	TestTrue(TEXT("State.Combat.Aiming granted on ASC"), PlayerChar->GetAbilitySystemComponent()->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming));

	// Verify smooth mid-transition interpolation
	PlayerChar->UpdateDynamicCameraRig(0.05f);
	TestTrue(TEXT("SpringArm smoothly interpolating between 300 and 135 cm"), Boom->TargetArmLength < 300.0f && Boom->TargetArmLength > 135.0f);
	TestTrue(TEXT("Camera FOV smoothly interpolating between 90 and 62 deg"), Camera->FieldOfView < 90.0f && Camera->FieldOfView > 62.0f);

	// Step simulation to steady state
	for (int32 Step = 0; Step < 80; ++Step)
	{
		PlayerChar->UpdateDynamicCameraRig(0.016f);
	}

	TestTrue(TEXT("SpringArm converged to 135 cm"), FMath::IsNearlyEqual(Boom->TargetArmLength, 135.0f, 0.05f));
	TestTrue(TEXT("Camera FOV converged to 62 deg"), FMath::IsNearlyEqual(Camera->FieldOfView, 62.0f, 0.05f));

	TempWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierJumpVaultVsOpenGroundTest,
	"Frontier1755.Milestone2.JumpVaultDetectionVsOpenGround",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierJumpVaultVsOpenGroundTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM2VaultTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	// Default capsule half-height is 88 cm -> spawn at Z = 88 so FeetZ = 0
	AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(0.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	PlayerChar->InitializeAbilitySystem();

	// 1. Open ground: JumpVault must trigger normal jump, NOT GA_Vault
	const bool bVaultedOpenGround = PlayerChar->HandleJumpOrVault();
	TestFalse(TEXT("Open ground does not trigger GA_Vault"), bVaultedOpenGround);
	TestFalse(TEXT("State.Movement.Vaulting inactive in open ground"), PlayerChar->GetAbilitySystemComponent()->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Vaulting));
	TestTrue(TEXT("Open ground triggers normal Jump()"), PlayerChar->bPressedJump);
	PlayerChar->StopJumping();

	// 2. Spawn a 90 cm high greybox log within 120 cm ahead of capsule front
	// Capsule radius = 34 cm; log centered at X = 124 with half-depth 30 -> front face at X = 94 (60 cm from capsule front, <= 120 cm)
	AActor* GreyboxLog = TempWorld->SpawnActor<AActor>(FVector(124.0f, 0.0f, 45.0f), FRotator::ZeroRotator);
	UBoxComponent* LogBox = NewObject<UBoxComponent>(GreyboxLog, TEXT("GreyboxLogBox"));
	LogBox->InitBoxExtent(FVector(30.0f, 100.0f, 45.0f)); // Total height = 90 cm (Z: 0..90)
	LogBox->SetCollisionProfileName(TEXT("BlockAll"));
	LogBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GreyboxLog->SetRootComponent(LogBox);
	LogBox->RegisterComponent();
	GreyboxLog->SetActorLocation(FVector(124.0f, 0.0f, 45.0f));

	const bool bVaultedLog = PlayerChar->HandleJumpOrVault();
	TestTrue(TEXT("Pressing JumpVault within 120 cm of 90 cm log triggers GA_Vault"), bVaultedLog);
	TestTrue(TEXT("State.Movement.Vaulting active during vault"), PlayerChar->GetAbilitySystemComponent()->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Vaulting));
	TestFalse(TEXT("Normal Jump() not pressed when GA_Vault activates"), PlayerChar->bPressedJump);
	TestEqual(TEXT("GA_Vault deducted 15 Stamina (100 -> 85)"), PlayerChar->GetFrontierAttributeSet()->GetStamina(), 85.0f);

	TempWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierInputBufferDodgeOnRecoveryTest,
	"Frontier1755.Milestone2.InputBufferDodgeOnRecoveryFrame1",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierInputBufferDodgeOnRecoveryTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierM2BufferTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	PlayerChar->InitializeAbilitySystem();

	UAbilitySystemComponent* ASC = PlayerChar->GetAbilitySystemComponent();
	UFrontierInputBufferComponent* InputBuffer = PlayerChar->GetInputBufferComponent();
	InputBuffer->BindToAbilitySystem(ASC);

	// Enter active melee attack swing frames
	TempWorld->TimeSeconds = 1.0;
	ASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Attacking);

	// Press Dodge 0.15s before attack transitions to recovery (inside 0.18s buffer window)
	const bool bImmediateActivation = InputBuffer->HandleActionInput(FrontierGameplayTags::Input_Action_Dodge);
	TestFalse(TEXT("GA_Dodge blocked during active attack frames"), bImmediateActivation);
	TestFalse(TEXT("Not dodging while State.Combat.Attacking is active"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Dodging));
	TestEqual(TEXT("Input.Action.Dodge buffered in UFrontierInputBufferComponent"), InputBuffer->GetBufferedInputTag(), FrontierGameplayTags::Input_Action_Dodge.GetTag());

	// Advance 0.15s to Frame 1 of recovery: State.Combat.Recovery begins and State.Combat.Attacking ends
	TempWorld->TimeSeconds = 1.15;
	ASC->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
	ASC->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Attacking);

	// Verify GA_Dodge executed synchronously on Frame 1 of recovery and consumed 22 + 10 = 32 Stamina
	TestTrue(TEXT("GA_Dodge executed on Frame 1 of recovery via InputBuffer"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Dodging));
	TestFalse(TEXT("State.Combat.Recovery cancelled by GA_Dodge"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery));
	TestFalse(TEXT("InputBuffer cleared after flushing GA_Dodge"), InputBuffer->HasValidBufferedInput());
	TestEqual(TEXT("Stamina reflects 22 base + 10 recovery-cancel cost (100 -> 68)"), PlayerChar->GetFrontierAttributeSet()->GetStamina(), 68.0f);

	TempWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
