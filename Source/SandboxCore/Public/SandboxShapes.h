#pragma once

#include "CoreMinimal.h"

struct FBodyInstance;
struct FCollisionShape;
struct FKShapeElem;
struct FMTDResult;

/**
 * The shapes of a body that collide. A body may carry shapes that are there for its mass, its centre of mass and its inertia
 * alone and collide with nothing (Specs/README.md, "weighs_as": a flat hand that weighs as the template's box does); whoever
 * reads a body's shapes for where its surface is reads them through here.
 */
namespace SandboxShapes
{
	/** Whether a shape collides with anything (false for one that only weighs). */
	SANDBOXCORE_API bool Collides(const FKShapeElem& Shape);

	/**
	 * FBodyInstance::GetSquaredDistanceToBody over the shapes that collide: the same arithmetic, so a body all of whose shapes
	 * collide gives the engine's result bit for bit. False when the body has no convex shape that collides.
	 */
	SANDBOXCORE_API bool SquaredDistanceToBody(const FBodyInstance& Body, const FVector& Point, float& OutSquared, FVector& OutOnBody);

	/** FBodyInstance::GetDistanceToBody over the shapes that collide; -1 when there is none to measure to. */
	SANDBOXCORE_API float DistanceToBody(const FBodyInstance& Body, const FVector& Point, FVector& OutOnBody);

	/**
	 * FBodyInstance::OverlapTest (simple collision) over the shapes that collide: the same arithmetic. The engine's own tests a
	 * shape whatever its collision, so a hand passed through a shape that only weighs was measured as deep inside the body.
	 */
	SANDBOXCORE_API bool OverlapTest(const FBodyInstance& Body, const FVector& Position, const FQuat& Rotation, const FCollisionShape& Shape, FMTDResult* OutMTD = nullptr);
}
