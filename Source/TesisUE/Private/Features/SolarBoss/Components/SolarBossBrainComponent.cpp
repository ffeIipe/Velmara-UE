#include "Features/SolarBoss/Components/SolarBossBrainComponent.h"
#include "Features/SolarBoss/Components/SolarBossSpawnZoneComponent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "Abilities/GameplayAbility.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Components/PrimitiveComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraShakeBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Entities/Entity.h"
#include "Features/BossSystem/Core/BossSystemLibrary.h"
#include "Features/SolarBoss/Data/SolarBossConfigDataAsset.h"
#include "Features/TotemSystem/Core/TotemChargeComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/VelmaraAttributeSet.h"
#include "GAS/VelmaraGameplayTags.h"
#include "InteractionSystem/Interfaces/SignalReceiver.h"
#include "GenericPool/Core/ActorPoolSubsystem.h"
#include "HUD/PaladinBossHealthBar.h"
#include "Interfaces/Damageable.h"
#include "Kismet/GameplayStatics.h"
#include "Player/CustomPlayerController.h"

namespace SolarBossBrain
{
	constexpr int32 MaxPlacementAttempts = 16;
	constexpr float MinSeparationBetweenMinions = 160.f;
}

USolarBossBrainComponent::USolarBossBrainComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool USolarBossBrainComponent::CanApplyGameplayEffect(const FActiveGameplayEffectsContainer& Container, const FGameplayEffectSpec& Spec) const
{
	if (!bInvulnerable) return true;

	const AActor* Owner = GetOwner();
	return Spec.GetContext().GetInstigator() == Owner || Spec.GetContext().GetEffectCauser() == Owner;
}

bool USolarBossBrainComponent::IsActorAlive(const AActor* Actor)
{
	if (!IsValid(Actor)) return false;

	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Actor));
	if (!ASC || !ASC->HasAttributeSetForAttribute(UVelmaraAttributeSet::GetHealthAttribute())) return true;

	return ASC->GetNumericAttribute(UVelmaraAttributeSet::GetHealthAttribute()) > 0.f;
}

void USolarBossBrainComponent::BeginPlay()
{
	Super::BeginPlay();

	OwnerEntity = Cast<AEntity>(GetOwner());
	if (!Config || !OwnerEntity || !OwnerEntity->GetAbilitySystemComponent())
	{
		UE_LOG(LogTemp, Warning, TEXT("SolarBossBrain on %s needs a Config and an AEntity owner"), *GetNameSafe(GetOwner()));
		return;
	}

	GetWorld()->GetTimerManager().SetTimerForNextTick(this, &USolarBossBrainComponent::InitializeBrain);
}

void USolarBossBrainComponent::InitializeBrain()
{
	UAbilitySystemComponent* ASC = OwnerEntity->GetAbilitySystemComponent();
	if (!OwnerEntity->HasActorBegunPlay() || !ASC->GetAvatarActor())
	{
		GetWorld()->GetTimerManager().SetTimerForNextTick(this, &USolarBossBrainComponent::InitializeBrain);
		return;
	}

	if (Config->MaxHealthOverride > 0.f)
	{
		ASC->SetNumericAttributeBase(UVelmaraAttributeSet::GetMaxHealthAttribute(), Config->MaxHealthOverride);
		ASC->SetNumericAttributeBase(UVelmaraAttributeSet::GetHealthAttribute(), Config->MaxHealthOverride);
	}

	ASC->OnGameplayEffectAppliedDelegateToSelf.AddUObject(this, &USolarBossBrainComponent::HandleEffectApplied);
	ASC->GetGameplayAttributeValueChangeDelegate(UVelmaraAttributeSet::GetHealthAttribute())
		.AddUObject(this, &USolarBossBrainComponent::HandleHealthChanged);
	ASC->GameplayEffectApplicationQueries.Add(FGameplayEffectApplicationQuery::CreateUObject(this, &USolarBossBrainComponent::CanApplyGameplayEffect));

	if (Config->ReturnHomeBlinkAbility)
	{
		ReturnHomeBlinkHandle = ASC->GiveAbility(FGameplayAbilitySpec(Config->ReturnHomeBlinkAbility, 1, INDEX_NONE, OwnerEntity));
	}

	OwnerEntity->bKnockbackResistant = false;
	OwnerEntity->bCanBePossessed = false;
	OwnerEntity->bCanBeBloodSucked = false;
	ArenaOrigin = OwnerEntity->GetActorLocation();
	ZoneWorldCenters.Reset();
	ZoneRadii.Reset();
	TArray<USolarBossSpawnZoneComponent*> ZoneComponents;
	OwnerEntity->GetComponents(ZoneComponents);
	for (const USolarBossSpawnZoneComponent* Zone : ZoneComponents)
	{
		ZoneWorldCenters.Add(Zone->GetComponentLocation());
		ZoneRadii.Add(Zone->GetScaledSphereRadius());
	}

	if (!SunLight)
	{
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			SunLight = *It;
			break;
		}
	}

	if (UActorPoolSubsystem* Pool = GetWorld()->GetSubsystem<UActorPoolSubsystem>())
	{
		TArray<TSubclassOf<AActor>> MinionClasses = Config->DefaultMinionClasses;
		for (const FSolarBossCycleConfig& Cycle : Config->Cycles)
		{
			for (const TSubclassOf<AActor>& MinionClass : Cycle.MinionClassesOverride)
			{
				MinionClasses.AddUnique(MinionClass);
			}
		}

		for (const TSubclassOf<AActor>& MinionClass : MinionClasses)
		{
			if (MinionClass)
			{
				Pool->InitializePool(MinionClass, Config->PrewarmMinionsPerClass - Pool->GetInactiveCount(MinionClass));
			}
		}
	}

	if (ACustomPlayerController* PlayerController = Cast<ACustomPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PlayerController->PostPossessionSunGraceDuration = Config->PostPossessionSunGraceDuration;
	}

	AttackReadyTimes.Init(0.0, Config->MeleeAttacks.Num());
	bInitialized = true;
	TickAfterWalkSpeedWritersAndBeforeMovement();
	ApplyWalkSpeed();
	RefreshSuperArmor();
}

