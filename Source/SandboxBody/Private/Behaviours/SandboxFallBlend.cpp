#include "SandboxFallBlend.h"
#include "SandboxBodyClips.h"

#include "SandboxBodyController.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxGetUp.h"
#include "SandboxFall.h"
#include "SandboxLimbClaims.h"

void FSandboxFallBlend::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFallBlend);
	// R3, step 2 (docs/recon/r3_step2_plan.md), behind fall.blend: the layer the get-up's clip uses holds, while the body falls, a
	// blend of the sample's reaching poses by the way it goes, for the arms only, over the written fall pose (the sample's legs are
	// those of a body in the air: laid over a lying one they held a leg up). A get-up's clip takes the layer over; anything else
	// that ends the blend (the body lies, is held up, the switch goes to 0) lets it go over the fall pose's blend time, as the base
	// pose goes (a target dropped in one step puts energy into a falling body: UpdatePoseTurns).
	const FSandboxFallAimTuning& Fall = Body.Tuning.FallAim;
	USandboxAnimInstance* Animation = Body.AnimInstance();
	if (!Animation || !Body.ClipHold.Path.IsEmpty())
	{
		bFallBlending = false;
		return;
	}
	// Not for a body the run put down at the controller's first tick (body.laid_deg), as R3's run is not: laid over a laid body, the
	// reaching poses changed how getup_roll_right_front rolled.
	// Decision 585 (fall.blend_knockdown 0): nor for a body knocked down by a hit on the head, which goes down without reaching (its
	// arms then reached 47 cm away from the face its palms were to hold, palm_knockdown_face).
	const bool bKnockedOut = Fall.BlendKnockdown < 0.5 && Body.KnockdownFallS >= 0.0 && Body.KnockdownFallS >= Body.States.EnteredS - KINDA_SMALL_NUMBER;
	// Decision 585 (fall.blend_back 0): nor over a fall R3 leaves as it is for going mostly backward (fall.plain_falls; the owner's
	// decision 100: the falls backward stay as they are); a blow forward of plain_blow_ns, left as it is too, keeps the blend the owner
	// chose on its film.
	// Kept for the rest of that fall once seen (R3 decides a tick after the fall begins, and its way then turns to a side: the blend
	// came back over prop_stick_two_hands_fells).
	if (BackPlainFallS != Body.States.EnteredS)
	{
		bBackPlainNow = false;
	}
	if (Fall.BlendBack < 0.5 && Body.States.Now == ESandboxBodyState::Falling && Body.FallRunner->State().bPlainFall &&
		Body.FallRunner->State().Weights[1] >= Fall.PlainBackShare)
	{
		bBackPlainNow = true;
		BackPlainFallS = Body.States.EnteredS;
	}
	// Nor does it begin before R3's run has decided (its run begins a tick after the fall at times): one tick of it laid and let go
	// moved the arms the stick's second blow met (prop_stick_two_hands_fells).
	const bool bBackPlain = (bBackPlainNow && BackPlainFallS == Body.States.EnteredS) ||
		(Fall.BlendBack < 0.5 && !bFallBlending && !Body.FallRunner->State().bActive);
	// Decision 585 (fall.blend_until_trunk): and it is let go as the trunk meets the floor, the fall being over then (the body is
	// judged lying impact_let_go_s later; its arms reached on for that half second, and a palm then had 61 cm to go back to the head,
	// fall_hurt_wall_side).
	const bool bTrunkDown = Fall.BlendUntilTrunk > 0.5 && Body.TrunkTouchedS >= 0.0;
	const bool bFalling = Body.States.Now == ESandboxBodyState::Falling && Body.States.EnteredS > 0.0 && !Body.bHeldUp && Fall.Blend > 0.5 && !bFallBlendFailed && !bKnockedOut &&
		!bBackPlain && !bTrunkDown;
	if (!bFalling)
	{
		if (!bFallBlending)
		{
			return;
		}
		FallBlendIn = Body.Tuning.Poses.FallBlendS > 0.0 ? FMath::Max(FallBlendIn - DeltaTime / Body.Tuning.Poses.FallBlendS, 0.0) : 0.0;
		if (FallBlendIn <= 0.0)
		{
			Animation->SetLayer(TArray<FSandboxPoseBone>(), 0.0);
			bFallBlending = false;
		}
		else
		{
			ShareArms(FallBlendLast, DeltaTime);
			Animation->SetLayer(FallBlendLast, Fall.BlendShare * FMath::SmoothStep(0.0, 1.0, FallBlendIn));
		}
		return;
	}
	if (!bFallBlendRead)
	{
		bFallBlendRead = true;
		const FString* Paths[4] = { &Fall.ClipReachForward, &Fall.ClipReachBack, &Fall.ClipReachLeft, &Fall.ClipReachRight };
		for (int32 Index = 0; Index < 4 && !bFallBlendFailed; ++Index)
		{
			FString Path;
			FString Error;
			const FSandboxClipPose* Clip = Body.PartBodyClips->FindOrReadClip(*Paths[Index], Path, Error);
			if (!Clip)
			{
				UE_LOG(LogSandbox, Error, TEXT("Body controller: the fall's blend is off for this body: %s"), *Error);
				bFallBlendFailed = true;
				break;
			}
			Clip->Evaluate(FMath::Min(Fall.BlendClipS, Clip->GetLengthS()), FallBlendPoses[Index]);
			if (Index > 0 && FallBlendPoses[Index].Num() != FallBlendPoses[0].Num())
			{
				UE_LOG(LogSandbox, Error, TEXT("Body controller: the fall's blend is off for this body: '%s' has %d joints, not %d"), **Paths[Index], FallBlendPoses[Index].Num(), FallBlendPoses[0].Num());
				bFallBlendFailed = true;
			}
		}
		if (bFallBlendFailed)
		{
			return;
		}
		// The arms only: the collarbones, the upper and lower arms and the hands.
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FallBlendPoses[Index].RemoveAll([this](const FSandboxPoseBone& Bone)
			{
				const FString Name = Body.Mesh->GetBoneName(Bone.MeshBoneIndex).ToString();
				return !(Name.Contains(TEXT("clavicle")) || Name.Contains(TEXT("upperarm")) || Name.Contains(TEXT("lowerarm")) || Name.StartsWith(TEXT("hand_")));
			});
		}
		FallBlendSide.Reset();
		for (const FSandboxPoseBone& Bone : FallBlendPoses[0])
		{
			FallBlendSide.Add(Body.Mesh->GetBoneName(Bone.MeshBoneIndex).ToString().EndsWith(TEXT("_r")) ? 1 : 0);
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the fall's blend reads the reaching poses at %.2f s, %d joints of the arms"), Fall.BlendClipS, FallBlendPoses[0].Num());
	}
	double Targets[4];
	const bool bWay = WayWeights(Targets);
	if (!bFallBlending)
	{
		// A fall begins: the weights start where the way is (or straight back, without one), the layer from nothing.
		bFallBlending = true;
		FallBlendIn = 0.0;
		ArmShare[0] = 1.0;
		ArmShare[1] = 1.0;
		bCaughtBy[0] = false;
		bCaughtBy[1] = false;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FallBlendWeights[Index] = bWay ? Targets[Index] : (Index == 1 ? 1.0 : 0.0);
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the fall's blend at %.2f s: forward %.2f, back %.2f, left %.2f, right %.2f"),
			Body.ElapsedS, FallBlendWeights[0], FallBlendWeights[1], FallBlendWeights[2], FallBlendWeights[3]);
	}
	else if (bWay)
	{
		const double Follow = Fall.BlendFollowS > 0.0 ? FMath::Min(DeltaTime / Fall.BlendFollowS, 1.0) : 1.0;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FallBlendWeights[Index] += (Targets[Index] - FallBlendWeights[Index]) * Follow;
		}
	}
	FallBlendIn = Body.Tuning.Poses.FallBlendS > 0.0 ? FMath::Min(FallBlendIn + DeltaTime / Body.Tuning.Poses.FallBlendS, 1.0) : 1.0;

	// Each joint's rotation: the weighted sum of the four on one side of the quaternions' double cover, normalised.
	TArray<FSandboxPoseBone> Bones = FallBlendPoses[0];
	for (int32 Bone = 0; Bone < Bones.Num(); ++Bone)
	{
		const FQuat First = FallBlendPoses[0][Bone].Rotation;
		FQuat Sum(0.0, 0.0, 0.0, 0.0);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FQuat Q = FallBlendPoses[Index][Bone].Rotation;
			if ((Q | First) < 0.0)
			{
				Q = -Q;
			}
			Sum = Sum + Q * FallBlendWeights[Index];
		}
		Bones[Bone].Rotation = Sum.GetNormalized();
	}
	ShareArms(Bones, DeltaTime);
	Animation->SetLayer(Bones, Fall.BlendShare * FMath::SmoothStep(0.0, 1.0, FallBlendIn));
	FallBlendLast = MoveTemp(Bones);
}

