// Copyright Frontier1755. All Rights Reserved.

#include "Combat/FrontierWeaponActor.h"

#include "Combat/FrontierWeaponDataAsset.h"
#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FrontierPlayerCharacter.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#endif

AFrontierWeaponActor::AFrontierWeaponActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	WeaponSkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponSkeletalMesh"));
	WeaponSkeletalMesh->SetupAttachment(SceneRoot);
	WeaponSkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponSkeletalMesh->SetGenerateOverlapEvents(false);

	WeaponStaticMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponStaticMesh"));
	WeaponStaticMesh->SetupAttachment(SceneRoot);
	WeaponStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponStaticMesh->SetGenerateOverlapEvents(false);
}

void AFrontierWeaponActor::InitializeWeapon(UFrontierWeaponDataAsset* InWeaponData)
{
	WeaponData = InWeaponData;
}

UMeshComponent* AFrontierWeaponActor::GetActiveMeshComponent() const
{
	if (WeaponSkeletalMesh && WeaponSkeletalMesh->GetSkeletalMeshAsset())
	{
		return WeaponSkeletalMesh;
	}

	if (WeaponStaticMesh && WeaponStaticMesh->GetStaticMesh())
	{
		return WeaponStaticMesh;
	}

	return WeaponSkeletalMesh;
}

void AFrontierWeaponActor::GetMeleeTraceLocations(FVector& OutTraceStart, FVector& OutTraceEnd) const
{
	if (const UMeshComponent* ActiveMesh = GetActiveMeshComponent())
	{
		const bool bHasStart = ActiveMesh->DoesSocketExist(TraceStartSocketName);
		const bool bHasEnd = ActiveMesh->DoesSocketExist(TraceEndSocketName);
		if (bHasStart && bHasEnd)
		{
			OutTraceStart = ActiveMesh->GetSocketLocation(TraceStartSocketName);
			OutTraceEnd = ActiveMesh->GetSocketLocation(TraceEndSocketName);
			return;
		}
	}

	if (const AActor* OwnerActor = GetOwner())
	{
		const FVector OwnerForward = OwnerActor->GetActorForwardVector();
		OutTraceStart = OwnerActor->GetActorLocation() + OwnerForward * 35.0f;
		OutTraceEnd = OutTraceStart + OwnerForward * 120.0f;
		return;
	}

	OutTraceStart = GetActorLocation();
	OutTraceEnd = OutTraceStart + GetActorForwardVector() * 120.0f;
}

FTransform AFrontierWeaponActor::GetMuzzleTransform() const
{
	if (const UMeshComponent* ActiveMesh = GetActiveMeshComponent())
	{
		if (ActiveMesh->DoesSocketExist(MuzzleSocketName))
		{
			return ActiveMesh->GetSocketTransform(MuzzleSocketName);
		}
	}

	if (const AActor* OwnerActor = GetOwner())
	{
		const FVector FallbackMuzzleLoc = OwnerActor->GetActorLocation() + OwnerActor->GetActorForwardVector() * 95.0f + FVector(0.0f, 0.0f, 45.0f);
		return FTransform(OwnerActor->GetActorRotation(), FallbackMuzzleLoc);
	}

	return GetActorTransform();
}

