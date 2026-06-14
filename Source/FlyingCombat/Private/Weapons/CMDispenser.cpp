// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/CMDispenser.h"
#include "Weapons/Countermeasure.h"

UCMDispenser::UCMDispenser()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCMDispenser::DispenseSalvo(int32 Count, float Interval)
{
	if (FlareStock <= 0 || !FlareClass) return;

	// Cooldown check
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastSalvoTime < SalvoCooldown) return;
	LastSalvoTime = Now;

	SalvoRemaining = FMath::Min(Count, FlareStock);

	GetWorld()->GetTimerManager().SetTimer(SalvoTimer,
		this, &UCMDispenser::DispenseOne, Interval, true);
}

void UCMDispenser::DispenseOne()
{
	if (SalvoRemaining <= 0 || FlareStock <= 0)
	{
		GetWorld()->GetTimerManager().ClearTimer(SalvoTimer);
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner) return;

	// Spawn behind and below the aircraft
	const FVector SpawnLoc = Owner->GetActorLocation()
		- Owner->GetActorForwardVector() * 200.f
		- Owner->GetActorUpVector() * 100.f;

	FActorSpawnParameters Params;
	Params.Owner = Owner;

	GetWorld()->SpawnActor<ACountermeasure>(FlareClass, SpawnLoc, FRotator::ZeroRotator, Params);

	FlareStock--;
	SalvoRemaining--;

	if (SalvoRemaining <= 0)
	{
		GetWorld()->GetTimerManager().ClearTimer(SalvoTimer);
	}
}
