#include "TaijutsuComponent.h"
#include "../EnemyPlugins/Base/EnemyBase.h"
#include "../Player/PlayerStatsComponent.h"
#include "../Player/PlayerLocomotionComponent.h"
#include "../Player/KLPlayerCharacter.h"
#include "../Stats/ProgressionComponent.h"
#include "../VFX/KLVFX.h"
#include "NiagaraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "AlphaBlend.h"
#include "Animation/AnimSequenceBase.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace TaijutsuAnims
{
	static const TCHAR* Attack1 = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01");
	static const TCHAR* Attack2 = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02");
	static const TCHAR* Attack3 = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03");
	static const TCHAR* Charged = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack");
	static const TCHAR* Dash    = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash");
	static const TCHAR* Jump    = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Jump.MM_Jump");
	static const TCHAR* WallJump = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_WallJump.MM_WallJump");

	static UAnimSequenceBase* Load(const TCHAR* Path)
	{
		return Cast<UAnimSequenceBase>(FSoftObjectPath(Path).TryLoad());
	}
}

// ---------------------------------------------------------------------------
// Techniques par défaut
// ---------------------------------------------------------------------------
UTaijutsuComponent::UTaijutsuComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	auto Add = [this](ETaijutsuSkillType Type, const TCHAR* Name, const TCHAR* Desc, int32 Level, float Cooldown,
	                  float Stamina, float Damage, const TCHAR* Anim, float Rate, FLinearColor Color) -> FTaijutsuSkill&
	{
		FTaijutsuSkill& S = Skills.AddDefaulted_GetRef();
		S.Type = Type;
		S.Name = FText::FromString(Name);
		S.Description = FText::FromString(Desc);
		S.UnlockLevel = Level;
		S.Cooldown = Cooldown;
		S.StaminaCost = Stamina;
		S.Damage = Damage;
		S.Animation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(Anim));
		S.AnimPlayRate = Rate;
		S.Color = Color;
		return S;
	};

	{
		FTaijutsuSkill& S = Add(ETaijutsuSkillType::DashStrike, TEXT("Ru\u00E9e du faucon"),
			TEXT("Fonce droit devant et frappe tous les ennemis sur le passage."),
			1, 4.f, 12.f, 22.f, TaijutsuAnims::Dash, 1.3f, FLinearColor(0.35f, 0.7f, 1.f));
		S.Range = 650.f; S.Radius = 170.f; S.Knockback = 700.f; S.LaunchUp = 120.f; S.StunDuration = 0.4f;
	}
	{
		FTaijutsuSkill& S = Add(ETaijutsuSkillType::SpinKick, TEXT("Tourbillon de la feuille"),
			TEXT("Coup de pied circulaire qui repousse tous les ennemis autour de soi."),
			2, 6.f, 18.f, 18.f, TaijutsuAnims::Attack3, 1.6f, FLinearColor(0.4f, 0.9f, 0.4f));
		S.Radius = 300.f; S.Knockback = 900.f; S.LaunchUp = 250.f; S.StunDuration = 0.6f;
	}
	{
		FTaijutsuSkill& S = Add(ETaijutsuSkillType::RisingUppercut, TEXT("Dragon ascendant"),
			TEXT("Uppercut qui projette l'ennemi dans les airs et l'\u00E9tourdit."),
			4, 8.f, 20.f, 28.f, TaijutsuAnims::Attack2, 1.3f, FLinearColor(1.f, 0.55f, 0.15f));
		S.Range = 240.f; S.Knockback = 150.f; S.LaunchUp = 1100.f; S.StunDuration = 1.5f;
	}
	{
		FTaijutsuSkill& S = Add(ETaijutsuSkillType::Flurry, TEXT("Rafale des cent poings"),
			TEXT("Encha\u00EEne une pluie de coups rapides devant soi. Le dernier coup \u00E9jecte."),
			6, 10.f, 25.f, 7.f, TaijutsuAnims::Attack1, 2.4f, FLinearColor(1.f, 0.3f, 0.25f));
		S.Range = 240.f; S.Hits = 7; S.Duration = 1.2f; S.Knockback = 900.f; S.LaunchUp = 200.f; S.StunDuration = 0.35f;
	}
	{
		FTaijutsuSkill& S = Add(ETaijutsuSkillType::AxeKick, TEXT("Talon c\u00E9leste"),
			TEXT("Bondit dans les airs puis s'\u00E9crase au sol : d\u00E9g\u00E2ts de zone et \u00E9tourdissement."),
			8, 13.f, 28.f, 40.f, TaijutsuAnims::Jump, 1.2f, FLinearColor(0.7f, 0.45f, 1.f));
		S.Radius = 380.f; S.Knockback = 700.f; S.LaunchUp = 450.f; S.StunDuration = 1.5f;
	}
	{
		FTaijutsuSkill& S = Add(ETaijutsuSkillType::IronStance, TEXT("Posture de fer"),
			TEXT("Invuln\u00E9rable un court instant et lib\u00E8re une onde qui repousse les ennemis."),
			10, 16.f, 20.f, 10.f, TaijutsuAnims::Charged, 1.5f, FLinearColor(0.75f, 0.8f, 0.9f));
		S.Radius = 350.f; S.Knockback = 1100.f; S.LaunchUp = 200.f; S.StunDuration = 1.f; S.Duration = 1.5f;
	}
	{
		FTaijutsuSkill& S = Add(ETaijutsuSkillType::Lotus, TEXT("Lotus"),
			TEXT("Se jette sur l'ennemi le plus proche, l'envoie en l'air et le fracasse au sol."),
			13, 20.f, 35.f, 75.f, TaijutsuAnims::Attack2, 1.4f, FLinearColor(1.f, 0.45f, 0.75f));
		S.Range = 900.f; S.Radius = 250.f; S.Knockback = 400.f; S.LaunchUp = 1200.f; S.StunDuration = 2.2f;
	}
	{
		FTaijutsuSkill& S = Add(ETaijutsuSkillType::Gates, TEXT("Ouverture des portes"),
			TEXT("Lib\u00E8re sa force int\u00E9rieure : +50 % de d\u00E9g\u00E2ts et +25 % de vitesse, mais fatigue beaucoup."),
			16, 45.f, 30.f, 0.f, TaijutsuAnims::Charged, 1.f, FLinearColor(0.3f, 1.f, 0.6f));
		S.Duration = 12.f;
	}
	{
		FTaijutsuSkill& S = Add(ETaijutsuSkillType::TigerBlast, TEXT("Souffle du tigre"),
			TEXT("Concentre toute sa puissance dans un coup qui balaie tout devant soi."),
			20, 60.f, 50.f, 130.f, TaijutsuAnims::Charged, 0.9f, FLinearColor(1.f, 0.8f, 0.2f));
		S.Range = 750.f; S.Knockback = 2200.f; S.LaunchUp = 500.f; S.StunDuration = 2.5f;
	}
}

