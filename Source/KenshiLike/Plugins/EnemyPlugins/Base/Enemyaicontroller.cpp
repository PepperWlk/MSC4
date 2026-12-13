#include "EnemyAIController.h"
#include "EnemyBase.h"
#include "../Camp/BanditCamp.h"
#include "../../World/DayNightCycle.h"
#include "../../World/KLCampfire.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "Engine/World.h"

AEnemyAIController::AEnemyAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f; // 10 mises à jour/s suffisent pour l'IA
}

void AEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	StrafeSign = FMath::RandBool() ? 1.f : -1.f;
	// Départs décalés : tout le camp ne bouge pas en même temps
	StateUntil = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.5f, 4.f);
	CampState = ECampLife::Idle;
}

void AEnemyAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);
	bMoveDone = true;
}

void AEnemyAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AEnemyBase* Enemy = Cast<AEnemyBase>(GetPawn());
	if (!Enemy || Enemy->IsDead()) return;
	AActor* Player = UGameplayStatics::GetPlayerPawn(this, 0);

	if (Enemy->IsStunned())
	{
		StopMovement();
		ClearFocus(EAIFocusPriority::Gameplay);
		return;
	}

	ABanditCamp* Camp = Enemy->GetHomeCamp();

	// Ennemi errant du désert (animal) : il poursuit le joueur
	if (!Camp)
	{
		if (Player) TickCombat(Enemy, Player);
		return;
	}

	// Bandit : il n'attaque que si son camp est en alerte
	if (Camp->IsAlerted() && Player)
	{
		if (!bWasInCombat)
		{
			LeaveCampActivity(Enemy, Camp);
			bWasInCombat = true;
		}
		SetCalmSpeed(Enemy, false);
		TickCombat(Enemy, Player);
		return;
	}

	if (bWasInCombat)
	{
		// Fin de la poursuite : on rentre au camp
		bWasInCombat = false;
		StopMovement();
		ClearFocus(EAIFocusPriority::Gameplay);
		CampState = ECampLife::Returning;
		bMoveDone = true; // force une nouvelle demande de chemin
	}

	TickCampLife(Enemy, Camp, GetWorld()->GetTimeSeconds());
}

void AEnemyAIController::SetCalmSpeed(AEnemyBase* Enemy, bool bCalm)
{
	UCharacterMovementComponent* Move = Enemy->GetCharacterMovement();
	const float Target = bCalm ? CampWalkSpeed : Enemy->GetCombatSpeed();
	if (Move && !FMath::IsNearlyEqual(Move->MaxWalkSpeed, Target))
	{
		Move->MaxWalkSpeed = Target;
	}
}

// =====================================================================================
//  Combat
// =====================================================================================

void AEnemyAIController::TickCombat(AEnemyBase* Enemy, AActor* Player)
{
	const float Dist = FVector::Dist(Enemy->GetActorLocation(), Player->GetActorLocation());

	if (Enemy->EnemyType == EEnemyType::Melee)
		TickMelee(Enemy, Player, Dist);
	else
		TickRanged(Enemy, Player, Dist);
}

// ---------- Mêlée : fonce sur le joueur et frappe au contact ----------
void AEnemyAIController::TickMelee(AEnemyBase* Enemy, AActor* Player, float Dist)
{
	if (Dist > Enemy->AttackRange)
	{
		MoveToActor(Player, Enemy->AttackRange * 0.7f, true, true, true);
	}
	else
	{
		StopMovement();
		SetFocus(Player);
		Enemy->PerformAttack(Player);
	}
}

// ---------- Distance : s'arrête à bonne distance et tire ----------
void AEnemyAIController::TickRanged(AEnemyBase* Enemy, AActor* Player, float Dist)
{
	const bool bTooFar = Dist > Enemy->PreferredDistance;
	const bool bTooClose = Dist < Enemy->PreferredDistance * 0.5f;

	if (bTooFar || !HasLineOfSight(Player))
	{
		// Se rapproche jusqu'à avoir la distance voulue ET une ligne de tir
		ClearFocus(EAIFocusPriority::Gameplay);
		MoveToActor(Player, Enemy->PreferredDistance * 0.8f, true, true, true);
		return;
	}

	SetFocus(Player);

	if (bTooClose)
	{
		// Recule un peu pour garder ses distances
		const FVector Away = (Enemy->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal();
		MoveToLocation(Enemy->GetActorLocation() + Away * 400.f, 50.f);
	}
	else
	{
		StopMovement();
	}

	if (Dist <= Enemy->AttackRange)
	{
		Enemy->PerformAttack(Player);
	}
}

bool AEnemyAIController::HasLineOfSight(AActor* Target) const
{
	const APawn* Me = GetPawn();
	if (!Me || !Target) return false;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyLOS), false, Me);
	Params.AddIgnoredActor(Target);

	const FVector Start = Me->GetActorLocation() + FVector(0, 0, 60.f);
	const FVector End = Target->GetActorLocation();
	return !GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
}

// =====================================================================================
//  Vie au camp
// =====================================================================================

bool AEnemyAIController::StartMove(const FVector& Dest, float Acceptance)
{
	// bMoveDone est remis à faux AVANT la demande : un déplacement déjà terminé rappelle OnMoveCompleted tout de suite
	bMoveDone = false;
	const EPathFollowingRequestResult::Type Result = MoveToLocation(Dest, Acceptance, true, true, true, false);
	if (Result == EPathFollowingRequestResult::Failed)
	{
		bMoveDone = true;
		return false;
	}
	if (Result == EPathFollowingRequestResult::AlreadyAtGoal) bMoveDone = true;
	return true;
}

