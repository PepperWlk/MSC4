#include "Sheep.h"
#include "../../UI/DamageNumberWidget.h"
#include "Components/WidgetComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "TimerManager.h"

void ASheep::BeginPlay()
{
	Super::BeginPlay();

	CachedDamageWidget = FindComponentByClass<UWidgetComponent>();
	if (CachedDamageWidget) CachedDamageWidget->SetVisibility(false);
}

void ASheep::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Le nombre de dégâts fait face à la caméra
	if (CachedDamageWidget && CachedDamageWidget->IsVisible())
	{
		if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			CachedDamageWidget->SetWorldRotation(UKismetMathLibrary::FindLookAtRotation(CachedDamageWidget->GetComponentLocation(), Camera->GetCameraLocation()));
		}
	}
}

float ASheep::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                         AController* EventInstigator, AActor* DamageCauser)
{
	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (Health <= 0.f) return 0.f;

	Health -= Damage;
	if (Health <= 0.f)
	{
		if (LootClass)
		{
			GetWorld()->SpawnActor<AActor>(LootClass, GetActorLocation(), FRotator::ZeroRotator);
		}
		Destroy();
		return Damage;
	}

	if (CachedDamageWidget)
	{
		if (UDamageNumberWidget* Number = Cast<UDamageNumberWidget>(CachedDamageWidget->GetUserWidgetObject()))
		{
			Number->SetDamage(Damage);
		}
		CachedDamageWidget->SetVisibility(true);
		GetWorldTimerManager().SetTimer(DamageWidgetTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (CachedDamageWidget) CachedDamageWidget->SetVisibility(false);
		}), DamageNumberDuration, false);
	}
	return Damage;
}
