#include "QuadrupedGaitComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "EnemyBase.h"

UQuadrupedGaitComponent::UQuadrupedGaitComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UQuadrupedGaitComponent::BeginPlay()
{
	Super::BeginPlay();

	for (USceneComponent* Comp : TInlineComponentArray<USceneComponent*>(GetOwner()))
	{
		const FName Name = Comp->GetFName();
		if (Name == TEXT("HipFL") || Name == TEXT("HipBR")) LegsA.Add(Comp);
		else if (Name == TEXT("HipFR") || Name == TEXT("HipBL")) LegsB.Add(Comp);
	}
}

void UQuadrupedGaitComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// En sortant de terre, les pattes grattent à pleine vitesse
	const AEnemyBase* Enemy = Cast<AEnemyBase>(GetOwner());
	const float SpeedAlpha = Enemy && Enemy->IsEmerging() ? 1.f : FMath::Clamp(GetOwner()->GetVelocity().Size() / FullSwingSpeed, 0.f, 1.f);
	const float Swing = FMath::Sin(GetWorld()->GetTimeSeconds() * LegSwingFrequency) * LegSwingAngle * SpeedAlpha;

	for (USceneComponent* Leg : LegsA) Leg->SetRelativeRotation(FRotator(Swing, 0.f, 0.f));
	for (USceneComponent* Leg : LegsB) Leg->SetRelativeRotation(FRotator(-Swing, 0.f, 0.f));
}
