#include "KLBeast.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

// =====================================================================================
//  AKLBeast : outils communs
// =====================================================================================

AKLBeast::AKLBeast()
{
	PrimaryActorTick.bCanEverTick = true;
	EnemyType = EEnemyType::Melee;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ColorMat(TEXT("/Game/__Game/Material/Enemy/M_EnemyColor.M_EnemyColor"));

	ShapeMeshes[0] = SphereMesh.Object;
	ShapeMeshes[1] = CubeMesh.Object;
	ShapeMeshes[2] = CylinderMesh.Object;
	ShapeMeshes[3] = ConeMesh.Object;
	BaseColorMaterial = ColorMat.Object;

	GetCharacterMovement()->RotationRate = FRotator(0.f, 420.f, 0.f);
}

void AKLBeast::BeginPlay()
{
	// Le corps doit exister avant le BeginPlay des composants (Super)
	BodyRoot = NewObject<USceneComponent>(this, TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(GetCapsuleComponent());
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -BodyDrop));
	BodyRoot->RegisterComponent();
	BuildBody();

	Super::BeginPlay();
	AnimTime = FMath::FRandRange(0.f, 10.f);
}

UMaterialInterface* AKLBeast::Paint(const FLinearColor& Color, float Roughness)
{
	if (!BaseColorMaterial) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseColorMaterial, this);
	MID->SetVectorParameterValue(TEXT("Color"), Color);
	MID->SetScalarParameterValue(TEXT("Roughness"), Roughness);
	MID->SetScalarParameterValue(TEXT("Metallic"), 0.f);
	Paints.Add(MID);
	return MID;
}

USceneComponent* AKLBeast::AddPivot(FName Name, USceneComponent* Parent, const FVector& Location)
{
	USceneComponent* Pivot = NewObject<USceneComponent>(this, Name);
	Pivot->SetupAttachment(Parent ? Parent : BodyRoot.Get());
	Pivot->SetRelativeLocation(Location);
	Pivot->RegisterComponent();
	return Pivot;
}

UStaticMeshComponent* AKLBeast::AddPart(FName Name, USceneComponent* Parent, EShape Shape, const FVector& Location,
	const FRotator& Rotation, const FVector& Size, UMaterialInterface* Material)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, Name);
	Part->SetupAttachment(Parent ? Parent : BodyRoot.Get());
	Part->SetStaticMesh(ShapeMeshes[static_cast<uint8>(Shape)]);
	Part->SetRelativeLocationAndRotation(Location, Rotation);
	Part->SetRelativeScale3D(Size / 100.f); // les formes de base font 100 cm
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetGenerateOverlapEvents(false);
	if (Material) Part->SetMaterial(0, Material);
	Part->RegisterComponent();
	return Part;
}

UStaticMeshComponent* AKLBeast::AddLimb(FName Name, USceneComponent* Parent, const FVector& A, const FVector& B,
	float Radius, UMaterialInterface* Material)
{
	const FVector Dir = B - A;
	const FRotator Rot = FRotationMatrix::MakeFromZ(Dir.GetSafeNormal()).Rotator();
	return AddPart(Name, Parent, EShape::Cylinder, (A + B) * 0.5f, Rot, FVector(Radius * 2.f, Radius * 2.f, Dir.Size()), Material);
}

UStaticMeshComponent* AKLBeast::AddSpike(FName Name, USceneComponent* Parent, const FVector& A, const FVector& B,
	float Radius, UMaterialInterface* Material)
{
	const FVector Dir = B - A;
	const FRotator Rot = FRotationMatrix::MakeFromZ(Dir.GetSafeNormal()).Rotator();
	return AddPart(Name, Parent, EShape::Cone, (A + B) * 0.5f, Rot, FVector(Radius * 2.f, Radius * 2.f, Dir.Size()), Material);
}

