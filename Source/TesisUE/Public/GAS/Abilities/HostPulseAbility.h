#pragma once

#include "CoreMinimal.h"
#include "GAS/VelmaraGameplayAbility.h"
#include "HostPulseAbility.generated.h"

class UMaterialInterface;

UCLASS()
class TESISUE_API UHostPulseAbility : public UVelmaraGameplayAbility
{
	GENERATED_BODY()

public:
	UHostPulseAbility();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0"))
	float PulseRadius = 2000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0"))
	float PulseDuration = 9.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pulse", meta = (ClampMin = "0"))
	float BloodMarkDuration = 10.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pulse")
	TObjectPtr<UMaterialInterface> BloodMarkOverlayMaterial;
};
