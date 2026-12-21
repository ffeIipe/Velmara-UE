#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CharacterLightRig.generated.h"

class URectLightComponent;
class UPostProcessComponent;

UENUM(BlueprintType)
enum class ELightRigPreset : uint8
{
	ClassicThreePoint,
	Rembrandt,
	Butterfly,
	Split,
	DramaticRim,
	HighKey
};

USTRUCT(BlueprintType)
struct FRigLightSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light", meta = (ClampMin = "0", UIMin = "0", UIMax = "100"))
	float IntensityCandelas = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light")
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light")
	bool bUseTemperature = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light", meta = (EditCondition = "bUseTemperature", ClampMin = "1700", ClampMax = "12000"))
	float TemperatureKelvin = 5600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (ClampMin = "-180", ClampMax = "180", UIMin = "-180", UIMax = "180"))
	float AzimuthDegrees = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (ClampMin = "-89", ClampMax = "89", UIMin = "-89", UIMax = "89"))
	float ElevationDegrees = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Placement", meta = (ClampMin = "20", UIMin = "50", UIMax = "1500"))
	float DistanceFromFocus = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "1", UIMax = "400"))
	float SourceWidth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "1", UIMax = "400"))
	float SourceHeight = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "0", ClampMax = "90"))
	float BarnDoorAngle = 88.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "0", UIMax = "100"))
	float BarnDoorLength = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light")
	bool bCastShadows = true;
};

UCLASS()
class TESISUE_API ACharacterLightRig : public AActor
{
	GENERATED_BODY()

public:
	ACharacterLightRig();

	virtual void OnConstruction(const FTransform& Transform) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Light Rig|Preset")
	void ApplySelectedPreset();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Light Rig|Subjects")
	void ShowNextSubject();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Light Rig|Subjects")
	void ShowAllSubjects();

	UFUNCTION(BlueprintCallable, Category = "Light Rig")
	void RefreshRig();

	UFUNCTION(BlueprintPure, Category = "Light Rig")
	FVector GetFocusPoint() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Subjects")
	TArray<TObjectPtr<AActor>> Subjects;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Subjects", meta = (ClampMin = "0"))
	int32 ActiveSubjectIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Subjects")
	bool bHideInactiveSubjects = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Subjects")
	bool bMoveActiveSubjectToRig = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Subjects", meta = (ClampMin = "0", ClampMax = "1"))
	float FocusHeightRatio = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Subjects")
	FVector FocusOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Preset")
	ELightRigPreset Preset = ELightRigPreset::ClassicThreePoint;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Global", meta = (ClampMin = "0", UIMax = "5"))
	float GlobalIntensityMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Global", meta = (ClampMin = "0.1", UIMin = "0.25", UIMax = "4"))
	float GlobalDistanceMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Global", meta = (UIMin = "-180", UIMax = "180"))
	float RigYawOffset = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Exposure")
	bool bControlExposure = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Exposure", meta = (EditCondition = "bControlExposure", UIMin = "-6", UIMax = "6"))
	float ExposureCompensation = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Lights")
	FRigLightSettings KeyLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Lights")
	FRigLightSettings FillLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Lights")
	FRigLightSettings RimLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Rig|Lights")
	FRigLightSettings KickerLight;

private:
	UPROPERTY(VisibleAnywhere, Category = "Light Rig|Components")
	TObjectPtr<USceneComponent> RigRoot;

	UPROPERTY(VisibleAnywhere, Category = "Light Rig|Components")
	TObjectPtr<URectLightComponent> KeyLightComponent;

	UPROPERTY(VisibleAnywhere, Category = "Light Rig|Components")
	TObjectPtr<URectLightComponent> FillLightComponent;

	UPROPERTY(VisibleAnywhere, Category = "Light Rig|Components")
	TObjectPtr<URectLightComponent> RimLightComponent;

	UPROPERTY(VisibleAnywhere, Category = "Light Rig|Components")
	TObjectPtr<URectLightComponent> KickerLightComponent;

	UPROPERTY(VisibleAnywhere, Category = "Light Rig|Components")
	TObjectPtr<UPostProcessComponent> ExposureComponent;

	URectLightComponent* CreateRigLight(const FName& Name);
	AActor* GetActiveSubject() const;
	void UpdateSubjectVisibility();
	void PlaceActiveSubject();
	void ApplyLightSettings(URectLightComponent* LightComponent, const FRigLightSettings& Settings, const FVector& FocusPoint) const;
	void UpdateExposure();
	void SetLightsFromPreset();

	static FRigLightSettings MakeLight(float Intensity, float Azimuth, float Elevation, float Distance, float Temperature, float Size, bool bEnabled = true);
};
