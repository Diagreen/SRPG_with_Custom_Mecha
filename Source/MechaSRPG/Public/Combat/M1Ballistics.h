#pragma once

#include "CoreMinimal.h"

namespace M1Ballistics
{
	inline bool IsWithinRange(const FVector& Offset, double RangeCm)
	{
		return RangeCm > 0.0 && Offset.SizeSquared() <= FMath::Square(RangeCm);
	}

	inline bool AllowsDirectElevation(const FVector& Offset, double MaxElevationDegrees)
	{
		const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Offset.Z, Offset.Size2D()));
		return Pitch <= MaxElevationDegrees;
	}

	inline FVector SampleArc(const FVector& Start, const FVector& End, double Fraction, double RiseCm)
	{
		FVector Point = FMath::Lerp(Start, End, Fraction);
		Point.Z += 4.0 * RiseCm * Fraction * (1.0 - Fraction);
		return Point;
	}

	inline double HitChance(double BaseChance, double HeightDeltaCm, double UphillPenaltyPerMeter,
		double DownhillBonusPerMeter, bool bIndirect)
	{
		const double DeltaMeters = HeightDeltaCm / 100.0;
		const double HeightAdjustment = DeltaMeters > 0
			? -(bIndirect ? 0.0 : DeltaMeters * UphillPenaltyPerMeter)
			: -DeltaMeters * DownhillBonusPerMeter;
		return FMath::Clamp(BaseChance + HeightAdjustment, 0.0, 1.0);
	}
}
