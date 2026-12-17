// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/MissileLockSystem.h"
#include "Aircraft/AircraftPawnBase.h"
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
	// Resolve owner as AAircraftPawnBase (not AAircraftPawn)
	OwnerPawn = Cast<AAircraftPawnBase>(GetOwner());
}

void UMissileLockSystem::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);

	// Resolve owner lazily in case Initialize() was never called
	if (!OwnerPawn.IsValid())
	{
		OwnerPawn = Cast<AAircraftPawnBase>(GetOwner());
	}
	if (!OwnerPawn.IsValid() || !OwnerPawn->AircraftData) return;
	const UAircraftDataAsset* Data = OwnerPawn->AircraftData;
	if (!Data) return;

	const float ConeHalfAngleRad = FMath::DegreesToRadians(Data->LockOnConeAngle);
	const float RetainConeHalfAngleRad = ConeHalfAngleRad * RetainConeMultiplier;
	const float MaxRangeCM = Data->LockOnRangeM * 100.f;

	// ── Periodic target scan ──
	ScanTimer += DeltaTime;
	if (ScanTimer >= ScanInterval)
	{
		ScanTimer = 0.f;

		// Clear valid targets and re-scan
		ValidTargets.Empty();

		if (!ForcedTarget.IsValid())
		{
			// Scan all aircraft pawn bases in the world
			for (TActorIterator<AAircraftPawnBase> It(GetWorld()); It; ++It)
			{
				AAircraftPawnBase* Candidate = *It;
				if (Candidate == OwnerPawn.Get()) continue; // Skip self
				if (!Candidate->IsAlive()) continue;        // Skip dead
				if (!OwnerPawn->IsHostileTo(Candidate)) continue; // Not hostile

				const FVector ToTarget = Candidate->GetActorLocation() - OwnerPawn->GetActorLocation();
				const float DistCM = ToTarget.Size();

				// Range check
				if (DistCM > MaxRangeCM || DistCM < 100.f) continue;

				// Cone check (use half-angle)
				const FVector MyFwd = OwnerPawn->GetActorForwardVector();
				const float Dot = FVector::DotProduct(MyFwd, ToTarget.GetSafeNormal());
				const float AngleRad = FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f));
				if (AngleRad > ConeHalfAngleRad) continue;

				// Optional LOS trace
				if (bRequireLineOfSight)
				{
					FHitResult Hit;
					FCollisionQueryParams QueryParams;
					QueryParams.AddIgnoredActor(GetOwner());
					const bool bHit = GetWorld()->LineTraceSingleByChannel(
						Hit, OwnerPawn->GetActorLocation(), Candidate->GetActorLocation(),
						ECollisionChannel::ECC_Visibility, QueryParams);
					if (bHit && Hit.GetActor() != Candidate) continue; // No LOS
				}

				ValidTargets.Add(Candidate);
			}

			// Sort by angle off nose (closest first = highest dot = lowest angle)
			const FVector SortLoc = OwnerPawn->GetActorLocation();
			const FVector SortFwd = OwnerPawn->GetActorForwardVector();
			ValidTargets.Sort([SortLoc, SortFwd](const TWeakObjectPtr<AActor>& A, const TWeakObjectPtr<AActor>& B)
			{
				if (!A.IsValid() || !B.IsValid()) return A.IsValid();
				const float DotA = FVector::DotProduct(SortFwd, (A->GetActorLocation() - SortLoc).GetSafeNormal());
				const float DotB = FVector::DotProduct(SortFwd, (B->GetActorLocation() - SortLoc).GetSafeNormal());
				return DotA > DotB; // Higher dot = smaller angle = better
			});
		}
		else
		{
			// Forced target: check if it's still valid
			if (ForcedTarget.IsValid() && ForcedTarget->IsAlive() && OwnerPawn->IsHostileTo(ForcedTarget.Get()))
			{
				const FVector ToTarget = ForcedTarget->GetActorLocation() - OwnerPawn->GetActorLocation();
				const float DistCM = ToTarget.Size();
				if (DistCM <= MaxRangeCM && DistCM >= 100.f)
				{
					const FVector MyFwd = OwnerPawn->GetActorForwardVector();
					const float Dot = FVector::DotProduct(MyFwd, ToTarget.GetSafeNormal());
					const float AngleRad = FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f));
					if (AngleRad <= RetainConeHalfAngleRad)
					{
						ValidTargets.AddUnique(TWeakObjectPtr<AActor>(ForcedTarget.Get()));
					}
				}
			}
		}

		// Sticky: never reassign CurrentTarget here, only refresh its index in the re-sorted list.
		// (-1 if it left the list; the grace-period logic below decides whether to drop it.)
		CurrentTargetIndex = CurrentTarget.IsValid() ? ValidTargets.IndexOfByKey(CurrentTarget) : -1;
	}

	// ── Sticky lock logic ──
	bool bTargetInCone = false;
	if (CurrentTarget.IsValid())
	{
		// Check if current target is still in range and cone
		const FVector ToTarget = CurrentTarget->GetActorLocation() - OwnerPawn->GetActorLocation();
		const float DistM = ToTarget.Size() / 100.f;
		bTargetInCone = (DistM <= Data->LockOnRangeM);

		if (bTargetInCone)
		{
			const FVector MyFwd = OwnerPawn->GetActorForwardVector();
			const float Dot = FVector::DotProduct(MyFwd, ToTarget.GetSafeNormal());
			const float AngleRad = FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f));
			const float RetainConeDeg = FMath::RadiansToDegrees(RetainConeHalfAngleRad);
			bTargetInCone = (AngleRad <= FMath::DegreesToRadians(RetainConeDeg));
		}
	}

	if (bTargetInCone)
	{
		// Reset grace timer — target is still in retain cone
		LoseLockTimer = 0.f;
		LastValidTarget = CurrentTarget;
	}
	else
	{
		// Target left the retain cone — start grace period
		if (CurrentTarget.IsValid())
		{
			LoseLockTimer += DeltaTime;
		}

		// Drop immediately if the target died/was destroyed, otherwise after the grace period
		if (!CurrentTarget.IsValid() || LoseLockTimer >= LoseLockGraceSec)
		{
			// Drop lock
			if (bTargetLocked)
			{
				OnLockLost.Broadcast(CurrentTarget.Get(), LockProgress);
			}
			CurrentTarget.Reset();
			LockProgress = 0.f;
			bTargetLocked = false;
			LastValidTarget.Reset();
			CurrentTargetIndex = -1;
			LoseLockTimer = 0.f;
		}
	}

	// ── Auto-pick smallest-angle target if no current target ──
	if (!CurrentTarget.IsValid() && ValidTargets.Num() > 0)
	{
		CurrentTargetIndex = 0;
		CurrentTarget = ValidTargets[0];
		LoseLockTimer = 0.f;
		LockProgress = 0.f;
		bTargetLocked = false;
		OnTargetChanged.Broadcast(CurrentTarget.Get());
	}

	// ── Progress lock-on toward current target (paused while in the grace period) ──
	if (CurrentTarget.IsValid() && !bTargetLocked && LoseLockTimer <= 0.f)
	{
		const float LockSpeed = ComputeLockSpeed(CurrentTarget.Get());
		LockProgress = FMath::Clamp(LockProgress + LockSpeed * DeltaTime, 0.f, 1.f);

		if (LockProgress >= 1.f)
		{
			bTargetLocked = true;
			OnLockAcquired.Broadcast(CurrentTarget.Get());
		}
	}

	// ── Write to shared state ──
	OwnerPawn->State.LockOnProgress = LockProgress;
	OwnerPawn->State.bTargetLocked = bTargetLocked;
	OwnerPawn->State.LockedTarget = CurrentTarget;
}

