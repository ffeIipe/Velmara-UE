#include "Entities/Entity.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "GenericTeamAgentInterface.h"
#include "MotionWarpingComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TargetingComponent.h"
#include "Features/SaveSystem/Data/SaveTypes.h"
#include "DataAssets/EntityData.h"
#include "DataAssets/Items/Weapons/WeaponData.h"
#include "Entities/WeaponOverlayAnimInstance.h"
#include "Curves/CurveFloat.h"
#include "Features/InventorySystem/Core/InventoryComponent.h"
#include "Features/TotemSystem/Subsystems/TotemSubsystem.h"
#include "Features/ReanimationSystem/GraveSubsystem.h"
#include "GenericPool/Core/ActorPoolSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GAS/VelmaraAbilityInputID.h"
#include "GAS/VelmaraAttributeSet.h"
#include "GAS/VelmaraGameplayAbility.h"
#include "GAS/VelmaraGameplayTags.h"
#include "Interfaces/Weapon/WeaponInterface.h"
#include "Items/OrbBase.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Subsystems/OrbsPoolManager.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "Features/GlobalEffectsSystem/Core/EffectsManager.h"

AEntity::AEntity()
{
	PrimaryActorTick.bCanEverTick = false;

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(false);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UVelmaraAttributeSet>(TEXT("AttributeSet"));
	
	InventoryComponent = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));

	TargetingComponent = CreateDefaultSubobject<UTargetingComponent>(TEXT("Targeting"));

	SpringArmComponent = CreateDefaultSubobject<USpringArmComponent>(TEXT("Spring Arm"));
	SpringArmComponent->SetupAttachment(GetRootComponent());

	CameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	CameraComponent->SetupAttachment(GetSpringArmComponent());

	MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));
}

void AEntity::BeginPlay()
{
	Super::BeginPlay();

	UWeaponOverlayAnimInstance::LinkToCharacter(this, InnateWeaponOverlay, nullptr);

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);

		if (!AbilitySystemComponent->GetSet<UVelmaraAttributeSet>())
		{
			AttributeSet = NewObject<UVelmaraAttributeSet>(this);
			AbilitySystemComponent->AddAttributeSetSubobject(AttributeSet);
		}

		GiveDefaultAbilities();
		InitializeAttributeSet();
	}

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	
	GetSpringArmComponent()->bUsePawnControlRotation = true;
	GetSpringArmComponent()->ProbeSize = 12.f;

	TArray<UPrimitiveComponent*> PrimitiveComponents;
	GetComponents<UPrimitiveComponent>(PrimitiveComponents);
	for (UPrimitiveComponent* Primitive : PrimitiveComponents)
	{
		Primitive->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}

	TArray<USkeletalMeshComponent*> SkeletalMeshComponents;
	GetComponents<USkeletalMeshComponent>(SkeletalMeshComponents);

	for (USkeletalMeshComponent* MeshComponent : SkeletalMeshComponents)
	{
		const int32 MaterialCount = MeshComponent->GetNumMaterials();

		for (int32 MatIndex = 0; MatIndex < MaterialCount; MatIndex++)
		{
			UMaterialInterface* CurrentMaterial = MeshComponent->GetMaterial(MatIndex);
			if (!CurrentMaterial) continue;

			UMaterialInstanceDynamic* DissolveMaterial = UMaterialInstanceDynamic::Create(CurrentMaterial, this);
			DissolveMaterials.Add(DissolveMaterial);
			MeshComponent->SetMaterial(MatIndex, DissolveMaterial);
		}
	}

	if (GetController())
	{
		if (const TScriptInterface<IGenericTeamAgentInterface> TeamAgentInterface = GetController())
		{
			TeamId = TeamAgentInterface->GetGenericTeamId();
		}
	}

}

