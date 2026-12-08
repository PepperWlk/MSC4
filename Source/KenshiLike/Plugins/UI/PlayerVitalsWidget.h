#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerVitalsWidget.generated.h"

class USizeBox;
class UImage;
class UTextBlock;
class UHorizontalBox;

/** Une barre peinte (fond sombre + remplissage + traînée qui rattrape la valeur). */
USTRUCT()
struct FPaintedBar
{
	GENERATED_BODY()

	UPROPERTY(Transient) TObjectPtr<USizeBox> Fill;
	UPROPERTY(Transient) TObjectPtr<USizeBox> Trail;
	UPROPERTY(Transient) TObjectPtr<UImage> FillImage;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Current;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Max;

	float Width = 300.f;
	float Shown = 1.f;       // pourcentage affiché (lissé)
	float TrailPct = 1.f;    // traînée claire après une perte
	float TrailDelay = 0.f;
	FLinearColor Color = FLinearColor::White;
};

/**
 * Vie, endurance et expérience en traits de pinceau (bas gauche de l'écran),
 * avec le niveau et les icônes d'état (faim, fatigue, soif) au-dessus.
 * Entièrement construit en C++ : il suffit de le poser dans WBP_HUD.
 */
UCLASS()
class KENSHILIKE_API UPlayerVitalsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals")
	float HealthWidth = 330.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals")
	float StaminaWidth = 270.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals")
	float XPWidth = 230.f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	void BuildTree();
	UWidget* BuildBar(FPaintedBar& Bar, float Width, float Height, const FLinearColor& Color, int32 FontSize, bool bWithText);
	void UpdateBar(FPaintedBar& Bar, float Current, float Max, float DeltaTime, bool bPulse);

	UPROPERTY(Transient) FPaintedBar HealthBar;
	UPROPERTY(Transient) FPaintedBar StaminaBar;
	UPROPERTY(Transient) FPaintedBar XPBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LevelText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> XPText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LevelUpText;

	int32 LastLevel = -1;
	float LevelUpTime = 0.f;
	float Time = 0.f;
};
