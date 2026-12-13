#include "KLInteriorPortal.h"
#include "KLInteriorSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

AKLInteriorPortal::AKLInteriorPortal()
{
	PrimaryActorTick.bCanEverTick = false;

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->SetBoxExtent(FVector(40.f, 90.f, 120.f));
	// Touchée par la trace d'interaction (Visibility) et par le joueur (overlap), sans rien bloquer
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionObjectType(ECC_WorldStatic);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);
	Trigger->ShapeColor = FColor(255, 200, 60);
	Trigger->SetHiddenInGame(true);
	RootComponent = Trigger;

	ExitArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("ExitArrow"));
	ExitArrow->SetupAttachment(Trigger);
	ExitArrow->ArrowColor = FColor(60, 140, 255);
	ExitArrow->ArrowSize = 2.f;

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Trigger);
	Label->SetRelativeLocation(FVector(45.f, 0.f, 150.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(28.f);
	Label->SetTextRenderColor(FColor(255, 220, 160));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCastShadow(false);

	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AKLInteriorPortal::OnTriggerOverlap);
}

void AKLInteriorPortal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (Label)
	{
		Label->SetText(DisplayName);
		Label->SetVisibility(!DisplayName.IsEmpty());
	}
}

void AKLInteriorPortal::Interact(APawn* Player)
{
	TravelThrough(Player);
}

void AKLInteriorPortal::OnTriggerOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*,
	int32, bool, const FHitResult&)
{
	if (!bEnterOnOverlap) return;
	if (GetWorld()->GetTimeSeconds() < OverlapBlockedUntil) return;

	APawn* Pawn = Cast<APawn>(OtherActor);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		TravelThrough(Pawn);
	}
}

void AKLInteriorPortal::BlockOverlapFor(float Seconds)
{
	OverlapBlockedUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

FTransform AKLInteriorPortal::GetArrivalTransform(const APawn* Pawn) const
{
	const FVector Forward = ExitArrow ? ExitArrow->GetForwardVector().GetSafeNormal2D() : GetActorForwardVector().GetSafeNormal2D();
	FVector Location = GetActorLocation() + Forward * ExitDistance;

	// Posé au sol, capsule au-dessus
	float HalfHeight = 90.f;
	if (const ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
		{
			HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		}
	}

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PortalArrival), false, this);
	if (Pawn) Params.AddIgnoredActor(Pawn);
	// Le rayon part juste au-dessus du centre du portail (≈ hauteur de tête) : il passe sous les auvents,
	// enseignes et linteaux au-dessus des portes au lieu de poser le joueur dessus.
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 40.f), Location - FVector(0.f, 0.f, 600.f), ECC_Visibility, Params))
	{
		Location.Z = Hit.ImpactPoint.Z + HalfHeight + 5.f;
	}

	return FTransform(Forward.Rotation(), Location);
}

void AKLInteriorPortal::TravelThrough(APawn* Pawn)
{
	if (!Pawn || bTravelling) return;
	if (!LinkedPortal)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s : aucun LinkedPortal, impossible de passer."), *GetName());
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (!PC || !PC->PlayerCameraManager || FadeDuration <= 0.f)
	{
		Teleport(Pawn);
		FinishTravel(Pawn);
		return;
	}

	bTravelling = true;
	Pawn->DisableInput(PC);
	PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeDuration, FadeColor, false, true);

	FTimerHandle Handle;
	TWeakObjectPtr<APawn> WeakPawn(Pawn);
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakPawn]()
	{
		APawn* P = WeakPawn.Get();
		if (!P) { bTravelling = false; return; }

		Teleport(P);

		// Laisse un instant au monde pour se mettre en place avant de rouvrir les yeux
		FTimerHandle Reveal;
		GetWorldTimerManager().SetTimer(Reveal, FTimerDelegate::CreateWeakLambda(this, [this, WeakPawn]()
		{
			if (APawn* P2 = WeakPawn.Get()) FinishTravel(P2);
			bTravelling = false;
		}), 0.15f, false);
	}), FadeDuration, false);
}

void AKLInteriorPortal::Teleport(APawn* Pawn)
{
	const FTransform Arrival = LinkedPortal->GetArrivalTransform(Pawn);
	LinkedPortal->BlockOverlapFor(1.5f);

	if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
	}

	Pawn->TeleportTo(Arrival.GetLocation(), Arrival.Rotator(), false, true);
	if (AController* Controller = Pawn->GetController())
	{
		Controller->SetControlRotation(Arrival.Rotator());
	}

	if (Pawn->IsPlayerControlled())
	{
		if (UKLInteriorSubsystem* Sub = GetWorld()->GetSubsystem<UKLInteriorSubsystem>())
		{
			Sub->RefreshFromLocation(Pawn->GetActorLocation());
		}
	}
}

void AKLInteriorPortal::FinishTravel(APawn* Pawn)
{
	APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (!PC) return;

	Pawn->EnableInput(PC);
	if (PC->PlayerCameraManager && FadeDuration > 0.f)
	{
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, FadeDuration, FadeColor, false, false);
	}
}
