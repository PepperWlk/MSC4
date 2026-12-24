#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "KLFaceComponent.generated.h"

class USkeletalMeshComponent;

/**
 * Anime le visage grâce aux expressions (morph targets) des habitants : clignements, micro-expressions,
 * et lèvres synchronisées avec les lettres du dialogue. Se désactive seul si le modèle n'a pas d'expressions.
 */
UCLASS(ClassGroup = (KenshiLike), meta = (BlueprintSpawnableComponent))
class KENSHILIKE_API UKLFaceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKLFaceComponent();

	/** Lettre en train d'être prononcée (0 = bouche au repos). */
	void SetSpokenChar(TCHAR InChar) { SpokenChar = InChar; }

	/** Air menaçant permanent (brigands). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visage", meta = (ClampMin = "0", ClampMax = "1"))
	float Anger = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visage", meta = (ClampMin = "0.5"))
	float BlinkInterval = 4.f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	void Drive(FName Morph, float Target, float DeltaTime, float Speed);

	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Mesh;
	TMap<FName, float> Values;
	TCHAR SpokenChar = 0;
	float NextBlink = 1.f;
	float BlinkTime = -1.f;
	float NextMood = 0.f;
	float MoodSmile = 0.f;
	float MoodBrow = 0.f;
};
