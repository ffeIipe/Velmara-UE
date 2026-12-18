#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommonInputTypeEnum.h"
#include "VelmaraWeaponBarWidget.generated.h"

class UCommonTextBlock;
class UHorizontalBox;
class UInventoryComponent;
class UVelmaraAbilitySlotWidget;

UCLASS()
class TESISUE_API UVelmaraWeaponBarWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void RebuildSlots(const TArray<UObject*>& Items);
	void RefreshEquippedState(int32 EquippedIndex, UObject* EquippedItem);

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> EquippedNameText;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> SlotRow;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UVelmaraAbilitySlotWidget>> WeaponSlots;

	TArray<TWeakObjectPtr<UObject>> ShownItems;
	TWeakObjectPtr<UInventoryComponent> ShownInventory;
	int32 ShownEquippedIndex = INDEX_NONE;
	ECommonInputType ShownInputType = ECommonInputType::Count;
};
