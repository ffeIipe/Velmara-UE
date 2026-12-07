#include "Features/SaveSystem/Core/SaveComponent.h"

#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectIterator.h"
#endif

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
#if WITH_EDITOR
bool USaveComponent::ShouldManageSaveIDInEditor() const
{
	const UWorld* World = GetWorld();
	const AActor* Owner = GetOwner();
	return World && World->WorldType == EWorldType::Editor && !IsTemplate() && Owner && !Owner->IsChildActor();
}

void USaveComponent::OnRegister()
{
	Super::OnRegister();

	if (!ShouldManageSaveIDInEditor())
	{
		return;
	}

	bool bNeedsNewID = !UniqueSaveID.IsValid();
	if (!bNeedsNewID)
	{
		for (TObjectIterator<USaveComponent> It; It; ++It)
		{
			const USaveComponent* Other = *It;
			if (Other == this || Other->IsTemplate() || !IsValid(Other) || Other->GetWorld() != GetWorld())
			{
				continue;
			}
			if (Other->UniqueSaveID == UniqueSaveID)
			{
				bNeedsNewID = true;
				break;
			}
		}
	}

	if (bNeedsNewID)
	{
		Modify();
		UniqueSaveID = FGuid::NewGuid();
	}
}

void USaveComponent::PostEditImport()
{
	Super::PostEditImport();

	if (ShouldManageSaveIDInEditor())
	{
		UniqueSaveID = FGuid::NewGuid();
	}
}

void USaveComponent::PostDuplicate(EDuplicateMode::Type DuplicateMode)
{
	Super::PostDuplicate(DuplicateMode);

	if (DuplicateMode == EDuplicateMode::Normal && ShouldManageSaveIDInEditor())
	{
		UniqueSaveID = FGuid::NewGuid();
	}
}
#endif