void AEntity::InitializeComponentsData() const
{
	if (EntityData)
	{
		InventoryComponent->InitializeValues(EntityData->InventoryData);
		
		GetSpringArmComponent()->TargetArmLength = EntityData->SpringArmData.SpringArmLength;
		GetSpringArmComponent()->SocketOffset = EntityData->SpringArmData.SocketOffset;
		GetSpringArmComponent()->bEnableCameraLag = EntityData->SpringArmData.CameraLag;
		GetSpringArmComponent()->CameraLagSpeed = EntityData->SpringArmData.CameraLagSpeed;
		GetSpringArmComponent()->CameraRotationLagSpeed = EntityData->SpringArmData.CameraRotationLagSpeed;

		GetCharacterMovement()->GravityScale = EntityData->CharMoveData.GravityScale;
		GetCharacterMovement()->MaxAcceleration = EntityData->CharMoveData.MaxAcceleration;
		GetCharacterMovement()->MaxWalkSpeed = EntityData->CharMoveData.MaxWalkSpeed;
		GetCharacterMovement()->BrakingDecelerationWalking = EntityData->CharMoveData.BrakingDecelerationWalking;
		GetCharacterMovement()->JumpZVelocity = EntityData->CharMoveData.JumpZVelocity;
		GetCharacterMovement()->AirControl = EntityData->CharMoveData.AirControl;
		GetCharacterMovement()->AirControlBoostMultiplier = EntityData->CharMoveData.AirControlBoostMultiplier;
		GetCharacterMovement()->RotationRate = EntityData->CharMoveData.RotationRate;
		GetCharacterMovement()->MaxJumpApexAttemptsPerSimulation = EntityData->CharMoveData.MaxJumpApexAttemptsPerSimulation;
	}
}

void AEntity::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	
	InitializeComponentsData();
}

void AEntity::ResetForPoolSpawn()
{
	const AEntity* DefaultEntity = GetClass()->GetDefaultObject<AEntity>();
	USkeletalMeshComponent* EntityMesh = GetMesh();
	if (!EntityMesh) return;

	bDying = false;
	if (const AAIController* AIController = Cast<AAIController>(GetController()))
	{
		if (UBrainComponent* Brain = AIController->GetBrainComponent())
		{
			Brain->RestartLogic();
		}
	}
	GetWorldTimerManager().ClearTimer(DeathRagdollTimerHandle);
	GetWorldTimerManager().ClearTimer(DeathDissolveTimerHandle);
	SetMaterialScalar(DissolveParameterName, 0.f);
	SetDissolveEdgeVisible(true);
	StopKnockback();
	EntityMesh->SetSimulatePhysics(false);
	EntityMesh->SetCollisionProfileName(DefaultEntity->GetMesh()->GetCollisionProfileName());
	GetCapsuleComponent()->SetCollisionEnabled(DefaultEntity->GetCapsuleComponent()->GetCollisionEnabled());
	GetCapsuleComponent()->SetCollisionResponseToChannels(DefaultEntity->GetCapsuleComponent()->GetCollisionResponseToChannels());
	EntityMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCharacterMovement()->SetDefaultMovementMode();
	if (UAnimInstance* CurrentAnimInstance = EntityMesh->GetAnimInstance())
	{
		CurrentAnimInstance->Montage_Stop(0.f);
	}

	EntityMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	EntityMesh->SetRelativeTransform(DefaultEntity->GetMesh()->GetRelativeTransform(), false, nullptr, ETeleportType::TeleportPhysics);
	SetActorScale3D(DefaultEntity->GetRootComponent()->GetRelativeScale3D());
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));

	UAnimInstance* AnimInstance = EntityMesh->GetAnimInstance();
	if (EntityData && EntityData->SpawnMontage && AnimInstance)
	{
		AnimInstance->Montage_Play(EntityData->SpawnMontage);
	}
}

void AEntity::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->GetOwnedGameplayTags(TagContainer);
	}
}

UAbilitySystemComponent* AEntity::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AEntity::OnSaveGame_Implementation(FEntitySaveData& OutData)
{
	FMemoryWriter MemWriter(OutData.ByteData);
	FObjectAndNameAsStringProxyArchive Ar(MemWriter, true);
	Ar.ArIsSaveGame = true;
    
	this->Serialize(Ar); 
    
	if (InventoryComponent)
	{
		InventoryComponent->SaveInventory(); 
		InventoryComponent->Serialize(Ar);
	}

	if (AbilitySystemComponent)
	{
		OutData.SavedStats.Add("Health", AbilitySystemComponent->GetNumericAttribute(UVelmaraAttributeSet::GetHealthAttribute()));
		OutData.SavedStats.Add("Shield", AbilitySystemComponent->GetNumericAttribute(UVelmaraAttributeSet::GetShieldAttribute()));
		OutData.SavedStats.Add("Energy", AbilitySystemComponent->GetNumericAttribute(UVelmaraAttributeSet::GetEnergyAttribute()));
	}
}

