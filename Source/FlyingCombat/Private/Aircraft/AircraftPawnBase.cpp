// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Aircraft/AircraftPawnBase.h"
#include "Aircraft/AircraftFCS.h"
#include "Aircraft/AircraftFlightModel.h"
#include "Aircraft/AircraftDataAsset.h"
#include "Weapons/MissileLockSystem.h"
#include "Weapons/CMDispenser.h"
#include "Weapons/AircraftWeaponBase.h"
#include "Weapons/CannonWeapon.h"
#include "Weapons/MissileLauncherWeapon.h"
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

FGenericTeamId AAircraftPawnBase::GetGenericTeamId() const
{
    return FGenericTeamId(TeamId);
}

bool AAircraftPawnBase::IsHostileTo(const AActor* Other) const
{
    const AAircraftPawnBase* OtherAircraft = Cast<AAircraftPawnBase>(Other);
    if (!OtherAircraft) return false;
    return OtherAircraft->TeamId != TeamId;
}

bool AAircraftPawnBase::IsAlive() const
{
    return !bIsDead && State.CurrentHP > 0;
}

void AAircraftPawnBase::RegisterIncomingMissile(AActor* Missile)
{
    if (!IsValid(Missile)) return;
    if (IncomingMissiles.Contains(Missile)) return;
    IncomingMissiles.Add(Missile);
    IncomingMissileCount = IncomingMissiles.Num();
}

void AAircraftPawnBase::UnregisterIncomingMissile(AActor* Missile)
{
    IncomingMissiles.Remove(Missile);
    IncomingMissileCount = IncomingMissiles.Num();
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

    // Sort weapons: UCannonWeapon first, then missile launchers
    UCannonWeapon* Cannon = nullptr;
    TArray<UMissileLauncherWeapon*> MissileLaunchers;
    TArray<UAircraftWeaponBase*> OtherWeapons;

    for (UAircraftWeaponBase* W : Weapons)
    {
        if (UCannonWeapon* CW = Cast<UCannonWeapon>(W))
        {
            Cannon = CW;
        }
        else if (UMissileLauncherWeapon* MLW = Cast<UMissileLauncherWeapon>(W))
        {
            MissileLaunchers.Add(MLW);
        }
        else
        {
            OtherWeapons.Add(W);
        }
    }

    Weapons.Empty();
    if (Cannon) Weapons.Add(Cannon);
    for (UMissileLauncherWeapon* MLW : MissileLaunchers)
    {
        Weapons.Add(MLW);
    }
    for (UAircraftWeaponBase* OW : OtherWeapons)
    {
        Weapons.Add(OW);
    }

    // Set ActiveWeaponIndex to the first missile launcher if one exists
    if (MissileLaunchers.Num() > 0)
    {
        ActiveWeaponIndex = 1; // First missile launcher (after cannon at index 0)
    }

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

    // Clean up invalid missile entries and update missile warning
    IncomingMissiles.RemoveAll([](const TWeakObjectPtr<AActor>& WeakMissile)
    {
        return !WeakMissile.IsValid();
    });
    IncomingMissileCount = IncomingMissiles.Num();
    State.bMissileWarning = IncomingMissileCount > 0;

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
    // Guard: already dead, no damage, or invulnerable
    if (bIsDead || Amount <= 0.f || bInvulnerable) return;

    State.CurrentHP = FMath::Max(0, State.CurrentHP - (int32)Amount);

    // Broadcast damage event
    OnDamaged.Broadcast(Amount, DamageInstigator, State.CurrentHP);

    UE_LOG(LogTemp, Log, TEXT("%s took %.1f damage from %s - HP now %d"),
        *GetName(), Amount, IsValid(DamageInstigator) ? *DamageInstigator->GetName() : TEXT("none"),
        State.CurrentHP);

    // Check death
    if (State.CurrentHP <= 0 && !bIsDead)
    {
        bIsDead = true;
        OnDestroyed_Aircraft();
    }
}

void AAircraftPawnBase::OnDestroyed_Aircraft()
{
    UE_LOG(LogTemp, Log, TEXT("%s destroyed! Killer: %s"),
        *GetName(), IsValid(GetInstigator()) ? *GetInstigator()->GetName() : TEXT("none"));

    OnAircraftDeath.Broadcast(GetInstigator());
    Destroy();
}

UCannonWeapon* AAircraftPawnBase::GetCannon() const
{
    if (Weapons.IsValidIndex(0))
    {
        return Cast<UCannonWeapon>(Weapons[0]);
    }
    return nullptr;
}

TArray<UMissileLauncherWeapon*> AAircraftPawnBase::GetMissileLaunchers() const
{
    TArray<UMissileLauncherWeapon*> Result;
    for (UAircraftWeaponBase* W : Weapons)
    {
        if (UMissileLauncherWeapon* MLW = Cast<UMissileLauncherWeapon>(W))
        {
            Result.Add(MLW);
        }
    }
    return Result;
}

bool AAircraftPawnBase::FireCannon()
{
    UCannonWeapon* Cannon = GetCannon();
    if (!Cannon || !Cannon->CanFire()) return false;

    Cannon->Fire(State);
    return true;
}

bool AAircraftPawnBase::FireMissile(UMissileLauncherWeapon* Launcher)
{
    // If Launcher is null, use the active weapon
    if (!Launcher)
    {
        if (!Weapons.IsValidIndex(ActiveWeaponIndex)) return false;
        Launcher = Cast<UMissileLauncherWeapon>(Weapons[ActiveWeaponIndex]);
    }

    if (!Launcher || !Launcher->CanFire()) return false;

    Launcher->Fire(State);
    return true;
}

void AAircraftPawnBase::UpdateDerived(float DeltaTime)
{
    // Base class does nothing; derived classes override
}