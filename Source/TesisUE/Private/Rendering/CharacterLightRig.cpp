#include "Rendering/CharacterLightRig.h"

#include "Components/PostProcessComponent.h"
#include "Components/RectLightComponent.h"

ACharacterLightRig::ACharacterLightRig()
{
	PrimaryActorTick.bCanEverTick = false;

	RigRoot = CreateDefaultSubobject<USceneComponent>(TEXT("RigRoot"));
	RigRoot->SetMobility(EComponentMobility::Movable);
	SetRootComponent(RigRoot);

	KeyLightComponent = CreateRigLight(TEXT("KeyLight"));
	FillLightComponent = CreateRigLight(TEXT("FillLight"));
	RimLightComponent = CreateRigLight(TEXT("RimLight"));
	KickerLightComponent = CreateRigLight(TEXT("KickerLight"));

	ExposureComponent = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Exposure"));
	ExposureComponent->SetupAttachment(RigRoot);
	ExposureComponent->bUnbound = true;
	ExposureComponent->Priority = 10.f;

	SetLightsFromPreset();
}

URectLightComponent* ACharacterLightRig::CreateRigLight(const FName& Name)
{
	URectLightComponent* LightComponent = CreateDefaultSubobject<URectLightComponent>(Name);
	LightComponent->SetupAttachment(RigRoot);
	LightComponent->SetMobility(EComponentMobility::Movable);
	LightComponent->SetUsingAbsoluteLocation(true);
	LightComponent->SetUsingAbsoluteRotation(true);
	LightComponent->IntensityUnits = ELightUnits::Candelas;
	return LightComponent;
}

void ACharacterLightRig::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshRig();
}

#if WITH_EDITOR
void ACharacterLightRig::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(ACharacterLightRig, Preset))
	{
		ApplySelectedPreset();
	}
	Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

void ACharacterLightRig::RefreshRig()
{
	UpdateSubjectVisibility();
	PlaceActiveSubject();

	const FVector FocusPoint = GetFocusPoint();
	ApplyLightSettings(KeyLightComponent, KeyLight, FocusPoint);
	ApplyLightSettings(FillLightComponent, FillLight, FocusPoint);
	ApplyLightSettings(RimLightComponent, RimLight, FocusPoint);
	ApplyLightSettings(KickerLightComponent, KickerLight, FocusPoint);

	UpdateExposure();
}

AActor* ACharacterLightRig::GetActiveSubject() const
{
	if (!Subjects.IsValidIndex(ActiveSubjectIndex))
	{
		return nullptr;
	}
	return Subjects[ActiveSubjectIndex];
}

FVector ACharacterLightRig::GetFocusPoint() const
{
	const AActor* ActiveSubject = GetActiveSubject();
	if (!ActiveSubject)
	{
		return GetActorLocation() + FVector(0.f, 0.f, 120.f) + FocusOffset;
	}

	FVector BoundsOrigin;
	FVector BoundsExtent;
	ActiveSubject->GetActorBounds(true, BoundsOrigin, BoundsExtent);
	const float BoundsBottom = BoundsOrigin.Z - BoundsExtent.Z;
	const float FocusHeight = BoundsBottom + BoundsExtent.Z * 2.f * FocusHeightRatio;
	return FVector(BoundsOrigin.X, BoundsOrigin.Y, FocusHeight) + FocusOffset;
}

void ACharacterLightRig::UpdateSubjectVisibility()
{
	for (int32 SubjectIndex = 0; SubjectIndex < Subjects.Num(); ++SubjectIndex)
	{
		AActor* Subject = Subjects[SubjectIndex];
		if (!Subject)
		{
			continue;
		}

		const bool bShouldHide = bHideInactiveSubjects && SubjectIndex != ActiveSubjectIndex;
		if (Subject->IsHidden() != bShouldHide)
		{
			Subject->SetActorHiddenInGame(bShouldHide);
		}
#if WITH_EDITOR
		if (Subject->IsTemporarilyHiddenInEditor() != bShouldHide)
		{
			Subject->SetIsTemporarilyHiddenInEditor(bShouldHide);
		}
#endif
	}
}

void ACharacterLightRig::PlaceActiveSubject()
{
	AActor* ActiveSubject = GetActiveSubject();
	if (!bMoveActiveSubjectToRig || !ActiveSubject)
	{
		return;
	}

	const FVector RigLocation = GetActorLocation();
	if (!ActiveSubject->GetActorLocation().Equals(RigLocation, 0.1f))
	{
		ActiveSubject->SetActorLocation(RigLocation);
	}
}

void ACharacterLightRig::ApplyLightSettings(URectLightComponent* LightComponent, const FRigLightSettings& Settings, const FVector& FocusPoint) const
{
	if (!LightComponent)
	{
		return;
	}

	const float RigYaw = GetActorRotation().Yaw + RigYawOffset;
	const FRotator DirectionFromFocus(Settings.ElevationDegrees, RigYaw + Settings.AzimuthDegrees, 0.f);
	const float Distance = Settings.DistanceFromFocus * GlobalDistanceMultiplier;
	const FVector LightLocation = FocusPoint + DirectionFromFocus.Vector() * Distance;
	const FRotator LightRotation = (FocusPoint - LightLocation).Rotation();

	LightComponent->SetWorldLocationAndRotation(LightLocation, LightRotation);
	LightComponent->SetVisibility(Settings.bEnabled);
	LightComponent->SetIntensityUnits(ELightUnits::Candelas);
	LightComponent->SetIntensity(Settings.IntensityCandelas * GlobalIntensityMultiplier);
	LightComponent->SetLightColor(Settings.Color);
	LightComponent->SetUseTemperature(Settings.bUseTemperature);
	LightComponent->SetTemperature(Settings.TemperatureKelvin);
	LightComponent->SetSourceWidth(Settings.SourceWidth);
	LightComponent->SetSourceHeight(Settings.SourceHeight);
	LightComponent->SetBarnDoorAngle(Settings.BarnDoorAngle);
	LightComponent->SetBarnDoorLength(Settings.BarnDoorLength);
	LightComponent->SetAttenuationRadius(Distance * 4.f);
	LightComponent->SetCastShadows(Settings.bCastShadows);
}

