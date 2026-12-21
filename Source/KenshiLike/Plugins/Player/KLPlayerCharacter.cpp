#include "KLPlayerCharacter.h"
#include "PlayerLocomotionComponent.h"
#include "PlayerStatsComponent.h"
#include "Engine/OverlapResult.h"
#include "../Core/Interactable.h"
#include "../EnemyPlugins/Base/EnemyBase.h"
#include "../Inventory/InventoryComponent.h"
#include "../Stats/ProgressionComponent.h"
#include "../VFX/KLVFX.h"
#include "../VFX/KLFootstepVFXComponent.h"
#include "../UI/CombatFeedback.h"
#include "../UI/InteractPromptWidget.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimInstance.h"
#include "AlphaBlend.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

void AKLPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	CachedStats = FindComponentByClass<UPlayerStatsComponent>();
	CachedProgression = FindComponentByClass<UProgressionComponent>();
	CachedLocomotion = FindComponentByClass<UPlayerLocomotionComponent>();
	CachedInventory = FindComponentByClass<UInventoryComponent>();
	CachedFollowCamera = FindComponentByClass<UCameraComponent>();

	if (CachedInventory) CachedInventory->InitializeInventory();

	// Maillage visible recopié (retarget) depuis le Mesh caché : il doit s'évaluer après lui,
	// sinon il lit la pose d'une image en retard ou la pose de référence.
	TArray<USkeletalMeshComponent*> SkelMeshes;
	GetComponents<USkeletalMeshComponent>(SkelMeshes);
	for (USkeletalMeshComponent* Skel : SkelMeshes)
	{
		if (Skel != GetMesh()) Skel->AddTickPrerequisiteComponent(GetMesh());
	}

	// Effets : poussière sous les pas, et préchargement de la table d'effets (pas d'à-coup au premier coup)
	if (!FindComponentByClass<UKLFootstepVFXComponent>())
	{
		NewObject<UKLFootstepVFXComponent>(this, TEXT("FootstepVFX"))->RegisterComponent();
	}
	UKLVFX::PreloadAll();

	// Root motion ignoré : les déplacements sont pilotés par le code (élan, esquive, techniques).
	if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;

	// Invite « E » au-dessus de l'objet interactif à portée
	if (UInteractPromptWidget* Prompt = CreateWidget<UInteractPromptWidget>(PC, UInteractPromptWidget::StaticClass()))
	{
		Prompt->AddToViewport(4);
	}

	// Calque des retours de combat (nombres de dégâts, sigle « presque mort », voile rouge)
	if (UCombatFeedbackWidget* Feedback = CreateWidget<UCombatFeedbackWidget>(PC, UCombatFeedbackWidget::StaticClass()))
	{
		Feedback->AddToViewport(5);
	}

	if (HUDWidgetClass)
	{
		if (UUserWidget* HUD = CreateWidget<UUserWidget>(PC, HUDWidgetClass))
		{
			HUD->AddToViewport();
		}
	}
	if (InventoryWidgetClass)
	{
		CachedInventoryWidget = CreateWidget<UUserWidget>(PC, InventoryWidgetClass);
		if (CachedInventoryWidget)
		{
			CachedInventoryWidget->SetVisibility(ESlateVisibility::Collapsed);
			CachedInventoryWidget->AddToViewport();
		}
	}
}

void AKLPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input) return;

	if (MoveAction) Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AKLPlayerCharacter::Move);
	if (LookAction) Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AKLPlayerCharacter::Look);
	if (MouseLookAction) Input->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AKLPlayerCharacter::Look);
	if (JumpAction)
	{
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}
	if (SprintAction)
	{
		Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AKLPlayerCharacter::StartSprint);
		Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AKLPlayerCharacter::StopSprint);
	}
	if (AttackAction) Input->BindAction(AttackAction, ETriggerEvent::Started, this, &AKLPlayerCharacter::Attack);
	if (InteractAction) Input->BindAction(InteractAction, ETriggerEvent::Triggered, this, &AKLPlayerCharacter::Interact);
	if (InventoryAction) Input->BindAction(InventoryAction, ETriggerEvent::Started, this, &AKLPlayerCharacter::ToggleInventory);

	// Touches directes (comme les événements de touche Blueprint)
	auto BindRawKey = [this, Input](const FKey& Key, EInputEvent Event, void (AKLPlayerCharacter::*Func)())
	{
		FInputKeyBinding Binding(FInputChord(Key), Event);
		Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, Func);
		Input->KeyBindings.Emplace(MoveTemp(Binding));
	};
	BindRawKey(DodgeKey, IE_Pressed, &AKLPlayerCharacter::Dodge);
	BindRawKey(BlockKey, IE_Pressed, &AKLPlayerCharacter::StartBlock);
	BindRawKey(BlockKey, IE_Released, &AKLPlayerCharacter::StopBlock);
}

