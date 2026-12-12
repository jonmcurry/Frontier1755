// Copyright Frontier1755. All Rights Reserved.

#include "Animation/FrontierAnimInstance.h"

#include "AbilitySystemComponent.h"
#include "Character/FrontierCharacterBase.h"
#include "Character/FrontierMovementComponent.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Core/FrontierGameplayTags.h"
#include "GAS/FrontierAttributeSet.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FrontierPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GAS/FrontierAbilitySystemComponent.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#endif

UFrontierAnimInstance::UFrontierAnimInstance()
{
}

void UFrontierAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	RefreshCachedCharacterReferences();
}

void UFrontierAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!CachedFrontierCharacter.IsValid())
	{
		RefreshCachedCharacterReferences();
	}

	SyncCharacterAnimationState(CachedFrontierCharacter.Get(), DeltaSeconds);
}

void UFrontierAnimInstance::RefreshCachedCharacterReferences()
{
	AFrontierCharacterBase* OwningChar = Cast<AFrontierCharacterBase>(TryGetPawnOwner());
	CachedFrontierCharacter = OwningChar;

	if (OwningChar)
	{
		CachedMovementComponent = OwningChar->GetFrontierMovementComponent();
		CachedEquipmentComponent = OwningChar->GetEquipmentComponent();
		CachedASC = OwningChar->GetAbilitySystemComponent();
	}
	else
	{
		CachedMovementComponent.Reset();
		CachedEquipmentComponent.Reset();
		CachedASC.Reset();
	}
}