void AEnemyAIController::StartCampIdle(float Now, float MinTime, float MaxTime)
{
	CampState = ECampLife::Idle;
	StateUntil = Now + FMath::FRandRange(MinTime, MaxTime);
}

void AEnemyAIController::LeaveCampActivity(AEnemyBase* Enemy, ABanditCamp* Camp)
{
	if (Camp) Camp->ReleaseSpot(Enemy);
	if (Fire.IsValid())
	{
		AKLCampfire::ReleaseSeat(Enemy);
		Fire.Reset();
	}
	ClearFocus(EAIFocusPriority::Gameplay);
}

void AEnemyAIController::TickCampLife(AEnemyBase* Enemy, ABanditCamp* Camp, float Now)
{
	// ---------- Retour au camp après une poursuite ----------
	if (CampState == ECampLife::Returning)
	{
		SetCalmSpeed(Enemy, false);
		if (Camp->IsInsideCamp(Enemy->GetActorLocation(), -500.f))
		{
			// De retour : il panse ses plaies et reprend sa routine
			Enemy->RestoreFullHealth();
			StopMovement();
			StartCampIdle(Now, 1.f, 3.f);
		}
		else if (bMoveDone)
		{
			FVector Dest;
			if (!Camp->GetRandomWanderPoint(Dest)) Dest = Camp->GetActorLocation();
			StartMove(Dest, 80.f);
		}
		return;
	}

	SetCalmSpeed(Enemy, true);

	// ---------- La nuit, on se réchauffe au feu du camp ----------
	const ADayNightCycle* Cycle = ADayNightCycle::Get(this);
	const bool bNight = Cycle && !Cycle->IsDaytime();
	AKLCampfire* CampFire = Camp->GetCampfire();

	if (CampState == ECampLife::ToFire || CampState == ECampLife::AtFire)
	{
		if (!bNight || !Fire.IsValid() || !Fire->IsLit())
		{
			LeaveCampActivity(Enemy, Camp);
			StartCampIdle(Now, 1.f, 4.f);
			return;
		}
		if (CampState == ECampLife::ToFire && bMoveDone)
		{
			CampState = ECampLife::AtFire;
			SetFocalPoint(Fire->GetActorLocation(), EAIFocusPriority::Gameplay);
		}
		return;
	}

	if (bNight && CampFire && CampFire->IsLit() && Now >= NextFireSearch && CampState != ECampLife::AtSpot)
	{
		NextFireSearch = Now + FMath::FRandRange(5.f, 12.f);
		FVector Seat;
		FRotator Facing;
		if (AKLCampfire* Claimed = AKLCampfire::ClaimSeat(Enemy, Camp->CampRadius, Seat, Facing))
		{
			if (StartMove(Seat, 30.f))
			{
				Camp->ReleaseSpot(Enemy);
				Fire = Claimed;
				CampState = ECampLife::ToFire;
				SetFocalPoint(Claimed->GetActorLocation(), EAIFocusPriority::Gameplay);
				return;
			}
			AKLCampfire::ReleaseSeat(Enemy);
		}
	}

	// ---------- Routine de jour ----------
	switch (CampState)
	{
	case ECampLife::Idle:
	{
		if (Now < StateUntil) return;

		// Un peu plus d'une fois sur deux, il va s'occuper à un poste ; sinon il fait quelques pas
		FVector Dest;
		EBanditActivity Activity;
		if (FMath::FRand() < 0.6f && Camp->ClaimSpot(Enemy, Dest, SpotFacing, Activity))
		{
			if (StartMove(Dest, 40.f))
			{
				CampState = ECampLife::ToSpot;
				// Durée de l'activité selon le poste
				switch (Activity)
				{
				case EBanditActivity::Guard:   StateUntil = FMath::FRandRange(12.f, 28.f); break;
				case EBanditActivity::Rummage: StateUntil = FMath::FRandRange(5.f, 10.f);  break;
				case EBanditActivity::Rest:    StateUntil = FMath::FRandRange(8.f, 18.f);  break;
				case EBanditActivity::Tinker:  StateUntil = FMath::FRandRange(6.f, 14.f);  break;
				}
				return;
			}
			Camp->ReleaseSpot(Enemy);
		}

		if (Camp->GetRandomWanderPoint(Dest) && StartMove(Dest, 60.f))
		{
			CampState = ECampLife::Wandering;
		}
		else
		{
			StartCampIdle(Now, 2.f, 4.f);
		}
		return;
	}

	case ECampLife::Wandering:
		if (bMoveDone) StartCampIdle(Now, 2.f, 7.f);
		return;

	case ECampLife::ToSpot:
		if (bMoveDone)
		{
			// Arrivé : il s'occupe, tourné vers son ouvrage (StateUntil contient la durée)
			CampState = ECampLife::AtSpot;
			StateUntil = Now + StateUntil;
			SetFocalPoint(Enemy->GetActorLocation() + SpotFacing.Vector() * 600.f, EAIFocusPriority::Gameplay);
		}
		return;

	case ECampLife::AtSpot:
		if (Now >= StateUntil)
		{
			LeaveCampActivity(Enemy, Camp);
			StartCampIdle(Now, 1.f, 4.f);
		}
		return;

	default:
		StartCampIdle(Now, 1.f, 3.f);
		return;
	}
}
