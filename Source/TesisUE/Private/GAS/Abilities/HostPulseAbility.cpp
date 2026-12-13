#include "GAS/Abilities/HostPulseAbility.h"

#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Subsystems/BloodMarkSubsystem.h"
#include "Subsystems/SpectralObjectsSubsystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/Texture2D.h"
#include "UI/Style/VelmaraUITheme.h"

namespace
{
	constexpr float VisualTickInterval = 1.f / 60.f;
}

UHostPulseAbility::UHostPulseAbility()
{
	AbilityInputID = EVelmaraAbilityInputID::Skill1;
	PlayerCooldown = 1.5f;
	PlayerEnergyCost = 5.f;

	static ConstructorHelpers::FObjectFinder<UTexture2D> HUDIconFinder(VelmaraUIPaths::IconMenuDisplay);
	HUDIcon = HUDIconFinder.Object;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> OverlayFinder(TEXT("/Game/BloodsenseV2/M_BloodMark_Overlay.M_BloodMark_Overlay"));
	if (OverlayFinder.Succeeded())
	{
		BloodMarkOverlayMaterial = OverlayFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialParameterCollection> CollectionFinder(TEXT("/Game/BloodsenseV2/PC_BloodSenseV2.PC_BloodSenseV2"));
	if (CollectionFinder.Succeeded())
	{
		BloodSenseCollection = CollectionFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UCurveFloat> CurveFinder(TEXT("/Game/Blueprints/Curves/CF_LaunchUpCharacter.CF_LaunchUpCharacter"));
	if (CurveFinder.Succeeded())
	{
		BloodSenseCurve = CurveFinder.Object;
	}
}

bool UHostPulseAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsPlayerControlledAvatar(ActorInfo) && Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UHostPulseAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const AActor* Avatar = GetAvatarActorFromActorInfo();
	UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
	if (World)
	{
		const FVector Origin = Avatar->GetActorLocation();
		if (USpectralObjectsSubsystem* Spectral = World->GetSubsystem<USpectralObjectsSubsystem>())
		{
			Spectral->ActivateSpectralObjectsInRange(Origin, PulseRadius, PulseDuration);
		}
		if (UBloodMarkSubsystem* BloodMarks = World->GetSubsystem<UBloodMarkSubsystem>())
		{
			BloodMarks->MarkEnemiesInRange(Origin, PulseRadius, BloodMarkDuration, BloodMarkOverlayMaterial);
		}
		StartVisual(Avatar);
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UHostPulseAbility::StartVisual(const AActor* Avatar)
{
	UWorld* World = Avatar->GetWorld();
	if (!BloodSenseCollection || !World) return;

	VisualAvatar = Avatar;
	ApplyOrigin(Avatar->GetActorLocation(), World->GetTimeSeconds());
	UKismetMaterialLibrary::SetScalarParameterValue(World, BloodSenseCollection, TEXT("PulseRadius"), PulseRadius);

	HoldEndTime = World->GetTimeSeconds() + PulseDuration;
	if (VisualPhase == EVisualPhase::Idle || VisualPhase == EVisualPhase::Falling)
	{
		VisualPhase = EVisualPhase::Rising;
	}
	World->GetTimerManager().SetTimer(VisualTimer, this, &UHostPulseAbility::TickVisual, VisualTickInterval, true);
}

void UHostPulseAbility::TickVisual()
{
	UWorld* World = VisualAvatar.IsValid() ? VisualAvatar->GetWorld() : nullptr;
	if (!World)
	{
		VisualPhase = EVisualPhase::Idle;
		return;
	}

	float CurveMin = 0.f;
	float CurveMax = 1.f;
	if (BloodSenseCurve)
	{
		BloodSenseCurve->GetTimeRange(CurveMin, CurveMax);
	}
	const float Step = VisualTickInterval * BloodSenseCurveSpeed;

	if (VisualPhase == EVisualPhase::Holding && World->GetTimeSeconds() >= HoldEndTime)
	{
		VisualPhase = EVisualPhase::Falling;
	}

	if (VisualPhase == EVisualPhase::Rising)
	{
		CurveTime = FMath::Min(CurveTime + Step, CurveMax);
		ApplyOrigin(VisualAvatar->GetActorLocation(), 1.f);
		if (CurveTime >= CurveMax)
		{
			VisualPhase = EVisualPhase::Holding;
		}
	}
	else if (VisualPhase == EVisualPhase::Falling)
	{
		CurveTime = FMath::Max(CurveTime - Step, 0.f);
		if (CurveTime <= 0.f)
		{
			VisualPhase = EVisualPhase::Idle;
			World->GetTimerManager().ClearTimer(VisualTimer);
		}
	}

	ApplyVisual(BloodSenseCurve ? BloodSenseCurve->GetFloatValue(CurveTime) : FMath::Clamp(CurveTime / CurveMax, 0.f, 1.f));
}

void UHostPulseAbility::ApplyVisual(const float Alpha) const
{
	if (const AActor* Avatar = VisualAvatar.Get())
	{
		UKismetMaterialLibrary::SetScalarParameterValue(Avatar->GetWorld(), BloodSenseCollection, TEXT("Alpha"), Alpha);
	}
}

void UHostPulseAbility::ApplyOrigin(const FVector& Origin, const float Time) const
{
	if (const AActor* Avatar = VisualAvatar.Get())
	{
		UKismetMaterialLibrary::SetVectorParameterValue(Avatar->GetWorld(), BloodSenseCollection, TEXT("PulseOrigin"),
			FLinearColor(Origin.X, Origin.Y, Origin.Z, Time));
	}
}
