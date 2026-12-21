#include "KLCreature.h"
#include "KLCreatureAnimInstance.h"
#include "KLCreatureSpecies.h"
#include "../../NPC/TownZone.h"
#include "../../Player/KLPlayerCharacter.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"
#include "GameFramework/DamageType.h"

// =====================================================================================
//  Créature
// =====================================================================================

AKLCreature::AKLCreature()
{
	AIControllerClass = AKLCreatureAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// La tête des modèles regarde +Y : on tourne le mesh pour qu'elle suive l'avant (+X) de l'acteur
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UKLCreatureAnimInstance::StaticClass());
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	GetMesh()->SetCollisionProfileName(TEXT("CharacterMesh"));

	GetCharacterMovement()->RotationRate = FRotator(0.f, 160.f, 0.f);
	GetCharacterMovement()->bUseRVOAvoidance = true;
	GetCharacterMovement()->AvoidanceConsiderationRadius = 400.f;

	EnemyType = EEnemyType::Melee;
}

void AKLCreature::BeginPlay()
{
	Super::BeginPlay();

	if (!bHomeSet) SetHome(GetActorLocation(), HomeRadius);

	// L'AnimInstance native est créée avec le mesh : on lui donne nos animations
	if (GetMesh()->GetAnimInstance() == nullptr || !GetMesh()->GetAnimInstance()->IsA<UKLCreatureAnimInstance>())
	{
		GetMesh()->SetAnimInstanceClass(UKLCreatureAnimInstance::StaticClass());
	}
	if (UKLCreatureAnimInstance* Anim = GetCreatureAnim())
	{
		Anim->SetLocomotion(AnimIdle, AnimWalk, AnimRun, WalkAnimSpeed, RunAnimSpeed, MaxAnimRate);
	}
}

UKLCreatureAnimInstance* AKLCreature::GetCreatureAnim() const
{
	return Cast<UKLCreatureAnimInstance>(GetMesh()->GetAnimInstance());
}

float AKLCreature::PlayAction(UAnimSequence* Seq, float Rate, bool bLoop, bool bHold, float BlendIn, float BlendOut)
{
	UKLCreatureAnimInstance* Anim = GetCreatureAnim();
	return Anim ? Anim->PlayAction(Seq, Rate, bLoop, bHold, BlendIn, BlendOut) : 0.f;
}

void AKLCreature::StopAction(float BlendOut)
{
	if (UKLCreatureAnimInstance* Anim = GetCreatureAnim()) Anim->StopAction(BlendOut);
}

void AKLCreature::SetMoveSpeed(float Speed)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Move && !FMath::IsNearlyEqual(Move->MaxWalkSpeed, Speed)) Move->MaxWalkSpeed = Speed;
}

void AKLCreature::FaceTowards(const FVector& Target, float DeltaSeconds, float DegreesPerSecond)
{
	const FVector To = (Target - GetActorLocation()).GetSafeNormal2D();
	if (To.IsNearlyZero()) return;
	const FRotator Current = GetActorRotation();
	const FRotator Wanted(0.f, To.Rotation().Yaw, 0.f);
	SetActorRotation(FMath::RInterpConstantTo(Current, Wanted, DeltaSeconds, DegreesPerSecond));
}

bool AKLCreature::IsInTown(const FVector& Location) const
{
	return ATownZone::FindTownAt(GetWorld(), Location) != nullptr;
}

bool AKLCreature::FindNavPoint(const FVector& Center, float Radius, FVector& OutPoint) const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav) return false;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		FNavLocation Loc;
		// « Navigable » et non « atteignable » : le centre n'a pas besoin d'être lui-même sur la navmesh
		if (Nav->GetRandomPointInNavigableRadius(Center, Radius, Loc) && !IsInTown(Loc.Location))
		{
			OutPoint = Loc.Location;
			return true;
		}
	}
	return false;
}

bool AKLCreature::IsTargetAlive(const AActor* Target)
{
	if (!IsValid(Target)) return false;
	if (const AKLPlayerCharacter* Player = Cast<AKLPlayerCharacter>(Target)) return !Player->IsDead();
	if (const AEnemyBase* Enemy = Cast<AEnemyBase>(Target)) return !Enemy->IsDead();
	return true;
}

AActor* AKLCreature::GetRecentAttacker(float WithinSeconds) const
{
	if (!LastAttacker.IsValid() || !IsTargetAlive(LastAttacker.Get())) return nullptr;
	return (GetWorld()->GetTimeSeconds() - LastDamageTime) <= WithinSeconds ? LastAttacker.Get() : nullptr;
}