void USolarBossBrainComponent::TickAfterWalkSpeedWritersAndBeforeMovement()
{
	UCharacterMovementComponent* Movement = OwnerEntity->GetCharacterMovement();

	for (UActorComponent* Sibling : TInlineComponentArray<UActorComponent*>(OwnerEntity))
	{
		if (Sibling != this && Sibling != Movement && !Sibling->IsA<USceneComponent>())
		{
			AddTickPrerequisiteComponent(Sibling);
		}
	}

	Movement->AddTickPrerequisiteComponent(this);
}

void USolarBossBrainComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bInitialized)
	{
		ApplyWalkSpeed();
	}
}

void USolarBossBrainComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bInitialized = false;
	SetInvulnerable(false);

	if (UAbilitySystemComponent* ASC = OwnerEntity ? OwnerEntity->GetAbilitySystemComponent() : nullptr)
	{
		ASC->OnGameplayEffectAppliedDelegateToSelf.RemoveAll(this);
		ASC->GetGameplayAttributeValueChangeDelegate(UVelmaraAttributeSet::GetHealthAttribute()).RemoveAll(this);
	}

	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}

	HideHealthBar();

	Super::EndPlay(EndPlayReason);
}

void USolarBossBrainComponent::StartEncounter()
{
	if (!IsReady() || bEncounterStarted) return;

	bEncounterStarted = true;

	if (Config->HealthBarClass && !HealthBarWidget)
	{
		if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0))
		{
			HealthBarWidget = CreateWidget<UPaladinBossHealthBar>(PlayerController, Config->HealthBarClass);
			if (HealthBarWidget)
			{
				HealthBarWidget->AddToViewport();
			}
		}
	}
	UpdateHealthBar();

	if (Mode == ESolarBossMode::Inactive)
	{
		SetMode(ESolarBossMode::BullyMelee);
	}

	SignalEncounterListeners(true);
}

void USolarBossBrainComponent::SignalEncounterListeners(const bool bActive) const
{
	for (AActor* Listener : EncounterListeners)
	{
		if (IsValid(Listener) && Listener->Implements<USignalReceiver>())
		{
			ISignalReceiver::Execute_ReceiveSignal(Listener, bActive, GetOwner());
		}
	}
}

void USolarBossBrainComponent::UpdateHealthBar() const
{
	if (!HealthBarWidget || !OwnerEntity) return;

	const UAbilitySystemComponent* ASC = OwnerEntity->GetAbilitySystemComponent();
	const float MaxHealth = ASC->GetNumericAttribute(UVelmaraAttributeSet::GetMaxHealthAttribute());
	const float Percent = MaxHealth > 0.f
		? FMath::Clamp(ASC->GetNumericAttribute(UVelmaraAttributeSet::GetHealthAttribute()) / MaxHealth, 0.f, 1.f)
		: 0.f;

	HealthBarWidget->ReceivePercentagesFromBoss(Percent, 0.f);
}

void USolarBossBrainComponent::HideHealthBar()
{
	if (HealthBarWidget)
	{
		HealthBarWidget->RemoveFromParent();
		HealthBarWidget = nullptr;
	}
}

void USolarBossBrainComponent::HandleEffectApplied(UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle)
{
	if (bApplyingBonusDamage) return;

	AActor* Attacker = Source ? Source->GetAvatarActor() : nullptr;
	if (!Attacker)
	{
		Attacker = Spec.GetContext().GetEffectCauser();
	}

	if (Attacker && Attacker != GetOwner())
	{
		PendingHitAttacker = Attacker;
	}
}

void USolarBossBrainComponent::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
	if (!IsReady()) return;

	UpdateHealthBar();

	if (Data.OldValue > 0.f && Data.NewValue <= 0.f)
	{
		HandleDeath();
		return;
	}

	if (Data.NewValue >= Data.OldValue) return;

	if (!bApplyingBonusDamage)
	{
		PendingHitLoss += Data.OldValue - Data.NewValue;
		if (!bHitScheduled)
		{
			bHitScheduled = true;
			GetWorld()->GetTimerManager().SetTimerForNextTick(this, &USolarBossBrainComponent::ProcessPendingHit);
		}
	}

	const float MaxHealth = OwnerEntity->GetAbilitySystemComponent()->GetNumericAttribute(UVelmaraAttributeSet::GetMaxHealthAttribute());
	if (MaxHealth <= 0.f) return;

	const float HealthPercent = Data.NewValue / MaxHealth;
	bool bTriggered = false;

	while (Config->Cycles.IsValidIndex(NextCycleIndex) && HealthPercent <= Config->Cycles[NextCycleIndex].HealthThreshold)
	{
		const int32 CycleIndex = NextCycleIndex++;
		PendingCycles.Add(CycleIndex);
		OnCycleTriggered.Broadcast(CycleIndex);
		bTriggered = true;
	}

	if (!bTriggered) return;

	StartEncounter();

	if (Config->bTriggerCycleEscapeImmediately)
	{
		bCycleBreakArmed = true;
		CancelHitReact();
	}

	SetMode(ESolarBossMode::CycleBreakEscape);
}

