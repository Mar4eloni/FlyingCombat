// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Aircraft/AircraftTypes.h"
#include "Countermeasure.generated.h"

/**
 * Spawned flare or chaff actor.
 * Effectiveness decays over time. Missiles check IsEffective() to decide if they're fooled.
 */
UCLASS()
class FLYINGCOMBAT_API ACountermeasure : public AActor
{
	GENERATED_BODY()

public:
	ACountermeasure();

	/** Check if this CM can fool a missile of the given seeker type */
	bool IsEffective(ECountermeasureType InSeekerType) const;

	UPROPERTY(EditAnywhere, Category = "CM")
	ECountermeasureType CMType = ECountermeasureType::Flare;

	UPROPERTY(EditAnywhere, Category = "CM")
	float EffectDuration = 4.f;

	UPROPERTY(EditAnywhere, Category = "CM")
	float BaseEffectiveness = 0.75f;

protected:
	virtual void BeginPlay() override;
	float SpawnTime = 0.f;
};
