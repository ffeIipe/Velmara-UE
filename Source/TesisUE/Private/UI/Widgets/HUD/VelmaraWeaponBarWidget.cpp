#include "UI/Widgets/HUD/VelmaraWeaponBarWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "CommonTextBlock.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Features/InventorySystem/Core/InventoryComponent.h"
#include "GameFramework/Pawn.h"
#include "GAS/VelmaraAbilityInputID.h"
#include "Player/CustomPlayerController.h"
#include "UI/Style/VelmaraUITheme.h"
#include "UI/Widgets/HUD/VelmaraAbilityBarWidget.h"
#include "UI/Widgets/HUD/VelmaraAbilitySlotWidget.h"
#include "UI/Widgets/Menus/VelmaraInventoryWidget.h"

TSharedRef<SWidget> UVelmaraWeaponBarWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USizeBox* MinimumSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		MinimumSize->SetMinDesiredWidth(88.0f);
		MinimumSize->SetMinDesiredHeight(120.0f);
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		MinimumSize->SetContent(Column);

		EquippedNameText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass());
		EquippedNameText->SetFont(FVelmaraUITheme::GetDisplayFont(16, 200));
		EquippedNameText->SetColorAndOpacity(FSlateColor(FVelmaraUITheme::Bone()));
		UVerticalBoxSlot* NameSlot = Column->AddChildToVerticalBox(EquippedNameText);
		NameSlot->SetHorizontalAlignment(HAlign_Right);
		NameSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 2.0f));

		SlotRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Column->AddChildToVerticalBox(SlotRow)->SetHorizontalAlignment(HAlign_Right);

		WidgetTree->RootWidget = MinimumSize;
		SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	return Super::RebuildWidget();
}

void UVelmaraWeaponBarWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APawn* Pawn = GetOwningPlayerPawn();
	UInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;

	TArray<UObject*> Items;
	if (Inventory)
	{
		for (const TScriptInterface<IPickable>& Item : Inventory->GetInventoryItems())
		{
			Items.Add(Item.GetObject());
		}
	}

	bool bItemsChanged = Inventory != ShownInventory.Get() || Items.Num() != ShownItems.Num();
	for (int32 Index = 0; !bItemsChanged && Index < Items.Num(); ++Index)
	{
		bItemsChanged = Items[Index] != ShownItems[Index].Get();
	}
	if (bItemsChanged)
	{
		ShownInventory = Inventory;
		ShownItems.Reset();
		for (UObject* Item : Items)
		{
			ShownItems.Add(Item);
		}
		RebuildSlots(Items);
	}

	UObject* EquippedItem = Inventory ? Inventory->GetCurrentWeapon().GetObject() : nullptr;
	const int32 EquippedIndex = EquippedItem ? Items.IndexOfByKey(EquippedItem) : INDEX_NONE;
	const UCommonInputSubsystem* InputSys = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	const ECommonInputType InputType = InputSys ? InputSys->GetCurrentInputType() : ECommonInputType::MouseAndKeyboard;
	if (bItemsChanged || EquippedIndex != ShownEquippedIndex || InputType != ShownInputType)
	{
		ShownEquippedIndex = EquippedIndex;
		ShownInputType = InputType;
		RefreshEquippedState(EquippedIndex, EquippedItem);
	}
}

void UVelmaraWeaponBarWidget::RebuildSlots(const TArray<UObject*>& Items)
{
	SlotRow->ClearChildren();
	WeaponSlots.Reset();

	for (UObject* Item : Items)
	{
		UVelmaraAbilitySlotWidget* WeaponSlot = CreateWidget<UVelmaraAbilitySlotWidget>(this, UVelmaraAbilitySlotWidget::StaticClass());
		WeaponSlot->Setup(Item ? UVelmaraInventoryWidget::ResolveItemIcon(Item) : nullptr);
		SlotRow->AddChildToHorizontalBox(WeaponSlot)->SetPadding(FMargin(4.0f, 0.0f, 0.0f, 0.0f));
		WeaponSlots.Add(WeaponSlot);
	}
	WidgetTree->RootWidget->SetVisibility(Items.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UVelmaraWeaponBarWidget::RefreshEquippedState(const int32 EquippedIndex, UObject* EquippedItem)
{
	const ACustomPlayerController* CustomPC = Cast<ACustomPlayerController>(GetOwningPlayer());
	const FText CycleKey = UVelmaraAbilityBarWidget::GetInputKeyLabel(*this, EVelmaraAbilityInputID::ToggleWeapon);
	for (int32 Index = 0; Index < WeaponSlots.Num(); ++Index)
	{
		const bool bEquipped = Index == EquippedIndex;
		const FText SlotKey = UVelmaraAbilityBarWidget::GetActionKeyLabel(*this, CustomPC ? CustomPC->GetWeaponSlotInputAction(Index) : nullptr);
		WeaponSlots[Index]->SetKeyLabel(!SlotKey.IsEmpty() ? SlotKey : (bEquipped ? CycleKey : FText::GetEmpty()));
		WeaponSlots[Index]->UpdateState(0.0f, 0.0f, bEquipped, ShownItems[Index].IsValid(), 0.0f);
	}
	EquippedNameText->SetText(EquippedItem ? UVelmaraInventoryWidget::ResolveItemName(EquippedItem).ToUpper() : FText::GetEmpty());
}
