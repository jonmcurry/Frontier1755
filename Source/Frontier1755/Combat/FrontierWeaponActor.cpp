// Copyright Frontier1755. All Rights Reserved.

#include "Combat/FrontierWeaponActor.h"

#include "Combat/FrontierWeaponDataAsset.h"
#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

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

	AttachToComponent(InTargetParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, InSocketName);
}
