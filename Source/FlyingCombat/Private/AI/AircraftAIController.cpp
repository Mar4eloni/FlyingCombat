// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "AI/AircraftAIController.h"
#include "Aircraft/AircraftPawnBase.h"
#include "Aircraft/AircraftFCS.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"

AAircraftAIController::AAircraftAIController()
{
	// Perception setup
	PerceptionComp = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 800000.f;               // 8 km detection range
	SightConfig->LoseSightRadius = 1000000.f;           // 10 km lose sight
	SightConfig->PeripheralVisionAngleDegrees = 90.f;       // Wide peripheral vision
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = false;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = false;

	PerceptionComp->ConfigureSense(*SightConfig);
	PerceptionComp->SetDominantSense(UAISense_Sight::StaticClass());
}

void AAircraftAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	AIPawn = Cast<AAircraftPawnBase>(InPawn);

	if (BehaviorTree)
	{
		RunBehaviorTree(BehaviorTree);
	}

	// Bind perception event
	if (PerceptionComp)
	{
		PerceptionComp->OnTargetPerceptionUpdated.AddDynamic(this, &AAircraftAIController::OnPerceptionUpdated);
	}
}

void AAircraftAIController::OnPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	if (!Actor || !GetBlackboardComponent()) return;

	if (Stimulus.WasSuccessfullySensed())
	{
		// Set as target in blackboard
		if (AAircraftPawnBase* TargetPawn = Cast<AAircraftPawnBase>(Actor))
		{
			GetBlackboardComponent()->SetValueAsObject(TEXT("Target"), Actor);
			GetBlackboardComponent()->SetValueAsVector(TEXT("TargetLocation"), Actor->GetActorLocation());
		}
	}
}

void AAircraftAIController::SteerToward(const FVector& Target, float DT)
{
	if (!AIPawn || !AIPawn->FCS) return;

	const FVector ToTarget = (Target - AIPawn->GetActorLocation()).GetSafeNormal();

	// Compute pitch and yaw errors relative to aircraft orientation
	const float PitchErr = FVector::DotProduct(ToTarget, AIPawn->GetActorUpVector());
	const float YawErr = FVector::DotProduct(ToTarget, AIPawn->GetActorRightVector());

	// Feed inputs to FCS (same path as player input)
	AIPawn->FCS->SetRawInputs(
		FMath::Clamp(PitchErr * 3.f, -1.f, 1.f),   // Pitch
		FMath::Clamp(YawErr * 1.5f, -1.f, 1.f),     // Roll toward target
		FMath::Clamp(YawErr * 2.f, -1.f, 1.f),       // Yaw toward target
		AIThrottle
	);
}

void AAircraftAIController::SetAIThrottle(float Value)
{
	AIThrottle = FMath::Clamp(Value, 0.f, 1.f);
}
