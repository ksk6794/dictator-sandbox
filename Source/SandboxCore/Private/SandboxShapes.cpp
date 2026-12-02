#include "SandboxShapes.h"

#include "Chaos/CastingUtilities.h"
#include "Chaos/ChaosEngineInterface.h"
#include "Chaos/GeometryQueries.h"
#include "Chaos/ImplicitObject.h"
#include "CollisionShape.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/OverlapResult.h"
#include "Chaos/ShapeInstance.h"
#include "Physics/Experimental/PhysInterface_Chaos.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/ShapeElem.h"
#include "PhysicsInterfaceTypesCore.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"

bool SandboxShapes::Collides(const FKShapeElem& Shape)
{
	return Shape.GetCollisionEnabled() != ECollisionEnabled::NoCollision;
}

bool SandboxShapes::SquaredDistanceToBody(const FBodyInstance& Body, const FVector& Point, float& OutSquared, FVector& OutOnBody)
{
	// FPhysInterface_Chaos::GetSquaredDistanceToBody (engine 5.8), statement for statement, with one more reason to pass a shape by.
	OutOnBody = Point;
	OutSquared = 0.f;

	float MinPhi = UE_BIG_NUMBER;
	bool bFoundValidBody = false;

	const FBodyInstance* UseBI = Body.WeldParent ? Body.WeldParent : &Body;
	const FTransform BodyTM = UseBI->GetUnrealWorldTransform();
	const FVector LocalPoint = BodyTM.InverseTransformPositionNoScale(Point);

	FPhysicsCommand::ExecuteRead(UseBI->GetPhysicsActor(), [&](const FPhysicsActorHandle& Actor)
	{
		TArray<FPhysicsShapeReference_Chaos> Shapes;
		UseBI->GetAllShapes_AssumesLocked(Shapes);
		for (const FPhysicsShapeReference_Chaos& Shape : Shapes)
		{
			if (!Shape.IsValid())
			{
				continue;
			}
			if (Body.IsShapeBoundToBody(Shape) == false)
			{
				continue;
			}
			if (!Shape.GetGeometry().IsConvex())
			{
				continue;
			}
			// The one difference: a shape that only weighs is no surface.
			const FKShapeElem* Element = FChaosUserData::Get<FKShapeElem>(FPhysicsInterface::GetUserData(Shape));
			if (Element && !Collides(*Element))
			{
				continue;
			}

			bFoundValidBody = true;

			Chaos::FVec3 Normal;
			const float Phi = Shape.Shape->GetGeometry()->PhiWithNormal(LocalPoint, Normal);
			if (Phi <= 0)
			{
				OutSquared = 0;
				OutOnBody = Point;
				break;
			}
			else if (Phi < MinPhi)
			{
				MinPhi = Phi;
				OutSquared = Phi * Phi;
				const Chaos::FVec3 LocalClosestPoint = LocalPoint - Phi * Normal;
				OutOnBody = BodyTM.TransformPositionNoScale(LocalClosestPoint);
			}
		}
	});

	return bFoundValidBody;
}

bool SandboxShapes::OverlapTest(const FBodyInstance& Body, const FVector& Position, const FQuat& Rotation, const FCollisionShape& CollisionShape, FMTDResult* OutMTD)
{
	// FBodyInstance::OverlapTest and Overlap_GeomInternal (engine 5.8, PhysInterface_Chaos.cpp) for simple collision, statement
	// for statement, with one more reason to pass a shape by.
	bool bHasOverlap = false;

	FPhysicsCommand::ExecuteRead(Body.GetPhysicsActor(), [&](const FPhysicsActorHandle& Actor)
	{
		const FTransform ShapeTransform(Rotation, Position);
		FPhysicsShapeAdapter Adaptor(Rotation, CollisionShape);
		const Chaos::FImplicitObject& InGeom = Adaptor.GetGeometry();
		const FTransform GeomTransform = Adaptor.GetGeomPose(ShapeTransform.GetTranslation());

		const FBodyInstance* TargetInstance = Body.WeldParent ? Body.WeldParent : &Body;
		FPhysicsActorHandle RigidBody = TargetInstance->GetPhysicsActor();
		if (!RigidBody)
		{
			return;
		}

		PhysicsInterfaceTypes::FInlineShapeArray Shapes;
		const int32 NumShapes = FillInlineShapeArray_AssumesLocked(Shapes, RigidBody);

		const FTransform ActorTM(RigidBody->GetGameThreadAPI().R(), RigidBody->GetGameThreadAPI().X());

		if (OutMTD)
		{
			OutMTD->Distance = 0.0;
		}

		for (int32 ShapeIdx = 0; ShapeIdx < NumShapes; ++ShapeIdx)
		{
			FPhysicsShapeReference_Chaos& ShapeRef = Shapes[ShapeIdx];
			const Chaos::FPerShapeData* Shape = ShapeRef.Shape;
			check(Shape);

			const Chaos::Filter::FShapeFilterData& ShapeFilter = Shape->GetShapeFilterData();
			if (!ShapeFilter.HasFlag(Chaos::EFilterFlags::SimpleCollision) || !TargetInstance->IsShapeBoundToBody(ShapeRef))
			{
				continue;
			}
			// The one difference: a shape that only weighs is no surface.
			const FKShapeElem* Element = FChaosUserData::Get<FKShapeElem>(FPhysicsInterface::GetUserData(ShapeRef));
			if (Element && !Collides(*Element))
			{
				continue;
			}
			if (OutMTD)
			{
				Chaos::FMTDInfo MTDInfo;
				if (Chaos::Utilities::CastHelper(InGeom, GeomTransform, [&](const auto& Downcast, const auto& FullGeomTransform) { return Chaos::OverlapQuery(*Shape->GetGeometry(), ActorTM, Downcast, FullGeomTransform, /*Thickness=*/0, &MTDInfo); }))
				{
					bHasOverlap = true;
					if (MTDInfo.Penetration > OutMTD->Distance)
					{
						OutMTD->Distance = MTDInfo.Penetration;
						OutMTD->Direction = MTDInfo.Normal;
					}
				}
			}
			else
			{
				if (Chaos::Utilities::CastHelper(InGeom, GeomTransform, [&](const auto& Downcast, const auto& FullGeomTransform) { return Chaos::OverlapQuery(*Shape->GetGeometry(), ActorTM, Downcast, FullGeomTransform); }))
				{
					bHasOverlap = true;
					return;
				}
			}
		}
	});

	return bHasOverlap;
}

