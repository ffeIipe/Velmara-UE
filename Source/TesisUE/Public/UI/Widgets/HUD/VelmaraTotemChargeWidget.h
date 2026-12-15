#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VelmaraTotemChargeWidget.generated.h"

class UHorizontalBox;
class UImage;

UCLASS()
class TESISUE_API UVelmaraTotemChargeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetCharge(int32 CurrentCharge, int32 MaxCharge, bool bAnimate);

	void SetRangeOpacity(float Opacity);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	struct FPip
	{
		TObjectPtr<UImage> Hollow;
		TObjectPtr<UImage> Filled;
		float FillProgress = 0.0f;
		bool bFilled = false;
	};

	void RebuildPips(int32 MaxCharge);
	void ApplyPipVisual(const FPip& Pip) const;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> PipRow;

	TArray<FPip> Pips;

	float PulseTimer = 0.0f;
	float FadeHoldTimer = 0.0f;
	bool bFading = false;
	bool bPulsing = false;
};
