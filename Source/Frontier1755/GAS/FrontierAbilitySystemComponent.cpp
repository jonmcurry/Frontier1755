// Copyright Frontier1755. All Rights Reserved.

#include "GAS/FrontierAbilitySystemComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Frontier1755.h"
#include "GAS/FrontierAttributeSet.h"
#include "GAS/FrontierGameplayAbility.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Volume.h"
#include "GameplayEffect.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "GameplayTagsManager.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "ScalableFloat.h"
#include "UObject/Package.h"

#if WITH_EDITOR
#include "ActorFactories/ActorFactory.h"
#include "Builders/CubeBuilder.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FrontierPlayerCharacter.h"
#include "Combat/FrontierBallisticsComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GAS/Abilities/GA_Dodge.h"
#include "GAS/Abilities/GA_FireRanged.h"
#include "GAS/Abilities/GA_IaijutsuDraw.h"
#include "GAS/Abilities/GA_MeleeHeavy.h"
#include "GAS/Abilities/GA_MeleePrimary.h"
#include "GAS/Abilities/GA_ParryBlock.h"
#include "GAS/Abilities/GA_QuickSwap.h"
#include "GAS/Abilities/GA_ReloadStaged.h"
#include "GAS/Abilities/GA_Vault.h"
#include "Misc/AutomationTest.h"
#endif

UFrontierAbilitySystemComponent::UFrontierAbilitySystemComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UFrontierAbilitySystemComponent::BeginPlay()
{
	Super::BeginPlay();

	if (StaminaRegenEffectClass && GetOwner() && GetOwner()->HasAuthority())
	{
		FGameplayEffectContextHandle EffectContext = MakeEffectContext();
		EffectContext.AddSourceObject(GetOwner());
		FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(StaminaRegenEffectClass, 1.0f, EffectContext);
		if (SpecHandle.IsValid())
		{
			ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
		}
	}
}

void UFrontierAbilitySystemComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bEnableNativeAttributeRegen || DeltaTime <= 0.0f)
	{
		return;
	}

	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		return;
	}

	if (HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
	{
		return;
	}

	const UFrontierAttributeSet* FrontierAttrs = GetSet<UFrontierAttributeSet>();
	if (!FrontierAttrs)
	{
		return;
	}

	// Native Stamina regeneration fallback when GE_StaminaRegen Blueprint asset is not assigned
	if (!StaminaRegenEffectClass)
	{
		const bool bRegenPaused = HasMatchingGameplayTag(FrontierGameplayTags::Status_Stamina_RegenPaused);
		const bool bSprinting = HasMatchingGameplayTag(FrontierGameplayTags::State_Movement_Sprinting);
		if (!bRegenPaused && !bSprinting)
		{
			const float CurrentStamina = FrontierAttrs->GetStamina();
			const float MaxStamina = FrontierAttrs->GetMaxStamina();
			if (CurrentStamina < MaxStamina)
			{
				const bool bBlocking = HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking);
				const float RegenRate = bBlocking ? StaminaRegenBlockingPerSec : StaminaRegenBasePerSec;
				const float NewStamina = FMath::Min(CurrentStamina + RegenRate * DeltaTime, MaxStamina);
				SetNumericAttributeBase(UFrontierAttributeSet::GetStaminaAttribute(), NewStamina);
			}
		}
	}

	// Posture regeneration: +15.0/s when not blocking, not posture-broken, and not taking hits for 2.0s
	const bool bBlocking = HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking);
	const bool bPostureBroken = HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken);
	const UWorld* World = GetWorld();
	const double CurrentTime = World ? World->GetTimeSeconds() : 0.0;
	const bool bOutOfHitWindow = (CurrentTime - LastCombatHitWorldTime) >= static_cast<double>(PostureRegenHitDelay);

	if (!bBlocking && !bPostureBroken && bOutOfHitWindow)
	{
		const float CurrentPosture = FrontierAttrs->GetPosture();
		const float MaxPosture = FrontierAttrs->GetMaxPosture();
		if (CurrentPosture < MaxPosture)
		{
			const float NewPosture = FMath::Min(CurrentPosture + PostureRegenPerSec * DeltaTime, MaxPosture);
			SetNumericAttributeBase(UFrontierAttributeSet::GetPostureAttribute(), NewPosture);
		}
	}
}

