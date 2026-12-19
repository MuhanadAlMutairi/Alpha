#include "OmegaArsenal.h"

#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "OmegaHandsComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "OmegaArsenal"

UOmegaArsenal::UOmegaArsenal()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	static const ConstructorHelpers::FObjectFinder<USkeletalMesh> PistolMesh(
		TEXT("/Game/M1911/Meshes/SkeletalMesh/Rigged_M1911.Rigged_M1911"));
	static const ConstructorHelpers::FObjectFinder<USkeletalMesh> CompactMesh(
		TEXT("/Game/MAC10/Meshes/SkeletalMesh/SKM_Mac10_Rig.SKM_Mac10_Rig"));
	static const ConstructorHelpers::FObjectFinder<USkeletalMesh> PepperboxMesh(
		TEXT("/Game/frontier_pepperbox_A/Meshes/SK_frontier_pepperbox_A.SK_frontier_pepperbox_A"));
	static const ConstructorHelpers::FObjectFinder<USoundBase> PistolShot(TEXT("/Game/Omega/Audio/OW_Sidearm.OW_Sidearm"));
	static const ConstructorHelpers::FObjectFinder<USoundBase> CompactShot(TEXT("/Game/Omega/Audio/OW_Compact.OW_Compact"));
	static const ConstructorHelpers::FObjectFinder<USoundBase> SpreadShot(TEXT("/Game/Omega/Audio/OW_Spread.OW_Spread"));
	static const ConstructorHelpers::FObjectFinder<USoundBase> ReloadCue(TEXT("/Game/Omega/Audio/OW_Reload.OW_Reload"));
	ReloadSound = ReloadCue.Object;

	FOmegaWeaponSpec Pistol;
	Pistol.DisplayName = LOCTEXT("PistolName", "M1911");
	Pistol.Mesh = PistolMesh.Object;
	Pistol.FireSound = PistolShot.Object;
	Pistol.ViewTransform = FTransform(FRotator(0.0, 180.0, 0.0), FVector(45.0, 16.0, -23.0));
	Pistol.MagazineSize = 8;
	Pistol.StartingReserve = 32;
	Pistol.ShotInterval = 0.28f;
	Pistol.ReloadDuration = 0.9f;
	Pistol.DamagePerPellet = 34.0f;
	Pistol.TraceDistance = 3600.0f;

	FOmegaWeaponSpec Compact;
	Compact.DisplayName = LOCTEXT("CompactName", "MAC-10");
	Compact.Mesh = CompactMesh.Object;
	Compact.FireSound = CompactShot.Object;
	Compact.ViewTransform.SetLocation(FVector(47.0, 16.0, -19.0));
	Compact.MagazineSize = 24;
	Compact.StartingReserve = 72;
	Compact.ShotInterval = 0.105f;
	Compact.ReloadDuration = 1.15f;
	Compact.DamagePerPellet = 15.0f;
	Compact.TraceDistance = 2200.0f;
	Compact.SpreadDegrees = 1.4f;
	Compact.bAutomatic = true;

	FOmegaWeaponSpec Pepperbox;
	Pepperbox.DisplayName = LOCTEXT("PepperboxName", "Pepperbox");
	Pepperbox.Mesh = PepperboxMesh.Object;
	Pepperbox.FireSound = SpreadShot.Object;
	Pepperbox.ViewTransform = FTransform(FRotator(0.0, -90.0, 0.0), FVector(41.0, 16.0, -23.0));
	Pepperbox.MagazineSize = 5;
	Pepperbox.StartingReserve = 20;
	Pepperbox.ShotInterval = 0.65f;
	Pepperbox.ReloadDuration = 1.3f;
	Pepperbox.DamagePerPellet = 13.0f;
	Pepperbox.TraceDistance = 1050.0f;
	Pepperbox.PelletCount = 7;
	Pepperbox.SpreadDegrees = 5.0f;

	Loadout = {Pistol, Compact, Pepperbox};
}

void UOmegaArsenal::Initialize(UCameraComponent* Camera, USkeletalMeshComponent* WeaponMesh, UOmegaHandsComponent* Hands)
{
	ViewCamera = Camera;
	ViewMesh = WeaponMesh;
	ViewHands = Hands;
	if (Ammunition.IsEmpty())
	{
		for (const FOmegaWeaponSpec& Weapon : Loadout)
		{
			Ammunition.Add({FMath::Max(1, Weapon.MagazineSize), FMath::Max(0, Weapon.StartingReserve)});
		}
		ActiveSlot = Loadout.IsEmpty() ? INDEX_NONE : 0;
	}
	UpdateWeaponMesh();
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		SetComponentTickEnabled(Pawn->IsLocallyControlled());
	}
}

