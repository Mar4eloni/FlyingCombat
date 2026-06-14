// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "AircraftAIController.generated.h"

class AAircraftPawnBase;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UBehaviorTree;

/**
 * AI Controller for enemy aircraft.
 * Uses AIPerception (sight) to detect targets.
 * Runs a Behavior Tree (BT_AircraftAI) for state-based decision making.
 * SteerToward() feeds computed input into the pawn's FCS.
 */
UCLASS()
class FLYINGCOMBAT_API AAircraftAIController : public AAIController
{
	GENERATED_BODY()

public:
	AAircraftAIController();

	virtual void OnPossess(APawn* InPawn) override;

	/** Steer the AI pawn toward a world position */
	void SteerToward(const FVector& Target, float DT);

	/** Set the AI throttle level */
	void SetAIThrottle(float Value);

	UPROPERTY(EditAnywhere, Category = "AI")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	UPROPERTY(EditAnywhere, Category = "AI")
	float AIThrottle = 0.6f;

	UPROPERTY()
	TObjectPtr<AAircraftPawnBase> AIPawn;

protected:
	UPROPERTY(VisibleAnywhere, Category = "AI")
	TObjectPtr<UAIPerceptionComponent> PerceptionComp;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	UFUNCTION()
	void OnPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);
};
