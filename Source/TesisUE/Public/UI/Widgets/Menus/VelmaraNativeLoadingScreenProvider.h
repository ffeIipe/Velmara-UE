#pragma once

#include "CoreMinimal.h"
#include "StageZeroNativeLoadingScreenProvider.h"
#include "VelmaraNativeLoadingScreenProvider.generated.h"

UCLASS()
class TESISUE_API UVelmaraNativeLoadingScreenProvider : public UStageZeroNativeLoadingScreenProvider
{
	GENERATED_BODY()

public:
	virtual TSharedPtr<SWidget> BuildLoadingScreenWidget(const FStageZeroNativeLoadingScreenContext& Context) override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> AssetsKeptAliveWhileShown;
};