void UFrontierAbilitySystemComponent::AbilitySpecInputPressed(FGameplayAbilitySpec& Spec)
{
	Super::AbilitySpecInputPressed(Spec);

	if (Spec.IsActive())
	{
		const TArray<UGameplayAbility*> AbilityInstances = Spec.GetAbilityInstances();
		for (UGameplayAbility* AbilityInstance : AbilityInstances)
		{
			if (UFrontierGameplayAbility* FrontierAbility = Cast<UFrontierGameplayAbility>(AbilityInstance))
			{
				if (FrontierAbility->IsActive())
				{
					FrontierAbility->OnInputTagPressed();
				}
			}
		}
	}
}

void UFrontierAbilitySystemComponent::AbilitySpecInputReleased(FGameplayAbilitySpec& Spec)
{
	Super::AbilitySpecInputReleased(Spec);

	if (Spec.IsActive())
	{
		const TArray<UGameplayAbility*> AbilityInstances = Spec.GetAbilityInstances();
		for (UGameplayAbility* AbilityInstance : AbilityInstances)
		{
			if (UFrontierGameplayAbility* FrontierAbility = Cast<UFrontierGameplayAbility>(AbilityInstance))
			{
				if (FrontierAbility->IsActive())
				{
					FrontierAbility->OnInputTagReleased();
				}
			}
		}
	}
}

void UFrontierAbilitySystemComponent::SetInputTagPressedState(const FGameplayTag& InputTag, bool bIsPressed)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability)
		{
			continue;
		}

		const bool bMatchesDynamicTag = Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
		const bool bMatchesAbilityTag = Spec.Ability->GetAssetTags().HasTagExact(InputTag);
		if (bMatchesDynamicTag || bMatchesAbilityTag)
		{
			Spec.InputPressed = bIsPressed;
		}
	}
}

void UFrontierAbilitySystemComponent::CancelFrontierAbilitiesMatchingStateTags(
	const FGameplayTagContainer& CancelTags,
	UGameplayAbility* IgnoreAbility)
{
	if (CancelTags.IsEmpty())
	{
		return;
	}

	TArray<FGameplayAbilitySpecHandle> HandlesToCancel;
	{
		ABILITYLIST_SCOPE_LOCK();
		for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
		{
			if (!Spec.IsActive())
			{
				continue;
			}

			const TArray<UGameplayAbility*> AbilityInstances = Spec.GetAbilityInstances();
			for (UGameplayAbility* AbilityInstance : AbilityInstances)
			{
				if (!AbilityInstance || AbilityInstance == IgnoreAbility || !AbilityInstance->IsActive())
				{
					continue;
				}

				if (const UFrontierGameplayAbility* FrontierAbility = Cast<UFrontierGameplayAbility>(AbilityInstance))
				{
					if (FrontierAbility->MatchesCancelAbilityTags(CancelTags))
					{
						HandlesToCancel.AddUnique(Spec.Handle);
					}
				}
			}
		}
	}

	for (const FGameplayAbilitySpecHandle& HandleToCancel : HandlesToCancel)
	{
		CancelAbilityHandle(HandleToCancel);
	}
}

bool UFrontierAbilitySystemComponent::TryActivateAbilityByInputTag(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return false;
	}

	bool bActivatedAny = false;
	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability)
		{
			continue;
		}

		const bool bMatchesDynamicTag = Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
		const bool bMatchesAbilityTag = Spec.Ability->GetAssetTags().HasTagExact(InputTag);
		if (bMatchesDynamicTag || bMatchesAbilityTag)
		{
			bActivatedAny |= TryActivateAbility(Spec.Handle);
		}
	}

	if (!bActivatedAny)
	{
		bActivatedAny = TryActivateAbilitiesByTag(FGameplayTagContainer(InputTag));
	}

	return bActivatedAny;
}

void UFrontierAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	bool bActivatedAny = false;
	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability)
		{
			continue;
		}

		const bool bMatchesDynamicTag = Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
		const bool bMatchesAbilityTag = Spec.Ability->GetAssetTags().HasTagExact(InputTag);
		if (bMatchesDynamicTag || bMatchesAbilityTag)
		{
			Spec.InputPressed = true;
			if (Spec.IsActive())
			{
				AbilitySpecInputPressed(Spec);
			}
			else
			{
				bActivatedAny |= TryActivateAbility(Spec.Handle);
			}
		}
	}

	if (!bActivatedAny)
	{
		TryActivateAbilitiesByTag(FGameplayTagContainer(InputTag));
	}
}

void UFrontierAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability)
		{
			continue;
		}

		const bool bMatchesDynamicTag = Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
		const bool bMatchesAbilityTag = Spec.Ability->GetAssetTags().HasTagExact(InputTag);
		if (bMatchesDynamicTag || bMatchesAbilityTag)
		{
			Spec.InputPressed = false;
			if (Spec.IsActive())
			{
				AbilitySpecInputReleased(Spec);
			}
		}
	}
}

void UFrontierAbilitySystemComponent::NotifyStaminaConsumed()
{
	ApplyTimedLooseEffectTag(
		StaminaRegenPauseEffectClass,
		FrontierGameplayTags::Status_Stamina_RegenPaused,
		StaminaRegenPauseDuration);
}

void UFrontierAbilitySystemComponent::NotifyCombatHitReceived()
{
	if (const UWorld* World = GetWorld())
	{
		LastCombatHitWorldTime = World->GetTimeSeconds();
	}
}

void UFrontierAbilitySystemComponent::TriggerPostureBreak()
{
	CancelAllAbilities();

	ApplyTimedLooseEffectTag(
		PostureBrokenEffectClass,
		FrontierGameplayTags::State_Combat_PostureBroken,
		PostureBrokenDuration);

	AActor* Avatar = GetAvatarActor();
	UE_LOG(LogFrontier1755, Log, TEXT("Posture broken on %s (State.Combat.PostureBroken applied for %.2fs)."),
		*GetNameSafe(Avatar), PostureBrokenDuration);

	OnPostureBroken.Broadcast(Avatar);
}

void UFrontierAbilitySystemComponent::TriggerDeath()
{
	if (!HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Dead))
	{
		AddLooseGameplayTag(FrontierGameplayTags::State_Combat_Dead);
	}

	CancelAllAbilities();

	AActor* Avatar = GetAvatarActor();
	if (ACharacter* AvatarCharacter = Cast<ACharacter>(Avatar))
	{
		if (UCharacterMovementComponent* MoveComp = AvatarCharacter->GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
			MoveComp->DisableMovement();
		}

		TInlineComponentArray<UCapsuleComponent*> AllCapsules(AvatarCharacter);
		for (UCapsuleComponent* Capsule : AllCapsules)
		{
			if (Capsule)
			{
				Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}

		float PlayedMontageLength = 0.0f;
		if (DefaultDeathMontage)
		{
			PlayedMontageLength = AvatarCharacter->PlayAnimMontage(DefaultDeathMontage);
		}

		if (PlayedMontageLength <= 0.0f)
		{
			if (USkeletalMeshComponent* MeshComp = AvatarCharacter->GetMesh())
			{
				MeshComp->SetCollisionProfileName(TEXT("Ragdoll"));
				MeshComp->SetAllBodiesSimulatePhysics(true);
				MeshComp->SetSimulatePhysics(true);
				MeshComp->WakeAllRigidBodies();
			}
		}
	}

	UE_LOG(LogFrontier1755, Log, TEXT("Character %s died (State.Combat.Dead granted)."), *GetNameSafe(Avatar));
	OnCharacterDied.Broadcast(Avatar);
}

