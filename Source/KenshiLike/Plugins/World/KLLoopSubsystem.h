#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "KLLoopSubsystem.generated.h"

/**
 * Boucle temporelle ("jour de la marmotte").
 *
 * Le monde est remis à zéro à chaque boucle (le niveau est rechargé : PNJ, ennemis, coffres, inventaire, stats),
 * mais le SAVOIR du joueur est conservé : une liste de faits (FName) appris pendant les boucles précédentes.
 * Les faits sont sauvegardés sur disque (slot "KLLoop") : ils survivent aussi à la fermeture du jeu.
 *
 * Convention de nommage des faits : "Domaine.Detail", ex. "Camp.Camp_de_bandits_2", "PNJ.Marchand.Secret".
 *
 * Déclencher une nouvelle boucle :
 *  - automatiquement au bout de LoopLengthDays jours (réglages du projet > KenshiLike > Boucle temporelle) ;
 *  - depuis le code / Blueprint : UKLLoopSubsystem::Get(this)->StartNewLoop(Raison) — la vraie raison reste à écrire ;
 *  - en console : KL.Loop.Reset [raison], KL.Loop.Learn <fait>, KL.Loop.Status, KL.Loop.Forget.
 */

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Boucle temporelle"))
class KENSHILIKE_API UKLLoopSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("KenshiLike"); }

	/** Nouvelle boucle automatique au début du jour LoopLengthDays + 1 (0 = jamais, la boucle est déclenchée par le jeu). */
	UPROPERTY(Config, EditAnywhere, Category = "Boucle", meta = (ClampMin = "0"))
	int32 LoopLengthDays = 0;

	/** Sauvegarde le savoir sur disque (sinon il ne survit qu'à la session). */
	UPROPERTY(Config, EditAnywhere, Category = "Boucle")
	bool bPersistToDisk = true;

	/** Affiche un message au début de chaque boucle et quand un fait est appris. */
	UPROPERTY(Config, EditAnywhere, Category = "Boucle")
	bool bShowMessages = true;
};

UCLASS()
class KENSHILIKE_API UKLLoopSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 LoopIndex = 1;

	UPROPERTY()
	TSet<FName> KnownFacts;

	/** Boucle où chaque fait a été appris. */
	UPROPERTY()
	TMap<FName, int32> LearnedAtLoop;

	UPROPERTY()
	FText LastResetReason;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKLOnFactLearned, FName, Fact);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKLOnLoopStarted, int32, LoopIndex, const FText&, Reason);

UCLASS()
class KENSHILIKE_API UKLLoopSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UKLLoopSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Numéro de la boucle en cours (1 = la première). */
	UFUNCTION(BlueprintPure, Category = "Boucle")
	int32 GetLoopIndex() const { return Data ? Data->LoopIndex : 1; }

	UFUNCTION(BlueprintPure, Category = "Boucle")
	bool KnowsFact(FName Fact) const;

	/** Apprend un fait (conservé dans les boucles suivantes). Renvoie vrai s'il était nouveau. */
	UFUNCTION(BlueprintCallable, Category = "Boucle")
	bool LearnFact(FName Fact);

	/** Faits connus, éventuellement filtrés par préfixe ("Camp." par ex.). */
	UFUNCTION(BlueprintPure, Category = "Boucle")
	TArray<FName> GetKnownFacts(const FString& Prefix = TEXT("")) const;

	/** Vrai si le fait a été appris pendant une boucle précédente (le joueur s'en "souvient"). */
	UFUNCTION(BlueprintPure, Category = "Boucle")
	bool RemembersFromPreviousLoop(FName Fact) const;

	/** Remet le monde à zéro (recharge le niveau) en gardant le savoir. */
	UFUNCTION(BlueprintCallable, Category = "Boucle")
	void StartNewLoop(const FText& Reason);

	/** Efface tout le savoir et revient à la boucle 1 (debug / nouvelle partie). */
	UFUNCTION(BlueprintCallable, Category = "Boucle")
	void ForgetEverything();

	UPROPERTY(BlueprintAssignable, Category = "Boucle")
	FKLOnFactLearned OnFactLearned;

	/** Diffusé au début de chaque monde chargé, avec le numéro de boucle. */
	UPROPERTY(BlueprintAssignable, Category = "Boucle")
	FKLOnLoopStarted OnLoopStarted;

	/** Appelé par UKLLoopClock au lancement d'un monde de jeu. */
	void NotifyWorldStarted(UWorld* World);

private:
	void Save() const;

	UPROPERTY()
	TObjectPtr<UKLLoopSave> Data;

	bool bResetPending = false;
};

/** Côté monde : annonce la boucle au lancement et la relance au bout de LoopLengthDays jours. */
UCLASS()
class KENSHILIKE_API UKLLoopClock : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:
	UFUNCTION()
	void HandleDayStarted(int32 DayNumber);
};
