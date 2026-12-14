#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Features/SaveSystem/Core/PlayerProgressSaveGame.h"
#include "SaveGameSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameSaved, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameLoaded, bool, bSuccess);

UCLASS()
class TESISUE_API USaveGameSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	static void SerializeProperties(UObject* Object, TArray<uint8>& OutBytes);

	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	static void DeserializeProperties(UObject* Object, const TArray<uint8>& InBytes);

public:
	UFUNCTION(BlueprintCallable, Category = "Save System")
	void SaveGame(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Save System")
	void LoadGame(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Save System")
	void CreateNewGame(int32 SlotIndex, const FString MapName);

	UFUNCTION(BlueprintCallable, Category = "Save System")
	bool DeleteSaveSlot(int32 SlotIndex);

	UFUNCTION(BlueprintPure, Category = "Save System")
	bool DoesSaveGameExist(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Save System")
	int32 GetMostRecentSaveSlot() const;

	UFUNCTION(BlueprintPure, Category = "Save System")
	int32 GetCurrentSlotIndex() const { return CurrentSlotIndex; }

	UFUNCTION(BlueprintPure, Category = "Save System")
	UPlayerProgressSaveGame* LoadSaveSlotObject(int32 SlotIndex) const;

	UFUNCTION(BlueprintCallable, Category = "Save System")
	bool GetSaveSlotInfo(int32 SlotIndex, FString& OutLevelName, FDateTime& OutTimestamp, FString& OutSlotLabel) const;

	UFUNCTION(BlueprintCallable, Category = "Save System")
	void RestoreCurrentLevelState() const;

	void RestorePendingLevelState();

	UPROPERTY(BlueprintAssignable)
	FOnGameSaved OnGameSaved;

	UPROPERTY(BlueprintAssignable)
	FOnGameLoaded OnGameLoaded;

protected:
	UPROPERTY()
	int32 CurrentSlotIndex = -1;

	UPROPERTY()
	UPlayerProgressSaveGame* CurrentSaveGame;

	bool bRestoreOnNextLevel = false;

private:
	void HandleWorldInitializedActors(const UWorld::FActorsInitializedParams& Params);
	void AssignPlacedActorIDs(UWorld* World);
	void DestroyActorsDestroyedBeforeSave(UWorld* World) const;
	void ApplySavedBlueprintPropertiesBeforeBeginPlay(UWorld* World) const;

	FDelegateHandle WorldInitializedActorsHandle;

	TSet<FGuid> PlacedActorIDs;

	FString GetSlotNameFromIndex(int32 SlotIndex) const;

	void SaveLevelActors(UPlayerProgressSaveGame* SaveObject) const;
	void LoadLevelActors(UPlayerProgressSaveGame* SaveObject) const;

	void SavePlayerProgression(UPlayerProgressSaveGame* SaveObject) const;
	void LoadPlayerProgression(const UPlayerProgressSaveGame* SaveObject) const;

	template <typename TComponent>
	TComponent* FindPlayerComponent() const;
};
