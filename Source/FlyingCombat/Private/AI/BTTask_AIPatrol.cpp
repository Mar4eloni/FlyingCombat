// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "AI/BTTask_AIPatrol.h"
#include "AI/AircraftAIController.h"
#include "Aircraft/AircraftPawn.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Kismet/GameplayStatics.h"

UBTTask_AIPatrol::UBTTask_AIPatrol()
{
	NodeName = TEXT("AI Patrol");
	bNotifyTick = true;
	bCreateNodeInstance = true;
}

EBTNodeResult::Type UBTTask_AIPatrol::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	return EBTNodeResult::InProgress;
}

void UBTTask_AIPatrol::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AAircraftAIController* AIC = Cast<AAircraftAIController>(OwnerComp.GetAIOwner());
	if (!AIC || !AIC->AIPawn) return;

	// Generate waypoints on first tick
	if (!bWaypointsGenerated)
	{
		GenerateWaypoints(AIC->AIPawn->GetActorLocation());
		bWaypointsGenerated = true;
	}

	// ── Check activation: is the player nearby? ──
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (PlayerPawn)
	{
		const float DistM = FVector::Dist(AIC->AIPawn->GetActorLocation(), PlayerPawn->GetActorLocation()) / 100.f;

		if (DistM < ActivationRangeM)
		{
			// Activate! Set target in blackboard and abort patrol
			UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
			if (BB)
			{
				BB->SetValueAsObject(TEXT("Target"), PlayerPawn);
				BB->SetValueAsBool(TEXT("bUnderAttack"), true);
			}
			FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
			return;
		}
	}

	// ── Fly toward current waypoint ──
	if (!Waypoints.IsValidIndex(CurrentWaypointIndex)) return;

	const FVector WP = Waypoints[CurrentWaypointIndex];
	const float DistToWP = FVector::Dist(AIC->AIPawn->GetActorLocation(), WP) / 100.f;

	if (DistToWP < WaypointReachDistM)
	{
		// Reached waypoint — advance to next
		CurrentWaypointIndex = (CurrentWaypointIndex + 1) % Waypoints.Num();
	}

	AIC->SteerToward(Waypoints[CurrentWaypointIndex], DeltaSeconds);
	AIC->SetAIThrottle(0.5f); // Cruise throttle during patrol
}

void UBTTask_AIPatrol::GenerateWaypoints(const FVector& Origin)
{
	Waypoints.Empty();
	const float RadiusCM = PatrolRadiusM * 100.f;
	const float AltCM = PatrolAltitudeM * 100.f;

	for (int32 i = 0; i < WaypointCount; ++i)
	{
		const float Angle = (2.f * PI * i) / WaypointCount;
		const float X = Origin.X + FMath::Cos(Angle) * RadiusCM;
		const float Y = Origin.Y + FMath::Sin(Angle) * RadiusCM;
		Waypoints.Add(FVector(X, Y, AltCM));
	}
}