void UFrontierAnimInstance::SyncCharacterAnimationState(const AFrontierCharacterBase* InCharacter, float DeltaSeconds)
{
	if (!IsValid(InCharacter))
	{
		return;
	}

	const UFrontierMovementComponent* MoveComp = InCharacter->GetFrontierMovementComponent();
	const UFrontierEquipmentComponent* EquipComp = InCharacter->GetEquipmentComponent();
	const UAbilitySystemComponent* ASC = InCharacter->GetAbilitySystemComponent();
	const UFrontierAttributeSet* AttrSet = InCharacter->GetFrontierAttributeSet();

	// 1. Locomotion & 8-Way Strafe Angle
	WorldVelocity = MoveComp ? MoveComp->Velocity : InCharacter->GetVelocity();
	GroundSpeed = WorldVelocity.Size2D();

	if (MoveComp)
	{
		StrafeDirectionDegrees = MoveComp->CalculateStrafeDirectionDegrees();
		bIsFalling = MoveComp->IsFalling();
		bIsInStrafeMode = MoveComp->IsInStrafeMode();
		const bool bHasAcceleration = MoveComp->GetCurrentAcceleration().SizeSquared2D() > KINDA_SMALL_NUMBER;
		bShouldMove = (GroundSpeed > 3.0f) || bHasAcceleration;
	}
	else
	{
		StrafeDirectionDegrees = 0.0f;
		bIsFalling = false;
		bIsInStrafeMode = false;
		bShouldMove = GroundSpeed > 3.0f;
	}

	// 2. Upper-Body AimOffset Delta
	const FRotator AimRot = InCharacter->GetBaseAimRotation();
	const FRotator ActorRot = InCharacter->GetActorRotation();
	const FRotator DeltaRot = (AimRot - ActorRot).GetNormalized();
	AimPitchDegrees = FMath::Clamp(DeltaRot.Pitch, -90.0f, 90.0f);
	AimYawDegrees = FMath::Clamp(DeltaRot.Yaw, -180.0f, 180.0f);

	// 3. GAS Movement & Combat State Tags
	if (ASC)
	{
		bIsSprinting = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Sprinting);
		bIsCrouching = InCharacter->bIsCrouched || ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Crouching);
		bIsVaulting = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Vaulting);
		bIsDodging = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Dodging);

		bIsAiming = InCharacter->IsAiming() || ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming);
		bIsAttacking = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Attacking);
		bIsInComboWindow = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ComboWindow);
		bIsInRecovery = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Recovery);
		bIsBlocking = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking);
		bIsParryWindowActive = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow);
		bIsReloading = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading);
		bIsPostureBroken = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken);
		bIsDead = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead);
	}
	else
	{
		bIsCrouching = InCharacter->bIsCrouched;
		bIsAiming = InCharacter->IsAiming();
	}

	// 4. Active Weapon Pose Overlay & Mastery PlayRate
	if (EquipComp)
	{
		ActiveEquipmentSlot = EquipComp->GetActiveSlot();
		bIsWeaponDrawn = EquipComp->IsWeaponDrawn();
		bIsWeaponSheathed = !bIsWeaponDrawn || (ASC && ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Weapon_Sheathed));

		const FFrontierWeaponInstanceState ActiveState = EquipComp->GetActiveWeaponState();
		CurrentReloadStage = ActiveState.CurrentReloadStage;

		if (const UFrontierWeaponDataAsset* WeaponData = ActiveState.WeaponData)
		{
			bHasEquippedWeapon = true;
			ActiveWeaponCategory = WeaponData->Category;
			bIsFirearmEquipped = WeaponData->bIsFirearm;
		}
		else
		{
			bHasEquippedWeapon = false;
			bIsFirearmEquipped = false;
		}
	}

	ReloadPlayRateMult = AttrSet ? AttrSet->GetReloadSpeedMult() : 1.0f;
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierAnimInstanceStateSyncTest,
	"Frontier1755.Animation.FrontierAnimInstanceStateSync",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierAnimInstanceStateSyncTest::RunTest(const FString& Parameters)
{
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierAnimInstanceTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	PlayerChar->InitializeAbilitySystem();

	UFrontierWeaponDataAsset* LongRifle = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), TEXT("AnimTest_LongRifle"));
	LongRifle->AllowedSlot = EFrontierEquipmentSlot::LongArm;
	LongRifle->Category = EFrontierWeaponCategory::LongRifle;
	LongRifle->bIsFirearm = true;

	UFrontierWeaponDataAsset* Katana = NewObject<UFrontierWeaponDataAsset>(GetTransientPackage(), TEXT("AnimTest_Katana"));
	Katana->AllowedSlot = EFrontierEquipmentSlot::PrimaryMelee;
	Katana->Category = EFrontierWeaponCategory::Blade;
	Katana->bIsFirearm = false;

	UFrontierEquipmentComponent* EquipComp = PlayerChar->GetEquipmentComponent();
	EquipComp->AssignWeaponToSlot(EFrontierEquipmentSlot::LongArm, LongRifle, 2);
	EquipComp->AssignWeaponToSlot(EFrontierEquipmentSlot::PrimaryMelee, Katana, 4);
	EquipComp->EquipSlot(EFrontierEquipmentSlot::LongArm);

	// UAnimInstance has ClassWithin=USkeletalMeshComponent, so outer directly to PlayerChar->GetMesh()
	UFrontierAnimInstance* AnimInst = NewObject<UFrontierAnimInstance>(PlayerChar->GetMesh());
	AnimInst->NativeInitializeAnimation();

	// 1. Simulate right-strafe while aiming with Long Rifle at reload stage 2 and ReloadSpeedMult == 1.30
	PlayerChar->SetAiming(true);
	PlayerChar->GetFrontierMovementComponent()->Velocity = PlayerChar->GetActorRightVector() * 280.0f;
	PlayerChar->GetAbilitySystemComponent()->SetNumericAttributeBase(UFrontierAttributeSet::GetReloadSpeedMultAttribute(), 1.30f);

	AnimInst->NativeUpdateAnimation(0.016f);

	TestTrue(TEXT("GroundSpeed == 280.0 cm/s"), FMath::IsNearlyEqual(AnimInst->GroundSpeed, 280.0f, 0.1f));
	TestTrue(TEXT("8-way StrafeDirectionDegrees == +90 deg (right strafe)"), FMath::IsNearlyEqual(AnimInst->StrafeDirectionDegrees, 90.0f, 0.5f));
	TestTrue(TEXT("bIsAiming synced"), AnimInst->bIsAiming);
	TestTrue(TEXT("bIsInStrafeMode synced"), AnimInst->bIsInStrafeMode);
	TestEqual(TEXT("ActiveWeaponCategory == LongRifle"), AnimInst->ActiveWeaponCategory, EFrontierWeaponCategory::LongRifle);
	TestTrue(TEXT("bIsFirearmEquipped == true"), AnimInst->bIsFirearmEquipped);
	TestEqual(TEXT("CurrentReloadStage == 2"), AnimInst->CurrentReloadStage, 2);
	TestTrue(TEXT("ReloadPlayRateMult == 1.30"), FMath::IsNearlyEqual(AnimInst->ReloadPlayRateMult, 1.30f, 0.01f));

	// 2. Swap to Katana, activate GA_ParryBlock, then sheathe blade and verify combat/stance flags
	PlayerChar->SetAiming(false);
	EquipComp->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);
	PlayerChar->GetFrontierAbilitySystemComponent()->AbilityInputTagPressed(FrontierGameplayTags::Input_Action_ParryBlock);

	AnimInst->NativeUpdateAnimation(0.016f);
	TestEqual(TEXT("ActiveWeaponCategory == Blade"), AnimInst->ActiveWeaponCategory, EFrontierWeaponCategory::Blade);
	TestTrue(TEXT("bIsBlocking synced during GA_ParryBlock"), AnimInst->bIsBlocking);
	TestTrue(TEXT("bIsParryWindowActive synced during GA_ParryBlock"), AnimInst->bIsParryWindowActive);

	// Trigger posture break -> cancels GA_ParryBlock and sets bIsPostureBroken
	PlayerChar->GetFrontierAbilitySystemComponent()->TriggerPostureBreak();
	EquipComp->SheatheActiveWeapon();

	AnimInst->NativeUpdateAnimation(0.016f);
	TestTrue(TEXT("bIsPostureBroken synced"), AnimInst->bIsPostureBroken);
	TestFalse(TEXT("bIsBlocking cleared on posture break"), AnimInst->bIsBlocking);
	TestFalse(TEXT("bIsWeaponDrawn == false when sheathed"), AnimInst->bIsWeaponDrawn);
	TestTrue(TEXT("bIsWeaponSheathed == true when sheathed"), AnimInst->bIsWeaponSheathed);

	TempWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
