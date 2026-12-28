// Copyright Frontier1755. All Rights Reserved.

#include "Core/FrontierHUD.h"

#include "AbilitySystemComponent.h"
#include "CanvasItem.h"
#include "Character/FrontierCharacterBase.h"
#include "Combat/FrontierBallisticsComponent.h"
#include "Combat/FrontierEquipmentComponent.h"
#include "Combat/FrontierWeaponDataAsset.h"
#include "Core/FrontierGameplayTags.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GAS/FrontierAttributeSet.h"
#include "GameFramework/PlayerController.h"
#include "Progression/FrontierBackgroundDataAsset.h"
#include "Progression/FrontierCampfireActor.h"
#include "Progression/FrontierMasteryComponent.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FrontierPlayerCharacter.h"
#include "GameFramework/GameModeBase.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#endif

AFrontierHUD::AFrontierHUD()
{
}

bool AFrontierHUD::BuildCharacterStatusSnapshot(
	const AFrontierCharacterBase* InCharacter,
	FFrontierHUDStatusSnapshot& OutSnapshot)
{
	OutSnapshot = FFrontierHUDStatusSnapshot();
	if (!IsValid(InCharacter))
	{
		return false;
	}

	if (const UFrontierAttributeSet* AttrSet = InCharacter->GetFrontierAttributeSet())
	{
		OutSnapshot.Health = AttrSet->GetHealth();
		OutSnapshot.MaxHealth = FMath::Max(AttrSet->GetMaxHealth(), 1.0f);
		OutSnapshot.Stamina = AttrSet->GetStamina();
		OutSnapshot.MaxStamina = FMath::Max(AttrSet->GetMaxStamina(), 1.0f);
		OutSnapshot.Posture = AttrSet->GetPosture();
		OutSnapshot.MaxPosture = FMath::Max(AttrSet->GetMaxPosture(), 1.0f);
		OutSnapshot.ReloadSpeedMult = AttrSet->GetReloadSpeedMult();
		OutSnapshot.AimSwayMult = AttrSet->GetAimSwayMult();
		OutSnapshot.ParryWindowBonus = AttrSet->GetParryWindowBonus();
	}

	if (const UAbilitySystemComponent* ASC = InCharacter->GetAbilitySystemComponent())
	{
		OutSnapshot.bIsAiming = InCharacter->IsAiming() || ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Aiming);
		OutSnapshot.bIsReloading = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Reloading);
		OutSnapshot.bIsBlocking = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_Blocking);
		OutSnapshot.bIsParryWindowActive = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_ParryWindow);
		OutSnapshot.bIsPostureBroken = ASC->HasMatchingGameplayTag(FrontierGameplayTags::State_Combat_PostureBroken);
		OutSnapshot.bIsObscuredBySmoke = ASC->HasMatchingGameplayTag(FrontierGameplayTags::Status_ObscuredBySmoke);
	}

	if (const UFrontierEquipmentComponent* EquipComp = InCharacter->GetEquipmentComponent())
	{
		OutSnapshot.ActiveSlot = EquipComp->GetActiveSlot();
		OutSnapshot.bIsWeaponDrawn = EquipComp->IsWeaponDrawn();

		const FFrontierWeaponInstanceState ActiveState = EquipComp->GetActiveWeaponState();
		OutSnapshot.CurrentReloadStage = ActiveState.CurrentReloadStage;
		OutSnapshot.PowderDampness = ActiveState.PowderDampness;

		if (const UFrontierWeaponDataAsset* WeaponData = ActiveState.WeaponData)
		{
			OutSnapshot.ActiveWeaponName = WeaponData->DisplayName;
			OutSnapshot.bIsRangedWeapon = WeaponData->bIsFirearm || (WeaponData->Category == EFrontierWeaponCategory::Bow);
			OutSnapshot.bIsBladeWeapon = (WeaponData->Category == EFrontierWeaponCategory::Blade);

			if (const UFrontierBallisticsComponent* BallisticsComp = InCharacter->GetBallisticsComponent())
			{
				OutSnapshot.EffectiveSpreadDegrees = BallisticsComp->CalculateEffectiveSpreadDegrees(WeaponData);
			}
		}
		else
		{
			OutSnapshot.ActiveWeaponName = FText::FromString(TEXT("Unarmed"));
		}
	}

	if (const UFrontierMasteryComponent* MasteryComp = InCharacter->GetMasteryComponent())
	{
		if (const UFrontierBackgroundDataAsset* ActiveBg = MasteryComp->GetActiveBackground())
		{
			OutSnapshot.ActiveBackgroundName = ActiveBg->BackgroundName;
		}
	}

	if (const UWorld* World = InCharacter->GetWorld())
	{
		for (TActorIterator<AFrontierCampfireActor> It(World); It; ++It)
		{
			const AFrontierCampfireActor* Campfire = *It;
			if (!IsValid(Campfire))
			{
				continue;
			}

			const float Reach = Campfire->InteractionRadiusCm + 50.0f;
			if (FVector::DistSquared(InCharacter->GetActorLocation(), Campfire->GetActorLocation()) <= FMath::Square(Reach))
			{
				OutSnapshot.bNearInteractiveCampfire = true;
				OutSnapshot.NearbyCampfirePresetCount = Campfire->GetBackgroundPresetCount();
				break;
			}
		}
	}

	return true;
}

void AFrontierHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas || !bShowHUD)
	{
		return;
	}

	const APlayerController* OwningPC = GetOwningPlayerController();
	const AFrontierCharacterBase* FrontierChar = OwningPC ? Cast<AFrontierCharacterBase>(OwningPC->GetPawn()) : nullptr;
	if (!FrontierChar)
	{
		return;
	}

	FFrontierHUDStatusSnapshot Snapshot;
	if (!BuildCharacterStatusSnapshot(FrontierChar, Snapshot))
	{
		return;
	}

	UFont* BodyFont = GEngine ? GEngine->GetMediumFont() : nullptr;
	const float ViewportW = Canvas->ClipX;
	const float ViewportH = Canvas->ClipY;

	// 1. Bottom-Left: Minimalist Frontier Vitals Panel (HP / POSTURE / STAMINA)
	const float PanelW = 356.0f;
	const float PanelH = 122.0f;
	const float PanelX = 24.0f;
	const float PanelY = ViewportH - PanelH - 24.0f;
	const float LabelX = PanelX + 14.0f;
	const float BarX = PanelX + 108.0f;
	const float BarW = PanelW - 124.0f;
	const float BarH = 20.0f;

	DrawRect(FLinearColor(0.05f, 0.05f, 0.04f, 0.72f), PanelX, PanelY, PanelW, PanelH);

	DrawMinimalStatusBar(
		LabelX,
		BarX,
		PanelY + 14.0f,
		BarW,
		BarH,
		Snapshot.Health / Snapshot.MaxHealth,
		FLinearColor(0.58f, 0.21f, 0.19f, 0.95f),
		TEXT("HP"));

	const FLinearColor PostureColor = Snapshot.bIsPostureBroken
		? FLinearColor(0.86f, 0.22f, 0.14f, 1.0f)
		: (Snapshot.bIsParryWindowActive
			? FLinearColor(0.42f, 0.85f, 0.92f, 1.0f)
			: FLinearColor(0.66f, 0.56f, 0.24f, 0.95f));

	DrawMinimalStatusBar(
		LabelX,
		BarX,
		PanelY + 51.0f,
		BarW,
		BarH,
		Snapshot.Posture / Snapshot.MaxPosture,
		PostureColor,
		TEXT("POSTURE"));

	DrawMinimalStatusBar(
		LabelX,
		BarX,
		PanelY + 88.0f,
		BarW,
		BarH,
		Snapshot.Stamina / Snapshot.MaxStamina,
		FLinearColor(0.29f, 0.50f, 0.34f, 0.95f),
		TEXT("STAMINA"));

	if (Snapshot.bIsObscuredBySmoke)
	{
		DrawRect(FLinearColor(0.10f, 0.12f, 0.13f, 0.78f), PanelX, PanelY - 34.0f, 240.0f, 26.0f);
		DrawText(TEXT("CONCEALED IN GUNSMOKE"), FLinearColor(0.76f, 0.88f, 0.90f, 0.95f), PanelX + 12.0f, PanelY - 29.0f, BodyFont, 0.85f);
	}

	// 2. Optional Extended Telemetry (Top-Left Background/Mastery & Bottom-Right Weapon/Reload Panel)
	const bool bShowWeaponContext = bShowExtendedTelemetry || Snapshot.bIsReloading || Snapshot.bIsAiming || (Snapshot.bIsRangedWeapon && Snapshot.PowderDampness > 0.05f);

	if (bShowExtendedTelemetry)
	{
		const FString BgTitle = Snapshot.ActiveBackgroundName.IsEmpty()
			? TEXT("Background: Frontier Wanderer")
			: FString::Printf(TEXT("Background: %s"), *Snapshot.ActiveBackgroundName.ToString());

		const FString MasteryLine = FString::Printf(
			TEXT("Reload x%.2f  |  Aim Sway x%.2f  |  Parry Window +%.0f ms"),
			Snapshot.ReloadSpeedMult,
			Snapshot.AimSwayMult,
			Snapshot.ParryWindowBonus * 1000.0f);

		DrawRect(FLinearColor(0.04f, 0.04f, 0.05f, 0.72f), 24.0f, 22.0f, 430.0f, 56.0f);
		DrawText(BgTitle, FLinearColor(0.95f, 0.85f, 0.62f, 1.0f), 34.0f, 28.0f, BodyFont, 1.05f);
		DrawText(MasteryLine, FLinearColor(0.80f, 0.82f, 0.84f, 1.0f), 34.0f, 50.0f, BodyFont, 0.90f);
	}

	if (bShowWeaponContext)
	{
		const float WepPanelW = 340.0f;
		const float WepPanelH = 92.0f;
		const float WepPanelX = ViewportW - WepPanelW - 24.0f;
		const float WepPanelY = ViewportH - WepPanelH - 24.0f;

		DrawRect(FLinearColor(0.05f, 0.05f, 0.04f, 0.72f), WepPanelX, WepPanelY, WepPanelW, WepPanelH);

		const FString StanceTag = Snapshot.bIsWeaponDrawn
			? TEXT("DRAWN")
			: (Snapshot.bIsBladeWeapon ? TEXT("SHEATHED") : TEXT("HOLSTERED"));

		DrawText(
			FString::Printf(TEXT("%s  (%s)"), *Snapshot.ActiveWeaponName.ToString(), *StanceTag),
			FLinearColor(0.92f, 0.86f, 0.72f, 0.95f),
			WepPanelX + 12.0f,
			WepPanelY + 10.0f,
			BodyFont,
			0.95f);

		if (Snapshot.bIsRangedWeapon)
		{
			FString StagePips;
			for (int32 StageIdx = 1; StageIdx <= 4; ++StageIdx)
			{
				StagePips += (StageIdx <= Snapshot.CurrentReloadStage) ? TEXT("[#] ") : TEXT("[ ] ");
			}

			const FString ReloadStatus = Snapshot.bIsReloading
				? FString::Printf(TEXT("RELOADING %s (%d/4)"), *StagePips, Snapshot.CurrentReloadStage)
				: (Snapshot.CurrentReloadStage >= 4
					? FString::Printf(TEXT("READY %s"), *StagePips)
					: FString::Printf(TEXT("STAGE %s (%d/4 - R)"), *StagePips, Snapshot.CurrentReloadStage));

			const FLinearColor ReloadColor = (Snapshot.CurrentReloadStage >= 4)
				? FLinearColor(0.55f, 0.82f, 0.55f, 1.0f)
				: FLinearColor(0.88f, 0.72f, 0.34f, 1.0f);

			DrawText(ReloadStatus, ReloadColor, WepPanelX + 12.0f, WepPanelY + 36.0f, BodyFont, 0.88f);

			const int32 DampPct = FMath::RoundToInt(Snapshot.PowderDampness * 100.0f);
			if (DampPct > 5 || bShowExtendedTelemetry)
			{
				const FLinearColor PowderColor = (DampPct > 5)
					? FLinearColor(0.52f, 0.76f, 0.94f, 1.0f)
					: FLinearColor(0.75f, 0.76f, 0.73f, 0.90f);

				const FString PowderLine = (DampPct > 5)
					? FString::Printf(TEXT("Powder Damp: %d%% (Dry at Campfire)"), DampPct)
					: TEXT("Powder: Dry");

				DrawText(PowderLine, PowderColor, WepPanelX + 12.0f, WepPanelY + 62.0f, BodyFont, 0.86f);
			}
		}
		else if (bShowExtendedTelemetry)
		{
			const FString MeleeHint = Snapshot.bIsBladeWeapon
				? TEXT("[LMB] Combo  [RMB] Parry  [R] Sheathe")
				: TEXT("[LMB] Combo  [RMB] Parry  [Q] Swap");
			DrawText(MeleeHint, FLinearColor(0.78f, 0.80f, 0.78f, 0.95f), WepPanelX + 12.0f, WepPanelY + 42.0f, BodyFont, 0.86f);
		}
	}

	// 3. Center Screen: Dynamic Ballistic Spread Reticle & Campfire Interaction Prompt
	if (Snapshot.bIsAiming)
	{
		DrawAimReticle(ViewportW * 0.5f, ViewportH * 0.5f, Snapshot.EffectiveSpreadDegrees);
	}

	if (Snapshot.bNearInteractiveCampfire)
	{
		const float PromptW = 440.0f;
		const float PromptH = 34.0f;
		const float PromptX = (ViewportW - PromptW) * 0.5f;
		const float PromptY = ViewportH - 168.0f;

		DrawRect(FLinearColor(0.06f, 0.05f, 0.04f, 0.78f), PromptX, PromptY, PromptW, PromptH);
		DrawText(
			FString::Printf(TEXT("[E] Campfire: Dry Powder & Cycle Background (%d)"), FMath::Max(Snapshot.NearbyCampfirePresetCount, 5)),
			FLinearColor(0.92f, 0.82f, 0.56f, 0.98f),
			PromptX + 14.0f,
			PromptY + 8.0f,
			BodyFont,
			0.92f);
	}
}

