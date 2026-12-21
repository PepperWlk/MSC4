#include "KLCreatureSpecies.h"
#include "KLCreatureAnimInstance.h"
#include "../../Player/KLPlayerCharacter.h"
#include "../../VFX/KLVFX.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

namespace
{
	template <typename T>
	T* FindAsset(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinder<T> Finder(Path);
		return Finder.Succeeded() ? Finder.Object : nullptr;
	}

	void SetupBody(ACharacter* C, const TCHAR* MeshPath, float Radius, float HalfHeight)
	{
		C->GetCapsuleComponent()->InitCapsuleSize(Radius, HalfHeight);
		if (USkeletalMesh* Mesh = FindAsset<USkeletalMesh>(MeshPath))
		{
			C->GetMesh()->SetSkeletalMeshAsset(Mesh);
		}
		// L'origine des modèles est au sol : on la cale sous la capsule
		C->GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -HalfHeight));
	}

	APawn* GetPlayer(const UObject* Ctx)
	{
		APawn* P = UGameplayStatics::GetPlayerPawn(Ctx, 0);
		return AKLCreature::IsTargetAlive(P) ? P : nullptr;
	}
}

// =====================================================================================
//  Brouteur
// =====================================================================================

AKLGrazer::AKLGrazer()
{
	SetupBody(this, TEXT("/Game/Creatures/Grazer/SK_Grazer.SK_Grazer"), 90.f, 115.f);
	AnimIdle   = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/Grazer/AS_Grazer_Idle.AS_Grazer_Idle"));
	AnimWalk   = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/Grazer/AS_Grazer_Walk.AS_Grazer_Walk"));
	AnimRun    = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/Grazer/AS_Grazer_Run.AS_Grazer_Run"));
	AnimDeath  = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/Grazer/AS_Grazer_Death.AS_Grazer_Death"));
	AnimGraze  = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/Grazer/AS_Grazer_Graze.AS_Grazer_Graze"));

	// Pas de 0,9 m par cycle de 1,33 s ; galop de 1,7 m en 0,67 s
	WalkAnimSpeed = 68.f;
	RunAnimSpeed = 255.f;
	MaxAnimRate = 2.2f;

	MaxHealth = 140.f;
	XPReward = 20.f;
	AttackDamage = 0.f;
	HomeRadius = 2500.f;
	CorpseLifeSpan = 90.f;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 120.f, 0.f);
}

void AKLGrazer::BeginPlay()
{
	Super::BeginPlay();
	SetMoveSpeed(WanderSpeed);
	StartIdle(0.5f, 6.f);
}

void AKLGrazer::StartIdle(float MinTime, float MaxTime)
{
	State = EKLGrazerState::Idle;
	StateUntil = GetWorld()->GetTimeSeconds() + FMath::FRandRange(MinTime, MaxTime);
}

AActor* AKLGrazer::FindThreat() const
{
	const FVector Me = GetActorLocation();

	if (AActor* Attacker = GetRecentAttacker(10.f)) return Attacker;

	if (APawn* Player = GetPlayer(this))
	{
		float Radius = PlayerFearRadius;
		if (Player->GetVelocity().Size2D() > 380.f) Radius = PlayerFearRadiusRunning;
		if (FVector::Dist2D(Me, Player->GetActorLocation()) < Radius) return Player;
	}

	for (TActorIterator<AKLReaper> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && FVector::Dist2D(Me, It->GetActorLocation()) < PredatorFearRadius) return *It;
	}
	return nullptr;
}

void AKLGrazer::OnHerdAlarm(AActor* Threat)
{
	if (IsDead() || !Threat) return;
	FleeFrom = Threat;
	bPendingAlarm = true;
}

