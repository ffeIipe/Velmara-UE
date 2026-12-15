#include "Features/InventorySystem/Items/Weapon.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"

void AWeapon::SetDamageType_Implementation(const FGameplayTag& DamageTag, const FGameplayTag& CueTag)
{
	if (DamageTag == FGameplayTag::EmptyTag)
	{
		CurrentDamageTag = FGameplayTag::RequestGameplayTag("Damage.Default");
		CurrentCueTag = FGameplayTag::RequestGameplayTag("GameplayCue.Damage.Default");
	}
	else
	{
		CurrentCueTag = CueTag;
		CurrentDamageTag = DamageTag; 	
	}
}

void AWeapon::SetDamageEffectSpec(const FGameplayEffectSpecHandle& InSpecHandle)
{
	DamageEffectSpecHandle = InSpecHandle;
}

void AWeapon::OnEnteredInventory_Implementation(AActor* NewOwner)
{
	Super::OnEnteredInventory_Implementation(NewOwner);

	LastHolder = NewOwner;
	Equip();
}

void AWeapon::FellOutOfWorld(const UDamageType& DamageType)
{
	const APawn* Holder = Cast<APawn>(LastHolder.Get());
	if (!Holder || Holder->IsPlayerControlled())
	{
		Super::FellOutOfWorld(DamageType);
		return;
	}

	ItemMesh->SetSimulatePhysics(false);
	SetActorLocation(Holder->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
}

void AWeapon::OnRemovedFromInventory_Implementation()
{
	Super::OnRemovedFromInventory_Implementation();

	Holster();
}

void AWeapon::Equip()
{
	if (USkeletalMeshComponent* SkeletalMesh = Cast<ACharacter>(GetOwner())->GetMesh())
	{
		AttachMeshToSocket(SkeletalMesh, GetEquipSocketName());
		OnWeaponEquipped();
	}
}

void AWeapon::Holster()
{
	if (USkeletalMeshComponent* SkeletalMesh = Cast<ACharacter>(GetOwner())->GetMesh())
	{
		AttachMeshToSocket(SkeletalMesh, FName("RightClavicleSocket"));
		OnWeaponHolstered();
	}
}