void AEntity::OnPostGameLoaded_Implementation()
{
	if (!IsPlayerControlled() && AbilitySystemComponent
		&& AbilitySystemComponent->HasAttributeSetForAttribute(UVelmaraAttributeSet::GetHealthAttribute())
		&& AbilitySystemComponent->GetNumericAttribute(UVelmaraAttributeSet::GetHealthAttribute()) <= 0.f)
	{
		ReturnToActorPool();
		return;
	}

	if (InventoryComponent)
	{
		InventoryComponent->ReconstructInventory();
	}
}

void AEntity::OnLoadGame_Implementation(const FEntitySaveData& InData)
{
	FMemoryReader MemReader(InData.ByteData);
	FObjectAndNameAsStringProxyArchive Ar(MemReader, true);
	Ar.ArIsSaveGame = true;

	this->Serialize(Ar); 

	if (InventoryComponent)
	{
		InventoryComponent->Serialize(Ar); 
		InventoryComponent->LoadInventory();
	}

	if (AbilitySystemComponent)
	{
		if (const float* V = InData.SavedStats.Find("Health"))
			AbilitySystemComponent->SetNumericAttributeBase(UVelmaraAttributeSet::GetHealthAttribute(), *V);
		if (const float* V = InData.SavedStats.Find("Shield"))
			AbilitySystemComponent->SetNumericAttributeBase(UVelmaraAttributeSet::GetShieldAttribute(), *V);
		if (const float* V = InData.SavedStats.Find("Energy"))
			AbilitySystemComponent->SetNumericAttributeBase(UVelmaraAttributeSet::GetEnergyAttribute(), *V);
	}

	StopAnimMontage();
}

void AEntity::ReceiveDamage_Implementation(FGameplayEventData DamagePayload)
{
	IDamageable::ReceiveDamage_Implementation(DamagePayload);
}

void AEntity::MortalDamage_Implementation(FGameplayEventData DeathPayload)
{
	IDamageable::MortalDamage_Implementation(DeathPayload);
}

bool AEntity::TryStartAnimatedDeath(const FGameplayEventData& DeathPayload)
{
	if (bDying) return true;
	if (!FrontHitDeath.Animation || !BackHitDeath.Animation) return false;

	bDying = true;
	StopKnockback();
	EndJuggle();

	const AActor* Attacker = DeathPayload.Instigator.Get();
	const FVector AttackerLocation = Attacker ? Attacker->GetActorLocation() : GetActorLocation() + GetActorForwardVector();
	const bool bHitFromFront = FVector::DotProduct(AttackerLocation - GetActorLocation(), GetActorForwardVector()) >= 0.f;
	const FEntityDeathAnim& Death = bHitFromFront ? FrontHitDeath : BackHitDeath;

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (GetCharacterMovement()->IsFalling() || !AnimInstance
		|| !AnimInstance->PlaySlotAnimationAsDynamicMontage(Death.Animation, DeathSlotName, 0.15f, 0.f, Death.PlayRate, 1, -1.f, Death.StartTime))
	{
		StartDeathRagdoll();
		return true;
	}

	GetCharacterMovement()->StopMovementImmediately();
	GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);

	if (DeathPayload.InstigatorTags.HasAny(HeavyDeathTags))
	{
		BeginKnockback(AttackerLocation, HeavyDeathPushDistance, HeavyDeathPushDuration, nullptr);
	}

	const float RagdollDelay = FMath::Max((Death.RagdollTime - Death.StartTime) / Death.PlayRate, KINDA_SMALL_NUMBER);
	GetWorldTimerManager().SetTimer(DeathRagdollTimerHandle, this, &AEntity::StartDeathRagdoll, RagdollDelay, false);
	return true;
}

