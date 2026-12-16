#include "HUD/ResourceGainFeedbackWidget.h"

#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/ProgressBar.h"
#include "HUD/DramaticBar.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Subsystems/OrbsPoolManager.h"

namespace
{
	FLinearColor ToFullBrightness(const FLinearColor& Color)
	{
		const float MaxChannel = FMath::Max3(Color.R, Color.G, Color.B);
		if (MaxChannel <= KINDA_SMALL_NUMBER) return FLinearColor::White;
		return FLinearColor(Color.R / MaxChannel, Color.G / MaxChannel, Color.B / MaxChannel, 1.f);
	}

	FLinearColor WithAlpha(FLinearColor Color, float Alpha)
	{
		Color.A = Alpha;
		return Color;
	}

	FVector2D QuadraticBezier(const FVector2D& Start, const FVector2D& Control, const FVector2D& End, float T)
	{
		const float InvT = 1.f - T;
		return InvT * InvT * Start + 2.f * InvT * T * Control + T * T * End;
	}
}

void UResourceGainFeedbackWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SparkBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	SparkBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;

	if (UOrbsPoolManager* Pool = GetWorld() ? GetWorld()->GetSubsystem<UOrbsPoolManager>() : nullptr)
	{
		OrbAbsorbedHandle = Pool->OnOrbAbsorbed.AddUObject(this, &UResourceGainFeedbackWidget::HandleOrbAbsorbed);
	}
}

void UResourceGainFeedbackWidget::NativeDestruct()
{
	if (UOrbsPoolManager* Pool = GetWorld() ? GetWorld()->GetSubsystem<UOrbsPoolManager>() : nullptr)
	{
		Pool->OnOrbAbsorbed.Remove(OrbAbsorbedHandle);
	}
	OrbAbsorbedHandle.Reset();
	Sparks.Reset();

	Super::NativeDestruct();
}

void UResourceGainFeedbackWidget::HandleOrbAbsorbed(AActor* Target, float HealthGained, float EnergyGained)
{
	if (Target && Target == GetOwningPlayerPawn())
	{
		PlayGainFeedback(HealthGained, EnergyGained);
	}
}

void UResourceGainFeedbackWidget::PlayGainFeedback(float HealthGained, float EnergyGained)
{
	if (HealthGained > 0.f)
	{
		TriggerChannel(HealthChannel, HealthBarName, HealthColor, HealthGainSound);
	}
	if (EnergyGained > 0.f)
	{
		TriggerChannel(EnergyChannel, EnergyBarName, EnergyColor, EnergyGainSound);
	}
}

void UResourceGainFeedbackWidget::TriggerChannel(FGainChannel& Channel, const FName& BarName, const FLinearColor& Color, USoundBase* Sound)
{
	if (!Channel.Bar.IsValid())
	{
		Channel.Bar = FindBar(BarName);
	}
	UDramaticBar* Bar = Channel.Bar.Get();
	if (!Bar) return;

	Channel.Color = ToFullBrightness(Color);
	Channel.Charge = FMath::Min(FMath::FloorToFloat(Channel.Charge) + 1.f, static_cast<float>(FMath::Max(MaxCharge, 1)));
	Channel.HoldLeft = ChargeHoldTime;

	const float Intensity = GetChargeIntensity(Channel.Charge);
	Channel.FlashLeft = FlashDuration;
	Channel.FlashStrength = FMath::Max(Intensity, Channel.FlashStrength * Channel.FlashLeft / FMath::Max(FlashDuration, KINDA_SMALL_NUMBER));

	const FVector2D Origin = GetGainOriginLocal();
	const FLinearColor SparkColor = Channel.Color;
	const int32 SparkCount = SparksPerOrb + ExtraSparksPerCharge * (FMath::RoundToInt(Channel.Charge) - 1);
	const float SizeScale = 0.8f + 0.4f * Intensity;

	for (int32 Index = 0; Index < SparkCount; ++Index)
	{
		FGainSpark& Spark = Sparks.AddDefaulted_GetRef();
		Spark.Bar = Bar;
		Spark.Start = Origin + FVector2D(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-60.f, 30.f));

		const FVector2D ArcDirection = FVector2D(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, -0.2f)).GetSafeNormal();
		Spark.ArcControl = Spark.Start + ArcDirection * FMath::FRandRange(SparkArcOffset.X, SparkArcOffset.Y);

		Spark.Color = SparkColor;
		Spark.Delay = FMath::FRandRange(0.f, 0.1f);
		Spark.FlightTime = FMath::FRandRange(SparkFlightTime.X, SparkFlightTime.Y);
		Spark.Size = FMath::FRandRange(SparkSize.X, SparkSize.Y) * SizeScale;
		Spark.Intensity = Intensity;
	}

	const UWorld* World = GetWorld();
	if (Sound && World && World->GetTimeSeconds() - Channel.LastSoundTime >= MinSoundInterval)
	{
		Channel.LastSoundTime = World->GetTimeSeconds();
		UGameplayStatics::PlaySound2D(this, Sound, 1.f, 1.f + SoundPitchStepPerCharge * (Channel.Charge - 1.f));
	}
}