void AKLBeast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!BodyRoot) return;

	const float Now = GetWorld()->GetTimeSeconds();

	// Mort : la bête bascule sur le flanc et s'enfonce un peu
	if (IsDead())
	{
		if (DeathTime < 0.f) DeathTime = Now;
		const float T = FMath::Clamp((Now - DeathTime) / 0.35f, 0.f, 1.f);
		const float Ease = 1.f - FMath::Square(1.f - T);
		BodyRoot->SetRelativeRotation(FRotator(0.f, 0.f, 90.f * Ease));
		BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -BodyDrop - 15.f * Ease));
		return;
	}

	AnimTime += DeltaSeconds;
	// En sortant de terre, les pattes grattent à pleine vitesse
	const float Walk = IsEmerging() ? 1.f : FMath::Clamp(GetVelocity().Size2D() / FullSwingSpeed, 0.f, 1.f);

	const float SinceAttack = Now - GetLastAttackTime();
	const float Attack = (SinceAttack >= 0.f && SinceAttack < AttackAnimDuration)
		? FMath::Sin(PI * SinceAttack / AttackAnimDuration) : 0.f;

	// Pattes : deux diagonales en opposition
	const float Swing = FMath::Sin(AnimTime * LegSwingFrequency) * LegSwingAngle * Walk;
	for (int32 i = 0; i < LegsA.Num(); ++i)
	{
		const float S = (bLegsSwingYaw && (i % 2)) ? -Swing : Swing;
		LegsA[i]->SetRelativeRotation(bLegsSwingYaw ? FRotator(0.f, S, 0.f) : FRotator(S, 0.f, 0.f));
	}
	for (int32 i = 0; i < LegsB.Num(); ++i)
	{
		const float S = (bLegsSwingYaw && (i % 2)) ? Swing : -Swing;
		LegsB[i]->SetRelativeRotation(bLegsSwingYaw ? FRotator(0.f, S, 0.f) : FRotator(S, 0.f, 0.f));
	}

	// Respiration / rebond de course
	const float Bob = FMath::Abs(FMath::Sin(AnimTime * LegSwingFrequency)) * 4.f * Walk
		+ FMath::Sin(AnimTime * 2.2f) * 1.2f * (1.f - Walk);
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, Bob - BodyDrop));

	AnimateBody(AnimTime, Walk, Attack);
}

// =====================================================================================
//  Sanglier des dunes
// =====================================================================================

AKLDuneBoar::AKLDuneBoar()
{
	GetCapsuleComponent()->InitCapsuleSize(55.f, 55.f);
	MaxHealth = 110.f;
	AttackDamage = 15.f;
	AttackCooldown = 1.7f;
	AttackRange = 175.f;
	MeleeRunSpeed = 560.f;
	XPReward = 45.f;
	LegSwingAngle = 32.f;
	LegSwingFrequency = 15.f;
	FullSwingSpeed = 500.f;
	AttackAnimDuration = 0.45f;
}

