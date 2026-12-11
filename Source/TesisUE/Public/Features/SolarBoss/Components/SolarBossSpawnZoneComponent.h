#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "SolarBossSpawnZoneComponent.generated.h"

UCLASS(ClassGroup = (Boss), meta = (BlueprintSpawnableComponent))
class TESISUE_API USolarBossSpawnZoneComponent : public USphereComponent
{
	GENERATED_BODY()

public:
	USolarBossSpawnZoneComponent();
};