void AEntity::StartDeathRagdoll()
{
	StopKnockback();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	USkeletalMeshComponent* EntityMesh = GetMesh();
	EntityMesh->SetCollisionProfileName(TEXT("Ragdoll"));
	EntityMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	EntityMesh->SetSimulatePhysics(true);

	for (FBodyInstance* Body : EntityMesh->Bodies)
	{
		if (!Body || !Body->IsValidBodyInstance()) continue;

		Body->LinearDamping = RagdollLinearDamping;
		Body->AngularDamping = RagdollAngularDamping;
		Body->UpdateDampingProperties();
		Body->SetMaxDepenetrationVelocity(RagdollMaxSpeed);
		Body->SetLinearVelocity(Body->GetUnrealWorldVelocity().GetClampedToMaxSize(RagdollMaxSpeed), false);
	}
}

namespace
{
	constexpr float DeathDissolveUpdateInterval = 1.f / 60.f;
}

void AEntity::StartDeathDissolve()
{
	DeathDissolveElapsed = 0.f;
	SetDissolveEdgeVisible(false);
	GetWorldTimerManager().SetTimer(DeathDissolveTimerHandle, this, &AEntity::UpdateDeathDissolve, DeathDissolveUpdateInterval, true);
}

void AEntity::UpdateDeathDissolve()
{
	DeathDissolveElapsed += DeathDissolveUpdateInterval;

	const float Alpha = FMath::Clamp(DeathDissolveElapsed / DeathDissolveDuration, 0.f, 1.f);
	SetMaterialScalar(DissolveParameterName, Alpha);

	if (Alpha >= 1.f)
	{
		GetWorldTimerManager().ClearTimer(DeathDissolveTimerHandle);
		ReturnToActorPool();
	}
}

void AEntity::ReturnToActorPool()
{
	GetMesh()->SetSimulatePhysics(false);

	if (UActorPoolSubsystem* Pool = GetWorld()->GetSubsystem<UActorPoolSubsystem>())
	{
		Pool->ReturnToPool(this);
	}
	else
	{
		Destroy();
	}
}

void AEntity::EnsureReturnToPoolAfterDeath(const float Delay)
{
	if (GetWorldTimerManager().IsTimerActive(DeathDissolveTimerHandle)) return;

	GetWorldTimerManager().SetTimer(DeathDissolveTimerHandle, this, &AEntity::ReturnToActorPool, FMath::Max(Delay, KINDA_SMALL_NUMBER), false);
}

void AEntity::SpawnDeathOrbs()
{
	if (DeathOrbDrops.IsEmpty() || IsPlayerControlled()) return;

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	AActor* Player = PlayerController ? PlayerController->GetPawn() : nullptr;
	UOrbsPoolManager* OrbPool = GetWorld()->GetSubsystem<UOrbsPoolManager>();
	if (!Player || Player == this || !OrbPool) return;

	const IGenericTeamAgentInterface* PlayerTeam = Cast<IGenericTeamAgentInterface>(PlayerController);
	if (PlayerTeam && PlayerTeam->GetGenericTeamId() == GetTeamId()) return;

	for (const FEntityOrbDrop& Drop : DeathOrbDrops)
	{
		for (int32 i = 0; i < Drop.Count; ++i)
		{
			const FVector Offset(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(40.f, 120.f));
			if (AOrbBase* Orb = Cast<AOrbBase>(OrbPool->SpawnOrbFromPool(Drop.OrbClass, GetActorLocation() + Offset, FRotator::ZeroRotator, this)))
			{
				Orb->LaunchToTarget(Player);
			}
		}
	}
}