void FSandboxFallBlend::ShareArms(TArray<FSandboxPoseBone>& Bones, double DeltaTime)
{
	if (Body.Tuning.FallAim.BlendFreeArms <= 0.5 || FallBlendSide.Num() != Bones.Num())
	{
		return;
	}
	static constexpr ESandboxLimb ArmLimbs[2] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm };
	const double Step = Body.Tuning.Poses.FallBlendS > 0.0 ? DeltaTime / Body.Tuning.Poses.FallBlendS : 1.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const ESandboxLimbUser Holder = Body.LimbClaims.Holder(ArmLimbs[Side]);
		// At 2 the catch's arm is let go as well, and for the rest of the fall: the catch's own reach, not the reaching poses, puts the
		// hand on the floor, and an arm given back once the hand is down was drawn off the floor again (the body lay unsettled half a second
		// longer after a blow of 200 N*s into the back at 45 degrees, knockdown_spine_04_045_200).
		const bool bCatch = Body.Tuning.FallAim.BlendFreeArms > 1.5;
		bCaughtBy[Side] = bCaughtBy[Side] || (bCatch && Holder == ESandboxLimbUser::Fall);
		// fall.blend_free_touched: and the arm whose hand has met the world in this fall (a reaching arm kept on a hand already down
		// pushed the lying body over it for two seconds more, fall_phase_catch_push).
		const FSandboxFallRun& Run = Body.FallRunner->State();
		bCaughtBy[Side] = bCaughtBy[Side] || (Body.Tuning.FallAim.BlendFreeTouched > 0.5 && Run.bActive && Run.TouchS[Side] >= Run.StartS);
		const bool bFree = !bCaughtBy[Side] && (Holder == ESandboxLimbUser::None || Holder == ESandboxLimbUser::Fall);
		ArmShare[Side] = FMath::Clamp(ArmShare[Side] + (bFree ? Step : -Step), 0.0, 1.0);
	}
	for (int32 Bone = 0; Bone < Bones.Num(); ++Bone)
	{
		Bones[Bone].LayerShare = FMath::SmoothStep(0.0, 1.0, ArmShare[FallBlendSide[Bone]]);
	}
}

