#include "EnemyBase.h"
#include "EnemyAIController.h"
#include "EnemyProjectile.h"
#include "../Camp/BanditCamp.h"
#include "../../Stats/ProgressionComponent.h"
#include "../../UI/DamageNumberWidget.h"
#include "../../UI/CombatFeedback.h"
#include "../../VFX/KLVFX.h"
#include "../../VFX/KLFootstepVFXComponent.h"
#include "../../NPC/KLFaceComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"

AEnemyBase::AEnemyBase()
{
	PrimaryActorTick.bCanEverTick = false;

	AIControllerClass = AEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
}

void AEnemyBase::BeginPlay()
{
	Super::BeginPlay();

	Health = MaxHealth;
	GetCharacterMovement()->MaxWalkSpeed =
		(EnemyType == EEnemyType::Melee) ? MeleeRunSpeed : RangedWalkSpeed;

	// Poussière sous les pas quand l'ennemi court (pas de poussière à la marche)
	if (!FindComponentByClass<UKLFootstepVFXComponent>())
	{
		UKLFootstepVFXComponent* Steps = NewObject<UKLFootstepVFXComponent>(this, TEXT("FootstepVFX"));
		Steps->MinSpeed = 380.f;
		Steps->StrideWalk = 170.f;
		Steps->StrideRun = 230.f;
		Steps->Scale = 0.85f;
		Steps->RegisterComponent();
	}

	// Visage vivant : clignements et air mauvais (sans effet sur un modèle sans expressions)
	if (!FindComponentByClass<UKLFaceComponent>())
	{
		UKLFaceComponent* Face = NewObject<UKLFaceComponent>(this, TEXT("Face"));
		Face->Anger = 0.7f;
		Face->RegisterComponent();
	}

	CachedDamageWidget = FindComponentByClass<UWidgetComponent>();
	if (CachedDamageWidget) CachedDamageWidget->SetVisibility(false);

	if (SocketAttachments.Num() > 0)
	{
		const FAttachmentTransformRules Rules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::KeepRelative, false);
		for (USceneComponent* Comp : TInlineComponentArray<USceneComponent*>(this))
		{
			if (const FName* Socket = SocketAttachments.Find(Comp->GetFName()))
			{
				Comp->AttachToComponent(GetMesh(), Rules, *Socket);
			}
		}
	}
}

ABanditCamp* AEnemyBase::GetHomeCamp() const
{
	return HomeCamp.Get();
}

void AEnemyBase::SetHomeCamp(ABanditCamp* Camp)
{
	HomeCamp = Camp;
}

bool AEnemyBase::CanAttack() const
{
	return !bIsDead && !IsStunned() && (GetWorld()->GetTimeSeconds() - LastAttackTime) >= AttackCooldown;
}

void AEnemyBase::Stun(float Duration)
{
	if (bIsDead || Duration <= 0.f) return;
	StunnedUntil = FMath::Max(StunnedUntil, GetWorld()->GetTimeSeconds() + Duration);
}

bool AEnemyBase::IsStunned() const
{
	return bEmerging || (GetWorld() && GetWorld()->GetTimeSeconds() < StunnedUntil);
}

void AEnemyBase::BeginEmerge(const FVector& SurfaceLocation, float Yaw)
{
	if (bIsDead || bEmerging) return;
	bEmerging = true;
	EmergeSurface = SurfaceLocation;
	EmergeYaw = Yaw;
	EmergeSavedCollision = GetCapsuleComponent()->GetCollisionEnabled();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
}

