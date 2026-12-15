#include "Features/GlobalEffectsSystem/Core/EffectsManager.h"

#include "Camera/PlayerCameraManager.h"
#include "Features/GlobalEffectsSystem/Core/ChargeZoomCameraModifier.h"
#include "Features/GlobalEffectsSystem/Core/EffectsTags.h"
#include "Features/GlobalEffectsSystem/Data/EffectsManagerData.h"
#include "Features/GlobalEffectsSystem/Settings/EffectsManagerSettings.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	bool bGameFeelEnabled = true;
	FAutoConsoleVariableRef CVarGameFeelEnabled(
		TEXT("velmara.GameFeel"),
		bGameFeelEnabled,
		TEXT("1 = camera shake, zoom, hit stop, time warp and hit flash enabled. 0 = all disabled."));

	float CalcRadialShakeScale(const FVector& CameraLocation, const FVector& Epicenter, const float InnerRadius, const float OuterRadius, const float Falloff)
	{
		const float Distance = FVector::Dist(Epicenter, CameraLocation);
		if (InnerRadius >= OuterRadius)
		{
			return Distance < InnerRadius ? 1.0f : 0.0f;
		}

		const float DistancePercent = 1.0f - FMath::Clamp((Distance - InnerRadius) / (OuterRadius - InnerRadius), 0.0f, 1.0f);
		return FMath::Pow(DistancePercent, Falloff);
	}
}

bool UEffectsManager::IsGameFeelEnabled()
{
	return bGameFeelEnabled;
}

void UEffectsManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (const UEffectsSystemSettings* Settings = GetDefault<UEffectsSystemSettings>(); Settings && !Settings->EffectsDataAsset.IsNull())
	{
		Data = Settings->EffectsDataAsset.LoadSynchronous();
		
		if (Data)
		{
			UE_LOG(LogTemp, Log, TEXT("EffectsManager: Data Asset loaded from Project Settings."));
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("EffectsManager: Failed to load Data Asset from Project Settings."));
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("EffectsManager: No Data Asset assigned in Project Settings > Game > Effects System."));
	}
	
	bHasActiveTickableEffects = false;
}

void UEffectsManager::Deinitialize()
{
	Super::Deinitialize();

	Data = nullptr;
}

void UEffectsManager::Tick(const float DeltaTime)
{
	if (HitStopEffectParams.bIsActive)
	{
		if (const UWorld* World = GetWorld())
		{
			const float CurveValue = HitStopEffectParams.GetAlpha(DeltaTime);
			World->GetWorldSettings()->SetTimeDilation(CurveValue);
		}
	}
	
	if (TimeWarpEffectParams.bIsActive)
	{
		if (const UWorld* World = GetWorld())
		{
			const float CurrentScale = TimeWarpEffectParams.GetAlpha(DeltaTime);
			World->GetWorldSettings()->SetTimeDilation(CurrentScale);
		}

		if (!TimeWarpEffectParams.bIsActive)
		{
			if (const UWorld* World = GetWorld())
			{
				const float FinalCurveValue = TimeWarpEffectParams.Curve->GetFloatValue(1.0f);
				World->GetWorldSettings()->SetTimeDilation(FinalCurveValue);
			}
		}
	}
	
	TickSustainedCameraShake();
	UpdateActiveTickableEffectsStatus();
}

TStatId UEffectsManager::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEffectsManager, STATGROUP_Tickables);
}

bool UEffectsManager::IsTickable() const
{
	return GetWorld() != nullptr && !GetWorld()->IsPaused() && bHasActiveTickableEffects;
}

void UEffectsManager::PlayGameplayEffect_Implementation(FGameplayTag EffectTag, FVector Location)
{
	IEffectManagerProvider::PlayGameplayEffect_Implementation(EffectTag, Location);

	UEffectsManager* EffectsSys = nullptr;
	
	if (const UWorld* World = GetWorld())
	{
		EffectsSys = World->GetSubsystem<UEffectsManager>();
	}
    
	if (!EffectsSys) return;
    
	if (EffectTag.MatchesTag(EffectsTags::CameraShake)) 
	{
		EffectsSys->CameraShake(EffectTag, Location);
	}
	else if (EffectTag.MatchesTag(EffectsTags::CameraZoom))
	{
		EffectsSys->CameraZoom(EffectTag);
	}
	else if (EffectTag.MatchesTag(EffectsTags::TimeWarp))
	{
		EffectsSys->TimeWarp(EffectTag);
	}
	else if (EffectTag.MatchesTag(EffectsTags::HitStop))
	{
		EffectsSys->HitStop(EffectTag);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("PlayGameplayEffect: Not a recognizable or categorized Tag %s"), *EffectTag.ToString());
	}
}

void UEffectsManager::CameraShake(const FGameplayTag EffectTag, const FVector& Epicenter) const
{
	if (!Data || !bGameFeelEnabled) return;

	if (const FCameraShakeType* FoundConfig = Data->CameraShakes.Find(EffectTag))
	{
		if (FoundConfig->ShakeClass)
		{
			UGameplayStatics::PlayWorldCameraShake(this, FoundConfig->ShakeClass, Epicenter, FoundConfig->InnerRadius, FoundConfig->OuterRadius, FoundConfig->Falloff);
		}
	}
}

void UEffectsManager::UpdateSustainedCameraShake(const FGameplayTag EffectTag, const UObject* Source, const FVector& Epicenter, const float Progress)
{
	if (!Source || !bGameFeelEnabled) return;

	if (SustainedShakeSources.IsEmpty())
	{
		SustainedShakeTag = EffectTag;
	}

	FSustainedShakeSource& Entry = SustainedShakeSources.FindOrAdd(Source);
	Entry.Epicenter = Epicenter;
	Entry.Progress = Progress;
	UpdateActiveTickableEffectsStatus();
}