void AKLGrazer::StartFlee(AKLCreatureAIController* AI, AActor* Threat, bool bWarnHerd)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (State == EKLGrazerState::Graze) StopAction(0.25f);
	State = EKLGrazerState::Flee;
	StateUntil = Now + FMath::FRandRange(6.f, 9.f);
	NextFleeRepath = Now + 1.5f;
	FleeFrom = Threat;
	SetMoveSpeed(FleeSpeed);

	// Direction opposée à la menace, un peu au hasard pour que le troupeau s'étale
	const FVector Me = GetActorLocation();
	FVector Away = (Me - Threat->GetActorLocation()).GetSafeNormal2D();
	if (Away.IsNearlyZero()) Away = GetActorForwardVector();
	// Point d'arrivée : nettement plus loin de la menace, et chemin qui ne la frôle pas
	// (sinon le contournement d'un rocher peut le faire passer sous le nez du joueur)
	const FVector ThreatLoc = Threat->GetActorLocation();
	const float DistNow = FVector::Dist2D(Me, ThreatLoc);
	bool bFound = false;
	for (int32 Try = 0; Try < 8 && !bFound; ++Try)
	{
		const float Range = Try < 4 ? 2200.f : 1200.f;
		const FVector Dir = Away.RotateAngleAxis(FMath::FRandRange(-40.f, 40.f) + (Try % 4) * ((Try & 1) ? 30.f : -30.f), FVector::UpVector);
		FVector Dest;
		if (!FindNavPoint(Me + Dir * Range, 500.f, Dest)) continue;
		if (FVector::Dist2D(Dest, ThreatLoc) < DistNow + Range * 0.5f) continue;

		UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Me, Dest, this);
		if (!Path || !Path->IsValid() || Path->IsPartial()) continue;
		bool bSafe = true;
		for (const FVector& P : Path->PathPoints)
		{
			if (FVector::Dist2D(P, ThreatLoc) < FMath::Min(DistNow, 700.f)) { bSafe = false; break; }
		}
		bFound = bSafe && AI->MoveToPoint(Dest, 150.f);
	}
	if (!bFound) AI->MoveToPoint(Me + Away * 1000.f, 150.f);

	if (bWarnHerd)
	{
		for (TActorIterator<AKLGrazer> It(GetWorld()); It; ++It)
		{
			if (*It != this && FVector::Dist2D(Me, It->GetActorLocation()) < HerdAlarmRadius)
			{
				It->OnHerdAlarm(Threat);
			}
		}
	}
}

void AKLGrazer::TickBrain(AKLCreatureAIController* AI, float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();

	// ---------- Danger ----------
	AActor* Threat = FindThreat();
	if (!Threat && bPendingAlarm && IsTargetAlive(FleeFrom.Get())) Threat = FleeFrom.Get();
	const bool bAlarm = bPendingAlarm;
	bPendingAlarm = false;

	if (Threat)
	{
		if (State != EKLGrazerState::Flee || Now >= NextFleeRepath || !AI->IsMoving())
		{
			// Celui qui voit le danger lui-même prévient les autres (pas de chaîne infinie d'alarmes)
			StartFlee(AI, Threat, !bAlarm && State != EKLGrazerState::Flee);
		}
		return;
	}

	switch (State)
	{
	case EKLGrazerState::Flee:
	{
		// Arrivé au bout de sa course mais le danger est encore proche : il repart
		AActor* From = FleeFrom.Get();
		const bool bStillClose = IsTargetAlive(From) && FVector::Dist2D(GetActorLocation(), From->GetActorLocation()) < 3500.f;
		if (Now < StateUntil && !AI->IsMoving() && bStillClose && Now >= NextFleeRepath)
		{
			StartFlee(AI, From, false);
		}
		else if (Now >= StateUntil || (!AI->IsMoving() && !bStillClose))
		{
			AI->StopMovement();
			SetMoveSpeed(WanderSpeed);
			StartIdle(2.f, 4.f); // il reprend son souffle
		}
		return;
	}

	case EKLGrazerState::Idle:
	{
		if (Now < StateUntil) return;
		FVector Dest;
		const bool bFarFromHome = FVector::Dist2D(GetActorLocation(), Home) > HomeRadius;
		if (!bFarFromHome && AnimGraze && FMath::FRand() < 0.45f)
		{
			State = EKLGrazerState::Graze;
			StateUntil = Now + FMath::FRandRange(8.f, 20.f);
			PlayAction(AnimGraze, FMath::FRandRange(0.9f, 1.1f), true, false, 0.6f, 0.6f);
		}
		else if (FindNavPoint(bFarFromHome ? Home : GetActorLocation(), bFarFromHome ? HomeRadius * 0.5f : 900.f, Dest)
		         && FVector::Dist2D(Dest, Home) < HomeRadius && AI->MoveToPoint(Dest, 100.f))
		{
			State = EKLGrazerState::Wander;
			StateUntil = Now + 25.f;
			SetMoveSpeed(WanderSpeed);
		}
		else
		{
			StartIdle(2.f, 5.f);
		}
		return;
	}

	case EKLGrazerState::Wander:
		if (!AI->IsMoving() || Now >= StateUntil)
		{
			AI->StopMovement();
			StartIdle(3.f, 9.f);
		}
		return;

	case EKLGrazerState::Graze:
		if (Now >= StateUntil)
		{
			StopAction(0.6f);
			StartIdle(1.f, 3.f);
		}
		return;
	}
}

