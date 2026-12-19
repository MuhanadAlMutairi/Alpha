#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OmegaInteractable.generated.h"

UCLASS(Abstract, Blueprintable)
class ALPHA_API AOmegaInteractable : public AActor
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
	void OnInteract(APawn* InteractingPawn);
};
