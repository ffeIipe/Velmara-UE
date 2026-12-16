#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "VelmaraBuildCompletedWidget.generated.h"

class UOverlay;
class UVelmaraButtonBase;
class UVelmaraFooterBar;

UCLASS()
class TESISUE_API UVelmaraBuildCompletedWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UVelmaraBuildCompletedWidget(const FObjectInitializer& ObjectInitializer);

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeOnActivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private:
	void BuildScreenTree();
	void HandleMainMenuClicked();
	void HandleQuitClicked();

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> FadeRoot;

	UPROPERTY(Transient)
	TObjectPtr<UVelmaraButtonBase> MainMenuButton;

	UPROPERTY(Transient)
	TObjectPtr<UVelmaraButtonBase> QuitButton;

	UPROPERTY(Transient)
	TObjectPtr<UVelmaraFooterBar> FooterBar;

	float FadeElapsed = 0.0f;
	static constexpr float FadeDuration = 1.6f;
};
