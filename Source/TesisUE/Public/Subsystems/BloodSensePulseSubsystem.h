#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BloodSensePulseSubsystem.generated.h"

class AActor;
class UCurveFloat;
class USoundBase;
class USoundAttenuation;
class UMaterialParameterCollection;

UCLASS()
class TESISUE_API UBloodSensePulseSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;

	virtual TStatId GetStatId() const override;

	virtual bool IsTickable() const override;

	void PlayPulse(const AActor* Source, float Radius, float HoldDuration);

private:
	enum class EPhase : uint8 { Idle, Rising, Holding, Falling };

	void LoadAssets();

	void PlaySound(USoundBase* Sound) const;

	void ApplyAlpha() const;

	void ApplyOrigin(const FVector& Origin, float Time) const;

	EPhase Phase = EPhase::Idle;

	float CurveTime = 0.f;

	float CurveSpeed = 0.55f;

	double HoldEndTime = 0.0;

	TWeakObjectPtr<const AActor> SourceActor;

	UPROPERTY()
	TObjectPtr<UMaterialParameterCollection> Collection;

	UPROPERTY()
	TObjectPtr<UCurveFloat> Curve;

	UPROPERTY()
	TObjectPtr<USoundBase> EnableSound;

	UPROPERTY()
	TObjectPtr<USoundBase> DisableSound;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> SoundAttenuation;
};