void USolarBossBrainComponent::ProcessPendingHit()
{
	const float Loss = PendingHitLoss;
	AActor* Attacker = PendingHitAttacker.Get();
	PendingHitLoss = 0.f;
	PendingHitAttacker.Reset();
	bHitScheduled = false;

	if (!IsReady()) return;

	StartEncounter();

	const ACustomPlayerController* PlayerController = Cast<ACustomPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	const float Multiplier = Config->PossessedMinionDamageMultiplier;
	if (PlayerController && Attacker && Multiplier > 1.f && PlayerController->IsPossessedHost(Attacker))
	{
		const float Bonus = Loss * (Multiplier - 1.f);

		bApplyingBonusDamage = true;
		UBossSystemLibrary::ApplyBossDamage(GetOwner(), Attacker, GetOwner(), MakeDamageParams(Bonus, FGameplayTag()), 1.f, FHitResult());
		bApplyingBonusDamage = false;

		OnHitByPossessedMinion.Broadcast(Attacker, Loss + Bonus);
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const bool bCountsHits = Mode == ESolarBossMode::BullyMelee || Mode == ESolarBossMode::EvadeWithMinions;
	if (!bCountsHits || Now < NextDefensiveDodgeTime) return;

	RecentHitTimes.Add(Now);
	RecentHitTimes.RemoveAll([this, Now](const double Time) { return Now - Time > Config->ConsecutiveHitWindow; });

	if (Config->MaxHitReactsPerCombo > 0 && RecentHitTimes.Num() >= Config->MaxHitReactsPerCombo)
	{
		bComboArmor = true;
		GetWorld()->GetTimerManager().SetTimer(ComboArmorTimer, this, &USolarBossBrainComponent::ExpireComboArmor, Config->ConsecutiveHitWindow, false);
		RefreshSuperArmor();
	}

	if (RecentHitTimes.Num() >= GetHitsToBreakCombo())
	{
		bWantsDefensiveDodge = true;
		RecentHitTimes.Reset();
	}
}

int32 USolarBossBrainComponent::GetHitsToBreakCombo() const
{
	const int32 Override = Config->Cycles.IsValidIndex(CompletedCycles - 1) ? Config->Cycles[CompletedCycles - 1].HitsToBreakComboOverride : 0;
	return Override > 0 ? Override : Config->ConsecutiveHitsForDefensiveDodge;
}

float USolarBossBrainComponent::GetDefensiveDodgeCooldown() const
{
	const float Override = Config->Cycles.IsValidIndex(CompletedCycles - 1) ? Config->Cycles[CompletedCycles - 1].DefensiveDodgeCooldownOverride : 0.f;
	return Override > 0.f ? Override : Config->DefensiveDodgeCooldown;
}

void USolarBossBrainComponent::ExpireComboArmor()
{
	bComboArmor = false;
	RefreshSuperArmor();
}

void USolarBossBrainComponent::ClearComboArmor()
{
	bComboArmor = false;
	GetWorld()->GetTimerManager().ClearTimer(ComboArmorTimer);
}

bool USolarBossBrainComponent::HasPendingCounterAttack() const
{
	return IsReady() && GetWorld()->GetTimeSeconds() < CounterAttackUntil;
}

void USolarBossBrainComponent::ConsumeCounterAttack()
{
	CounterAttackUntil = 0.0;
}

void USolarBossBrainComponent::SetMode(const ESolarBossMode NewMode)
{
	const ESolarBossMode OldMode = Mode;
	Mode = NewMode;

	if (Mode != ESolarBossMode::BullyMelee && Mode != ESolarBossMode::EvadeWithMinions)
	{
		bWantsDefensiveDodge = false;
		RecentHitTimes.Reset();
		ClearComboArmor();
	}

	ApplyWalkSpeed();
	RefreshSuperArmor();

	if (OldMode != NewMode)
	{
		OnModeChanged.Broadcast(NewMode, OldMode);
	}
}

void USolarBossBrainComponent::ApplyWalkSpeed()
{
	if (!OwnerEntity || bDead) return;

	const float Base = Mode == ESolarBossMode::EvadeWithMinions ? Config->EvadeWalkSpeed : Config->BullyWalkSpeed;
	const float Bonus = Config->Cycles.IsValidIndex(CompletedCycles - 1) ? Config->Cycles[CompletedCycles - 1].WalkSpeedBonus : 0.f;

	OwnerEntity->GetCharacterMovement()->MaxWalkSpeed = Base + Bonus;
}

void USolarBossBrainComponent::EvaluateState(AActor* Target)
{
	if (!IsReady() || !bEncounterStarted) return;

	PruneMinions();

	if (PendingCycles.Num() > 0)
	{
		bCycleBreakArmed = bCycleBreakArmed || !IsInHitReact();
		bNeedsEmergencySummon = false;
		return;
	}

	UpdateModeFromMinions();

	if (!bFinalCycleReached || Minions.Num() + PendingSpawns >= Config->MinGuaranteedMinionsFinalCycle)
	{
		bNeedsEmergencySummon = false;
		StarvationStartTime = -1.0;
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (StarvationStartTime < 0.0)
	{
		StarvationStartTime = Now;
	}

	bNeedsEmergencySummon = Now >= NextEmergencySummonTime;
	if (bNeedsEmergencySummon && Now - StarvationStartTime > Config->EmergencyFallbackDelay)
	{
		SummonEmergencyMinions(Target);
	}
}

void USolarBossBrainComponent::UpdateModeFromMinions()
{
	const bool bEvade = Config->Cycles.IsValidIndex(CompletedCycles - 1)
		&& (bFinalCycleReached || GetAliveMinionCount() + PendingSpawns >= Config->Cycles[CompletedCycles - 1].MinMinionsToStayEvading);

	const ESolarBossMode Desired = bEvade ? ESolarBossMode::EvadeWithMinions : ESolarBossMode::BullyMelee;
	if (Mode != Desired)
	{
		SetMode(Desired);
	}
}

FVector USolarBossBrainComponent::GetSunDirection() const
{
	return SunLight ? -SunLight->GetActorForwardVector() : FVector::ZeroVector;
}

bool USolarBossBrainComponent::IsLocationSunlit(const FVector& Location) const
{
	const FVector SunDirection = GetSunDirection();
	if (SunDirection.IsNearlyZero()) return false;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SolarBossSunlitTest), false, GetOwner());
	FCollisionResponseParams ResponseParams;
	ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	ResponseParams.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Ignore);

	const float Clearance = Config->SunlitClearanceRadius;
	const FVector Offsets[] = {
		FVector::ZeroVector,
		FVector(Clearance, 0.f, 0.f),
		FVector(-Clearance, 0.f, 0.f),
		FVector(0.f, Clearance, 0.f),
		FVector(0.f, -Clearance, 0.f)
	};

	for (const FVector& Offset : Offsets)
	{
		const FVector Start = Location + Offset + FVector(0.f, 0.f, 50.f);
		if (GetWorld()->LineTraceTestByChannel(Start, Start + SunDirection * Config->SunTraceDistance, ECC_Visibility, Params, ResponseParams))
		{
			return false;
		}
	}

	return true;
}

