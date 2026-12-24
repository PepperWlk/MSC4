#include "KLVFXSettings.h"
#include "NiagaraSystem.h"
#include "Camera/CameraShakeBase.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"

namespace KLVFXDefaults
{
	static const TCHAR* Ex  = TEXT("/Game/Fab/NiagaraExamples/");
	static const TCHAR* Mag = TEXT("/Game/Fab/Mixed_Magic_VFX_Pack/VFX/");
	static const TCHAR* Own = TEXT("/Game/__Game/VFX/");

	/** "/Game/Dir/NS_Name" -> "/Game/Dir/NS_Name.NS_Name" */
	static FSoftObjectPath Obj(const FString& Root, const FString& Rel)
	{
		const FString Path = Root + Rel;
		return FSoftObjectPath(Path + TEXT(".") + FPaths::GetBaseFilename(Path));
	}

	static const TCHAR* Shake = TEXT("/Game/Fab/NiagaraExamples/FX_Explosions/CameraShake/CS_Explosion_01.CS_Explosion_01_C");
}

UKLVFXSettings::UKLVFXSettings()
{
	using namespace KLVFXDefaults;

	auto Add = [this](EKLVFX Id, const FString& Root, const FString& Rel, float Scale) -> FKLVFXEntry&
	{
		FKLVFXEntry& E = Effects.Add(Id);
		E.System = TSoftObjectPtr<UNiagaraSystem>(Obj(Root, Rel));
		E.Scale = Scale;
		return E;
	};
	auto Second = [](FKLVFXEntry& E, const FString& Root, const FString& Rel, float Scale)
	{
		E.SecondarySystem = TSoftObjectPtr<UNiagaraSystem>(Obj(Root, Rel));
		E.SecondaryScale = Scale;
	};
	auto WithShake = [](FKLVFXEntry& E, float Scale, float Radius)
	{
		E.Shake = TSoftClassPtr<UCameraShakeBase>(FSoftObjectPath(Shake));
		E.ShakeScale = Scale;
		E.ShakeRadius = Radius;
	};
	const FLinearColor Sand(0.62f, 0.46f, 0.30f);

	// ---------------------------------------------------------------- Combat
	{
		FKLVFXEntry& E = Add(EKLVFX::HitLight, Ex, TEXT("FX_Weapons/Impacts/NS_Impact_Concrete"), 0.7f);
		E.TintParameter = TEXT("Base Color"); E.Tint = Sand;
		WithShake(E, 0.15f, 1800.f);
	}
	{
		FKLVFXEntry& E = Add(EKLVFX::HitHeavy, Mag, TEXT("NS_Big_Hammer_Impact"), 0.45f);
		Second(E, Ex, TEXT("FX_Weapons/Impacts/NS_Impact_Concrete"), 1.1f);
		E.TintParameter = TEXT("Base Color"); E.Tint = Sand;
		WithShake(E, 0.45f, 2200.f);
	}
	{
		FKLVFXEntry& E = Add(EKLVFX::HitKill, Ex, TEXT("FX_Explosions/NS_Dirt_Explosion_Small"), 0.6f);
		Second(E, Mag, TEXT("NS_Dark_Stone_Impact"), 0.5f);
		WithShake(E, 0.6f, 2500.f);
	}
	{
		FKLVFXEntry& E = Add(EKLVFX::HitBlocked, Ex, TEXT("FX_Sparks/NS_Spark_Burst"), 0.6f);
		Second(E, Ex, TEXT("FX_Weapons/Impacts/NS_Impact_Metal"), 0.6f);
		WithShake(E, 0.25f, 1500.f);
	}
	{
		FKLVFXEntry& E = Add(EKLVFX::PlayerHurt, Ex, TEXT("FX_Weapons/Impacts/NS_Impact_Concrete"), 0.8f);
		E.TintParameter = TEXT("Base Color"); E.Tint = FLinearColor(0.45f, 0.12f, 0.08f);
		WithShake(E, 0.5f, 1500.f);
	}

	// ---------------------------------------------------------------- Techniques
	Add(EKLVFX::SkillDash, Own, TEXT("NS_KL_SandStep"), 1.6f);
	{
		FKLVFXEntry& E = Add(EKLVFX::SkillSpin, Ex, TEXT("FX_Explosions/NS_Dirt_Explosion_Small"), 0.7f);
		WithShake(E, 0.2f, 2000.f);
	}
	{
		FKLVFXEntry& E = Add(EKLVFX::SkillUppercut, Ex, TEXT("FX_Sparks/NS_Spark_Burst"), 0.8f);
		Second(E, Mag, TEXT("NS_Gelmir_Wizard_Impact"), 0.35f);
		WithShake(E, 0.3f, 2000.f);
	}
	{
		FKLVFXEntry& E = Add(EKLVFX::SkillFlurryFinish, Mag, TEXT("NS_Big_Hammer_Impact"), 0.6f);
		WithShake(E, 0.5f, 2000.f);
	}
	{
		FKLVFXEntry& E = Add(EKLVFX::SkillSlam, Ex, TEXT("FX_Explosions/NS_Dirt_Explosion_Medium"), 0.9f);
		Second(E, Mag, TEXT("NS_Big_Hammer_Impact"), 0.8f);
		WithShake(E, 1.f, 3000.f);
	}
	{
		FKLVFXEntry& E = Add(EKLVFX::SkillIronWave, Mag, TEXT("NS_Gelmir_Wizard_Impact"), 0.8f);
		Second(E, Ex, TEXT("FX_Explosions/NS_Dirt_Explosion_Small"), 0.8f);
		WithShake(E, 0.5f, 2500.f);
	}
	{
		FKLVFXEntry& E = Add(EKLVFX::SkillLotusImpact, Ex, TEXT("FX_Explosions/NS_Dirt_Explosion_Medium"), 1.f);
		Second(E, Mag, TEXT("NS_Dark_Stone_Impact"), 0.9f);
		WithShake(E, 1.2f, 3000.f);
	}
	Add(EKLVFX::SkillGatesAura, Ex, TEXT("FX_Player/NS_Player_Buff_Looping"), 1.f);
	{
		FKLVFXEntry& E = Add(EKLVFX::SkillTigerBlast, Mag, TEXT("Sperate_VFX/NS_Magma_Shot_Impact"), 0.9f);
		Second(E, Ex, TEXT("FX_Explosions/NS_Explosion_Small"), 0.6f);
		WithShake(E, 0.8f, 2500.f);
	}

	// ---------------------------------------------------------------- Déplacement
	Add(EKLVFX::Footstep, Own, TEXT("NS_KL_SandStep"), 0.8f);
	Add(EKLVFX::FootstepSprint, Own, TEXT("NS_KL_SandStep"), 1.15f);
	Add(EKLVFX::Land, Own, TEXT("NS_KL_SandStep"), 2.2f);
	Add(EKLVFX::Dodge, Own, TEXT("NS_KL_SandStep"), 1.8f);

	// ---------------------------------------------------------------- Apparition des ennemis
	Add(EKLVFX::SpawnRise, Own, TEXT("NS_KL_SandRise"), 1.f).MaxLifetime = 2.4f;
	{
		FKLVFXEntry& E = Add(EKLVFX::SpawnPop, Ex, TEXT("FX_Explosions/NS_Dirt_Explosion_Medium"), 0.7f);
		Second(E, Mag, TEXT("NS_Dark_Stone_Impact"), 0.6f);
		WithShake(E, 0.35f, 2500.f);
		E.MaxLifetime = 2.2f;
	}
	Add(EKLVFX::SpawnOrb, Own, TEXT("NS_KL_SpawnVortex"), 1.f);
	{
		FKLVFXEntry& E = Add(EKLVFX::SpawnBreakout, Own, TEXT("NS_KL_SandRise"), 1.2f);
		Second(E, Ex, TEXT("FX_Weapons/Impacts/NS_Impact_Concrete"), 1.8f);
		E.TintParameter = TEXT("Base Color"); E.Tint = Sand;
		WithShake(E, 0.3f, 2200.f);
		E.MaxLifetime = 2.4f;
	}

	// ---------------------------------------------------------------- Tempête
	Add(EKLVFX::StormLocal, Own, TEXT("NS_KL_StormLocal"), 1.f);
	{
		FKLVFXEntry& E = Add(EKLVFX::StormLightning, Mag, TEXT("NS_Lightning_Strike"), 2.5f);
		Second(E, Ex, TEXT("FX_Explosions/NS_Dirt_Explosion_Small"), 1.2f);
		WithShake(E, 0.6f, 6000.f);
		E.MaxLifetime = 3.f;
	}

	HitFlashMaterial = TSoftObjectPtr<UMaterialInterface>(Obj(Own, TEXT("MI_KL_HitFlash")));
	FootprintMaterial = TSoftObjectPtr<UMaterialInterface>(Obj(Own, TEXT("MI_KL_Footprint")));
	CraterMaterial = TSoftObjectPtr<UMaterialInterface>(Obj(Own, TEXT("MI_KL_Crater")));
	AtmosphereCollection = TSoftObjectPtr<UMaterialParameterCollection>(Obj(Own, TEXT("MPC_KL_Atmosphere")));
}
