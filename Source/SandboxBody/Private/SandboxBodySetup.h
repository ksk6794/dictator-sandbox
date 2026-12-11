#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * The body's start (the controller's audit, point 9): the controller's Start forwards to it. It reads the tuning, finds the bones, makes
 * Physics Control's muscles and the assist's controls, binds the contacts and the tick's halves, reads the motion library and the clips,
 * and makes the behaviours a switch turns on (MakeBehaviours, again when a switch changes).
 */
class FSandboxBodySetup final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.setup"); }
	virtual bool IsActive() const override { return true; }

	bool StartBody(USkeletalMeshComponent* InMesh, const FSandboxParamStore& InParams, FString& OutError);
	/** bAtStart: as the body starts (a behaviour made later, its switch having come on, may begin otherwise). */
	void MakeBehaviours(bool bAtStart = false);

private:
};
