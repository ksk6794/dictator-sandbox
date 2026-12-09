#include "SandboxBodySense.h"

#include "Components/SkeletalMeshComponent.h"
#include "PhysicsEngine/BodyInstance.h"

void FSandboxSensedBody::Sample(const FBodyInstance& Body)
{
	InstanceBodyIndex = Body.InstanceBodyIndex;
	InstanceBoneIndex = Body.InstanceBoneIndex;
	bValid = Body.IsValidBodyInstance();
	WorldTransform = Body.GetUnrealWorldTransform();
	CenterOfMass = Body.GetCOMPosition();
	LinearVelocity = Body.GetUnrealWorldVelocity();
	AngularVelocityRad = Body.GetUnrealWorldAngularVelocityInRadians();
	MassKg = Body.GetBodyMass();
	MassSpaceLocal = Body.GetMassSpaceLocal();
	Engine = &Body;
}

void FSandboxBodySenseFrame::Sample(const USkeletalMeshComponent& Mesh)
{
	Bodies.SetNum(Mesh.Bodies.Num());
	for (int32 Index = 0; Index < Mesh.Bodies.Num(); ++Index)
	{
		if (const FBodyInstance* Body = Mesh.Bodies[Index])
		{
			Bodies[Index].Sample(*Body);
		}
		else
		{
			Bodies[Index] = FSandboxSensedBody();
		}
	}
}