// =====================================================================================
//  Faucheur
// =====================================================================================

AKLReaper::AKLReaper()
{
	SetupBody(this, TEXT("/Game/Creatures/Reaper/SK_Reaper.SK_Reaper"), 80.f, 80.f);
	AnimIdle   = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/Reaper/AS_Reaper_Idle.AS_Reaper_Idle"));
	AnimWalk   = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/Reaper/AS_Reaper_Walk.AS_Reaper_Walk"));
	AnimAttack = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/Reaper/AS_Reaper_Attack.AS_Reaper_Attack"));
	AnimDeath  = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/Reaper/AS_Reaper_Death.AS_Reaper_Death"));

	// Pas de 0,75 m par cycle de 0,97 s ; en charge les pattes s'accélèrent (trot d'insecte)
	WalkAnimSpeed = 77.f;
	MaxAnimRate = 4.7f;

	MaxHealth = 160.f;
	XPReward = 80.f;
	AttackDamage = 22.f;
	AttackCooldown = 1.6f;
	AttackRange = 230.f;
	AttackHitTime = 0.45f;
	StrikeDistance = 170.f;
	StrikeRadius = 130.f;
	HomeRadius = 3500.f;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 220.f, 0.f);
}

void AKLReaper::StartIdle(float MinTime, float MaxTime)
{
	State = EKLReaperState::Idle;
	StateUntil = GetWorld()->GetTimeSeconds() + FMath::FRandRange(MinTime, MaxTime);
	SetMoveSpeed(PatrolSpeed);
}

bool AKLReaper::CanSee(const AActor* Target) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ReaperSight), false, this);
	Params.AddIgnoredActor(Target);
	return !GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation() + FVector(0, 0, 60.f),
	                                              Target->GetActorLocation(), ECC_Visibility, Params);
}

AActor* AKLReaper::FindPrey() const
{
	const FVector Me = GetActorLocation();

	// Qui le frappe devient sa proie
	if (AActor* Attacker = GetRecentAttacker(15.f))
	{
		if (FVector::Dist2D(Me, Attacker->GetActorLocation()) < LoseRadius) return Attacker;
	}

	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	if (APawn* Player = GetPlayer(this))
	{
		const float D = FVector::Dist2D(Me, Player->GetActorLocation());
		if (D < SightRadius && !IsInTown(Player->GetActorLocation()) && CanSee(Player))
		{
			Best = Player;
			BestScore = D * 0.7f; // le joueur l'intéresse davantage
		}
	}

	for (TActorIterator<AKLGrazer> It(GetWorld()); It; ++It)
	{
		if (It->IsDead()) continue;
		const float D = FVector::Dist2D(Me, It->GetActorLocation());
		if (D < SightRadius * 1.2f && D < BestScore && FVector::Dist2D(Home, It->GetActorLocation()) < HomeRadius * 1.5f)
		{
			Best = *It;
			BestScore = D;
		}
	}
	return Best;
}