void UTaijutsuComponent::BeginPlay()
{
	Super::BeginPlay();

	Character = Cast<ACharacter>(GetOwner());
	if (!Character) return;

	Stats = Character->FindComponentByClass<UPlayerStatsComponent>();
	Locomotion = Character->FindComponentByClass<UPlayerLocomotionComponent>();

	Progression = Character->FindComponentByClass<UProgressionComponent>();
	Player = Cast<AKLPlayerCharacter>(Character);

	CooldownEnd.Init(0.f, Skills.Num());
	LastKnownLevel = GetPlayerLevel();
}

void UTaijutsuComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SkillInput && Character)
	{
		if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
		{
			PC->PopInputComponent(SkillInput);
		}
	}
	if (GetWorld())
	{
		for (FTimerHandle& T : ActiveTimers) GetWorld()->GetTimerManager().ClearTimer(T);
		if (HitStopTimer.IsValid())
		{
			GetWorld()->GetTimerManager().ClearTimer(HitStopTimer);
			UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		}
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------
// Touches : & é " ' ( - è _ ç  (AZERTY)  et  1 à 9  (QWERTY)
// ---------------------------------------------------------------------------
FText UTaijutsuComponent::GetSlotKeyLabel(int32 Index)
{
	static const TCHAR* Labels[] = { TEXT("&"), TEXT("\u00E9"), TEXT("\""), TEXT("'"), TEXT("("), TEXT("-"), TEXT("\u00E8"), TEXT("_"), TEXT("\u00E7") };
	return Index >= 0 && Index < UE_ARRAY_COUNT(Labels) ? FText::FromString(Labels[Index]) : FText::AsNumber(Index + 1);
}

void UTaijutsuComponent::TryBindKeys()
{
	if (SkillInput || !bBindKeys || !Character) return;

	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC || !PC->IsLocalController()) return;

	const FKey Azerty[] = { EKeys::Ampersand, EKeys::E_AccentAigu, EKeys::Quote, EKeys::Apostrophe,
	                        EKeys::LeftParantheses, EKeys::Hyphen, EKeys::E_AccentGrave, EKeys::Underscore, EKeys::C_Cedille };
	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five,
	                        EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };

	SkillInput = NewObject<UInputComponent>(this, TEXT("TaijutsuInput"));
	SkillInput->bBlockInput = false;

	for (int32 i = 0; i < 9; ++i)
	{
		for (const FKey& Key : { Azerty[i], Digits[i] })
		{
			FInputKeyBinding Binding(FInputChord(Key), IE_Pressed);
			Binding.bConsumeInput = true;
			Binding.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this, i]() { UseSkill(i); });
			SkillInput->KeyBindings.Emplace(MoveTemp(Binding));
		}
	}

	PC->PushInputComponent(SkillInput);
}

