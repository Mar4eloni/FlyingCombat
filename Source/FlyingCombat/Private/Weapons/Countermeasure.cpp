// Copyright (c) 2026 Marko Spasenoski. All Rights Reserved.

#include "Weapons/Countermeasure.h"

ACountermeasure::ACountermeasure()
{
	PrimaryActorTick.bCanEverTick = false;
	InitialLifeSpan = 5.f; // Auto-destroy after 5 seconds
}

void ACountermeasure::BeginPlay()
{
	Super::BeginPlay();
	SpawnTime = GetWorld()->GetTimeSeconds();
}

bool ACountermeasure::IsEffective(ECountermeasureType InSeekerType) const
{
	// Wrong type → no effect
	if (CMType != InSeekerType) return false;

	// Effectiveness decays over time
	const float Age = GetWorld()->GetTimeSeconds() - SpawnTime;
	const float Eff = FMath::Clamp(1.f - Age / EffectDuration, 0.f, 1.f);

	return FMath::FRand() < Eff * BaseEffectiveness;
}
