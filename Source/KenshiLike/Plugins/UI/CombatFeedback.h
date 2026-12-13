#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/WorldSubsystem.h"
#include "CombatFeedback.generated.h"

class UTexture2D;

/** Style d'un nombre de dégâts flottant. */
UENUM(BlueprintType)
enum class EKLDamageKind : uint8
{
	Dealt,      // le joueur touche un ennemi
	DealtHeavy, // gros coup / coup final
	Kill,       // coup fatal
	Taken,      // le joueur est touché
	Blocked,    // coup encaissé en garde
	Dodged      // coup esquivé
};

struct FKLDamagePopup
{
	FVector WorldLocation = FVector::ZeroVector;
	float Amount = 0.f;
	EKLDamageKind Kind = EKLDamageKind::Dealt;
	double SpawnTime = 0.0;   // temps réel (insensible au ralenti / arrêt sur image)
	float JitterX = 0.f;
};

/**
 * Retours visuels de combat partagés par tous les personnages du monde :
 * nombres de dégâts, flash rouge quand le joueur est touché.
 * Les données sont ici, le dessin est fait par UCombatFeedbackWidget.
 */
UCLASS()
class KENSHILIKE_API UKLCombatFeedbackSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Fait apparaître un nombre de dégâts au-dessus de Target. */
	static void ShowDamage(const AActor* Target, float Amount, EKLDamageKind Kind);

	/** Flash rouge sur les bords de l'écran (Strength 0-1). */
	static void FlashPlayerHurt(const UObject* WorldContext, float Strength);

	TArray<FKLDamagePopup> Popups;
	double HurtFlashTime = -100.0;
	float HurtFlashStrength = 0.f;
};

/** Infos d'un sigle « au bord de la mort » à dessiner ce frame. */
struct FKLDeathMark
{
	FVector2D Screen = FVector2D::ZeroVector;
	float Scale = 1.f;
	float Phase = 0.f;
};

/**
 * Calque plein écran (créé par le joueur) qui dessine :
 *  - les nombres de dégâts qui jaillissent, montent et s'estompent ;
 *  - un sigle rouge pulsant au-dessus de la tête de tout personnage (joueur ou ennemi) presque mort ;
 *  - un voile rouge sur les bords quand le joueur est touché, et un battement quand il est presque mort.
 */
UCLASS()
class KENSHILIKE_API UCombatFeedbackWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Sous cette part de vie (0-1), le sigle rouge apparaît. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat Feedback")
	float NearDeathThreshold = 0.25f;

	/** Au-delà de cette distance de la caméra, on ne dessine pas le sigle des ennemis. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat Feedback")
	float MarkMaxDistance = 4500.f;

	/** Durée de vie d'un nombre de dégâts (secondes réelles). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat Feedback")
	float PopupDuration = 0.95f;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	bool ProjectToWidget(const FVector& World, FVector2D& OutLocal) const;
	void AddMark(const AActor* Actor, float HealthRatio, const FVector& CameraLocation);

	UPROPERTY(Transient) TObjectPtr<UTexture2D> SigilTexture;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> VignetteTexture;

	FSlateBrush SigilBrush;
	FSlateBrush VignetteBrush;

	TArray<FKLDeathMark> Marks;
	TArray<FKLDamagePopup> PopupSnapshot;
	TArray<FVector2D> PopupScreens;
	float PlayerHealthRatio = 1.f;
	float HurtFlashAlpha = 0.f;
};
