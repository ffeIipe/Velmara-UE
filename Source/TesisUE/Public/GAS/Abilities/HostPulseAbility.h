#pragma once

#include "CoreMinimal.h"
#include "GAS/VelmaraGameplayAbility.h"
#include "HostPulseAbility.generated.h"

class UCurveFloat;
class UMaterialInterface;
class UMaterialParameterCollection;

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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pulse|Visual")
	TObjectPtr<UMaterialParameterCollection> BloodSenseCollection;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pulse|Visual")
	TObjectPtr<UCurveFloat> BloodSenseCurve;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pulse|Visual", meta = (ClampMin = "0.01"))
	float BloodSenseCurveSpeed = 0.55f;

private:
	enum class EVisualPhase : uint8 { Idle, Rising, Holding, Falling };

	void StartVisual(const AActor* Avatar);

	void TickVisual();

	void ApplyVisual(float Alpha) const;

	void ApplyOrigin(const FVector& Origin, float Time) const;

	EVisualPhase VisualPhase = EVisualPhase::Idle;

	float CurveTime = 0.f;

	double HoldEndTime = 0.0;

	FTimerHandle VisualTimer;

	TWeakObjectPtr<const AActor> VisualAvatar;
};
