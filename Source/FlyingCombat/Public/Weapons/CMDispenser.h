// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CMDispenser.generated.h"

class ACountermeasure;

/**
 * Dispenses flare/chaff salvos from the aircraft.
 * Limited stock (no reload) for tension. Cooldown between salvos.
 */
UCLASS(ClassGroup = (Weapons), meta = (BlueprintSpawnableComponent))
class FLYINGCOMBAT_API UCMDispenser : public UActorComponent
{
	GENERATED_BODY()

public:
	UCMDispenser();

	void DispenseSalvo(int32 Count, float Interval);

	UPROPERTY(EditAnywhere, Category = "CM")
	TSubclassOf<ACountermeasure> FlareClass;

	UPROPERTY(EditAnywhere, Category = "CM")
	int32 FlareStock = 20;

	UPROPERTY(EditAnywhere, Category = "CM")
	float SalvoCooldown = 2.f;

protected:
	void DispenseOne();

	FTimerHandle SalvoTimer;
	int32 SalvoRemaining = 0;
	float LastSalvoTime = -999.f;
};
