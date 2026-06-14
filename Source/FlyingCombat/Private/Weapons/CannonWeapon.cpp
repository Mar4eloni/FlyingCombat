// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/CannonWeapon.h"
#include "Weapons/AircraftBullet.h"
#include "NiagaraFunctionLibrary.h"

UCannonWeapon::UCannonWeapon()
{
	WeaponName = TEXT("GUN");
	Ammo = 800;
	FireRatePerSec = 20.f;
}

void UCannonWeapon::Fire(const FAircraftState& State)
{
	if (!CanFire() || !BulletClass) return;

	LastFireTime = GetWorld()->GetTimeSeconds();
	Ammo--;

	AActor* Owner = GetOwner();
	if (!Owner) return;

	const FVector MuzzleLoc = Owner->GetActorLocation() + Owner->GetActorForwardVector() * 300.f;
	const FVector BulletVel = Owner->GetActorForwardVector() * MuzzleVelocity * 100.f; // m/s → cm/s

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Owner;
	SpawnParams.Instigator = Cast<APawn>(Owner);

	AAircraftBullet* Bullet = GetWorld()->SpawnActor<AAircraftBullet>(
		BulletClass, MuzzleLoc, BulletVel.Rotation(), SpawnParams);

	if (Bullet)
	{
		Bullet->Launch(BulletVel);
	}

	// Muzzle flash FX
	if (MuzzleFlashFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(), MuzzleFlashFX, MuzzleLoc,
			Owner->GetActorForwardVector().Rotation());
	}
}