// ---------------------------------------------------------------------------
// Déplacement
// ---------------------------------------------------------------------------
void AKLPlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller) return;

	const FRotator Rotation = Controller->GetControlRotation();
	const FRotator YawRotation(0.f, Rotation.Yaw, 0.f);
	AddMovementInput(FRotationMatrix(FRotator(0.f, Rotation.Yaw, Rotation.Roll)).GetUnitAxis(EAxis::Y), Axis.X);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Axis.Y);
}

void AKLPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AKLPlayerCharacter::StartSprint()
{
	if (CachedLocomotion) CachedLocomotion->SetSprinting(true);
}

void AKLPlayerCharacter::StopSprint()
{
	if (CachedLocomotion) CachedLocomotion->SetSprinting(false);
}

// ---------------------------------------------------------------------------
// Combo
// ---------------------------------------------------------------------------
void AKLPlayerCharacter::Attack()
{
	if (!bCanAttack || bDead || !CachedStats) return;

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastAttackTime > ComboWindow) ComboIndex = 0;

	// Le 4e coup (index 3) est le coup final
	const bool bFinisher = ComboIndex >= 3;
	const float Cost = bFinisher ? FinisherStaminaCost : AttackStaminaCost;
	if (CachedStats->CurrentStamina < Cost) return;

	bCanAttack = false;
	CachedStats->ModifyStamina(-Cost);

	// Le corps pivote rapidement (mais sans à-coup) vers la caméra
	const float AttackYaw = GetControlRotation().Yaw;
	if (CachedLocomotion) CachedLocomotion->FaceYaw(AttackYaw, AttackHitDelay + 0.1f);
	else SetActorRotation(FRotator(0.f, AttackYaw, 0.f));

	// Les pieds des animations d'attaque restent plantés : on ne déplace donc jamais le perso « sous » elles
	// (sinon il glisse jambes figées). Root motion toujours ignoré.
	//  - À l'arrêt : coup sur place, tout le corps (appuis et rotation des hanches de l'animation).
	//  - En marche : haut du corps seul, les jambes gardent la locomotion ; petit élan ajouté à la vitesse
	//    (jamais substitué), et seulement si l'on avance à peu près dans le sens du coup.
	if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}
	const bool bMovingInput = GetCharacterMovement() && !GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero();
	if (bMovingInput)
	{
		const FVector AttackDir = FRotator(0.f, AttackYaw, 0.f).Vector();
		const FVector MoveDir = GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
		const float Facing = FVector::DotProduct(MoveDir, AttackDir);
		if (Facing > 0.3f)
		{
			LaunchCharacter(AttackDir * LungeStrength * 0.45f * Facing, false, false);
		}
	}

	if (AttackAnims.IsValidIndex(ComboIndex) && AttackAnims[ComboIndex])
	{
		if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
		{
			// Slot « UpperBody » : l'AnimBP le pose sur le haut du corps quand on se déplace (les jambes gardent
			// la marche / course) et sur tout le corps à l'arrêt (appuis de l'animation d'attaque).
			FAlphaBlendArgs BlendIn(AttackBlendIn);
			BlendIn.BlendOption = EAlphaBlendOption::HermiteCubic;
			FAlphaBlendArgs BlendOut(bFinisher ? AttackBlendOut * 1.4f : AttackBlendOut);
			BlendOut.BlendOption = EAlphaBlendOption::Sinusoidal;
			Anim->PlaySlotAnimationAsDynamicMontage_WithBlendArgs(AttackAnims[ComboIndex], TEXT("UpperBody"),
				BlendIn, BlendOut, bFinisher ? AttackPlayRate * 0.9f : AttackPlayRate, 1);
		}
	}

	FTimerManager& Timers = GetWorldTimerManager();
	Timers.SetTimer(AttackTimer, FTimerDelegate::CreateWeakLambda(this, [this, bFinisher]()
	{
		const int32 HitCount = ApplyMeleeHit(bFinisher);

		auto FinishAttack = [this]()
		{
			LastAttackTime = GetWorld()->GetTimeSeconds();
			ComboIndex = (ComboIndex + 1) % 4;
			// Pause plus longue après le coup final
			const float Cooldown = AttackCooldown + (ComboIndex == 0 ? 0.4f : 0.f);
			GetWorldTimerManager().SetTimer(AttackTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				bCanAttack = true;
			}), FMath::Max(Cooldown, 0.01f), false);
		};

		if (HitCount > 0)
		{
			// Arrêt sur image à l'impact
			UGameplayStatics::SetGlobalTimeDilation(this, bFinisher ? 0.05f : 0.1f);
			GetWorldTimerManager().SetTimer(AttackTimer, FTimerDelegate::CreateWeakLambda(this, [this, FinishAttack]()
			{
				UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
				FinishAttack();
			}), bFinisher ? 0.006f : 0.007f, false);
		}
		else
		{
			FinishAttack();
		}
	}), FMath::Max(AttackHitDelay, 0.01f), false);
}