void UFrontierAbilitySystemComponent::ApplyTimedLooseEffectTag(
	TSubclassOf<UGameplayEffect> OptionalEffectClass,
	const FGameplayTag& TagToGrant,
	float DurationSeconds)
{
	FGameplayEffectContextHandle EffectContext = MakeEffectContext();
	EffectContext.AddSourceObject(GetOwner());

	if (OptionalEffectClass)
	{
		FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(OptionalEffectClass, 1.0f, EffectContext);
		if (SpecHandle.IsValid())
		{
			ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
			return;
		}
	}

	UGameplayEffect* TransientEffect = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
	TransientEffect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
	TransientEffect->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(DurationSeconds));

	UTargetTagsGameplayEffectComponent& TargetTagsComponent = TransientEffect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();
	FInheritedTagContainer TagChanges;
	TagChanges.Added.AddTag(TagToGrant);
	TargetTagsComponent.SetAndApplyTargetTagChanges(TagChanges);

	FGameplayEffectSpec Spec(TransientEffect, EffectContext, 1.0f);
	ApplyGameplayEffectSpecToSelf(Spec);
}

bool UFrontierAbilitySystemComponent::ConfigureInstantSetByCallerEffectCDO(
	TSubclassOf<UGameplayEffect> EffectClass,
	FName TargetAttributeName)
{
	if (!EffectClass)
	{
		return false;
	}

	UGameplayEffect* EffectCDO = EffectClass->GetDefaultObject<UGameplayEffect>();
	if (!EffectCDO)
	{
		return false;
	}

	FGameplayAttribute ResolvedAttribute;
	if (TargetAttributeName == TEXT("IncomingHealthDamage"))
	{
		ResolvedAttribute = UFrontierAttributeSet::GetIncomingHealthDamageAttribute();
	}
	else if (TargetAttributeName == TEXT("IncomingPostureDamage"))
	{
		ResolvedAttribute = UFrontierAttributeSet::GetIncomingPostureDamageAttribute();
	}
	else if (TargetAttributeName == TEXT("Stamina"))
	{
		ResolvedAttribute = UFrontierAttributeSet::GetStaminaAttribute();
	}
	else if (TargetAttributeName == TEXT("Health"))
	{
		ResolvedAttribute = UFrontierAttributeSet::GetHealthAttribute();
	}
	else if (TargetAttributeName == TEXT("Posture"))
	{
		ResolvedAttribute = UFrontierAttributeSet::GetPostureAttribute();
	}
	else
	{
		return false;
	}

	EffectCDO->DurationPolicy = EGameplayEffectDurationType::Instant;
	EffectCDO->Modifiers.Reset();

	FGameplayModifierInfo& ModInfo = EffectCDO->Modifiers.AddDefaulted_GetRef();
	ModInfo.Attribute = ResolvedAttribute;
	ModInfo.ModifierOp = EGameplayModOp::Additive;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataTag = FrontierGameplayTags::Data_Magnitude;
	ModInfo.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);

	EffectCDO->OnGameplayEffectChanged();
#if WITH_EDITOR
	EffectCDO->PostCDOCompiledFixupSubobjects();
#endif
	EffectCDO->MarkPackageDirty();
	return true;
}

