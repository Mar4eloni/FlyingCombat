// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_PursuitSteering.generated.h"

/**
 * V3 CHANGES (from Prototype Tasks spec):
 *   - AI speed management: reduces throttle when speed is low, stops maneuvering to regain speed
 *   - AI throttle based on distance AND current speed
 *   - AI respects maximum turn rate (can't turn faster than DataAsset allows)
 *   - AI lock-on timer before firing missiles
 */
UCLASS()
class FLYINGCOMBAT_API UBTTask_PursuitSteering : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_PursuitSteering();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Pursuit")
	float FireConeAngle = 15.f;

	UPROPERTY(EditAnywhere, Category = "Pursuit")
	float CannonRangeM = 800.f;

	UPROPERTY(EditAnywhere, Category = "Pursuit")
	float MissileRangeM = 3000.f;

	/** V3: Speed fraction below which AI stops maneuvering to regain energy */
	UPROPERTY(EditAnywhere, Category = "Pursuit|SpeedMgmt")
	float MinCombatSpeedFraction = 0.25f;

	/** V3: Seconds AI must maintain lock before firing missile */
	UPROPERTY(EditAnywhere, Category = "Pursuit|LockOn")
	float AILockOnTimeSec = 2.0f;

protected:
	float AILockTimer = 0.f;
	bool bAIHasLock = false;
};
