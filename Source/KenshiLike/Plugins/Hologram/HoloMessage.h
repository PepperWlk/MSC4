#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../Core/Interactable.h"
#include "HoloMessage.generated.h"

class UStaticMeshComponent;
class UAudioComponent;
class USoundBase;
class UHoloSubtitleWidget;

/** Une ligne de sous-titre : texte affiché pendant Duration secondes. */
USTRUCT(BlueprintType)
struct FHoloSubtitleLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hologram", meta = (MultiLine = "true"))
	FText Text;

	/** Durée d'affichage (s). Quand l'audio sera ajouté, la caler sur la réplique. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hologram", meta = (ClampMin = "0.2"))
	float Duration = 3.5f;
};

/**
 * Message holographique : le joueur interagit avec (E), un audio se lance
 * et ses sous-titres s'affichent en bas de l'écran, sous le personnage.
 * Pour l'instant le visuel est un cube placeholder qui tourne et flotte.
 * Interagir pendant la lecture coupe le message. S'éloigner trop le coupe aussi.
 */
UCLASS()
class KENSHILIKE_API AHoloMessage : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AHoloMessage();

	virtual void Interact(APawn* Player) override;

	// ------------------------------------------------------------------ Contenu
	/** Nom affiché au-dessus des sous-titres. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hologram")
	FText SpeakerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hologram")
	TArray<FHoloSubtitleLine> Lines;

	/** Audio du message (à ajouter plus tard). Vide = sous-titres seuls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hologram")
	TObjectPtr<USoundBase> MessageSound;

	/** Petit temps avant la première ligne (le temps que l'hologramme "s'allume"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hologram", meta = (ClampMin = "0"))
	float StartDelay = 0.4f;

	/** Le message se coupe si le joueur s'éloigne au-delà (0 = jamais). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hologram", meta = (ClampMin = "0"))
	float MaxListenDistance = 1500.f;

	// ------------------------------------------------------------------ Placeholder visuel
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hologram|Visuel")
	float SpinSpeed = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hologram|Visuel")
	float BobHeight = 6.f;

	// ------------------------------------------------------------------ API
	UFUNCTION(BlueprintCallable, Category = "Hologram")
	void PlayMessage(APawn* Listener);

	UFUNCTION(BlueprintCallable, Category = "Hologram")
	void StopMessage();

	UFUNCTION(BlueprintPure, Category = "Hologram")
	bool IsPlaying() const { return bPlaying; }

	UFUNCTION(BlueprintImplementableEvent, Category = "Hologram")
	void OnMessageStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "Hologram")
	void OnMessageFinished();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void ShowLine(int32 Index);
	void FinishMessage();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hologram")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hologram")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hologram")
	TObjectPtr<UAudioComponent> Audio;

	UPROPERTY(Transient) TObjectPtr<UHoloSubtitleWidget> Subtitles;

	TWeakObjectPtr<APawn> CurrentListener;
	FTimerHandle LineTimer;
	int32 CurrentLine = INDEX_NONE;
	bool bPlaying = false;
	float MeshBaseZ = 0.f;
	float RunningTime = 0.f;
};
