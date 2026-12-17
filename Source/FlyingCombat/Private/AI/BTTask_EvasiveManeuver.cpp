// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "AI/BTTask_EvasiveManeuver.h"
#include "AI/AircraftAIController.h"
#include "Aircraft/AircraftPawnBase.h"
#include "Weapons/CMDispenser.h"
#include "BehaviorTree/BlackboardComponent.h"

UBTTask_EvasiveManeuver::UBTTask_EvasiveManeuver()
{
	NodeName = TEXT("Evasive Maneuver");
	bCreateNodeInstance = true;
}

EBTNodeResult::Type UBTTask_EvasiveManeuver::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAircraftAIController* AIC = Cast<AAircraftAIController>(OwnerComp.GetAIOwner());
	if (!AIC || !AIC->AIPawn) return EBTNodeResult::Failed;

	AAircraftPawnBase* Pawn = AIC->AIPawn;

	// Determine evasion direction: turn perpendicular to inbound threat
	// For simplicity, pick left or right based on which side the threat is on
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	FVector ThreatDir = FVector::ForwardVector;

	if (BB)
	{
		const FVector ThreatLoc = BB->GetValueAsVector(TEXT("TargetLocation"));
		ThreatDir = (ThreatLoc - Pawn->GetActorLocation()).GetSafeNormal();
	}

	// Choose beam direction (perpendicular to threat)
	const FVector Right = Pawn->GetActorRightVector();
	const float TurnDir = FVector::DotProduct(ThreatDir, Right) > 0.f ? 1.f : -1.f;

	// Steer perpendicular to missile (beam defense)
	const FVector EvadeTarget = Pawn->GetActorLocation() + Right * TurnDir * 50000.f;
	AIC->SteerToward(EvadeTarget, 0.016f);

	// Full throttle during evasion
	AIC->SetAIThrottle(0.9f);

	// Deploy flares (rate-limited: this one-shot task re-runs every BT pass)
	if (Pawn->CMDispenser && AIC->TryConsumeCountermeasureWindow(1.0f))
	{
		Pawn->CMDispenser->DispenseSalvo(FlareCount, 0.1f);
	}

	// Interim until PART C: lets guns/damage evades cool down so the AI fights back
	AIC->NotifyEvadeFinished();

	// This is a one-shot task — the BT Selector handles re-evaluation
	// In a more advanced implementation, you'd use TickTask with a timer
	return EBTNodeResult::Succeeded;
}