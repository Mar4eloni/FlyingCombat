// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "AI/BTTask_PursuitSteering.h"
#include "AI/AircraftAIController.h"
#include "Aircraft/AircraftPawn.h"
#include "Aircraft/AircraftFlightModel.h"
#include "Aircraft/AircraftDataAsset.h"
#include "Aircraft/AircraftFCS.h"
#include "BehaviorTree/BlackboardComponent.h"

UBTTask_PursuitSteering::UBTTask_PursuitSteering()
{
	NodeName = TEXT("Pursuit Steering V3");
	bNotifyTick = true;
	bCreateNodeInstance = true;
}

EBTNodeResult::Type UBTTask_PursuitSteering::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AILockTimer = 0.f;
	bAIHasLock = false;
	return EBTNodeResult::InProgress;
}

void UBTTask_PursuitSteering::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AAircraftAIController* AIC = Cast<AAircraftAIController>(OwnerComp.GetAIOwner());
	if (!AIC || !AIC->AIPawn) return;

	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!BB) return;

	AActor* TargetActor = Cast<AActor>(BB->GetValueAsObject(TEXT("Target")));
	if (!TargetActor)
	{
		AIC->SetAIThrottle(0.5f);
		return;
	}

	const FVector MyLoc = AIC->AIPawn->GetActorLocation();
	const FVector TargetLoc = TargetActor->GetActorLocation();
	const float DistM = FVector::Dist(MyLoc, TargetLoc) / 100.f;

	const UAircraftDataAsset* Data = AIC->AIPawn->AircraftData;
	const float CurrentSpeed = AIC->AIPawn->FlightModel ? AIC->AIPawn->FlightModel->CurrentSpeedKnots : 400.f;
	const float MaxSpeed = Data ? Data->MaxSpeedKnots : 1200.f;
	const float SpeedFrac = CurrentSpeed / FMath::Max(MaxSpeed, 1.f);

	// ══════════════════════════════════════════════════════════
	// V3: AI SPEED MANAGEMENT (from Prototype Tasks spec)
	// "AI will lose speed as it turns, if speed is too low AI will
	//  stop maneuvering to regain speed"
	// ══════════════════════════════════════════════════════════
	const bool bSpeedTooLow = SpeedFrac < MinCombatSpeedFraction;

	if (bSpeedTooLow)
	{
		// ── ENERGY RECOVERY: fly straight, build speed ──
		// Don't steer toward target — just fly forward and accelerate
		AIC->SetAIThrottle(0.9f);
		// Minimal steering input (let velocity straightening handle alignment)
		AIC->AIPawn->FCS->SetRawInputs(0.f, 0.f, 0.f, 0.9f);
		return;
	}

	// ── Lead prediction (unchanged from V2) ──
	const float MySpeedMS = CurrentSpeed * 0.5144f;
	const float ToF = DistM / FMath::Max(MySpeedMS, 10.f);

	FVector PredictedPos = TargetLoc;
	if (const AAircraftPawn* TargetPawn = Cast<AAircraftPawn>(TargetActor))
	{
		const float TargetSpeedCM = TargetPawn->State.AirspeedKnots * 51.44f;
		PredictedPos += TargetActor->GetActorForwardVector() * TargetSpeedCM * ToF;
	}

	AIC->SteerToward(PredictedPos, DeltaSeconds);

	// AI throttle management — cap below afterburner unless we genuinely need to catch up
	const float AfterburnerThreshold = Data ? Data->AfterburnerThrottleZone : 0.8f;
	const float NormalMaxThrottle = AfterburnerThreshold - 0.05f; // Stay below AB to save energy

	// Compare our speed to target's speed
	float TargetSpeedKnots = 350.f; // default if cast fails
	if (const AAircraftPawnBase* TargetPawn = Cast<AAircraftPawnBase>(TargetActor))
	{
		TargetSpeedKnots = TargetPawn->State.AirspeedKnots;
	}

	const float SpeedAdvantage = CurrentSpeed - TargetSpeedKnots; // positive = we're faster

	float ThrottleTarget;
	if (DistM < 500.f)
	{
		// Too close — back off significantly so we don't overshoot
		ThrottleTarget = 0.4f;
	}
	else if (DistM < 1500.f)
	{
		// Combat range — match target's speed roughly
		if (SpeedAdvantage > 100.f)
		{
			ThrottleTarget = 0.5f; // We're faster, throttle down
		}
		else
		{
			ThrottleTarget = NormalMaxThrottle; // Match pace
		}
	}
	else
	{
		// Far away — can use afterburner to close the gap, but only if target is faster
		if (SpeedAdvantage < 0.f)
		{
			ThrottleTarget = 0.95f; // Use AB to catch up
		}
		else
		{
			ThrottleTarget = NormalMaxThrottle; // Cruise to close distance
		}
	}

	// Energy recovery override — if too slow, prioritize speed
	if (SpeedFrac < 0.4f)
	{
		ThrottleTarget = FMath::Max(ThrottleTarget, 0.8f);
	}

	AIC->SetAIThrottle(ThrottleTarget);

	// ── Fire check ──
	const FVector ToTarget = (TargetLoc - MyLoc).GetSafeNormal();
	const float DotFwd = FVector::DotProduct(AIC->AIPawn->GetActorForwardVector(), ToTarget);
	const float AngleDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(DotFwd, -1.f, 1.f)));

	// V3: AI lock-on timer (from Prototype Tasks: "AI will have a lock on timer")
	if (AngleDeg < FireConeAngle && DistM < MissileRangeM)
	{
		AILockTimer += DeltaSeconds;
		if (AILockTimer >= AILockOnTimeSec)
		{
			bAIHasLock = true;
		}
	}
	else
	{
		AILockTimer = FMath::Max(0.f, AILockTimer - DeltaSeconds * 0.5f); // Slow decay
		bAIHasLock = false;
	}

	// Cannon: fire when close and in cone
	if (AngleDeg < FireConeAngle && DistM < CannonRangeM)
	{
		AIC->AIPawn->FireActiveWeapon();
	}

	// Missile: fire when locked (from Prototype Tasks: "AI can only use standard missiles")
	// TODO: Fire missile when bAIHasLock is true

	BB->SetValueAsVector(TEXT("TargetLocation"), TargetLoc);
}