// ---------------------------------------------------------------------------
// État
// ---------------------------------------------------------------------------
int32 UTaijutsuComponent::GetPlayerLevel() const
{
	return Progression ? Progression->Level : 1;
}

float UTaijutsuComponent::GetDamageMultiplier() const
{
	float Mult = Progression ? Progression->DamageMultiplier : 1.f;
	if (IsGatesActive()) Mult *= 1.5f;
	return FMath::Max(Mult, 0.f);
}

bool UTaijutsuComponent::IsGatesActive() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < GatesUntil;
}

bool UTaijutsuComponent::IsSkillUnlocked(int32 Index) const
{
	return Skills.IsValidIndex(Index) && GetPlayerLevel() >= Skills[Index].UnlockLevel;
}

float UTaijutsuComponent::GetCooldownRemaining(int32 Index) const
{
	if (!CooldownEnd.IsValidIndex(Index) || !GetWorld()) return 0.f;
	return FMath::Max(0.f, CooldownEnd[Index] - GetWorld()->GetTimeSeconds());
}

float UTaijutsuComponent::GetCooldownPercent(int32 Index) const
{
	if (!Skills.IsValidIndex(Index) || Skills[Index].Cooldown <= 0.f) return 0.f;
	return FMath::Clamp(GetCooldownRemaining(Index) / Skills[Index].Cooldown, 0.f, 1.f);
}

bool UTaijutsuComponent::HasEnoughStamina(int32 Index) const
{
	return !Skills.IsValidIndex(Index) || !Stats || Stats->CurrentStamina >= Skills[Index].StaminaCost;
}

void UTaijutsuComponent::CheckUnlocks()
{
	const int32 Level = GetPlayerLevel();
	if (Level > LastKnownLevel && LastKnownLevel > 0)
	{
		for (int32 i = 0; i < Skills.Num(); ++i)
		{
			if (Skills[i].UnlockLevel > LastKnownLevel && Skills[i].UnlockLevel <= Level)
			{
				OnSkillUnlocked.Broadcast(i);
			}
		}
	}
	LastKnownLevel = Level;
}

void UTaijutsuComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Character) return;

	TryBindKeys();
	CheckUnlocks();

	// Fin de la technique : on rend le root motion aux animations (combo de base du personnage)
	if (bRootMotionOverridden && GetWorld()->GetTimeSeconds() >= BusyUntil + 0.25f && PendingSlamSkill == INDEX_NONE)
	{
		SetIgnoreRootMotion(false);
	}

	// Écrasement du Talon céleste : dès qu'on touche le sol (ou après un délai de sécurité)
	if (PendingSlamSkill != INDEX_NONE && Skills.IsValidIndex(PendingSlamSkill))
	{
		UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		const float Now = GetWorld()->GetTimeSeconds();
		const bool bLanded = Move && Move->IsMovingOnGround() && Now >= SlamNotBefore;
		if (bLanded || GetWorld()->GetTimeSeconds() >= SlamDeadline)
		{
			const FTaijutsuSkill& Skill = Skills[PendingSlamSkill];
			PendingSlamSkill = INDEX_NONE;

			const FVector Loc = Character->GetActorLocation();
			PlayAnim(Skill, TaijutsuAnims::Load(TaijutsuAnims::Charged), 2.5f);
			UKLVFX::Play(this, EKLVFX::SkillSlam, GetFeetLocation(), FRotator::ZeroRotator, Skill.Radius / 300.f);
			UKLVFX::SpawnCrater(this, GetFeetLocation(), Skill.Radius * 0.55f);
			for (AEnemyBase* Enemy : FindEnemies(Loc, Skill.Radius))
			{
				HitEnemy(Enemy, Skill.Damage, Enemy->GetActorLocation() - Loc, Skill.Knockback, Skill.LaunchUp, Skill.StunDuration);
			}
			HitStop(0.1f, 0.08f);
		}
	}
}

