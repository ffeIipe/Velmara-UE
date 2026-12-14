#include "GAS/Abilities/HostPulseAbility.h"

#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Subsystems/BloodMarkSubsystem.h"
#include "Subsystems/BloodSensePulseSubsystem.h"
#include "Subsystems/SpectralObjectsSubsystem.h"
#include "UI/Style/VelmaraUITheme.h"
#include "UObject/ConstructorHelpers.h"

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
		if (UBloodSensePulseSubsystem* Pulse = World->GetSubsystem<UBloodSensePulseSubsystem>())
		{
			Pulse->PlayPulse(Avatar, PulseRadius, PulseDuration);
		}
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