bool USolarBossBrainComponent::IsSunSeekingActive() const
{
	return Config->bEvadeSeeksSunlight && CompletedCycles >= 1 && Mode == ESolarBossMode::EvadeWithMinions;
}

bool USolarBossBrainComponent::ShouldCounterattackInSun(const AActor* Target) const
{
	if (Mode != ESolarBossMode::EvadeWithMinions || !Target) return false;

	const APawn* TargetPawn = Cast<APawn>(Target);
	const ACustomPlayerController* PlayerController = TargetPawn ? Cast<ACustomPlayerController>(TargetPawn->GetController()) : nullptr;
	if (PlayerController && PlayerController->IsPossessing()) return false;

	return FVector::Dist2D(GetOwner()->GetActorLocation(), Target->GetActorLocation()) <= Config->SunCounterattackRadius
		&& IsLocationSunlit(Target->GetActorLocation() - FVector(0.f, 0.f, 50.f));
}

float USolarBossBrainComponent::GetSunPatchHoldTime() const
{
	return Config->Cycles.IsValidIndex(CompletedCycles - 1) ? Config->Cycles[CompletedCycles - 1].SunPatchHoldTime : 0.f;
}

bool USolarBossBrainComponent::IsReactiveDodgeReady() const
{
	return GetWorld()->GetTimeSeconds() >= NextReactiveDodgeTime;
}

void USolarBossBrainComponent::SetTemporarySuperArmor(const bool bEnabled)
{
	bManualSuperArmor = bEnabled;
	RefreshSuperArmor();
}

void USolarBossBrainComponent::GrantSuperArmor(const float Duration)
{
	if (!IsReady() || Duration <= 0.f) return;

	FTimerManager& TimerManager = GetWorld()->GetTimerManager();
	if (!bTimedSuperArmor || TimerManager.GetTimerRemaining(SuperArmorTimer) < Duration)
	{
		bTimedSuperArmor = true;
		TimerManager.SetTimer(SuperArmorTimer, this, &USolarBossBrainComponent::ExpireSuperArmor, Duration, false);
	}

	RefreshSuperArmor();
}

void USolarBossBrainComponent::ExpireSuperArmor()
{
	bTimedSuperArmor = false;
	RefreshSuperArmor();
}

void USolarBossBrainComponent::RefreshSuperArmor()
{
	UAbilitySystemComponent* ASC = bInitialized && OwnerEntity ? OwnerEntity->GetAbilitySystemComponent() : nullptr;
	if (!ASC) return;

	const bool bArmor = !bDead && (bManualSuperArmor || bTimedSuperArmor
		|| (PendingCycles.Num() > 0 && Config->bTriggerCycleEscapeImmediately));
	const bool bHitReactDisabled = !bDead && !Config->bAllowHitReactInBullyMode
		&& (Mode == ESolarBossMode::Inactive || Mode == ESolarBossMode::BullyMelee);
	const bool bBlockHitReact = bArmor || bHitReactDisabled || (!bDead && bComboArmor);

	OwnerEntity->bKnockbackResistant = bBlockHitReact;

	if (bArmor != bAddedDodgeTag)
	{
		bAddedDodgeTag = bArmor;
		if (bArmor)
		{
			ASC->AddLooseGameplayTag(FVelmaraGameplayTags::Get().State_Dodging);
		}
		else
		{
			ASC->RemoveLooseGameplayTag(FVelmaraGameplayTags::Get().State_Dodging);
		}
	}

	if (bBlockHitReact && BlockedHitReactTags.IsEmpty() && !Config->HitReactAbilityTags.IsEmpty())
	{
		BlockedHitReactTags = Config->HitReactAbilityTags;
		ASC->BlockAbilitiesWithTags(BlockedHitReactTags);
	}
	else if (!bBlockHitReact && !BlockedHitReactTags.IsEmpty())
	{
		ASC->UnBlockAbilitiesWithTags(BlockedHitReactTags);
		BlockedHitReactTags.Reset();
	}
}

void USolarBossBrainComponent::CancelHitReact()
{
	if (!IsReady()) return;

	OwnerEntity->GetAbilitySystemComponent()->CancelAbilities(&Config->HitReactAbilityTags);
	OwnerEntity->StopAnimMontage();
}

bool USolarBossBrainComponent::IsInHitReact(const UAnimMontage* IgnoredMontage) const
{
	if (!IsReady()) return false;

	const UAbilitySystemComponent* ASC = OwnerEntity->GetAbilitySystemComponent();
	if (ASC->HasMatchingGameplayTag(FVelmaraGameplayTags::Get().State_Stunned)) return true;

	if (!Config->HitReactAbilityTags.IsEmpty())
	{
		return ASC->GetActivatableAbilities().ContainsByPredicate([this](const FGameplayAbilitySpec& Spec)
		{
			return Spec.IsActive() && Spec.Ability && Spec.Ability->GetAssetTags().HasAny(Config->HitReactAbilityTags);
		});
	}

	const UAnimInstance* AnimInstance = OwnerEntity->GetMesh()->GetAnimInstance();
	const UAnimMontage* Active = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;

	return Active && Active != IgnoredMontage && !ASC->HasMatchingGameplayTag(FVelmaraGameplayTags::Get().State_Attacking);
}

void USolarBossBrainComponent::NotifyDodge(const ESolarBossDodgeMode DodgeMode)
{
	if (!IsReady()) return;

	CancelHitReact();
	GrantSuperArmor(Config->DodgeSuperArmorDuration);

	bWantsDefensiveDodge = false;
	RecentHitTimes.Reset();

	const double Now = GetWorld()->GetTimeSeconds();
	if (DodgeMode == ESolarBossDodgeMode::DefensiveAntiStunlock)
	{
		NextDefensiveDodgeTime = Now + GetDefensiveDodgeCooldown();
		CounterAttackUntil = Now + Config->CounterAttackWindow;
	}
	else if (DodgeMode == ESolarBossDodgeMode::ReactiveEvade)
	{
		NextReactiveDodgeTime = Now + Config->EvadeReactiveDodgeCooldown;
		CounterAttackUntil = Now + Config->CounterAttackWindow;
	}

	ClearComboArmor();
	RefreshSuperArmor();
}

