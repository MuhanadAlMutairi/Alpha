#include "OmegaZombie.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "OmegaGameMode.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AOmegaZombie::AOmegaZombie()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(38.0f, 94.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -94.0f));
	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	AutoPossessAI = EAutoPossessAI::Disabled;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	Movement->MaxWalkSpeed = 210.0f;
	Movement->MaxAcceleration = 1100.0f;
	Movement->BrakingDecelerationWalking = 1800.0f;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> ThrallMesh(
		TEXT("/Game/SkeletonThrall/Demo/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(
		TEXT("/Game/SkeletonThrall/Animations/00_Locomotion/Idle/JTW_SkeletonThrall_Idle.JTW_SkeletonThrall_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(
		TEXT("/Game/SkeletonThrall/Animations/00_Locomotion/Walk/JTW_SkeletonThrall_Strafe_Walk_Fwd.JTW_SkeletonThrall_Strafe_Walk_Fwd"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Attack(
		TEXT("/Game/SkeletonThrall/Animations/01_Combat/JTW_SkeletonThrall_Attack_Light_01.JTW_SkeletonThrall_Attack_Light_01"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Death(
		TEXT("/Game/SkeletonThrall/Animations/02_Reactions/Knockdown_Getup/JTW_SkeletonThrall_Knockdown_Bwd_Loop.JTW_SkeletonThrall_Knockdown_Bwd_Loop"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Hit(TEXT(
		"/Game/SkeletonThrall/Animations/02_Reactions/Hit_Light/JTW_SkeletonThrall_Hit_Light_Fwd.JTW_SkeletonThrall_Hit_Light_Fwd"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Alert(TEXT("/Game/Omega/Audio/OW_InfectedAlert.OW_InfectedAlert"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Swing(TEXT("/Game/Omega/Audio/OW_InfectedAttack.OW_InfectedAttack"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Fall(TEXT("/Game/Omega/Audio/OW_InfectedFall.OW_InfectedFall"));
	GetMesh()->SetSkeletalMeshAsset(ThrallMesh.Object);
	IdleAnimation = Idle.Object;
	WalkAnimation = Walk.Object;
	AttackAnimation = Attack.Object;
	DeathAnimation = Death.Object;
	HitAnimation = Hit.Object;
	AlertVoice = Alert.Object;
	AttackVoice = Swing.Object;
	DeathVoice = Fall.Object;
	VoiceAttenuation = CreateDefaultSubobject<USoundAttenuation>(TEXT("VoiceAttenuation"));
	VoiceAttenuation->Attenuation.AttenuationShapeExtents = FVector(145.0);
	VoiceAttenuation->Attenuation.FalloffDistance = 1180.0f;
}

void AOmegaZombie::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	PlayPose(IdleAnimation, true);
}

void AOmegaZombie::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!IsValid(Target) || IsDead())
	{
		return;
	}

	const FVector Origin = GetActorLocation();
	const FVector TargetLocation = Target->GetActorLocation();
	const FVector ToTarget = TargetLocation - Origin;
	const bool bInAttackRange = ToTarget.SizeSquared() <= FMath::Square(AttackRange);
	const bool bSeeTarget = ToTarget.SizeSquared() <= FMath::Square(DetectionRange) && CanSee(*Target);
	if (bSeeTarget)
	{
		LastSeenPosition = TargetLocation;
		bHasLastSeenPosition = true;
		if (!bAlerted)
		{
			bAlerted = true;
			Vocalize(AlertVoice, 0.74f);
		}
	}

	if (WindupRemaining > 0.0f)
	{
		WindupRemaining = FMath::Max(0.0f, WindupRemaining - DeltaSeconds);
		if (WindupRemaining == 0.0f)
		{
			RecoveryRemaining = AttackRecovery;
			if (bInAttackRange && bSeeTarget)
			{
				UGameplayStatics::ApplyDamage(Target, AttackDamage, GetController(), this, UDamageType::StaticClass());
			}
		}
		return;
	}

	if (RecoveryRemaining > 0.0f)
	{
		RecoveryRemaining = FMath::Max(0.0f, RecoveryRemaining - DeltaSeconds);
		return;
	}

	if (HitPause > 0.0f)
	{
		HitPause = FMath::Max(0.0f, HitPause - DeltaSeconds);
		return;
	}

	if (bInAttackRange && bSeeTarget)
	{
		SetActorRotation(ToTarget.GetSafeNormal2D().Rotation());
		GetCharacterMovement()->StopMovementImmediately();
		PlayPose(AttackAnimation, false);
		Vocalize(AttackVoice, 0.68f);
		WindupRemaining = AttackWindup;
		return;
	}

	const FVector TowardLastSeen = LastSeenPosition - Origin;
	if (!bHasLastSeenPosition || (!bSeeTarget && TowardLastSeen.SizeSquared2D() <= FMath::Square(48.0f)))
	{
		bHasLastSeenPosition = false;
		PlayPose(IdleAnimation, true);
		return;
	}

	const FVector Direction = ChooseDirection(TowardLastSeen.GetSafeNormal2D(), *Target);
	if (Direction.IsNearlyZero())
	{
		PlayPose(IdleAnimation, true);
		return;
	}

	AddMovementInput(Direction, 1.0f, true);
	PlayPose(WalkAnimation, true);
}

float AOmegaZombie::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	if (IsDead() || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	const float AppliedDamage = FMath::Min(Health, Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser));
	if (AppliedDamage > 0.0f)
	{
		Health -= AppliedDamage;
		if (IsDead())
		{
			Die();
		}
		else if (WindupRemaining <= 0.0f && HitAnimation && GetWorld()->GetTimeSeconds() - LastHitReaction > 0.85)
		{
			LastHitReaction = GetWorld()->GetTimeSeconds();
			HitPause = 0.24f;
			GetCharacterMovement()->StopMovementImmediately();
			PlayPose(HitAnimation, false);
		}
	}
	return AppliedDamage;
}

bool AOmegaZombie::CanSee(const APawn& Target) const
{
	const FVector Eye = GetActorLocation() + FVector(0.0f, 0.0f, 55.0f);
	const FVector TargetPoint = Target.GetActorLocation() + FVector(0.0f, 0.0f, 30.0f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OmegaZombieSight), false, this);
	Query.AddIgnoredActor(&Target);
	return !GetWorld()->LineTraceTestByChannel(Eye, TargetPoint, ECC_Visibility, Query);
}

bool AOmegaZombie::HasClearPath(const FVector& Direction, const APawn& Target) const
{
	const FVector Origin = GetActorLocation();
	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius() - 4.0f;
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 8.0f;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OmegaZombieSteer), false, this);
	Query.AddIgnoredActor(&Target);
	const FCollisionResponseParams Responses(GetCapsuleComponent()->GetCollisionResponseToChannels());
	return !GetWorld()->SweepTestByChannel(Origin, Origin + Direction * 90.0f, FQuat::Identity,
		GetCapsuleComponent()->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Radius, HalfHeight), Query, Responses);
}

FVector AOmegaZombie::ChooseDirection(const FVector& Direction, const APawn& Target) const
{
	if (HasClearPath(Direction, Target))
	{
		return Direction;
	}

	for (const float Angle : {45.0f, -45.0f, 85.0f, -85.0f})
	{
		const FVector Detour = Direction.RotateAngleAxis(Angle, FVector::UpVector);
		if (HasClearPath(Detour, Target))
		{
			return Detour;
		}
	}
	return FVector::ZeroVector;
}

void AOmegaZombie::PlayPose(UAnimSequence* Sequence, bool bLoop)
{
	if (Sequence && (Sequence != CurrentAnimation || !bLoop))
	{
		CurrentAnimation = Sequence;
		GetMesh()->PlayAnimation(Sequence, bLoop);
	}
}

void AOmegaZombie::Die()
{
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
	GetCharacterMovement()->DisableMovement();
	PlayPose(DeathAnimation, false);
	Vocalize(DeathVoice, 0.66f);
	if (AOmegaGameMode* GameMode = GetWorld()->GetAuthGameMode<AOmegaGameMode>())
	{
		GameMode->NotifyZombieDefeated();
	}
}

void AOmegaZombie::Vocalize(USoundBase* Sound, float Volume)
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation() + FVector(0.0, 0.0, 62.0),
			Volume, FMath::FRandRange(0.89f, 1.07f), 0.0f, VoiceAttenuation);
	}
}
