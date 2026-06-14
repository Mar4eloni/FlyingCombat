// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Aircraft/AircraftPawnBase.h"
#include "AircraftPawnAI.generated.h"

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
};