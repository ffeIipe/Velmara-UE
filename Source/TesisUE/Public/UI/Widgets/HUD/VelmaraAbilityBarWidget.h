#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommonInputTypeEnum.h"
#include "GameplayAbilitySpecHandle.h"
#include "VelmaraAbilityBarWidget.generated.h"

enum class EVelmaraAbilityInputID : uint8;
struct FGameplayAbilitySpec;
class UAbilitySystemComponent;
class UHorizontalBox;
class UInputAction;
class UVelmaraAbilitySlotWidget;

UCLASS()
class TESISUE_API UVelmaraAbilityBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static FText GetInputKeyLabel(const UUserWidget& Widget, EVelmaraAbilityInputID InputId);

	static FText GetActionKeyLabel(const UUserWidget& Widget, const UInputAction* Action);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void RebuildSlots(const TArray<FGameplayAbilitySpec*>& ShownSpecs);
	bool HasEnergyToPossess(const UAbilitySystemComponent& ASC) const;
	void HandleInputMethodChanged(ECommonInputType NewInputType);

	UFUNCTION()
	void RefreshKeyLabels();

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> SlotRow;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UVelmaraAbilitySlotWidget>> AbilitySlots;

	TArray<FGameplayAbilitySpecHandle> SlotHandles;
	TArray<EVelmaraAbilityInputID> SlotInputs;
	TWeakObjectPtr<UAbilitySystemComponent> ShownASC;
	FDelegateHandle InputMethodHandle;
};