void AEntity::HaltAIBehavior()
{
	AAIController* AIController = Cast<AAIController>(GetController());
	if (!AIController) return;

	if (UBrainComponent* Brain = AIController->GetBrainComponent())
	{
		Brain->StopLogic(TEXT("EntityDeath"));
	}
	AIController->StopMovement();
	AIController->ClearFocus(EAIFocusPriority::Gameplay);

	AbilitySystemComponent->CancelAllAbilities();
	StopAnimMontage();
	SetWeaponCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AEntity::NotifyDeathToWorld()
{
	HaltAIBehavior();
	SpawnDeathOrbs();

	if (bDissolveOnDeath && !IsPlayerControlled())
	{
		GetWorldTimerManager().SetTimer(DeathDissolveTimerHandle, this, &AEntity::StartDeathDissolve, FMath::Max(DeathDissolveDelay, KINDA_SMALL_NUMBER), false);
	}

	if (UTotemSubsystem* TotemSubsystem = GetWorld()->GetSubsystem<UTotemSubsystem>())
	{
		TotemSubsystem->NotifyEntityDied(this);
	}

	if (UGraveSubsystem* GraveSubsystem = GetWorld()->GetSubsystem<UGraveSubsystem>())
	{
		GraveSubsystem->RecordDeath(this);
	}
}

TScriptInterface<IPickable> AEntity::GetCurrentItem() const
{
	return GetInventoryComponent()->GetCurrentWeapon();
}

FGameplayTag AEntity::GetDirectionalReact(const FVector& ImpactPoint)
{
	const FVector Forward = GetActorForwardVector();
	const FVector ToHit = (ImpactPoint - GetActorLocation()).GetSafeNormal();

	const double CosAngle = FVector::DotProduct(Forward, ToHit);

	double Angle = FMath::Acos(CosAngle);

	Angle = FMath::RadiansToDegrees(Angle);

	if (const FVector CrossProduct = FVector::CrossProduct(Forward, ToHit); CrossProduct.Z < 0)
	{
		Angle *= -1.f;
	}

	FName Section("Damage.Default.FromBack");

	if (Angle >= -45.f && Angle < 45.f)
	{
		Section = FName("Damage.Default.FromFront");
	}

	else if (Angle >= -135.f && Angle < -45.f)
	{
		Section = FName("Damage.Default.FromLeft");
	}

	else if (Angle >= 45.f && Angle < 135.f)
	{
		Section = FName("Damage.Default.FromRight");
	}

	return FGameplayTag::RequestGameplayTag(Section);
}

bool AEntity::IsEquipped() const
{
	if (!AbilitySystemComponent) return false;

	const bool bIsEquipped = AbilitySystemComponent->HasMatchingGameplayTag(FGameplayTag::RequestGameplayTag(FName("Weapon")));

	return bIsEquipped;
}

bool AEntity::IsInAir()
{
	if (!GetCharacterMovementComponent()) return false;
	
	const bool bIsInAir = GetCharacterMovementComponent()->MovementMode == MOVE_Flying
	|| GetCharacterMovementComponent()->MovementMode == MOVE_Falling;

	return bIsInAir;
}

bool AEntity::IsBlocking() const
{
	if (!AbilitySystemComponent) return false;

	const bool bIsBlocking = AbilitySystemComponent->HasMatchingGameplayTag(FVelmaraGameplayTags::Get().State_Blocking);
	
	return bIsBlocking;
}

bool AEntity::CanBeFinished()
{
	const float HealthPercentage = FMath::Clamp(AttributeSet->GetHealth(), 0.f, 1.f);
	
	const bool bHasReachedLowHealth = HealthPercentage <= .4f;

	if (bHasReachedLowHealth)
	{
		if (OnCanBeFinished.IsBound()) OnCanBeFinished.Broadcast();
	}
	
	return bHasReachedLowHealth;
}

bool AEntity::IsLaunchable() const
{
	return !IsShielded();
}

void AEntity::SetWeaponCollisionEnabled(const ECollisionEnabled::Type CollisionEnabled)
{
	if (GetCurrentItem())
	{
		if (const TScriptInterface<IWeaponInterface> Weapon = GetCurrentItem().GetObject())
		{
			Weapon->SetWeaponCollisionEnabled(CollisionEnabled);
			
			if (CollisionEnabled != ECollisionEnabled::NoCollision)
			{
				Weapon->ClearIgnoreActors();
			}
		}
	}
}

void AEntity::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (const IGenericTeamAgentInterface* TeamAgent = Cast<IGenericTeamAgentInterface>(NewController); TeamAgent && NewController->IsPlayerController())
	{
		TeamId = TeamAgent->GetGenericTeamId();
	}

	if (TargetingComponent)
	{
		TargetingComponent->RefreshOwnerController();
	}

	if (NewController && NewController->IsPlayerController() && SpringArmComponent)
	{
		SpringArmComponent->bUsePawnControlRotation = true;
		GEngine->Exec(GetWorld(), TEXT("r.SetNearClipPlane 2"));
	}
}

