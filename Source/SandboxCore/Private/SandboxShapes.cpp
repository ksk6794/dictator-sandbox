#include "SandboxShapes.h"

#include "Chaos/CastingUtilities.h"
#include "Chaos/ChaosEngineInterface.h"
#include "Chaos/GeometryQueries.h"
#include "Chaos/ImplicitObject.h"
#include "CollisionShape.h"
#include "Engine/EngineTypes.h"
#include "Chaos/ShapeInstance.h"
#include "Physics/Experimental/PhysInterface_Chaos.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "PhysicsEngine/BodyInstance.h"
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

float SandboxShapes::DistanceToBody(const FBodyInstance& Body, const FVector& Point, FVector& OutOnBody)
{
	float DistanceSqr = -1.f;
	return SquaredDistanceToBody(Body, Point, DistanceSqr, OutOnBody) ? FMath::Sqrt(DistanceSqr) : -1.f;
}
