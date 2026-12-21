#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "KLCreatureAnimInstance.generated.h"

class UAnimSequence;

/** Une animation jouée avec son temps et son poids. */
struct FKLCreatureAnimLayer
{
	const UAnimSequence* Seq = nullptr;
	float Time = 0.f;
	float Weight = 0.f;
	bool bLoop = true;
};

/** Ce que le proxy doit mélanger cette image : locomotion (repos/marche/course) puis actions par-dessus. */
struct FKLCreatureAnimSnapshot
{
	FKLCreatureAnimLayer Loco[3];
	FKLCreatureAnimLayer PrevAction;
	FKLCreatureAnimLayer Action;
};

/** Proxy natif : évalue les poses sans graphe d'Animation Blueprint. */
struct FKLCreatureAnimProxy : public FAnimInstanceProxy
{
	FKLCreatureAnimProxy() {}
	FKLCreatureAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual bool Evaluate(FPoseContext& Output) override;

	FKLCreatureAnimSnapshot Snapshot;
};

/**
 * Animation des créatures, entièrement en C++ (pas d'Animation Blueprint) :
 *  - locomotion : repos / marche / course mélangés selon la vitesse, cycles synchronisés ;
 *  - actions (attaque, mort, broutage, sortie du sable...) jouées par-dessus avec fondu.
 */
UCLASS(Transient, NotBlueprintable)
class KENSHILIKE_API UKLCreatureAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Animations de déplacement et vitesse (cm/s) à laquelle chacune avance sans glisser. */
	void SetLocomotion(UAnimSequence* Idle, UAnimSequence* Walk, UAnimSequence* Run,
	                   float WalkAnimSpeed, float RunAnimSpeed, float MaxPlayRate = 3.f);

	/** Joue une action par-dessus la locomotion. Renvoie sa durée (secondes, à cette vitesse). */
	float PlayAction(UAnimSequence* Seq, float PlayRate = 1.f, bool bLoop = false, bool bHoldLastFrame = false,
	                 float BlendIn = 0.2f, float BlendOut = 0.25f);

	/** Arrête l'action en cours (fondu vers la locomotion). */
	void StopAction(float BlendOut = 0.3f);

	bool IsPlayingAction() const { return Action.Seq != nullptr && !bActionFadingOut; }
	const UAnimSequence* GetCurrentAction() const { return bActionFadingOut ? nullptr : Action.Seq; }

	/** Vitesse lissée utilisée pour la locomotion. */
	float GetSmoothedSpeed() const { return SmoothedSpeed; }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> IdleSeq;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> WalkSeq;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> RunSeq;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> ActionSeqRef;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> PrevActionSeqRef;

	float WalkSpeed = 100.f;
	float RunSpeed = 300.f;
	float MaxRate = 3.f;

	float SmoothedSpeed = 0.f;
	float IdleTime = 0.f;
	float CyclePhase = 0.f; // phase commune marche/course (0-1)

	FKLCreatureAnimLayer Action;
	FKLCreatureAnimLayer PrevAction;
	float ActionRate = 1.f;
	float ActionBlendIn = 0.2f;
	float ActionBlendOut = 0.25f;
	float PrevFadeSpeed = 5.f;
	bool bActionHold = false;
	bool bActionFadingOut = false;
};
