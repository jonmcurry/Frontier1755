// Copyright Frontier1755. All Rights Reserved.

#include "Combat/FrontierSmokeVolume.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SphereComponent.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/OverlapResult.h"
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

	RefreshObscuredActorsInRadius();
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

	RefreshObscuredActorsInRadius();
}

void AFrontierSmokeVolume::RefreshObscuredActorsInRadius()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<FOverlapResult> OverlapResults;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FrontierSmokeSphereScan), false, this);
	World->OverlapMultiByChannel(
		OverlapResults,
		GetActorLocation(),
		FQuat::Identity,
		ECC_Pawn,
		FCollisionShape::MakeSphere(GetSmokeRadiusCm()),
		QueryParams);

	TSet<TWeakObjectPtr<AActor>> NewlyOverlapping;
	for (const FOverlapResult& Overlap : OverlapResults)
	{
		AActor* HitActor = Overlap.GetActor();
		if (IsValid(HitActor) && HitActor != this)
		{
			NewlyOverlapping.Add(HitActor);
			if (!ObscuredActors.Contains(HitActor))
			{
				ObscuredActors.Add(HitActor);
				ApplySmokeTagToActor(HitActor, true);
			}
		}
	}

	for (TSet<TWeakObjectPtr<AActor>>::TIterator It = ObscuredActors.CreateIterator(); It; ++It)
	{
		AActor* ExistingActor = It->Get();
		if (!ExistingActor || !NewlyOverlapping.Contains(ExistingActor))
		{
			if (ExistingActor)
			{
				ApplySmokeTagToActor(ExistingActor, false);
			}
			It.RemoveCurrent();
		}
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