bool AEntity::IsHostile(const AEntity* OtherEntity) const
{
	if (!OtherEntity) return false;
	return TeamId != OtherEntity->TeamId;
}

void AEntity::SetTeam(const ETeamAttitude::Type NewTeam)
{
	TeamId = NewTeam;
	
	if (const TScriptInterface<IGenericTeamAgentInterface> TeamAgent = GetController())
	{
		if (TeamAgent)
		{
			TeamAgent->SetGenericTeamId(NewTeam);
		}
	}
	else if (GEngine) GEngine->AddOnScreenDebugMessage(INDEX_NONE, 10.f, FColor::Red, "Failed to Get Controller.");
}

void AEntity::SetTeamId(const int NewTeamIndex)
{
	TeamId = NewTeamIndex;
}

void AEntity::InitializeAttributeSet()
{
	if (AbilitySystemComponent && DefaultAttributeEffect)
	{
		FGameplayEffectContextHandle ContextHandle = AbilitySystemComponent->MakeEffectContext();
		ContextHandle.AddSourceObject(this);

		const FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(DefaultAttributeEffect, 1.f, ContextHandle);

		if (GEngine) GEngine->AddOnScreenDebugMessage(INDEX_NONE, 3.f, FColor::Red, "Default Attributes Set");
		
		if (SpecHandle.IsValid())
		{
			AbilitySystemComponent->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), AbilitySystemComponent);
		}
	}
}

void AEntity::GiveDefaultAbilities()
{
	if (!AbilitySystemComponent || !HasAuthority()) return;

	if (!EntityData) return;
	
	for (const auto Ability : EntityData->DefaultAbilities)
	{
		if (Ability)
		{
			EVelmaraAbilityInputID InputID = Ability.GetDefaultObject()->AbilityInputID;
			FGameplayAbilitySpec Spec(Ability, 1, static_cast<int32>(InputID), this);
			FGameplayAbilitySpecHandle Handle = AbilitySystemComponent->GiveAbility(Spec);

			GrantedAbilityHandles.Add(Handle);
		}
	}
}

bool AEntity::IsAlive() const
{
	if (!AbilitySystemComponent || bDying) return false;

	const bool bIsNotMarkedDead = !AbilitySystemComponent->HasMatchingGameplayTag(FGameplayTag::RequestGameplayTag("State.Dead"));

	return bIsNotMarkedDead;
}

bool AEntity::IsShielded() const
{
	if (!AbilitySystemComponent) return false;
	
	const bool bHasShield = AttributeSet && AttributeSet->GetShield() > 0.0f;
	const bool bIsNotMarkedUnshielded = !AbilitySystemComponent->HasMatchingGameplayTag(FVelmaraGameplayTags::Get().State_Shielded);

	return bHasShield && bIsNotMarkedUnshielded;
}

bool AEntity::HasEnergy() const
{
	if (!AbilitySystemComponent) return false;

	const bool bHasEnergy = AttributeSet && AttributeSet->GetEnergy() > 0.0f;

	return bHasEnergy;
}

bool AEntity::IsStunned() const
{
	if (!AbilitySystemComponent) return false;

	const bool bIsStunned = AbilitySystemComponent->HasMatchingGameplayTag(FVelmaraGameplayTags::Get().State_Stunned);

	return bIsStunned;
}

