#include "NPCBase.h"
#include "NPCAIController.h"
#include "NPCDialogueWidget.h"
#include "KLFaceComponent.h"
#include "TownZone.h"
#include "../Inventory/Crafting/CraftingWidget.h"
#include "../Inventory/Crafting/CraftingComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "NPC"

ANPCBase::ANPCBase()
{
	PrimaryActorTick.bCanEverTick = true;

	FaceAnim = CreateDefaultSubobject<UKLFaceComponent>(TEXT("FaceAnim"));

	AIControllerClass = ANPCAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 300.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	// Le trace d'interaction du joueur (canal Visibility) doit toucher le NPC
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	DialogueWidgetClass = UNPCDialogueWidget::StaticClass();

	static ConstructorHelpers::FClassFinder<UCraftingWidget> DefaultTradeWidget(TEXT("/Game/__Game/Widget/Crafting/WBP_Crafting"));
	if (DefaultTradeWidget.Succeeded()) TradeWidgetClass = DefaultTradeWidget.Class;

	RandomLines = {
		LOCTEXT("Line0", "Belle journée, hein ? Enfin… si on aime le sable."),
		LOCTEXT("Line1", "Les gardes disent que des bandits rôdent près des dunes. Faites attention."),
		LOCTEXT("Line2", "Vous n'êtes pas d'ici, vous. Ça se voit à vos bottes."),
		LOCTEXT("Line3", "Le puits est presque à sec. Si ça continue, on devra partir."),
		LOCTEXT("Line4", "Je n'ai pas le temps de bavarder, j'ai du travail."),
		LOCTEXT("Line5", "Si vous cherchez de l'équipement, allez voir les marchands sur la place."),
		LOCTEXT("Line6", "La nuit, la ville est bien plus calme. Trop calme, si vous voulez mon avis."),
	};
}

void ANPCBase::BeginPlay()
{
	Super::BeginPlay();

	if (!Town) Town = ATownZone::FindTownAt(GetWorld(), GetActorLocation());
	if (!Town)
	{
		UE_LOG(LogTemp, Warning, TEXT("ANPCBase %s : hors de toute ATownZone, supprimé (les NPC n'existent qu'en ville)"), *GetName());
		Destroy();
		return;
	}

	HomeLocation = GetActorLocation();
	HomeRotation = GetActorRotation();
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void ANPCBase::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bInDialogue) EndDialogue();
	Super::EndPlay(Reason);
}

FText ANPCBase::GetDisplayNameOrDefault() const
{
	if (!DisplayName.IsEmpty()) return DisplayName;
	return IsMerchant() ? LOCTEXT("DefaultMerchant", "Marchand") : LOCTEXT("DefaultVillager", "Habitant");
}

// ---------------------------------------------------------------------------
// Rotation : face au joueur pendant le dialogue, retour à l'étal pour un marchand
// ---------------------------------------------------------------------------
void ANPCBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (FaceAnim) FaceAnim->SetSpokenChar(bInDialogue && !bTrading && DialogueWidget ? DialogueWidget->GetSpokenChar() : 0);

	const bool bStill = GetVelocity().SizeSquared2D() < 25.f;
	TOptional<float> TargetYaw;

	if (bInDialogue)
	{
		if (const APawn* Player = DialoguePlayer.Get())
			TargetYaw = (Player->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
	}
	else if (IsMerchant() && bStill && FVector::DistSquared2D(GetActorLocation(), HomeLocation) < FMath::Square(80.f))
	{
		TargetYaw = HomeRotation.Yaw;
	}

	if (TargetYaw.IsSet())
	{
		const FRotator Current = GetActorRotation();
		const FRotator Target(0.f, TargetYaw.GetValue(), 0.f);
		if (!Current.Equals(Target, 0.5f))
			SetActorRotation(FMath::RInterpTo(Current, Target, DeltaSeconds, TurnSpeed));
	}
}