AActor* UMissileLockSystem::FindBestTarget() const
{
	// Legacy method — not used in the new system, but kept for compatibility.
	// The new system uses ValidTargets populated in TickComponent.
	return CurrentTarget.IsValid() ? CurrentTarget.Get() : nullptr;
}

float UMissileLockSystem::ComputeLockSpeed(AActor* Target) const
{
	if (!Target || !OwnerPawn.IsValid() || !OwnerPawn->AircraftData) return 0.f;
	const UAircraftDataAsset* Data = OwnerPawn->AircraftData;

	// Check if locally controlled (player) and camera is valid
	if (OwnerPawn->IsLocallyControlled() && Camera)
	{
		APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController());
		if (!PC) return 1.f / Data->LockOnTimeCenterSec;

		FVector2D ScreenPos;
		PC->ProjectWorldLocationToScreen(Target->GetActorLocation(), ScreenPos);

		int32 VPX, VPY;
		PC->GetViewportSize(VPX, VPY);
		if (VPX <= 0 || VPY <= 0) return 1.f / Data->LockOnTimeCenterSec;

		const FVector2D Center(VPX * 0.5f, VPY * 0.5f);
		const float DistFromCenter = FVector2D::Distance(ScreenPos, Center);
		const float MaxDist = FMath::Min(VPX, VPY) * 0.5f;
		const float NormalizedDist = FMath::Clamp(DistFromCenter / MaxDist, 0.f, 1.f);

		const float LockTimeSec = FMath::Lerp(Data->LockOnTimeCenterSec, Data->LockOnTimeEdgeSec, NormalizedDist);
		return 1.f / FMath::Max(LockTimeSec, 0.1f);
	}
	else
	{
		// AI lock speed: lerp between center and edge times by angle/cone
		const FVector ToTarget = Target->GetActorLocation() - OwnerPawn->GetActorLocation();
		const FVector MyFwd = OwnerPawn->GetActorForwardVector();
		const float Dot = FVector::DotProduct(MyFwd, ToTarget.GetSafeNormal());
		const float AngleRad = FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f));
		const float ConeHalfAngleRad = FMath::DegreesToRadians(OwnerPawn->AircraftData->LockOnConeAngle);
		const float NormalizedAngle = (ConeHalfAngleRad > 0.f) ? (AngleRad / ConeHalfAngleRad) : 0.f;

		float LockTimeSec = FMath::Lerp(Data->LockOnTimeCenterSec, Data->LockOnTimeEdgeSec, NormalizedAngle);
		LockTimeSec *= AILockTimeMultiplier;

		// Apply override if set
		if (AILockTimeOverrideSec > 0.f)
		{
			LockTimeSec = AILockTimeOverrideSec;
		}

		return 1.f / FMath::Max(LockTimeSec, 0.1f);
	}
}

