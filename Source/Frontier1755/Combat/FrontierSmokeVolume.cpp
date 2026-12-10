// Copyright Frontier1755. All Rights Reserved.

#include "Combat/FrontierSmokeVolume.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SphereComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NiagaraComponent.h"

AFrontierSmokeVolume::AFrontierSmokeVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	SmokeSphere = CreateDefaultSubobject<USphereComponent>(TEXT("SmokeSphere"));
	SetRootComponent(SmokeSphere);
	SmokeSphere->InitSphereRadius(DefaultSmokeRadiusCm);
	SmokeSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SmokeSphere->SetCollisionObjectType(ECC_WorldDynamic);
	SmokeSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	SmokeSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	SmokeSphere->SetGenerateOverlapEvents(true);

	SmokeVFXComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SmokeVFXComponent"));
	SmokeVFXComponent->SetupAttachment(SmokeSphere);
	SmokeVFXComponent->bAutoActivate = false;
}

void AFrontierSmokeVolume::BeginPlay()
{
	Super::BeginPlay();

	SmokeSphere->SetSphereRadius(SmokeRadiusCm, true);
	SmokeSphere->OnComponentBeginOverlap.AddDynamic(this, &AFrontierSmokeVolume::OnSmokeSphereBeginOverlap);
	SmokeSphere->OnComponentEndOverlap.AddDynamic(this, &AFrontierSmokeVolume::OnSmokeSphereEndOverlap);

	if (SmokeDurationSeconds > 0.0f)
	{
		SetLifeSpan(SmokeDurationSeconds);
	}

	if (SmokeVFXComponent && SmokeNiagaraAsset)
	{
		SmokeVFXComponent->SetAsset(SmokeNiagaraAsset);
		SmokeVFXComponent->Activate(true);
	}

	TArray<AActor*> InitialOverlappingActors;
	SmokeSphere->GetOverlappingActors(InitialOverlappingActors);
	for (AActor* OverlappingActor : InitialOverlappingActors)
	{
		if (IsValid(OverlappingActor) && OverlappingActor != this)
		{
			ObscuredActors.Add(OverlappingActor);
			ApplySmokeTagToActor(OverlappingActor, true);
		}
	}
}

void AFrontierSmokeVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TWeakObjectPtr<AActor>& WeakActor : ObscuredActors)
	{
		if (AActor* TrackedActor = WeakActor.Get())
		{
			ApplySmokeTagToActor(TrackedActor, false);
		}
	}
	ObscuredActors.Empty();

	Super::EndPlay(EndPlayReason);
}

void AFrontierSmokeVolume::SetSmokeRadiusCm(float InRadiusCm)
{
	SmokeRadiusCm = FMath::Max(InRadiusCm, 10.0f);
	if (SmokeSphere)
	{
		SmokeSphere->SetSphereRadius(SmokeRadiusCm, true);
	}
}

float AFrontierSmokeVolume::GetSmokeRadiusCm() const
{
	return SmokeSphere ? SmokeSphere->GetUnscaledSphereRadius() : SmokeRadiusCm;
}

bool AFrontierSmokeVolume::IsSightlineObscuredBySmoke(
	const UObject* WorldContextObject,
	const FVector& Start,
	const FVector& End)
{
	if (!WorldContextObject)
	{
		return false;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return false;
	}

	for (TActorIterator<AFrontierSmokeVolume> It(World); It; ++It)
	{
		const AFrontierSmokeVolume* Volume = *It;
		if (!IsValid(Volume))
		{
			continue;
		}

		const FVector Center = Volume->GetActorLocation();
		const float Radius = Volume->GetSmokeRadiusCm();
		const float DistToSegment = FMath::PointDistToSegment(Center, Start, End);
		if (DistToSegment <= Radius)
		{
			return true;
		}
	}

	return false;
}

void AFrontierSmokeVolume::OnSmokeSphereBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!IsValid(OtherActor) || OtherActor == this)
	{
		return;
	}

	if (!ObscuredActors.Contains(OtherActor))
	{
		ObscuredActors.Add(OtherActor);
		ApplySmokeTagToActor(OtherActor, true);
	}
}

void AFrontierSmokeVolume::OnSmokeSphereEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (!OtherActor)
	{
		return;
	}

	if (ObscuredActors.Remove(OtherActor) > 0)
	{
		ApplySmokeTagToActor(OtherActor, false);
	}
}

void AFrontierSmokeVolume::ApplySmokeTagToActor(AActor* TargetActor, bool bObscured)
{
	if (!TargetActor)
	{
		return;
	}

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor);
	if (!TargetASC)
	{
		return;
	}

	if (bObscured)
	{
		if (!TargetASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_ObscuredBySmoke))
		{
			TargetASC->AddLooseGameplayTag(FrontierGameplayTags::Status_ObscuredBySmoke);
		}
	}
	else
	{
		TargetASC->RemoveLooseGameplayTag(FrontierGameplayTags::Status_ObscuredBySmoke);
	}
}
