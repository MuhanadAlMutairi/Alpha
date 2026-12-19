#include "OmegaCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "OmegaArsenal.h"
#include "OmegaHandsComponent.h"
#include "OmegaInteractable.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AOmegaCharacter::AOmegaCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(34.0f, 88.0f);
	bUseControllerRotationYaw = true;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetFieldOfView(95.0f);

	WeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonWeapon"));
	WeaponMesh->SetupAttachment(FirstPersonCamera);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetGenerateOverlapEvents(false);
	WeaponMesh->SetOnlyOwnerSee(true);
	WeaponMesh->SetCastShadow(false);

	Hands = CreateDefaultSubobject<UOmegaHandsComponent>(TEXT("FirstPersonHands"));
	Hands->SetupAttachment(FirstPersonCamera);
	Arsenal = CreateDefaultSubobject<UOmegaArsenal>(TEXT("Arsenal"));
	static const ConstructorHelpers::FObjectFinder<USoundBase> DamageVoice(TEXT(
		"/Game/InspectionSystemPro/ExampleContent/Sounds/Dialogue/Sample/SW_WhatTheHell.SW_WhatTheHell"));
	FirstHitVoice = DamageVoice.Object;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false;
	Movement->MaxWalkSpeed = 600.0f;
	Movement->MaxAcceleration = 3600.0f;
	Movement->BrakingDecelerationWalking = 3000.0f;
	Movement->JumpZVelocity = 435.0f;
	Movement->AirControl = 0.32f;
}

void AOmegaCharacter::BeginPlay()
{
	Super::BeginPlay();
	Arsenal->Initialize(FirstPersonCamera, WeaponMesh, Hands);
}

void AOmegaCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!ensureMsgf(Input, TEXT("Omega movement requires an Enhanced Input component.")))
	{
		return;
	}
	const APlayerController* PlayerController = GetController<APlayerController>();
	ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer);
	if (!Subsystem)
	{
		return;
	}

	if (InputSubsystem.IsValid() && InputMapping)
	{
		InputSubsystem->RemoveMappingContext(InputMapping);
		StopSprint();
	}

	WalkSpeed = GetCharacterMovement()->MaxWalkSpeed;
	InputSubsystem = Subsystem;
	InputMapping = NewObject<UInputMappingContext>(this);

	UInputAction* MoveAction = NewObject<UInputAction>(InputMapping);
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	MoveAction->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
	InputMapping->MapKey(MoveAction, EKeys::D);
	InputMapping->MapKey(MoveAction, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(InputMapping));
	InputMapping->MapKey(MoveAction, EKeys::W).Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(InputMapping));
	FEnhancedActionKeyMapping& Backward = InputMapping->MapKey(MoveAction, EKeys::S);
	Backward.Modifiers.Add(NewObject<UInputModifierNegate>(InputMapping));
	Backward.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(InputMapping));
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AOmegaCharacter::Move);

	UInputAction* LookAction = NewObject<UInputAction>(InputMapping);
	LookAction->ValueType = EInputActionValueType::Axis2D;
	InputMapping->MapKey(LookAction, EKeys::Mouse2D);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AOmegaCharacter::Look);

	UInputAction* JumpAction = NewObject<UInputAction>(InputMapping);
	InputMapping->MapKey(JumpAction, EKeys::SpaceBar);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

	UInputAction* SprintAction = NewObject<UInputAction>(InputMapping);
	InputMapping->MapKey(SprintAction, EKeys::LeftShift);
	Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AOmegaCharacter::StartSprint);
	Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AOmegaCharacter::StopSprint);
	Input->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AOmegaCharacter::StopSprint);

	UInputAction* InteractAction = NewObject<UInputAction>(InputMapping);
	InputMapping->MapKey(InteractAction, EKeys::E);
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AOmegaCharacter::Interact);

	UInputAction* FireAction = NewObject<UInputAction>(InputMapping);
	InputMapping->MapKey(FireAction, EKeys::LeftMouseButton);
	Input->BindAction(FireAction, ETriggerEvent::Started, Arsenal.Get(), &UOmegaArsenal::StartFire);
	Input->BindAction(FireAction, ETriggerEvent::Completed, Arsenal.Get(), &UOmegaArsenal::StopFire);
	Input->BindAction(FireAction, ETriggerEvent::Canceled, Arsenal.Get(), &UOmegaArsenal::StopFire);

	UInputAction* ReloadAction = NewObject<UInputAction>(InputMapping);
	InputMapping->MapKey(ReloadAction, EKeys::R);
	Input->BindAction(ReloadAction, ETriggerEvent::Started, Arsenal.Get(), &UOmegaArsenal::Reload);

	const FKey SlotKeys[] = {EKeys::One, EKeys::Two, EKeys::Three};
	for (int32 Slot = 0; Slot < UE_ARRAY_COUNT(SlotKeys); ++Slot)
	{
		UInputAction* SelectAction = NewObject<UInputAction>(InputMapping);
		InputMapping->MapKey(SelectAction, SlotKeys[Slot]);
		Input->BindAction(SelectAction, ETriggerEvent::Started, Arsenal.Get(), &UOmegaArsenal::SelectSlot, Slot);
	}

	Subsystem->AddMappingContext(InputMapping, 0);
	Arsenal->SetComponentTickEnabled(true);
}

void AOmegaCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (InputSubsystem.IsValid() && InputMapping)
	{
		InputSubsystem->RemoveMappingContext(InputMapping);
	}
	Super::EndPlay(EndPlayReason);
}

void AOmegaCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>().GetClampedToMaxSize(1.0f);
	const FRotationMatrix YawRotation(FRotator(0.0f, GetControlRotation().Yaw, 0.0f));
	AddMovementInput(YawRotation.GetUnitAxis(EAxis::X), Input.Y);
	AddMovementInput(YawRotation.GetUnitAxis(EAxis::Y), Input.X);
}

void AOmegaCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	AddControllerYawInput(Input.X * MouseSensitivity);
	AddControllerPitchInput(Input.Y * MouseSensitivity);
}

void AOmegaCharacter::StartSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;
}

void AOmegaCharacter::StopSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void AOmegaCharacter::Interact()
{
	const FVector Start = FirstPersonCamera->GetComponentLocation();
	const FVector End = Start + FirstPersonCamera->GetForwardVector() * InteractionRange;
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(OmegaInteract), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query))
	{
		if (AOmegaInteractable* Target = Cast<AOmegaInteractable>(Hit.GetActor()))
		{
			Arsenal->ReachToInteract();
			Target->OnInteract(this);
		}
	}
}

float AOmegaCharacter::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* InstigatorController, AActor* DamageCauser)
{
	if (Health <= 0.0f || !ShouldTakeDamage(Damage, DamageEvent, InstigatorController, DamageCauser))
	{
		return 0.0f;
	}

	const float AppliedDamage = FMath::Clamp(Damage, 0.0f, Health);
	Health -= AppliedDamage;
	Super::TakeDamage(AppliedDamage, DamageEvent, InstigatorController, DamageCauser);
	if (AppliedDamage > 0.0f && IsLocallyControlled() && FirstHitVoice && !bPlayedFirstHitVoice)
	{
		bPlayedFirstHitVoice = true;
		UGameplayStatics::PlaySound2D(this, FirstHitVoice, 0.7f);
	}
	if (Health <= 0.0f)
	{
		Arsenal->StopFire();
		GetCharacterMovement()->DisableMovement();
		if (APlayerController* PlayerController = GetController<APlayerController>())
		{
			DisableInput(PlayerController);
		}
		FTimerHandle RestartTimer;
		GetWorldTimerManager().SetTimer(RestartTimer, this, &AOmegaCharacter::RestartEncounter, 2.5f);
	}

	return AppliedDamage;
}

void AOmegaCharacter::RestartEncounter()
{
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}