void AKLDuneBoar::BuildBody()
{
	const float G = -55.f; // sol
	UMaterialInterface* Hide = Paint(FLinearColor(0.30f, 0.18f, 0.10f));
	UMaterialInterface* Mane = Paint(FLinearColor(0.11f, 0.07f, 0.045f), 1.f);
	UMaterialInterface* Snout = Paint(FLinearColor(0.42f, 0.26f, 0.2f));
	UMaterialInterface* Bone = Paint(FLinearColor(0.86f, 0.8f, 0.64f), 0.5f);
	UMaterialInterface* Hoof = Paint(FLinearColor(0.05f, 0.04f, 0.03f), 0.6f);

	AddPart(TEXT("Body"), nullptr, EShape::Sphere, FVector(0, 0, 2), FRotator::ZeroRotator, FVector(160, 92, 84), Hide);
	AddPart(TEXT("Hump"), nullptr, EShape::Sphere, FVector(22, 0, 26), FRotator(-8, 0, 0), FVector(95, 70, 60), Hide);
	AddPart(TEXT("Mane"), nullptr, EShape::Sphere, FVector(14, 0, 44), FRotator(-6, 0, 0), FVector(110, 26, 30), Mane);
	AddLimb(TEXT("Tail"), nullptr, FVector(-75, 0, 18), FVector(-92, 0, -2), 3.5f, Mane);

	Head = AddPivot(TEXT("HeadPivot"), nullptr, FVector(72, 0, 6));
	AddPart(TEXT("Head"), Head, EShape::Sphere, FVector(18, 0, -2), FRotator(-12, 0, 0), FVector(66, 56, 54), Hide);
	AddLimb(TEXT("Snout"), Head, FVector(36, 0, -10), FVector(62, 0, -16), 15.f, Snout);
	AddPart(TEXT("Nose"), Head, EShape::Cylinder, FVector(63, 0, -16), FRotator(90, 0, 0), FVector(30, 30, 4), Hoof);
	AddSpike(TEXT("TuskL"), Head, FVector(50, 13, -18), FVector(64, 20, 8), 4.5f, Bone);
	AddSpike(TEXT("TuskR"), Head, FVector(50, -13, -18), FVector(64, -20, 8), 4.5f, Bone);
	AddSpike(TEXT("EarL"), Head, FVector(6, 18, 20), FVector(-4, 28, 40), 7.f, Mane);
	AddSpike(TEXT("EarR"), Head, FVector(6, -18, 20), FVector(-4, -28, 40), 7.f, Mane);
	AddPart(TEXT("EyeL"), Head, EShape::Sphere, FVector(36, 17, 8), FRotator::ZeroRotator, FVector(7), Hoof);
	AddPart(TEXT("EyeR"), Head, EShape::Sphere, FVector(36, -17, 8), FRotator::ZeroRotator, FVector(7), Hoof);

	const FVector Hips[4] = { FVector(45, 28, -18), FVector(45, -28, -18), FVector(-45, 28, -18), FVector(-45, -28, -18) };
	const TCHAR* Names[4] = { TEXT("FL"), TEXT("FR"), TEXT("BL"), TEXT("BR") };
	for (int32 i = 0; i < 4; ++i)
	{
		USceneComponent* Hip = AddPivot(FName(*FString::Printf(TEXT("Hip%s"), Names[i])), nullptr, Hips[i]);
		const float Len = Hips[i].Z - G;
		AddLimb(FName(*FString::Printf(TEXT("Leg%s"), Names[i])), Hip, FVector::ZeroVector, FVector(0, 0, -Len + 8.f), 9.f, Hide);
		AddPart(FName(*FString::Printf(TEXT("Hoof%s"), Names[i])), Hip, EShape::Cylinder, FVector(0, 0, -Len + 4.f), FRotator::ZeroRotator, FVector(20, 20, 8), Hoof);
		((i == 0 || i == 3) ? LegsA : LegsB).Add(Hip);
	}
}

void AKLDuneBoar::AnimateBody(float Time, float Walk, float Attack)
{
	// Coup de boutoir : la tête plonge puis remonte en avant
	if (Head)
	{
		const float Sniff = FMath::Sin(Time * 1.7f) * 4.f * (1.f - Walk);
		Head->SetRelativeLocation(FVector(72.f + Attack * 22.f, 0.f, 6.f));
		Head->SetRelativeRotation(FRotator(Sniff - 25.f * Attack + 18.f * FMath::Square(Attack), 0.f, 0.f));
	}
}

// =====================================================================================
//  Scorpion géant
// =====================================================================================

AKLGiantScorpion::AKLGiantScorpion()
{
	GetCapsuleComponent()->InitCapsuleSize(70.f, 42.f);
	BodyDrop = 28.f; // la capsule fait en réalité 70 de demi-hauteur
	MaxHealth = 85.f;
	AttackDamage = 13.f;
	AttackCooldown = 1.4f;
	AttackRange = 200.f;
	MeleeRunSpeed = 430.f;
	XPReward = 40.f;
	bLegsSwingYaw = true;
	LegSwingAngle = 18.f;
	LegSwingFrequency = 18.f;
	FullSwingSpeed = 380.f;
	AttackAnimDuration = 0.5f;
}

