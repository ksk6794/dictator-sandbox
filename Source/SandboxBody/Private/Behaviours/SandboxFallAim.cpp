#include "SandboxFallAim.h"

#include "SandboxBodyController.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxGetUp.h"
#include "SandboxFall.h"
#include "SandboxCover.h"
#include "SandboxFaceHold.h"
#include "SandboxBellyHold.h"

void FSandboxFallAim::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFallAim);
	const FSandboxFallAimTuning& Aim = Body.Tuning.FallAim;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Body.bHandTouchedFrame[Side] && bFallAiming && Body.HandTouchedS[Side] < 0.0)
		{
			Body.HandTouchedS[Side] = Body.ElapsedS;
			if (Body.FallHandTouchS < 0.0)
			{
				Body.FallHandTouchS = Body.ElapsedS;
			}
		}
		Body.bHandTouchedFrame[Side] = false;
	}
	const bool bWant = Aim.Aim > 0.5 && Body.States.Now == ESandboxBodyState::Falling && !Body.bHeldUp && Body.TrunkTouchedS < 0.0 && Body.Sense.Balance.bValid &&
		(Aim.ReachBack > 0.5 || Body.FallWay != USandboxBodyController::EFallWay::Back);
	if (!bWant)
	{
		if (bFallAiming)
		{
			Stop();
		}
		return;
	}
	// The way the body goes down, as ChooseFallWay takes it, but every tick and smoothed: a fall turns as it goes.
	const USandboxBodyController::FAssist* Pelvis = Body.FindPelvisAssist();
	const FSandboxSensedBody* PelvisBody = Pelvis ? Body.SenseBody(Pelvis->Bone) : nullptr;
	if (!PelvisBody || !PelvisBody->IsValidBodyInstance())
	{
		return;
	}
	const FQuat Turned = PelvisBody->GetUnrealWorldTransform().GetRotation() * Pelvis->Target.GetRotation().Inverse();
	const FVector Up = Turned.RotateVector(FVector::UpVector);
	constexpr double LeanPerMps = 0.5;
	FVector2D Way = FVector2D(Up.X, Up.Y) / LeanPerMps + FVector2D(Body.Sense.Balance.Velocity.X, Body.Sense.Balance.Velocity.Y) * 0.01;
	if (!Way.Normalize())
	{
		return;
	}
	const bool bStarting = !bFallAiming;
	if (bStarting)
	{
		Body.FallSkipSide = Body.GuardSide;
		FallWayNow = Way;
		FallFloorZ = Body.LastSupportHeightCm;
		Body.HandTouchedS[0] = Body.HandTouchedS[1] = -1.0;
		Body.FallHandTouchS = -1.0;
		bFallAiming = true;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: reaching for the floor at %.3f s (way %.2f, %.2f)"), Body.ElapsedS, Way.X, Way.Y);
	}
	else
	{
		const double Share = Aim.WayFollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Aim.WayFollowS) : 1.0;
		FallWayNow += (Way - FallWayNow) * Share;
		FallWayNow.Normalize();
	}
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSandboxSensedBody* Shoulder = Body.SenseBody(Shoulders[Side]);
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		// Nor a hand a hold of the face or the belly has, or is letting go: it reaches once it is free (placed then, as a hand not placed
		// yet is). Placed at once, the hold's let-go in the next tick set this arm's target to its own point at no weight and the reach
		// faded on it (the fifth window's third reading; fall.aim is 0 in the files).
		const bool bHeld = Side == Body.FaceHold->Hand() || (Body.BellyHold->IsOn() && Body.BellyHold->IsPlaced()) || Body.bHoldReleasing[Side] || Body.PalmRun[Side].bLetting;
		if (!Animation || !Shoulder || End == INDEX_NONE || Body.HandTouchedS[Side] >= 0.0 || Side == Body.FallSkipSide || Side == Body.GuardSide || bHeld)
		{
			// A hand on the floor stays where its target was.
			continue;
		}
		const FVector From = Shoulder->GetUnrealWorldTransform().GetLocation();
		const FVector Point(From.X + FallWayNow.X * Aim.ReachAheadCm, From.Y + FallWayNow.Y * Aim.ReachAheadCm, FallFloorZ + Aim.HandHeightCm);
		if (bStarting || !Body.PlacedFeet.Contains(End))
		{
			FString Error;
			Body.SetFootTarget(Hands[Side], Point, 1.0, Error, Aim.ReachBlendS);
		}
		else
		{
			Animation->MoveLimbTarget(End, Point, nullptr, nullptr, 0.0, 0.0);
			Body.PlacedFeet.Add(End, Point);
		}
	}
}

void FSandboxFallAim::Stop()
{
	bFallAiming = false;
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		if (const FVector* Placed = End != INDEX_NONE ? Body.PlacedFeet.Find(End) : nullptr)
		{
			if (Animation)
			{
				Body.WriteLimbTarget(TEXT("FallAimStop"), *Animation, End, *Placed, 0.0, Body.Tuning.Poses.FallBlendS);
			}
			Body.PlacedFeet.Remove(End);
		}
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the reach for the floor ends at %.3f s (a hand touched at %.3f s)"), Body.ElapsedS, Body.FallHandTouchS);
}
