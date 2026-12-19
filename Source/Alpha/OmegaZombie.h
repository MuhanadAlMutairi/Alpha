#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OmegaZombie.generated.h"

class UAnimSequence;
class USoundAttenuation;
class USoundBase;

UCLASS()
class ALPHA_API AOmegaZombie : public ACharacter
{
	GENERATED_BODY()

public:
	AOmegaZombie();

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Zombie")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Zombie")
	bool IsDead() const { return Health <= 0.0f; }

protected:
	virtual void BeginPlay() override;

private:
	bool CanSee(const APawn& Target) const;
	bool HasClearPath(const FVector& Direction, const APawn& Target) const;
	FVector ChooseDirection(const FVector& Direction, const APawn& Target) const;
	void PlayPose(UAnimSequence* Sequence, bool bLoop);
	void Vocalize(USoundBase* Sound, float Volume);
	void Die();

	UPROPERTY(EditDefaultsOnly, Category = "Zombie", meta = (ClampMin = "1"))
	float MaxHealth = 90.0f;

	UPROPERTY(EditAnywhere, Category = "Zombie", meta = (ClampMin = "100"))
	float DetectionRange = 1250.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Zombie", meta = (ClampMin = "0"))
	float AttackRange = 135.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Zombie", meta = (ClampMin = "0"))
	float AttackDamage = 18.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Zombie", meta = (ClampMin = "0.05"))
	float AttackWindup = 0.50f;

	UPROPERTY(EditDefaultsOnly, Category = "Zombie", meta = (ClampMin = "0.05"))
	float AttackRecovery = 0.70f;

	UPROPERTY(EditDefaultsOnly, Category = "Zombie|Animation")
	TObjectPtr<UAnimSequence> IdleAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Zombie|Animation")
	TObjectPtr<UAnimSequence> WalkAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Zombie|Animation")
	TObjectPtr<UAnimSequence> AttackAnimation;

	UPROPERTY(EditDefaultsOnly, Category = "Zombie|Animation")
	TObjectPtr<UAnimSequence> DeathAnimation;

	UPROPERTY()
	TObjectPtr<UAnimSequence> HitAnimation;

	UPROPERTY()
	TObjectPtr<USoundBase> AlertVoice;

	UPROPERTY()
	TObjectPtr<USoundBase> AttackVoice;

	UPROPERTY()
	TObjectPtr<USoundBase> DeathVoice;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> VoiceAttenuation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> CurrentAnimation;

	float Health = 90.0f;
	float WindupRemaining = 0.0f;
	float RecoveryRemaining = 0.0f;
	float HitPause = 0.0f;
	double LastHitReaction = -1.0;
	bool bAlerted = false;
	bool bHasLastSeenPosition = false;
	FVector LastSeenPosition = FVector::ZeroVector;
};