void AKLGiantScorpion::BuildBody()
{
	const float G = -42.f;
	UMaterialInterface* Shell = Paint(FLinearColor(0.38f, 0.22f, 0.07f), 0.45f);
	UMaterialInterface* Dark = Paint(FLinearColor(0.10f, 0.06f, 0.03f), 0.4f);
	UMaterialInterface* Belly = Paint(FLinearColor(0.55f, 0.4f, 0.2f), 0.7f);
	UMaterialInterface* Sting = Paint(FLinearColor(0.35f, 0.04f, 0.03f), 0.3f);

	// Abdomen en plaques + céphalothorax
	AddPart(TEXT("Abdomen"), nullptr, EShape::Sphere, FVector(-12, 0, -6), FRotator::ZeroRotator, FVector(120, 82, 38), Shell);
	for (int32 i = 0; i < 3; ++i)
	{
		AddPart(FName(*FString::Printf(TEXT("Plate%d"), i)), nullptr, EShape::Sphere, FVector(-40.f + i * 28.f, 0, 6),
			FRotator::ZeroRotator, FVector(26, 72 - i * 4, 18), Dark);
	}
	AddPart(TEXT("Belly"), nullptr, EShape::Sphere, FVector(-8, 0, -16), FRotator::ZeroRotator, FVector(110, 70, 16), Belly);
	AddPart(TEXT("Head"), nullptr, EShape::Sphere, FVector(50, 0, -4), FRotator::ZeroRotator, FVector(56, 62, 28), Shell);
	AddPart(TEXT("EyeL"), nullptr, EShape::Sphere, FVector(72, 9, 8), FRotator::ZeroRotator, FVector(7), Dark);
	AddPart(TEXT("EyeR"), nullptr, EShape::Sphere, FVector(72, -9, 8), FRotator::ZeroRotator, FVector(7), Dark);

	// Pinces
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float S = Side == 0 ? 1.f : -1.f;
		USceneComponent* Claw = AddPivot(Side == 0 ? TEXT("ClawL") : TEXT("ClawR"), nullptr, FVector(66, 26 * S, -4));
		AddLimb(*FString::Printf(TEXT("Arm%d"), Side), Claw, FVector::ZeroVector, FVector(28, 30 * S, 4), 7.f, Shell);
		AddLimb(*FString::Printf(TEXT("Fore%d"), Side), Claw, FVector(28, 30 * S, 4), FVector(62, 26 * S, 6), 7.f, Shell);
		AddPart(*FString::Printf(TEXT("Pincer%d"), Side), Claw, EShape::Sphere, FVector(76, 24 * S, 6), FRotator(0, -10 * S, 0), FVector(40, 24, 20), Shell);
		AddSpike(*FString::Printf(TEXT("FingerA%d"), Side), Claw, FVector(90, 28 * S, 7), FVector(116, 20 * S, 7), 6.f, Dark);
		AddSpike(*FString::Printf(TEXT("FingerB%d"), Side), Claw, FVector(90, 18 * S, 4), FVector(112, 14 * S, 4), 5.f, Dark);
		(Side == 0 ? ClawL : ClawR) = Claw;
	}

	// Queue : segments qui montent en arc au-dessus du dos, dard vers l'avant
	Tail = AddPivot(TEXT("TailPivot"), nullptr, FVector(-62, 0, 0));
	const FVector Seg[6] = { FVector(0, 0, 0), FVector(-22, 0, 22), FVector(-28, 0, 52), FVector(-18, 0, 80), FVector(2, 0, 98), FVector(26, 0, 104) };
	for (int32 i = 0; i < 5; ++i)
	{
		AddLimb(*FString::Printf(TEXT("TailSeg%d"), i), Tail, Seg[i], Seg[i + 1], 11.f - i * 1.3f, i % 2 ? Dark : Shell);
		AddPart(*FString::Printf(TEXT("TailKnot%d"), i), Tail, EShape::Sphere, Seg[i + 1], FRotator::ZeroRotator, FVector(22 - i * 2.5f), Shell);
	}
	AddPart(TEXT("StingBulb"), Tail, EShape::Sphere, FVector(36, 0, 100), FRotator::ZeroRotator, FVector(24, 18, 18), Sting);
	AddSpike(TEXT("Stinger"), Tail, FVector(44, 0, 96), FVector(56, 0, 72), 6.f, Dark);

	// 4 pattes de chaque côté, en deux segments
	const float LegX[4] = { 34.f, 12.f, -10.f, -32.f };
	for (int32 i = 0; i < 4; ++i)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const float S = Side == 0 ? 1.f : -1.f;
			const FName HipName(*FString::Printf(TEXT("Hip%d_%d"), i, Side));
			USceneComponent* Hip = AddPivot(HipName, nullptr, FVector(LegX[i], 30 * S, -8));
			// Positions relatives à la hanche (posée à 8 cm sous le centre) : genou haut, pied au sol
			const FVector Knee(4.f - i * 6.f, 16 * S, 22);
			const FVector Foot = Knee + FVector(6.f - i * 6.f, 30 * S, (G + 8.f) - (-8.f) - 22.f);
			AddLimb(*FString::Printf(TEXT("Thigh%d_%d"), i, Side), Hip, FVector::ZeroVector, Knee, 4.5f, Dark);
			AddLimb(*FString::Printf(TEXT("Shin%d_%d"), i, Side), Hip, Knee, Foot, 3.5f, Shell);
			((i + Side) % 2 == 0 ? LegsA : LegsB).Add(Hip);
		}
	}
}

