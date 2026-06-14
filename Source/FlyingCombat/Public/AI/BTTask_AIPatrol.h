// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_AIPatrol.generated.h"

/**
 * AI Patrol state (from Prototype Tasks spec).
 * 
 * When player is far away or hasn't attacked, AI flies a set pattern.
 * Generates a random waypoint loop at spawn and flies between them.
 * Transitions to active (pursuit) when:
 *   - Player enters proximity range
 *   - Player fires a weapon at the AI
 */
UCLASS()
class FLYINGCOMBAT_API UBTTask_AIPatrol : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_AIPatrol();
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	/** Radius of patrol circle in meters */
	UPROPERTY(EditAnywhere, Category = "Patrol")
	float PatrolRadiusM = 3000.f;

	/** Altitude to patrol at in meters */
	UPROPERTY(EditAnywhere, Category = "Patrol")
	float PatrolAltitudeM = 2000.f;

	/** Number of waypoints in patrol loop */
	UPROPERTY(EditAnywhere, Category = "Patrol")
	int32 WaypointCount = 4;

	/** Distance threshold to consider a waypoint reached */
	UPROPERTY(EditAnywhere, Category = "Patrol")
	float WaypointReachDistM = 500.f;

	/** Distance in meters at which AI activates and leaves patrol */
	UPROPERTY(EditAnywhere, Category = "Patrol")
	float ActivationRangeM = 4000.f;

protected:
	TArray<FVector> Waypoints;
	int32 CurrentWaypointIndex = 0;
	bool bWaypointsGenerated = false;

	void GenerateWaypoints(const FVector& Origin);
};
