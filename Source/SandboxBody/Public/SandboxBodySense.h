#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyViews.h"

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
 * What the body senses once a tick (AQ-9), in one place: its own bodies by their index in the mesh, read at the start of the tick
 * (nothing in the tick writes a body's place, speed or mass; an impulse from outside comes between ticks, so every read in the tick
 * is the same as this one); what the world that does not move pushed on each of them since the last tick; the balance read from
 * those; what holds it and what it is told it sees (told before the tick); and the fall's sense, worked out in the tick. Plain
 * data: a unit test fills it by hand.
 */
struct SANDBOXBODY_API FSandboxBodySenseFrame
{
	/** By FBodyInstance::InstanceBodyIndex; a slot with no body is not valid. (Mutable: a read outside the tick refreshes its slot.) */
	mutable TArray<FSandboxSensedBody> Bodies;
	/**
	 * What the world that does not move (the floor, a wall) has pushed on each body with since the last tick, N*s, by the body's
	 * index in the mesh. This is what the body stands on, not a hit.
	 */
	TArray<FVector> SupportImpulseNs;
	/** Length of the physics step those impulses were delivered in; 0 before the first tick. */
	double SupportStepS = 0.0;
	/** Which feet stand, the support and the capture point, as the tick began. */
	FSandboxBalanceView Balance;
	/** Who holds which part of the body now, as told before the tick. */
	TArray<FSandboxBodyHold> Holds;
	/** What the body is told it sees (the hands, the foot, the things, the viewer), as told before the tick. */
	TArray<FSandboxSeen> Seen;
	/** The fall's sense, worked out in the tick (SenseFall): read only. */
	FSandboxFallSense FallSense;
	/**
	 * AQ-13: the nearest viewer's distance over the floor to the nearest body of the character, cm, worked out in the tick where the
	 * viewer is measured (-1: no viewer told); what staying down and the get-up's gate decide on.
	 */
	double ViewerCm = -1.0;

	/** Every body of the mesh, read now. */
	void Sample(const USkeletalMeshComponent& Mesh);
	const FSandboxSensedBody* Find(int32 InstanceBodyIndex) const
	{
		return Bodies.IsValidIndex(InstanceBodyIndex) ? &Bodies[InstanceBodyIndex] : nullptr;
	}
};
