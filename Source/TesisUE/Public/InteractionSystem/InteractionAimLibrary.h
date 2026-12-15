#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "InteractionAimLibrary.generated.h"

UCLASS()
class TESISUE_API UInteractionAimLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static constexpr float Range = 260.0f;
	static constexpr float Radius = 50.0f;

	UFUNCTION(BlueprintPure, Category = "Interaction")
	static void GetInteractionTrace(const APawn* Pawn, FVector& Start, FVector& End, float& TraceRadius);

	static void GetAimTrace(const APawn* Pawn, float AimRange, FVector& Start, FVector& End);

	static bool IsActorAimed(const AActor* Actor, const APawn* Pawn, float AimRange = Range);

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	static AActor* FindBestInteractable(const APawn* Pawn, float SearchRange = 260.0f);
};