bool FSandboxFallBlend::WayWeights(double OutWeights[4]) const
{
	if (!Body.Sense.FallSense.bValid)
	{
		return false;
	}
	return Body.FallWayWeights(Body.Sense.FallSense.Way, OutWeights);
}

bool FSandboxFallBlend::WaysOf(const FVector2D& WayOverFloor, const FVector& Forward, double OutWeights[4])
{
	const FVector Left(Forward.Y, -Forward.X, 0.0);
	const FVector Way(WayOverFloor.X, WayOverFloor.Y, 0.0);
	const double Ahead = FVector::DotProduct(Way, Forward);
	const double ToLeft = FVector::DotProduct(Way, Left);
	// The squares of the way's parts: a way straight ahead is all forward, one at 45 degrees half forward and half to a side.
	OutWeights[0] = Ahead > 0.0 ? Ahead * Ahead : 0.0;
	OutWeights[1] = Ahead < 0.0 ? Ahead * Ahead : 0.0;
	OutWeights[2] = ToLeft > 0.0 ? ToLeft * ToLeft : 0.0;
	OutWeights[3] = ToLeft < 0.0 ? ToLeft * ToLeft : 0.0;
	const double Sum = OutWeights[0] + OutWeights[1] + OutWeights[2] + OutWeights[3];
	if (Sum <= KINDA_SMALL_NUMBER)
	{
		return false;
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		OutWeights[Index] /= Sum;
	}
	return true;
}
