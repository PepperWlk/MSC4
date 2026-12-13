#include "HoloMessage.h"
#include "HoloSubtitleWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "HoloMessage"

AHoloMessage::AHoloMessage()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Placeholder : un cube de 50 cm à hauteur de taille
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded()) Mesh->SetStaticMesh(CubeMesh.Object);
	Mesh->SetRelativeScale3D(FVector(0.5f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 100.f));
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); // le trace d'interaction du joueur

	Audio = CreateDefaultSubobject<UAudioComponent>(TEXT("Audio"));
	Audio->SetupAttachment(Mesh);
	Audio->bAutoActivate = false;

	SpeakerName = LOCTEXT("DefaultSpeaker", "Message holographique");
	Lines = {
		{ LOCTEXT("L0", "Si vous recevez ce message… c'est que je n'ai pas réussi à revenir."), 4.f },
		{ LOCTEXT("L1", "Les caravanes ne passent plus par le col depuis la dernière tempête."), 4.f },
		{ LOCTEXT("L2", "Cherchez l'avant-poste à l'est. Ils sauront quoi faire."), 3.5f },
		{ LOCTEXT("L3", "Fin de transmission."), 2.5f },
	};
}

void AHoloMessage::BeginPlay()
{
	Super::BeginPlay();
	MeshBaseZ = Mesh->GetRelativeLocation().Z;
}

void AHoloMessage::EndPlay(const EEndPlayReason::Type Reason)
{
	StopMessage();
	Super::EndPlay(Reason);
}

void AHoloMessage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Le cube tourne et flotte doucement (en attendant le vrai visuel d'hologramme)
	RunningTime += DeltaSeconds;
	Mesh->AddLocalRotation(FRotator(0.f, SpinSpeed * DeltaSeconds, 0.f));
	FVector Loc = Mesh->GetRelativeLocation();
	Loc.Z = MeshBaseZ + FMath::Sin(RunningTime * 1.6f) * BobHeight;
	Mesh->SetRelativeLocation(Loc);

	// Le joueur s'en va : on coupe
	if (bPlaying && MaxListenDistance > 0.f)
	{
		const APawn* Listener = CurrentListener.Get();
		if (!Listener || FVector::DistSquared(Listener->GetActorLocation(), GetActorLocation()) > FMath::Square(MaxListenDistance))
			StopMessage();
	}
}

void AHoloMessage::Interact(APawn* Player)
{
	if (bPlaying) StopMessage();
	else PlayMessage(Player);
}

void AHoloMessage::PlayMessage(APawn* Listener)
{
	APlayerController* PC = Listener ? Cast<APlayerController>(Listener->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController()) return;
	if (bPlaying) StopMessage();

	bPlaying = true;
	CurrentListener = Listener;
	CurrentLine = INDEX_NONE;

	if (MessageSound)
	{
		Audio->SetSound(MessageSound);
		Audio->Play();
	}

	Subtitles = CreateWidget<UHoloSubtitleWidget>(PC, UHoloSubtitleWidget::StaticClass());
	if (Subtitles) Subtitles->AddToViewport(40);

	OnMessageStarted();

	if (Lines.Num() == 0)
	{
		// Pas de sous-titres : on s'arrête à la fin de l'audio (ou tout de suite)
		const float Len = MessageSound ? MessageSound->GetDuration() : 0.f;
		GetWorldTimerManager().SetTimer(LineTimer, this, &AHoloMessage::FinishMessage, FMath::Max(Len, 0.1f), false);
		return;
	}

	FTimerDelegate Next = FTimerDelegate::CreateUObject(this, &AHoloMessage::ShowLine, 0);
	GetWorldTimerManager().SetTimer(LineTimer, Next, FMath::Max(StartDelay, 0.01f), false);
}

void AHoloMessage::ShowLine(int32 Index)
{
	if (!bPlaying) return;
	if (!Lines.IsValidIndex(Index))
	{
		FinishMessage();
		return;
	}

	CurrentLine = Index;
	if (Subtitles) Subtitles->ShowLine(SpeakerName, Lines[Index].Text);

	FTimerDelegate Next = FTimerDelegate::CreateUObject(this, &AHoloMessage::ShowLine, Index + 1);
	GetWorldTimerManager().SetTimer(LineTimer, Next, Lines[Index].Duration, false);
}

void AHoloMessage::FinishMessage()
{
	if (!bPlaying) return;
	StopMessage();
	OnMessageFinished();
}

void AHoloMessage::StopMessage()
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(LineTimer);
	if (Audio && Audio->IsPlaying()) Audio->Stop();
	if (Subtitles)
	{
		Subtitles->HideAndRemove();
		Subtitles = nullptr;
	}
	bPlaying = false;
	CurrentLine = INDEX_NONE;
	CurrentListener.Reset();
}

#undef LOCTEXT_NAMESPACE
