#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_SolarBossFindEvadePoint.generated.h"

class APawn;
class UNavigationSystemV1;
class USolarBossBrainComponent;

struct FBTSolarBossEvadeMemory
{
	double NextRepathTime = 0.0;
	double HoldUntil = 0.0;
	double NextSunSearchTime = 0.0;
	double RelocateStartTime = 0.0;
	bool bRelocating = false;
	FVector Destination = FVector::ZeroVector;
};

UCLASS()
class TESISUE_API UBTTask_SolarBossFindEvadePoint : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_SolarBossFindEvadePoint();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(FBTSolarBossEvadeMemory); }

protected:
	bool TryFindSunlitPoint(const USolarBossBrainComponent& Brain, APawn& Pawn, const AActor& Target, const bool bInSun,
		UNavigationSystemV1& NavSystem, FVector& OutPoint) const;
	bool TryResolveSunLocation(const USolarBossBrainComponent& Brain, APawn& Pawn, const AActor& Target, UNavigationSystemV1& NavSystem,
		FBTSolarBossEvadeMemory& Memory, FVector& OutLocation) const;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector OutLocationKey;
};
