// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GenericTeamAgentInterface.h"
#include "Aircraft/AircraftTypes.h"
#include "AircraftPawnBase.generated.h" // MUST stay the last include

class UAircraftFlightModel;
class UAircraftFCS;
class UMissileLockSystem;
class UAircraftWeaponBase;
class UCannonWeapon;
class UMissileLauncherWeapon;
class UCMDispenser;
class UAircraftDataAsset;
class USceneComponent;
class UStaticMeshComponent;

UCLASS(Abstract, Blueprintable)
class FLYINGCOMBAT_API AAircraftPawnBase : public APawn, public IGenericTeamAgentInterface
{
    GENERATED_BODY()

public:
    AAircraftPawnBase();

    virtual void Tick(float DeltaTime) override;
    virtual void BeginPlay() override;

    // ── IGenericTeamAgentInterface ──
    virtual FGenericTeamId GetGenericTeamId() const override;

    // ── Team / damage ──
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aircraft|Team")
    uint8 TeamId = 0;

    /** True if Other is an aircraft with a different TeamId. */
    bool IsHostileTo(const AActor* Other) const;

    bool IsAlive() const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aircraft|Health")
    bool bInvulnerable = false;

    UPROPERTY(BlueprintReadOnly, Category = "Aircraft|Health")
    bool bIsDead = false;

    // ── Events (delegate types declared in AircraftTypes.h) ──
    UPROPERTY(BlueprintAssignable, Category = "Aircraft|Events")
    FOnAircraftDamaged OnDamaged;

    UPROPERTY(BlueprintAssignable, Category = "Aircraft|Events")
    FOnAircraftDeath OnAircraftDeath;

    // ── Weapon helpers ──
    UCannonWeapon* GetCannon() const;
    TArray<UMissileLauncherWeapon*> GetMissileLaunchers() const;
    bool FireCannon();
    bool FireMissile(UMissileLauncherWeapon* Launcher = nullptr);

    // ── Missile warning ──
    UPROPERTY(BlueprintReadOnly, Category = "Aircraft|Weapons")
    int32 IncomingMissileCount = 0;

    void RegisterIncomingMissile(AActor* Missile);
    void UnregisterIncomingMissile(AActor* Missile);
    int32 GetIncomingMissileCount() const { return IncomingMissileCount; }

    // ---- Shared components ----
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Aircraft|Components")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Aircraft|Components")
    TObjectPtr<UStaticMeshComponent> AircraftMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Aircraft|Components")
    TObjectPtr<UAircraftFCS> FCS;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Aircraft|Components")
    TObjectPtr<UAircraftFlightModel> FlightModel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Aircraft|Components")
    TObjectPtr<UMissileLockSystem> MissileLockSystem;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Aircraft|Components")
    TObjectPtr<UCMDispenser> CMDispenser;

    // ---- Shared data ----
    /** Aircraft tuning/stats. Assign DA_F15, DA_MiG29, etc. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aircraft|Data")
    TObjectPtr<UAircraftDataAsset> AircraftData;

    // ---- Shared state ----
    UPROPERTY(BlueprintReadWrite, Category = "Aircraft|State")
    FAircraftState State;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aircraft|Health")
    float MaxHP = 100.f;

    // ---- Weapons (shared - AI shoots missiles too) ----
    UPROPERTY(BlueprintReadOnly, Transient, Category = "Aircraft|Weapons")
    TArray<TObjectPtr<UAircraftWeaponBase>> Weapons;

    UPROPERTY(BlueprintReadOnly, Category = "Aircraft|Weapons")
    int32 ActiveWeaponIndex = 0;

    /** Fires the currently selected weapon if it can fire. Returns true if a shot was fired. */
    UFUNCTION(BlueprintCallable, Category = "Aircraft|Weapons")
    bool FireActiveWeapon();

    // ---- Public API ----
    UFUNCTION(BlueprintCallable, Category = "Aircraft")
    virtual void ApplyDamage(float Amount, AActor* DamageInstigator);

    UFUNCTION(BlueprintCallable, Category = "Aircraft")
    virtual void OnDestroyed_Aircraft();

    /** Bootstrap initial flight state — call from controller OnPossess for AI, or from BeginPlay for player. */
    UFUNCTION(BlueprintCallable, Category = "Aircraft")
    virtual void InitializeFlight(float InitialThrottle, float InitialSpeedKnots);

protected:
    /** Hook for derived classes to add extra tick work (camera, HUD, debug viz). */
    virtual void UpdateDerived(float DeltaTime); // base declaration: no 'override' here

    // ── Missile warning tracking ──
    TArray<TWeakObjectPtr<AActor>> IncomingMissiles;
};