void UEffectsManager::EndSustainedCameraShake(const UObject* Source)
{
	SustainedShakeSources.Remove(Source);
}

void UEffectsManager::TickSustainedCameraShake()
{
	for (auto It = SustainedShakeSources.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	APlayerCameraManager* CameraManager = GetPlayerCameraManager();
	const FCameraShakeType* Config = Data ? Data->CameraShakes.Find(SustainedShakeTag) : nullptr;

	if (SustainedShakeSources.IsEmpty() || !CameraManager || !Config || !Config->ShakeClass || !bGameFeelEnabled)
	{
		StopSustainedCameraShake();
		return;
	}

	float Scale = 0.0f;
	for (const TPair<TWeakObjectPtr<const UObject>, FSustainedShakeSource>& Pair : SustainedShakeSources)
	{
		const float Progress = FMath::Clamp(Pair.Value.Progress, 0.0f, 1.0f);
		const float Envelope = FMath::Clamp(FMath::Min(Progress, 1.0f - Progress) / Config->SustainedFadeFraction, 0.0f, 1.0f);
		const float Attenuation = CalcRadialShakeScale(CameraManager->GetCameraLocation(), Pair.Value.Epicenter, Config->InnerRadius, Config->OuterRadius, Config->Falloff);
		Scale = FMath::Max(Scale, Envelope * Attenuation);
	}

	if (!SustainedShakeInstance.IsValid() || SustainedShakeInstance->IsFinished())
	{
		SustainedShakeInstance = CameraManager->StartCameraShake(Config->ShakeClass, Scale);
	}
	else
	{
		SustainedShakeInstance->ShakeScale = Scale;
	}
}

void UEffectsManager::StopSustainedCameraShake()
{
	if (!SustainedShakeInstance.IsValid()) return;

	if (APlayerCameraManager* CameraManager = GetPlayerCameraManager())
	{
		CameraManager->StopCameraShake(SustainedShakeInstance.Get(), false);
	}
	SustainedShakeInstance.Reset();
}

APlayerCameraManager* UEffectsManager::GetPlayerCameraManager() const
{
	const UWorld* World = GetWorld();
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	return PlayerController ? PlayerController->PlayerCameraManager.Get() : nullptr;
}

void UEffectsManager::CameraZoom(const FGameplayTag CameraZoomTag)
{
	if (!bGameFeelEnabled) return;

	const FCameraZoomType* Config = Data ? Data->CameraZooms.Find(CameraZoomTag) : nullptr;
	if (!Config) return;

	if (UChargeZoomCameraModifier* Modifier = FindOrAddZoomModifier())
	{
		Modifier->StartZoom(*Config, Config->Duration, nullptr);
	}
}

void UEffectsManager::BeginHeldCameraZoom(const FGameplayTag CameraZoomTag, const float ZoomInDuration, UObject* Source)
{
	if (!Source || !bGameFeelEnabled) return;

	const FCameraZoomType* Config = Data ? Data->CameraZooms.Find(CameraZoomTag) : nullptr;
	if (!Config)
	{
		UE_LOG(LogTemp, Warning, TEXT("BeginHeldCameraZoom: No camera zoom configured for %s"), *CameraZoomTag.ToString());
		return;
	}

	if (UChargeZoomCameraModifier* Modifier = FindOrAddZoomModifier())
	{
		Modifier->StartZoom(*Config, ZoomInDuration, Source);
	}
}

void UEffectsManager::EndHeldCameraZoom(const UObject* Source)
{
	if (UChargeZoomCameraModifier* Modifier = FindOrAddZoomModifier())
	{
		Modifier->ReleaseZoom(Source);
	}
}

UChargeZoomCameraModifier* UEffectsManager::FindOrAddZoomModifier() const
{
	APlayerCameraManager* CameraManager = GetPlayerCameraManager();
	if (!CameraManager) return nullptr;

	if (UCameraModifier* Existing = CameraManager->FindCameraModifierByClass(UChargeZoomCameraModifier::StaticClass()))
	{
		return Cast<UChargeZoomCameraModifier>(Existing);
	}

	return Cast<UChargeZoomCameraModifier>(CameraManager->AddNewCameraModifier(UChargeZoomCameraModifier::StaticClass()));
}

void UEffectsManager::HitStop(const FGameplayTag HitStopTag)
{
	if (!Data || !bGameFeelEnabled) return;

	if (const FHitStopType* FoundConfig = Data->HitStops.Find(HitStopTag))
	{
		HitStopEffectParams.StartHitStop(FoundConfig->Duration, FoundConfig->Curve);
		UpdateActiveTickableEffectsStatus();
	}
}

void UEffectsManager::TimeWarp(const FGameplayTag TimeWarpTag)
{
	if (!Data || !bGameFeelEnabled) return;

	if (const FTimeWarpType* FoundConfig = Data->TimeWarps.Find(TimeWarpTag))
	{
		TimeWarpEffectParams.StartWarp(FoundConfig->Curve, FoundConfig->Duration);
		UpdateActiveTickableEffectsStatus();
	}
}

void UEffectsManager::UpdateActiveTickableEffectsStatus()
{
	bHasActiveTickableEffects = TimeWarpEffectParams.bIsActive || HitStopEffectParams.bIsActive
		|| !SustainedShakeSources.IsEmpty() || SustainedShakeInstance.IsValid();
}