// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Weapons/AircraftWeaponBase.h"
#include "CannonWeapon.generated.h"

class AAircraftBullet;
class UNiagaraSystem;
class USceneComponent;

UCLASS(ClassGroup = (Weapons), meta = (BlueprintSpawnableComponent))
class FLYINGCOMBAT_API UCannonWeapon : public UAircraftWeaponBase
{
	GENERATED_BODY()

public:
	UCannonWeapon();
	virtual void Fire(const FAircraftState& State) override;

	UPROPERTY(EditAnywhere, Category = "Cannon")
	TSubclassOf<AAircraftBullet> BulletClass;

	UPROPERTY(EditAnywhere, Category = "Cannon")
	TObjectPtr<UNiagaraSystem> MuzzleFlashFX;

	/** Bullet speed in m/s (added to aircraft velocity) */
	UPROPERTY(EditAnywhere, Category = "Cannon")
	float MuzzleVelocity = 1050.f;
};
