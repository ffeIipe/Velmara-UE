#include "UI/Widgets/HUD/VelmaraPossessExitRingWidget.h"
#include "Player/CustomPlayerController.h"
#include "Rendering/DrawElements.h"
#include "UI/Style/VelmaraUITheme.h"

namespace
{
	constexpr float RingRadius = 34.0f;
	constexpr float RingThickness = 5.0f;
	constexpr int32 SegmentCount = 64;

	void AppendArcPoints(TArray<FVector2D>& OutPoints, const FVector2D& Center, const float Fraction)
	{
		const int32 Steps = FMath::Max(2, FMath::CeilToInt(SegmentCount * Fraction));
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const float Angle = -HALF_PI + 2.0f * PI * Fraction * Step / Steps;
			OutPoints.Add(Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * RingRadius);
		}
	}
}

void UVelmaraPossessExitRingWidget::SetTrackedController(ACustomPlayerController* Controller)
{
	TrackedController = Controller;
}

void UVelmaraPossessExitRingWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const ACustomPlayerController* Controller = TrackedController.Get();
	Progress = Controller ? Controller->GetPossessExitProgress() : 0.0f;
	SetVisibility(Progress > 0.0f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

int32 UVelmaraPossessExitRingWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	if (Progress <= 0.0f) return LayerId;

	const FVector2D Center = AllottedGeometry.GetLocalSize() * 0.5f;

	TArray<FVector2D> TrackPoints;
	AppendArcPoints(TrackPoints, Center, 1.0f);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), TrackPoints, ESlateDrawEffect::None,
		FVelmaraUITheme::BoneMuted(0.35f), true, RingThickness);

	TArray<FVector2D> FillPoints;
	AppendArcPoints(FillPoints, Center, FMath::Clamp(Progress, 0.01f, 1.0f));
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), FillPoints, ESlateDrawEffect::None,
		FVelmaraUITheme::BloodBright(), true, RingThickness);

	return LayerId + 1;
}
