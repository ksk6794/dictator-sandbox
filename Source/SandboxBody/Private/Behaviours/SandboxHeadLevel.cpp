#include "SandboxHeadLevel.h"

#include "SandboxBodyController.h"
#include "SandboxTiming.h"

bool FSandboxHeadLevel::IsActive() const
{
	return Body.Tuning.Life.HeadLevel > 0.0 || Share > 0.0;
}

void FSandboxHeadLevel::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHeadLevel);
	if (!IsActive())
	{
		return;
	}
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const FSandboxSensedBody* Chest = Body.Mesh ? Body.SenseBody(Body.Tuning.Rig.Chest) : nullptr;
	// On its feet only: a fall has its own head (fall.head*), and a get-up's neck is the clip's.
	const ESandboxBodyState State = Body.States.Now;
	const bool bOnFeet = State == ESandboxBodyState::Standing || State == ESandboxBodyState::Flinch || State == ESandboxBodyState::Stagger;
	// Made again after the owner's answer (decision 369, fix 2): not while a guard is up (its wrist's place is worked out from the
	// head's, and the neck's turn threw it 114 degrees in a frame), nor while a wall or a push holds the body (a body pushed
	// sideways into a wall fell: the head brought upright takes the weight off the wall). Either lets the neck go as slowly as it
	// came; only leaving the feet lets it go at once.
	const bool bFeet = bOnFeet && Body.IsUpright();
	const bool bOn = Life.HeadLevel > 0.0 && bFeet && !Body.IsPosedFromOutside() && Chest && Chest->IsValidBodyInstance() && Body.NeckMeshIndex != INDEX_NONE &&
		Body.GuardSide < 0 && Body.GuardSecond < 0 && !Body.IsPushedOrHeld();
	const double TimeS = bOn || bFeet ? Life.HeadLevelInS : Life.HeadLevelOutS;
	const double Step = TimeS > 0.0 ? DeltaTime / TimeS : 1.0;
	Share = FMath::Clamp(Share + (bOn ? Step : -Step), 0.0, 1.0);
	if (Share <= 0.0 || !Chest || !Chest->IsValidBodyInstance())
	{
		Share = 0.0;
		bRead = false;
		return;
	}
	// The world's up as the chest sees it, brought to the component's frame of the reference pose: the turn from the component's up
	// to it is the turn that, laid on the neck as the gaze's is, stands the head's top up again whatever the chest's tilt.
	const FVector Now = Body.ChestRefRotation.RotateVector(Chest->GetUnrealWorldTransform().GetRotation().UnrotateVector(FVector::UpVector)).GetSafeNormal();
	if (Now.IsNearlyZero())
	{
		return;
	}
	if (!bRead)
	{
		Up = Now;
		bRead = true;
	}
	else
	{
		const double Follow = Life.HeadLevelFollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Life.HeadLevelFollowS) : 1.0;
		Up = (Up + (Now - Up) * Follow).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	}
}

bool FSandboxHeadLevel::NeckAsk(FVector& OutAxis, double& OutAngle) const
{
	if (Share <= 0.0 || !bRead)
	{
		return false;
	}
	OutAxis = FVector::XAxisVector;
	OutAngle = 0.0;
	FQuat::FindBetweenNormals(FVector::UpVector, Up).ToAxisAndAngle(OutAxis, OutAngle);
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	OutAngle = FMath::Min(OutAngle * Life.HeadLevel * FMath::SmoothStep(0.0, 1.0, Share), FMath::DegreesToRadians(Life.HeadLevelMaxDeg));
	return OutAngle > UE_KINDA_SMALL_NUMBER;
}