// ---------------------------------------------------------------------------
// Dialogue
// ---------------------------------------------------------------------------
void ANPCBase::InteractWith(APawn* Player)
{
	if (!Player || bTrading) return;
	if (bInDialogue)
	{
		if (Player == DialoguePlayer.Get()) AdvanceDialogue();
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Player->GetController());
	if (!PC || !PC->IsLocalController()) return;

	// Répliques de cette discussion
	ActiveLines.Reset();
	if (IsMerchant() && !MerchantGreeting.IsEmpty()) ActiveLines.Add(MerchantGreeting);
	if (DialogueLines.Num() > 0)
		ActiveLines.Append(DialogueLines);
	else if (ActiveLines.Num() == 0 && RandomLines.Num() > 0)
		ActiveLines.Add(RandomLines[FMath::RandRange(0, RandomLines.Num() - 1)]);
	if (ActiveLines.Num() == 0) ActiveLines.Add(LOCTEXT("Fallback", "…"));

	bInDialogue = true;
	LineIndex = 0;
	DialoguePlayer = Player;

	if (AController* AI = GetController()) AI->StopMovement();
	GetCharacterMovement()->StopMovementImmediately();

	// Le joueur s'arrête, regarde le NPC et disparaît (la caméra passe devant lui)
	if (ACharacter* PlayerChar = Cast<ACharacter>(Player))
		PlayerChar->GetCharacterMovement()->StopMovementImmediately();
	const FVector ToNPC = GetActorLocation() - Player->GetActorLocation();
	Player->SetActorRotation(FRotator(0.f, ToNPC.Rotation().Yaw, 0.f));

	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);

	SetupDialogueCamera(PC);

	bPlayerWasHidden = Player->IsHidden();
	Player->SetActorHiddenInGame(true);
	TArray<AActor*> Attached;
	Player->GetAttachedActors(Attached, true, true);
	for (AActor* A : Attached) A->SetActorHiddenInGame(true);

	// Interface
	if (DialogueWidgetClass)
	{
		DialogueWidget = CreateWidget<UNPCDialogueWidget>(PC, DialogueWidgetClass);
		if (DialogueWidget)
		{
			DialogueWidget->Setup(this);
			DialogueWidget->AddToViewport(50);
			PC->SetShowMouseCursor(true);
			FInputModeGameAndUI Mode;
			Mode.SetWidgetToFocus(DialogueWidget->TakeWidget());
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
		}
	}
	ShowCurrentLine();
	OnDialogueStarted(Player);
}

void ANPCBase::ShowCurrentLine()
{
	if (!DialogueWidget || !ActiveLines.IsValidIndex(LineIndex)) return;
	const bool bHasNext = LineIndex < ActiveLines.Num() - 1;
	const bool bCanTrade = IsMerchant() && RecipeTable != nullptr && TradeWidgetClass != nullptr;
	DialogueWidget->ShowLine(GetDisplayNameOrDefault(), ActiveLines[LineIndex], bHasNext, bCanTrade);
}

void ANPCBase::AdvanceDialogue()
{
	if (!bInDialogue || bTrading) return;

	// Premier appui pendant que le texte s'écrit : on l'affiche en entier
	if (DialogueWidget && DialogueWidget->SkipTyping()) return;

	if (++LineIndex >= ActiveLines.Num())
	{
		EndDialogue();
		return;
	}
	ShowCurrentLine();
}

void ANPCBase::EndDialogue()
{
	if (!bInDialogue) return;
	bInDialogue = false;
	bTrading = false;

	if (TradeWidget)
	{
		TradeWidget->OnClosed.RemoveDynamic(this, &ANPCBase::HandleTradeClosed);
		if (TradeWidget->IsInViewport()) TradeWidget->Close();
		TradeWidget = nullptr;
	}
	if (DialogueWidget)
	{
		DialogueWidget->RemoveFromParent();
		DialogueWidget = nullptr;
	}

	APawn* Player = DialoguePlayer.Get();
	APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	RestorePlayer(PC);
	DialoguePlayer.Reset();

	OnDialogueEnded();
}