// ---------------------------------------------------------------------------
// Lancement
// ---------------------------------------------------------------------------
bool UTaijutsuComponent::UseSkill(int32 Index)
{
	if (!Character || !Skills.IsValidIndex(Index)) return false;

	if (!IsSkillUnlocked(Index))
	{
		OnSkillFailed.Broadcast(Index, ETaijutsuFailReason::Locked);
		return false;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if ((Player && Player->IsDead()) || Now < BusyUntil || PendingSlamSkill != INDEX_NONE)
	{
		OnSkillFailed.Broadcast(Index, ETaijutsuFailReason::Busy);
		return false;
	}
	if (GetCooldownRemaining(Index) > 0.f)
	{
		OnSkillFailed.Broadcast(Index, ETaijutsuFailReason::Cooldown);
		return false;
	}
	if (!HasEnoughStamina(Index))
	{
		OnSkillFailed.Broadcast(Index, ETaijutsuFailReason::Stamina);
		return false;
	}

	// Nettoie les timers terminés
	ActiveTimers.RemoveAll([this](const FTimerHandle& H) { return !GetWorld()->GetTimerManager().IsTimerActive(H); });

	const FTaijutsuSkill& Skill = Skills[Index];
	if (Stats) Stats->ModifyStamina(-Skill.StaminaCost);
	CooldownEnd[Index] = Now + Skill.Cooldown;

	// Temps pendant lequel on ne peut pas enchaîner une autre technique
	float CastTime = 0.4f;
	switch (Skill.Type)
	{
	case ETaijutsuSkillType::DashStrike:     CastTime = 0.35f; DoDashStrike(Skill); break;
	case ETaijutsuSkillType::SpinKick:       CastTime = 0.45f; DoSpinKick(Skill); break;
	case ETaijutsuSkillType::RisingUppercut: CastTime = 0.45f; DoRisingUppercut(Skill); break;
	case ETaijutsuSkillType::Flurry:         CastTime = Skill.Duration + 0.15f; DoFlurry(Skill); break;
	case ETaijutsuSkillType::AxeKick:        CastTime = 0.6f; PendingSlamSkill = Index; DoAxeKick(Skill); break;
	case ETaijutsuSkillType::IronStance:     CastTime = 0.4f; DoIronStance(Skill); break;
	case ETaijutsuSkillType::Lotus:          CastTime = 1.1f; DoLotus(Skill); break;
	case ETaijutsuSkillType::Gates:          CastTime = 0.5f; DoGates(Skill); break;
	case ETaijutsuSkillType::TigerBlast:     CastTime = 0.9f; DoTigerBlast(Skill); break;
	}
	BusyUntil = Now + FMath::Max(GlobalCooldown, CastTime);
	SetIgnoreRootMotion(true);

	OnSkillUsed.Broadcast(Index);
	return true;
}

// ---------------------------------------------------------------------------
// Outils
// ---------------------------------------------------------------------------
void UTaijutsuComponent::SetIgnoreRootMotion(bool bIgnore)
{
	UAnimInstance* AnimInstance = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance || bIgnore == bRootMotionOverridden) return;

	if (bIgnore)
	{
		SavedRootMotionMode = static_cast<uint8>(AnimInstance->RootMotionMode.GetValue());
		AnimInstance->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}
	else
	{
		AnimInstance->SetRootMotionMode(static_cast<ERootMotionMode::Type>(SavedRootMotionMode));
	}
	bRootMotionOverridden = bIgnore;
}

