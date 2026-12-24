#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "../Core/Interactable.h"
#include "NPCBase.generated.h"

class ATownZone;
class ACameraActor;
class UDataTable;
class UCraftingWidget;
class UNPCDialogueWidget;
class UKLFaceComponent;

UENUM(BlueprintType)
enum class ENPCRole : uint8
{
	Villager UMETA(DisplayName = "Habitant (se balade en ville)"),
	Merchant UMETA(DisplayName = "Marchand (reste à son étal, vend via une recette)")
};

/**
 * Habitant d'une ville. Ne peut exister que dans une ATownZone.
 *  - Habitant : se promène dans la ville, fait des pauses, va aux lieux d'intérêt.
 *  - Marchand : reste à son poste ; "Commercer" ouvre l'interface de crafting avec SA table de recettes
 *    (une recette dont un ingrédient est PDA_Gold = un article à acheter).
 * Interaction : le joueur appelle Interact (IInteractable), qui appelle InteractWith.
 * Pendant le dialogue la caméra passe devant le visage du NPC, le joueur est caché et le NPC se tourne vers lui.
 */
UCLASS()
class KENSHILIKE_API ANPCBase : public ACharacter, public IInteractable
{
	GENERATED_BODY()

public:
	ANPCBase();

	virtual void Interact(APawn* Player) override { InteractWith(Player); }

	// ------------------------------------------------------------------ Identité
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	ENPCRole NPCRole = ENPCRole::Villager;

	/** Ville d'appartenance. Vide = trouvée automatiquement d'après la position. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "NPC")
	TObjectPtr<ATownZone> Town;

	// ------------------------------------------------------------------ Dialogue
	/** Répliques dites l'une après l'autre. Vide = une réplique au hasard parmi RandomLines. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue", meta = (MultiLine = "true"))
	TArray<FText> DialogueLines;

	/** Utilisées quand DialogueLines est vide : une seule, tirée au hasard à chaque discussion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue", meta = (MultiLine = "true"))
	TArray<FText> RandomLines;

	/** Os ou socket du visage, visé par la caméra. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue")
	FName HeadBoneName = TEXT("head");

	/** Distance caméra / visage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue", meta = (ClampMin = "30"))
	float DialogueCameraDistance = 115.f;

	/** Décalage vertical de la caméra par rapport au visage (négatif = légèrement en contre-plongée). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue")
	float DialogueCameraHeight = -4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue", meta = (ClampMin = "10", ClampMax = "120"))
	float DialogueCameraFOV = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue", meta = (ClampMin = "0"))
	float CameraBlendTime = 0.45f;

	/** Vitesse à laquelle le NPC se tourne vers le joueur (degrés/s environ). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue", meta = (ClampMin = "0"))
	float TurnSpeed = 8.f;

	UPROPERTY(EditAnywhere, Category = "NPC|Dialogue")
	TSubclassOf<UNPCDialogueWidget> DialogueWidgetClass;

	// ------------------------------------------------------------------ Marchand
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Marchand", meta = (EditCondition = "NPCRole == ENPCRole::Merchant"))
	FText MerchantGreeting = NSLOCTEXT("NPC", "MerchantGreeting", "Bienvenue, voyageur ! Jetez un œil à ma marchandise.");

	/** Recettes du marchand (row type FCraftingRecipe). Mettre PDA_Gold en ingrédient pour un prix en or. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Marchand", meta = (EditCondition = "NPCRole == ENPCRole::Merchant"))
	TObjectPtr<UDataTable> RecipeTable;

	/** Filtre de station des recettes (vide = toutes les recettes sans station). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Marchand", meta = (EditCondition = "NPCRole == ENPCRole::Merchant"))
	FGameplayTag StationTag;

	UPROPERTY(EditAnywhere, Category = "NPC|Marchand", meta = (EditCondition = "NPCRole == ENPCRole::Merchant"))
	TSubclassOf<UCraftingWidget> TradeWidgetClass;

	// ------------------------------------------------------------------ Balade
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Balade", meta = (ClampMin = "0"))
	float WalkSpeed = 160.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Balade", meta = (ClampMin = "0"))
	float MinIdleTime = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Balade", meta = (ClampMin = "0"))
	float MaxIdleTime = 10.f;

	// ------------------------------------------------------------------ API
	/** Premier appel : ouvre le dialogue. Appels suivants : réplique suivante. */
	UFUNCTION(BlueprintCallable, Category = "NPC")
	void InteractWith(APawn* Player);

	UFUNCTION(BlueprintCallable, Category = "NPC")
	void AdvanceDialogue();

	UFUNCTION(BlueprintCallable, Category = "NPC")
	void EndDialogue();

	UFUNCTION(BlueprintCallable, Category = "NPC")
	void OpenTrade();

	UFUNCTION(BlueprintPure, Category = "NPC")
	bool IsInDialogue() const { return bInDialogue; }

	UFUNCTION(BlueprintPure, Category = "NPC")
	bool IsMerchant() const { return NPCRole == ENPCRole::Merchant; }

	UFUNCTION(BlueprintPure, Category = "NPC")
	FText GetDisplayNameOrDefault() const;

	const FVector& GetHomeLocation() const { return HomeLocation; }

	/** Événements pour le Blueprint (animations, sons...). */
	UFUNCTION(BlueprintImplementableEvent, Category = "NPC")
	void OnDialogueStarted(APawn* Player);

	UFUNCTION(BlueprintImplementableEvent, Category = "NPC")
	void OnDialogueEnded();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void ShowCurrentLine();
	FVector GetFaceLocation() const;
	void SetupDialogueCamera(APlayerController* PC);
	void RestorePlayer(APlayerController* PC);

	UFUNCTION() void HandleTradeClosed();

	/** Clignements, micro-expressions et lèvres pendant le dialogue. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	TObjectPtr<UKLFaceComponent> FaceAnim;

	FVector HomeLocation = FVector::ZeroVector;
	FRotator HomeRotation = FRotator::ZeroRotator;

	bool bInDialogue = false;
	bool bTrading = false;
	int32 LineIndex = 0;
	TArray<FText> ActiveLines;

	TWeakObjectPtr<APawn> DialoguePlayer;
	bool bPlayerWasHidden = false;

	UPROPERTY(Transient) TObjectPtr<ACameraActor> DialogueCamera;
	UPROPERTY(Transient) TObjectPtr<UNPCDialogueWidget> DialogueWidget;
	UPROPERTY(Transient) TObjectPtr<UCraftingWidget> TradeWidget;
};
