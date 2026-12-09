#include "KLFootstepVFXComponent.h"
#include "KLVFX.h"
#include "NiagaraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UKLFootstepVFXComponent::UKLFootstepVFXComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.f;
}

void UKLFootstepVFXComponent::BeginPlay()
{
	Super::BeginPlay();
	Character = Cast<ACharacter>(GetOwner());
	if (Character)
	{
		Character->LandedDelegate.AddDynamic(this, &UKLFootstepVFXComponent::OnLanded);
	}
	else
	{
		SetComponentTickEnabled(false);
	}
}

void UKLFootstepVFXComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Character) return;

	const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	if (!Move) return;

	if (Move->IsFalling())
	{
		LastFallSpeed = FMath::Max(0.f, -Move->Velocity.Z);
		DistanceSinceStep = 0.f;
		return;
	}
	if (!Move->IsMovingOnGround()) return;

	const float Speed = Move->Velocity.Size2D();
	if (Speed < MinSpeed)
	{
		// Arrêt : le prochain pas part d'une demi-foulée, pour que le premier pas soit rapide
		DistanceSinceStep = StrideWalk * 0.5f;
		return;
	}

	const float RunAlpha = FMath::Clamp((Speed - MinSpeed) / FMath::Max(RunSpeed - MinSpeed, 1.f), 0.f, 1.f);
	const float Stride = FMath::Lerp(StrideWalk, StrideRun, RunAlpha);

	DistanceSinceStep += Speed * DeltaTime;
	if (DistanceSinceStep >= Stride)
	{
		DistanceSinceStep = FMath::Fmod(DistanceSinceStep, Stride);
		Step(Speed);
	}
}

void UKLFootstepVFXComponent::Step(float Speed)
{
	bRightFoot = !bRightFoot;

	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Foot = Character->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);

	const USkeletalMeshComponent* Mesh = Character->GetMesh();
	const FName Socket = bRightFoot ? RightFootSocket : LeftFootSocket;
	if (Mesh && Mesh->DoesSocketExist(Socket))
	{
		Foot = Mesh->GetSocketLocation(Socket);
	}
	else
	{
		Foot += Character->GetActorRightVector() * (bRightFoot ? 18.f : -18.f);
	}

	if (!UKLVFX::IsWorthPlaying(this, Foot)) return;

	// Pose l'effet sur le sol sous le pied
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KLFootstep), false, Character);
	const FVector Start = Foot + FVector(0.f, 0.f, 60.f);
	const FVector End = Foot - FVector(0.f, 0.f, 120.f);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params)) return;

	const bool bRunning = Speed >= RunSpeed * 0.9f;
	const FRotator Rot = FRotationMatrix::MakeFromZX(Hit.ImpactNormal, Character->GetActorForwardVector()).Rotator();
	if (UNiagaraComponent* Comp = UKLVFX::Play(this, bRunning ? EKLVFX::FootstepSprint : EKLVFX::Footstep, Hit.ImpactPoint, Rot, Scale, false))
	{
		Comp->SetVariableBool(TEXT("RightFoot"), bRightFoot);
	}
	if (bLeaveFootprints)
	{
		UKLVFX::SpawnFootprint(this, Hit.ImpactPoint, Rot, bRightFoot, Scale);
	}
}

void UKLFootstepVFXComponent::OnLanded(const FHitResult& Hit)
{
	const float FallSpeed = LastFallSpeed;
	LastFallSpeed = 0.f;
	if (FallSpeed < MinLandSpeed || !Character) return;

	const float Strength = FMath::Clamp(FallSpeed / 1200.f, 0.6f, 1.6f);
	const FVector Loc = Hit.bBlockingHit ? FVector(Hit.ImpactPoint)
		: Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	UKLVFX::Play(this, EKLVFX::Land, Loc, FRotator::ZeroRotator, Scale * Strength, false);
}
