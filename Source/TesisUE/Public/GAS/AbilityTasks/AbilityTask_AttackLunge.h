#pragma once

#include "CoreMinimal.h"
#include "Abilities/Tasks/AbilityTask.h"
#include "AbilityTask_AttackLunge.generated.h"

class UComboNode;
class USwordData;

UCLASS()
class TESISUE_API UAbilityTask_AttackLunge : public UAbilityTask
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Ability|Tasks", meta = (HidePin = "OwningAbility", DefaultToSelf = "OwningAbility", BlueprintInternalUseOnly = "TRUE"))
	static UAbilityTask_AttackLunge* AttackLunge(UGameplayAbility* OwningAbility, const USwordData* SwordData, const UComboNode* ComboNode, const AActor* WarpTarget);

protected:
	virtual void Activate() override;
	virtual void TickTask(float DeltaTime) override;

private:
	bool IsGroundOrAirNode() const;

	UPROPERTY()
	TObjectPtr<const USwordData> SwordData;

	UPROPERTY()
	TObjectPtr<const UComboNode> ComboNode;

	bool bHasWarpTarget = false;
	FVector Velocity = FVector::ZeroVector;
	float RemainingTime = 0.f;
};
