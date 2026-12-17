// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Aircraft/AircraftTypes.h"
#include "MissileLockSystem.generated.h"

class AAircraftPawnBase;
class UAircraftDataAsset;
class UCameraComponent;

/**
 * Missile Lock-On System (from Prototype Tasks spec).
 *
 * Scans for targets within a cone in front of the aircraft.
 * Lock-on speed depends on how close the target is to screen center.
 * Lock-on progress goes from 0.0 to 1.0 — at 1.0, missile can fire.
 *
 * Features:
 *   - Sticky lock with retain cone multiplier
 *   - Lose lock grace period
 *   - Forced target support
 *   - AI lock time override
 *   - Optional line-of-sight requirement
 *
 * Writes to FAircraftState: LockOnProgress, bTargetLocked, LockedTarget.
 */
UCLASS(ClassGroup = (Weapons), meta = (BlueprintSpawnableComponent))
class FLYINGCOMBAT_API UMissileLockSystem : public UActorComponent
{
	GENERATED_BODY()

public:
	UMissileLockSystem();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

	/** Initialize with camera component. Call from Blueprint BeginPlay or C++ BeginPlay. */
	void Initialize(UCameraComponent* InCamera);

	/** Manually cycle to next valid target in valid targets list */
	void CycleTarget();

	/** Get next pylon side and toggle it (true=left, false=right) */
	bool GetAndTogglePylonSide();

	/** Set a forced target — only this actor will be tracked while forced */
	void SetForcedTarget(AActor* Target);

	/** Clear the forced target, return to normal scanning */
	void ClearForcedTarget();

	/** Returns true if currently locked on a target */
	bool IsLocked() const;

	/** Returns the currently locked target (null unless locked) */
	AActor* GetLockedTarget() const;

	/** Returns the currently tracked/Scanning target (may not be locked yet) */
	AActor* GetTrackedTarget() const;

	/** Returns current lock progress (0.0 to 1.0) */
	float GetLockProgress() const;

	/** Set an override for AI lock time. If Sec > 0, AI lock time = Sec. */
	void SetAILockTimeOverride(float Sec);

	// ── Delegates ──
	UPROPERTY(BlueprintAssignable, Category = "LockOn|Events")
	FOnLockAcquired OnLockAcquired;

	UPROPERTY(BlueprintAssignable, Category = "LockOn|Events")
	FOnLockLost OnLockLost;

	UPROPERTY(BlueprintAssignable, Category = "LockOn|Events")
	FOnTargetChanged OnTargetChanged;

	// ── Read-only state ──
	/** Currently tracked target (read by HUD for reticle positioning) */
	UPROPERTY(BlueprintReadOnly, Category = "LockOn")
	TWeakObjectPtr<AActor> CurrentTarget;

	/** Lock-on progress 0-1 */
	UPROPERTY(BlueprintReadOnly, Category = "LockOn")
	float LockProgress = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "LockOn")
	bool bTargetLocked = false;

protected:
	/** Find the best target in the lock cone */
	AActor* FindBestTarget() const;

	/** Compute how fast lock-on progresses based on target's screen position */
	float ComputeLockSpeed(AActor* Target) const;

	/** All potential targets found in the last scan, sorted by angle off nose (closest first) */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> ValidTargets;

	/** Timer for periodic re-scanning */
	float ScanTimer = 0.f;

	/** Owner pawn reference (AAircraftPawnBase) */
	TWeakObjectPtr<AAircraftPawnBase> OwnerPawn;

	/** Camera component for screen projection (null on AI) */
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	/** Pylon toggle state (L/R alternating) */
	bool bNextPylonLeft = true;

	/** Forced target (if set, only this aircraft is tracked). Typed as AAircraftPawnBase so IsAlive() works. */
	TWeakObjectPtr<AAircraftPawnBase> ForcedTarget;

	/** Last valid target for grace period retention */
	TWeakObjectPtr<AActor> LastValidTarget;

	/** Grace period timer (frozen when a new candidate is found) */
	float LoseLockTimer = 0.f;

	/** Current index in ValidTargets for cycling */
	int32 CurrentTargetIndex = -1;

	// ── Configuration ──
	/** Seconds between target scans (lock progress itself updates every frame) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LockOn|Config")
	float ScanInterval = 0.2f;

	/** If true, perform LOS trace to verify line of sight to target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LockOn|Config")
	bool bRequireLineOfSight = false;

	/** Multiplier for the cone angle when retaining a lock on a previously acquired target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LockOn|Config")
	float RetainConeMultiplier = 1.5f;

	/** Time to wait after target becomes invalid before dropping the lock */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LockOn|Config")
	float LoseLockGraceSec = 0.5f;

	/** Multiplier for AI lock speed (applied when not locally controlled) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LockOn|Config")
	float AILockTimeMultiplier = 1.5f;

	/** AI lock time override (if > 0, used as fixed lock time) */
	float AILockTimeOverrideSec = 0.f;
};