void AEntity::OnBodyPartOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this || SweepResult.GetActor() == this) return;

	if (IgnoreActors.Contains(SweepResult.GetActor())) return;

	IgnoreActors.Add(SweepResult.GetActor());
	IgnoreActors.Add(this);

	if (const AEntity* TargetEntity = Cast<AEntity>(OtherActor))
	{
		if (!TargetEntity->IsAlive() || !IsHostile(TargetEntity)) return;
	}

	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OtherActor);
	if (!TargetASC) return;
		
	if (EntityData && EntityData->UnarmedDamageEffectSpecClass)
	{
		FGameplayEffectContextHandle Context = GetAbilitySystemComponent()->MakeEffectContext();
		Context.AddHitResult(SweepResult);

		FGameplayEffectSpecHandle DamageEffectSpecHandle = GetAbilitySystemComponent()->MakeOutgoingSpec(
		EntityData->UnarmedDamageEffectSpecClass, 
		1.0f, 
		Context
		);

		if (DamageEffectSpecHandle.IsValid())
		{
			DamageEffectSpecHandle.Data.Get()->AddDynamicAssetTag(EntityData->UnarmedDamageTag);

			DamageEffectSpecHandle.Data.Get()->SetSetByCallerMagnitude(
				FGameplayTag::RequestGameplayTag(FName("Damage")),
				-EntityData->UnarmedDamage
			);
		}
			
		GetAbilitySystemComponent()->ApplyGameplayEffectSpecToTarget(
			*DamageEffectSpecHandle.Data.Get(),
			TargetASC
		);

		FGameplayCueParameters CueParameters;
		CueParameters.Location = SweepResult.ImpactPoint;
		CueParameters.Normal = SweepResult.ImpactNormal;
		CueParameters.Instigator = this;

		TargetASC->ExecuteGameplayCue(EntityData->UnarmedGameplayCueTag, CueParameters);
	}
}

void AEntity::ActivateBodyHitbox(const FName ComponentTag, FGameplayTag DamageType)
{
	for (UActorComponent* Comp : GetComponents())
	{
		if (Comp->ComponentHasTag(ComponentTag))
		{
			if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Comp))
			{
				
				Prim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				Prim->IgnoreActorWhenMoving(this, true);
			}
		}
	}
}

void AEntity::DeactivateBodyHitbox(const FName ComponentTag) const
{
	for (UActorComponent* Comp : GetComponents())
	{
		if (Comp->ComponentHasTag(ComponentTag))
		{
			if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Comp))
			{
				Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
	}
}

namespace
{
	constexpr float HitFlashUpdateInterval = 1.f / 60.f;
}

void AEntity::HitFlash(const float Duration, const float Amount)
{
	if (!UEffectsManager::IsGameFeelEnabled()) return;

	HitFlashPeakAmount = Amount;
	HitFlashDuration = FMath::Max(Duration, KINDA_SMALL_NUMBER);
	HitFlashElapsed = 0.f;

	SetHitFlashAmount(Amount);
	GetWorldTimerManager().SetTimer(HitFlashTimerHandle, this, &AEntity::UpdateHitFlash, HitFlashUpdateInterval, true);
}

void AEntity::UpdateHitFlash()
{
	HitFlashElapsed += HitFlashUpdateInterval;

	const float Alpha = HitFlashElapsed / HitFlashDuration;
	if (Alpha >= 1.f)
	{
		DeactivateHitFlash();
		return;
	}

	SetHitFlashAmount(HitFlashPeakAmount * FMath::Square(1.f - Alpha));
}

void AEntity::DeactivateHitFlash()
{
	GetWorldTimerManager().ClearTimer(HitFlashTimerHandle);
	SetHitFlashAmount(0.f);
}

void AEntity::SetHitFlashAmount(const float Amount)
{
	SetMaterialScalar(FName("HitFlashAmount"), Amount);
}

void AEntity::SetDissolveEdgeVisible(const bool bVisible)
{
	for (UMaterialInstanceDynamic* DissolveMaterial : DissolveMaterials)
	{
		if (!DissolveMaterial) continue;

		FLinearColor EdgeColor = FLinearColor::Black;
		if (bVisible && DissolveMaterial->Parent)
		{
			DissolveMaterial->Parent->GetVectorParameterValue(FHashedMaterialParameterInfo(DissolveEdgeColorParameterName), EdgeColor);
		}
		DissolveMaterial->SetVectorParameterValue(DissolveEdgeColorParameterName, EdgeColor);
	}
}

void AEntity::SetMaterialScalar(const FName ParameterName, const float Value)
{
	for (UMaterialInstanceDynamic* DissolveMaterial : DissolveMaterials)
	{
		if (DissolveMaterial)
		{
			DissolveMaterial->SetScalarParameterValue(ParameterName, Value);
		}
	}
}

namespace
{
	constexpr float KnockbackUpdateInterval = 1.f / 60.f;
}

void AEntity::ApplyKnockback(const FVector& AttackerLocation, const FWeaponKnockback& Knockback)
{
	if (bKnockbackResistant || Knockback.Distance <= 0.f) return;
	if (!IsAlive() || IsBlocking() || IsShielded() || GetCharacterMovement()->IsFalling()) return;

	BeginKnockback(AttackerLocation, Knockback.Distance, Knockback.Duration, Knockback.ProgressCurve);
}

