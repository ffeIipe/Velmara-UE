#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "GameplayAbilitySpecHandle.h"
#include "GameplayEffectTypes.h"
#include "Features/BossSystem/Data/BossTypes.h"
#include "Features/SolarBoss/Data/SolarBossTypes.h"
#include "SolarBossBrainComponent.generated.h"

class AEntity;
class UAbilitySystemComponent;
class UPrimitiveComponent;
class UPaladinBossHealthBar;
class USolarBossConfigDataAsset;
struct FActiveGameplayEffectsContainer;
struct FGameplayEffectSpec;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSolarBossModeChanged, ESolarBossMode, NewMode, ESolarBossMode, OldMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSolarBossCycleTriggered, int32, CycleIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSolarBossHitByPossessedMinion, AActor*, Minion, float, Damage);

UCLASS(ClassGroup = (Boss), meta = (BlueprintSpawnableComponent))
class TESISUE_API USolarBossBrainComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USolarBossBrainComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Solar Boss")
	TObjectPtr<USolarBossConfigDataAsset> Config;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Solar Boss")
	TArray<TObjectPtr<AActor>> EncounterListeners;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Solar Boss")
	TArray<TObjectPtr<AActor>> DefeatListeners;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Solar Boss|Ceiling Rocks")
	TArray<FSolarBossCeilingRockGroup> CeilingRocksPerCycle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Solar Boss|Sun")
	TObjectPtr<AActor> SunLight;

	UPROPERTY(BlueprintAssignable, Category = "Solar Boss")
	FOnSolarBossModeChanged OnModeChanged;

	UPROPERTY(BlueprintAssignable, Category = "Solar Boss")
	FOnSolarBossCycleTriggered OnCycleTriggered;

	UPROPERTY(BlueprintAssignable, Category = "Solar Boss")
	FOnSolarBossHitByPossessedMinion OnHitByPossessedMinion;

	static bool IsActorAlive(const AActor* Actor);

	UFUNCTION(BlueprintCallable, Category = "Solar Boss")
	void StartEncounter();

	UFUNCTION(BlueprintCallable, Category = "Solar Boss")
	void SetTemporarySuperArmor(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Solar Boss")
	ESolarBossMode GetMode() const { return Mode; }

	UFUNCTION(BlueprintPure, Category = "Solar Boss")
	int32 GetAliveMinionCount() const;

	bool IsReady() const { return bInitialized && !bDead; }
	bool HasEncounterStarted() const { return bEncounterStarted; }
	bool HasPendingCycleBreak() const { return PendingCycles.Num() > 0 && bCycleBreakArmed; }
	bool NeedsDefensiveDodge() const { return bWantsDefensiveDodge; }
	bool NeedsEmergencySummon() const { return bNeedsEmergencySummon; }
	bool IsReactiveDodgeReady() const;
	bool HasPendingCounterAttack() const;
	void ConsumeCounterAttack();
	FVector GetArenaOrigin() const { return ArenaOrigin; }
	FVector GetSunDirection() const;
	bool IsLocationSunlit(const FVector& Location) const;
	bool IsSunSeekingActive() const;
	bool ShouldCounterattackInSun(const AActor* Target) const;
	float GetSunPatchHoldTime() const;

	void EvaluateState(AActor* Target);

	void GrantSuperArmor(float Duration);
	void NotifyDodge(ESolarBossDodgeMode DodgeMode);
	bool IsInHitReact(const UAnimMontage* IgnoredMontage = nullptr) const;
	void CancelHitReact();

	bool BeginCycleBreak();
	void ExecuteCeilingBreak(AActor* Target);
	void SummonCycleMinions(AActor* Target);
	void CompleteCycleBreak();
	void SummonEmergencyMinions(AActor* Target);
	void SetInvulnerable(bool bNewInvulnerable);
	bool StartReturnHome(AActor* Target);
	bool IsReturningHome() const;

	int32 SelectMeleeAttack(const AActor* Target) const;
	void CommitMeleeAttack(int32 AttackIndex);
	bool TryMeleeSphereHit(int32 AttackIndex);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void InitializeBrain();
	void HandleEffectApplied(UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle);
	void HandleHealthChanged(const FOnAttributeChangeData& Data);
	bool CanApplyGameplayEffect(const FActiveGameplayEffectsContainer& Container, const FGameplayEffectSpec& Spec) const;
	void ProcessPendingHit();
	void HandleDeath();
	void SignalEncounterListeners(bool bActive) const;
	void SetMode(ESolarBossMode NewMode);
	void ApplyWalkSpeed();
	void TickAfterWalkSpeedWritersAndBeforeMovement();
	void UpdateModeFromMinions();
	void RefreshSuperArmor();
	void ExpireSuperArmor();
	void ExpireComboArmor();
	void ClearComboArmor();
	int32 GetHitsToBreakCombo() const;
	float GetDefensiveDodgeCooldown() const;
	float GetCounterAdjustedWeight(const FSolarBossAttackConfig& Attack, bool bCounter) const;
	void UpdateHealthBar() const;
	void HideHealthBar();
	void PruneMinions();
	bool IsMinionAlive(const AActor* Minion) const;
	bool CanActInWorld() const;
	const FSolarBossCycleConfig* GetCurrentCycle() const;
	void SummonMinions(AActor* Target, int32 Count);
	void SpawnMinion(TSubclassOf<AActor> MinionClass, FVector Location, TWeakObjectPtr<AActor> Target);
	static void AssignMinionTarget(const AActor* Minion, AActor* Target);
	bool FindSpawnLocation(const TArray<FVector>& UsedLocations, FVector& OutLocation) const;
	bool FindZoneSpawnLocation(int32 ZoneIndex, const TArray<FVector>& UsedLocations, FVector& OutLocation) const;
	bool TryFindSpawnLocation(const FVector& Center, float MinRadius, float MaxRadius, const TArray<FVector>& UsedLocations, FVector& OutLocation) const;
	void CleanupMinions();
	void MoveCeilingRocks(int32 CycleIndex, bool bOpen) const;
	void CloseAllCeilingRocks() const;
	void ApplyShockwave() const;
	FBossDamageParams MakeDamageParams(float Damage, const FGameplayTag& DamageTypeTag) const;
	bool DamageSphere(const FVector& Center, float Radius, const FBossDamageParams& Params, bool bSingleTarget) const;

	UPROPERTY(Transient)
	TObjectPtr<AEntity> OwnerEntity;

	UPROPERTY(Transient)
	TObjectPtr<UPaladinBossHealthBar> HealthBarWidget;

	ESolarBossMode Mode = ESolarBossMode::Inactive;
	FVector ArenaOrigin = FVector::ZeroVector;
	TArray<FVector> ZoneWorldCenters;
	TArray<float> ZoneRadii;

	TArray<TWeakObjectPtr<AActor>> Minions;
	TArray<int32> PendingCycles;
	TArray<double> AttackReadyTimes;
	TArray<double> RecentHitTimes;
	FGameplayTagContainer BlockedHitReactTags;
	TWeakObjectPtr<AActor> PendingHitAttacker;
	FTimerHandle SuperArmorTimer;
	FTimerHandle ComboArmorTimer;
	FGameplayAbilitySpecHandle ReturnHomeBlinkHandle;
	TMap<TWeakObjectPtr<UPrimitiveComponent>, TEnumAsByte<ECollisionResponse>> SavedEnemyTraceResponses;

	float PendingHitLoss = 0.f;
	double NextDefensiveDodgeTime = 0.0;
	double NextReactiveDodgeTime = 0.0;
	double CounterAttackUntil = 0.0;
	double NextEmergencySummonTime = 0.0;
	double StarvationStartTime = -1.0;

	int32 NextCycleIndex = 0;
	int32 CompletedCycles = 0;
	int32 ActiveCycleIndex = INDEX_NONE;
	int32 PendingSpawns = 0;

	bool bInitialized = false;
	bool bDead = false;
	bool bEncounterStarted = false;
	bool bFinalCycleReached = false;
	bool bCycleBreakArmed = false;
	bool bCeilingBroken = false;
	bool bCycleMinionsSummoned = false;
	bool bWantsDefensiveDodge = false;
	bool bNeedsEmergencySummon = false;
	bool bApplyingBonusDamage = false;
	bool bHitScheduled = false;
	bool bManualSuperArmor = false;
	bool bTimedSuperArmor = false;
	bool bComboArmor = false;
	bool bAddedDodgeTag = false;
	bool bInvulnerable = false;
};
