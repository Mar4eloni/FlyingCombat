// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/MissileLauncherWeapon.h"
#include "Weapons/MissileBase.h"
#include "Weapons/MissileLockSystem.h"
#include "Aircraft/AircraftPawnBase.h"

UMissileLauncherWeapon::UMissileLauncherWeapon()
{
    WeaponName = TEXT("Missile");
    Ammo = 6;
    FireRatePerSec = 0.5f; // 2 seconds between shots
}

void UMissileLauncherWeapon::Fire(const FAircraftState& State)
{
    if (!MissileClass || Ammo <= 0) return;

    AAircraftPawnBase* OwnerPawn = Cast<AAircraftPawnBase>(GetOwner());
    if (!OwnerPawn) return;

    const FVector Forward  = OwnerPawn->GetActorForwardVector();
    const FVector Right    = OwnerPawn->GetActorRightVector();
    const FVector Up       = OwnerPawn->GetActorUpVector();

    // Alternate pylons L/R
    const float PylonSide = bNextPylonLeft ? -1.f : 1.f;
    bNextPylonLeft = !bNextPylonLeft;

    // Compute spawn transform
    const FVector SpawnLoc = OwnerPawn->GetActorLocation()
        + Forward * LaunchOffset.X
        + Right   * (PylonSide * PylonOffsetY)
        + Up      * LaunchOffset.Z;

    const FRotator SpawnRot = OwnerPawn->GetActorRotation();

    FActorSpawnParameters Params;
    Params.Owner = OwnerPawn;
    Params.Instigator = OwnerPawn;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    AMissileBase* Missile = GetWorld()->SpawnActor<AMissileBase>(
        MissileClass, SpawnLoc, SpawnRot, Params);

    if (!Missile) return;

    // Resolve target from the lock system
    AActor* LockedTarget = nullptr;
    if (UMissileLockSystem* LockSys = OwnerPawn->MissileLockSystem)
    {
        if (LockSys->CurrentTarget.IsValid())
        {
            LockedTarget = LockSys->CurrentTarget.Get();
        }
    }

    // Initial velocity = aircraft velocity + small forward push for separation
    const FVector LaunchVelocity = State.WorldVelocity + (Forward * LaunchSpeedMS * 100.f);

    Missile->InitMissile(LockedTarget, LaunchVelocity);

    --Ammo;
    LastFireTime = GetWorld()->GetTimeSeconds();

    UE_LOG(LogTemp, Log, TEXT("%s launched %s at target %s"),
        *OwnerPawn->GetName(), *Missile->GetName(), *GetNameSafe(LockedTarget));
}