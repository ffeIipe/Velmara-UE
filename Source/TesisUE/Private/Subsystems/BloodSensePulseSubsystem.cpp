#include "Subsystems/BloodSensePulseSubsystem.h"

#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialParameterCollection.h"

TStatId UBloodSensePulseSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBloodSensePulseSubsystem, STATGROUP_Tickables);
}

bool UBloodSensePulseSubsystem::IsTickable() const
{
	return Phase != EPhase::Idle && !IsTemplate();
}

void UBloodSensePulseSubsystem::LoadAssets()
{
	if (!Collection)
	{
		Collection = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/BloodsenseV2/PC_BloodSenseV2.PC_BloodSenseV2"));
	}
	if (!EnableSound)
	{
		EnableSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/MetaSounds/MSS_BloodsenseEnable.MSS_BloodsenseEnable"));
	}
	if (!DisableSound)
	{
		DisableSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/MetaSounds/MSS_BloodsenseDisable.MSS_BloodsenseDisable"));
	}
	if (!SoundAttenuation)
	{
		SoundAttenuation = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Audio/SoundAttenuators/SA_3D.SA_3D"));
	}
	if (!Curve)
	{
		Curve = LoadObject<UCurveFloat>(nullptr, TEXT("/Game/Blueprints/Curves/CF_LaunchUpCharacter.CF_LaunchUpCharacter"));
	}
}

void UBloodSensePulseSubsystem::PlaySound(USoundBase* Sound) const
{
	const AActor* Source = SourceActor.Get();
	if (!Sound || !Source || !Source->GetRootComponent()) return;

	UGameplayStatics::SpawnSoundAttached(Sound, Source->GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::SnapToTarget,
		false, 1.f, 1.f, 0.f, SoundAttenuation);
}

void UBloodSensePulseSubsystem::PlayPulse(const AActor* Source, const float Radius, const float HoldDuration)
{
	LoadAssets();
	UWorld* World = GetWorld();
	if (!Source || !World || !Collection) return;

	SourceActor = Source;
	ApplyOrigin(Source->GetActorLocation(), World->GetTimeSeconds());
	UKismetMaterialLibrary::SetScalarParameterValue(World, Collection, TEXT("PulseRadius"), Radius);

	HoldEndTime = World->GetTimeSeconds() + HoldDuration;
	if (Phase == EPhase::Idle || Phase == EPhase::Falling)
	{
		Phase = EPhase::Rising;
		PlaySound(EnableSound);
	}
}

void UBloodSensePulseSubsystem::Tick(const float DeltaTime)
{
	const UWorld* World = GetWorld();
	if (!World || !Collection)
	{
		Phase = EPhase::Idle;
		return;
	}

	float CurveMin = 0.f;
	float CurveMax = 1.f;
	if (Curve)
	{
		Curve->GetTimeRange(CurveMin, CurveMax);
	}
	const float Step = DeltaTime * CurveSpeed;

	if (Phase == EPhase::Holding && World->GetTimeSeconds() >= HoldEndTime)
	{
		Phase = EPhase::Falling;
		PlaySound(DisableSound);
	}

	if (Phase == EPhase::Rising)
	{
		CurveTime = FMath::Min(CurveTime + Step, CurveMax);
		if (const AActor* Source = SourceActor.Get())
		{
			ApplyOrigin(Source->GetActorLocation(), 1.f);
		}
		if (CurveTime >= CurveMax)
		{
			Phase = EPhase::Holding;
		}
	}
	else if (Phase == EPhase::Falling)
	{
		CurveTime = FMath::Max(CurveTime - Step, 0.f);
		if (CurveTime <= 0.f)
		{
			Phase = EPhase::Idle;
		}
	}

	ApplyAlpha();
}

void UBloodSensePulseSubsystem::ApplyAlpha() const
{
	const float Alpha = Curve ? Curve->GetFloatValue(CurveTime) : CurveTime;
	UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), Collection, TEXT("Alpha"), Alpha);
}

void UBloodSensePulseSubsystem::ApplyOrigin(const FVector& Origin, const float Time) const
{
	UKismetMaterialLibrary::SetVectorParameterValue(GetWorld(), Collection, TEXT("PulseOrigin"),
		FLinearColor(Origin.X, Origin.Y, Origin.Z, Time));
}