bool USolarBossBrainComponent::CanActInWorld() const
{
	return IsReady() && !GetOwner()->IsActorBeingDestroyed() && !GetWorld()->bIsTearingDown;
}

bool USolarBossBrainComponent::BeginCycleBreak()
{
	if (!CanActInWorld() || PendingCycles.Num() == 0) return false;

	if (ActiveCycleIndex != PendingCycles[0])
	{
		ActiveCycleIndex = PendingCycles[0];
		bCeilingBroken = false;
		bCycleMinionsSummoned = false;
	}
	bCycleBreakArmed = true;

	return true;
}

void USolarBossBrainComponent::ExecuteCeilingBreak(AActor* Target)
{
	if (!CanActInWorld() || bCeilingBroken || !Config->Cycles.IsValidIndex(ActiveCycleIndex)) return;

	bCeilingBroken = true;
	const FVector BossLocation = GetOwner()->GetActorLocation();

	if (Config->BreakCameraShake)
	{
		UGameplayStatics::PlayWorldCameraShake(this, Config->BreakCameraShake, BossLocation, 0.f, Config->BreakCameraShakeRadius);
	}

	if (Config->BreakSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Config->BreakSound, BossLocation);
	}

	if (Config->BreakEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Config->BreakEffect, BossLocation);
	}

	ApplyShockwave();

	MoveCeilingRocks(ActiveCycleIndex, true);
}

void USolarBossBrainComponent::MoveCeilingRocks(const int32 CycleIndex, const bool bOpen) const
{
	if (!CeilingRocksPerCycle.IsValidIndex(CycleIndex)) return;

	for (AActor* Rock : CeilingRocksPerCycle[CycleIndex].Rocks)
	{
		if (IsValid(Rock) && Rock->Implements<USignalReceiver>())
		{
			ISignalReceiver::Execute_ReceiveSignal(Rock, bOpen, GetOwner());
		}
	}
}

void USolarBossBrainComponent::CloseAllCeilingRocks() const
{
	for (int32 CycleIndex = 0; CycleIndex < CeilingRocksPerCycle.Num(); ++CycleIndex)
	{
		MoveCeilingRocks(CycleIndex, false);
	}
}

void USolarBossBrainComponent::SummonCycleMinions(AActor* Target)
{
	if (!CanActInWorld() || bCycleMinionsSummoned || !Config->Cycles.IsValidIndex(ActiveCycleIndex)) return;

	bCycleMinionsSummoned = true;
	SummonMinions(Target, Config->Cycles[ActiveCycleIndex].MinionCountToSpawn);
}

void USolarBossBrainComponent::CompleteCycleBreak()
{
	if (!CanActInWorld() || !Config->Cycles.IsValidIndex(ActiveCycleIndex)) return;

	bFinalCycleReached = bFinalCycleReached || ActiveCycleIndex == Config->Cycles.Num() - 1;
	CompletedCycles = ActiveCycleIndex + 1;
	PendingCycles.Remove(ActiveCycleIndex);
	ActiveCycleIndex = INDEX_NONE;
	bCycleBreakArmed = PendingCycles.Num() > 0 && Config->bTriggerCycleEscapeImmediately;
	NextEmergencySummonTime = GetWorld()->GetTimeSeconds() + Config->EmergencySummonCooldown;
	StarvationStartTime = -1.0;

	if (PendingCycles.Num() == 0)
	{
		UpdateModeFromMinions();
	}

	RefreshSuperArmor();
}

void USolarBossBrainComponent::SummonEmergencyMinions(AActor* Target)
{
	if (!CanActInWorld() || !bFinalCycleReached) return;

	PruneMinions();

	const int32 Missing = Config->MinGuaranteedMinionsFinalCycle - Minions.Num() - PendingSpawns;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Missing <= 0 || Now < NextEmergencySummonTime) return;

	NextEmergencySummonTime = Now + Config->EmergencySummonCooldown;
	StarvationStartTime = -1.0;
	bNeedsEmergencySummon = false;
	SummonMinions(Target, Missing);
}

void USolarBossBrainComponent::SetInvulnerable(const bool bNewInvulnerable)
{
	if (bInvulnerable == bNewInvulnerable) return;

	bInvulnerable = bNewInvulnerable;

	if (bInvulnerable)
	{
		TInlineComponentArray<UPrimitiveComponent*> Primitives(GetOwner());
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			SavedEnemyTraceResponses.Add(Primitive, Primitive->GetCollisionResponseToChannel(ECC_GameTraceChannel3));
			Primitive->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Ignore);
		}
		return;
	}

	for (const TPair<TWeakObjectPtr<UPrimitiveComponent>, TEnumAsByte<ECollisionResponse>>& Saved : SavedEnemyTraceResponses)
	{
		if (UPrimitiveComponent* Primitive = Saved.Key.Get())
		{
			Primitive->SetCollisionResponseToChannel(ECC_GameTraceChannel3, Saved.Value);
		}
	}
	SavedEnemyTraceResponses.Reset();
}

bool USolarBossBrainComponent::StartReturnHome(AActor* Target)
{
	UAbilitySystemComponent* ASC = OwnerEntity ? OwnerEntity->GetAbilitySystemComponent() : nullptr;
	if (!ASC) return false;

	if (ReturnHomeBlinkHandle.IsValid())
	{
		FGameplayAbilityTargetData_LocationInfo* LocationData = new FGameplayAbilityTargetData_LocationInfo();
		LocationData->SourceLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
		LocationData->SourceLocation.LiteralTransform = FTransform(ArenaOrigin);
		LocationData->TargetLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
		LocationData->TargetLocation.LiteralTransform = FTransform(ArenaOrigin);

		FGameplayEventData Payload;
		Payload.Instigator = GetOwner();
		Payload.Target = Target;
		Payload.TargetData.Add(LocationData);

		if (ASC->TriggerAbilityFromGameplayEvent(ReturnHomeBlinkHandle, ASC->AbilityActorInfo.Get(), FGameplayTag(), &Payload, *ASC)) return true;
	}

	AActor* Owner = GetOwner();
	const float Yaw = Target ? (Target->GetActorLocation() - ArenaOrigin).Rotation().Yaw : Owner->GetActorRotation().Yaw;
	Owner->TeleportTo(ArenaOrigin, FRotator(0.f, Yaw, 0.f));
	return false;
}

