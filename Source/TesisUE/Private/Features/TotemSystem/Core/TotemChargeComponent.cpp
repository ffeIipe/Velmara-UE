#include "Features/TotemSystem/Core/TotemChargeComponent.h"

#include "GenericTeamAgentInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Components/MeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "Entities/Entity.h"
#include "Features/TotemSystem/Subsystems/TotemSubsystem.h"
#include "GameFramework/Pawn.h"
#include "Items/OrbBase.h"
#include "Subsystems/OrbsPoolManager.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "UI/Widgets/HUD/VelmaraTotemChargeWidget.h"

UTotemChargeComponent::UTotemChargeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UTotemChargeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!ChargeWidget) return;

	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;

	float Opacity = 0.f;
	if (Pawn)
	{
		const float Distance = FVector::Dist(Pawn->GetActorLocation(), GetOwner()->GetActorLocation());
		Opacity = ChargeDiamondsFadeBand > 0.f
			? FMath::Clamp((ChargeDiamondsVisibleRange - Distance) / ChargeDiamondsFadeBand, 0.f, 1.f)
			: (Distance <= ChargeDiamondsVisibleRange ? 1.f : 0.f);
	}

	ChargeWidget->SetRangeOpacity(Opacity);
}

void UTotemChargeComponent::BeginPlay()
{
	Super::BeginPlay();

	CurrentKills = bStartCharged ? KillsToCharge : 0;

	if (UTotemSubsystem* TotemSubsystem = GetWorld()->GetSubsystem<UTotemSubsystem>())
	{
		TotemSubsystem->RegisterTotem(this);
	}

	CreateChargeDiamonds();
	CreatePossessionHitSphere();

	GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		RefreshPossessionTraceResponse();
		RefreshChargeMaterials();
	}));
}

void UTotemChargeComponent::CreatePossessionHitSphere()
{
	AActor* Owner = GetOwner();
	if (PossessionHitRadius <= 0.f || !Owner || !Owner->GetRootComponent()) return;

	FVector Origin;
	FVector Extent;
	Owner->GetActorBounds(true, Origin, Extent);

	USphereComponent* HitSphere = NewObject<USphereComponent>(Owner, TEXT("PossessionHitSphere"));
	HitSphere->SetSphereRadius(PossessionHitRadius);
	HitSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitSphere->SetCollisionResponseToChannel(PossessionTraceChannel, ECR_Block);
	HitSphere->SetGenerateOverlapEvents(false);
	HitSphere->SetCanEverAffectNavigation(false);
	HitSphere->SetupAttachment(Owner->GetRootComponent());
	HitSphere->RegisterComponent();
	HitSphere->SetWorldLocation(Origin);
}

void UTotemChargeComponent::CreateChargeDiamonds()
{
	AActor* Owner = GetOwner();
	if (!bShowChargeDiamonds || !bRequiresCharge || !Owner || !Owner->GetRootComponent() || GetNetMode() == NM_DedicatedServer) return;

	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController) return;

	ChargeWidget = CreateWidget<UVelmaraTotemChargeWidget>(PlayerController, UVelmaraTotemChargeWidget::StaticClass());
	if (!ChargeWidget) return;

	ChargeWidget->TakeWidget();
	ChargeWidget->SetCharge(CurrentKills, KillsToCharge, false);
	ChargeWidget->SetRangeOpacity(0.f);
	SetComponentTickEnabled(true);

	UWidgetComponent* WidgetComponent = NewObject<UWidgetComponent>(Owner, TEXT("TotemChargeDiamonds"));
	WidgetComponent->SetWidgetSpace(EWidgetSpace::Screen);
	WidgetComponent->SetDrawAtDesiredSize(true);
	WidgetComponent->SetPivot(FVector2D(0.5f, 1.0f));
	WidgetComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WidgetComponent->SetupAttachment(Owner->GetRootComponent());
	WidgetComponent->RegisterComponent();
	WidgetComponent->SetWidget(ChargeWidget);

	FVector Origin, Extent;
	Owner->GetActorBounds(true, Origin, Extent);
	WidgetComponent->SetWorldLocation(FVector(Origin.X, Origin.Y, Origin.Z + Extent.Z + ChargeDiamondsHeightOffset));
}

void UTotemChargeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		if (UTotemSubsystem* TotemSubsystem = World->GetSubsystem<UTotemSubsystem>())
		{
			TotemSubsystem->UnregisterTotem(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

bool UTotemChargeComponent::CanActorBePossessed(const AActor* Actor)
{
	if (!Actor) return false;

	const UTotemChargeComponent* ChargeComponent = Actor->FindComponentByClass<UTotemChargeComponent>();

	return !ChargeComponent || ChargeComponent->IsActivated();
}

bool UTotemChargeComponent::IsCharged() const
{
	return !bRequiresCharge || CurrentKills >= KillsToCharge;
}

float UTotemChargeComponent::GetChargePercent() const
{
	if (!bRequiresCharge) return 1.f;

	return FMath::Clamp(static_cast<float>(CurrentKills) / FMath::Max(KillsToCharge, 1), 0.f, 1.f);
}

bool UTotemChargeComponent::TryAbsorbDeath(AActor* DeadActor)
{
	if (!bRequiresCharge || !DeadActor || DeadActor == GetOwner()) return false;

	if (IsCharged() || CurrentKills + PendingOrbs >= KillsToCharge || IsOwnerPlayerControlled()) return false;

	if (bOnlyCountEnemies && !IsEnemyOfPlayer(DeadActor)) return false;

	const float DistanceSquared = FVector::DistSquared(GetOwner()->GetActorLocation(), DeadActor->GetActorLocation());
	if (DistanceSquared > FMath::Square(ChargeRadius)) return false;

	OnEnemyAbsorbed.Broadcast(DeadActor);

	UOrbsPoolManager* OrbPool = AbsorbOrbClass ? GetWorld()->GetSubsystem<UOrbsPoolManager>() : nullptr;
	AOrbBase* Orb = OrbPool
		? Cast<AOrbBase>(OrbPool->SpawnOrbFromPool(AbsorbOrbClass, DeadActor->GetActorLocation(), FRotator::ZeroRotator, GetOwner()))
		: nullptr;

	if (!Orb)
	{
		AddCharge(1);
		return true;
	}

	++PendingOrbs;
	Orb->OnArrivedNative.AddWeakLambda(this, [this](AActor*)
	{
		PendingOrbs = FMath::Max(PendingOrbs - 1, 0);
		AddCharge(1);
	});
	Orb->LaunchToTarget(GetOwner());

	return true;
}

void UTotemChargeComponent::AddCharge(const int32 Kills)
{
	if (!bRequiresCharge || Kills <= 0) return;

	SetCurrentKills(CurrentKills + Kills);
}

void UTotemChargeComponent::FillCharge()
{
	if (!bRequiresCharge) return;

	SetCurrentKills(KillsToCharge);
}

void UTotemChargeComponent::ConsumeCharge()
{
	if (!bRequiresCharge) return;

	SetCurrentKills(0);
}

void UTotemChargeComponent::SetRequiresCharge(const bool bNewRequiresCharge)
{
	if (bRequiresCharge == bNewRequiresCharge) return;

	const bool bWasCharged = IsCharged();

	bRequiresCharge = bNewRequiresCharge;

	NotifyChargeChanged(bWasCharged);
}

void UTotemChargeComponent::SetCurrentKills(const int32 NewKills)
{
	const int32 ClampedKills = FMath::Clamp(NewKills, 0, KillsToCharge);
	if (ClampedKills == CurrentKills) return;

	const bool bWasCharged = IsCharged();

	CurrentKills = ClampedKills;

	NotifyChargeChanged(bWasCharged);
}

void UTotemChargeComponent::NotifyChargeChanged(const bool bWasCharged)
{
	RefreshPossessionTraceResponse();
	RefreshChargeMaterials();

	if (ChargeWidget)
	{
		ChargeWidget->SetCharge(CurrentKills, KillsToCharge, true);
	}

	OnChargeChanged.Broadcast(CurrentKills, KillsToCharge);

	const bool bIsChargedNow = IsCharged();

	if (!bWasCharged && bIsChargedNow)
	{
		OnFullyCharged.Broadcast();
	}
	else if (bWasCharged && !bIsChargedNow)
	{
		OnChargeConsumed.Broadcast();
	}
}

void UTotemChargeComponent::ActivatePossession(UMaterialInterface* OverlayMaterial)
{
	if (!IsCharged() || !GetOwner()) return;

	const bool bWasActivated = bActivated;
	bActivated = true;

	if (!bWasActivated && ActivationEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, ActivationEffect, GetOwner()->GetActorLocation());
	}

	if (!OverlayMaterial) return;

	TArray<UMeshComponent*> Meshes;
	GetOwner()->GetComponents<UMeshComponent>(Meshes);

	for (UMeshComponent* Mesh : Meshes)
	{
		if (Mesh->IsA<UWidgetComponent>()) continue;

		Mesh->SetOverlayMaterial(OverlayMaterial);
	}
}

bool UTotemChargeComponent::IsOwnerPlayerControlled() const
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());

	return OwnerPawn && OwnerPawn->IsPlayerControlled();
}

