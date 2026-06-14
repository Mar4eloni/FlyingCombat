// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_EvasiveManeuver.generated.h"

/**
 * Evasive maneuver BT task.
 * When under missile attack: turn perpendicular to inbound missile (beam defense),
 * dispense flares, hold for duration, then return to normal behavior.
 * Makes AI feel like real pilots using actual defense techniques.
 */
UCLASS()
class FLYINGCOMBAT_API UBTTask_EvasiveManeuver : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_EvasiveManeuver();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	/** How long to hold the evasive turn in seconds */
	UPROPERTY(EditAnywhere, Category = "Evasion")
	float ManeuverDuration = 2.f;

	/** Number of flares to deploy */
	UPROPERTY(EditAnywhere, Category = "Evasion")
	int32 FlareCount = 4;
};