void UTaijutsuComponent::PlayAnim(const FTaijutsuSkill& Skill, UAnimSequenceBase* Override, float RateOverride)
{
	UAnimSequenceBase* Anim = Override ? Override : Skill.Animation.LoadSynchronous();
	if (!Anim || !Character->GetMesh()) return;

	if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
	{
		// Techniques : corps entier (sauts, ruées), avec des fondus adoucis pour ne pas « claquer » la pose
		FAlphaBlendArgs BlendIn(0.1f);
		BlendIn.BlendOption = EAlphaBlendOption::HermiteCubic;
		FAlphaBlendArgs BlendOut(0.28f);
		BlendOut.BlendOption = EAlphaBlendOption::Sinusoidal;
		AnimInstance->PlaySlotAnimationAsDynamicMontage_WithBlendArgs(Anim, TEXT("DefaultSlot"), BlendIn, BlendOut,
			RateOverride > 0.f ? RateOverride : Skill.AnimPlayRate);
	}
}

void UTaijutsuComponent::FaceCameraDirection()
{
	if (const AController* C = Character->GetController())
	{
		Character->SetActorRotation(FRotator(0.f, C->GetControlRotation().Yaw, 0.f));
	}
}

FVector UTaijutsuComponent::GetForward2D() const
{
	return Character->GetActorForwardVector().GetSafeNormal2D();
}

TArray<AEnemyBase*> UTaijutsuComponent::FindEnemies(const FVector& Center, float Radius, float ConeHalfAngleDeg) const
{
	TArray<AEnemyBase*> Result;

	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TaijutsuHit), false, Character);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(Radius), Params);

	const FVector Forward = GetForward2D();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(ConeHalfAngleDeg));

	for (const FOverlapResult& O : Overlaps)
	{
		AEnemyBase* Enemy = Cast<AEnemyBase>(O.GetActor());
		if (!Enemy || Enemy->IsDead() || Result.Contains(Enemy)) continue;

		if (ConeHalfAngleDeg < 180.f)
		{
			const FVector To = (Enemy->GetActorLocation() - Character->GetActorLocation()).GetSafeNormal2D();
			// Les ennemis collés au joueur comptent toujours
			const bool bVeryClose = FVector::DistSquared2D(Enemy->GetActorLocation(), Character->GetActorLocation()) < FMath::Square(90.f);
			if (!bVeryClose && FVector::DotProduct(Forward, To) < MinDot) continue;
		}
		Result.Add(Enemy);
	}
	return Result;
}

FVector UTaijutsuComponent::GetFeetLocation() const
{
	return Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FVector UTaijutsuComponent::GetFrontLocation(float Distance) const
{
	return Character->GetActorLocation() + GetForward2D() * Distance;
}

void UTaijutsuComponent::HitEnemy(AEnemyBase* Enemy, float Damage, const FVector& PushDir, float Knockback, float LaunchUp, float Stun)
{
	if (!Enemy || Enemy->IsDead()) return;

	if (Damage > 0.f)
	{
		UGameplayStatics::ApplyDamage(Enemy, Damage * GetDamageMultiplier(), Character->GetController(), Character, UDamageType::StaticClass());
	}
	if (Enemy->IsDead()) return;

	Enemy->Stun(Stun);
	const FVector Push = PushDir.GetSafeNormal2D() * Knockback + FVector(0.f, 0.f, LaunchUp);
	if (!Push.IsNearlyZero())
	{
		Enemy->LaunchCharacter(Push, true, true);
	}
}

void UTaijutsuComponent::HitStop(float Scale, float RealSeconds)
{
	if (!bHitStop) return;
	UGameplayStatics::SetGlobalTimeDilation(this, Scale);
	// Le timer est lui-même ralenti : on compense pour obtenir RealSeconds en temps réel
	GetWorld()->GetTimerManager().SetTimer(HitStopTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}), FMath::Max(RealSeconds * Scale, 0.001f), false);
}

/** Lance une fonction après un délai, en gardant le timer pour pouvoir l'annuler. */
#define TAIJUTSU_AFTER(Delay, Body) \
	{ FTimerHandle& _H = ActiveTimers.AddDefaulted_GetRef(); \
	  GetWorld()->GetTimerManager().SetTimer(_H, FTimerDelegate::CreateWeakLambda(this, Body), Delay, false); }