UDramaticBar* UResourceGainFeedbackWidget::FindBar(const FName& BarName) const
{
	TArray<UUserWidget*> Bars;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(const_cast<UResourceGainFeedbackWidget*>(this), Bars, UDramaticBar::StaticClass(), false);

	for (UUserWidget* Candidate : Bars)
	{
		if (Candidate && Candidate->GetFName() == BarName && Candidate->GetOwningPlayer() == GetOwningPlayer())
		{
			return Cast<UDramaticBar>(Candidate);
		}
	}
	return nullptr;
}

FVector2D UResourceGainFeedbackWidget::GetGainOriginLocal() const
{
	const FGeometry& Geometry = GetCachedGeometry();
	const FVector2D Center = Geometry.GetLocalSize() * 0.5f;

	APlayerController* PlayerController = GetOwningPlayer();
	const APawn* Pawn = GetOwningPlayerPawn();
	if (!PlayerController || !Pawn) return Center;

	FVector2D ScreenPosition;
	if (!UGameplayStatics::ProjectWorldToScreen(PlayerController, Pawn->GetActorLocation(), ScreenPosition)) return Center;

	FVector2D LocalPosition;
	USlateBlueprintLibrary::ScreenToWidgetLocal(const_cast<UResourceGainFeedbackWidget*>(this), Geometry, ScreenPosition, LocalPosition);
	return LocalPosition;
}

FVector2D UResourceGainFeedbackWidget::GetBarFillEndLocal(const UDramaticBar& Bar, const FGeometry& LocalGeometry) const
{
	const UWidget* FillWidget = Bar.MainBar ? static_cast<const UWidget*>(Bar.MainBar) : static_cast<const UWidget*>(&Bar);
	const FGeometry& BarGeometry = FillWidget->GetCachedGeometry();
	const FVector2D BarLocalPoint = FVector2D(BarGeometry.GetLocalSize()) * FVector2D(Bar.GetTargetPercent(), 0.5f);
	return LocalGeometry.AbsoluteToLocal(BarGeometry.LocalToAbsolute(BarLocalPoint));
}

float UResourceGainFeedbackWidget::GetChargeIntensity(float Charge) const
{
	if (MaxCharge <= 1) return 1.f;
	const float ChargeAlpha = FMath::Clamp((Charge - 1.f) / static_cast<float>(MaxCharge - 1), 0.f, 1.f);
	return FMath::Lerp(SingleOrbIntensity, 1.f, ChargeAlpha);
}

void UResourceGainFeedbackWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	for (FGainChannel* Channel : { &HealthChannel, &EnergyChannel })
	{
		Channel->FlashLeft = FMath::Max(0.f, Channel->FlashLeft - InDeltaTime);
		Channel->HoldLeft = FMath::Max(0.f, Channel->HoldLeft - InDeltaTime);
		if (Channel->HoldLeft <= 0.f)
		{
			Channel->Charge = FMath::Max(0.f, Channel->Charge - ChargeDecayPerSecond * InDeltaTime);
		}
	}

	for (int32 Index = Sparks.Num() - 1; Index >= 0; --Index)
	{
		FGainSpark& Spark = Sparks[Index];
		Spark.Age += InDeltaTime;
		if (Spark.Age < Spark.Delay + Spark.FlightTime) continue;

		if (UDramaticBar* Bar = Spark.Bar.Get())
		{
			Bar->PlayGainBurst(Spark.Intensity);
		}
		Sparks.RemoveAtSwap(Index);
	}
}

int32 UResourceGainFeedbackWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	PaintEdgeFlash(AllottedGeometry, OutDrawElements, ++LayerId, HealthChannel);
	PaintEdgeFlash(AllottedGeometry, OutDrawElements, LayerId, EnergyChannel);
	PaintSparks(AllottedGeometry, OutDrawElements, ++LayerId);

	return LayerId;
}

