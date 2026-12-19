#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "OmegaCombatHUD.generated.h"

UCLASS()
class ALPHA_API AOmegaCombatHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
