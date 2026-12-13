#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VelmaraAbilitySlotWidget.generated.h"

class UBorder;
class UCommonTextBlock;
class UImage;
class UProgressBar;
class UTexture2D;

UCLASS()
class TESISUE_API UVelmaraAbilitySlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UTexture2D* Icon);

	void SetKeyLabel(const FText& Label);

	void UpdateState(float CooldownRemaining, float CooldownDuration, bool bActive, bool bUsable, float DeltaTime);

private:
	UPROPERTY(Transient)
	TObjectPtr<UImage> IconImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> FrameImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> ActiveFrameImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> ReadyFlashImage;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> CooldownFill;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> CooldownText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> KeycapBorder;

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> KeyText;

	bool bWasOnCooldown = false;
	float ReadyFlashAlpha = 0.0f;
};