void ACharacterLightRig::UpdateExposure()
{
	if (!ExposureComponent)
	{
		return;
	}

	ExposureComponent->bEnabled = bControlExposure;
	FPostProcessSettings& ExposureSettings = ExposureComponent->Settings;
	ExposureSettings.bOverride_AutoExposureMethod = true;
	ExposureSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	ExposureSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	ExposureSettings.AutoExposureApplyPhysicalCameraExposure = false;
	ExposureSettings.bOverride_AutoExposureBias = true;
	ExposureSettings.AutoExposureBias = ExposureCompensation;
}

void ACharacterLightRig::ShowNextSubject()
{
	if (Subjects.Num() == 0)
	{
		return;
	}
	Modify();
	ActiveSubjectIndex = (ActiveSubjectIndex + 1) % Subjects.Num();
	RefreshRig();
}

void ACharacterLightRig::ShowAllSubjects()
{
	Modify();
	bHideInactiveSubjects = false;
	RefreshRig();
}

FRigLightSettings ACharacterLightRig::MakeLight(float Intensity, float Azimuth, float Elevation, float Distance, float Temperature, float Size, bool bEnabled)
{
	FRigLightSettings Settings;
	Settings.bEnabled = bEnabled;
	Settings.IntensityCandelas = Intensity;
	Settings.AzimuthDegrees = Azimuth;
	Settings.ElevationDegrees = Elevation;
	Settings.DistanceFromFocus = Distance;
	Settings.TemperatureKelvin = Temperature;
	Settings.SourceWidth = Size;
	Settings.SourceHeight = Size;
	return Settings;
}

void ACharacterLightRig::ApplySelectedPreset()
{
	Modify();
	SetLightsFromPreset();
	RefreshRig();
}

void ACharacterLightRig::SetLightsFromPreset()
{
	switch (Preset)
	{
	case ELightRigPreset::ClassicThreePoint:
		KeyLight = MakeLight(20.f, 45.f, 30.f, 250.f, 5600.f, 120.f);
		FillLight = MakeLight(5.f, -50.f, 10.f, 300.f, 6000.f, 200.f);
		RimLight = MakeLight(30.f, 150.f, 35.f, 250.f, 6500.f, 60.f);
		KickerLight = MakeLight(12.f, -145.f, 20.f, 280.f, 6500.f, 60.f);
		break;

	case ELightRigPreset::Rembrandt:
		KeyLight = MakeLight(25.f, 50.f, 45.f, 230.f, 4800.f, 100.f);
		FillLight = MakeLight(2.f, -40.f, 5.f, 320.f, 6000.f, 200.f);
		RimLight = MakeLight(15.f, 160.f, 40.f, 260.f, 6500.f, 60.f);
		KickerLight = MakeLight(8.f, -150.f, 25.f, 280.f, 6500.f, 60.f, false);
		break;

	case ELightRigPreset::Butterfly:
		KeyLight = MakeLight(22.f, 0.f, 45.f, 230.f, 5600.f, 120.f);
		FillLight = MakeLight(6.f, 0.f, -15.f, 200.f, 5600.f, 160.f);
		RimLight = MakeLight(20.f, 150.f, 40.f, 260.f, 6500.f, 60.f);
		KickerLight = MakeLight(20.f, -150.f, 40.f, 260.f, 6500.f, 60.f);
		break;

	case ELightRigPreset::Split:
		KeyLight = MakeLight(25.f, 90.f, 15.f, 230.f, 5000.f, 100.f);
		FillLight = MakeLight(1.f, -90.f, 10.f, 320.f, 6000.f, 200.f, false);
		RimLight = MakeLight(15.f, -150.f, 30.f, 260.f, 7000.f, 60.f);
		KickerLight = MakeLight(8.f, 150.f, 25.f, 280.f, 7000.f, 60.f, false);
		break;

	case ELightRigPreset::DramaticRim:
		KeyLight = MakeLight(8.f, 110.f, 30.f, 260.f, 3800.f, 80.f);
		FillLight = MakeLight(1.f, -40.f, 5.f, 320.f, 6000.f, 200.f, false);
		RimLight = MakeLight(40.f, 155.f, 30.f, 240.f, 9000.f, 50.f);
		KickerLight = MakeLight(40.f, -155.f, 30.f, 240.f, 9000.f, 50.f);
		break;

	case ELightRigPreset::HighKey:
		KeyLight = MakeLight(18.f, 30.f, 25.f, 250.f, 6000.f, 200.f);
		FillLight = MakeLight(12.f, -30.f, 10.f, 260.f, 6000.f, 220.f);
		RimLight = MakeLight(15.f, 180.f, 40.f, 260.f, 6500.f, 100.f);
		KickerLight = MakeLight(6.f, 0.f, -10.f, 220.f, 6000.f, 200.f);
		break;
	}
}
