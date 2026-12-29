// Copyright Frontier1755. All Rights Reserved.

#include "Character/FrontierCharacterBase.h"

#include "Abilities/GameplayAbility.h"
#include "Character/FrontierMovementComponent.h"
#include "Combat/FrontierBallisticsComponent.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "GroomComponent.h"
#include "GAS/Abilities/GA_Dodge.h"
#include "GAS/Abilities/GA_FireRanged.h"
#include "GAS/Abilities/GA_IaijutsuDraw.h"
#include "GAS/Abilities/GA_MeleeHeavy.h"
#include "GAS/Abilities/GA_MeleePrimary.h"
#include "GAS/Abilities/GA_ParryBlock.h"
#include "GAS/Abilities/GA_QuickSwap.h"
#include "GAS/Abilities/GA_ReloadStaged.h"
#include "GAS/Abilities/GA_Vault.h"
#include "GAS/FrontierAbilitySystemComponent.h"
#include "GAS/FrontierAttributeSet.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GameplayEffect.h"
#include "MotionWarpingComponent.h"
#include "Progression/FrontierMasteryComponent.h"

AFrontierCharacterBase::AFrontierCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFrontierMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	AbilitySystemComponent = CreateDefaultSubobject<UFrontierAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AttributeSet = CreateDefaultSubobject<UFrontierAttributeSet>(TEXT("AttributeSet"));
	EquipmentComponent = CreateDefaultSubobject<UFrontierEquipmentComponent>(TEXT("EquipmentComponent"));
	BallisticsComponent = CreateDefaultSubobject<UFrontierBallisticsComponent>(TEXT("BallisticsComponent"));
	MasteryComponent = CreateDefaultSubobject<UFrontierMasteryComponent>(TEXT("MasteryComponent"));
	MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComponent"));

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Trace_WeaponMelee, ECR_Ignore);
		Capsule->SetCollisionResponseToChannel(ECC_Trace_Ballistics, ECR_Ignore);
		Capsule->SetCollisionResponseToChannel(ECC_Obj_FoliageStealth, ECR_Overlap);
	}

	if (USkeletalMeshComponent* CharacterMesh = GetMesh())
	{
		CharacterMesh->SetCollisionResponseToChannel(ECC_Trace_WeaponMelee, ECR_Block);
		CharacterMesh->SetCollisionResponseToChannel(ECC_Trace_Ballistics, ECR_Block);
	}

	FallbackCombatHitbox = CreateDefaultSubobject<UCapsuleComponent>(TEXT("FallbackCombatHitbox"));
	FallbackCombatHitbox->SetupAttachment(RootComponent);
	FallbackCombatHitbox->InitCapsuleSize(24.0f, 76.0f);
	FallbackCombatHitbox->SetCollisionObjectType(ECC_PhysicsBody);
	FallbackCombatHitbox->SetCollisionResponseToAllChannels(ECR_Ignore);
	FallbackCombatHitbox->SetCollisionResponseToChannel(ECC_Trace_WeaponMelee, ECR_Block);
	FallbackCombatHitbox->SetCollisionResponseToChannel(ECC_Trace_Ballistics, ECR_Block);
	FallbackCombatHitbox->SetGenerateOverlapEvents(false);
	RefreshCombatHitboxCollision();

	// Modular hyperrealistic MetaHuman visual assembly (follows GetMesh() optical mocap automatically)
	MetaHumanFaceMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MetaHumanFaceMesh"));
	MetaHumanFaceMesh->SetupAttachment(GetMesh());
	MetaHumanFaceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MetaHumanFaceMesh->SetGenerateOverlapEvents(false);

	MetaHumanOutfitMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MetaHumanOutfitMesh"));
	MetaHumanOutfitMesh->SetupAttachment(GetMesh());
	MetaHumanOutfitMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MetaHumanOutfitMesh->SetGenerateOverlapEvents(false);

	auto CreateFaceGroom = [this](const TCHAR* CompName) -> UGroomComponent*
	{
		UGroomComponent* Groom = CreateDefaultSubobject<UGroomComponent>(CompName);
		Groom->SetupAttachment(MetaHumanFaceMesh);
		Groom->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Groom->SetGenerateOverlapEvents(false);
		return Groom;
	};
	MetaHumanHairGroom = CreateFaceGroom(TEXT("MetaHumanHairGroom"));
	MetaHumanBeardGroom = CreateFaceGroom(TEXT("MetaHumanBeardGroom"));
	MetaHumanEyebrowsGroom = CreateFaceGroom(TEXT("MetaHumanEyebrowsGroom"));
	MetaHumanEyelashesGroom = CreateFaceGroom(TEXT("MetaHumanEyelashesGroom"));

	ColonialHatMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ColonialHatMesh"));
	ColonialHatMesh->SetupAttachment(GetMesh());
	ColonialHatMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ColonialHatMesh->SetGenerateOverlapEvents(false);
}

void AFrontierCharacterBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshMetaHumanAttachment();
}

UAbilitySystemComponent* AFrontierCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AFrontierCharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitializeAbilitySystem();
}

void AFrontierCharacterBase::BeginPlay()
{
	Super::BeginPlay();
	RefreshCombatHitboxCollision();
	RefreshMetaHumanAttachment();
	InitializeAbilitySystem();
}

void AFrontierCharacterBase::RefreshMetaHumanAttachment()
{
	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (!BodyMesh)
	{
		return;
	}

	if (MetaHumanFaceMesh && MetaHumanFaceMesh->GetSkeletalMeshAsset() != nullptr)
	{
		// When ABP_Face is assigned, ABP_Face copies BodyMesh pose while preserving all FACIAL_* skull bones for Hair/Beard grooms.
		if (MetaHumanFaceMesh->AnimClass == nullptr)
		{
			MetaHumanFaceMesh->SetLeaderPoseComponent(BodyMesh, true);
		}
		else
		{
			MetaHumanFaceMesh->SetLeaderPoseComponent(nullptr);
		}
	}

	if (MetaHumanOutfitMesh && MetaHumanOutfitMesh->GetSkeletalMeshAsset() != nullptr)
	{
		MetaHumanOutfitMesh->SetLeaderPoseComponent(BodyMesh, true);
	}

	if (ColonialHatMesh && ColonialHatMesh->GetStaticMesh() != nullptr && BodyMesh->DoesSocketExist(TEXT("head")))
	{
		ColonialHatMesh->AttachToComponent(BodyMesh, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
	}
}

void AFrontierCharacterBase::RefreshCombatHitboxCollision()
{
	if (!FallbackCombatHitbox)
	{
		return;
	}

	const bool bHasSkeletalAsset = (GetMesh() != nullptr) && (GetMesh()->GetSkeletalMeshAsset() != nullptr);
	FallbackCombatHitbox->SetCollisionEnabled(bHasSkeletalAsset ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
}

void AFrontierCharacterBase::InitializeAbilitySystem()
{
	if (!AbilitySystemComponent)
	{
		return;
	}

	if (AttributeSet && !AbilitySystemComponent->GetSpawnedAttributes().Contains(AttributeSet))
	{
		AbilitySystemComponent->AddAttributeSetSubobject(AttributeSet.Get());
	}

	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	if (bAbilitiesInitialized || !HasAuthority())
	{
		return;
	}

	bAbilitiesInitialized = true;

	auto GrantAbilityClass = [this](TSubclassOf<UGameplayAbility> AbilityClass)
	{
		if (!AbilityClass)
		{
			return;
		}

		FGameplayAbilitySpec Spec(AbilityClass, 1, INDEX_NONE, this);
		if (const UFrontierGameplayAbility* FrontierCDO = Cast<UFrontierGameplayAbility>(AbilityClass->GetDefaultObject()))
		{
			if (FrontierCDO->StartupInputTag.IsValid())
			{
				Spec.GetDynamicSpecSourceTags().AddTag(FrontierCDO->StartupInputTag);
			}
		}
		AbilitySystemComponent->GiveAbility(Spec);
	};

	auto HasStartupAbilitySubclass = [this](UClass* NativeAbilityClass) -> bool
	{
		if (!NativeAbilityClass)
		{
			return false;
		}
		for (const TSubclassOf<UGameplayAbility>& ConfiguredClass : StartupAbilities)
		{
			if (ConfiguredClass && ConfiguredClass->IsChildOf(NativeAbilityClass))
			{
				return true;
			}
		}
		return false;
	};

	if (bGrantDefaultLocomotionAbilities)
	{
		if (!HasStartupAbilitySubclass(UGA_Vault::StaticClass()))
		{
			GrantAbilityClass(UGA_Vault::StaticClass());
		}
		if (!HasStartupAbilitySubclass(UGA_Dodge::StaticClass()))
		{
			GrantAbilityClass(UGA_Dodge::StaticClass());
		}
	}

	if (bGrantDefaultCombatAbilities)
	{
		const TSubclassOf<UGameplayAbility> DefaultCombatAbilities[] = {
			UGA_FireRanged::StaticClass(),
			UGA_ReloadStaged::StaticClass(),
			UGA_MeleePrimary::StaticClass(),
			UGA_MeleeHeavy::StaticClass(),
			UGA_ParryBlock::StaticClass(),
			UGA_QuickSwap::StaticClass(),
			UGA_IaijutsuDraw::StaticClass()
		};

		for (const TSubclassOf<UGameplayAbility>& CombatAbilityClass : DefaultCombatAbilities)
		{
			if (!HasStartupAbilitySubclass(CombatAbilityClass.Get()))
			{
				GrantAbilityClass(CombatAbilityClass);
			}
		}
	}

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : StartupAbilities)
	{
		GrantAbilityClass(AbilityClass);
	}

	for (const TSubclassOf<UGameplayEffect>& EffectClass : StartupEffects)
	{
		if (!EffectClass)
		{
			continue;
		}

		FGameplayEffectContextHandle ContextHandle = AbilitySystemComponent->MakeEffectContext();
		ContextHandle.AddSourceObject(this);
		FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(EffectClass, 1.0f, ContextHandle);
		if (SpecHandle.IsValid())
		{
			AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
		}
	}
}

UFrontierMovementComponent* AFrontierCharacterBase::GetFrontierMovementComponent() const
{
	return Cast<UFrontierMovementComponent>(GetCharacterMovement());
}

void AFrontierCharacterBase::SetAiming(bool bNewAiming)
{
	if (bNewAiming && AbilitySystemComponent)
	{
		if (AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Vaulting) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Dodging))
		{
			return;
		}
	}

	bIsAiming = bNewAiming;

	if (bIsAiming)
	{
		StopSprinting();
	}

	if (AbilitySystemComponent)
	{
		if (bIsAiming)
		{
			if (!AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming))
			{
				AbilitySystemComponent->AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Aiming);
			}
		}
		else
		{
			AbilitySystemComponent->RemoveLooseGameplayTag(FrontierGameplayTags::State_Combat_Aiming);
		}
	}

	RefreshMovementStrafeState();
}

