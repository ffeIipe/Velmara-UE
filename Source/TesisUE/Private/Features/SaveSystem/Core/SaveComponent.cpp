#include "Features/SaveSystem/Core/SaveComponent.h"

#include "Components/ChildActorComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/Package.h"

USaveComponent::USaveComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void USaveComponent::GenerateSaveID()
{
	if (!UniqueSaveID.IsValid())
	{
		UniqueSaveID = FGuid::NewGuid();
	}
}

FString USaveComponent::GetSaveIDAsString() const
{
	return UniqueSaveID.ToString();
}

void USaveComponent::InvalidateSaveID()
{
	UniqueSaveID.Invalidate();
}

void USaveComponent::AssignIDFromPlacement()
{
	UniqueSaveID = FGuid::NewDeterministicGuid(GetPlacementPath(GetOwner()));
	bIsPlacedInLevel = true;
}

FString USaveComponent::GetPlacementPath(const AActor* Actor)
{
	if (const UChildActorComponent* ParentComponent = Actor->GetParentComponent(); ParentComponent && ParentComponent->GetOwner())
	{
		return GetPlacementPath(ParentComponent->GetOwner()) + TEXT(".") + ParentComponent->GetName();
	}

	return UWorld::RemovePIEPrefix(Actor->GetLevel()->GetPackage()->GetName()) + TEXT(".") + Actor->GetName();
}
