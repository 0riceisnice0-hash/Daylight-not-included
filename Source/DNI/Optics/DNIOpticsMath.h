// Beam maths shared by the solver, sources and optics. No world access.
#pragma once

#include "CoreMinimal.h"

namespace DNIOptics
{
	/** Point Index of Count on the unit disc, equal area per point and always the same order. */
	inline FVector2D SunflowerPoint(int32 Index, int32 Count)
	{
		const double Radius = FMath::Sqrt((Index + 0.5) / FMath::Max(Count, 1));
		const double Angle = Index * 2.399963229728653;
		return FVector2D(Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle));
	}

	/** Reflect a travel direction about a unit normal. */
	inline FVector Reflect(const FVector& Direction, const FVector& Normal)
	{
		return (Direction - Normal * (2.0 * FVector::DotProduct(Direction, Normal))).GetSafeNormal();
	}

	/** Mirror (yaw, pitch) in degrees that turns light travelling along In into light travelling along Out. */
	inline FVector2D AimForReflection(const FVector& In, const FVector& Out)
	{
		const FVector N = (Out.GetSafeNormal() - In.GetSafeNormal()).GetSafeNormal();
		return FVector2D(FMath::RadiansToDegrees(FMath::Atan2(N.Y, N.X)), FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(N.Z, -1.0, 1.0))));
	}
}
