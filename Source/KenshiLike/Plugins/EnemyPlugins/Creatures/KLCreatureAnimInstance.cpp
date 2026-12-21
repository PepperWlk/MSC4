#include "KLCreatureAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "GameFramework/Pawn.h"

// =====================================================================================
//  Proxy : mélange des poses (peut tourner sur un thread de travail)
// =====================================================================================

bool FKLCreatureAnimProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();

	float Acc = 0.f;
	auto AddLayer = [&](const FKLCreatureAnimLayer& L, bool bOverride)
	{
		if (!L.Seq || L.Weight <= KINDA_SMALL_NUMBER) return;

		const FAnimExtractContext Ctx(static_cast<double>(L.Time), false, FDeltaTimeRecord(), L.bLoop);
		if (Acc <= 0.f)
		{
			FAnimationPoseData Data(Output);
			L.Seq->GetAnimationPose(Data, Ctx);
			Acc = bOverride ? 1.f : L.Weight;
			return;
		}

		FPoseContext Sample(Output);
		{
			FAnimationPoseData Data(Sample);
			L.Seq->GetAnimationPose(Data, Ctx);
		}

		// Locomotion : moyenne pondérée. Action : passe par-dessus ce qui est déjà là.
		const float WeightOfCurrent = bOverride ? (1.f - L.Weight) : Acc / (Acc + L.Weight);
		FPoseContext Blended(Output);
		FAnimationPoseData Result(Blended);
		FAnimationRuntime::BlendTwoPosesTogether(FAnimationPoseData(Output), FAnimationPoseData(Sample), WeightOfCurrent, Result);
		Output.Pose.CopyBonesFrom(Blended.Pose);
		Output.Curve.CopyFrom(Blended.Curve);
		Output.CustomAttributes = Blended.CustomAttributes;
		Acc = bOverride ? 1.f : Acc + L.Weight;
	};

	for (const FKLCreatureAnimLayer& L : Snapshot.Loco) AddLayer(L, false);
	if (Acc <= 0.f) Acc = 1.f; // aucune locomotion : la pose de référence sert de base
	AddLayer(Snapshot.PrevAction, true);
	AddLayer(Snapshot.Action, true);
	return true;
}

// =====================================================================================
//  Instance : avance les temps et les poids (thread de jeu)
// =====================================================================================

FAnimInstanceProxy* UKLCreatureAnimInstance::CreateAnimInstanceProxy()
{
	return new FKLCreatureAnimProxy(this);
}

void UKLCreatureAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FKLCreatureAnimProxy*>(InProxy);
}

void UKLCreatureAnimInstance::SetLocomotion(UAnimSequence* Idle, UAnimSequence* Walk, UAnimSequence* Run,
                                            float WalkAnimSpeed, float RunAnimSpeed, float MaxPlayRate)
{
	IdleSeq = Idle;
	WalkSeq = Walk;
	RunSeq = Run;
	WalkSpeed = FMath::Max(1.f, WalkAnimSpeed);
	RunSpeed = FMath::Max(WalkSpeed + 1.f, RunAnimSpeed);
	MaxRate = FMath::Max(1.f, MaxPlayRate);
}

float UKLCreatureAnimInstance::PlayAction(UAnimSequence* Seq, float PlayRate, bool bLoop, bool bHoldLastFrame,
                                          float BlendIn, float BlendOut)
{
	if (!Seq) return 0.f;

	// L'action en cours s'efface pendant que la nouvelle apparaît
	if (Action.Seq && Action.Weight > 0.01f)
	{
		PrevAction = Action;
		PrevActionSeqRef = ActionSeqRef;
		PrevFadeSpeed = 1.f / FMath::Max(0.05f, BlendIn);
	}

	ActionSeqRef = Seq;
	Action.Seq = Seq;
	Action.Time = 0.f;
	Action.Weight = BlendIn <= 0.f ? 1.f : 0.f;
	Action.bLoop = bLoop;
	ActionRate = FMath::Max(0.01f, PlayRate);
	ActionBlendIn = FMath::Max(0.f, BlendIn);
	ActionBlendOut = FMath::Max(0.01f, BlendOut);
	bActionHold = bHoldLastFrame;
	bActionFadingOut = false;
	return Seq->GetPlayLength() / ActionRate;
}

void UKLCreatureAnimInstance::StopAction(float BlendOut)
{
	if (!Action.Seq) return;
	ActionBlendOut = FMath::Max(0.01f, BlendOut);
	bActionFadingOut = true;
	bActionHold = false;
}

void UKLCreatureAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const float Dt = FMath::Max(0.f, DeltaSeconds);

	// ---------- Vitesse ----------
	float Speed = 0.f;
	if (const APawn* Pawn = TryGetPawnOwner())
	{
		Speed = Pawn->GetVelocity().Size2D();
	}
	SmoothedSpeed = FMath::FInterpTo(SmoothedSpeed, Speed, Dt, 6.f);
	const float S = SmoothedSpeed;

	// ---------- Poids et vitesse de lecture de la locomotion ----------
	float WIdle = 1.f, WWalk = 0.f, WRun = 0.f, CycleRate = 1.f;
	if (WalkSeq)
	{
		if (S < WalkSpeed)
		{
			WWalk = S / WalkSpeed;
			WIdle = 1.f - WWalk;
		}
		else if (RunSeq && S < RunSpeed)
		{
			WRun = (S - WalkSpeed) / (RunSpeed - WalkSpeed);
			WWalk = 1.f - WRun;
			WIdle = 0.f;
		}
		else
		{
			WIdle = 0.f;
			if (RunSeq) { WRun = 1.f; CycleRate = FMath::Min(S / RunSpeed, MaxRate); }
			else        { WWalk = 1.f; CycleRate = FMath::Min(S / WalkSpeed, MaxRate); }
		}
	}
	if (!IdleSeq && WIdle > 0.f && WalkSeq)
	{
		WWalk = 1.f; WIdle = 0.f;
	}

	// Phase commune : marche et course restent calées pendant le mélange (comme un groupe de synchro)
	const float WalkLen = WalkSeq ? FMath::Max(0.05f, WalkSeq->GetPlayLength()) : 1.f;
	const float RunLen = RunSeq ? FMath::Max(0.05f, RunSeq->GetPlayLength()) : WalkLen;
	const float MixLen = FMath::Lerp(WalkLen, RunLen, WRun / FMath::Max(KINDA_SMALL_NUMBER, WWalk + WRun));
	if (WWalk + WRun > 0.f)
	{
		CyclePhase = FMath::Fmod(CyclePhase + Dt * CycleRate / MixLen, 1.f);
	}
	if (IdleSeq)
	{
		IdleTime = FMath::Fmod(IdleTime + Dt, FMath::Max(0.05f, IdleSeq->GetPlayLength()));
	}

	// ---------- Actions ----------
	if (PrevAction.Seq)
	{
		PrevAction.Weight -= Dt * PrevFadeSpeed;
		PrevAction.Time = FMath::Min(PrevAction.Time + Dt, PrevAction.Seq->GetPlayLength());
		if (PrevAction.Weight <= 0.f) { PrevAction = FKLCreatureAnimLayer(); PrevActionSeqRef = nullptr; }
	}

	if (Action.Seq)
	{
		const float Len = Action.Seq->GetPlayLength();
		Action.Time += Dt * ActionRate;

		if (Action.bLoop)
		{
			Action.Time = FMath::Fmod(Action.Time, FMath::Max(0.01f, Len));
		}
		else if (Action.Time >= Len)
		{
			Action.Time = Len;
			if (!bActionHold) bActionFadingOut = true;
		}

		// Un coup non bouclé commence à s'effacer juste avant sa fin
		const bool bNearEnd = !Action.bLoop && !bActionHold && (Len - Action.Time) / ActionRate <= ActionBlendOut;
		if (bActionFadingOut || bNearEnd)
		{
			Action.Weight -= Dt / ActionBlendOut;
			if (Action.Weight <= 0.f)
			{
				Action = FKLCreatureAnimLayer();
				ActionSeqRef = nullptr;
				bActionFadingOut = false;
			}
		}
		else
		{
			Action.Weight = ActionBlendIn <= 0.f ? 1.f : FMath::Min(1.f, Action.Weight + Dt / ActionBlendIn);
		}
	}

	// ---------- Instantané pour le proxy ----------
	FKLCreatureAnimSnapshot Snap;
	Snap.Loco[0] = { IdleSeq, IdleTime, WIdle, true };
	Snap.Loco[1] = { WalkSeq, CyclePhase * WalkLen, WWalk, true };
	Snap.Loco[2] = { RunSeq, CyclePhase * RunLen, WRun, true };
	Snap.PrevAction = PrevAction;
	Snap.Action = Action;
	GetProxyOnGameThread<FKLCreatureAnimProxy>().Snapshot = Snap;
}
