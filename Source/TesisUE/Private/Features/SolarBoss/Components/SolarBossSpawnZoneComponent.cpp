#include "Features/SolarBoss/Components/SolarBossSpawnZoneComponent.h"

USolarBossSpawnZoneComponent::USolarBossSpawnZoneComponent()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	InitSphereRadius(300.f);
	ShapeColor = FColor::Orange;
	bHiddenInGame = true;
}
