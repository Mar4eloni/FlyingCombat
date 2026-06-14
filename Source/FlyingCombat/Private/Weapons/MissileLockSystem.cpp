// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/MissileLockSystem.h"
#include "Aircraft/AircraftPawn.h"
#include "Aircraft/AircraftDataAsset.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

UMissileLockSystem::UMissileLockSystem()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UMissileLockSystem::Initialize(UCameraComponent* InCamera)
{
	Camera = InCamera;
	OwnerPawn = Cast<AAircraftPawn>(GetOwner());
}

void UMissileLockSystem::TickComponent(float DT, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DT, TickType, Tick);

	if (!OwnerPawn || !OwnerPawn->AircraftData) return;
	const UAircraftDataAsset* Data = OwnerPawn->AircraftData;

	// ── Periodic target scan (not every frame — performance) ──
	ScanTimer += DT;
	if (ScanTimer >= ScanInterval)
	{
		ScanTimer = 0.f;

		// Find best target in lock cone
		AActor* BestTarget = FindBestTarget();

		if (BestTarget != CurrentTarget.Get())
		{
			// Target changed — reset lock progress
			CurrentTarget = BestTarget;
			LockProgress = 0.f;
			bLocked = false;
		}
	}

	// ── Progress lock-on toward current target ──
	if (CurrentTarget.IsValid())
	{
		// Check still in range
		const float DistM = FVector::Dist(OwnerPawn->GetActorLocation(), CurrentTarget->GetActorLocation()) / 100.f;
		if (DistM > Data->LockOnRangeM)
		{
			// Lost target — out of range
			CurrentTarget.Reset();
			LockProgress = 0.f;
			bLocked = false;
		}
		else if (!bLocked)
		{
			// Progress lock-on
			const float LockSpeed = ComputeLockSpeed(CurrentTarget.Get());
			LockProgress = FMath::Clamp(LockProgress + LockSpeed * DT, 0.f, 1.f);

			if (LockProgress >= 1.f)
			{
				bLocked = true;
			}
		}
	}
	else
	{
		// No target — decay lock progress
		LockProgress = FMath::FInterpTo(LockProgress, 0.f, DT, 5.f);
		bLocked = false;
	}

	// ── Write to shared state ──
	OwnerPawn->State.LockOnProgress = LockProgress;
	OwnerPawn->State.bTargetLocked = bLocked;
	OwnerPawn->State.LockedTarget = CurrentTarget;
}

AActor* UMissileLockSystem::FindBestTarget() const
{
	if (!OwnerPawn || !OwnerPawn->AircraftData) return nullptr;
	const UAircraftDataAsset* Data = OwnerPawn->AircraftData;

	const FVector MyLoc = OwnerPawn->GetActorLocation();
	const FVector MyFwd = OwnerPawn->GetActorForwardVector();
	const float ConeHalfAngleRad = FMath::DegreesToRadians(Data->LockOnConeAngle);
	const float MaxRangeCM = Data->LockOnRangeM * 100.f;

	AActor* BestTarget = nullptr;
	float BestDot = -1.f;

	// Scan all aircraft pawns in the world
	for (TActorIterator<AAircraftPawn> It(GetWorld()); It; ++It)
	{
		AAircraftPawn* Candidate = *It;
		if (Candidate == OwnerPawn) continue; // Skip self

		const FVector ToTarget = Candidate->GetActorLocation() - MyLoc;
		const float DistCM = ToTarget.Size();

		// Range check
		if (DistCM > MaxRangeCM || DistCM < 100.f) continue;

		// Cone check
		const float Dot = FVector::DotProduct(MyFwd, ToTarget.GetSafeNormal());
		const float AngleRad = FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f));
		if (AngleRad > ConeHalfAngleRad) continue;

		// Pick closest to center (highest dot product)
		if (Dot > BestDot)
		{
			BestDot = Dot;
			BestTarget = Candidate;
		}
	}

	return BestTarget;
}

float UMissileLockSystem::ComputeLockSpeed(AActor* Target) const
{
	if (!Target || !Camera || !OwnerPawn || !OwnerPawn->AircraftData) return 0.f;
	const UAircraftDataAsset* Data = OwnerPawn->AircraftData;

	// Project target to screen to find distance from screen center
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return 1.f / Data->LockOnTimeCenterSec; // Fallback for AI

	FVector2D ScreenPos;
	PC->ProjectWorldLocationToScreen(Target->GetActorLocation(), ScreenPos);

	// Get viewport size
	int32 VPX, VPY;
	PC->GetViewportSize(VPX, VPY);
	if (VPX <= 0 || VPY <= 0) return 1.f / Data->LockOnTimeCenterSec;

	// Normalized distance from screen center (0 = center, 1 = edge)
	const FVector2D Center(VPX * 0.5f, VPY * 0.5f);
	const float DistFromCenter = FVector2D::Distance(ScreenPos, Center);
	const float MaxDist = FMath::Min(VPX, VPY) * 0.5f;
	const float NormalizedDist = FMath::Clamp(DistFromCenter / MaxDist, 0.f, 1.f);

	// Lock speed: fast at center, slow at edge
	const float LockTimeSec = FMath::Lerp(Data->LockOnTimeCenterSec, Data->LockOnTimeEdgeSec, NormalizedDist);
	return 1.f / FMath::Max(LockTimeSec, 0.1f);
}

void UMissileLockSystem::CycleTarget()
{
	// TODO: Cycle through ValidTargets array
	// For demo, just clear lock to force re-scan
	CurrentTarget.Reset();
	LockProgress = 0.f;
	bLocked = false;
}

bool UMissileLockSystem::GetAndTogglePylonSide()
{
	bool Side = bNextPylonLeft;
	bNextPylonLeft = !bNextPylonLeft;
	return Side;
}
