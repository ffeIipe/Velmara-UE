#pragma once

#include "CoreMinimal.h"
#include "GAS/VelmaraGameplayAbility.h"
#include "SkeletonMageBlinkAbility.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class USoundBase;

UCLASS()
class TESISUE_API USkeletonMageBlinkAbility : public UVelmaraGameplayAbility
{
	GENERATED_BODY()

public:
	USkeletonMageBlinkAbility();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink", meta = (ClampMin = "0"))
	float TriggerRange = 450.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink", meta = (ClampMin = "0"))
	float MinDistanceFromTarget = 900.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink", meta = (ClampMin = "0"))
	float MaxDistanceFromTarget = 1400.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink", meta = (ClampMin = "0"))
	float VanishDuration = 0.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink")
	bool bBlinkToEventLocation = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink|Player", meta = (ClampMin = "100"))
	float PlayerBlinkRange = 1200.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink|Player", meta = (ClampMin = "50"))
	float PlayerVerticalReach = 600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink|Player")
	TObjectPtr<UNiagaraSystem> AimMarkerEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink|Feedback")
	TObjectPtr<UNiagaraSystem> VanishEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink|Feedback")
	TObjectPtr<UNiagaraSystem> AppearEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blink|Feedback")
	TObjectPtr<USoundBase> BlinkSound;

private:
	UFUNCTION()
	void Reappear();

	UFUNCTION()
	void ReleaseAim(float TimeHeld);

	void StartAiming();

	void UpdateAim();

	void StopAiming();

	void VanishThenReappear();

	bool FindAimedDestination(FVector& OutLocation) const;

	void SetVanished(bool bVanish);

	AActor* FindTarget(const AActor* Avatar) const;

	bool FindDestination(const AActor* Avatar, const AActor* Target, FVector& OutLocation) const;

	FVector Destination = FVector::ZeroVector;

	TWeakObjectPtr<AActor> BlinkTarget;

	bool bVanished = false;

	bool bAiming = false;

	bool bHasAimedDestination = false;

	bool bFrozeMovement = false;

	FTimerHandle AimTimer;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> AimMarker;
};