// ---------------------------------------------------------------------------
// Techniques
// ---------------------------------------------------------------------------
void UTaijutsuComponent::DoDashStrike(const FTaijutsuSkill& Skill)
{
	FaceCameraDirection();
	PlayAnim(Skill);

	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	const float DashTime = 0.22f;
	const float Speed = Skill.Range / DashTime;
	const FVector Dir = GetForward2D();

	// Sans friction pendant la ruée, puis on remet les réglages
	const float SavedFriction = Move->GroundFriction;
	const float SavedBraking = Move->BrakingDecelerationWalking;
	Move->GroundFriction = 0.f;
	Move->BrakingDecelerationWalking = 0.f;
	Character->LaunchCharacter(Dir * Speed, true, false);

	// Touche les ennemis sur le passage, plusieurs fois par seconde pendant la ruée
	TSharedRef<TSet<TWeakObjectPtr<AEnemyBase>>> AlreadyHit = MakeShared<TSet<TWeakObjectPtr<AEnemyBase>>>();
	const int32 Steps = 6;
	for (int32 i = 1; i <= Steps; ++i)
	{
		TAIJUTSU_AFTER(DashTime * i / Steps, ([this, Skill, Dir, AlreadyHit]()
		{
			UKLVFX::Play(this, EKLVFX::SkillDash, GetFeetLocation(), Dir.Rotation(), 1.f, false);
			for (AEnemyBase* Enemy : FindEnemies(Character->GetActorLocation(), Skill.Radius))
			{
				if (AlreadyHit->Contains(Enemy)) continue;
				AlreadyHit->Add(Enemy);
				HitEnemy(Enemy, Skill.Damage, Dir, Skill.Knockback, Skill.LaunchUp, Skill.StunDuration);
			}
		}));
	}

	TAIJUTSU_AFTER(DashTime, ([this, SavedFriction, SavedBraking]()
	{
		UCharacterMovementComponent* M = Character->GetCharacterMovement();
		M->GroundFriction = SavedFriction;
		M->BrakingDecelerationWalking = SavedBraking;
		M->Velocity *= 0.25f; // freinage net en fin de ruée
	}));
}

void UTaijutsuComponent::DoSpinKick(const FTaijutsuSkill& Skill)
{
	PlayAnim(Skill);
	TAIJUTSU_AFTER(0.18f, ([this, Skill]()
	{
		const FVector Loc = Character->GetActorLocation();
		UKLVFX::Play(this, EKLVFX::SkillSpin, GetFeetLocation(), FRotator::ZeroRotator, Skill.Radius / 250.f);
		const TArray<AEnemyBase*> Hit = FindEnemies(Loc, Skill.Radius);
		for (AEnemyBase* Enemy : Hit)
		{
			HitEnemy(Enemy, Skill.Damage, Enemy->GetActorLocation() - Loc, Skill.Knockback, Skill.LaunchUp, Skill.StunDuration);
		}
		if (Hit.Num() > 0) HitStop(0.15f, 0.05f);
	}));
}

void UTaijutsuComponent::DoRisingUppercut(const FTaijutsuSkill& Skill)
{
	FaceCameraDirection();
	PlayAnim(Skill);
	Character->LaunchCharacter(GetForward2D() * 350.f, true, false);

	TAIJUTSU_AFTER(0.2f, ([this, Skill]()
	{
		const TArray<AEnemyBase*> Hit = FindEnemies(Character->GetActorLocation(), Skill.Range, 60.f);
		UKLVFX::Play(this, EKLVFX::SkillUppercut, GetFrontLocation(90.f), FRotator(90.f, 0.f, 0.f));
		for (AEnemyBase* Enemy : Hit)
		{
			HitEnemy(Enemy, Skill.Damage, GetForward2D(), Skill.Knockback, Skill.LaunchUp, Skill.StunDuration);
		}
		if (Hit.Num() > 0) HitStop(0.1f, 0.07f);
	}));
}

