// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Aircraft/AircraftTypes.h"
#include "MissileLockSystem.generated.h"

class AAircraftPawn;
class UAircraftDataAsset;
class UCameraComponent;

/**
 * Missile Lock-On System (from Prototype Tasks spec).
 *
 * Scans for targets within a cone in front of the aircraft.
 * Lock-on speed depends on how close the target is to screen center.
 * Lock-on progress goes from 0.0 to 1.0 — at 1.0, missile can fire.
 * 
 * Writes to FAircraftState: LockOnProgress, bTargetLocked, LockedTarget.
 *
 * Features from Prototype Tasks:
 *   - Lock-on range (static, not simulated)
 *   - Lock-on speed varies with screen-center proximity
 *   - Pylon alternating L/R (tracked here, used by missile fire code)
 */
UCLASS(ClassGroup = (Weapons), meta = (BlueprintSpawnableComponent))
class FLYINGCOMBAT_API UMissileLockSystem : public UActorComponent
{
	GENERATED_BODY()

public:
	UMissileLockSystem();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

	void Initialize(UCameraComponent* InCamera);

	/** Manually cycle to next valid target */
	void CycleTarget();

	/** Get next pylon side and toggle it (true=left, false=right) */
	bool GetAndTogglePylonSide();

	/** Currently tracked target (read by HUD for reticle positioning) */
	UPROPERTY(BlueprintReadOnly, Category = "LockOn")
	TWeakObjectPtr<AActor> CurrentTarget;

	/** Lock-on progress 0-1 */
	UPROPERTY(BlueprintReadOnly, Category = "LockOn")
	float LockProgress = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "LockOn")
	bool bLocked = false;

protected:
	/** Find the best target in the lock cone */
	AActor* FindBestTarget() const;

	/** Compute how fast lock-on progresses based on target's screen position */
	float ComputeLockSpeed(AActor* Target) const;

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	AAircraftPawn* OwnerPawn = nullptr;

	bool bNextPylonLeft = true; // Alternates L/R for missile launch

	/** All potential targets found in the last scan */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> ValidTargets;

	float ScanTimer = 0.f;
	float ScanInterval = 0.2f; // Re-scan every 200ms
};