void AFrontierHUD::DrawMinimalStatusBar(
	float InLabelX,
	float InBarX,
	float InY,
	float InBarWidth,
	float InBarHeight,
	float InPct,
	const FLinearColor& InFillColor,
	const FString& InLabel)
{
	const float ClampedPct = FMath::Clamp(InPct, 0.0f, 1.0f);
	UFont* SmallFont = GEngine ? GEngine->GetSmallFont() : nullptr;

	// Muted warm-parchment label on the left
	DrawText(InLabel, FLinearColor(0.84f, 0.81f, 0.72f, 0.95f), InLabelX, InY + 2.0f, SmallFont, 0.95f);

	// Recessed dark bar track
	DrawRect(FLinearColor(0.08f, 0.08f, 0.07f, 0.82f), InBarX, InY, InBarWidth, InBarHeight);

	// Desaturated earthy fill
	if (ClampedPct > KINDA_SMALL_NUMBER)
	{
		DrawRect(InFillColor, InBarX + 2.0f, InY + 2.0f, (InBarWidth - 4.0f) * ClampedPct, InBarHeight - 4.0f);
	}

	// Crisp 1px muted-tan border frame matching the frontier aesthetic
	const FLinearColor BorderColor(0.45f, 0.42f, 0.34f, 0.85f);
	DrawLine(InBarX, InY, InBarX + InBarWidth, InY, BorderColor, 1.0f);
	DrawLine(InBarX, InY + InBarHeight, InBarX + InBarWidth, InY + InBarHeight, BorderColor, 1.0f);
	DrawLine(InBarX, InY, InBarX, InY + InBarHeight, BorderColor, 1.0f);
	DrawLine(InBarX + InBarWidth, InY, InBarX + InBarWidth, InY + InBarHeight, BorderColor, 1.0f);
}

