#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CompassWidget.generated.h"

/**
 * Boussole d'azimut en haut de l'écran : une règle graduée qui défile quand la caméra tourne.
 *  - cap actuel en grand au-dessus du repère central,
 *  - graduations tous les 5°, valeurs tous les 15°, points cardinaux N NE E SE S SO O NO,
 *  - fondu sur les bords.
 * Le nord (0°) est l'axe +X du monde ; les degrés augmentent dans le sens horaire (vers +Y = est).
 * À poser dans le HUD (taille conseillée 640 x 74), tout est dessiné par code.
 */
UCLASS()
class KENSHILIKE_API UCompassWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Angle visible d'un bord à l'autre (degrés). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Compass", meta = (ClampMin = "30", ClampMax = "360"))
	float VisibleDegrees = 130.f;

	/** Décalage du nord par rapport à l'axe +X du monde (degrés). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Compass")
	float NorthOffset = 0.f;

	/** Lissage du défilement (0 = instantané). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Compass", meta = (ClampMin = "0"))
	float Smoothing = 18.f;

	UFUNCTION(BlueprintPure, Category = "Compass")
	float GetHeading() const { return Heading; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	float ReadCameraHeading() const;

	float Heading = 0.f;
	bool bHasHeading = false;
};
