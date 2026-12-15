#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VelmaraPossessExitRingWidget.generated.h"

class ACustomPlayerController;

UCLASS()
class TESISUE_API UVelmaraPossessExitRingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetTrackedController(ACustomPlayerController* Controller);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	TWeakObjectPtr<ACustomPlayerController> TrackedController;
	float Progress = 0.0f;
};
