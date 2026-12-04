#include "InteractionSystem/InteractionAimLibrary.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

void UInteractionAimLibrary::GetInteractionTrace(const APawn* Pawn, FVector& Start, FVector& End, float& TraceRadius)
{
	TraceRadius = Radius;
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
	End = Start + Forward * Range;
}

bool UInteractionAimLibrary::IsActorAimed(const AActor* Actor, const APawn* Pawn)
{
	if (!Actor || !Pawn) return false;

	FVector Start, End;
	float TraceRadius;
	GetInteractionTrace(Pawn, Start, End, TraceRadius);

	const FBox Bounds = Actor->GetComponentsBoundingBox();
	const FVector ClosestOnRay = FMath::ClosestPointOnSegment(Bounds.GetCenter(), Start, End);
	return Bounds.ComputeSquaredDistanceToPoint(ClosestOnRay) <= FMath::Square(TraceRadius);
}