bool UFrontierAbilitySystemComponent::ConfigureTagGrantingEffectCDO(
	TSubclassOf<UGameplayEffect> EffectClass,
	FName GrantedTagName,
	bool bInfiniteDuration,
	float DurationSeconds)
{
	if (!EffectClass || GrantedTagName.IsNone())
	{
		return false;
	}

	const FGameplayTag RequestedTag = UGameplayTagsManager::Get().RequestGameplayTag(GrantedTagName, false);
	if (!RequestedTag.IsValid())
	{
		return false;
	}

	UGameplayEffect* EffectCDO = EffectClass->GetDefaultObject<UGameplayEffect>();
	if (!EffectCDO)
	{
		return false;
	}

	EffectCDO->DurationPolicy = bInfiniteDuration
		? EGameplayEffectDurationType::Infinite
		: EGameplayEffectDurationType::HasDuration;

	if (!bInfiniteDuration)
	{
		EffectCDO->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(FMath::Max(0.05f, DurationSeconds)));
	}

	EffectCDO->Modifiers.Reset();

	UTargetTagsGameplayEffectComponent& TargetTagsComponent = EffectCDO->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();
	FInheritedTagContainer TagChanges;
	TagChanges.Added.AddTag(RequestedTag);
	TargetTagsComponent.SetAndApplyTargetTagChanges(TagChanges);

	EffectCDO->OnGameplayEffectChanged();
#if WITH_EDITOR
	EffectCDO->PostCDOCompiledFixupSubobjects();
#endif
	EffectCDO->MarkPackageDirty();
	return true;
}

bool UFrontierAbilitySystemComponent::ConfigureVolumeBoxBrush(AVolume* VolumeActor, FVector BoxSizeCm)
{
#if WITH_EDITOR
	if (!IsValid(VolumeActor))
	{
		return false;
	}

	UCubeBuilder* CubeBuilder = NewObject<UCubeBuilder>();
	CubeBuilder->X = FMath::Max(100.0f, BoxSizeCm.X);
	CubeBuilder->Y = FMath::Max(100.0f, BoxSizeCm.Y);
	CubeBuilder->Z = FMath::Max(100.0f, BoxSizeCm.Z);

	UActorFactory::CreateBrushForVolumeActor(VolumeActor, CubeBuilder);
	VolumeActor->SetActorScale3D(FVector::OneVector);

	if (ANavMeshBoundsVolume* NavVolume = Cast<ANavMeshBoundsVolume>(VolumeActor))
	{
		if (UWorld* VolumeWorld = NavVolume->GetWorld())
		{
			if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(VolumeWorld))
			{
				NavSys->OnNavigationBoundsUpdated(NavVolume);
				NavSys->Build();
			}
		}
	}

	VolumeActor->MarkPackageDirty();
	return true;
#else
	(void)VolumeActor;
	(void)BoxSizeCm;
	return false;
