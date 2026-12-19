#include "OmegaGameMode.h"

#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "OmegaCombatHUD.h"
#include "OmegaCharacter.h"
#include "OmegaZombie.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AOmegaGameMode::AOmegaGameMode()
{
	DefaultPawnClass = AOmegaCharacter::StaticClass();
	HUDClass = AOmegaCombatHUD::StaticClass();
	static const ConstructorHelpers::FObjectFinder<USoundBase> Brief(TEXT("/Game/Omega/Audio/OW_FoundryBrief.OW_FoundryBrief"));
	static const ConstructorHelpers::FObjectFinder<USoundBase> Clear(TEXT("/Game/Omega/Audio/OW_FoundryClear.OW_FoundryClear"));
	BriefVoice = Brief.Object;
	ClearVoice = Clear.Object;
}

void AOmegaGameMode::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<AOmegaZombie> Zombie(GetWorld()); Zombie; ++Zombie)
	{
		Encounter.Add(*Zombie);
	}
	bHasEncounter = !Encounter.IsEmpty();
	if (bHasEncounter)
	{
		FTimerHandle BriefTimer;
		GetWorldTimerManager().SetTimer(BriefTimer, this, &AOmegaGameMode::BriefPlayer, 1.1f);
	}
}

int32 AOmegaGameMode::GetRemainingInfected() const
{
	if (!bHasEncounter)
	{
		return INDEX_NONE;
	}

	int32 Count = 0;
	for (const TWeakObjectPtr<AOmegaZombie>& Entry : Encounter)
	{
		const AOmegaZombie* Zombie = Entry.Get();
		if (Zombie && !Zombie->IsDead())
		{
			++Count;
		}
	}
	return Count;
}

void AOmegaGameMode::BriefPlayer()
{
	PlayRadio(BriefVoice, NSLOCTEXT("Omega", "BriefVoice", "Foundry control. Three infected remain in fabrication. Clear the floor."));
}

void AOmegaGameMode::NotifyZombieDefeated()
{
	if (!bAnnouncedClear && GetRemainingInfected() == 0)
	{
		bAnnouncedClear = true;
		PlayRadio(ClearVoice, NSLOCTEXT("Omega", "ClearVoice", "Foundry control. Fabrication is clear. Good work."));
	}
}

void AOmegaGameMode::PlayRadio(USoundBase* Sound, FText Caption)
{
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound, 0.77f);
		RadioCaption = MoveTemp(Caption);
		CaptionEndsAt = GetWorld()->GetTimeSeconds() + Sound->GetDuration() + 0.25;
	}
}

FText AOmegaGameMode::GetRadioCaption() const
{
	return GetWorld()->GetTimeSeconds() < CaptionEndsAt ? RadioCaption : FText::GetEmpty();
}
