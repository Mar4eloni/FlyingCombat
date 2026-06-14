// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Weapons/AircraftWeaponBase.h"
#include "MissileLauncherWeapon.generated.h"

class AMissileBase;

/**
 * Missile launcher weapon component.
 * Spawns missile actors when fired. Configure MissileClass to AIM9 or AIM120.
 */
UCLASS(ClassGroup = (Weapons), meta = (BlueprintSpawnableComponent))
class FLYINGCOMBAT_API UMissileLauncherWeapon : public UAircraftWeaponBase
{
	GENERATED_BODY()

public:
	UMissileLauncherWeapon();
	virtual void Fire(const FAircraftState& State) override;

	/** Which missile class to spawn (BP_AIM9 or BP_AIM120). */
	UPROPERTY(EditAnywhere, Category = "Missile")
	TSubclassOf<AMissileBase> MissileClass;

	/** Offset from pawn location for spawn point (e.g., wing pylon). */
	UPROPERTY(EditAnywhere, Category = "Missile")
	FVector LaunchOffset = FVector(200.f, 0.f, -50.f);

	/** Pylons alternate L/R on each shot. */
	UPROPERTY(EditAnywhere, Category = "Missile")
	float PylonOffsetY = 150.f;

	/** Initial forward velocity in m/s added to launch (separation from aircraft). */
	UPROPERTY(EditAnywhere, Category = "Missile")
	float LaunchSpeedMS = 50.f;

protected:
	bool bNextPylonLeft = true;
};