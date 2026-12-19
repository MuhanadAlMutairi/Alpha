#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "OmegaArsenal.generated.h"

class UCameraComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UOmegaHandsComponent;
class USoundBase;

USTRUCT()
struct FOmegaWeaponSpec
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<USoundBase> FireSound;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FTransform ViewTransform;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 MagazineSize = 1;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0"))
	int32 StartingReserve = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0.05"))
	float ShotInterval = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0.05"))
	float ReloadDuration = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0"))
	float DamagePerPellet = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "1"))
	float TraceDistance = 1800.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 PelletCount = 1;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = "0"))
	float SpreadDegrees = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	bool bAutomatic = false;
};

UCLASS(ClassGroup = "Omega")
class ALPHA_API UOmegaArsenal : public UActorComponent
{
	GENERATED_BODY()

public:
	UOmegaArsenal();

	void Initialize(UCameraComponent* Camera, USkeletalMeshComponent* WeaponMesh, UOmegaHandsComponent* Hands);
	void StartFire();
	void StopFire();
	void Reload();
	void SelectSlot(int32 Slot);
	void ReachToInteract();

	UFUNCTION(BlueprintPure, Category = "Omega|Arsenal")
	FText GetWeaponName() const;

	UFUNCTION(BlueprintPure, Category = "Omega|Arsenal")
	int32 GetRounds() const;

	UFUNCTION(BlueprintPure, Category = "Omega|Arsenal")
	int32 GetReserve() const;

	UFUNCTION(BlueprintPure, Category = "Omega|Arsenal")
	int32 GetSlot() const { return ActiveSlot; }

	UFUNCTION(BlueprintPure, Category = "Omega|Arsenal")
	bool IsReloading() const;

	UFUNCTION(BlueprintPure, Category = "Omega|Arsenal")
	bool HasRecentHit() const;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FAmmunition
	{
		int32 Rounds = 0;
		int32 Reserve = 0;
		double ReadyAt = 0.0;
	};

	void UpdateWeaponMesh();
	void FireShot();
	void FinishReload();

	UPROPERTY(EditDefaultsOnly, Category = "Omega|Arsenal")
	TArray<FOmegaWeaponSpec> Loadout;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> ViewCamera;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> ViewMesh;

	UPROPERTY(Transient)
	TObjectPtr<UOmegaHandsComponent> ViewHands;

	UPROPERTY()
	TObjectPtr<USoundBase> ReloadSound;

	TArray<FAmmunition> Ammunition;
	int32 ActiveSlot = INDEX_NONE;
	bool bTriggerHeld = false;
	float ViewKick = 0.0f;
	float MotionPhase = 0.0f;
	float MotionAmount = 0.0f;
	float SprintPose = 0.0f;
	float AirPose = 0.0f;
	double EquipStartedAt = -1.0;
	double InteractStartedAt = -1.0;
	double HitFeedbackUntil = -1.0;
	FTimerHandle FireTimer;
	FTimerHandle ReloadTimer;
};
