// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Aircraft/AircraftPawnBase.h"
#include "Aircraft/AircraftFCS.h"
#include "Aircraft/AircraftFlightModel.h"
#include "Aircraft/AircraftDataAsset.h"
#include "Weapons/MissileLockSystem.h"
#include "Weapons/CMDispenser.h"
#include "Weapons/AircraftWeaponBase.h"
#include "Components/StaticMeshComponent.h"

AAircraftPawnBase::AAircraftPawnBase()
{
    PrimaryActorTick.bCanEverTick = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);
    SceneRoot->SetMobility(EComponentMobility::Movable);

    AircraftMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AircraftMesh"));
    AircraftMesh->SetupAttachment(SceneRoot);
    AircraftMesh->SetMobility(EComponentMobility::Movable);
    AircraftMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    AircraftMesh->SetCollisionObjectType(ECC_Pawn);

    FCS               = CreateDefaultSubobject<UAircraftFCS>(TEXT("FCS"));
    FlightModel       = CreateDefaultSubobject<UAircraftFlightModel>(TEXT("FlightModel"));
    MissileLockSystem = CreateDefaultSubobject<UMissileLockSystem>(TEXT("MissileLockSystem"));
    CMDispenser       = CreateDefaultSubobject<UCMDispenser>(TEXT("CMDispenser"));
}

void AAircraftPawnBase::BeginPlay()
{
    Super::BeginPlay();
    State.CurrentHP = (int32)MaxHP;

    // Force movable mobility (defensive — BP overrides can break this)
    if (SceneRoot)    SceneRoot->SetMobility(EComponentMobility::Movable);
    if (AircraftMesh) AircraftMesh->SetMobility(EComponentMobility::Movable);

    // Auto-discover all weapon components attached to this pawn
    Weapons.Empty();
    TArray<UAircraftWeaponBase*> FoundWeapons;
    GetComponents<UAircraftWeaponBase>(FoundWeapons);
    for (UAircraftWeaponBase* W : FoundWeapons)
    {
        Weapons.Add(W);
    }

    UE_LOG(LogTemp, Log, TEXT("%s: discovered %d weapon component(s)"),
        *GetName(), Weapons.Num());

    // Initialize HUD ammo display with the active weapon's info
    if (Weapons.IsValidIndex(ActiveWeaponIndex) && Weapons[ActiveWeaponIndex])
    {
        State.ActiveWeaponName = FText::FromString(Weapons[ActiveWeaponIndex]->WeaponName);
        State.ActiveWeaponAmmo = Weapons[ActiveWeaponIndex]->Ammo;
    }
}

void AAircraftPawnBase::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (FCS)         FCS->Update(DeltaTime, State, AircraftData);
    if (FlightModel) FlightModel->Update(DeltaTime, State, this, AircraftData);

    // Keep HUD-facing ammo in sync with the active weapon
    if (Weapons.IsValidIndex(ActiveWeaponIndex) && Weapons[ActiveWeaponIndex])
    {
        State.ActiveWeaponAmmo = Weapons[ActiveWeaponIndex]->Ammo;
    }

    UpdateDerived(DeltaTime);
}

void AAircraftPawnBase::InitializeFlight(float InitialThrottle, float InitialSpeedKnots)
{
    State.Throttle = FMath::Clamp(InitialThrottle, 0.f, 1.f);

    const float SpeedCM = InitialSpeedKnots * 51.44f; // knots → cm/s
    State.WorldVelocity = GetActorForwardVector() * SpeedCM;
    State.AirspeedKnots = InitialSpeedKnots;
}

bool AAircraftPawnBase::FireActiveWeapon()
{
    if (!Weapons.IsValidIndex(ActiveWeaponIndex)) return false;

    UAircraftWeaponBase* W = Weapons[ActiveWeaponIndex];
    if (!W || !W->CanFire()) return false;

    W->Fire(State);
    return true;
}

void AAircraftPawnBase::ApplyDamage(float Amount, AActor* DamageInstigator)
{
    State.CurrentHP = FMath::Max(0, State.CurrentHP - (int32)Amount);
    if (State.CurrentHP <= 0)
    {
        OnDestroyed_Aircraft();
    }
}

void AAircraftPawnBase::OnDestroyed_Aircraft()
{
    Destroy();
}