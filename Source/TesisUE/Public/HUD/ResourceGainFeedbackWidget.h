#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "ResourceGainFeedbackWidget.generated.h"

class UDramaticBar;
class USoundBase;

UCLASS()
class TESISUE_API UResourceGainFeedbackWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Bars")
	FName HealthBarName = TEXT("DramaticBar_Health");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Bars")
	FName EnergyBarName = TEXT("DramaticBar_Energy");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Color")
	FLinearColor HealthColor = FLinearColor(0.5395f, 0.0103f, 0.0137f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Color")
	FLinearColor EnergyColor = FLinearColor(0.2747f, 0.2384f, 0.3916f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sound")
	TObjectPtr<USoundBase> HealthGainSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sound")
	TObjectPtr<USoundBase> EnergyGainSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sound")
	float SoundPitchStepPerCharge = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sound", meta = (Units = "s"))
	float MinSoundInterval = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Charge")
	int32 MaxCharge = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Charge")
	float SingleOrbIntensity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Charge", meta = (Units = "s"))
	float ChargeHoldTime = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Charge")
	float ChargeDecayPerSecond = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Flash", meta = (Units = "s"))
	float FlashDuration = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Flash")
	float FlashEdgeMaxAlpha = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Flash")
	float FlashTintMaxAlpha = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Flash")
	float FlashEdgeScreenFraction = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sparks")
	FLinearColor SparkHotColor = FLinearColor(1.f, 0.95f, 0.85f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sparks")
	int32 SparksPerOrb = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sparks")
	int32 ExtraSparksPerCharge = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sparks")
	FVector2D SparkFlightTime = FVector2D(0.26f, 0.4f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sparks")
	FVector2D SparkSize = FVector2D(10.f, 22.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gain Feedback|Sparks")
	FVector2D SparkArcOffset = FVector2D(120.f, 360.f);

	UFUNCTION(BlueprintCallable, Category = "Gain Feedback")
	void PlayGainFeedback(float HealthGained, float EnergyGained);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FGainChannel
	{
		TWeakObjectPtr<UDramaticBar> Bar;
		FLinearColor Color = FLinearColor::White;
		float Charge = 0.f;
		float HoldLeft = 0.f;
		float FlashLeft = 0.f;
		float FlashStrength = 0.f;
		double LastSoundTime = -1.0;
	};

	struct FGainSpark
	{
		TWeakObjectPtr<UDramaticBar> Bar;
		FVector2D Start = FVector2D::ZeroVector;
		FVector2D ArcControl = FVector2D::ZeroVector;
		FLinearColor Color = FLinearColor::White;
		float Delay = 0.f;
		float Age = 0.f;
		float FlightTime = 0.3f;
		float Size = 16.f;
		float Intensity = 1.f;
	};

	void HandleOrbAbsorbed(AActor* Target, float HealthGained, float EnergyGained);
	void TriggerChannel(FGainChannel& Channel, const FName& BarName, const FLinearColor& Color, USoundBase* Sound);
	UDramaticBar* FindBar(const FName& BarName) const;
	FVector2D GetGainOriginLocal() const;
	FVector2D GetBarFillEndLocal(const UDramaticBar& Bar, const FGeometry& LocalGeometry) const;
	float GetChargeIntensity(float Charge) const;

	void PaintEdgeFlash(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGainChannel& Channel) const;
	void PaintSparks(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;

	FGainChannel HealthChannel;
	FGainChannel EnergyChannel;
	TArray<FGainSpark> Sparks;
	FSlateBrush SparkBrush;
	FDelegateHandle OrbAbsorbedHandle;
};
