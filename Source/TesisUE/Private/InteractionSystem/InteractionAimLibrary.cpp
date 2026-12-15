#include "InteractionSystem/InteractionAimLibrary.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "Features/InventorySystem/Interfaces/Pickable.h"
#include "Features/InventorySystem/Items/Item.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "InteractionSystem/Interfaces/Interactable.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SpectralMode/Interfaces/Spectral.h"
#include "Subsystems/SpectralObjectsSubsystem.h"

void UInteractionAimLibrary::GetInteractionTrace(const APawn* Pawn, FVector& Start, FVector& End, float& TraceRadius)
{
	TraceRadius = Radius;
	GetAimTrace(Pawn, Range, Start, End);
}

void UInteractionAimLibrary::GetAimTrace(const APawn* Pawn, const float AimRange, FVector& Start, FVector& End)
{
	Start = End = FVector::ZeroVector;
	if (!Pawn) return;

	FVector EyeLocation;
	FRotator EyeRotation;
	if (const AController* Controller = Pawn->GetController())
	{
		Controller->GetPlayerViewPoint(EyeLocation, EyeRotation);
	}
	else
	{
		Pawn->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	}

	const FVector Forward = EyeRotation.Vector();
	const float DepthToPawn = FMath::Max(0.0f, FVector::DotProduct(Pawn->GetActorLocation() - EyeLocation, Forward));
	Start = EyeLocation + Forward * DepthToPawn;
	End = Start + Forward * AimRange;
}

bool UInteractionAimLibrary::IsActorAimed(const AActor* Actor, const APawn* Pawn, const float AimRange)
{
	if (!Actor || !Pawn) return false;

	FVector Start, End;
	GetAimTrace(Pawn, AimRange, Start, End);

	const FBox Bounds = Actor->GetComponentsBoundingBox();
	const FVector ClosestOnRay = FMath::ClosestPointOnSegment(Bounds.GetCenter(), Start, End);
	return Bounds.ComputeSquaredDistanceToPoint(ClosestOnRay) <= FMath::Square(Radius);
}

AActor* UInteractionAimLibrary::FindBestInteractable(const APawn* Pawn, const float SearchRange)
{
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!World) return nullptr;

	const FVector PawnLoc = Pawn->GetActorLocation();

	TArray<AActor*> OverlapActors;
	const TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes = {
		UEngineTypes::ConvertToObjectType(ECC_WorldStatic),
		UEngineTypes::ConvertToObjectType(ECC_WorldDynamic),
		UEngineTypes::ConvertToObjectType(ECC_Pawn),
		UEngineTypes::ConvertToObjectType(ECC_PhysicsBody)
	};
	UKismetSystemLibrary::SphereOverlapActors(World, PawnLoc, SearchRange, ObjectTypes, AActor::StaticClass(), { const_cast<APawn*>(Pawn) }, OverlapActors);

	const USpectralObjectsSubsystem* SpectralObjects = World->GetSubsystem<USpectralObjectsSubsystem>();
	AActor* BestInteractable = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();

	for (AActor* Candidate : OverlapActors)
	{
		if (!IsValid(Candidate) || Candidate->IsHidden())
		{
			continue;
		}

		const bool bIsInteractable = Candidate->Implements<UInteractable>();
		bool bIsUncollectedPickup = false;
		if (!bIsInteractable && Candidate->Implements<UPickable>())
		{
			const AItem* Item = Cast<AItem>(Candidate);
			const bool bNotUsed = !Item || !Item->bWasUsed;
			const bool bOwnedByPawn = Candidate->GetOwner() && Candidate->GetOwner()->IsA<APawn>();
			bIsUncollectedPickup = (Candidate->GetAttachParentActor() == nullptr) && bNotUsed && !bOwnedByPawn;
		}

		if (!bIsInteractable && !bIsUncollectedPickup)
		{
			continue;
		}
		if (Candidate->Implements<USpectral>() && (!SpectralObjects || !SpectralObjects->IsActorRevealed(Candidate)))
		{
			continue;
		}
		if (!IsActorAimed(Candidate, Pawn))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(Candidate->GetActorLocation(), PawnLoc);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestInteractable = Candidate;
		}
	}

	return BestInteractable;
}