void AFrontierWeaponActor::AttachToCharacterSocket(USceneComponent* InTargetParent, FName InSocketName)
{
	if (!InTargetParent)
	{
		return;
	}

	const bool bHasNamedSocket = !InSocketName.IsNone() && InTargetParent->DoesSocketExist(InSocketName);
	if (bHasNamedSocket)
	{
		AttachToComponent(InTargetParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, InSocketName);
		// Natural grip alignment when attaching directly onto UE5 Mannequin / MetaHuman hand bones
		if (InSocketName == TEXT("hand_r"))
		{
			SetActorRelativeTransform(FTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(-8.0f, 4.0f, 2.0f)));
		}
		else if (InSocketName == TEXT("hand_l"))
		{
			SetActorRelativeTransform(FTransform(FRotator(0.0f, -90.0f, 0.0f), FVector(8.0f, -4.0f, 2.0f)));
		}
		return;
	}

	// Native UE5 / MetaHuman bone fallback for back-sling and hip-belt weapon sockets
	if ((InSocketName == TEXT("spine_rifle") || InSocketName == TEXT("spine_bow")) && InTargetParent->DoesSocketExist(TEXT("spine_03")))
	{
		AttachToComponent(InTargetParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("spine_03"));
		const float RollSign = (InSocketName == TEXT("spine_rifle")) ? 1.0f : -1.0f;
		SetActorRelativeTransform(FTransform(FRotator(52.0f * RollSign, 90.0f, 0.0f), FVector(0.0f, -16.0f, -6.0f)));
		return;
	}

	if ((InSocketName == TEXT("pelvis_l") || InSocketName == TEXT("pelvis_r")) && InTargetParent->DoesSocketExist(TEXT("pelvis")))
	{
		AttachToComponent(InTargetParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("pelvis"));
		const float SideSign = (InSocketName == TEXT("pelvis_r")) ? 1.0f : -1.0f;
		SetActorRelativeTransform(FTransform(FRotator(-22.0f, 90.0f, 0.0f), FVector(2.0f, 18.0f * SideSign, -4.0f)));
		return;
	}

	AttachToComponent(InTargetParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, NAME_None);
	SetActorRelativeTransform(ResolveGreyboxSocketRelativeTransform(InSocketName));
}

