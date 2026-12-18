#include "UI/Widgets/HUD/VelmaraAbilityBarWidget.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GAS/VelmaraAbilityInputID.h"
#include "GAS/VelmaraAttributeSet.h"
#include "GAS/VelmaraGameplayAbility.h"
#include "Player/CustomPlayerController.h"
#include "UI/Style/VelmaraUITheme.h"
#include "UI/Widgets/HUD/VelmaraAbilitySlotWidget.h"

TSharedRef<SWidget> UVelmaraAbilityBarWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USizeBox* MinimumSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		MinimumSize->SetMinDesiredWidth(88.0f);
		MinimumSize->SetMinDesiredHeight(120.0f);
		SlotRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		MinimumSize->SetContent(SlotRow);
		WidgetTree->RootWidget = MinimumSize;
		SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	return Super::RebuildWidget();
}

void UVelmaraAbilityBarWidget::NativeConstruct()
{
	Super::NativeConstruct();

	const ULocalPlayer* LP = GetOwningLocalPlayer();
	if (UCommonInputSubsystem* InputSys = UCommonInputSubsystem::Get(LP))
	{
		InputMethodHandle = InputSys->OnInputMethodChangedNative.AddUObject(this, &UVelmaraAbilityBarWidget::HandleInputMethodChanged);
	}
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LP))
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &UVelmaraAbilityBarWidget::RefreshKeyLabels);
	}
	RefreshKeyLabels();
}

void UVelmaraAbilityBarWidget::NativeDestruct()
{
	const ULocalPlayer* LP = GetOwningLocalPlayer();
	if (UCommonInputSubsystem* InputSys = UCommonInputSubsystem::Get(LP))
	{
		InputSys->OnInputMethodChangedNative.Remove(InputMethodHandle);
	}
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LP))
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.RemoveDynamic(this, &UVelmaraAbilityBarWidget::RefreshKeyLabels);
	}
	InputMethodHandle.Reset();

	Super::NativeDestruct();
}

void UVelmaraAbilityBarWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwningPlayerPawn());
	TArray<FGameplayAbilitySpec*> ShownSpecs;
	if (ASC && ASC->AbilityActorInfo.IsValid())
	{
		for (FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			const UVelmaraGameplayAbility* Ability = Cast<UVelmaraGameplayAbility>(Spec.Ability);
			if (Ability && Ability->HUDIcon)
			{
				ShownSpecs.Add(&Spec);
			}
		}
	}
	ShownSpecs.StableSort([](const FGameplayAbilitySpec& A, const FGameplayAbilitySpec& B) { return A.InputID < B.InputID; });

	TArray<FGameplayAbilitySpecHandle> ShownHandles;
	for (const FGameplayAbilitySpec* Spec : ShownSpecs)
	{
		ShownHandles.Add(Spec->Handle);
	}
	if (ShownASC.Get() != ASC || ShownHandles != SlotHandles)
	{
		ShownASC = ASC;
		SlotHandles = MoveTemp(ShownHandles);
		RebuildSlots(ShownSpecs);
	}

	const ACustomPlayerController* CustomPC = Cast<ACustomPlayerController>(GetOwningPlayer());
	const bool bPossessing = CustomPC && CustomPC->IsPossessing();

	for (int32 Index = 0; Index < ShownSpecs.Num(); ++Index)
	{
		const FGameplayAbilitySpec& Spec = *ShownSpecs[Index];
		const FGameplayAbilityActorInfo* ActorInfo = ASC->AbilityActorInfo.Get();
		const UGameplayAbility* Instance = Spec.GetPrimaryInstance();
		const UGameplayAbility* Ability = Instance ? Instance : Spec.Ability.Get();

		float Remaining = 0.0f;
		float Duration = 0.0f;
		Ability->GetCooldownTimeRemainingAndDuration(Spec.Handle, ActorInfo, Remaining, Duration);

		const bool bIsPossession = SlotInputs[Index] == EVelmaraAbilityInputID::Possess;
		const bool bActive = bIsPossession ? bPossessing : Spec.IsActive();
		const bool bUsable = Ability->CanActivateAbility(Spec.Handle, ActorInfo) && (!bIsPossession || HasEnergyToPossess(*ASC));
		AbilitySlots[Index]->UpdateState(Remaining, Duration, bActive, bUsable, InDeltaTime);
	}
}

void UVelmaraAbilityBarWidget::RebuildSlots(const TArray<FGameplayAbilitySpec*>& ShownSpecs)
{
	SlotRow->ClearChildren();
	AbilitySlots.Reset();
	SlotInputs.Reset();

	for (const FGameplayAbilitySpec* Spec : ShownSpecs)
	{
		UVelmaraAbilitySlotWidget* AbilitySlot = CreateWidget<UVelmaraAbilitySlotWidget>(this, UVelmaraAbilitySlotWidget::StaticClass());
		AbilitySlot->Setup(CastChecked<UVelmaraGameplayAbility>(Spec->Ability)->HUDIcon);
		SlotRow->AddChildToHorizontalBox(AbilitySlot)->SetPadding(FMargin(0.0f, 0.0f, 4.0f, 0.0f));
		AbilitySlots.Add(AbilitySlot);
		SlotInputs.Add(static_cast<EVelmaraAbilityInputID>(Spec->InputID));
	}
	RefreshKeyLabels();
}

bool UVelmaraAbilityBarWidget::HasEnergyToPossess(const UAbilitySystemComponent& ASC) const
{
	const FGameplayAttribute EnergyAttribute = UVelmaraAttributeSet::GetEnergyAttribute();
	const ACustomPlayerController* CustomPC = Cast<ACustomPlayerController>(GetOwningPlayer());
	return !CustomPC || !ASC.HasAttributeSetForAttribute(EnergyAttribute)
		|| ASC.GetNumericAttribute(EnergyAttribute) >= CustomPC->MinEnergyToStartPossession;
}

FText UVelmaraAbilityBarWidget::GetInputKeyLabel(const UUserWidget& Widget, const EVelmaraAbilityInputID InputId)
{
	const ACustomPlayerController* CustomPC = Cast<ACustomPlayerController>(Widget.GetOwningPlayer());
	return GetActionKeyLabel(Widget, CustomPC ? CustomPC->GetAbilityInputAction(InputId) : nullptr);
}

FText UVelmaraAbilityBarWidget::GetActionKeyLabel(const UUserWidget& Widget, const UInputAction* Action)
{
	const ULocalPlayer* LP = Widget.GetOwningLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* EnhancedInput = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LP);
	if (!Action || !EnhancedInput) return FText::GetEmpty();

	const UCommonInputSubsystem* InputSys = UCommonInputSubsystem::Get(LP);
	const bool bGamepad = InputSys && InputSys->GetCurrentInputType() == ECommonInputType::Gamepad;
	for (const FKey& Key : EnhancedInput->QueryKeysMappedToAction(Action))
	{
		if (Key.IsGamepadKey() == bGamepad) return FVelmaraUITheme::FormatKeyLabel(Key);
	}
	return FText::GetEmpty();
}

void UVelmaraAbilityBarWidget::RefreshKeyLabels()
{
	for (int32 Index = 0; Index < AbilitySlots.Num(); ++Index)
	{
		AbilitySlots[Index]->SetKeyLabel(GetInputKeyLabel(*this, SlotInputs[Index]));
	}
}

void UVelmaraAbilityBarWidget::HandleInputMethodChanged(ECommonInputType NewInputType)
{
	RefreshKeyLabels();
}