void ANPCBase::RestorePlayer(APlayerController* PC)
{
	if (APawn* Player = DialoguePlayer.Get())
	{
		Player->SetActorHiddenInGame(bPlayerWasHidden);
		TArray<AActor*> Attached;
		Player->GetAttachedActors(Attached, true, true);
		for (AActor* A : Attached) A->SetActorHiddenInGame(false);

		if (PC)
			PC->SetViewTargetWithBlend(Player, CameraBlendTime, VTBlend_Cubic);
	}

	if (PC)
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}

	// La caméra doit survivre au fondu de retour
	if (DialogueCamera)
	{
		DialogueCamera->SetLifeSpan(CameraBlendTime + 0.2f);
		DialogueCamera = nullptr;
	}
}

// ---------------------------------------------------------------------------
// Caméra : gros plan sur le visage, placée entre le joueur et le NPC
// ---------------------------------------------------------------------------
FVector ANPCBase::GetFaceLocation() const
{
	const USkeletalMeshComponent* SkelMesh = GetMesh();
	if (SkelMesh && SkelMesh->GetSkeletalMeshAsset() && SkelMesh->DoesSocketExist(HeadBoneName))
		return SkelMesh->GetSocketLocation(HeadBoneName) + FVector(0.f, 0.f, 4.f);
	return GetActorLocation() + FVector(0.f, 0.f, BaseEyeHeight);
}

void ANPCBase::SetupDialogueCamera(APlayerController* PC)
{
	const APawn* Player = DialoguePlayer.Get();
	if (!PC || !Player) return;

	// Le NPC va se tourner vers le joueur : on place la caméra de ce côté-là
	FVector Dir = Player->GetActorLocation() - GetActorLocation();
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	if (Dir.IsNearlyZero()) Dir = GetActorForwardVector();

	const FVector Face = GetFaceLocation();
	FVector CamLoc = Face + Dir * DialogueCameraDistance + FVector(0.f, 0.f, DialogueCameraHeight);

	// Pas de caméra dans un mur
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NPCDialogueCam), false, this);
	Params.AddIgnoredActor(Player);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Face, CamLoc, ECC_Camera, Params))
		CamLoc = Hit.Location - Dir * 5.f;

	const FRotator CamRot = (Face - CamLoc).Rotation();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	DialogueCamera = GetWorld()->SpawnActor<ACameraActor>(CamLoc, CamRot, SpawnParams);
	if (!DialogueCamera) return;

	if (UCameraComponent* Cam = DialogueCamera->GetCameraComponent())
	{
		Cam->SetFieldOfView(DialogueCameraFOV);
		Cam->SetConstraintAspectRatio(false);
	}
	PC->SetViewTargetWithBlend(DialogueCamera, CameraBlendTime, VTBlend_Cubic);
}

// ---------------------------------------------------------------------------
// Commerce : l'interface de crafting, avec les recettes du marchand
// ---------------------------------------------------------------------------
void ANPCBase::OpenTrade()
{
	if (!bInDialogue || bTrading || !IsMerchant()) return;

	APawn* Player = DialoguePlayer.Get();
	APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	UCraftingComponent* Crafting = Player ? Player->FindComponentByClass<UCraftingComponent>() : nullptr;
	if (!PC || !Crafting || !RecipeTable || !TradeWidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("ANPCBase %s : commerce impossible (CraftingComponent sur le joueur, RecipeTable ou TradeWidgetClass manquant)"), *GetName());
		return;
	}

	TradeWidget = CreateWidget<UCraftingWidget>(PC, TradeWidgetClass);
	if (!TradeWidget) return;

	bTrading = true;
	if (DialogueWidget) DialogueWidget->SetVisibility(ESlateVisibility::Collapsed);

	TradeWidget->OnClosed.AddDynamic(this, &ANPCBase::HandleTradeClosed);
	TradeWidget->Open(RecipeTable, StationTag, Crafting);
}

void ANPCBase::HandleTradeClosed()
{
	if (TradeWidget) TradeWidget->OnClosed.RemoveDynamic(this, &ANPCBase::HandleTradeClosed);
	TradeWidget = nullptr;
	bTrading = false;
	EndDialogue(); // on quitte la boutique = fin de la discussion
}

#undef LOCTEXT_NAMESPACE
