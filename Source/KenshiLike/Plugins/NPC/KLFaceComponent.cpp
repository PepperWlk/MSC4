#include "KLFaceComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"

UKLFaceComponent::UKLFaceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UKLFaceComponent::BeginPlay()
{
	Super::BeginPlay();

	const ACharacter* Char = Cast<ACharacter>(GetOwner());
	Mesh = Char ? Char->GetMesh() : nullptr;
	const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	if (!Asset || !Asset->FindMorphTarget(TEXT("Blink")))
	{
		SetComponentTickEnabled(false);
		return;
	}
	NextBlink = FMath::FRandRange(0.3f, BlinkInterval);
}

void UKLFaceComponent::Drive(FName Morph, float Target, float DeltaTime, float Speed)
{
	float& V = Values.FindOrAdd(Morph, 0.f);
	const float New = FMath::FInterpTo(V, Target, DeltaTime, Speed);
	if (FMath::IsNearlyEqual(New, V, 0.0005f)) return;
	V = New;
	Mesh->SetMorphTarget(Morph, V);
}

void UKLFaceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Mesh || !Mesh->WasRecentlyRendered(0.3f)) return; // personne ne regarde

	// Clignement : fermeture rapide, réouverture plus lente, parfois deux de suite
	if (BlinkTime < 0.f)
	{
		NextBlink -= DeltaTime;
		if (NextBlink <= 0.f) BlinkTime = 0.f;
	}
	else
	{
		BlinkTime += DeltaTime;
		const float Blink = BlinkTime < 0.07f ? BlinkTime / 0.07f : 1.f - (BlinkTime - 0.07f) / 0.14f;
		Mesh->SetMorphTarget(TEXT("Blink"), FMath::Clamp(Blink, 0.f, 1.f));
		if (BlinkTime > 0.21f)
		{
			BlinkTime = -1.f;
			NextBlink = FMath::FRand() < 0.15f ? 0.12f : BlinkInterval * FMath::FRandRange(0.5f, 1.5f);
		}
	}

	// Micro-expressions
	const bool bTalking = SpokenChar != 0;
	NextMood -= DeltaTime;
	if (NextMood <= 0.f)
	{
		NextMood = bTalking ? FMath::FRandRange(0.5f, 1.4f) : FMath::FRandRange(2.5f, 6.f);
		MoodSmile = FMath::FRandRange(0.f, bTalking ? 0.35f : 0.18f) * (1.f - Anger);
		MoodBrow = FMath::FRandRange(-0.5f, bTalking ? 0.8f : 0.3f);
	}
	Drive(TEXT("Smile"), MoodSmile, DeltaTime, 4.f);
	Drive(TEXT("BrowUp"), FMath::Max(0.f, MoodBrow) * (1.f - Anger), DeltaTime, 6.f);
	Drive(TEXT("BrowDown"), FMath::Max(Anger, FMath::Max(0.f, -MoodBrow)), DeltaTime, 6.f);
	Drive(TEXT("Squint"), Anger * 0.6f, DeltaTime, 4.f);
	Drive(TEXT("Frown"), Anger * 0.5f, DeltaTime, 4.f);

	// Lèvres : voyelle -> ouverture, étirement ou arrondi
	float Jaw = 0.f, Wide = 0.f, Pucker = 0.f;
	if (bTalking)
	{
		const FString Vowels[] = {TEXT("aàâ"), TEXT("eéèêë"), TEXT("iîïy"), TEXT("oôœuùûw"), TEXT("mbp")};
		const TCHAR C = FChar::ToLower(SpokenChar);
		int32 Idx = INDEX_NONE;
		if (Vowels[0].FindChar(C, Idx)) { Jaw = 0.85f; Wide = 0.2f; }
		else if (Vowels[1].FindChar(C, Idx)) { Jaw = 0.5f; Wide = 0.45f; }
		else if (Vowels[2].FindChar(C, Idx)) { Jaw = 0.22f; Wide = 0.7f; }
		else if (Vowels[3].FindChar(C, Idx)) { Jaw = 0.4f; Pucker = 0.75f; }
		else if (Vowels[4].FindChar(C, Idx) || !FChar::IsAlpha(C)) { Jaw = 0.f; }
		else { Jaw = 0.25f; Wide = 0.15f; }
	}
	Drive(TEXT("JawOpen"), Jaw, DeltaTime, 16.f);
	Drive(TEXT("Wide"), Wide, DeltaTime, 14.f);
	Drive(TEXT("Pucker"), Pucker, DeltaTime, 14.f);
}