void AFrontierCharacterBase::SetSoftLockActive(bool bNewSoftLock)
{
	bIsSoftLocked = bNewSoftLock;
	RefreshMovementStrafeState();
}

void AFrontierCharacterBase::StartSprinting()
{
	if (bIsAiming || bIsCrouched)
	{
		return;
	}

	if (AbilitySystemComponent)
	{
		if (AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking))
		{
			return;
		}

		const bool bReloadingWithoutRunningLoad =
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading) &&
			!AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::Tech_RunningLoad);
		if (bReloadingWithoutRunningLoad)
		{
			return;
		}

		if (!AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Sprinting))
		{
			AbilitySystemComponent->AddLooseGameplayTag(FrontierGameplayTags::State_Movement_Sprinting);
		}
	}

	if (UFrontierMovementComponent* FrontierMove = GetFrontierMovementComponent())
	{
		FrontierMove->SetSprintRequested(true);
	}
}

void AFrontierCharacterBase::StopSprinting()
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->RemoveLooseGameplayTag(FrontierGameplayTags::State_Movement_Sprinting);
	}

	if (UFrontierMovementComponent* FrontierMove = GetFrontierMovementComponent())
	{
		FrontierMove->SetSprintRequested(false);
	}
}

void AFrontierCharacterBase::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);

	StopSprinting();
	if (AbilitySystemComponent && !AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Crouching))
	{
		AbilitySystemComponent->AddLooseGameplayTag(FrontierGameplayTags::State_Movement_Crouching);
	}
}

void AFrontierCharacterBase::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->RemoveLooseGameplayTag(FrontierGameplayTags::State_Movement_Crouching);
	}
}

bool AFrontierCharacterBase::HandleJumpOrVault()
{
	if (AbilitySystemComponent)
	{
		if (AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Dodging) ||
			AbilitySystemComponent->HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Vaulting))
		{
			return false;
		}

		if (AbilitySystemComponent->TryActivateAbilityByInputTag(FrontierGameplayTags::Input_Action_JumpVault))
		{
			return true;
		}
	}

	if (bIsCrouched)
	{
		UnCrouch();
	}

	Jump();
	return false;
}

void AFrontierCharacterBase::RefreshMovementStrafeState()
{
	const bool bEnable8WayStrafe = bIsAiming || bIsSoftLocked;
	if (UFrontierMovementComponent* FrontierMove = GetFrontierMovementComponent())
	{
		FrontierMove->SetStrafeMode(bEnable8WayStrafe);
	}
}