bool USolarBossBrainComponent::IsReturningHome() const
{
	const UAbilitySystemComponent* ASC = OwnerEntity ? OwnerEntity->GetAbilitySystemComponent() : nullptr;
	const FGameplayAbilitySpec* Spec = ASC && ReturnHomeBlinkHandle.IsValid() ? ASC->FindAbilitySpecFromHandle(ReturnHomeBlinkHandle) : nullptr;
	return Spec && Spec->IsActive();
}

const FSolarBossCycleConfig* USolarBossBrainComponent::GetCurrentCycle() const
{
	const int32 Index = ActiveCycleIndex != INDEX_NONE ? ActiveCycleIndex : CompletedCycles - 1;
	return Config->Cycles.IsValidIndex(Index) ? &Config->Cycles[Index] : nullptr;
}

void USolarBossBrainComponent::SummonMinions(AActor* Target, const int32 Count)
{
	PruneMinions();

	const FSolarBossCycleConfig* Cycle = GetCurrentCycle();
	const bool bFinal = bFinalCycleReached || (Cycle && Cycle == &Config->Cycles.Last());
	int32 Capacity = bFinal ? Config->MaxAliveMinionsFinalCycle : Config->MaxAliveMinions;
	if (Cycle && Cycle->MaxAliveMinionsOverride > 0)
	{
		Capacity = Cycle->MaxAliveMinionsOverride;
	}

	TArray<TSubclassOf<AActor>> Classes = Cycle && Cycle->MinionClassesOverride.Num() > 0
		? Cycle->MinionClassesOverride
		: Config->DefaultMinionClasses;
	Classes.RemoveAll([](const TSubclassOf<AActor>& MinionClass) { return !MinionClass; });

	const int32 ToSpawn = FMath::Min(Count, Capacity - Minions.Num() - PendingSpawns);
	if (ToSpawn <= 0 || Classes.Num() == 0) return;

	const TWeakObjectPtr<AActor> WeakTarget = Target;
	TArray<FVector> UsedLocations;
	int32 Scheduled = 0;
	TArray<int32> ZoneBag;

	for (int32 Index = 0; Index < ToSpawn; ++Index)
	{
		FVector Location;
		if (ZoneBag.Num() == 0)
		{
			for (int32 ZoneIndex = 0; ZoneIndex < ZoneWorldCenters.Num(); ++ZoneIndex) ZoneBag.Add(ZoneIndex);
		}
		int32 ZoneIndex = INDEX_NONE;
		if (ZoneBag.Num() > 0)
		{
			const int32 BagSlot = FMath::RandRange(0, ZoneBag.Num() - 1);
			ZoneIndex = ZoneBag[BagSlot];
			ZoneBag.RemoveAtSwap(BagSlot);
		}
		if (!FindZoneSpawnLocation(ZoneIndex, UsedLocations, Location) && !FindSpawnLocation(UsedLocations, Location)) continue;

		UsedLocations.Add(Location);

		if (Config->SpawnEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Config->SpawnEffect, Location);
		}

		const TSubclassOf<AActor> MinionClass = Classes[FMath::RandRange(0, Classes.Num() - 1)];
		const float Delay = Config->SpawnDelay + Config->SpawnStagger * Scheduled;
		++PendingSpawns;
		++Scheduled;

		if (Delay <= 0.f)
		{
			SpawnMinion(MinionClass, Location, WeakTarget);
			continue;
		}

		FTimerHandle Handle;
		GetWorld()->GetTimerManager().SetTimer(Handle,
			FTimerDelegate::CreateUObject(this, &USolarBossBrainComponent::SpawnMinion, MinionClass, Location, WeakTarget), Delay, false);
	}

	if (Scheduled > 0 && Config->SpawnSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Config->SpawnSound, GetOwner()->GetActorLocation());
	}
}

void USolarBossBrainComponent::SpawnMinion(const TSubclassOf<AActor> MinionClass, FVector Location, const TWeakObjectPtr<AActor> Target)
{
	PendingSpawns = FMath::Max(0, PendingSpawns - 1);
	if (!CanActInWorld() || !MinionClass) return;

	if (const ACharacter* CharacterDefaults = Cast<ACharacter>(MinionClass->GetDefaultObject()))
	{
		Location.Z += CharacterDefaults->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f;
	}

	FRotator Rotation(0.f, GetOwner()->GetActorRotation().Yaw, 0.f);
	if (const AActor* TargetActor = Target.Get())
	{
		Rotation.Yaw = (TargetActor->GetActorLocation() - Location).Rotation().Yaw;
	}

	UActorPoolSubsystem* Pool = GetWorld()->GetSubsystem<UActorPoolSubsystem>();
	AActor* Minion = Pool ? Pool->GetActorFromPool(MinionClass, FTransform(Rotation, Location)) : nullptr;
	if (!Minion) return;

	if (!IsActorAlive(Minion))
	{
		if (UAbilitySystemComponent* MinionASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Minion))
		{
			MinionASC->SetNumericAttributeBase(UVelmaraAttributeSet::GetHealthAttribute(),
				MinionASC->GetNumericAttribute(UVelmaraAttributeSet::GetMaxHealthAttribute()));
		}
	}

	if (Config->bForceMinionsPossessable)
	{
		if (UTotemChargeComponent* ChargeComponent = Minion->FindComponentByClass<UTotemChargeComponent>())
		{
			ChargeComponent->SetRequiresCharge(false);
			ChargeComponent->ActivatePossession(nullptr);
			ChargeComponent->ActivatePossession(nullptr);
		}
	}

	Minions.AddUnique(Minion);
	AssignMinionTarget(Minion, Target.Get());
}