bool AKLCreature::IsAttacking() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < AttackBusyUntil;
}

void AKLCreature::PerformAttack(AActor* Target)
{
	if (!Target || !CanAttack() || IsAttacking()) return;

	const float Now = GetWorld()->GetTimeSeconds();
	LastAttackTime = Now;

	const float Duration = AnimAttack ? PlayAction(AnimAttack, AttackAnimRate, false, false, 0.12f, 0.2f) : 0.5f;
	AttackBusyUntil = Now + Duration * 0.9f;
	PendingAttackTarget = Target;
	GetWorldTimerManager().SetTimer(AttackHitTimer, this, &AKLCreature::ResolveAttackHit,
	                                FMath::Max(0.05f, Duration * AttackHitTime), false);
}

void AKLCreature::ResolveAttackHit()
{
	AActor* Target = PendingAttackTarget.Get();
	PendingAttackTarget.Reset();
	if (IsDead() || !IsTargetAlive(Target)) return;

	// Le coup touche ce qui se trouve devant, à portée : on peut l'esquiver en s'écartant
	const FVector Strike = GetActorLocation() + GetActorForwardVector() * StrikeDistance;
	const FVector T = Target->GetActorLocation();
	const float Reach = StrikeRadius + Target->GetSimpleCollisionRadius();
	if (FVector::Dist2D(Strike, T) <= Reach && FMath::Abs(Strike.Z - T.Z) < 300.f)
	{
		UGameplayStatics::ApplyDamage(Target, AttackDamage, GetController(), this, UDamageType::StaticClass());
	}
}

float AKLCreature::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                              AController* EventInstigator, AActor* DamageCauser)
{
	if (IsDead()) return 0.f;
	AActor* Attacker = EventInstigator && EventInstigator->GetPawn() ? EventInstigator->GetPawn() : DamageCauser;
	if (Attacker && Attacker != this)
	{
		LastAttacker = Attacker;
		LastDamageTime = GetWorld()->GetTimeSeconds();
	}
	return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

void AKLCreature::Die(AController* Killer)
{
	bIsDead = true;
	AwardKillXP(Killer);

	GetWorldTimerManager().ClearTimer(AttackHitTimer);
	GetWorldTimerManager().ClearTimer(DamageWidgetTimer);

	if (AController* C = GetController())
	{
		C->StopMovement();
		C->UnPossess();
		C->Destroy();
	}

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Pas de ragdoll : l'animation de mort se fige sur sa dernière image
	if (AnimDeath) PlayAction(AnimDeath, 1.f, false, true, 0.15f);

	SetLifeSpan(CorpseLifeSpan);
}

// =====================================================================================
//  Contrôleur
// =====================================================================================

AKLCreatureAIController::AKLCreatureAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
}

void AKLCreatureAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AKLCreature* Creature = Cast<AKLCreature>(GetPawn());
	if (!Creature || Creature->IsDead()) return;

	// Loin du joueur, World Partition peut décharger le sol : la créature s'immobilise au lieu de
	// tomber à travers le monde, et repart quand le sol revient. (Le ver gère seul ses déplacements.)
	UCharacterMovementComponent* Move = Creature->GetCharacterMovement();
	if (Move && !Creature->IsA<AKLSandWorm>())
	{
		const bool bFalling = Move->MovementMode == MOVE_Falling;
		const bool bFrozen = Move->MovementMode == MOVE_None;
		if (bFalling || bFrozen)
		{
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(CreatureGround), false, Creature);
			const FVector Loc = Creature->GetActorLocation();
			const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, Loc + FVector(0, 0, 200.f), Loc - FVector(0, 0, 2500.f), ECC_WorldStatic, Q);
			if (bFalling && !bGround)
			{
				Move->StopMovementImmediately();
				Move->SetMovementMode(MOVE_None);
				StopMovement();
				return;
			}
			if (bFrozen)
			{
				if (!bGround) return;
				Move->SetMovementMode(MOVE_Walking);
			}
		}
	}

	if (Creature->IsStunned())
	{
		StopMovement();
		return;
	}
	Creature->TickBrain(this, DeltaSeconds);
}

bool AKLCreatureAIController::MoveToPoint(const FVector& Dest, float Acceptance)
{
	const EPathFollowingRequestResult::Type Result = MoveToLocation(Dest, Acceptance, true, true, true, false);
	return Result != EPathFollowingRequestResult::Failed;
}

bool AKLCreatureAIController::IsMoving() const
{
	return GetMoveStatus() == EPathFollowingStatus::Moving;
}
