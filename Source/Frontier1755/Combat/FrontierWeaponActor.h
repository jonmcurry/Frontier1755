// Copyright Frontier1755. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierWeaponActor.generated.h"

class UFrontierWeaponDataAsset;
class UMeshComponent;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * Physical actor representation of an equipped or holstered weapon.
 * Exposes TraceStart, TraceEnd, and Muzzle sockets for melee sweeps and ballistics.
 */
UCLASS(BlueprintType, Blueprintable)
class FRONTIER1755_API AFrontierWeaponActor : public AActor
{
	GENERATED_BODY()

public:
	AFrontierWeaponActor();

	/** Associates this actor instance with its static UFrontierWeaponDataAsset definition. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Weapon")
	void InitializeWeapon(UFrontierWeaponDataAsset* InWeaponData);

	UFUNCTION(BlueprintPure, Category = "Frontier|Weapon")
	UFrontierWeaponDataAsset* GetWeaponData() const { return WeaponData; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Weapon")
	USkeletalMeshComponent* GetWeaponSkeletalMesh() const { return WeaponSkeletalMesh; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Weapon")
	UStaticMeshComponent* GetWeaponStaticMesh() const { return WeaponStaticMesh; }

	/** Returns the primary visual mesh component (SkeletalMesh if assigned, else StaticMesh). */
	UFUNCTION(BlueprintPure, Category = "Frontier|Weapon")
	UMeshComponent* GetActiveMeshComponent() const;

	/** Queries world-space TraceStart and TraceEnd socket locations for melee hit sweeps. */
	UFUNCTION(BlueprintPure, Category = "Frontier|Weapon")
	void GetMeleeTraceLocations(FVector& OutTraceStart, FVector& OutTraceEnd) const;

	/** Queries world-space transform of the Muzzle socket (falls back to actor transform). */
	UFUNCTION(BlueprintPure, Category = "Frontier|Weapon")
	FTransform GetMuzzleTransform() const;

	/** Snaps this weapon actor onto the target component socket (equipped hand or holster socket). */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Weapon")
	void AttachToCharacterSocket(USceneComponent* InTargetParent, FName InSocketName);

	/**
	 * Computes ergonomic relative hand/back/hip transforms when attached to a greybox character
	 * whose USkeletalMeshComponent does not yet have an imported skeleton asset with named sockets.
	 */
	static FTransform ResolveGreyboxSocketRelativeTransform(FName InSocketName);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Sockets")
	FName TraceStartSocketName = TEXT("TraceStart");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Sockets")
	FName TraceEndSocketName = TEXT("TraceEnd");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Frontier|Sockets")
	FName MuzzleSocketName = TEXT("Muzzle");

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<USkeletalMeshComponent> WeaponSkeletalMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Components")
	TObjectPtr<UStaticMeshComponent> WeaponStaticMesh = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<UFrontierWeaponDataAsset> WeaponData = nullptr;
};
