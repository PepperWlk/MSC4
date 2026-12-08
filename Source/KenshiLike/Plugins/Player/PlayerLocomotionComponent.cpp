#include "PlayerLocomotionComponent.h"
#include "PlayerStatsComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"

UPlayerLocomotionComponent::UPlayerLocomotionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UPlayerLocomotionComponent::BeginPlay()
{
	Super::BeginPlay();

	Character = Cast<ACharacter>(GetOwner());
	if (!Character) return;

	Movement = Character->GetCharacterMovement();
	SpringArm = Character->FindComponentByClass<USpringArmComponent>();
	Camera = Character->FindComponentByClass<UCameraComponent>();
	Stats = Character->FindComponentByClass<UPlayerStatsComponent>();

	ConfigureMovement();
	if (bConfigureCamera) ConfigureCamera();
}

void UPlayerLocomotionComponent::ConfigureMovement()
{
	if (!Movement) return;

	Movement->MaxWalkSpeed = WalkSpeed;
	Movement->MaxAcceleration = MaxAcceleration;
	Movement->BrakingDecelerationWalking = BrakingDeceleration;
	Movement->GroundFriction = GroundFriction;
	Movement->bUseSeparateBrakingFriction = false;
	Movement->AirControl = AirControl;

	// Le perso se tourne vers là où il va (caméra libre), avec une rotation rapide mais lissée
	Movement->bOrientRotationToMovement = true;
	Movement->bUseControllerDesiredRotation = false;
	Movement->RotationRate = FRotator(0.f, RotationRateYaw, 0.f);
	Character->bUseControllerRotationYaw = false;
}

void UPlayerLocomotionComponent::ConfigureCamera()
{
	if (SpringArm)
	{
		if (ArmLength > 0.f) SpringArm->TargetArmLength = ArmLength;
		BaseArmLength = SpringArm->TargetArmLength;

		SpringArm->bUsePawnControlRotation = true;
		SpringArm->bEnableCameraLag = CameraLagSpeed > 0.f;
		SpringArm->CameraLagSpeed = CameraLagSpeed;
		SpringArm->CameraLagMaxDistance = CameraLagMaxDistance;
		SpringArm->bEnableCameraRotationLag = CameraRotationLagSpeed > 0.f;
		SpringArm->CameraRotationLagSpeed = CameraRotationLagSpeed;
		SpringArm->bDoCollisionTest = true;
		SpringArm->ProbeSize = 14.f;
	}

	if (Camera)
	{
		Camera->bUsePawnControlRotation = false;
		Camera->SetFieldOfView(BaseFOV);
	}
}

void UPlayerLocomotionComponent::SetSprinting(bool bSprint)
{
	bWantsToSprint = bSprint;
}

void UPlayerLocomotionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Character || !Movement) return;

	const bool bHasInput = !Movement->GetCurrentAcceleration().IsNearlyZero();
	const bool bMoving = bHasInput && Character->GetVelocity().SizeSquared2D() > FMath::Square(50.f);
	const bool bOnGround = Movement->IsMovingOnGround();

	// --- Endurance ---
	const float Stamina = Stats ? Stats->CurrentStamina : 100.f;
	const float StaminaPct = Stats ? Stats->GetStaminaPercent() : 1.f;

	if (bIsExhausted && StaminaPct >= ExhaustedRecoverPercent)
	{
		bIsExhausted = false;
	}

	const bool bCanStartSprint = bIsSprinting || Stamina >= MinStaminaToSprint;
	bIsSprinting = bWantsToSprint && bMoving && bOnGround && !bIsExhausted && bCanStartSprint;

	if (bIsSprinting && Stats)
	{
		Stats->ModifyStamina(-Stats->StaminaDrainRate * DeltaTime);
		if (Stats->CurrentStamina <= 0.f)
		{
			bIsExhausted = true;
			bIsSprinting = false;
		}
	}

	// --- Vitesse (transition douce) ---
	float TargetSpeed = bIsExhausted ? ExhaustedSpeed : (bIsSprinting ? SprintSpeed : WalkSpeed);
	if (Stats) TargetSpeed *= Stats->GetMovementSpeedMultiplier();
	TargetSpeed *= SkillSpeedMultiplier;

	Movement->MaxWalkSpeed = FMath::FInterpTo(Movement->MaxWalkSpeed, TargetSpeed, DeltaTime, SpeedInterpRate);

	// --- Caméra ---
	if (bConfigureCamera)
	{
		if (SpringArm)
		{
			const float TargetArm = BaseArmLength + (bIsSprinting ? SprintArmLengthOffset : 0.f);
			SpringArm->TargetArmLength = FMath::FInterpTo(SpringArm->TargetArmLength, TargetArm, DeltaTime, CameraInterpRate);
		}
		if (Camera)
		{
			const float TargetFOV = bIsSprinting ? SprintFOV : BaseFOV;
			Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaTime, CameraInterpRate));
		}
	}
}
