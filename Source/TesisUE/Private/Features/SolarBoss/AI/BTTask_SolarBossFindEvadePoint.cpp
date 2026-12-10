#include "Features/SolarBoss/AI/BTTask_SolarBossFindEvadePoint.h"

#include "AIController.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Features/SolarBoss/Components/SolarBossBrainComponent.h"
#include "Features/SolarBoss/Data/SolarBossConfigDataAsset.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

UBTTask_SolarBossFindEvadePoint::UBTTask_SolarBossFindEvadePoint()
{
	NodeName = TEXT("Solar Boss Find Evade Point");

	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(ThisClass, TargetActorKey), AActor::StaticClass());
	TargetActorKey.SelectedKeyName = TEXT("TargetActor");
	OutLocationKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(ThisClass, OutLocationKey));
	OutLocationKey.SelectedKeyName = TEXT("MoveLocation");
}

void UBTTask_SolarBossFindEvadePoint::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		TargetActorKey.ResolveSelectedKey(*BBAsset);
		OutLocationKey.ResolveSelectedKey(*BBAsset);
	}
}

bool UBTTask_SolarBossFindEvadePoint::TryResolveSunLocation(const USolarBossBrainComponent& Brain, APawn& Pawn, const AActor& Target,
	UNavigationSystemV1& NavSystem, FBTSolarBossEvadeMemory& Memory, FVector& OutLocation) const
{
	const USolarBossConfigDataAsset* Config = Brain.Config;
	const UWorld* World = Pawn.GetWorld();
	const double Now = World->GetTimeSeconds();
	const FVector BossLocation = Pawn.GetNavAgentLocation();
	const bool bThreatened = FVector::Dist2D(BossLocation, Target.GetActorLocation()) < Config->EvadeMinSafeDistance;
	const bool bInSun = Brain.IsLocationSunlit(BossLocation);

	if (Memory.bRelocating)
	{
		const bool bReachedDestination = FVector::Dist2D(BossLocation, Memory.Destination) <= 300.f;
		const bool bStoppedInSun = bInSun && Now > Memory.RelocateStartTime + 1.0 && Pawn.GetVelocity().Size2D() < 10.f;
		if (bReachedDestination || bStoppedInSun)
		{
			Memory.bRelocating = false;
		}
		else if ((!bThreatened || Now < Memory.NextSunSearchTime) && Brain.IsLocationSunlit(Memory.Destination))
		{
			OutLocation = Memory.Destination;
			return true;
		}
	}

	if (!Memory.bRelocating && bInSun && !bThreatened)
	{
		if (Memory.HoldUntil <= 0.0)
		{
			Memory.HoldUntil = Now + Brain.GetSunPatchHoldTime();
		}

		if (Now < Memory.HoldUntil)
		{
			const FRotator CurrentRotation = Pawn.GetActorRotation();
			const FRotator LookAtRotation = (Target.GetActorLocation() - Pawn.GetActorLocation()).Rotation();
			const FRotator NewRotation = FMath::RInterpTo(CurrentRotation, LookAtRotation, World->GetDeltaSeconds(), Config->SunFacingInterpSpeed);
			Pawn.SetActorRotation(FRotator(CurrentRotation.Pitch, NewRotation.Yaw, CurrentRotation.Roll));

			OutLocation = BossLocation;
			return true;
		}
	}

	if (Now < Memory.NextSunSearchTime) return false;
	Memory.NextSunSearchTime = Now + Config->EvadeRepathInterval;

	FVector Point;
	if (!TryFindSunlitPoint(Brain, Pawn, Target, bInSun, NavSystem, Point))
	{
		if (!bInSun || bThreatened) return false;

		Memory.HoldUntil = Now + Brain.GetSunPatchHoldTime();
		OutLocation = BossLocation;
		return true;
	}

	Memory.bRelocating = true;
	Memory.RelocateStartTime = Now;
	Memory.Destination = Point;
	Memory.HoldUntil = 0.0;
	OutLocation = Point;
	return true;
}

bool UBTTask_SolarBossFindEvadePoint::TryFindSunlitPoint(const USolarBossBrainComponent& Brain, APawn& Pawn, const AActor& Target,
	const bool bInSun, UNavigationSystemV1& NavSystem, FVector& OutPoint) const
{
	const USolarBossConfigDataAsset* Config = Brain.Config;
	const FVector ArenaOrigin = Brain.GetArenaOrigin();
	const FVector BossLocation = Pawn.GetNavAgentLocation();
	const FVector TargetLocation = Target.GetActorLocation();
	const float Spacing = Config->SunGridSpacing;
	const int32 HalfCells = FMath::CeilToInt(Config->ArenaRadius / Spacing);

	TArray<TPair<float, FVector>> Candidates;

	for (int32 X = -HalfCells; X <= HalfCells; ++X)
	{
		for (int32 Y = -HalfCells; Y <= HalfCells; ++Y)
		{
			const FVector Cell = ArenaOrigin + FVector(X * Spacing, Y * Spacing, 0.f);
			if (FVector::Dist2D(Cell, ArenaOrigin) > Config->ArenaRadius) continue;

			FNavLocation Projected;
			if (!NavSystem.ProjectPointToNavigation(Cell, Projected, FVector(Spacing, Spacing, 600.f))) continue;
			if (bInSun && FVector::Dist2D(Projected.Location, BossLocation) < Config->SunPatchMinHopDistance) continue;
			if (!Brain.IsLocationSunlit(Projected.Location)) continue;

			const float DistanceToTarget = FVector::Dist2D(Projected.Location, TargetLocation);
			const float Score = DistanceToTarget < Config->EvadeMinSafeDistance
				? DistanceToTarget - 100000.f
				: -FMath::Abs(DistanceToTarget - Config->EvadePreferredDistance) - 0.35f * FVector::Dist2D(Projected.Location, BossLocation);

			Candidates.Add(TPair<float, FVector>(Score, Projected.Location));
		}
	}

	Candidates.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key > B.Key; });

	const int32 PathChecks = FMath::Min(Candidates.Num(), Config->SunPathCandidates);
	for (int32 Index = 0; Index < PathChecks; ++Index)
	{
		const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(Pawn.GetWorld(), Pawn.GetActorLocation(),
			Candidates[Index].Value, &Pawn);
		if (Path && Path->IsValid() && !Path->IsPartial())
		{
			OutPoint = Candidates[Index].Value;
			return true;
		}
	}

	return false;
}