void UMissileLockSystem::CycleTarget()
{
	if (ValidTargets.Num() <= 1) return;

	// Move to next target (wrap around)
	CurrentTargetIndex = (CurrentTargetIndex + 1) % ValidTargets.Num();
	CurrentTarget = ValidTargets[CurrentTargetIndex];

	// Reset lock progress
	LockProgress = 0.f;
	bTargetLocked = false;
	LoseLockTimer = 0.f;

	// Broadcast target changed
	OnTargetChanged.Broadcast(CurrentTarget.Get());
}

bool UMissileLockSystem::GetAndTogglePylonSide()
{
	bool Side = bNextPylonLeft;
	bNextPylonLeft = !bNextPylonLeft;
	return Side;
}

void UMissileLockSystem::SetForcedTarget(AActor* Target)
{
	AAircraftPawnBase* NewForced = Cast<AAircraftPawnBase>(Target);
	if (ForcedTarget.Get() == NewForced) return; // Same target: keep lock progress

	ForcedTarget = NewForced;
	LastValidTarget = Target;
	LoseLockTimer = 0.f;
	CurrentTargetIndex = -1;

	// Switching targets: drop the old track so the next scan picks up the forced one
	if (CurrentTarget.Get() != Target)
	{
		if (bTargetLocked)
		{
			OnLockLost.Broadcast(CurrentTarget.Get(), LockProgress);
		}
		CurrentTarget.Reset();
		LockProgress = 0.f;
		bTargetLocked = false;
	}
}

void UMissileLockSystem::ClearForcedTarget()
{
	ForcedTarget.Reset();
	CurrentTargetIndex = -1;
}

bool UMissileLockSystem::IsLocked() const
{
	return bTargetLocked;
}

AActor* UMissileLockSystem::GetLockedTarget() const
{
	return bTargetLocked ? CurrentTarget.Get() : nullptr;
}

AActor* UMissileLockSystem::GetTrackedTarget() const
{
	return CurrentTarget.IsValid() ? CurrentTarget.Get() : nullptr;
}

float UMissileLockSystem::GetLockProgress() const
{
	return LockProgress;
}

void UMissileLockSystem::SetAILockTimeOverride(float Sec)
{
	AILockTimeOverrideSec = Sec;
}