#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NPCDialogueWidget.generated.h"

class ANPCBase;
class UTextBlock;
class UButton;
class UHorizontalBox;

/**
 * Boîte de dialogue en bas de l'écran (bandes cinéma en haut et en bas), entièrement construite en C++.
 * Le texte s'écrit lettre par lettre. E / Espace / Entrée / clic : suite. Échap : quitter.
 */
UCLASS()
class KENSHILIKE_API UNPCDialogueWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(ANPCBase* InNPC);
	void ShowLine(const FText& Speaker, const FText& Line, bool bHasNext, bool bCanTrade);

	/** true si le texte était en train de s'écrire (il est alors affiché en entier). */
	bool SkipTyping();

	/** Lettre en cours d'écriture, pour animer les lèvres (0 = silence). */
	TCHAR GetSpokenChar() const;

	/** Lettres par seconde (0 = instantané). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	float CharactersPerSecond = 45.f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	void BuildTree();
	UButton* MakeButton(const FText& Label, TObjectPtr<UTextBlock>& OutText);

	UFUNCTION() void OnNextClicked();
	UFUNCTION() void OnTradeClicked();
	UFUNCTION() void OnLeaveClicked();

	TWeakObjectPtr<ANPCBase> NPC;

	FString FullLine;
	float TypedChars = 0.f;
	bool bTyping = false;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> SpeakerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HintText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NextLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TradeLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LeaveLabel;
	UPROPERTY(Transient) TObjectPtr<UButton> NextButton;
	UPROPERTY(Transient) TObjectPtr<UButton> TradeButton;
	UPROPERTY(Transient) TObjectPtr<UButton> LeaveButton;
};