EBTNodeResult::Type UBTTask_SolarBossFindEvadePoint::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	FBTSolarBossEvadeMemory* Memory = CastInstanceNodeMemory<FBTSolarBossEvadeMemory>(NodeMemory);
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	APawn* Pawn = OwnerComp.GetAIOwner() ? OwnerComp.GetAIOwner()->GetPawn() : nullptr;
	const USolarBossBrainComponent* Brain = Pawn ? Pawn->FindComponentByClass<USolarBossBrainComponent>() : nullptr;
	const AActor* Target = Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(TargetActorKey.SelectedKeyName)) : nullptr;
	UNavigationSystemV1* NavSystem = Pawn ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(Pawn->GetWorld()) : nullptr;
	if (!Brain || !Brain->IsReady() || !Target || !NavSystem) return EBTNodeResult::Failed;

	if (Brain->IsSunSeekingActive())
	{
		FVector SunLocation;
		if (TryResolveSunLocation(*Brain, *Pawn, *Target, *NavSystem, *Memory, SunLocation))
		{
			Blackboard->SetValueAsVector(OutLocationKey.SelectedKeyName, SunLocation);
			return EBTNodeResult::Succeeded;
		}
	}

	const double Now = Pawn->GetWorld()->GetTimeSeconds();
	if (Now < Memory->NextRepathTime && Blackboard->IsVectorValueSet(OutLocationKey.SelectedKeyName)) return EBTNodeResult::Succeeded;

	const USolarBossConfigDataAsset* Config = Brain->Config;
	const FVector TargetLocation = Target->GetActorLocation();
	const FVector ArenaOrigin = Brain->GetArenaOrigin();

	FVector Away = (Pawn->GetActorLocation() - TargetLocation).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = -Target->GetActorForwardVector().GetSafeNormal2D();
	}

	FVector Best = FAISystem::InvalidLocation;
	float BestScore = -TNumericLimits<float>::Max();
	const float FirstSide = FMath::RandBool() ? 1.f : -1.f;

	for (int32 Sample = 0; Sample < Config->EvadeSearchSamples; ++Sample)
	{
		const float Side = Sample % 2 == 0 ? FirstSide : -FirstSide;
		const float WideningScale = Sample < Config->EvadeSearchSamples / 2 ? 1.f : 2.f;
		const float Angle = Side * WideningScale * FMath::FRandRange(Config->EvadeStrafeAngles.X, Config->EvadeStrafeAngles.Y);

		FVector Desired = TargetLocation + Away.RotateAngleAxis(Angle, FVector::UpVector)
			* (Config->EvadePreferredDistance * FMath::FRandRange(0.9f, 1.1f));

		if (FVector::Dist2D(Desired, ArenaOrigin) > Config->ArenaRadius)
		{
			const FVector Clamped = ArenaOrigin + (Desired - ArenaOrigin).GetSafeNormal2D() * Config->ArenaRadius;
			Desired.X = Clamped.X;
			Desired.Y = Clamped.Y;
		}

		FNavLocation Projected;
		if (!NavSystem->ProjectPointToNavigation(Desired, Projected, FVector(300.f, 300.f, 600.f))) continue;

		const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(Pawn->GetWorld(), Pawn->GetActorLocation(),
			Projected.Location, Pawn);
		if (!Path || !Path->IsValid() || Path->IsPartial()) continue;

		const float Distance = FVector::Dist2D(Projected.Location, TargetLocation);
		const float Score = Distance >= Config->EvadeMinSafeDistance
			? -FMath::Abs(Distance - Config->EvadePreferredDistance)
			: Distance - 100000.f;

		if (Score > BestScore)
		{
			Best = Projected.Location;
			BestScore = Score;
		}
	}

	if (!FAISystem::IsValidLocation(Best)) return EBTNodeResult::Failed;

	Memory->NextRepathTime = Now + Config->EvadeRepathInterval;
	Blackboard->SetValueAsVector(OutLocationKey.SelectedKeyName, Best);
	return EBTNodeResult::Succeeded;
}