FTransform AFrontierWeaponActor::ResolveGreyboxSocketRelativeTransform(FName InSocketName)
{
	if (InSocketName == TEXT("hand_r"))
	{
		return FTransform(FRotator(0.0f, 0.0f, 0.0f), FVector(28.0f, 28.0f, 16.0f));
	}
	if (InSocketName == TEXT("hand_l"))
	{
		return FTransform(FRotator(0.0f, 0.0f, 0.0f), FVector(32.0f, -26.0f, 22.0f));
	}
	if (InSocketName == TEXT("spine_rifle"))
	{
		return FTransform(FRotator(58.0f, 180.0f, 22.0f), FVector(-24.0f, -6.0f, 18.0f));
	}
	if (InSocketName == TEXT("spine_bow"))
	{
		return FTransform(FRotator(55.0f, 180.0f, -22.0f), FVector(-24.0f, 6.0f, 20.0f));
	}
	if (InSocketName == TEXT("pelvis_l"))
	{
		return FTransform(FRotator(-24.0f, 0.0f, 0.0f), FVector(-4.0f, -26.0f, -10.0f));
	}
	if (InSocketName == TEXT("pelvis_r"))
	{
		return FTransform(FRotator(-32.0f, 0.0f, 0.0f), FVector(6.0f, 26.0f, -8.0f));
	}

	return FTransform(FRotator::ZeroRotator, FVector(24.0f, 24.0f, 12.0f));
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierGreyboxWeaponBlueprintsAndAttachmentParityTest,
	"Frontier1755.Weapons.GreyboxWeaponBlueprintsAndAttachmentParity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierGreyboxWeaponBlueprintsAndAttachmentParityTest::RunTest(const FString& Parameters)
{
	struct FWeaponAssetPair
	{
		const TCHAR* DataAssetPath;
		const TCHAR* BlueprintClassPath;
	};

	static const FWeaponAssetPair ExpectedPairs[7] = {
		{ TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_LongRifle.DA_Wep_LongRifle"), TEXT("/Game/Frontier1755/Blueprints/Weapons/BP_Weapon_LongRifle.BP_Weapon_LongRifle_C") },
		{ TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_BrownBess.DA_Wep_BrownBess"), TEXT("/Game/Frontier1755/Blueprints/Weapons/BP_Weapon_BrownBess.BP_Weapon_BrownBess_C") },
		{ TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_AshLongbow.DA_Wep_AshLongbow"), TEXT("/Game/Frontier1755/Blueprints/Weapons/BP_Weapon_AshLongbow.BP_Weapon_AshLongbow_C") },
		{ TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_FlintlockPistol.DA_Wep_FlintlockPistol"), TEXT("/Game/Frontier1755/Blueprints/Weapons/BP_Weapon_FlintlockPistol.BP_Weapon_FlintlockPistol_C") },
		{ TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_Katana.DA_Wep_Katana"), TEXT("/Game/Frontier1755/Blueprints/Weapons/BP_Weapon_Katana.BP_Weapon_Katana_C") },
		{ TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_OfficerSaber.DA_Wep_OfficerSaber"), TEXT("/Game/Frontier1755/Blueprints/Weapons/BP_Weapon_OfficerSaber.BP_Weapon_OfficerSaber_C") },
		{ TEXT("/Game/Frontier1755/Data/Weapons/DA_Wep_Tomahawk.DA_Wep_Tomahawk"), TEXT("/Game/Frontier1755/Blueprints/Weapons/BP_Weapon_Tomahawk.BP_Weapon_Tomahawk_C") }
	};

	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierWeaponBlueprintTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient weapon test world created"), TempWorld))
	{
		return false;
	}

	FWorldContext* TempContext = nullptr;
	if (GEngine)
	{
		TempContext = &GEngine->CreateNewWorldContext(EWorldType::Game);
		TempContext->SetCurrentWorld(TempWorld);
	}

	// 1. Verify all 7 BP_Weapon_* Blueprints exist, inherit AFrontierWeaponActor, wire onto DA_Wep_*, and render multi-part 3D greybox meshes
	for (const FWeaponAssetPair& Pair : ExpectedPairs)
	{
		UFrontierWeaponDataAsset* WeaponDA = LoadObject<UFrontierWeaponDataAsset>(nullptr, Pair.DataAssetPath);
		UClass* WeaponBPClass = LoadClass<AFrontierWeaponActor>(nullptr, Pair.BlueprintClassPath);

		if (!TestNotNull(FString::Printf(TEXT("Loaded %s"), Pair.DataAssetPath), WeaponDA) ||
			!TestNotNull(FString::Printf(TEXT("Loaded %s"), Pair.BlueprintClassPath), WeaponBPClass))
		{
			continue;
		}

		TestEqual(
			FString::Printf(TEXT("%s WeaponActorClass points to matching BP_Weapon_*_C"), *WeaponDA->GetName()),
			WeaponDA->WeaponActorClass.Get(),
			WeaponBPClass);

		AFrontierWeaponActor* SpawnedWeapon = TempWorld->SpawnActor<AFrontierWeaponActor>(WeaponBPClass, FTransform::Identity);
		if (TestNotNull(FString::Printf(TEXT("Spawned %s"), *WeaponBPClass->GetName()), SpawnedWeapon))
		{
			TestNotNull(
				FString::Printf(TEXT("%s primary WeaponStaticMesh has StaticMesh assigned"), *WeaponBPClass->GetName()),
				SpawnedWeapon->GetWeaponStaticMesh() ? SpawnedWeapon->GetWeaponStaticMesh()->GetStaticMesh().Get() : nullptr);
			TestEqual(
				FString::Printf(TEXT("%s GetActiveMeshComponent resolves to WeaponStaticMesh"), *WeaponBPClass->GetName()),
				SpawnedWeapon->GetActiveMeshComponent(),
				static_cast<UMeshComponent*>(SpawnedWeapon->GetWeaponStaticMesh()));

			TInlineComponentArray<UStaticMeshComponent*> MeshComps(SpawnedWeapon);
			int32 AssignedMeshCount = 0;
			for (const UStaticMeshComponent* MeshComp : MeshComps)
			{
				if (MeshComp && MeshComp->GetStaticMesh() != nullptr)
				{
					++AssignedMeshCount;
					TestEqual(
						TEXT("Weapon visual mesh has NoCollision"),
						MeshComp->GetCollisionEnabled(),
						ECollisionEnabled::Type::NoCollision);
				}
			}
			TestTrue(
				FString::Printf(TEXT("%s has multi-part 3D silhouette (>= 2 static meshes, got %d)"), *WeaponBPClass->GetName(), AssignedMeshCount),
				AssignedMeshCount >= 2);

			SpawnedWeapon->Destroy();
		}
	}

	// 2. Verify greybox hand/back/scabbard attachment relocation during EquipSlot & SheatheActiveWeapon
	UFrontierWeaponDataAsset* LongRifleDA = LoadObject<UFrontierWeaponDataAsset>(nullptr, ExpectedPairs[0].DataAssetPath);
	UFrontierWeaponDataAsset* KatanaDA = LoadObject<UFrontierWeaponDataAsset>(nullptr, ExpectedPairs[4].DataAssetPath);
	AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Spawned greybox AFrontierPlayerCharacter"), PlayerChar) && LongRifleDA && KatanaDA)
	{
		PlayerChar->InitializeAbilitySystem();
		UFrontierEquipmentComponent* EquipComp = PlayerChar->GetEquipmentComponent();
		EquipComp->AssignWeaponToSlot(EFrontierEquipmentSlot::LongArm, LongRifleDA, 4);
		EquipComp->AssignWeaponToSlot(EFrontierEquipmentSlot::PrimaryMelee, KatanaDA, 4);
		EquipComp->EquipSlot(EFrontierEquipmentSlot::LongArm);

		AFrontierWeaponActor* RifleActor = EquipComp->GetWeaponActorForSlot(EFrontierEquipmentSlot::LongArm);
		AFrontierWeaponActor* KatanaActor = EquipComp->GetWeaponActorForSlot(EFrontierEquipmentSlot::PrimaryMelee);
		if (TestNotNull(TEXT("Rifle actor spawned in LongArm slot"), RifleActor) &&
			TestNotNull(TEXT("Katana actor spawned in PrimaryMelee slot"), KatanaActor))
		{
			const FVector HandRLoc = AFrontierWeaponActor::ResolveGreyboxSocketRelativeTransform(TEXT("hand_r")).GetLocation();
			const FVector SpineRifleLoc = AFrontierWeaponActor::ResolveGreyboxSocketRelativeTransform(TEXT("spine_rifle")).GetLocation();
			const FVector PelvisLLoc = AFrontierWeaponActor::ResolveGreyboxSocketRelativeTransform(TEXT("pelvis_l")).GetLocation();

			TestTrue(TEXT("Equipped LongRifle sits at right-hand greybox offset (hand_r)"),
				RifleActor->GetRootComponent()->GetRelativeLocation().Equals(HandRLoc, 0.5f));
			TestTrue(TEXT("Holstered Katana sits at left-hip scabbard offset (pelvis_l)"),
				KatanaActor->GetRootComponent()->GetRelativeLocation().Equals(PelvisLLoc, 0.5f));

			// Swap to Katana -> Rifle slings onto back (spine_rifle), Katana draws into hand_r
			EquipComp->EquipSlot(EFrontierEquipmentSlot::PrimaryMelee);
			TestTrue(TEXT("Holstered LongRifle slings onto back offset (spine_rifle)"),
				RifleActor->GetRootComponent()->GetRelativeLocation().Equals(SpineRifleLoc, 0.5f));
			TestTrue(TEXT("Drawn Katana moves to right-hand offset (hand_r)"),
				KatanaActor->GetRootComponent()->GetRelativeLocation().Equals(HandRLoc, 0.5f));

			// Sheathe Katana (for IaijutsuDraw) -> Katana returns to left-hip scabbard (pelvis_l)
			EquipComp->SheatheActiveWeapon();
			TestTrue(TEXT("Sheathed Katana returns to left-hip scabbard offset (pelvis_l)"),
				KatanaActor->GetRootComponent()->GetRelativeLocation().Equals(PelvisLLoc, 0.5f));
		}
	}

	if (GEngine && TempContext)
	{
		GEngine->DestroyWorldContext(TempWorld);
	}
	TempWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
