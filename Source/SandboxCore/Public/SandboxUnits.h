#pragma once

#include "CoreMinimal.h"

/** Physical units into the engine's, for every module that drives a joint or a spring (the muscles, the carry, the hands, the grab). */
namespace SandboxUnits
{
	/** 1 N*m = 1e4 kg*cm^2/s^2. A linear spring needs no factor: 1 N/m = 1 kg/s^2 in both systems. */
	constexpr double TorqueToUnreal = 1.0e4;

	/**
	 * Chaos multiplies an angular drive's stiffness and its damping by a factor of its own, 1.5 by default
	 * (p.Chaos.JointConstraint.AngularDriveStiffnessScale and ...DampingScale); it is divided out, so that the tuning values are the
	 * torques the solver really applies. Torque caps are not scaled. Read from the engine (Chaos::ConstraintSettings) each time, as
	 * the solver reads it (AQ-7).
	 */
	SANDBOXCORE_API double ChaosAngularDriveStiffnessScale();
	SANDBOXCORE_API double ChaosAngularDriveDampingScale();

	/**
	 * Physics Control takes a "strength" and turns it into a spring constant of (2 pi strength)^2; with the drives in force mode that
	 * constant is used as it is, in Unreal units, so a spring in Unreal units is fed in through the inverse of that formula.
	 */
	inline float StrengthForSpring(double SpringUnrealUnits)
	{
		return static_cast<float>(FMath::Sqrt(FMath::Max(SpringUnrealUnits, 0.0)) / UE_DOUBLE_TWO_PI);
	}
}