void UOmegaArsenal::UpdateWeaponMesh()
{
	if (ViewMesh && Loadout.IsValidIndex(ActiveSlot))
	{
		const FOmegaWeaponSpec& Weapon = Loadout[ActiveSlot];
		ViewMesh->SetSkeletalMesh(Weapon.Mesh);
		ViewMesh->SetRelativeTransform(Weapon.ViewTransform);
		if (Weapon.PelletCount > 1)
		{
			for (int32 Index = 0; Index < ViewMesh->GetNumBones(); ++Index)
			{
				const FName Bone = ViewMesh->GetBoneName(Index);
				if (Bone.ToString().StartsWith(TEXT("cartridge")))
				{
					ViewMesh->HideBoneByName(Bone, PBO_None);
				}
			}
		}
	}
}

void UOmegaArsenal::SelectSlot(int32 Slot)
{
	if (!Ammunition.IsValidIndex(Slot) || Slot == ActiveSlot)
	{
		return;
	}

	StopFire();
	GetWorld()->GetTimerManager().ClearTimer(ReloadTimer);
	ActiveSlot = Slot;
	ViewKick = 0.0f;
	EquipStartedAt = GetWorld()->GetTimeSeconds();
	UpdateWeaponMesh();
}

void UOmegaArsenal::ReachToInteract()
{
	InteractStartedAt = GetWorld()->GetTimeSeconds();
}

void UOmegaArsenal::StartFire()
{
	if (bTriggerHeld || !Ammunition.IsValidIndex(ActiveSlot) || !ViewCamera)
	{
		return;
	}

	bTriggerHeld = true;
	FireShot();
}

void UOmegaArsenal::StopFire()
{
	bTriggerHeld = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FireTimer);
	}
}

void UOmegaArsenal::FireShot()
{
	UWorld* World = GetWorld();
	if (!World || !bTriggerHeld || !ViewCamera || IsReloading() || !Ammunition.IsValidIndex(ActiveSlot))
	{
		return;
	}

	FAmmunition& Ammo = Ammunition[ActiveSlot];
	const double Now = World->GetTimeSeconds();
	if (Ammo.Rounds <= 0)
	{
		return;
	}

	const FOmegaWeaponSpec& Weapon = Loadout[ActiveSlot];
	const float Interval = FMath::Max(0.05f, Weapon.ShotInterval);
	const double Remaining = Ammo.ReadyAt - Now;
	if (Remaining > UE_SMALL_NUMBER)
	{
		if (Weapon.bAutomatic)
		{
			World->GetTimerManager().SetTimer(FireTimer, this, &UOmegaArsenal::FireShot,
				static_cast<float>(Remaining), false);
		}
		return;
	}

	Ammo.ReadyAt = Now + Interval;
	--Ammo.Rounds;
	ViewKick = Weapon.bAutomatic ? 1.8f : (Weapon.PelletCount > 1 ? 4.6f : 3.3f);
	SetComponentTickEnabled(true);
	if (Weapon.FireSound)
	{
		UGameplayStatics::PlaySound2D(this, Weapon.FireSound, Weapon.bAutomatic ? 0.45f : 0.64f,
			FMath::FRandRange(0.95f, 1.05f));
	}
	if (Weapon.bAutomatic && Ammo.Rounds > 0)
	{
		World->GetTimerManager().SetTimer(FireTimer, this, &UOmegaArsenal::FireShot, Interval, false);
	}

	AActor* Owner = GetOwner();
	const APawn* Pawn = Cast<APawn>(Owner);
	AController* Instigator = Pawn ? Pawn->GetController() : nullptr;
	const FVector Start = ViewCamera->GetComponentLocation();
	const FVector Forward = ViewCamera->GetForwardVector();
	const float Spread = FMath::DegreesToRadians(Weapon.SpreadDegrees);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(OmegaWeapon), false, Owner);
	for (int32 Pellet = 0; Pellet < Weapon.PelletCount; ++Pellet)
	{
		const bool bCenterPellet = Weapon.PelletCount > 1 && Pellet == 0;
		const FVector Direction = bCenterPellet ? Forward : FMath::VRandCone(Forward, Spread);
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Start, Start + Direction * Weapon.TraceDistance, ECC_Visibility, Query))
		{
			continue;
		}

		AActor* Target = Hit.GetActor();
		if (Target && Target->CanBeDamaged() &&
			(Target->IsA<APawn>() || Target->OnTakeAnyDamage.IsBound() || Target->OnTakePointDamage.IsBound()) &&
			UGameplayStatics::ApplyPointDamage(Target, Weapon.DamagePerPellet, Direction, Hit,
				Instigator, Owner, UDamageType::StaticClass()) > 0.0f)
		{
			HitFeedbackUntil = Now + 0.22;
		}
	}
}