void UTaijutsuComponent::DoFlurry(const FTaijutsuSkill& Skill)
{
	FaceCameraDirection();
	UAnimSequenceBase* AnimA = TaijutsuAnims::Load(TaijutsuAnims::Attack1);
	UAnimSequenceBase* AnimB = TaijutsuAnims::Load(TaijutsuAnims::Attack2);

	const int32 Hits = FMath::Max(1, Skill.Hits);
	const float Interval = FMath::Max(Skill.Duration, 0.2f) / Hits;

	for (int32 i = 0; i < Hits; ++i)
	{
		const bool bLast = (i == Hits - 1);
		TAIJUTSU_AFTER(0.05f + i * Interval, ([this, Skill, i, bLast, AnimA, AnimB]()
		{
			PlayAnim(Skill, (i % 2 == 0) ? AnimA : AnimB);
			Character->LaunchCharacter(GetForward2D() * 220.f, true, false);

			for (AEnemyBase* Enemy : FindEnemies(Character->GetActorLocation(), Skill.Range, 70.f))
			{
				HitEnemy(Enemy, bLast ? Skill.Damage * 3.f : Skill.Damage, GetForward2D(),
					bLast ? Skill.Knockback : 120.f, bLast ? Skill.LaunchUp : 0.f, Skill.StunDuration);
			}
			if (bLast)
			{
				UKLVFX::Play(this, EKLVFX::SkillFlurryFinish, GetFrontLocation(110.f), GetForward2D().Rotation());
				HitStop(0.1f, 0.07f);
			}
		}));
	}
}

void UTaijutsuComponent::DoAxeKick(const FTaijutsuSkill& Skill)
{
	FaceCameraDirection();
	PlayAnim(Skill);
	Character->LaunchCharacter(GetForward2D() * 350.f + FVector(0.f, 0.f, 750.f), true, true);
	SlamNotBefore = GetWorld()->GetTimeSeconds() + 0.45f;
	SlamDeadline = GetWorld()->GetTimeSeconds() + 1.5f;

	// Arrivé en haut : on plonge vers le sol (l'impact est géré dans Tick à l'atterrissage)
	TAIJUTSU_AFTER(0.4f, ([this]()
	{
		Character->LaunchCharacter(GetForward2D() * 200.f + FVector(0.f, 0.f, -2400.f), true, true);
	}));
}

void UTaijutsuComponent::DoIronStance(const FTaijutsuSkill& Skill)
{
	PlayAnim(Skill);
	if (Player) Player->SetInvulnerable(true);

	const FVector Loc = Character->GetActorLocation();
	UKLVFX::Play(this, EKLVFX::SkillIronWave, GetFeetLocation(), FRotator::ZeroRotator, Skill.Radius / 300.f);
	UKLVFX::SpawnCrater(this, GetFeetLocation(), Skill.Radius * 0.4f);
	for (AEnemyBase* Enemy : FindEnemies(Loc, Skill.Radius))
	{
		HitEnemy(Enemy, Skill.Damage, Enemy->GetActorLocation() - Loc, Skill.Knockback, Skill.LaunchUp, Skill.StunDuration);
	}

	TAIJUTSU_AFTER(FMath::Max(Skill.Duration, 0.1f), ([this]()
	{
		if (Player) Player->SetInvulnerable(false);
	}));
}

