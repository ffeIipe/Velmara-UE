#include "UI/Widgets/HUD/VelmaraAbilitySlotWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "UI/Style/VelmaraUITheme.h"

namespace VelmaraAbilitySlot
{
	constexpr float SlotSize = 112.0f;
	constexpr float IconSize = 64.0f;
	constexpr float ReadyFlashDuration = 0.6f;
	constexpr float ReadyFlashGrowth = 0.25f;

	UImage* AddDiamondLayer(UWidgetTree& Tree, UOverlay& Parent, const TCHAR* TexturePath, const FLinearColor& Tint)
	{
		UImage* Layer = Tree.ConstructWidget<UImage>(UImage::StaticClass());
		Layer->SetBrush(FVelmaraUITheme::MakeImageBrush(FVelmaraUITheme::LoadTexture(TexturePath), FVector2D(SlotSize, SlotSize), Tint));
		UOverlaySlot* LayerSlot = Parent.AddChildToOverlay(Layer);
		LayerSlot->SetHorizontalAlignment(HAlign_Fill);
		LayerSlot->SetVerticalAlignment(VAlign_Fill);
		return Layer;
	}
}

void UVelmaraAbilitySlotWidget::Setup(UTexture2D* Icon)
{
	using namespace VelmaraAbilitySlot;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	WidgetTree->RootWidget = Column;
	SetVisibility(ESlateVisibility::HitTestInvisible);

	USizeBox* DiamondBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	DiamondBox->SetWidthOverride(SlotSize);
	DiamondBox->SetHeightOverride(SlotSize);
	UOverlay* Diamond = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	DiamondBox->SetContent(Diamond);
	Column->AddChildToVerticalBox(DiamondBox)->SetHorizontalAlignment(HAlign_Center);

	AddDiamondLayer(*WidgetTree, *Diamond, VelmaraUIPaths::SlotDiamondFillMask, FVelmaraUITheme::Void(0.75f));

	CooldownFill = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	FProgressBarStyle FillStyle;
	FillStyle.SetBackgroundImage(FSlateNoResource());
	FillStyle.SetFillImage(FVelmaraUITheme::MakeImageBrush(
		FVelmaraUITheme::LoadTexture(VelmaraUIPaths::SlotDiamondFillMask), FVector2D(SlotSize, SlotSize), FLinearColor::White));
	CooldownFill->SetWidgetStyle(FillStyle);
	CooldownFill->SetBarFillType(EProgressBarFillType::BottomToTop);
	CooldownFill->SetBorderPadding(FVector2D::ZeroVector);
	CooldownFill->SetFillColorAndOpacity(FVelmaraUITheme::Blood(0.85f));
	CooldownFill->SetVisibility(ESlateVisibility::Collapsed);
	UOverlaySlot* FillSlot = Diamond->AddChildToOverlay(CooldownFill);
	FillSlot->SetHorizontalAlignment(HAlign_Fill);
	FillSlot->SetVerticalAlignment(VAlign_Fill);

	IconImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	IconImage->SetBrush(FVelmaraUITheme::MakeImageBrush(Icon, FVector2D(IconSize, IconSize), FVelmaraUITheme::Bone()));
	IconImage->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	UOverlaySlot* IconSlot = Diamond->AddChildToOverlay(IconImage);
	IconSlot->SetHorizontalAlignment(HAlign_Center);
	IconSlot->SetVerticalAlignment(VAlign_Center);

	FrameImage = AddDiamondLayer(*WidgetTree, *Diamond, VelmaraUIPaths::SlotDiamondNormal, FVelmaraUITheme::Bone(0.88f));
	ActiveFrameImage = AddDiamondLayer(*WidgetTree, *Diamond, VelmaraUIPaths::SlotDiamondSelected, FVelmaraUITheme::BloodBright());
	ActiveFrameImage->SetVisibility(ESlateVisibility::Collapsed);
	ReadyFlashImage = AddDiamondLayer(*WidgetTree, *Diamond, VelmaraUIPaths::SlotDiamondSelected, FVelmaraUITheme::Bone());
	ReadyFlashImage->SetVisibility(ESlateVisibility::Collapsed);

	CooldownText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass());
	CooldownText->SetFont(FVelmaraUITheme::GetDisplayFont(30, 0));
	CooldownText->SetColorAndOpacity(FSlateColor(FVelmaraUITheme::Bone()));
	CooldownText->SetVisibility(ESlateVisibility::Collapsed);
	UOverlaySlot* TextSlot = Diamond->AddChildToOverlay(CooldownText);
	TextSlot->SetHorizontalAlignment(HAlign_Center);
	TextSlot->SetVerticalAlignment(VAlign_Center);

	KeycapBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	KeycapBorder->SetBrush(FVelmaraUITheme::MakePromptBoxBrush(FVelmaraUITheme::Void(0.75f), FVelmaraUITheme::BoneMuted(0.80f)));
	KeycapBorder->SetPadding(FMargin(7.0f, 2.0f));
	KeyText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass());
	KeyText->SetFont(FVelmaraUITheme::GetDisplayFont(13, 40));
	KeyText->SetColorAndOpacity(FSlateColor(FVelmaraUITheme::Bone()));
	KeycapBorder->SetContent(KeyText);
	UVerticalBoxSlot* KeySlot = Column->AddChildToVerticalBox(KeycapBorder);
	KeySlot->SetHorizontalAlignment(HAlign_Center);
	KeySlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
}

void UVelmaraAbilitySlotWidget::SetKeyLabel(const FText& Label)
{
	KeyText->SetText(Label);
	KeycapBorder->SetVisibility(Label.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
}

void UVelmaraAbilitySlotWidget::UpdateState(const float CooldownRemaining, const float CooldownDuration, const bool bActive,
	const bool bUsable, const float DeltaTime)
{
	const bool bOnCooldown = CooldownRemaining > 0.0f && CooldownDuration > 0.0f;
	const ESlateVisibility CooldownVisibility = bOnCooldown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	CooldownFill->SetVisibility(CooldownVisibility);
	CooldownText->SetVisibility(CooldownVisibility);

	if (bOnCooldown)
	{
		CooldownFill->SetPercent(1.0f - CooldownRemaining / CooldownDuration);
		CooldownText->SetText(FText::FromString(CooldownRemaining >= 1.0f
			? FString::FromInt(FMath::CeilToInt32(CooldownRemaining))
			: FString::Printf(TEXT("%.1f"), CooldownRemaining)));
	}
	else if (bWasOnCooldown)
	{
		ReadyFlashAlpha = 1.0f;
	}
	bWasOnCooldown = bOnCooldown;

	const bool bHighlighted = bActive || (bUsable && !bOnCooldown);
	IconImage->SetRenderOpacity(bOnCooldown ? 0.18f : (bHighlighted ? 1.0f : 0.35f));
	FrameImage->SetRenderOpacity(bHighlighted ? 1.0f : 0.5f);
	ActiveFrameImage->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	ReadyFlashImage->SetVisibility(ReadyFlashAlpha > 0.0f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (ReadyFlashAlpha > 0.0f)
	{
		ReadyFlashImage->SetRenderOpacity(ReadyFlashAlpha);
		ReadyFlashImage->SetRenderScale(FVector2D(1.0f + VelmaraAbilitySlot::ReadyFlashGrowth * (1.0f - ReadyFlashAlpha)));
		ReadyFlashAlpha = FMath::Max(0.0f, ReadyFlashAlpha - DeltaTime / VelmaraAbilitySlot::ReadyFlashDuration);
	}
}