void UResourceGainFeedbackWidget::PaintEdgeFlash(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGainChannel& Channel) const
{
	if (Channel.FlashLeft <= 0.f || FlashDuration <= 0.f) return;

	const float Strength = Channel.FlashStrength * FMath::Pow(Channel.FlashLeft / FlashDuration, 1.5f);
	const FLinearColor FlashColor = Channel.Color;
	const FLinearColor EdgeColor = WithAlpha(FlashColor, FlashEdgeMaxAlpha * Strength);
	const FLinearColor ClearColor = WithAlpha(FlashColor, 0.f);

	const FVector2D ScreenSize = AllottedGeometry.GetLocalSize();
	const float Thickness = FMath::Min(ScreenSize.X, ScreenSize.Y) * FlashEdgeScreenFraction * (0.6f + 0.4f * Channel.FlashStrength);

	auto DrawGradient = [&](const FVector2D& Offset, const FVector2D& Size, EOrientation Orientation, const FLinearColor& From, const FLinearColor& To)
	{
		const float Length = Orientation == Orient_Vertical ? Size.X : Size.Y;
		TArray<FSlateGradientStop> Stops;
		Stops.Emplace(FVector2D::ZeroVector, From);
		Stops.Emplace(FVector2D(Length, Length), To);
		FSlateDrawElement::MakeGradient(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Offset)), MoveTemp(Stops), Orientation);
	};

	const FLinearColor TintColor = WithAlpha(FlashColor, FlashTintMaxAlpha * Strength);
	DrawGradient(FVector2D::ZeroVector, ScreenSize, Orient_Vertical, TintColor, TintColor);

	DrawGradient(FVector2D::ZeroVector, FVector2D(Thickness, ScreenSize.Y), Orient_Vertical, EdgeColor, ClearColor);
	DrawGradient(FVector2D(ScreenSize.X - Thickness, 0.f), FVector2D(Thickness, ScreenSize.Y), Orient_Vertical, ClearColor, EdgeColor);
	DrawGradient(FVector2D::ZeroVector, FVector2D(ScreenSize.X, Thickness), Orient_Horizontal, EdgeColor, ClearColor);
	DrawGradient(FVector2D(0.f, ScreenSize.Y - Thickness), FVector2D(ScreenSize.X, Thickness), Orient_Horizontal, ClearColor, EdgeColor);
}

void UResourceGainFeedbackWidget::PaintSparks(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	constexpr float TailLag = 0.18f;

	for (const FGainSpark& Spark : Sparks)
	{
		const UDramaticBar* Bar = Spark.Bar.Get();
		if (!Bar || Spark.Age < Spark.Delay) continue;

		const float Progress = FMath::Clamp((Spark.Age - Spark.Delay) / Spark.FlightTime, 0.f, 1.f);
		const FVector2D End = GetBarFillEndLocal(*Bar, AllottedGeometry);

		const FVector2D Head = QuadraticBezier(Spark.Start, Spark.ArcControl, End, Progress * Progress);
		const float TailProgress = FMath::Max(0.f, Progress - TailLag);
		const FVector2D Tail = QuadraticBezier(Spark.Start, Spark.ArcControl, End, TailProgress * TailProgress);

		const float FadeIn = FMath::Clamp(Progress * 6.f, 0.f, 1.f);
		const FLinearColor CoreColor = WithAlpha(FMath::Lerp(SparkHotColor, Spark.Color, Progress), FadeIn);

		TArray<FVector2f> StreakPoints = { FVector2f(Tail), FVector2f(Head) };
		TArray<FLinearColor> StreakColors = { WithAlpha(Spark.Color, 0.f), WithAlpha(Spark.Color, 0.9f * FadeIn) };
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(StreakPoints), MoveTemp(StreakColors), ESlateDrawEffect::None, FLinearColor::White, true, Spark.Size * 0.4f);

		for (int32 GlowRing = 0; GlowRing < 3; ++GlowRing)
		{
			const float GlowSize = Spark.Size * (1.5f + 0.75f * GlowRing);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(FVector2D(GlowSize, GlowSize), FSlateLayoutTransform(Head - FVector2D(GlowSize * 0.5f))), &SparkBrush, ESlateDrawEffect::None, WithAlpha(Spark.Color, 0.16f * FadeIn));
		}
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(FVector2D(Spark.Size, Spark.Size), FSlateLayoutTransform(Head - FVector2D(Spark.Size * 0.5f))), &SparkBrush, ESlateDrawEffect::None, CoreColor);
	}
}
