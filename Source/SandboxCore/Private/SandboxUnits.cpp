#include "SandboxUnits.h"

#include "Chaos/ChaosConstraintSettings.h"

double SandboxUnits::ChaosAngularDriveStiffnessScale()
{
	return Chaos::ConstraintSettings::AngularDriveStiffnessScale();
}

double SandboxUnits::ChaosAngularDriveDampingScale()
{
	return Chaos::ConstraintSettings::AngularDriveDampingScale();
}
