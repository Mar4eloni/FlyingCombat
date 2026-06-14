// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Aircraft/AircraftTypes.h"
#include "AircraftWeaponBase.generated.h"

/**
 * Abstract base class for all aircraft weapons.
 * Cannon and missile launchers derive from this.
 */
UCLASS(Abstract, ClassGroup = (Weapons), meta = (BlueprintSpawnableComponent))
class FLYINGCOMBAT_API UAircraftWeaponBase : public UActorComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	FString WeaponName = TEXT("Weapon");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	int32 Ammo = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	float FireRatePerSec = 10.f;

	bool CanFire() const;

	virtual void Fire(const FAircraftState& State) {}

protected:
	float LastFireTime = -999.f;
};
