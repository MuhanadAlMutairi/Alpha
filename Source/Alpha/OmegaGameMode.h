#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "OmegaGameMode.generated.h"

class AOmegaZombie;
class USoundBase;

UCLASS()
class ALPHA_API AOmegaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AOmegaGameMode();

	UFUNCTION(BlueprintPure, Category = "Encounter")
	int32 GetRemainingInfected() const;
	FText GetRadioCaption() const;
	void NotifyZombieDefeated();

protected:
	virtual void BeginPlay() override;

private:
	void BriefPlayer();
	void PlayRadio(USoundBase* Sound, FText Caption);

	TArray<TWeakObjectPtr<AOmegaZombie>> Encounter;
	UPROPERTY()
	TObjectPtr<USoundBase> BriefVoice;
	UPROPERTY()
	TObjectPtr<USoundBase> ClearVoice;
	FText RadioCaption;
	double CaptionEndsAt = 0.0;
	bool bHasEncounter = false;
	bool bAnnouncedClear = false;
};
