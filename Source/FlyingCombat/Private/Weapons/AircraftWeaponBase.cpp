// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/AircraftWeaponBase.h"

bool UAircraftWeaponBase::CanFire() const
{
	if (Ammo <= 0) return false;
	const float TimeSinceFire = GetWorld()->GetTimeSeconds() - LastFireTime;
	return TimeSinceFire >= (1.f / FMath::Max(FireRatePerSec, 0.1f));
}