void AKLReaper::TickBrain(AKLCreatureAIController* AI, float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Me = GetActorLocation();

	// ---------- Proie ----------
	AActor* Target = Prey.Get();
	if (Target && !IsTargetAlive(Target))
	{
		// Proie abattue : si c'est un Brouteur, il se nourrit sur la carcasse
		if (Target->IsA<AKLGrazer>())
		{
			Carcass = Target;
			State = EKLReaperState::Feed;
			StateUntil = Now + FMath::FRandRange(15.f, 25.f);
			SetMoveSpeed(PatrolSpeed);
			AI->MoveToActor(Target, 180.f, true, true, true);
		}
		Prey.Reset();
		Target = nullptr;
	}

	if (Now >= NextPreySearch && State != EKLReaperState::Feed && State != EKLReaperState::Return)
	{
		NextPreySearch = Now + 0.4f;
		if (AActor* Found = FindPrey())
		{
			if (Found != Target) { Prey = Found; Target = Found; }
		}
	}
	// Mais il se défend toujours
	if (State == EKLReaperState::Feed || State == EKLReaperState::Return)
	{
		if (AActor* Attacker = GetRecentAttacker(5.f)) { Prey = Attacker; Target = Attacker; }
	}

	if (Target)
	{
		const FVector T = Target->GetActorLocation();
		const float D = FVector::Dist2D(Me, T);
		const bool bProvoked = GetRecentAttacker(15.f) == Target;

		// Trop loin, ou proie réfugiée en ville : il abandonne
		if (IsInTown(T) || D > LoseRadius || (!bProvoked && FVector::Dist2D(Home, T) > HomeRadius * 2.f))
		{
			Prey.Reset();
			State = EKLReaperState::Return;
			SetMoveSpeed(PatrolSpeed);
			AI->MoveToPoint(Home, 300.f);
			return;
		}

		State = EKLReaperState::Hunt;
		if (IsAttacking())
		{
			AI->StopMovement();
			FaceTowards(T, DeltaSeconds, 180.f);
			return;
		}
		if (D <= AttackRange)
		{
			AI->StopMovement();
			FaceTowards(T, DeltaSeconds, 400.f);
			const float Facing = FVector::DotProduct(GetActorForwardVector(), (T - Me).GetSafeNormal2D());
			if (Facing > 0.8f) PerformAttack(Target);
			return;
		}

		// Approche lente et basse, puis charge
		SetMoveSpeed((D < ChargeDistance || bProvoked) ? ChargeSpeed : StalkSpeed);
		AI->MoveToActor(Target, AttackRange * 0.6f, true, true, true);
		return;
	}

	// ---------- Pas de proie ----------
	switch (State)
	{
	case EKLReaperState::Hunt:
		AI->StopMovement();
		StartIdle(1.f, 3.f);
		return;

	case EKLReaperState::Return:
		if (!AI->IsMoving() || FVector::Dist2D(Me, Home) < HomeRadius * 0.5f) StartIdle(2.f, 5.f);
		return;

	case EKLReaperState::Feed:
	{
		AActor* Body = Carcass.Get();
		if (!Body || Now >= StateUntil) { Carcass.Reset(); StartIdle(2.f, 4.f); return; }
		if (!AI->IsMoving())
		{
			FaceTowards(Body->GetActorLocation(), DeltaSeconds, 120.f);
			// Il arrache des morceaux de temps en temps
			if (AnimAttack && Now >= NextFeedBite)
			{
				NextFeedBite = Now + FMath::FRandRange(2.5f, 5.f);
				PlayAction(AnimAttack, 0.6f, false, false, 0.3f, 0.4f);
			}
		}
		return;
	}

	case EKLReaperState::Idle:
	{
		if (Now < StateUntil) return;
		FVector Dest;
		if (FindNavPoint(FVector::Dist2D(Me, Home) > HomeRadius ? Home : Me, 1500.f, Dest)
		    && FVector::Dist2D(Dest, Home) < HomeRadius && AI->MoveToPoint(Dest, 100.f))
		{
			State = EKLReaperState::Patrol;
			StateUntil = Now + 30.f;
			SetMoveSpeed(PatrolSpeed);
		}
		else
		{
			StartIdle(2.f, 4.f);
		}
		return;
	}

	case EKLReaperState::Patrol:
		if (!AI->IsMoving() || Now >= StateUntil) StartIdle(3.f, 8.f);
		return;
	}
}

// =====================================================================================
//  Ver des sables
// =====================================================================================