void AEntity::BeginKnockback(const FVector& AttackerLocation, const float Distance, const float Duration, UCurveFloat* ProgressCurve)
{
	FVector Direction = (GetActorLocation() - AttackerLocation).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = -GetActorForwardVector().GetSafeNormal2D();
	}

	KnockbackDirection = Direction;
	KnockbackDistance = Distance;
	KnockbackDuration = FMath::Max(Duration, KINDA_SMALL_NUMBER);
	KnockbackCurve = ProgressCurve;
	KnockbackElapsed = 0.f;

	GetWorldTimerManager().SetTimer(KnockbackTimerHandle, this, &AEntity::UpdateKnockback, KnockbackUpdateInterval, true);
}

void AEntity::UpdateKnockback()
{
	const float PreviousAlpha = KnockbackElapsed / KnockbackDuration;
	KnockbackElapsed += KnockbackUpdateInterval;
	const float Alpha = FMath::Min(KnockbackElapsed / KnockbackDuration, 1.f);

	const float Step = EvaluateKnockbackProgress(Alpha) - EvaluateKnockbackProgress(PreviousAlpha);
	AddActorWorldOffset(KnockbackDirection * KnockbackDistance * Step, true);

	if (Alpha >= 1.f || GetCharacterMovement()->IsFalling())
	{
		StopKnockback();
	}
}

void AEntity::StopKnockback()
{
	GetWorldTimerManager().ClearTimer(KnockbackTimerHandle);
}

void AEntity::StartJuggle(const float HoverDuration)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement || !IsAlive()) return;

	JuggleRemaining = HoverDuration > 0.f ? HoverDuration : DefaultJuggleDuration;
	bJuggleEndsWithAbility = false;

	if (!bJuggled)
	{
		bJuggled = true;
		JuggleSavedGravityScale = EntityData ? EntityData->CharMoveData.GravityScale : Movement->GravityScale;
		GetWorldTimerManager().SetTimer(JuggleTimerHandle, this, &AEntity::UpdateJuggle, KnockbackUpdateInterval, true);
	}

	Movement->GravityScale = 0.f;
	Movement->Velocity = FVector::ZeroVector;
	Movement->SetMovementMode(MOVE_Falling);
}

void AEntity::StartAttackHover()
{
	const UGameplayAbility* AttackAbility = AbilitySystemComponent ? AbilitySystemComponent->GetAnimatingAbility() : nullptr;
	if (!AttackAbility) return;

	StartJuggle();
	bJuggleEndsWithAbility = true;
	JuggleSustainAbility = AttackAbility;
}

void AEntity::OnDamageReceived()
{
	if (IsInAir() || bJuggled)
	{
		StartJuggle(AirHitStunDuration);
	}
}

void AEntity::UpdateJuggle()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement || !IsAlive())
	{
		EndJuggle();
		return;
	}

	const bool bSustainEnded = bJuggleEndsWithAbility && AbilitySystemComponent
		&& AbilitySystemComponent->GetAnimatingAbility() != JuggleSustainAbility.Get();

	JuggleRemaining -= KnockbackUpdateInterval;
	if (JuggleRemaining <= 0.f || bSustainEnded)
	{
		EndJuggle();
		return;
	}

	if (Movement->MovementMode == MOVE_None || Movement->MovementMode == MOVE_Flying)
	{
		Movement->SetMovementMode(MOVE_Falling);
	}

	Movement->GravityScale = 0.f;
}

void AEntity::EndJuggle()
{
	GetWorldTimerManager().ClearTimer(JuggleTimerHandle);

	if (!bJuggled) return;

	bJuggled = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->GravityScale = JuggleSavedGravityScale;
		if (Movement->MovementMode == MOVE_None || Movement->MovementMode == MOVE_Flying)
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
	}
}

float AEntity::EvaluateKnockbackProgress(const float Alpha) const
{
	if (KnockbackCurve)
	{
		return KnockbackCurve->GetFloatValue(Alpha);
	}

	return 1.f - FMath::Square(1.f - Alpha);
}