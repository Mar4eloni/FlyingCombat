// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Aircraft/AircraftPawnBase.h"
#include "AircraftPawnAI.generated.h"

class AAIPatrolArea;

UCLASS(Blueprintable)
class FLYINGCOMBAT_API AAircraftPawnAI : public AAircraftPawnBase
{
	GENERATED_BODY()

public:
	AAircraftPawnAI();

	virtual void BeginPlay() override;

	/** Cruise speed when first spawned (knots). AI controller can override. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Spawn")
	float SpawnCruiseSpeedKnots = 320.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Spawn")
	float SpawnThrottle = 0.75f;

	/** Patrol volume this AI patrols inside. If empty, it patrols around its spawn point. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "AI|Patrol")
	TObjectPtr<AAIPatrolArea> PatrolArea;

	/** World location recorded at BeginPlay (fallback patrol center). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "AI|Patrol")
	FVector SpawnLocation = FVector::ZeroVector;

	// ── Ground floor (land / sea) ──────────────────────────────────────────
	/** Every frame, after the flight model moves the plane, push it back above land/sea if it went below. Last-resort safety. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Terrain")
	bool bEnforceGroundFloor = true;

	/** Hard minimum height above land/sea that the clamp enforces (m). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Terrain", meta = (ClampMin = "5", UIMax = "500"))
	float HardFloorClearanceM = 60.f;

	/** Treat the sea surface as solid ground (water usually has no collision). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Terrain")
	bool bUseSeaLevelFloor = true;

	/** World height of the sea surface (m). Set this to your ocean/water plane height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Terrain", meta = (EditCondition = "bUseSeaLevelFloor"))
	float SeaLevelM = 0.f;

	/** Extra trace channel for terrain, used if the WorldStatic object trace finds nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Terrain")
	TEnumAsByte<ECollisionChannel> TerrainTraceChannel = ECC_Visibility;

	/**
	 * World Z (cm) of the land/sea surface under WorldLoc.
	 * Traces from 5 km above (so it still works if the plane is already underground), complex collision.
	 * bOutFromTerrain = true if real terrain was hit, false if the sea floor was used.
	 * Returns false only when nothing was found and the sea floor is disabled.
	 */
	bool ProbeFloorZ(const FVector& WorldLoc, float& OutFloorZ, bool& bOutFromTerrain) const;

	/** Draw a debug sphere + arrow each frame so you can always find the AI plane in PIE. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Debug")
	bool bShowDebugVisualization = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Debug",
			  meta = (EditCondition = "bShowDebugVisualization"))
	float DebugSphereRadius = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Debug",
			  meta = (EditCondition = "bShowDebugVisualization"))
	FColor DebugColor = FColor::Red;

	virtual void OnDestroyed_Aircraft() override;

protected:
	virtual void UpdateDerived(float DeltaTime) override;

private:
	void EnforceGroundFloor();
	bool bFloorClampActive = false;
};