void USolarBossBrainComponent::AssignMinionTarget(const AActor* Minion, AActor* Target)
{
	const APawn* MinionPawn = Cast<APawn>(Minion);
	AAIController* MinionController = MinionPawn ? Cast<AAIController>(MinionPawn->GetController()) : nullptr;
	UBlackboardComponent* Blackboard = MinionController ? MinionController->GetBlackboardComponent() : nullptr;
	if (!Blackboard || !Target) return;

	Blackboard->SetValueAsObject(TEXT("TargetActor"), Target);
}

bool USolarBossBrainComponent::FindSpawnLocation(const TArray<FVector>& UsedLocations, FVector& OutLocation) const
{
	const FVector BossLocation = GetOwner()->GetActorLocation();

	return TryFindSpawnLocation(BossLocation, Config->MinSpawnRadius, Config->MaxSpawnRadius, UsedLocations, OutLocation)
		|| TryFindSpawnLocation(BossLocation, 0.f, Config->MaxSpawnRadius, UsedLocations, OutLocation)
		|| TryFindSpawnLocation(ArenaOrigin, 0.f, Config->MaxSpawnRadius, UsedLocations, OutLocation);
}

bool USolarBossBrainComponent::FindZoneSpawnLocation(const int32 ZoneIndex, const TArray<FVector>& UsedLocations, FVector& OutLocation) const
{
	return ZoneWorldCenters.IsValidIndex(ZoneIndex)
		&& TryFindSpawnLocation(ZoneWorldCenters[ZoneIndex], 0.f, ZoneRadii[ZoneIndex], UsedLocations, OutLocation);
}

bool USolarBossBrainComponent::TryFindSpawnLocation(const FVector& Center, const float MinRadius, const float MaxRadius, const TArray<FVector>& UsedLocations,
	FVector& OutLocation) const
{
	UNavigationSystemV1* NavSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());

	for (int32 Attempt = 0; Attempt < SolarBossBrain::MaxPlacementAttempts; ++Attempt)
	{
		FVector Candidate;

		if (NavSystem)
		{
			FNavLocation NavLocation;
			if (!NavSystem->GetRandomReachablePointInRadius(Center, MaxRadius, NavLocation)) continue;

			Candidate = NavLocation.Location;
			if (FVector::Dist2D(Candidate, Center) < MinRadius) continue;
		}
		else
		{
			const float Distance = FMath::FRandRange(MinRadius, MaxRadius);
			Candidate = Center + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * Distance;
		}

		const bool bTooClose = UsedLocations.ContainsByPredicate([&Candidate](const FVector& Used)
		{
			return FVector::Dist2D(Used, Candidate) < SolarBossBrain::MinSeparationBetweenMinions;
		});
		if (bTooClose) continue;

		OutLocation = Candidate;
		return true;
	}

	return false;
}

bool USolarBossBrainComponent::IsMinionAlive(const AActor* Minion) const
{
	if (!IsActorAlive(Minion) || Minion->IsHidden()) return false;

	const UActorPoolSubsystem* Pool = GetWorld()->GetSubsystem<UActorPoolSubsystem>();
	return !Pool || !Pool->IsActorInPool(Minion);
}

int32 USolarBossBrainComponent::GetAliveMinionCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& Minion : Minions)
	{
		if (IsMinionAlive(Minion.Get())) ++Count;
	}
	return Count;
}

void USolarBossBrainComponent::PruneMinions()
{
	Minions.RemoveAll([this](const TWeakObjectPtr<AActor>& Minion) { return !IsMinionAlive(Minion.Get()); });
}

void USolarBossBrainComponent::CleanupMinions()
{
	if (Config->MinionCleanupOnDeath == ESolarBossMinionCleanup::Keep) return;

	PruneMinions();

	UActorPoolSubsystem* Pool = GetWorld()->GetSubsystem<UActorPoolSubsystem>();
	const TArray<TWeakObjectPtr<AActor>> Remaining = Minions;
	Minions.Reset();

	for (const TWeakObjectPtr<AActor>& WeakMinion : Remaining)
	{
		AActor* Minion = WeakMinion.Get();
		if (!Minion) continue;

		if (const APawn* MinionPawn = Cast<APawn>(Minion); MinionPawn && MinionPawn->IsPlayerControlled()) continue;

		if (Config->MinionCleanupOnDeath == ESolarBossMinionCleanup::Kill && Minion->Implements<UDamageable>())
		{
			FGameplayEventData DeathPayload;
			DeathPayload.EventTag = FGameplayTag::RequestGameplayTag(FName("Event.Death"), false);
			DeathPayload.Instigator = GetOwner();
			DeathPayload.Target = Minion;
			DeathPayload.InstigatorTags.AddTag(FGameplayTag::RequestGameplayTag(FName("Death.Default"), false));

			IDamageable::Execute_MortalDamage(Minion, DeathPayload);
		}
		else if (Pool)
		{
			Pool->ReturnToPool(Minion);
		}
	}
}

FBossDamageParams USolarBossBrainComponent::MakeDamageParams(const float Damage, const FGameplayTag& DamageTypeTag) const
{
	FBossDamageParams Params;
	Params.DamageEffectClass = Config->DamageEffectClass;
	Params.SetByCallerTag = Config->DamageSetByCallerTag;
	Params.Damage = Damage;
	Params.DamageTypeTag = DamageTypeTag;
	Params.CueTag = FGameplayTag::RequestGameplayTag(FName("GameplayCue.Damage.Default"), false);

	if (const FGameplayTag DodgeTag = FVelmaraGameplayTags::Get().State_Dodging; DodgeTag.IsValid())
	{
		Params.ImmunityTags.AddTag(DodgeTag);
	}

	return Params;
}

