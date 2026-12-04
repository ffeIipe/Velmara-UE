#include "GAS/AbilityTasks/AbilityTask_AttackLunge.h"

#include "DataAssets/Items/Weapons/SwordData.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/ComboNode.h"

namespace
{
	bool ChainContains(const UComboNode* Root, const UComboNode* Target, TSet<const UComboNode*>& Visited)
	{
		if (!Root || Visited.Contains(Root)) return false;
		if (Root == Target) return true;

		Visited.Add(Root);
		return ChainContains(Root->NextActionInputTap, Target, Visited)
			|| ChainContains(Root->NextActionInputHold, Target, Visited);
	}
}

UAbilityTask_AttackLunge* UAbilityTask_AttackLunge::AttackLunge(UGameplayAbility* OwningAbility, const USwordData* SwordData, const UComboNode* ComboNode, const AActor* WarpTarget)
{
	UAbilityTask_AttackLunge* Task = NewAbilityTask<UAbilityTask_AttackLunge>(OwningAbility);
	Task->SwordData = SwordData;
	Task->ComboNode = ComboNode;
	Task->bHasWarpTarget = WarpTarget != nullptr;
	return Task;
}

bool UAbilityTask_AttackLunge::IsGroundOrAirNode() const
{
	if (!SwordData || !ComboNode) return false;

	TSet<const UComboNode*> Visited;
	return ChainContains(SwordData->FirstGroundAction, ComboNode, Visited)
		|| ChainContains(SwordData->FirstAirAction, ComboNode, Visited);
}

void UAbilityTask_AttackLunge::Activate()
{
	Super::Activate();

	ACharacter* Character = Cast<ACharacter>(GetAvatarActor());
	if (bHasWarpTarget || !Character || !Character->IsPlayerControlled() || !IsGroundOrAirNode()
		|| ComboNode->LungeDistance <= 0.f || ComboNode->LungeDuration <= 0.f)
	{
		EndTask();
		return;
	}

	FVector Direction = Character->GetLastMovementInputVector().GetSafeNormal2D();
	if (Direction.IsZero())
	{
		Direction = Character->GetActorForwardVector().GetSafeNormal2D();
	}
	else
	{
		Character->SetActorRotation(Direction.Rotation());
	}

	Velocity = Direction * (ComboNode->LungeDistance / ComboNode->LungeDuration);
	RemainingTime = ComboNode->LungeDuration;
	bTickingTask = true;
}

void UAbilityTask_AttackLunge::TickTask(const float DeltaTime)
{
	Super::TickTask(DeltaTime);

	const ACharacter* Character = Cast<ACharacter>(GetAvatarActor());
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement || !Movement->UpdatedComponent)
	{
		EndTask();
		return;
	}

	const float Step = FMath::Min(DeltaTime, RemainingTime);
	const FVector Delta = Velocity * Step;
	RemainingTime -= Step;

	FHitResult Hit;
	Movement->SafeMoveUpdatedComponent(Delta, Movement->UpdatedComponent->GetComponentQuat(), true, Hit);

	if (Hit.IsValidBlockingHit())
	{
		if (!Movement->IsWalkable(Hit))
		{
			EndTask();
			return;
		}
		const FVector RampDelta = FVector::VectorPlaneProject(Delta * (1.f - Hit.Time), Hit.Normal);
		Movement->SafeMoveUpdatedComponent(RampDelta, Movement->UpdatedComponent->GetComponentQuat(), true, Hit);
	}

	if (RemainingTime <= 0.f)
	{
		EndTask();
	}
}
