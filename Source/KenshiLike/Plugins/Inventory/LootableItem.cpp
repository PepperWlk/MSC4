#include "LootableItem.h"
#include "InventoryComponent.h"
#include "../UI/LootInventoryWidget.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"

ALootableItem::ALootableItem()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // ne tique que pendant l'animation du couvercle
}

void ALootableItem::BeginPlay()
{
	Super::BeginPlay();

	// Couvercle animé : composant « Lid » qui porte un mesh (les barils n'en ont pas)
	TArray<UStaticMeshComponent*> Meshes;
	GetComponents(Meshes);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		if (Mesh && Mesh->GetFName() == TEXT("Lid") && Mesh->GetStaticMesh() && Mesh->IsVisible())
		{
			Lid = Mesh;
			LidClosedRotation = Mesh->GetRelativeRotation().Quaternion();
			Mesh->SetMobility(EComponentMobility::Movable);
			break;
		}
	}

	CachedInventory = FindComponentByClass<UInventoryComponent>();
	if (!CachedInventory) return;

	CachedInventory->InitializeInventory();
	GenerateLoot();
}

void ALootableItem::GenerateLoot()
{
	// Tirage lié à la position du coffre : même contenu à chaque boucle temporelle
	const FIntVector Cell(FMath::RoundToInt(GetActorLocation().X / 10.f), FMath::RoundToInt(GetActorLocation().Y / 10.f),
		FMath::RoundToInt(GetActorLocation().Z / 10.f));
	FRandomStream Stream(static_cast<int32>(GetTypeHash(Cell)));

	for (const FLootEntry& Entry : LootTable)
	{
		const float Roll = Stream.FRandRange(0.f, 100.f);
		const int32 Quantity = Stream.RandRange(Entry.MinQuantity, Entry.MaxQuantity);
		if (!Entry.ItemDefinition || Roll > Entry.Chance) continue;

		bool bSuccess = false;
		int32 Remaining = 0;
		CachedInventory->AddItem(Entry.ItemDefinition, Quantity, bSuccess, Remaining);
	}
}

void ALootableItem::Interact(APawn* Player)
{
	APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	UInventoryComponent* PlayerInventory = Player ? Player->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!PC || !PlayerInventory || !CachedInventory || !LootWidgetClass) return;

	if (ULootInventoryWidget* Widget = CreateWidget<ULootInventoryWidget>(PC, LootWidgetClass))
	{
		Widget->Open(PlayerInventory, CachedInventory);
		Widget->OnLootClosed.AddUObject(this, &ALootableItem::CloseLid);
		OpenLid();
	}
}

void ALootableItem::OpenLid()
{
	if (!Lid.IsValid() || (bLidOpening && (bLidMoving || LidAngle > 0.f))) return;
	bLidOpening = true;
	bLidMoving = true;
	LidFromAngle = LidAngle;
	LidTime = 0.f;
	SetActorTickEnabled(true);
}

void ALootableItem::CloseLid()
{
	if (!Lid.IsValid() || (!bLidOpening && !bLidMoving)) return;
	bLidOpening = false;
	bLidMoving = true;
	LidFromAngle = LidAngle;
	LidTime = 0.f;
	SetActorTickEnabled(true);
}

void ALootableItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bLidMoving || !Lid.IsValid())
	{
		SetActorTickEnabled(false);
		return;
	}

	LidTime += DeltaSeconds;

	if (bLidOpening)
	{
		// Ease-out « back » : démarre vite, dépasse un peu la butée, revient en place
		const float T = FMath::Clamp(LidTime / LidOpenTime, 0.f, 1.f);
		const float C1 = 1.70158f * LidOvershoot;
		const float C3 = C1 + 1.f;
		const float U = T - 1.f;
		const float Ease = 1.f + C3 * U * U * U + C1 * U * U;
		ApplyLidAngle(FMath::Lerp(LidFromAngle, LidOpenAngle, Ease));
		if (T >= 1.f) bLidMoving = false;
	}
	else
	{
		// Chute accélérée (gravité), puis petit rebond amorti à l'impact
		const float FallTime = LidCloseTime * FMath::Clamp(LidFromAngle / FMath::Max(LidOpenAngle, 1.f), 0.2f, 1.f);
		if (LidTime < FallTime)
		{
			const float T = LidTime / FallTime;
			ApplyLidAngle(LidFromAngle * (1.f - T * T));
		}
		else
		{
			const float BounceTime = 0.22f;
			const float B = FMath::Clamp((LidTime - FallTime) / BounceTime, 0.f, 1.f);
			ApplyLidAngle(LidCloseBounce * FMath::Sin(B * PI) * (1.f - B));
			if (B >= 1.f)
			{
				ApplyLidAngle(0.f);
				bLidMoving = false;
			}
		}
	}

	if (!bLidMoving) SetActorTickEnabled(false);
}

void ALootableItem::ApplyLidAngle(float Angle)
{
	LidAngle = Angle;
	if (USceneComponent* L = Lid.Get())
	{
		// Charnière à l'arrière, sur l'axe X local : une rotation positive soulève l'avant (+Y) du couvercle
		const FQuat Open(FVector::XAxisVector, FMath::DegreesToRadians(Angle));
		L->SetRelativeRotation(LidClosedRotation * Open);
	}
}