void UOmegaArsenal::Reload()
{
	if (!Ammunition.IsValidIndex(ActiveSlot) || IsReloading() ||
		GetReserve() <= 0 || GetRounds() >= Loadout[ActiveSlot].MagazineSize)
	{
		return;
	}

	StopFire();
	GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &UOmegaArsenal::FinishReload,
		FMath::Max(0.05f, Loadout[ActiveSlot].ReloadDuration), false);
	if (ReloadSound)
	{
		UGameplayStatics::PlaySound2D(this, ReloadSound, 0.55f);
	}
	SetComponentTickEnabled(true);
}

void UOmegaArsenal::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (!ViewMesh || !Loadout.IsValidIndex(ActiveSlot))
	{
		SetComponentTickEnabled(false);
		return;
	}

	ViewKick = FMath::FInterpConstantTo(ViewKick, 0.0f, DeltaTime, 28.0f);
	const FOmegaWeaponSpec& Weapon = Loadout[ActiveSlot];
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const float Speed = Character ? Character->GetVelocity().Size2D() : 0.0f;
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	const bool bAirborne = Movement && Movement->IsFalling();
	const float TargetMotion = !bAirborne ? FMath::GetMappedRangeValueClamped(FVector2D(0.0, 850.0),
		FVector2D(0.0, 1.0), Speed) : 0.0f;
	MotionAmount = FMath::FInterpTo(MotionAmount, TargetMotion, DeltaTime, 9.0f);
	MotionPhase = FMath::Fmod(MotionPhase + DeltaTime * (6.0f + 7.0f * MotionAmount), 2.0f * PI);
	SprintPose = FMath::FInterpTo(SprintPose, Speed > 675.0f && !bAirborne ? 1.0f : 0.0f, DeltaTime, 8.0f);
	const float JumpPose = bAirborne ? FMath::Clamp(Character->GetVelocity().Z / 450.0, -1.0, 1.0) : 0.0f;
	AirPose = FMath::FInterpTo(AirPose, JumpPose, DeltaTime, 7.0f);
	const double Now = GetWorld()->GetTimeSeconds();
	const float EquipDip = 1.0f - FMath::Clamp(static_cast<float>((Now - EquipStartedAt) / 0.28), 0.0f, 1.0f);
	const float InteractTime = FMath::Clamp(static_cast<float>((Now - InteractStartedAt) / 0.46), 0.0f, 1.0f);
	const float Reach = FMath::Sin(PI * InteractTime);
	float ReloadDip = 0.0f;
	if (IsReloading())
	{
		const float Duration = GetWorld()->GetTimerManager().GetTimerRate(ReloadTimer);
		const float Elapsed = GetWorld()->GetTimerManager().GetTimerElapsed(ReloadTimer);
		ReloadDip = FMath::Sin(PI * FMath::Clamp(Elapsed / FMath::Max(Duration, 0.05f), 0.0f, 1.0f));
	}

	const float Idle = FMath::Sin(Now * 1.6) * 0.34f;
	const float Bob = FMath::Sin(MotionPhase * 2.0f) * MotionAmount;
	const FVector Location = Weapon.ViewTransform.GetLocation() + FVector(-ViewKick - 6.0f * EquipDip,
		FMath::Sin(MotionPhase) * MotionAmount * 1.6f + 2.0f * SprintPose,
		Idle + Bob - 16.0f * ReloadDip - 12.0f * EquipDip - 4.0f * SprintPose - 2.7f * AirPose);
	const FRotator Rotation = Weapon.ViewTransform.Rotator() + FRotator(1.4f * ViewKick - 18.0f * ReloadDip - 7.0f * EquipDip,
		0.0f, 6.0f * SprintPose + 1.7f * Bob);
	ViewMesh->SetRelativeLocationAndRotation(Location, Rotation);
	if (ViewHands)
	{
		ViewHands->Present(ViewMesh->GetRelativeTransform(), ActiveSlot, ReloadDip, Reach);
	}
}

void UOmegaArsenal::FinishReload()
{
	FAmmunition& Ammo = Ammunition[ActiveSlot];
	const int32 Refilled = FMath::Min(Loadout[ActiveSlot].MagazineSize - Ammo.Rounds, Ammo.Reserve);
	Ammo.Rounds += Refilled;
	Ammo.Reserve -= Refilled;
}

FText UOmegaArsenal::GetWeaponName() const
{
	return Loadout.IsValidIndex(ActiveSlot) ? Loadout[ActiveSlot].DisplayName : FText::GetEmpty();
}

int32 UOmegaArsenal::GetRounds() const
{
	return Ammunition.IsValidIndex(ActiveSlot) ? Ammunition[ActiveSlot].Rounds : 0;
}

int32 UOmegaArsenal::GetReserve() const
{
	return Ammunition.IsValidIndex(ActiveSlot) ? Ammunition[ActiveSlot].Reserve : 0;
}

bool UOmegaArsenal::IsReloading() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimerManager().IsTimerActive(ReloadTimer);
}

bool UOmegaArsenal::HasRecentHit() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() <= HitFeedbackUntil;
}

void UOmegaArsenal::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
