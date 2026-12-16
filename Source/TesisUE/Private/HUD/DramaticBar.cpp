#include "HUD/DramaticBar.h"
#include "Components/ProgressBar.h"

void UDramaticBar::NativeConstruct()
{
	Super::NativeConstruct();
	if (MainBar)
	{
		BaseColor = MainBar->GetFillColorAndOpacity();
	}
}

void UDramaticBar::SetPercent(float NewPercent, bool bInstant)
{
	NewPercent = FMath::Clamp(NewPercent, 0.f, 1.f);

	if (!bInitialized || bInstant)
	{
		bInitialized = true;
		Target = Display = Ghost = NewPercent;
	}
	else if (NewPercent < Target)
	{
		Display = NewPercent;
		GhostHold = GhostDelay;
		FlashLeft = FlashDuration;
		ShakeLeft = ShakeDuration;
	}
	else if (NewPercent > Target)
	{
		Ghost = NewPercent;
	}
	Target = NewPercent;
}

void UDramaticBar::PlayGainBurst(float Intensity)
{
	GainIntensity = FMath::Max(FMath::Clamp(Intensity, 0.f, 1.f), GainIntensity * GainLeft / FMath::Max(GainBurstDuration, KINDA_SMALL_NUMBER));
	GainLeft = GainBurstDuration;
}

void UDramaticBar::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!MainBar)
	{
		return;
	}

	Display = FMath::FInterpTo(Display, Target, InDeltaTime, FillSpeed);
	MainBar->SetPercent(Display);

	if (GhostBar)
	{
		if (Ghost > Target)
		{
			GhostHold -= InDeltaTime;
			if (GhostHold <= 0.f)
			{
				Ghost = FMath::FInterpTo(Ghost, Target, InDeltaTime, GhostSpeed);
			}
		}
		GhostBar->SetPercent(Ghost);
	}

	FlashLeft = FMath::Max(0.f, FlashLeft - InDeltaTime);
	const float FlashAlpha = FlashDuration > 0.f ? FlashLeft / FlashDuration : 0.f;

	GainLeft = FMath::Max(0.f, GainLeft - InDeltaTime);
	const float GainAlpha = GainBurstDuration > 0.f ? GainLeft / GainBurstDuration : 0.f;
	const float GainPunch = GainIntensity * GainAlpha * GainAlpha;

	const FLinearColor DamageColor = FMath::Lerp(BaseColor, FlashColor, FlashAlpha);
	MainBar->SetFillColorAndOpacity(FMath::Lerp(DamageColor, GainFlashColor, FMath::Clamp(GainPunch * 1.5f, 0.f, 1.f)));

	const float PunchScale = GainPunch * GainPunchScale;
	SetRenderScale(FVector2D(1.f + PunchScale, 1.f + PunchScale * GainPunchVerticalStretch));

	ShakeLeft = FMath::Max(0.f, ShakeLeft - InDeltaTime);
	const float ShakeAlpha = ShakeDuration > 0.f ? ShakeLeft / ShakeDuration : 0.f;
	const float ShakeAmount = ShakeIntensity * ShakeAlpha + GainShakeIntensity * GainPunch;
	SetRenderTranslation(FVector2D(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * ShakeAmount);

	if (LowThreshold > 0.f && Target > 0.f && Target <= LowThreshold)
	{
		PulseTime += InDeltaTime * PulseSpeed;
		MainBar->SetRenderOpacity(0.6f + 0.4f * (0.5f + 0.5f * FMath::Sin(PulseTime)));
	}
	else
	{
		MainBar->SetRenderOpacity(1.f);
	}
}