AKLSandWorm::AKLSandWorm()
{
	PrimaryActorTick.bCanEverTick = true;

	SetupBody(this, TEXT("/Game/Creatures/SandWorm/SK_SandWorm.SK_SandWorm"), 140.f, 260.f);
	AnimIdle   = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/SandWorm/AS_Worm_Idle.AS_Worm_Idle"));
	AnimAttack = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/SandWorm/AS_Worm_Attack.AS_Worm_Attack"));
	AnimDeath  = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/SandWorm/AS_Worm_Death.AS_Worm_Death"));
	AnimEmerge = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/SandWorm/AS_Worm_Emerge.AS_Worm_Emerge"));
	AnimBurrow = FindAsset<UAnimSequence>(TEXT("/Game/Creatures/SandWorm/AS_Worm_Burrow.AS_Worm_Burrow"));

	MaxHealth = 350.f;
	XPReward = 150.f;
	AttackDamage = 35.f;
	AttackCooldown = 2.2f;
	AttackRange = 480.f;
	AttackHitTime = 0.5f;   // la gueule touche le sol à mi-animation, ~3,4 m devant le trou
	StrikeDistance = 340.f;
	StrikeRadius = 150.f;
	HomeRadius = 6000.f;
	CorpseLifeSpan = 60.f;
	HitFlinchDuration = 0.f; // trop massif pour sursauter
}

void AKLSandWorm::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->SetMovementMode(MOVE_None);
	GetCharacterMovement()->bOrientRotationToMovement = false;
	SetUnderground(true);
}

void AKLSandWorm::SetUnderground(bool bUnder)
{
	bUnderground = bUnder;
	GetMesh()->SetVisibility(!bUnder, true);
	GetCapsuleComponent()->SetCollisionEnabled(bUnder ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	// Sous terre, inutile d'animer
	GetMesh()->bPauseAnims = bUnder;
}

bool AKLSandWorm::TraceGround(const FVector& XY, FVector& OutGround) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WormGround), false, this);
	if (APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0)) Params.AddIgnoredActor(Player);
	const FVector Start(XY.X, XY.Y, XY.Z + 1500.f);
	const FVector End(XY.X, XY.Y, XY.Z - 3000.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params))
	{
		OutGround = Hit.ImpactPoint;
		return true;
	}
	return false;
}

void AKLSandWorm::MoveUnderground(const FVector& Dest, float Speed, float DeltaSeconds)
{
	const FVector Me = GetActorLocation();
	FVector Delta = Dest - Me;
	Delta.Z = 0.f;
	const float Step = FMath::Min(Delta.Size(), Speed * DeltaSeconds);
	if (Step <= 1.f) return;

	const FVector Next = Me + Delta.GetSafeNormal() * Step;
	FVector Ground;
	if (TraceGround(Next, Ground))
	{
		SetActorLocation(Ground + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
		SetActorRotation(FRotator(0.f, Delta.Rotation().Yaw, 0.f));
	}
}

AActor* AKLSandWorm::DetectPlayer() const
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!IsTargetAlive(Player)) return nullptr;
	const FVector P = Player->GetActorLocation();
	if (FVector::Dist2D(P, Home) > HomeRadius || IsInTown(P)) return nullptr;

	// Il sent les vibrations : un joueur immobile ne se repère que de près
	const bool bMoving = Player->GetVelocity().Size2D() > 60.f;
	const float Radius = bMoving ? DetectRadius : StillDetectRadius;
	return FVector::Dist2D(P, GetActorLocation()) < Radius ? Player : nullptr;
}