bool UTotemChargeComponent::IsEnemyOfPlayer(const AActor* DeadActor) const
{
	const AEntity* DeadEntity = Cast<AEntity>(DeadActor);
	if (!DeadEntity || DeadEntity->IsPlayerControlled()) return false;

	const IGenericTeamAgentInterface* PlayerTeamAgent = Cast<IGenericTeamAgentInterface>(UGameplayStatics::GetPlayerController(this, 0));
	if (!PlayerTeamAgent) return true;

	return DeadEntity->GetTeamId() != PlayerTeamAgent->GetGenericTeamId();
}

void UTotemChargeComponent::RefreshPossessionTraceResponse()
{
	if (!bIgnorePossessionTraceWhileUncharged || !GetOwner()) return;

	const bool bShouldIgnoreTrace = !IsCharged();

	TArray<UPrimitiveComponent*> Primitives;
	GetOwner()->GetComponents<UPrimitiveComponent>(Primitives);

	for (UPrimitiveComponent* Primitive : Primitives)
	{
		const TWeakObjectPtr<UPrimitiveComponent> PrimitiveKey(Primitive);

		if (bShouldIgnoreTrace)
		{
			if (!CachedTraceResponses.Contains(PrimitiveKey))
			{
				CachedTraceResponses.Add(PrimitiveKey, Primitive->GetCollisionResponseToChannel(PossessionTraceChannel));
			}

			Primitive->SetCollisionResponseToChannel(PossessionTraceChannel, ECR_Ignore);
		}
		else if (const TEnumAsByte<ECollisionResponse>* CachedResponse = CachedTraceResponses.Find(PrimitiveKey))
		{
			Primitive->SetCollisionResponseToChannel(PossessionTraceChannel, *CachedResponse);
		}
	}

	if (!bShouldIgnoreTrace)
	{
		CachedTraceResponses.Reset();
	}
}

void UTotemChargeComponent::RefreshChargeMaterials() const
{
	if (ChargeMaterialParameter.IsNone() || !GetOwner()) return;

	TArray<UMeshComponent*> Meshes;
	GetOwner()->GetComponents<UMeshComponent>(Meshes);

	const float ChargePercent = GetChargePercent();

	for (UMeshComponent* Mesh : Meshes)
	{
		if (Mesh->IsA<UWidgetComponent>()) continue;

		Mesh->SetScalarParameterValueOnMaterials(ChargeMaterialParameter, ChargePercent);
	}
}
