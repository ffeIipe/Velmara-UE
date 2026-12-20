#pragma once

#include "CoreMinimal.h"
#include "GenericTeamAgentInterface.h"
#include "GameFramework/PlayerController.h"
#include "CustomPlayerController.generated.h"

struct FInputActionValue;
enum class EVelmaraAbilityInputID : uint8;
class UInputMappingContext;
class UInputData;
class UInputAction;
class UUserWidget;
class USoundMix;
class AActor;
class UNiagaraSystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPossessionStartedEvent, APawn*, PossessedHost);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPossessionEndedEvent, APawn*, ReleasedHost, float, SunGraceDuration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPossessionHoverChangedEvent, AActor*, TargetActor, bool, bIsHovered);

UCLASS()
class TESISUE_API ACustomPlayerController : public APlayerController, public IGenericTeamAgentInterface
{
	GENERATED_BODY()
	
public:
	ACustomPlayerController();

	virtual void SetupInputComponent() override;
	
	UFUNCTION(BlueprintCallable, Category = "Pause")
	void TogglePauseMenu();

	void SetPauseAudioMixState(bool bPaused);

	virtual void AddYawInput(float Val) override;

	virtual void AddPitchInput(float Val) override;

	virtual bool IsMoveInputIgnored() const override;

	virtual bool IsLookInputIgnored() const override;

	UPROPERTY(BlueprintReadOnly)
	class APlayerMainHUD* PlayerMainHUD;

	const UInputAction* GetAbilityInputAction(EVelmaraAbilityInputID InputId) const;

	const UInputAction* GetWeaponSlotInputAction(int32 SlotIndex) const;

	UFUNCTION(BlueprintCallable, Category = "GAS|Possession")
	bool PerformPossession(APawn* NewPawn);

	UFUNCTION(BlueprintCallable, Category = "GAS|Possession")
	bool IsPossessing() const;

	UFUNCTION(BlueprintPure, Category = "GAS|Possession")
	APawn* GetOriginalBody() const { return OriginalBody; }

	UFUNCTION(BlueprintPure, Category = "GAS|Possession")
	bool CanPossessActor(const AActor* Candidate) const;

	UFUNCTION(BlueprintCallable, Category = "GAS|Possession")
	AActor* FindBestPossessTarget() const;

	UFUNCTION(BlueprintPure, Category = "Possession")
	bool IsOriginalBodyProtected() const;

	UFUNCTION(BlueprintPure, Category = "Possession")
	float GetPossessExitProgress() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession", meta = (ClampMin = "0.05"))
	float PossessExitHoldDuration = 0.5f;

	UFUNCTION(BlueprintPure, Category = "Possession")
	bool IsPossessedHost(const AActor* Candidate) const;

	UFUNCTION(BlueprintCallable, Category = "Possession")
	void RestoreOriginalBodyEnergy(float Amount);

	UPROPERTY(BlueprintAssignable, Category = "Possession")
	FOnPossessionStartedEvent OnPossessionStarted;

	UPROPERTY(BlueprintAssignable, Category = "Possession")
	FOnPossessionEndedEvent OnPossessionEnded;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Possession|VFX")
	TObjectPtr<UNiagaraSystem> PossessionEnterEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Possession|VFX")
	TObjectPtr<UNiagaraSystem> PossessionExitEffect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Possession")
	float PossessionEnergyDrainPerSecond = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Possession")
	float UnpossessStunDuration = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession", meta = (ClampMin = "0.0"))
	float PostPossessionSunGraceDuration = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession", meta = (ClampMin = "0.0"))
	float EmergeOffsetDistance = 110.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession", meta = (ClampMin = "0.0"))
	float EmergeSearchRadius = 250.f;