void UTaijutsuComponent::DoLotus(const FTaijutsuSkill& Skill)
{
	// Cible : l'ennemi le plus proche devant soi (ou autour si personne devant)
	const FVector Loc = Character->GetActorLocation();
	TArray<AEnemyBase*> Candidates = FindEnemies(Loc, Skill.Range, 70.f);
	if (Candidates.Num() == 0) Candidates = FindEnemies(Loc, Skill.Range);

	AEnemyBase* Target = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (AEnemyBase* E : Candidates)
	{
		const float D = FVector::DistSquared(E->GetActorLocation(), Loc);
		if (D < BestDist) { BestDist = D; Target = E; }
	}

	if (!Target)
	{
		// Personne à portée : simple ruée
		FTaijutsuSkill Dash = Skill;
		Dash.Range = 500.f; Dash.Radius = 170.f; Dash.Damage = Skill.Damage * 0.3f;
		DoDashStrike(Dash);
		return;
	}

	// 1) On se colle à la cible
	const FVector ToTarget = (Target->GetActorLocation() - Loc).GetSafeNormal2D();
	Character->SetActorRotation(ToTarget.Rotation());
	const FVector Arrive = Target->GetActorLocation() - ToTarget * 110.f;
	Character->SetActorLocation(FVector(Arrive.X, Arrive.Y, Loc.Z), true, nullptr, ETeleportType::TeleportPhysics);
	PlayAnim(Skill);

	// 2) Coup qui envoie la cible en l'air, on la suit
	TWeakObjectPtr<AEnemyBase> WeakTarget = Target;
	TAIJUTSU_AFTER(0.12f, ([this, Skill, WeakTarget]()
	{
		if (!WeakTarget.IsValid()) return;
		HitEnemy(WeakTarget.Get(), Skill.Damage * 0.25f, FVector::ZeroVector, 0.f, Skill.LaunchUp, Skill.StunDuration);
		Character->LaunchCharacter(FVector(0.f, 0.f, Skill.LaunchUp * 0.85f), true, true);
		PlayAnim(Skill, TaijutsuAnims::Load(TaijutsuAnims::WallJump), 1.2f);
	}));

	// 3) Saisie en l'air puis chute violente
	TAIJUTSU_AFTER(0.6f, ([this, WeakTarget]()
	{
		if (WeakTarget.IsValid() && !WeakTarget->IsDead())
		{
			WeakTarget->LaunchCharacter(FVector(0.f, 0.f, -2600.f), true, true);
		}
		Character->LaunchCharacter(FVector(0.f, 0.f, -1800.f), true, true);
	}));

	// 4) Impact
	TAIJUTSU_AFTER(0.85f, ([this, Skill, WeakTarget]()
	{
		const FVector Center = WeakTarget.IsValid() ? WeakTarget->GetActorLocation() : Character->GetActorLocation();
		if (WeakTarget.IsValid())
		{
			HitEnemy(WeakTarget.Get(), Skill.Damage * 0.75f, WeakTarget->GetActorLocation() - Character->GetActorLocation(),
				Skill.Knockback, 150.f, Skill.StunDuration);
		}
		UKLVFX::Play(this, EKLVFX::SkillLotusImpact, FVector(Center.X, Center.Y, GetFeetLocation().Z));
		UKLVFX::SpawnCrater(this, FVector(Center.X, Center.Y, GetFeetLocation().Z), 160.f);

		// Petite onde autour du point d'impact
		for (AEnemyBase* Enemy : FindEnemies(Center, Skill.Radius))
		{
			if (Enemy != WeakTarget.Get())
			{
				HitEnemy(Enemy, Skill.Damage * 0.2f, Enemy->GetActorLocation() - Center, 600.f, 200.f, 0.8f);
			}
		}
		HitStop(0.05f, 0.12f);
	}));
}

void UTaijutsuComponent::DoGates(const FTaijutsuSkill& Skill)
{
	PlayAnim(Skill);
	GatesUntil = GetWorld()->GetTimeSeconds() + Skill.Duration;

	if (Locomotion) Locomotion->SkillSpeedMultiplier = 1.25f;
	if (Stats) Stats->ModifyFatigue(15.f);

	// Aura tant que les portes sont ouvertes
	if (GatesAura) GatesAura->DestroyComponent();
	GatesAura = UKLVFX::PlayAttached(EKLVFX::SkillGatesAura, Character->GetMesh(), NAME_None, FVector::ZeroVector, 1.f, false);
	UKLVFX::PlayShake(this, EKLVFX::SkillIronWave, Character->GetActorLocation(), 0.6f);

	TAIJUTSU_AFTER(Skill.Duration, ([this]()
	{
		if (Locomotion) Locomotion->SkillSpeedMultiplier = 1.f;
		if (GatesAura)
		{
			GatesAura->Deactivate();
			GatesAura->SetAutoDestroy(true);
			GatesAura = nullptr;
		}
	}));
}

void UTaijutsuComponent::DoTigerBlast(const FTaijutsuSkill& Skill)
{
	FaceCameraDirection();
	PlayAnim(Skill);

	TAIJUTSU_AFTER(0.55f, ([this, Skill]()
	{
		Character->LaunchCharacter(GetForward2D() * 400.f, true, false);
		UKLVFX::Play(this, EKLVFX::SkillTigerBlast, GetFrontLocation(Skill.Range * 0.4f), GetForward2D().Rotation(), Skill.Range / 500.f);
		const TArray<AEnemyBase*> Hit = FindEnemies(Character->GetActorLocation(), Skill.Range, 35.f);
		for (AEnemyBase* Enemy : Hit)
		{
			HitEnemy(Enemy, Skill.Damage, GetForward2D(), Skill.Knockback, Skill.LaunchUp, Skill.StunDuration);
		}
		HitStop(0.05f, Hit.Num() > 0 ? 0.15f : 0.05f);
	}));
}

#undef TAIJUTSU_AFTER
