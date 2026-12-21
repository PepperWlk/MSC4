#include "KLLoopSubsystem.h"
#include "DayNightCycle.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* LoopSlot = TEXT("KLLoop");

	void LoopMessage(const FString& Message, const FColor& Color, float Seconds = 6.f)
	{
		if (GEngine && GetDefault<UKLLoopSettings>()->bShowMessages)
		{
			GEngine->AddOnScreenDebugMessage(-1, Seconds, Color, Message);
		}
	}
}

// =====================================================================================
// UKLLoopSubsystem

UKLLoopSubsystem* UKLLoopSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UKLLoopSubsystem>() : nullptr;
}

void UKLLoopSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (GetDefault<UKLLoopSettings>()->bPersistToDisk && UGameplayStatics::DoesSaveGameExist(LoopSlot, 0))
	{
		Data = Cast<UKLLoopSave>(UGameplayStatics::LoadGameFromSlot(LoopSlot, 0));
	}
	if (!Data)
	{
		Data = Cast<UKLLoopSave>(UGameplayStatics::CreateSaveGameObject(UKLLoopSave::StaticClass()));
	}
}

bool UKLLoopSubsystem::KnowsFact(FName Fact) const
{
	return Data && Data->KnownFacts.Contains(Fact);
}

bool UKLLoopSubsystem::RemembersFromPreviousLoop(FName Fact) const
{
	if (!Data) return false;
	const int32* Loop = Data->LearnedAtLoop.Find(Fact);
	return Loop && *Loop < Data->LoopIndex;
}

bool UKLLoopSubsystem::LearnFact(FName Fact)
{
	if (!Data || Fact.IsNone() || Data->KnownFacts.Contains(Fact)) return false;

	Data->KnownFacts.Add(Fact);
	Data->LearnedAtLoop.Add(Fact, Data->LoopIndex);
	Save();
	OnFactLearned.Broadcast(Fact);
	LoopMessage(FString::Printf(TEXT("Vous retiendrez : %s"), *Fact.ToString()), FColor(170, 200, 255), 4.f);
	return true;
}

TArray<FName> UKLLoopSubsystem::GetKnownFacts(const FString& Prefix) const
{
	TArray<FName> Out;
	if (!Data) return Out;
	for (const FName& Fact : Data->KnownFacts)
	{
		if (Prefix.IsEmpty() || Fact.ToString().StartsWith(Prefix)) Out.Add(Fact);
	}
	Out.Sort(FNameLexicalLess());
	return Out;
}

void UKLLoopSubsystem::StartNewLoop(const FText& Reason)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!Data || !World || bResetPending) return;

	bResetPending = true;
	++Data->LoopIndex;
	Data->LastResetReason = Reason;
	Save();
	UE_LOG(LogTemp, Log, TEXT("[Loop] Nouvelle boucle %d (%s), %d faits conserves"), Data->LoopIndex, *Reason.ToString(), Data->KnownFacts.Num());

	// Recharge le niveau en cours : tout le monde repart de zéro, le GameInstance (et ce savoir) reste
	const FString LevelPath = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	UGameplayStatics::OpenLevel(World, FName(*LevelPath));
}

void UKLLoopSubsystem::ForgetEverything()
{
	Data = Cast<UKLLoopSave>(UGameplayStatics::CreateSaveGameObject(UKLLoopSave::StaticClass()));
	if (UGameplayStatics::DoesSaveGameExist(LoopSlot, 0))
	{
		UGameplayStatics::DeleteGameInSlot(LoopSlot, 0);
	}
	LoopMessage(TEXT("Boucle : tout le savoir est effacé."), FColor::Orange);
}

void UKLLoopSubsystem::NotifyWorldStarted(UWorld* World)
{
	bResetPending = false;
	if (!Data) return;

	if (Data->LoopIndex > 1)
	{
		LoopMessage(FString::Printf(TEXT("Boucle %d. Vous vous souvenez de %d chose(s)."), Data->LoopIndex, Data->KnownFacts.Num()),
			FColor(170, 200, 255), 8.f);
	}
	OnLoopStarted.Broadcast(Data->LoopIndex, Data->LastResetReason);
}

void UKLLoopSubsystem::Save() const
{
	if (Data && GetDefault<UKLLoopSettings>()->bPersistToDisk)
	{
		UGameplayStatics::SaveGameToSlot(Data, LoopSlot, 0);
	}
}

// =====================================================================================
// UKLLoopClock

bool UKLLoopClock::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

void UKLLoopClock::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (UKLLoopSubsystem* Loop = UKLLoopSubsystem::Get(&InWorld))
	{
		Loop->NotifyWorldStarted(&InWorld);
	}

	// Le cycle jour/nuit peut être créé pendant le BeginPlay des acteurs : on se branche au tick suivant
	InWorld.GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (ADayNightCycle* Cycle = ADayNightCycle::Get(this))
		{
			Cycle->OnDayStarted.AddUniqueDynamic(this, &UKLLoopClock::HandleDayStarted);
		}
	}));
}

void UKLLoopClock::HandleDayStarted(int32 DayNumber)
{
	const int32 Length = GetDefault<UKLLoopSettings>()->LoopLengthDays;
	if (Length > 0 && DayNumber > Length)
	{
		if (UKLLoopSubsystem* Loop = UKLLoopSubsystem::Get(this))
		{
			Loop->StartNewLoop(NSLOCTEXT("KLLoop", "EndOfCycle", "Fin du cycle"));
		}
	}
}

// =====================================================================================
// Commandes console

static FAutoConsoleCommandWithWorldAndArgs GKLLoopReset(
	TEXT("KL.Loop.Reset"), TEXT("Nouvelle boucle : remet le monde à zéro en gardant le savoir. Argument : raison."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UKLLoopSubsystem* Loop = UKLLoopSubsystem::Get(World))
		{
			Loop->StartNewLoop(FText::FromString(Args.Num() > 0 ? FString::Join(Args, TEXT(" ")) : TEXT("Console")));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GKLLoopLearn(
	TEXT("KL.Loop.Learn"), TEXT("Apprend un fait : KL.Loop.Learn Domaine.Detail"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UKLLoopSubsystem* Loop = UKLLoopSubsystem::Get(World);
		if (Loop && Args.Num() > 0) Loop->LearnFact(FName(*Args[0]));
	}));

static FAutoConsoleCommandWithWorldAndArgs GKLLoopStatus(
	TEXT("KL.Loop.Status"), TEXT("Affiche la boucle en cours et les faits connus."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (const UKLLoopSubsystem* Loop = UKLLoopSubsystem::Get(World))
		{
			TArray<FString> Names;
			for (const FName& F : Loop->GetKnownFacts()) Names.Add(F.ToString());
			const FString Status = FString::Printf(TEXT("Boucle %d — %d fait(s) : %s"), Loop->GetLoopIndex(), Names.Num(), *FString::Join(Names, TEXT(", ")));
			UE_LOG(LogTemp, Log, TEXT("[Loop] %s"), *Status);
			if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor(170, 200, 255), Status);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GKLLoopForget(
	TEXT("KL.Loop.Forget"), TEXT("Efface tout le savoir et revient à la boucle 1."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UKLLoopSubsystem* Loop = UKLLoopSubsystem::Get(World)) Loop->ForgetEverything();
	}));