void AKLGiantScorpion::AnimateBody(float Time, float Walk, float Attack)
{
	// Le dard fouette vers l'avant pendant le coup, la queue ondule doucement sinon
	if (Tail)
	{
		const float Idle = FMath::Sin(Time * 1.9f) * 5.f;
		Tail->SetRelativeRotation(FRotator(Idle - 48.f * Attack, FMath::Sin(Time * 1.3f) * 4.f, 0.f));
	}
	// Les pinces s'ouvrent et claquent
	const float Snap = FMath::Sin(Time * 3.1f) * 6.f * (1.f - Walk) + 22.f * Attack;
	if (ClawL) ClawL->SetRelativeRotation(FRotator(0.f, -Snap, 0.f));
	if (ClawR) ClawR->SetRelativeRotation(FRotator(0.f, Snap, 0.f));
}

// =====================================================================================
//  Lézard des sables
// =====================================================================================

AKLSandLizard::AKLSandLizard()
{
	GetCapsuleComponent()->InitCapsuleSize(38.f, 32.f);
	BodyDrop = 6.f; // la capsule fait en réalité 38 de demi-hauteur
	MaxHealth = 35.f;
	AttackDamage = 6.f;
	AttackCooldown = 0.85f;
	AttackRange = 135.f;
	MeleeRunSpeed = 760.f;
	XPReward = 18.f;
	LegSwingAngle = 38.f;
	LegSwingFrequency = 22.f;
	FullSwingSpeed = 600.f;
	AttackAnimDuration = 0.25f;
}

