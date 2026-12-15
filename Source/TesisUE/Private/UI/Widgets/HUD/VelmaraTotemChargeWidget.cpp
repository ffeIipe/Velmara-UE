#include "UI/Widgets/HUD/VelmaraTotemChargeWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "UI/Style/VelmaraUITheme.h"

namespace
{
	constexpr float PipSize = 22.0f;
	constexpr float PipSpacing = 6.0f;
	constexpr float FillDuration = 0.28f;
	constexpr float PopOvershootScale = 0.55f;
	constexpr float PulseDuration = 0.45f;
	constexpr float FadeHoldDuration = 0.6f;
	constexpr float FadeDuration = 0.5f;
}

TSharedRef<SWidget> UVelmaraTotemChargeWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		PipRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TotemChargeRow"));
		PipRow->SetVisibility(ESlateVisibility::HitTestInvisible);
		WidgetTree->RootWidget = PipRow;
	}
	return Super::RebuildWidget();
}

void UVelmaraTotemChargeWidget::RebuildPips(int32 MaxCharge)
{
	PipRow->ClearChildren();
	Pips.Reset();

	UTexture2D* HollowTexture = FVelmaraUITheme::LoadTexture(VelmaraUIPaths::PipDiamondHollow);
	UTexture2D* FilledTexture = FVelmaraUITheme::LoadTexture(VelmaraUIPaths::PipDiamondFilled);
	const FVector2D Size(PipSize, PipSize);

	for (int32 Index = 0; Index < MaxCharge; ++Index)
	{
		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(PipSize);
		Box->SetHeightOverride(PipSize);

		UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Box->SetContent(Stack);

		FPip& Pip = Pips.AddDefaulted_GetRef();

		Pip.Hollow = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Pip.Hollow->SetBrush(FVelmaraUITheme::MakeImageBrush(HollowTexture, Size, FVelmaraUITheme::BoneMuted(0.9f)));

		Pip.Filled = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Pip.Filled->SetBrush(FVelmaraUITheme::MakeImageBrush(FilledTexture, Size, FVelmaraUITheme::BloodBright()));
		Pip.Filled->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

		for (UImage* Layer : { Pip.Hollow.Get(), Pip.Filled.Get() })
		{
			if (UOverlaySlot* LayerSlot = Stack->AddChildToOverlay(Layer))
			{
				LayerSlot->SetHorizontalAlignment(HAlign_Fill);
				LayerSlot->SetVerticalAlignment(VAlign_Fill);
			}
		}

		if (UHorizontalBoxSlot* RowSlot = PipRow->AddChildToHorizontalBox(Box))
		{
			RowSlot->SetPadding(FMargin(Index > 0 ? PipSpacing : 0.0f, 0.0f, 0.0f, 0.0f));
		}

		ApplyPipVisual(Pip);
	}
}

void UVelmaraTotemChargeWidget::ApplyPipVisual(const FPip& Pip) const
{
	const float Progress = Pip.FillProgress;
	const float Scale = Progress < 1.0f
		? FMath::Lerp(1.0f + PopOvershootScale, 1.0f, FMath::InterpEaseOut(0.0f, 1.0f, Progress, 3.0f))
		: 1.0f;

	Pip.Filled->SetRenderOpacity(FMath::Clamp(Progress * 3.0f, 0.0f, 1.0f));
	Pip.Filled->SetRenderScale(FVector2D(Scale, Scale));
}

void UVelmaraTotemChargeWidget::SetCharge(int32 CurrentCharge, int32 MaxCharge, bool bAnimate)
{
	if (!PipRow) return;

	MaxCharge = FMath::Max(MaxCharge, 0);
	if (Pips.Num() != MaxCharge)
	{
		RebuildPips(MaxCharge);
	}

	for (int32 Index = 0; Index < Pips.Num(); ++Index)
	{
		FPip& Pip = Pips[Index];
		const bool bShouldBeFilled = Index < CurrentCharge;

		if (bShouldBeFilled && !Pip.bFilled && bAnimate)
		{
			Pip.FillProgress = 0.0f;
		}
		else
		{
			Pip.FillProgress = bShouldBeFilled ? 1.0f : 0.0f;
		}

		Pip.bFilled = bShouldBeFilled;
		ApplyPipVisual(Pip);
	}

	const bool bComplete = MaxCharge > 0 && CurrentCharge >= MaxCharge;

	bPulsing = bComplete && bAnimate;
	PulseTimer = 0.0f;
	FadeHoldTimer = 0.0f;
	bFading = bComplete;

	if (!bComplete)
	{
		SetRenderOpacity(1.0f);
		PipRow->SetRenderScale(FVector2D::UnitVector);
	}
	else if (!bAnimate)
	{
		SetRenderOpacity(0.0f);
	}
}

void UVelmaraTotemChargeWidget::SetRangeOpacity(float Opacity)
{
	if (PipRow)
	{
		PipRow->SetRenderOpacity(Opacity);
	}
}

void UVelmaraTotemChargeWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	for (FPip& Pip : Pips)
	{
		if (Pip.bFilled && Pip.FillProgress < 1.0f)
		{
			Pip.FillProgress = FMath::Min(Pip.FillProgress + InDeltaTime / FillDuration, 1.0f);
			ApplyPipVisual(Pip);
		}
	}

	if (!bFading) return;

	if (bPulsing)
	{
		PulseTimer += InDeltaTime;
		const float PulseAlpha = FMath::Clamp(PulseTimer / PulseDuration, 0.0f, 1.0f);
		const float PulseScale = 1.0f + 0.25f * FMath::Sin(PulseAlpha * PI);
		PipRow->SetRenderScale(FVector2D(PulseScale, PulseScale));
		if (PulseAlpha >= 1.0f)
		{
			bPulsing = false;
			PipRow->SetRenderScale(FVector2D::UnitVector);
		}
		return;
	}

	FadeHoldTimer += InDeltaTime;
	if (FadeHoldTimer > FadeHoldDuration)
	{
		const float FadeAlpha = FMath::Clamp((FadeHoldTimer - FadeHoldDuration) / FadeDuration, 0.0f, 1.0f);
		SetRenderOpacity(1.0f - FadeAlpha);
	}
}