bool USolarBossBrainComponent::DamageSphere(const FVector& Center, const float Radius, const FBossDamageParams& Params, const bool bSingleTarget) const
{
	AActor* Owner = GetOwner();

	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(Radius), FCollisionQueryParams(SCENE_QUERY_STAT(SolarBossDamageSphere), false, Owner));

	TArray<AActor*> Damaged;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (!Target || Damaged.Contains(Target)) continue;
		if (!UBossSystemLibrary::IsValidBossTarget(Owner, Target, Params.bOnlyPlayerControlled)) continue;
		if (UBossSystemLibrary::IsImmuneToBossHit(Target, Params.ImmunityTags)) continue;

		Damaged.Add(Target);

		const FVector TargetLocation = Target->GetActorLocation();
		const FHitResult Hit(Target, Overlap.GetComponent(), TargetLocation, (TargetLocation - Center).GetSafeNormal());
		UBossSystemLibrary::ApplyBossDamage(Owner, Owner, Target, Params, 1.f, Hit);

		if (bSingleTarget) break;
	}

	return Damaged.Num() > 0;
}

void USolarBossBrainComponent::ApplyShockwave() const
{
	if (Config->ShockwaveDamage <= 0.f || Config->ShockwaveRadius <= 0.f) return;

	DamageSphere(GetOwner()->GetActorLocation(), Config->ShockwaveRadius,
		MakeDamageParams(Config->ShockwaveDamage, FGameplayTag::RequestGameplayTag(FName("Damage.Impact"), false)), false);
}

float USolarBossBrainComponent::GetCounterAdjustedWeight(const FSolarBossAttackConfig& Attack, const bool bCounter) const
{
	return bCounter && Attack.bFavoredForCounter ? Attack.Weight * Config->CounterFavoredWeightMultiplier : Attack.Weight;
}

int32 USolarBossBrainComponent::SelectMeleeAttack(const AActor* Target) const
{
	if (!IsReady() || !Target) return INDEX_NONE;

	const double Now = GetWorld()->GetTimeSeconds();
	const bool bCounter = HasPendingCounterAttack();
	const FVector ToTarget = Target->GetActorLocation() - GetOwner()->GetActorLocation();
	const float Distance = ToTarget.Size2D();
	const float Cos = FVector::DotProduct(GetOwner()->GetActorForwardVector().GetSafeNormal2D(), ToTarget.GetSafeNormal2D());
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cos, -1.f, 1.f)));

	TArray<int32, TInlineAllocator<16>> Candidates;
	float TotalWeight = 0.f;

	for (int32 Index = 0; Index < Config->MeleeAttacks.Num(); ++Index)
	{
		const FSolarBossAttackConfig& Attack = Config->MeleeAttacks[Index];

		if (Attack.Weight <= 0.f || CompletedCycles < Attack.MinCycleIndex) continue;
		if (Distance < Attack.MinDistance || Distance > Attack.MaxDistance || Angle > Attack.MaxAngle) continue;
		if (!bCounter && AttackReadyTimes.IsValidIndex(Index) && Now < AttackReadyTimes[Index]) continue;

		Candidates.Add(Index);
		TotalWeight += GetCounterAdjustedWeight(Attack, bCounter);
	}

	if (Candidates.Num() == 0) return INDEX_NONE;

	float Pick = FMath::FRandRange(0.f, TotalWeight);
	for (const int32 Index : Candidates)
	{
		Pick -= GetCounterAdjustedWeight(Config->MeleeAttacks[Index], bCounter);
		if (Pick <= 0.f) return Index;
	}

	return Candidates.Last();
}

void USolarBossBrainComponent::CommitMeleeAttack(const int32 AttackIndex)
{
	if (!IsReady() || !Config->MeleeAttacks.IsValidIndex(AttackIndex)) return;

	if (AttackReadyTimes.Num() != Config->MeleeAttacks.Num())
	{
		AttackReadyTimes.SetNumZeroed(Config->MeleeAttacks.Num());
	}

	AttackReadyTimes[AttackIndex] = GetWorld()->GetTimeSeconds() + Config->MeleeAttacks[AttackIndex].Cooldown;
}

bool USolarBossBrainComponent::TryMeleeSphereHit(const int32 AttackIndex)
{
	if (!IsReady() || !Config->MeleeAttacks.IsValidIndex(AttackIndex)) return false;

	const FSolarBossAttackConfig& Attack = Config->MeleeAttacks[AttackIndex];
	const FVector Center = GetOwner()->GetActorTransform().TransformPositionNoScale(Attack.HitSphereOffset);

	return DamageSphere(Center, Attack.HitSphereRadius, MakeDamageParams(Attack.BaseDamage, Attack.DamageTypeTag), true);
}

void USolarBossBrainComponent::HandleDeath()
{
	if (bDead) return;

	bDead = true;
	SetInvulnerable(false);
	GetWorld()->GetTimerManager().ClearAllTimersForObject(this);

	PendingCycles.Reset();
	PendingSpawns = 0;
	ActiveCycleIndex = INDEX_NONE;
	bCycleBreakArmed = false;
	bWantsDefensiveDodge = false;
	bNeedsEmergencySummon = false;
	bManualSuperArmor = false;
	bTimedSuperArmor = false;
	CounterAttackUntil = 0.0;
	bComboArmor = false;

	SetMode(ESolarBossMode::Dead);
	SignalEncounterListeners(false);
	for (AActor* Listener : DefeatListeners)
	{
		if (IsValid(Listener) && Listener->Implements<USignalReceiver>())
		{
			ISignalReceiver::Execute_ReceiveSignal(Listener, true, GetOwner());
		}
	}
	CleanupMinions();
	CloseAllCeilingRocks();

	UpdateHealthBar();
	if (Config->HealthBarHideDelay > 0.f)
	{
		FTimerHandle Handle;
		GetWorld()->GetTimerManager().SetTimer(Handle, this, &USolarBossBrainComponent::HideHealthBar, Config->HealthBarHideDelay, false);
	}
	else
	{
		HideHealthBar();
	}

	if (AAIController* Controller = Cast<AAIController>(OwnerEntity->GetController()))
	{
		if (UBrainComponent* BrainLogic = Controller->GetBrainComponent())
		{
			BrainLogic->StopLogic(TEXT("SolarBossDeath"));
		}
		Controller->StopMovement();
	}
}