void AEnemyBase::EndEmerge()
{
	if (!bEmerging) return;
	bEmerging = false;
	SetActorLocationAndRotation(EmergeSurface, FRotator(0.f, EmergeYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCapsuleComponent()->SetCollisionEnabled(EmergeSavedCollision);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling); // se repose d'elle-même sur le sol
}

void AEnemyBase::PerformAttack(AActor* Target)
{
	if (!Target || !CanAttack()) return;
	LastAttackTime = GetWorld()->GetTimeSeconds();

	if (AttackAnims.Num() > 0)
	{
		UAnimSequenceBase* Anim = AttackAnims[FMath::RandRange(0, AttackAnims.Num() - 1)];
		UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
		if (Anim && AnimInstance)
		{
			AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), 0.08f, 0.2f, AttackMontageRate);
		}
	}

	if (EnemyType == EEnemyType::Melee)
	{
		UGameplayStatics::ApplyDamage(Target, AttackDamage, GetController(), this, UDamageType::StaticClass());
	}
	else if (ProjectileClass)
	{
		const FVector Start = GetActorLocation() + GetActorForwardVector() * 80.f + FVector(0, 0, 40.f);
		const FVector TargetPoint = Target->GetActorLocation();
		const FRotator Aim = (TargetPoint - Start).Rotation();

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.Instigator = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		if (AEnemyProjectile* P = GetWorld()->SpawnActor<AEnemyProjectile>(ProjectileClass, Start, Aim, Params))
		{
			P->Damage = AttackDamage;
			// Évite que le projectile touche son lanceur
			if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(P->GetRootComponent()))
			{
				Root->IgnoreActorWhenMoving(this, true);
			}
		}
	}
}

float AEnemyBase::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                             AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (bIsDead) return 0.f;
	EndEmerge(); // un coup l'arrache du sol

	Health -= Applied;
	PlayHitFeedback(Applied, DamageCauser, Health <= 0.f);

	// Nombre de dégâts flottant
	if (Applied > 0.f)
	{
		const EKLDamageKind Kind = Health <= 0.f ? EKLDamageKind::Kill
			: (Applied >= UKLVFXSettings::Get()->HeavyHitDamage ? EKLDamageKind::DealtHeavy : EKLDamageKind::Dealt);
		UKLCombatFeedbackSubsystem::ShowDamage(this, Applied, Kind);
	}

	// Un bandit attaqué donne l'alerte à tout son camp
	if (ABanditCamp* Camp = HomeCamp.Get())
	{
		Camp->RaiseAlarm();
	}
	if (Health <= 0.f)
	{
		Die(EventInstigator);
		return Applied;
	}

	// Sursaut : un coup du joueur interrompt brièvement l'ennemi
	const APawn* CauserPawn = Cast<APawn>(DamageCauser);
	if (Applied > 0.f && CauserPawn && CauserPawn->IsPlayerControlled() && !IsStunned())
	{
		Stun(HitFlinchDuration);
	}
	return Applied;
}

void AEnemyBase::PlayHitFeedback(float Damage, const AActor* Causer, bool bKillingBlow)
{
	if (Damage <= 0.f) return;

	FVector Normal;
	const FVector Point = UKLVFX::GetHitPoint(this, Causer, &Normal);
	const bool bHeavy = Damage >= UKLVFXSettings::Get()->HeavyHitDamage;

	UKLVFX::Play(this, bHeavy ? EKLVFX::HitHeavy : EKLVFX::HitLight, Point, Normal.Rotation());
	UKLVFX::FlashMesh(GetMesh());

	if (bKillingBlow)
	{
		UKLVFX::Play(this, EKLVFX::HitKill, GetActorLocation(), Normal.Rotation());

		// Ralenti quand c'est le joueur qui achève
		const APawn* CauserPawn = Cast<APawn>(Causer);
		const UKLVFXSettings* Settings = UKLVFXSettings::Get();
		if (Settings->bKillSlowMo && CauserPawn && CauserPawn->IsPlayerControlled())
		{
			UKLVFX::SlowMo(this, Settings->KillSlowMoScale, Settings->KillSlowMoDuration);
		}
	}
}

void AEnemyBase::AwardKillXP(AController* Killer)
{
	// XP au joueur (le tueur s'il est connu, sinon le joueur local)
	const APawn* KillerPawn = Killer ? Killer->GetPawn().Get() : UGameplayStatics::GetPlayerPawn(this, 0);
	if (UProgressionComponent* Progression = KillerPawn ? KillerPawn->FindComponentByClass<UProgressionComponent>() : nullptr)
	{
		Progression->AddXP(XPReward);
	}
}

void AEnemyBase::Die(AController* Killer)
{
	bIsDead = true;
	AwardKillXP(Killer);

	GetWorldTimerManager().ClearTimer(DamageWidgetTimer);
	if (CachedDamageWidget) CachedDamageWidget->SetVisibility(false);

	if (AController* C = GetController())
	{
		C->UnPossess();
		C->Destroy();
	}

	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);

	SetLifeSpan(4.f); // Détruit => le spawner décrémente son compteur
}