double SandboxShapes::LowestPointCm(const FBodyInstance& Body)
{
	const UBodySetup* Setup = Body.GetBodySetup();
	bool bOnlyWeighs = false;
	for (int32 Index = 0; Setup && Index < Setup->AggGeom.GetElementCount(); ++Index)
	{
		bOnlyWeighs = bOnlyWeighs || !Collides(*Setup->AggGeom.GetElement(Index));
	}
	if (!bOnlyWeighs)
	{
		return Body.GetBodyBounds().Min.Z;
	}
	const FTransform BodyTM = Body.GetUnrealWorldTransform();
	const FVector Scale = Body.Scale3D;
	const double Uniform = Scale.GetAbsMax();
	const auto ToWorld = [&BodyTM, &Scale](const FTransform& Element, const FVector& Local)
	{
		return BodyTM.TransformPositionNoScale(Element.TransformPositionNoScale(Local) * Scale);
	};
	double Lowest = TNumericLimits<double>::Max();
	for (const FKBoxElem& Box : Setup->AggGeom.BoxElems)
	{
		for (int32 Corner = 0; Corner < 8 && Collides(Box); ++Corner)
		{
			Lowest = FMath::Min(Lowest, ToWorld(Box.GetTransform(), FVector((Corner & 1 ? 0.5 : -0.5) * Box.X, (Corner & 2 ? 0.5 : -0.5) * Box.Y, (Corner & 4 ? 0.5 : -0.5) * Box.Z)).Z);
		}
	}
	for (const FKSphylElem& Capsule : Setup->AggGeom.SphylElems)
	{
		for (int32 End = 0; End < 2 && Collides(Capsule); ++End)
		{
			Lowest = FMath::Min(Lowest, ToWorld(Capsule.GetTransform(), FVector(0.0, 0.0, (End == 0 ? -0.5 : 0.5) * Capsule.Length)).Z - Capsule.Radius * Uniform);
		}
	}
	for (const FKSphereElem& Sphere : Setup->AggGeom.SphereElems)
	{
		if (Collides(Sphere))
		{
			Lowest = FMath::Min(Lowest, ToWorld(Sphere.GetTransform(), FVector::ZeroVector).Z - Sphere.Radius * Uniform);
		}
	}
	// (A body whose shapes that collide are of another kind: the engine's bound after all.)
	return Lowest < TNumericLimits<double>::Max() ? Lowest : Body.GetBodyBounds().Min.Z;
}

float SandboxShapes::DistanceToBody(const FBodyInstance& Body, const FVector& Point, FVector& OutOnBody)
{
	float DistanceSqr = -1.f;
	return SquaredDistanceToBody(Body, Point, DistanceSqr, OutOnBody) ? FMath::Sqrt(DistanceSqr) : -1.f;
}

double SandboxShapes::DeepestOverlapCm(const TArray<FOverlapResult>& Overlaps, const FVector& Position, const FQuat& Rotation, const FCollisionShape& Shape)
{
	double DepthCm = 0.0;
	TArray<const UPrimitiveComponent*, TInlineAllocator<4>> Seen;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Component = Overlap.GetComponent();
		if (!Component || Seen.Contains(Component))
		{
			continue;
		}
		Seen.Add(Component);
		FMTDResult Separation;
		if (const USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(Component))
		{
			for (const FBodyInstance* Part : Skeletal->Bodies)
			{
				if (Part && Part->IsValidBodyInstance() && OverlapTest(*Part, Position, Rotation, Shape, &Separation))
				{
					DepthCm = FMath::Max(DepthCm, static_cast<double>(Separation.Distance));
				}
			}
		}
		else if (Component->ComputePenetration(Separation, Shape, Position, Rotation))
		{
			DepthCm = FMath::Max(DepthCm, static_cast<double>(Separation.Distance));
		}
	}
	return DepthCm;
}
