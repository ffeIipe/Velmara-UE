#include "Features/SolarBoss/Data/SolarBossConfigDataAsset.h"

USolarBossConfigDataAsset::USolarBossConfigDataAsset()
{
	DamageSetByCallerTag = FGameplayTag::RequestGameplayTag(FName("Damage"), false);

	FSolarBossCycleConfig First;
	First.HealthThreshold = 0.75f;
	First.MinionCountToSpawn = 2;
	Cycles.Add(First);

	FSolarBossCycleConfig Second;
	Second.HealthThreshold = 0.5f;
	Second.MinionCountToSpawn = 3;
	Cycles.Add(Second);

	FSolarBossCycleConfig Third;
	Third.HealthThreshold = 0.25f;
	Third.MinionCountToSpawn = 4;
	Cycles.Add(Third);
}