#endif
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierCanonicalGASBlueprintsAndCombatGymNavMeshTest,
	"Frontier1755.GAS.CanonicalGASBlueprintsAndCombatGymNavMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierCanonicalGASBlueprintsAndCombatGymNavMeshTest::RunTest(const FString& Parameters)
{
	// 1. Load all 6 canonical GE_* Blueprint classes from /Game/Frontier1755/GAS/Effects/
	UClass* GEDamageHealth = LoadClass<UGameplayEffect>(nullptr, TEXT("/Game/Frontier1755/GAS/Effects/GE_DamageHealth.GE_DamageHealth_C"));
	UClass* GEDamagePosture = LoadClass<UGameplayEffect>(nullptr, TEXT("/Game/Frontier1755/GAS/Effects/GE_DamagePosture.GE_DamagePosture_C"));
	UClass* GEStaminaCost = LoadClass<UGameplayEffect>(nullptr, TEXT("/Game/Frontier1755/GAS/Effects/GE_StaminaCost.GE_StaminaCost_C"));
	UClass* GEWetPowder = LoadClass<UGameplayEffect>(nullptr, TEXT("/Game/Frontier1755/GAS/Effects/GE_WetPowder.GE_WetPowder_C"));
	UClass* GEPostureBroken = LoadClass<UGameplayEffect>(nullptr, TEXT("/Game/Frontier1755/GAS/Effects/GE_PostureBroken.GE_PostureBroken_C"));
	UClass* GEStaminaRegenPaused = LoadClass<UGameplayEffect>(nullptr, TEXT("/Game/Frontier1755/GAS/Effects/GE_StaminaRegenPaused.GE_StaminaRegenPaused_C"));

	if (!TestNotNull(TEXT("Loaded GE_DamageHealth_C"), GEDamageHealth) ||
		!TestNotNull(TEXT("Loaded GE_DamagePosture_C"), GEDamagePosture) ||
		!TestNotNull(TEXT("Loaded GE_StaminaCost_C"), GEStaminaCost) ||
		!TestNotNull(TEXT("Loaded GE_WetPowder_C"), GEWetPowder) ||
		!TestNotNull(TEXT("Loaded GE_PostureBroken_C"), GEPostureBroken) ||
		!TestNotNull(TEXT("Loaded GE_StaminaRegenPaused_C"), GEStaminaRegenPaused))
	{
		return false;
	}

	// 2. Load all 9 canonical BP_GA_* Blueprint classes from /Game/Frontier1755/GAS/Abilities/
	struct FAbilityBlueprintPair
	{
		const TCHAR* BlueprintClassPath;
		UClass* ExpectedNativeParent;
		FGameplayTag ExpectedInputTag;
	};

	const FAbilityBlueprintPair ExpectedAbilities[9] = {
		{ TEXT("/Game/Frontier1755/GAS/Abilities/BP_GA_Vault.BP_GA_Vault_C"), UGA_Vault::StaticClass(), FrontierGameplayTags::Input_Action_JumpVault },
		{ TEXT("/Game/Frontier1755/GAS/Abilities/BP_GA_Dodge.BP_GA_Dodge_C"), UGA_Dodge::StaticClass(), FrontierGameplayTags::Input_Action_Dodge },
		{ TEXT("/Game/Frontier1755/GAS/Abilities/BP_GA_FireRanged.BP_GA_FireRanged_C"), UGA_FireRanged::StaticClass(), FrontierGameplayTags::Input_Action_Primary },
		{ TEXT("/Game/Frontier1755/GAS/Abilities/BP_GA_ReloadStaged.BP_GA_ReloadStaged_C"), UGA_ReloadStaged::StaticClass(), FrontierGameplayTags::Input_Action_Reload },
		{ TEXT("/Game/Frontier1755/GAS/Abilities/BP_GA_MeleePrimary.BP_GA_MeleePrimary_C"), UGA_MeleePrimary::StaticClass(), FrontierGameplayTags::Input_Action_Primary },
		{ TEXT("/Game/Frontier1755/GAS/Abilities/BP_GA_MeleeHeavy.BP_GA_MeleeHeavy_C"), UGA_MeleeHeavy::StaticClass(), FrontierGameplayTags::Input_Action_Heavy },
		{ TEXT("/Game/Frontier1755/GAS/Abilities/BP_GA_ParryBlock.BP_GA_ParryBlock_C"), UGA_ParryBlock::StaticClass(), FrontierGameplayTags::Input_Action_ParryBlock },
		{ TEXT("/Game/Frontier1755/GAS/Abilities/BP_GA_QuickSwap.BP_GA_QuickSwap_C"), UGA_QuickSwap::StaticClass(), FrontierGameplayTags::Input_Action_QuickSwap },
		{ TEXT("/Game/Frontier1755/GAS/Abilities/BP_GA_IaijutsuDraw.BP_GA_IaijutsuDraw_C"), UGA_IaijutsuDraw::StaticClass(), FrontierGameplayTags::Input_Action_Heavy }
	};

	for (const FAbilityBlueprintPair& Pair : ExpectedAbilities)
	{
		UClass* LoadedBPClass = LoadClass<UFrontierGameplayAbility>(nullptr, Pair.BlueprintClassPath);
		if (TestNotNull(FString::Printf(TEXT("Loaded %s"), Pair.BlueprintClassPath), LoadedBPClass))
		{
			TestTrue(
				FString::Printf(TEXT("%s inherits %s"), *LoadedBPClass->GetName(), *Pair.ExpectedNativeParent->GetName()),
				LoadedBPClass->IsChildOf(Pair.ExpectedNativeParent));
			const UFrontierGameplayAbility* AbilityCDO = Cast<UFrontierGameplayAbility>(LoadedBPClass->GetDefaultObject());
			if (TestNotNull(TEXT("BP_GA_* CDO valid"), AbilityCDO))
			{
				TestEqual(TEXT("BP_GA_* preserves StartupInputTag"), AbilityCDO->StartupInputTag, Pair.ExpectedInputTag);
			}
		}
	}

	// 3. Execute live GAS simulation using BP_PlayerCharacter_C and all 6 GE_*_C assets
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierGASBlueprintParityWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient GAS world created"), TempWorld))
	{
		return false;
	}

	FWorldContext* TempContext = nullptr;
	if (GEngine)
	{
		TempContext = &GEngine->CreateNewWorldContext(EWorldType::Game);
		TempContext->SetCurrentWorld(TempWorld);
	}

	UClass* PlayerBPClass = LoadClass<AFrontierPlayerCharacter>(nullptr, TEXT("/Game/Frontier1755/Blueprints/Characters/BP_PlayerCharacter.BP_PlayerCharacter_C"));
	if (TestNotNull(TEXT("Loaded BP_PlayerCharacter_C"), PlayerBPClass))
	{
		AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(PlayerBPClass, FTransform::Identity);
		if (TestNotNull(TEXT("Spawned BP_PlayerCharacter_C"), PlayerChar))
		{
			PlayerChar->InitializeAbilitySystem();
			UFrontierAbilitySystemComponent* ASC = PlayerChar->GetFrontierAbilitySystemComponent();
			const UFrontierAttributeSet* Attrs = ASC ? ASC->GetSet<UFrontierAttributeSet>() : nullptr;
			if (!TestNotNull(TEXT("BP_PlayerCharacter ASC and AttributeSet valid"), Attrs))
			{
				return false;
			}

			TestEqual(TEXT("BP_PlayerCharacter grants exactly 9 non-duplicated BP_GA_* ability specs"), ASC->GetActivatableAbilities().Num(), 9);
			TestEqual(TEXT("BP_PlayerCharacter ASC wires GE_PostureBroken_C"), ASC->PostureBrokenEffectClass.Get(), GEPostureBroken);
			TestEqual(TEXT("BP_PlayerCharacter ASC wires GE_StaminaRegenPaused_C"), ASC->StaminaRegenPauseEffectClass.Get(), GEStaminaRegenPaused);
			TestEqual(TEXT("BP_PlayerCharacter Ballistics wires GE_DamageHealth_C"), PlayerChar->GetBallisticsComponent()->HealthDamageEffectClass.Get(), GEDamageHealth);
			TestEqual(TEXT("BP_PlayerCharacter Ballistics wires GE_DamagePosture_C"), PlayerChar->GetBallisticsComponent()->PostureDamageEffectClass.Get(), GEDamagePosture);

			FGameplayEffectContextHandle Context = ASC->MakeEffectContext();

			// Apply GE_DamageHealth_C (35.0) & GE_DamagePosture_C (40.0)
			FGameplayEffectSpecHandle HealthSpec = ASC->MakeOutgoingSpec(GEDamageHealth, 1.0f, Context);
			HealthSpec.Data->SetSetByCallerMagnitude(FrontierGameplayTags::Data_Magnitude, 35.0f);
			ASC->ApplyGameplayEffectSpecToSelf(*HealthSpec.Data.Get());
			TestTrue(TEXT("GE_DamageHealth_C reduced Health to 65.0"), FMath::IsNearlyEqual(Attrs->GetHealth(), 65.0f, 0.1f));

			FGameplayEffectSpecHandle PostureSpec = ASC->MakeOutgoingSpec(GEDamagePosture, 1.0f, Context);
			PostureSpec.Data->SetSetByCallerMagnitude(FrontierGameplayTags::Data_Magnitude, 40.0f);
			ASC->ApplyGameplayEffectSpecToSelf(*PostureSpec.Data.Get());
			TestTrue(TEXT("GE_DamagePosture_C reduced Posture to 60.0"), FMath::IsNearlyEqual(Attrs->GetPosture(), 60.0f, 0.1f));

			// Apply GE_StaminaCost_C (-25.0) -> reduces Stamina to 75.0 and triggers GE_StaminaRegenPaused_C
			FGameplayEffectSpecHandle StaminaSpec = ASC->MakeOutgoingSpec(GEStaminaCost, 1.0f, Context);
			StaminaSpec.Data->SetSetByCallerMagnitude(FrontierGameplayTags::Data_Magnitude, -25.0f);
			ASC->ApplyGameplayEffectSpecToSelf(*StaminaSpec.Data.Get());
			TestTrue(TEXT("GE_StaminaCost_C reduced Stamina to 75.0"), FMath::IsNearlyEqual(Attrs->GetStamina(), 75.0f, 0.1f));
			TestTrue(TEXT("GE_StaminaCost_C triggered GE_StaminaRegenPaused_C (Status.Stamina.RegenPaused)"),
				ASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_Stamina_RegenPaused));

			// Apply GE_WetPowder_C -> grants Status.Powder.Damp while active
			FGameplayEffectSpecHandle WetSpec = ASC->MakeOutgoingSpec(GEWetPowder, 1.0f, Context);
			FActiveGameplayEffectHandle ActiveWetHandle = ASC->ApplyGameplayEffectSpecToSelf(*WetSpec.Data.Get());
			TestTrue(TEXT("GE_WetPowder_C grants Status.Powder.Damp"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_Powder_Damp));
			ASC->RemoveActiveGameplayEffect(ActiveWetHandle);
			TestFalse(TEXT("Removing GE_WetPowder_C clears Status.Powder.Damp"), ASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_Powder_Damp));

			// Trigger posture break via GE_PostureBroken_C
			ASC->TriggerPostureBreak();
			TestTrue(TEXT("GE_PostureBroken_C grants State.Combat.PostureBroken"),
				ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken));
		}
	}

	if (GEngine && TempContext)
	{
		GEngine->DestroyWorldContext(TempWorld);
	}
	TempWorld->DestroyWorld(false);

	// 4. Verify Map_CombatGym contains an ANavMeshBoundsVolume covering the 200m x 200m clearing
	UWorld* GymWorld = LoadObject<UWorld>(nullptr, TEXT("/Game/Frontier1755/Maps/Map_CombatGym.Map_CombatGym"));
	if (TestNotNull(TEXT("Loaded Map_CombatGym from disk"), GymWorld))
	{
		int32 NavVolumeCount = 0;
		FBox LargestNavBox(ForceInit);
		for (TActorIterator<ANavMeshBoundsVolume> It(GymWorld); It; ++It)
		{
			ANavMeshBoundsVolume* NavVol = *It;
			if (!IsValid(NavVol))
			{
				continue;
			}
			++NavVolumeCount;
			LargestNavBox += NavVol->GetComponentsBoundingBox(true);
		}

		TestTrue(TEXT("Map_CombatGym has at least 1 ANavMeshBoundsVolume"), NavVolumeCount >= 1);
		const FVector NavSize = LargestNavBox.GetSize();
		TestTrue(
			FString::Printf(TEXT("ANavMeshBoundsVolume covers >= 200m x 200m clearing (got %.0f x %.0f cm)"), NavSize.X, NavSize.Y),
			NavSize.X >= 20000.0f && NavSize.Y >= 20000.0f);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
