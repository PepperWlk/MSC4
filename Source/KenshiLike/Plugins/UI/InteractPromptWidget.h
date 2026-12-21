#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InteractPromptWidget.generated.h"

/**
 * Invite d'interaction « façon Kenshi » : une petite touche [E] carrée, sombre et bordée de beige,
 * suivie d'une plaque avec l'action (« Parler », « Fouiller »...), posée au-dessus de l'objet
 * que la touche E activerait (AKLPlayerCharacter::FindInteractTarget). N'apparaît qu'à portée.
 * Créée par le joueur, plein écran, ne capte pas la souris.
 */
UCLASS()
class KENSHILIKE_API UInteractPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Hauteur ajoutée au-dessus de l'objet (unités monde). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interact Prompt")
	float HeightOffset = 30.f;

	/** Vitesse d'apparition / disparition. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interact Prompt")
	float FadeSpeed = 9.f;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	static FText LabelFor(const AActor* Target);

	TWeakObjectPtr<AActor> Target;
	FVector2D ScreenPos = FVector2D::ZeroVector;
	FString Label;
	float Alpha = 0.f;
	bool bOnScreen = false;
};