	UPROPERTY(BlueprintAssignable, Category = "Possession")
	FOnPossessionHoverChangedEvent OnPossessionHoverChanged;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Possession")
	bool bRequireBloodMarkForEnemyPossession = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Possession", meta = (ClampMin = "0.0"))
	float MinEnergyToStartPossession = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Possession", meta = (ClampMin = "0.0"))
	float PossessionHoverTraceLength = 1500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Possession", meta = (ClampMin = "1.0"))
	float PossessionHoverTraceRadius = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Possession", meta = (ClampMin = "0.0"))
	float PossessionTraceIgnoreBlockerMaxSize = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Possession", meta = (ClampMin = "0.05"))
	float PossessionHoverTickInterval = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession")
	bool bEnablePassiveEnergyRegen = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession", meta = (ClampMin = "0.0"))
	float PassiveEnergyRegenPerSecond = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession")
	bool bEnableShadowEnergyRegen = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession", meta = (ClampMin = "0.0"))
	float ShadowEnergyRegenPerSecond = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Possession", meta = (ClampMin = "0.05"))
	float ShadowEnergyRegenInterval = 0.25f;
	
	UPROPERTY(BlueprintReadWrite)
	FVector2D InputMovingVector = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug", meta = (ClampMin = "0.0"))
	float DebugDamageAmount = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug", meta = (ClampMin = "0.0"))
	float DebugDamageMaxDistance = 5000.f;
	
protected:
	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UUserWidget> PauseMenuWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UUserWidget> OptionsMenuWidgetClass_Pause;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	USoundMix* PauseSoundMix;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputData> InputData;

	UPROPERTY(BlueprintReadOnly, Category = "GAS|Possession")
	APawn* OriginalBody;

	UPROPERTY(EditDefaultsOnly, Category = "GAS|Possession")
	float PossessionTickInterval = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI | Team")
	FGenericTeamId TeamId;

	UFUNCTION(BlueprintCallable, Category = "AI | Team")
	virtual void SetGenericTeamId(const FGenericTeamId& NewTeamID) override;

	UFUNCTION(BlueprintCallable, Category = "AI | Team")
	virtual FGenericTeamId GetGenericTeamId() const override;

	virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& Other) const override;

private:
	void AbilityInputTagPressed(EVelmaraAbilityInputID InputId);
	
	void AbilityInputTagReleased(EVelmaraAbilityInputID InputId);

	void EquipWeaponSlot(int32 SlotIndex);

	void CycleWeapon();

#if !UE_BUILD_SHIPPING
	void DebugDamageAimedTarget();
#endif

	void Input_Move(const FInputActionValue& Value);
	
	void Input_Look(const FInputActionValue& Value);

	void ReleaseHost(APawn* Host);

	void PlayHostPainReaction(APawn* Host);

	void EndHostPainReaction();

	void TickPossession();

	void BeginEndingPossession();

	void StartPossessExitHold();

	void CancelPossessExitHold();

	void EnsurePossessExitRingWidget();

	void ProtectOriginalBody();

	void RestoreOriginalBody(APawn* ReferenceHost);

	bool FindSafeEmergeLocation(const APawn* ReferenceHost, FVector& OutLocation, FRotator& OutRotation) const;

	void VerifyOriginalBodyEmergeLocation();

	void TickShadowEnergyRegen();

	void TickPossessionHover();

	void ClearPossessionHover();

	void NotifyPossessionHover(AActor* Target, bool bIsHovered);

	TWeakObjectPtr<AController> HostAIController;
	TWeakObjectPtr<APawn> LastReleasedHost;
	FGenericTeamId HostTeamId;
	FTimerHandle PossessionTickTimer;
	FTimerHandle HostPainTimer;
	FTimerHandle ShadowEnergyRegenTimer;
	FTimerHandle EmergeVerifyTimer;
	FTimerHandle PossessionHoverTimer;
	TWeakObjectPtr<AActor> CurrentHoveredPossessable;
	FVector LastKnownHostLocation = FVector::ZeroVector;
	bool bHasLastKnownHostLocation = false;
	bool bOriginalBodyProtected = false;

	TArray<TWeakObjectPtr<AActor>> AttachedActorsHiddenByPossession;
	bool bEndingPossession = false;

	FTimerHandle PossessExitHoldTimer;
	double PossessExitHoldStartTime = -1.0;

	UPROPERTY(Transient)
	TObjectPtr<class UVelmaraPossessExitRingWidget> PossessExitRingWidget;

	UPROPERTY()
	UUserWidget* CurrentPauseMenuInstance;

	UPROPERTY()
	UUserWidget* CurrentOptionsMenuInstance_Pause;

	bool bIsGamePausedExplicitly;
};