void AKLSandLizard::BuildBody()
{
	const float G = -32.f;
	UMaterialInterface* Skin = Paint(FLinearColor(0.66f, 0.52f, 0.30f), 0.7f);
	UMaterialInterface* Stripe = Paint(FLinearColor(0.36f, 0.25f, 0.12f), 0.7f);
	UMaterialInterface* Belly = Paint(FLinearColor(0.86f, 0.76f, 0.55f), 0.8f);
	UMaterialInterface* Dark = Paint(FLinearColor(0.04f, 0.03f, 0.02f), 0.3f);
	UMaterialInterface* Frill = Paint(FLinearColor(0.75f, 0.25f, 0.12f), 0.6f);

	AddPart(TEXT("Body"), nullptr, EShape::Sphere, FVector(0, 0, -4), FRotator::ZeroRotator, FVector(112, 46, 30), Skin);
	AddPart(TEXT("Belly"), nullptr, EShape::Sphere, FVector(0, 0, -11), FRotator::ZeroRotator, FVector(100, 40, 16), Belly);
	for (int32 i = 0; i < 3; ++i)
	{
		AddPart(*FString::Printf(TEXT("Stripe%d"), i), nullptr, EShape::Sphere, FVector(-30.f + i * 28.f, 0, 9),
			FRotator::ZeroRotator, FVector(14, 40, 10), Stripe);
	}

	Head = AddPivot(TEXT("HeadPivot"), nullptr, FVector(52, 0, 2));
	AddLimb(TEXT("Neck"), Head, FVector(-8, 0, 0), FVector(12, 0, 4), 12.f, Skin);
	AddPart(TEXT("Head"), Head, EShape::Sphere, FVector(26, 0, 6), FRotator(-6, 0, 0), FVector(46, 28, 20), Skin);
	AddPart(TEXT("Jaw"), Head, EShape::Sphere, FVector(30, 0, -1), FRotator(4, 0, 0), FVector(40, 22, 10), Belly);
	AddPart(TEXT("EyeL"), Head, EShape::Sphere, FVector(30, 10, 12), FRotator::ZeroRotator, FVector(7), Dark);
	AddPart(TEXT("EyeR"), Head, EShape::Sphere, FVector(30, -10, 12), FRotator::ZeroRotator, FVector(7), Dark);
	AddPart(TEXT("FrillL"), Head, EShape::Cone, FVector(8, 14, 10), FRotator(0, 0, -70), FVector(26, 6, 22), Frill);
	AddPart(TEXT("FrillR"), Head, EShape::Cone, FVector(8, -14, 10), FRotator(0, 0, 70), FVector(26, 6, 22), Frill);

	Tail = AddPivot(TEXT("TailPivot"), nullptr, FVector(-52, 0, -4));
	AddPart(TEXT("Tail0"), Tail, EShape::Sphere, FVector(-14, 0, 0), FRotator(4, 0, 0), FVector(60, 26, 20), Skin);
	AddPart(TEXT("Tail1"), Tail, EShape::Sphere, FVector(-55, 0, -4), FRotator(6, 0, 0), FVector(50, 16, 13), Stripe);
	AddSpike(TEXT("Tail2"), Tail, FVector(-75, 0, -6), FVector(-125, 0, -10), 7.f, Skin);

	const FVector Hips[4] = { FVector(30, 18, -8), FVector(30, -18, -8), FVector(-28, 18, -8), FVector(-28, -18, -8) };
	const TCHAR* Names[4] = { TEXT("FL"), TEXT("FR"), TEXT("BL"), TEXT("BR") };
	for (int32 i = 0; i < 4; ++i)
	{
		const float S = (i % 2 == 0) ? 1.f : -1.f;
		USceneComponent* Hip = AddPivot(FName(*FString::Printf(TEXT("Hip%s"), Names[i])), nullptr, Hips[i]);
		const FVector Elbow(0, 20 * S, 2);
		const FVector Foot(8, 28 * S, G - Hips[i].Z + 3.f);
		AddLimb(*FString::Printf(TEXT("Upper%s"), Names[i]), Hip, FVector::ZeroVector, Elbow, 5.f, Skin);
		AddLimb(*FString::Printf(TEXT("Lower%s"), Names[i]), Hip, Elbow, Foot, 4.f, Skin);
		AddPart(*FString::Printf(TEXT("Foot%s"), Names[i]), Hip, EShape::Sphere, Foot + FVector(4, 0, 0), FRotator::ZeroRotator, FVector(16, 10, 5), Stripe);
		((i == 0 || i == 3) ? LegsA : LegsB).Add(Hip);
	}
}

void AKLSandLizard::AnimateBody(float Time, float Walk, float Attack)
{
	// La queue ondule à la course, la tête mord d'un coup sec
	if (Tail)
	{
		Tail->SetRelativeRotation(FRotator(0.f, FMath::Sin(Time * (6.f + 14.f * Walk)) * (8.f + 14.f * Walk), 0.f));
	}
	if (Head)
	{
		Head->SetRelativeLocation(FVector(52.f + 16.f * Attack, 0.f, 2.f));
		Head->SetRelativeRotation(FRotator(FMath::Sin(Time * 2.3f) * 5.f * (1.f - Walk) - 14.f * Attack,
			FMath::Sin(Time * (6.f + 14.f * Walk)) * -5.f * Walk, 0.f));
	}
}
