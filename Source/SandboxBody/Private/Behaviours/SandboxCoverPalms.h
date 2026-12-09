#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * L3, C43 (behaviour.cover_palms): the palms laid on the struck place over a cover's pose on the floor, and decision 139's two palms
 * on the back of a covered head. A cover takes its place where the controller begins it. Made always: the covers and the other palms
 * read it, and its switch decides where it is wanted, as before.
 */
class FSandboxCoverPalms final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;
	friend class FSandboxCover;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("behaviour.cover_palms"); }
	virtual bool IsActive() const override { return bWanted || bOn; }
	virtual void Tick(double DeltaTime) override;

	bool IsOn() const { return bOn; }

private:
	/** Wanted since a cover began (the place on the struck body and the way out of it, in its frame), on, and which hands it laid. */
	bool bWanted = false;
	bool bOn = false;
	bool bPalm[2] = { false, false };
	FName PlaceBone;
	FVector PointLocal = FVector::ZeroVector;
	FVector OutLocal = FVector::ZeroVector;
};