void AFrontierHUD::DrawAimReticle(float InCenterX, float InCenterY, float InSpreadDegrees)
{
	const float GapPx = FMath::Clamp(6.0f + InSpreadDegrees * 14.0f, 6.0f, 68.0f);
	const float TickLen = 10.0f;
	const FLinearColor ReticleColor(0.95f, 0.92f, 0.80f, 0.90f);

	DrawLine(InCenterX - GapPx - TickLen, InCenterY, InCenterX - GapPx, InCenterY, ReticleColor, 1.5f);
	DrawLine(InCenterX + GapPx, InCenterY, InCenterX + GapPx + TickLen, InCenterY, ReticleColor, 1.5f);
	DrawLine(InCenterX, InCenterY - GapPx - TickLen, InCenterX, InCenterY - GapPx, ReticleColor, 1.5f);
	DrawLine(InCenterX, InCenterY + GapPx, InCenterX, InCenterY + GapPx + TickLen, ReticleColor, 1.5f);
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFrontierHUDStatusAndInteractInputWiringTest,
	"Frontier1755.VerticalSlice.HUDStatusAndInteractInputWiring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontierHUDStatusAndInteractInputWiringTest::RunTest(const FString& Parameters)
{
	// 1. Verify AFrontierHUD::BuildCharacterStatusSnapshot reflects Reload Stage, Posture, Powder Dampness, Background, and Campfire proximity
	UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FrontierHUDTestWorld"), GetTransientPackage());
	if (!TestNotNull(TEXT("Transient world created"), TempWorld))
	{
		return false;
	}

	AFrontierPlayerCharacter* PlayerChar = TempWorld->SpawnActor<AFrontierPlayerCharacter>(FVector(0.0f, 0.0f, 88.0f), FRotator::ZeroRotator);
	AFrontierCampfireActor* Campfire = TempWorld->SpawnActor<AFrontierCampfireActor>(FVector(150.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	PlayerChar->InitializeAbilitySystem();
	Campfire->EnsureDefaultBackgroundPresetsLoaded();

	if (Campfire->GetBackgroundPresetCount() > 0)
	{
		Campfire->HotSwapBackgroundByIndex(PlayerChar, 0);
	}

	PlayerChar->GetEquipmentComponent()->SetReloadStageForSlot(PlayerChar->GetEquipmentComponent()->GetActiveSlot(), 2);
	PlayerChar->GetEquipmentComponent()->SetPowderDampnessForAllSlots(0.60f);
	PlayerChar->GetAbilitySystemComponent()->SetNumericAttributeBase(UFrontierAttributeSet::GetPostureAttribute(), 72.0f);

	FFrontierHUDStatusSnapshot Snapshot;
	TestTrue(TEXT("Built HUD status snapshot"), AFrontierHUD::BuildCharacterStatusSnapshot(PlayerChar, Snapshot));
	TestEqual(TEXT("Snapshot tracks CurrentReloadStage == 2"), Snapshot.CurrentReloadStage, 2);
	TestEqual(TEXT("Snapshot tracks Posture == 72.0"), Snapshot.Posture, 72.0f);
	TestTrue(TEXT("Snapshot tracks PowderDampness == 0.60"), FMath::IsNearlyEqual(Snapshot.PowderDampness, 0.60f, 0.01f));
	TestTrue(TEXT("Snapshot detects nearby interactive Campfire"), Snapshot.bNearInteractiveCampfire);

	// 2. Verify player TryInteractWithNearbyCampfire(true) dries powder and cycles active DA_BG_* preset reflected in HUD snapshot
	if (Campfire->GetBackgroundPresetCount() >= 2)
	{
		const FString InitialBgStr = Snapshot.ActiveBackgroundName.ToString();
		TestTrue(TEXT("Player interacted with nearby Campfire to cycle background"), PlayerChar->TryInteractWithNearbyCampfire(true));

		FFrontierHUDStatusSnapshot PostInteractSnapshot;
		AFrontierHUD::BuildCharacterStatusSnapshot(PlayerChar, PostInteractSnapshot);
		TestEqual(TEXT("Campfire interaction dried PowderDampness -> 0.0 in HUD snapshot"), PostInteractSnapshot.PowderDampness, 0.0f);
		TestNotEqual(TEXT("Campfire interaction cycled active BackgroundName in HUD snapshot"), PostInteractSnapshot.ActiveBackgroundName.ToString(), InitialBgStr);
	}

	TempWorld->DestroyWorld(false);

	// 3. Verify disk assets: IA_Interact & IA_QuickSwap bound on BP_PlayerCharacter and AFrontierHUD wired on BP_FrontierGameMode
	UClass* PlayerBPClass = LoadClass<AFrontierPlayerCharacter>(nullptr, TEXT("/Game/Frontier1755/Blueprints/Characters/BP_PlayerCharacter.BP_PlayerCharacter_C"));
	if (TestNotNull(TEXT("Loaded BP_PlayerCharacter_C"), PlayerBPClass))
	{
		const AFrontierPlayerCharacter* PlayerCDO = GetDefault<AFrontierPlayerCharacter>(PlayerBPClass);
		TestNotNull(TEXT("BP_PlayerCharacter has IA_Interact bound"), PlayerCDO->IA_Interact.Get());
		TestNotNull(TEXT("BP_PlayerCharacter has IA_QuickSwap bound"), PlayerCDO->IA_QuickSwap.Get());
		TestNotNull(TEXT("BP_PlayerCharacter has IMC_Default bound"), PlayerCDO->IMC_Default.Get());
	}

	UClass* GameModeBPClass = LoadClass<AGameModeBase>(nullptr, TEXT("/Game/Frontier1755/Blueprints/BP_FrontierGameMode.BP_FrontierGameMode_C"));
	if (TestNotNull(TEXT("Loaded BP_FrontierGameMode_C"), GameModeBPClass))
	{
		const AGameModeBase* GameModeCDO = GetDefault<AGameModeBase>(GameModeBPClass);
		TestTrue(
			TEXT("BP_FrontierGameMode uses AFrontierHUD"),
			GameModeCDO->HUDClass != nullptr && GameModeCDO->HUDClass->IsChildOf(AFrontierHUD::StaticClass()));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