int32 AKLPlayerCharacter::ApplyMeleeHit(bool bFinisher)
{
	const FVector Location = GetActorLocation();
	const FVector Forward = FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector();
	const float BaseDamage = CachedProgression ? CachedProgression->GetOutgoingDamage(AttackDamage) : AttackDamage;
	const float Damage = BaseDamage * (bFinisher ? FinisherDamageMult : 1.f);
	const float Knockback = KnockbackStrength * (bFinisher ? FinisherKnockbackMult : 1.f);

	int32 HitCount = 0;
	for (TActorIterator<AEnemyBase> It(GetWorld()); It; ++It)
	{
		AEnemyBase* Enemy = *It;
		if (Enemy->IsDead()) continue;

		const FVector ToEnemy = Enemy->GetActorLocation() - Location;
		if (ToEnemy.Size() >= AttackReach) continue;

		const FVector Direction = ToEnemy.GetSafeNormal();
		if (FVector::DotProduct(Forward, Direction) <= 0.2f) continue;

		UGameplayStatics::ApplyDamage(Enemy, Damage, GetController(), this, nullptr);
		Enemy->LaunchCharacter(Direction * Knockback + FVector(0.f, 0.f, 250.f), true, true);
		++HitCount;
	}
	return HitCount;
}

// ---------------------------------------------------------------------------
// Esquive
// ---------------------------------------------------------------------------
void AKLPlayerCharacter::Dodge()
{
	if (!bCanDodge || bDead || !CachedStats || CachedStats->CurrentStamina < DodgeStaminaCost) return;

	bCanDodge = false;
	bInvulnerable = true;
	CachedStats->ModifyStamina(-DodgeStaminaCost);

	// Dans la direction du déplacement, ou en arrière sans direction
	const FVector Input = GetLastMovementInputVector();
	const FVector Direction = (Input + GetActorForwardVector() * -(1.f - FMath::Min(Input.Size(), 1.f))).GetSafeNormal();
	LaunchCharacter(Direction * DodgeStrength, true, false);

	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	UKLVFX::Play(this, EKLVFX::Dodge, Feet, Direction.Rotation());

	GetWorldTimerManager().SetTimer(DodgeTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		bInvulnerable = false;
		GetWorldTimerManager().SetTimer(DodgeTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			bCanDodge = true;
		}), FMath::Max(0.01f, DodgeCooldown - DodgeIFrames), false);
	}), FMath::Max(DodgeIFrames, 0.01f), false);
}

// ---------------------------------------------------------------------------
// Interaction / inventaire
// ---------------------------------------------------------------------------
void AKLPlayerCharacter::Interact()
{
	if (bDead) return;
	if (IInteractable* Target = Cast<IInteractable>(FindInteractTarget()))
	{
		Target->Interact(this);
	}
}

namespace
{
	/** Distance du point P à la boîte englobante (0 si dedans). */
	float DistToBox(const FVector& P, const FBox& Box)
	{
		return FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(P));
	}
}

