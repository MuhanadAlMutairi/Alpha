#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OmegaCharacter.generated.h"

class UCameraComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class UOmegaArsenal;
class UOmegaHandsComponent;
class USkeletalMeshComponent;
class USoundBase;
struct FInputActionValue;

UCLASS()
class ALPHA_API AOmegaCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AOmegaCharacter();
	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* InstigatorController, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Combat")
	UOmegaArsenal* GetArsenal() const { return Arsenal; }

	UFUNCTION(BlueprintPure, Category = "Combat")
	float GetHealth() const { return Health; }

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartSprint();
	void StopSprint();
	void Interact();
	void RestartEncounter();

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UOmegaArsenal> Arsenal;

	UPROPERTY(VisibleAnywhere, Category = "Presentation")
	TObjectPtr<UOmegaHandsComponent> Hands;

	UPROPERTY()
	TObjectPtr<USoundBase> FirstHitVoice;

	bool bPlayedFirstHitVoice = false;
	float Health = 100.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float SprintSpeed = 850.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float MouseSensitivity = 0.30f;

	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0.0"))
	float InteractionRange = 325.0f;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> InputMapping;

	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
	float WalkSpeed = 0.0f;
};
