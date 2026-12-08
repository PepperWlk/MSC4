#include "NPCAIController.h"
#include "NPCBase.h"
#include "TownZone.h"
#include "Navigation/PathFollowingComponent.h"
#include "Engine/World.h"

ANPCAIController::ANPCAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f; // des passants n'ont pas besoin de plus
}

void ANPCAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	// Départs décalés : toute la ville ne se met pas en marche au même moment
	if (ANPCBase* NPC = Cast<ANPCBase>(InPawn))
		IdleUntil = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.f, NPC->MaxIdleTime);
}

void ANPCAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ANPCBase* NPC = Cast<ANPCBase>(GetPawn());
	if (!NPC) return;
	const float Now = GetWorld()->GetTimeSeconds();

	if (NPC->IsInDialogue())
	{
		if (!bWasInDialogue)
		{
			StopMovement();
			bMoving = false;
			bWasInDialogue = true;
		}
		return;
	}
	if (bWasInDialogue)
	{
		// Après une discussion, on reprend ses affaires tranquillement
		bWasInDialogue = false;
		StartIdle(NPC, Now);
	}

	if (NPC->IsMerchant())
		TickMerchant(NPC, Now);
	else
		TickVillager(NPC, Now);
}

void ANPCAIController::StartIdle(ANPCBase* NPC, float Now)
{
	bMoving = false;
	IdleUntil = Now + FMath::FRandRange(NPC->MinIdleTime, FMath::Max(NPC->MinIdleTime, NPC->MaxIdleTime));
}

void ANPCAIController::TickVillager(ANPCBase* NPC, float Now)
{
	if (bMoving || Now < IdleUntil || !NPC->Town) return;

	FVector Dest;
	if (!NPC->Town->GetRandomWanderPoint(Dest))
	{
		StartIdle(NPC, Now);
		return;
	}

	const EPathFollowingRequestResult::Type Res = MoveToLocation(Dest, 60.f, true, true, true, false);
	if (Res == EPathFollowingRequestResult::RequestSuccessful)
	{
		bMoving = true;
		FailedMoves = 0;
	}
	else
	{
		if (++FailedMoves == 5)
			UE_LOG(LogTemp, Warning, TEXT("ANPCAIController : %s n'arrive pas à se déplacer. Un NavMeshBoundsVolume couvre-t-il la ville ?"), *NPC->GetName());
		StartIdle(NPC, Now);
	}
}

void ANPCAIController::TickMerchant(ANPCBase* NPC, float Now)
{
	if (bMoving || Now < IdleUntil) return;

	// Poussé hors de son étal : il y retourne
	if (FVector::DistSquared2D(NPC->GetActorLocation(), NPC->GetHomeLocation()) > FMath::Square(100.f))
	{
		if (MoveToLocation(NPC->GetHomeLocation(), 30.f, true, true, true, false) == EPathFollowingRequestResult::RequestSuccessful)
		{
			bMoving = true;
			return;
		}
	}
	IdleUntil = Now + 2.f;
}

void ANPCAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);
	if (ANPCBase* NPC = Cast<ANPCBase>(GetPawn()))
		StartIdle(NPC, GetWorld()->GetTimeSeconds());
}
