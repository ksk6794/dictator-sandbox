#include "SandboxPropComponent.h"

#include "PhysicsEngine/BodySetup.h"

void USandboxPropComponent::SetBoxes(const TArray<TPair<FVector, FVector>>& InBoxes)
{
	Setup = NewObject<UBodySetup>(this);
	Setup->CollisionTraceFlag = CTF_UseSimpleAsComplex;
	Setup->bNeverNeedsCookedCollisionData = true;
	LocalBox = FBox(ForceInit);
	for (const TPair<FVector, FVector>& Each : InBoxes)
	{
		FKBoxElem Box(Each.Value.X, Each.Value.Y, Each.Value.Z);
		Box.Center = Each.Key;
		Setup->AggGeom.BoxElems.Add(Box);
		LocalBox += FBox(Each.Key - Each.Value * 0.5, Each.Key + Each.Value * 0.5);
	}
	Setup->InvalidatePhysicsData();
	Setup->CreatePhysicsMeshes();
}

void USandboxPropComponent::SetProfile(const TArray<FVector2D>& InProfile)
{
	Setup = NewObject<UBodySetup>(this);
	Setup->CollisionTraceFlag = CTF_UseSimpleAsComplex;
	Setup->bNeverNeedsCookedCollisionData = true;
	LocalBox = FBox(ForceInit);
	for (int32 Index = 0; Index + 1 < InProfile.Num(); ++Index)
	{
		const FVector2D& A = InProfile[Index];
		const FVector2D& B = InProfile[Index + 1];
		const float Radius = static_cast<float>(0.5 * (A.Y + B.Y));
		// A capsule's own axis is its z: turned onto the thing's x.
		FKSphylElem Capsule(Radius, static_cast<float>(FMath::Abs(B.X - A.X)));
		Capsule.Center = FVector(0.5 * (A.X + B.X), 0.0, 0.0);
		Capsule.Rotation = FRotator(90.0, 0.0, 0.0);
		Setup->AggGeom.SphylElems.Add(Capsule);
	}
	for (const FVector2D& Point : InProfile)
	{
		LocalBox += FBox(FVector(Point.X - Point.Y, -Point.Y, -Point.Y), FVector(Point.X + Point.Y, Point.Y, Point.Y));
	}
	Setup->InvalidatePhysicsData();
	Setup->CreatePhysicsMeshes();
}

FBoxSphereBounds USandboxPropComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	return FBoxSphereBounds(LocalBox.IsValid ? LocalBox : FBox(FVector(-1.0), FVector(1.0))).TransformBy(LocalToWorld);
}