AActor* AKLPlayerCharacter::FindInteractTarget() const
{
	UWorld* World = GetWorld();
	if (bDead || !World) return nullptr;

	const FVector Location = GetActorLocation();
	const FVector Feet = Location - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.5f);
	const FVector View = CachedFollowCamera ? CachedFollowCamera->GetForwardVector().GetSafeNormal2D()
	                                        : GetActorForwardVector();

	// 1) Ce que l'on vise directement, s'il est à portée
	if (CachedFollowCamera)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerInteract), false, this);
		FHitResult Hit;
		const FVector Start = Location + FVector(0.f, 0.f, 60.f);
		if (World->LineTraceSingleByChannel(Hit, Start, Start + CachedFollowCamera->GetForwardVector() * (RangeInteraction + 100.f), ECC_Visibility, Params)
			&& Hit.GetActor() && Hit.GetActor()->Implements<UInteractable>() && Hit.Distance <= RangeInteraction + 60.f)
		{
			return Hit.GetActor();
		}
	}

	// 2) Sinon l'objet interactif le plus proche, devant la caméra (ou collé au joueur)
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerInteractScan), false, this);
	World->OverlapMultiByObjectType(Overlaps, Location, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
		FCollisionShape::MakeSphere(RangeInteraction + 150.f), Params);

	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	TSet<AActor*> Seen;
	for (const FOverlapResult& O : Overlaps)
	{
		AActor* Actor = O.GetActor();
		if (!Actor || Actor == this || Seen.Contains(Actor)) continue;
		Seen.Add(Actor);
		if (!Actor->Implements<UInteractable>()) continue;

		const FBox Box = Actor->GetComponentsBoundingBox(false, true);
		const float Dist = Box.IsValid ? FMath::Min(DistToBox(Location, Box), DistToBox(Feet, Box))
		                               : FVector::Dist(Location, Actor->GetActorLocation());
		if (Dist > RangeInteraction) continue;

		const FVector Center = Box.IsValid ? Box.GetCenter() : Actor->GetActorLocation();
		const float Dot = FVector::DotProduct(View, (Center - Location).GetSafeNormal2D());
		if (Dot < 0.25f && Dist > 90.f) continue;

		const float Score = Dist * (2.f - Dot);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Actor;
		}
	}
	return Best;
}

void AKLPlayerCharacter::ToggleInventory()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !CachedInventoryWidget) return;

	if (CachedInventoryWidget->IsVisible())
	{
		CachedInventoryWidget->SetVisibility(ESlateVisibility::Collapsed);
		UWidgetBlueprintLibrary::SetInputMode_GameOnly(PC);
		PC->SetShowMouseCursor(false);
	}
	else
	{
		CachedInventoryWidget->SetVisibility(ESlateVisibility::Visible);
		UWidgetBlueprintLibrary::SetInputMode_GameAndUIEx(PC, CachedInventoryWidget, EMouseLockMode::DoNotLock, false);
		PC->SetShowMouseCursor(true);
	}
}

// ---------------------------------------------------------------------------
// Dégâts / mort
// ---------------------------------------------------------------------------
float AKLPlayerCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                                     AController* EventInstigator, AActor* DamageCauser)
{
	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (bDead || !CachedProgression) return 0.f;
	if (bInvulnerable)
	{
		if (Damage > 0.f) UKLCombatFeedbackSubsystem::ShowDamage(this, 0.f, EKLDamageKind::Dodged);
		return 0.f;
	}

	FVector HitNormal;
	const FVector HitPoint = UKLVFX::GetHitPoint(this, DamageCauser, &HitNormal);

	if (bBlocking)
	{
		if (CachedStats) CachedStats->ModifyStamina(-Damage * GuardStaminaPerDamage);
		CachedProgression->TakeDamageAmount(Damage * GuardDamageTaken);
		UKLVFX::Play(this, EKLVFX::HitBlocked, HitPoint, HitNormal.Rotation());
		UKLCombatFeedbackSubsystem::ShowDamage(this, Damage * GuardDamageTaken, EKLDamageKind::Blocked);
	}
	else
	{
		CachedProgression->TakeDamageAmount(Damage);
		if (Damage > 0.f)
		{
			UKLVFX::Play(this, EKLVFX::PlayerHurt, HitPoint, HitNormal.Rotation());
			UKLVFX::FlashMesh(GetMesh());
			UKLCombatFeedbackSubsystem::ShowDamage(this, Damage, EKLDamageKind::Taken);
			// Voile rouge proportionnel à la part de vie perdue
			const float MaxHP = FMath::Max(CachedProgression->MaxHealth, 1.f);
			UKLCombatFeedbackSubsystem::FlashPlayerHurt(this, 0.45f + 0.55f * FMath::Clamp(Damage / (MaxHP * 0.2f), 0.f, 1.f));
		}
	}

	if (CachedProgression->CurrentHealth <= 0.f)
	{
		HandleDeath();
	}
	return Damage;
}

void AKLPlayerCharacter::HandleDeath()
{
	bDead = true;
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}

	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);

	FTimerHandle RespawnTimer;
	GetWorldTimerManager().SetTimer(RespawnTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UGameplayStatics::OpenLevel(this, FName(UGameplayStatics::GetCurrentLevelName(this, true)));
	}), FMath::Max(RespawnDelay, 0.01f), false);
}
