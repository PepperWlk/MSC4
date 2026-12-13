#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HoloSubtitleWidget.generated.h"

class UTextBlock;
class UVerticalBox;
class UImage;
class UOverlay;

/**
 * Sous-titres façon cinéma, centrés en bas de l'écran sous le personnage :
 *  - nom de l'émetteur en cyan, en capitales espacées, qui scintille légèrement (hologramme),
 *  - texte blanc large, coupé uniquement entre les mots, sur une largeur calée sur l'écran,
 *  - halo sombre et doux derrière le texte pour rester lisible sur un décor clair,
 *  - chaque ligne apparaît en fondu en remontant légèrement.
 * Ne capte ni la souris ni le clavier : le joueur peut continuer à bouger.
 */
UCLASS()
class KENSHILIKE_API UHoloSubtitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowLine(const FText& Speaker, const FText& Line);

	/** Fondu de sortie puis retrait de l'écran. */
	void HideAndRemove();

	UPROPERTY(EditAnywhere, Category = "Subtitles")
	float FadeTime = 0.22f;

	/** Part de la largeur de l'écran que peut occuper une ligne de texte. */
	UPROPERTY(EditAnywhere, Category = "Subtitles", meta = (ClampMin = "0.3", ClampMax = "0.95"))
	float WidthFraction = 0.6f;

	/** Distance au bas de l'écran, en part de la hauteur. */
	UPROPERTY(EditAnywhere, Category = "Subtitles", meta = (ClampMin = "0", ClampMax = "0.5"))
	float BottomFraction = 0.11f;

	UPROPERTY(EditAnywhere, Category = "Subtitles")
	int32 TextSize = 24;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	void BuildTree();
	void ApplyLayout(const FVector2D& ScreenSize);
	void SetTexts(const FText& Speaker, const FText& Line);

	UPROPERTY(Transient) TObjectPtr<UOverlay> Block;
	UPROPERTY(Transient) TObjectPtr<UImage> Backdrop;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SpeakerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LineText;

	FVector2D LastScreenSize = FVector2D::ZeroVector;

	// Fondu : on descend à 0, on change le texte, on remonte à 1
	FText PendingSpeaker;
	FText PendingLine;
	bool bHasPending = false;
	bool bRemoving = false;
	float Alpha = 0.f;
	float TargetAlpha = 0.f;
	float Time = 0.f;
};
