#include "PlayerLocomotionComponent.h"
#include "PlayerStatsComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"

void UPlayerLocomotionComponent::UpdateBodyAndHead(float DeltaTime, bool bHasInput)
{
	const AController* Controller = Character->GetController();
	if (!Controller) return;

	const FRotator Control = Controller->GetControlRotation();
	const float BodyYaw = Character->GetActorRotation().Yaw;
	const float Offset = FRotator::NormalizeAxis(Control.Yaw - BodyYaw);

	// --- Corps ---
	// En marche il suit la caméra ; à l'arrêt il ne pivote que si l'on regarde trop sur le côté,
	// et dans ce cas il se tourne jusqu'à refaire face à la caméra.
	if (bHasInput)
	{
		bTurningInPlace = false;
	}
	else if (FMath::Abs(Offset) > TurnInPlaceAngle)
	{
		bTurningInPlace = true;
	}

	const bool bDead = Character->GetMesh() && Character->GetMesh()->IsSimulatingPhysics();
	const bool bForced = GetWorld()->GetTimeSeconds() < ForcedYawUntil;
	if (!bDead && (bForced || bHasInput || bTurningInPlace))
	{
		// Rapprochement amorti (exponentiel) plafonné par une vitesse max : démarre vite, finit en douceur,
		// sans le « cran » d'une rotation à vitesse constante qui s'arrête net.
		const float TargetOffset = bForced ? FRotator::NormalizeAxis(ForcedYaw - BodyYaw) : Offset;
		const float Rate = bForced ? FMath::Max(CameraFacingRotationRate, 1080.f) : (bHasInput ? CameraFacingRotationRate : TurnInPlaceRate);
		const float Sharpness = bForced ? FaceYawSharpness : RotationSharpness;
		float Step = TargetOffset * (1.f - FMath::Exp(-Sharpness * DeltaTime));
		Step = FMath::Clamp(Step, -Rate * DeltaTime, Rate * DeltaTime);
		Character->SetActorRotation(FRotator(0.f, BodyYaw + Step, 0.f));
		if (!bForced && FMath::Abs(TargetOffset - Step) < 2.f) bTurningInPlace = false;
	}

	// --- Tête : regarde là où regarde la caméra, dans les limites du cou ---
	const float LookYaw = FMath::Clamp(FRotator::NormalizeAxis(Control.Yaw - Character->GetActorRotation().Yaw), -HeadMaxYaw, HeadMaxYaw);
	const float LookPitch = FMath::Clamp(FRotator::NormalizeAxis(Control.Pitch), -HeadMaxPitch, HeadMaxPitch);
	const float Alpha = FMath::Clamp(DeltaTime * HeadInterpSpeed, 0.f, 1.f);
	HeadYaw = FMath::Lerp(HeadYaw, LookYaw, Alpha);
	HeadPitch = FMath::Lerp(HeadPitch, LookPitch, Alpha);

	ApplyHeadLook();
}

void UPlayerLocomotionComponent::ApplyHeadLook()
{
	// Le maillage visible (ABP_NomadFollow) expose NeckLook / HeadLook, ajoutés à la pose en espace composant
	if (!LookAnimInstance.IsValid())
	{
		LookAnimInstance = nullptr;
		NeckLookProp = HeadLookProp = nullptr;
		TArray<USkeletalMeshComponent*> Meshes;
		Character->GetComponents<USkeletalMeshComponent>(Meshes);
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
			if (!Anim) continue;
			FStructProperty* Head = FindFProperty<FStructProperty>(Anim->GetClass(), TEXT("HeadLook"));
			if (Head && Head->Struct == TBaseStructure<FRotator>::Get())
			{
				LookAnimInstance = Anim;
				HeadLookProp = Head;
				NeckLookProp = FindFProperty<FStructProperty>(Anim->GetClass(), TEXT("NeckLook"));
				break;
			}
		}
		if (!LookAnimInstance.IsValid()) return;
	}

	UAnimInstance* Anim = LookAnimInstance.Get();
	// Lacet autour de l'axe vertical, hochement autour de l'axe latéral du maillage (Roll en espace composant,
	// négatif = tête vers le haut sur ce squelette)
	const FRotator Neck(0.f, HeadYaw * 0.4f, -HeadPitch * 0.4f * HeadPitchSign);
	const FRotator Head(0.f, HeadYaw * 0.6f, -HeadPitch * 0.6f * HeadPitchSign);
	if (NeckLookProp) *NeckLookProp->ContainerPtrToValuePtr<FRotator>(Anim) = Neck;
	*HeadLookProp->ContainerPtrToValuePtr<FRotator>(Anim) = Head;
}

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

	if (bFaceCameraDirection)
	{
		// La caméra dicte l'orientation, mais c'est UpdateBodyAndHead qui tourne le corps :
		// à l'arrêt seule la tête suit, le corps ne pivote qu'au-delà d'un certain angle
		Movement->bOrientRotationToMovement = false;
		Movement->bUseControllerDesiredRotation = false;
	}
	else
	{
		// Le perso se tourne vers là où il va (caméra libre), avec une rotation rapide mais lissée
		Movement->bOrientRotationToMovement = true;
		Movement->bUseControllerDesiredRotation = false;
		Movement->RotationRate = FRotator(0.f, RotationRateYaw, 0.f);
	}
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

void UPlayerLocomotionComponent::FaceYaw(float Yaw, float Duration)
{
	ForcedYaw = Yaw;
	ForcedYawUntil = GetWorld()->GetTimeSeconds() + FMath::Max(Duration, 0.f);
	bTurningInPlace = false;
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

	if (bFaceCameraDirection) UpdateBodyAndHead(DeltaTime, bHasInput);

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