void AKLSandWorm::Emerge(AActor* Prey)
{
	const FVector P = Prey->GetActorLocation();
	FVector Dir = (P - GetActorLocation()).GetSafeNormal2D();
	if (Dir.IsNearlyZero()) Dir = GetActorForwardVector();

	// Il jaillit juste devant sa proie, gueule tournée vers elle
	FVector Ground;
	const FVector Spot = P - Dir * EmergeDistance;
	if (TraceGround(Spot, Ground))
	{
		SetActorLocation(Ground + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	}
	SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
	SetUnderground(false);

	const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	UKLVFX::Play(this, EKLVFX::SpawnRise, Feet, FRotator::ZeroRotator, 2.5f);
	UKLVFX::SpawnCrater(this, Feet, 260.f);
	UKLVFX::PlayShake(this, EKLVFX::HitHeavy, Feet, 1.5f);

	const float Len = AnimEmerge ? PlayAction(AnimEmerge, 1.f, false, false, 0.f, 0.3f) : 0.5f;
	State = EKLWormState::Emerging;
	StateUntil = GetWorld()->GetTimeSeconds() + Len * 0.9f;
	Target = Prey;
}

void AKLSandWorm::Burrow()
{
	const float Len = AnimBurrow ? PlayAction(AnimBurrow, 1.f, false, true, 0.2f) : 0.5f;
	State = EKLWormState::Burrowing;
	StateUntil = GetWorld()->GetTimeSeconds() + Len;
	const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	UKLVFX::Play(this, EKLVFX::SpawnRise, Feet, FRotator::ZeroRotator, 2.f);
}

void AKLSandWorm::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead()) return;

	const float Now = GetWorld()->GetTimeSeconds();
	AActor* Prey = Target.Get();

	switch (State)
	{
	case EKLWormState::Dormant:
		if (AActor* Found = DetectPlayer())
		{
			Target = Found;
			State = EKLWormState::Hunting;
			return;
		}
		// Il regagne lentement le cœur de son territoire
		if (FVector::Dist2D(GetActorLocation(), Home) > 600.f) MoveUnderground(Home, 250.f, DeltaSeconds);
		return;

	case EKLWormState::Cooldown:
		if (Now >= StateUntil) State = EKLWormState::Dormant;
		return;

	case EKLWormState::Hunting:
	{
		if (!IsTargetAlive(Prey) || FVector::Dist2D(Prey->GetActorLocation(), Home) > HomeRadius * 1.3f
		    || IsInTown(Prey->GetActorLocation()))
		{
			Target.Reset();
			State = EKLWormState::Dormant;
			return;
		}

		MoveUnderground(Prey->GetActorLocation(), TunnelSpeed, DeltaSeconds);
		const FVector Feet = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const float D = FVector::Dist2D(GetActorLocation(), Prey->GetActorLocation());

		// Le sable se soulève au-dessus de lui, et le sol tremble quand il approche
		if (Now >= NextTrailPuff)
		{
			NextTrailPuff = Now + 0.18f;
			UKLVFX::Play(this, EKLVFX::FootstepSprint, Feet, GetActorRotation(), 3.f, false);
		}
		if (D < 2000.f && Now >= NextRumble)
		{
			NextRumble = Now + 0.8f;
			UKLVFX::PlayShake(this, EKLVFX::Land, Feet, FMath::GetMappedRangeValueClamped(FVector2D(2000.f, 400.f), FVector2D(0.3f, 1.f), D));
		}

		if (D < EmergeDistance + 150.f) Emerge(Prey);
		return;
	}

	case EKLWormState::Emerging:
		if (Now >= StateUntil)
		{
			State = EKLWormState::Surfaced;
			StateUntil = Now + SurfaceDuration;
		}
		return;

	case EKLWormState::Surfaced:
	{
		const bool bValid = IsTargetAlive(Prey);
		const float D = bValid ? FVector::Dist2D(GetActorLocation(), Prey->GetActorLocation()) : 1e9f;
		if (!IsAttacking())
		{
			if (Now >= StateUntil || D > 1400.f) { Burrow(); return; }
			FaceTowards(Prey->GetActorLocation(), DeltaSeconds, 70.f);
			const float Facing = FVector::DotProduct(GetActorForwardVector(), (Prey->GetActorLocation() - GetActorLocation()).GetSafeNormal2D());
			if (D <= AttackRange && Facing > 0.85f) PerformAttack(Prey);
		}
		return;
	}

	case EKLWormState::Burrowing:
		if (Now >= StateUntil)
		{
			StopAction(0.f);
			SetUnderground(true);
			State = EKLWormState::Cooldown;
			StateUntil = Now + CooldownDuration;
			Target.Reset();
		}
		return;
	}
}

float AKLSandWorm::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                              AController* EventInstigator, AActor* DamageCauser)
{
	if (bUnderground || State == EKLWormState::Burrowing) return 0.f;
	return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

void AKLSandWorm::Die(AController* Killer)
{
	SetUnderground(false);
	Super::Die(Killer);
}
