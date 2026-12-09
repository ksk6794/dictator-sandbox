#pragma once

#include "CoreMinimal.h"

struct FBodyInstance;
class USkeletalMeshComponent;

/**
 * One body of the character as the body's tick began (AQ-9): what its readers asked of the engine's FBodyInstance, read once.
 * Asked by FBodyInstance's own names and with its own types, so that a reader reads the same either way. A plain struct: a unit
 * test fills it by hand.
 */
struct SANDBOXBODY_API FSandboxSensedBody
{
	int32 InstanceBodyIndex = INDEX_NONE;
	int32 InstanceBoneIndex = INDEX_NONE;
	bool bValid = false;
	FTransform WorldTransform = FTransform::Identity;
	FVector CenterOfMass = FVector::ZeroVector;
	FVector LinearVelocity = FVector::ZeroVector;
	FVector AngularVelocityRad = FVector::ZeroVector;
	float MassKg = 0.0f;
	FTransform MassSpaceLocal = FTransform::Identity;
	/** The engine's body, for what is asked of its shapes (a distance, a surface) or of its motion at a point: read as it is. */
	const FBodyInstance* Engine = nullptr;

	bool IsValidBodyInstance() const { return bValid; }
	FTransform GetUnrealWorldTransform() const { return WorldTransform; }
	FVector GetCOMPosition() const { return CenterOfMass; }
	FVector GetUnrealWorldVelocity() const { return LinearVelocity; }
	FVector GetUnrealWorldAngularVelocityInRadians() const { return AngularVelocityRad; }
	float GetBodyMass() const { return MassKg; }
	FTransform GetMassSpaceLocal() const { return MassSpaceLocal; }

	/** Everything above, from the engine's body as it is now. */
	void Sample(const FBodyInstance& Body);
};

/**
 * What the body senses of its own bodies once a tick (AQ-9): each body by its index in the mesh, read at the start of the tick.
 * Nothing in the tick writes a body's place, speed or mass (an impulse from outside comes between ticks), so every read in the tick
 * is the same as this one.
 */
struct SANDBOXBODY_API FSandboxBodySenseFrame
{
	/** By FBodyInstance::InstanceBodyIndex; a slot with no body is not valid. */
	TArray<FSandboxSensedBody> Bodies;

	/** Every body of the mesh, read now. */
	void Sample(const USkeletalMeshComponent& Mesh);
	const FSandboxSensedBody* Find(int32 InstanceBodyIndex) const
	{
		return Bodies.IsValidIndex(InstanceBodyIndex) ? &Bodies[InstanceBodyIndex] : nullptr;
	}
};
