#include "SandboxBodyPose.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyController.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxStir.h"
#include "Behaviours/SandboxPerception.h"
#include "Behaviours/SandboxStrategies.h"
#include "Behaviours/SandboxGetUp.h"
#include "Behaviours/SandboxFall.h"
#include "Behaviours/SandboxCover.h"
#include "Behaviours/SandboxArmPull.h"
#include "SandboxBodyShared.h"
#include "Behaviours/SandboxHurtLeg.h"
#include "Behaviours/SandboxFaceHold.h"
#include "Behaviours/SandboxDownLimbs.h"
#include "Behaviours/SandboxWrithe.h"
#include "Behaviours/SandboxLieRest.h"
#include "Behaviours/SandboxVary.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsControlComponent.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Chaos/PBDCollisionConstraints.h"
#include "Chaos/RigidParticles.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysInterface_Chaos.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "SandboxCore.h"
#include "SandboxParamStore.h"
#include "SandboxShapes.h"
#include "SandboxTiming.h"
#include "SandboxUnits.h"

using SandboxBodyShared::MergeTurn;

void FSandboxBodyPose::ApplyPose(double BlendS)
{
	SANDBOX_SCOPE(ApplyPose);
	USandboxAnimInstance* Animation = Body.Mesh ? Body.AnimInstance() : nullptr;
	if (!Animation)
	{
		// A mesh without the sandbox animation instance holds its reference pose; that is all it can do.
		return;
	}
	// Audit 10's T16 (balance.arm_twist_hold): a placed arm's twist beyond its range held at one end (0: as before, bit for bit).
	// 3: the second way only for a body that lies or gets up, where the palms' placements turned over; a falling body's catch keeps the
	// nearer end, which the brace at a wall stands on (fall_wall_side_braces fell with the second way).
	const int32 TwistHoldWay = FMath::RoundToInt32(Body.Tuning.Balance.ArmTwistHold);
	Animation->SetArmTwistHold(TwistHoldWay < 3 ? TwistHoldWay : (Body.States.Now == ESandboxBodyState::Lying || Body.States.Now == ESandboxBodyState::GetUp ? 2 : 0));
	// (balance.arm_blend_by_lift) For a body that lies with its front not down, the way that keeps the elbow off the floor instead (0: the
	// reference's). (Not on its chest: there the higher elbow is over the back, and the cover of a body on its front, breath_front_hit,
	// never brought both hands in.) The side as UpdatePoseTurns holds it, through the band about a body on its side.
	Animation->SetArmBlendByLift(Body.Tuning.Balance.ArmBlendByLift > 0.5 && Body.States.Now == ESandboxBodyState::Lying && bArmLiftFrontUp);
	// Upright the body holds its stance. Going down, and lying, it holds the pose of its fall, unless the fall does
	// not happen because something holds the body up (UpdateHeld): then it hangs, in its stance's pose again and
	// with the falling body's soft muscles.
	// Getting up, the clip's pose lies over this one (SetLayer): under it the body keeps the pose it lay in.
	const bool bDown = (Body.States.Now == ESandboxBodyState::Falling || Body.States.Now == ESandboxBodyState::Lying || Body.States.Now == ESandboxBodyState::GetUp) && !Body.bHeldUp;
	// reactions.knee_fell_pose: a fall by the knee is forgotten once the body is up again (only the pose reads it).
	if (Body.IsUpright() && Body.States.Now != ESandboxBodyState::Falling)
	{
		Body.KneeFellS = -1.0;
	}
	FSandboxPose Mirror;
	// Decision 449 (life.prone_legs): the fall's pose with its legs let down; here, so that it outlives the branch that points Pose at it.
	FSandboxPose Lowered;
	// behaviour.cover_prone_legs: the cover with its legs let go, for a body face down; here for the same reason.
	FSandboxPose ProneCover;
	const FSandboxPose* Pose = &Body.Tuning.Poses.Stance;
	if (bDown)
	{
		switch (Body.FallWay)
		{
		case USandboxBodyController::EFallWay::Back: Pose = &Body.Tuning.Poses.FallBack; break;
		case USandboxBodyController::EFallWay::Forward: Pose = &Body.Tuning.Poses.FallForward; break;
		case USandboxBodyController::EFallWay::Left: Pose = &Body.Tuning.Poses.FallSide; break;
		case USandboxBodyController::EFallWay::Right: Mirror = FSandboxPoseTuning::Mirrored(Body.Tuning.Poses.FallSide); Pose = &Mirror; break;
		}
		// Decision 540 (fall.knockout_back): knocked down by a blow at the face from ahead, it goes over backward with the knees a little
		// bent and the head back while it falls; lying, the backward fall's pose again.
		if (Body.IsKnockoutBackFall())
		{
			Pose = &Body.Tuning.Poses.FallKnockout;
		}
		// reactions.knee_fell_pose: legs knocked from under it, it sinks onto its heels and goes back onto its seat, knees up.
		if (Body.Tuning.Reactions.KneeFellPose > 0.5 && Body.KneeFellS >= 0.0)
		{
			Pose = &Body.Tuning.Poses.FallKnee;
		}
		// Decision 449 (life.prone_legs): come to lie on its front, the fall's hips and knees let down, so that the shins lie.
		if (Body.ProneLegs && Body.ProneLegs->IsDown())
		{
			{
				Lowered = *Pose;
				for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
				{
					const FString Name(SandboxPoseJoints[Joint]);
					if (Name.StartsWith(TEXT("thigh_")) || Name.StartsWith(TEXT("calf_")))
					{
						Lowered.Joints[Joint].Swing1Deg *= Body.Tuning.Life.ProneLegsShare;
					}
				}
				Pose = &Lowered;
			}
		}
		// life.supine_arms: on its back, the rest pose's arms at once (the fall's raised them off the floor); the legs the fall's.
		if (Body.SupineArms && Body.SupineArms->IsDown())
		{
			if (Pose != &Lowered)
			{
				Lowered = *Pose;
			}
			for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
			{
				const FString Name(SandboxPoseJoints[Joint]);
				if (Name.StartsWith(TEXT("clavicle_")) || Name.StartsWith(TEXT("upperarm_")) || Name.StartsWith(TEXT("lowerarm_")) || Name.StartsWith(TEXT("hand_")))
				{
					Lowered.Joints[Joint] = Body.Tuning.Poses.LieBack.Joints[Joint];
				}
			}
			Pose = &Lowered;
		}
		// Audit 10 (life.lie_rest): a body that has lain a while has settled, by the way it lies; a get-up rises from that pose.
		if (Body.LieRest && Body.LieRest->IsPoseOn() && (Body.States.Now == ESandboxBodyState::Lying || Body.States.Now == ESandboxBodyState::GetUp))
		{
			if (Body.LieRest->IsMirrored())
			{
				Mirror = FSandboxPoseTuning::Mirrored(Body.Tuning.Poses.LieBack);
				Pose = &Mirror;
			}
			else
			{
				Pose = &Body.Tuning.Poses.LieBack;
			}
		}
		// R10 (behaviour.stay_down, behaviour.protect): down and covering, the struck place's protective pose; staying down afraid, the head's.
		if (Body.Cover->bPosed)
		{
			Pose = Body.Cover->PosePlace == USandboxBodyController::ECoverPlace::Trunk ? &Body.Tuning.Poses.ProtectTrunk : Body.Cover->PosePlace == USandboxBodyController::ECoverPlace::Groin ? &Body.Tuning.Poses.ProtectGroin :
				Body.Cover->PosePlace == USandboxBodyController::ECoverPlace::Leg ? &Body.Tuning.Poses.ProtectLeg : &Body.Tuning.Poses.ProtectHead;
			// behaviour.cover_prone_legs: on its front, the curl's legs would kneel the body up and tip it over; they give up that share.
			// Fixed: on its front as life.prone_legs reads it, the trunk's front within about 37 degrees of straight down, and kept to about
			// 27 degrees further while the prone legs are let down: their change is what runs this again, so the two must agree (the review:
			// a body at -0.5 kept the whole curl and nothing chose again). The legs are the last six joints of a pose (SandboxPoseJoints:
			// thigh, calf, foot, left then right).
			const double ProneZ = Body.ProneLegs && Body.ProneLegs->IsDown() ? -0.45 : -0.6;
			constexpr int32 FirstLegJoint = SandboxPoseJointCount - 6;
			if (Body.Tuning.Behaviour.CoverProneLegs > 0.0 && Body.TrunkForward().Z <= ProneZ)
			{
				ProneCover = *Pose;
				const double Kept = 1.0 - FMath::Clamp(Body.Tuning.Behaviour.CoverProneLegs, 0.0, 1.0);
				for (int32 Joint = FirstLegJoint; Joint < SandboxPoseJointCount; ++Joint)
				{
					ProneCover.Joints[Joint].Swing1Deg *= Kept;
					ProneCover.Joints[Joint].Swing2Deg *= Kept;
					ProneCover.Joints[Joint].TwistDeg *= Kept;
				}
				Pose = &ProneCover;
			}
		}
	}
	// R2, step 9 (getup.roll): a body that rolls before its clip holds the roll's pose, written for its left side down, mirrored for
	// the right; it comes in as a pose does, not as a fall's.
	const bool bRoll = Body.States.Now == ESandboxBodyState::GetUp && Body.GetUpRunner->Run.bRolling && !Body.bHeldUp;
	if (bRoll)
	{
		const bool bStaged = Body.Tuning.GetUp.RollStaged > 0.5;
		FSandboxPose Roll = bStaged ? (Body.GetUpRunner->Run.bRollToFront ? Body.Tuning.Poses.RollFrontSupport : Body.Tuning.Poses.RollBackSupport) :
			Body.GetUpRunner->Run.bRollToFront ? Body.Tuning.Poses.RollToFront : Body.Tuning.Poses.RollToBack;
		// Decision 384 (getup.turn_front): a turn onto the front holds its stage's pose.
		if (Body.GetUpRunner->Run.TurnStage != INDEX_NONE)
		{
			Roll = Body.GetUpRunner->Run.TurnStage == 0 ? Body.Tuning.Poses.TurnGather : Body.GetUpRunner->Run.TurnStage == 1 ? Body.Tuning.Poses.TurnPush :
				Body.GetUpRunner->Run.TurnStage == 2 || Body.GetUpRunner->Run.TurnStage == 4 ? Body.Tuning.Poses.TurnOver : Body.Tuning.Poses.TurnSettle;
			// C49 (decision 459; getup.turn_free_s): freeing the arm it lay on, the left in the pose as written (its first four joints
			// after the trunk's three: clavicle_l, upperarm_l, lowerarm_l, hand_l) takes the settled pose's.
			if (Body.GetUpRunner->Run.TurnStage == 4)
			{
				constexpr int32 NearArmFirst = 3;
				constexpr int32 NearArmCount = 4;
				for (int32 Joint = NearArmFirst; Joint < NearArmFirst + NearArmCount; ++Joint)
				{
					Roll.Joints[Joint] = Body.Tuning.Poses.TurnSettle.Joints[Joint];
				}
			}
		}
		// Once it has come in, on toward getup.roll_push times its angles (FSandboxGetUp::TickRoll).
		if (Body.GetUpRunner->Run.bRollPushed)
		{
			for (FSandboxPoseAngles& Angles : Roll.Joints)
			{
				Angles.Swing1Deg *= Body.Tuning.GetUp.RollPush;
				Angles.Swing2Deg *= Body.Tuning.GetUp.RollPush;
				Angles.TwistDeg *= Body.Tuning.GetUp.RollPush;
			}
		}
		Mirror = Body.GetUpRunner->Run.bRollOnLeft ? Roll : FSandboxPoseTuning::Mirrored(Roll);
		Pose = &Mirror;
	}
	TArray<FSandboxPoseBone> Bones;
	FString Error;
	if (!Body.PoseRig.Build(*Pose, Bones, Error))
	{
		UE_LOG(LogSandbox, Error, TEXT("Body controller keeps its pose: %s"), *Error);
		return;
	}
	// L6 again (decision 193): first the limbs go to their supports, the trunk and the head held as the body lay (FSandboxGetUp::StartRoll).
	if (bRoll && Body.Tuning.GetUp.RollStaged > 0.5 && !Body.GetUpRunner->Run.bRollTrunk && Body.GetUpRunner->Run.TurnStage == INDEX_NONE)
	{
		for (FSandboxPoseBone& Bone : Bones)
		{
			const FSandboxPoseBone* Lay = Body.GetUpRunner->Run.RollLay.FindByPredicate([&Bone](const FSandboxPoseBone& Kept) { return Kept.MeshBoneIndex == Bone.MeshBoneIndex; });
			if (Lay && Body.BoneTable.OfIndex(Bone.MeshBoneIndex).bSpineOrNeck)
			{
				Bone.Rotation = Lay->Rotation;
			}
		}
	}
	double RollBlendS = Body.GetUpRunner->Run.bRollPushed ? FMath::Max(Body.Tuning.GetUp.RollS - Body.Tuning.GetUp.RollBlendS, 0.1) : Body.Tuning.GetUp.RollBlendS;
	if (bRoll && Body.Tuning.GetUp.RollStaged > 0.5)
	{
		const double StagesS = Body.Tuning.GetUp.RollLimbsS + Body.Tuning.GetUp.RollTrunkS;
		RollBlendS = Body.GetUpRunner->Run.bRollPushed ? FMath::Max(Body.Tuning.GetUp.RollS - StagesS, 0.1) : Body.GetUpRunner->Run.bRollTrunk ? Body.Tuning.GetUp.RollTrunkS : Body.Tuning.GetUp.RollLimbsS;
	}
	if (bRoll && Body.GetUpRunner->Run.TurnStage != INDEX_NONE)
	{
		RollBlendS = Body.GetUpRunner->Run.TurnStage == 0 ? Body.Tuning.GetUp.TurnGatherS : Body.GetUpRunner->Run.TurnStage == 1 ? Body.Tuning.GetUp.TurnPushS :
			Body.GetUpRunner->Run.TurnStage == 2 ? Body.Tuning.GetUp.TurnOverS : Body.GetUpRunner->Run.TurnStage == 4 ? Body.Tuning.GetUp.TurnFreeS : Body.Tuning.GetUp.TurnSettleS;
	}
	// A pose that asks for a blend of its own has it (AQ-12: it travels with the ask): the protective pose comes and goes over its own
	// (R10), over the fall's 0.15 s it would be a jump; the lying body's settle over its own.
	Animation->SetTargetPose(Bones, BlendS >= 0.0 ? BlendS : bRoll ? RollBlendS : bDown ? Body.Tuning.Poses.FallBlendS : Body.Tuning.Poses.BlendS);
}


void FSandboxBodyPose::UpdatePoseTurns()
{
	SANDBOX_SCOPE(UpdatePoseTurns);
	USandboxAnimInstance* Animation = Body.AnimInstance();
	if (!Animation)
	{
		return;
	}
	// balance.arm_blend_by_lift, read again every tick: a lying body rolled over keeps no side's choice (ApplyPose sets it on an entry).
	// A body that lies on its side has its front's height near 0: the choice is held through a band about it, so that a blend under way
	// does not change its way from tick to tick (outside lying it follows the sign, the side the body will lie on).
	constexpr double ArmLiftBandZ = 0.1;
	const double FrontUpZ = Body.TrunkForward().Z;
	const bool bLyingNow = Body.States.Now == ESandboxBodyState::Lying;
	if (!bLyingNow)
	{
		bArmLiftFrontUp = FrontUpZ >= 0.0;
	}
	else if (FrontUpZ >= ArmLiftBandZ || FrontUpZ <= -ArmLiftBandZ)
	{
		bArmLiftFrontUp = FrontUpZ > 0.0;
	}
	Animation->SetArmBlendByLift(Body.Tuning.Balance.ArmBlendByLift > 0.5 && bLyingNow && bArmLiftFrontUp);
	TArray<FSandboxPoseTurn> Turns;
	// The struck body gives way: its joint turns so that the body moves along the hit, about the axis across the line from
	// the joint to the body's centre of mass and the hit (a standing body's flinch and, L4, a lying body's).
	const auto GiveStruck = [this, &Turns](const FName& BoneName, const FVector& ImpulseNs, double Weight)
	{
		const int32 StruckIndex = Body.PoseRig.MeshBoneIndexOf(BoneName);
		const FSandboxSensedBody* Struck = Body.SenseBody(BoneName);
		if (Weight > 0.0 && StruckIndex != INDEX_NONE && Struck && Struck->IsValidBodyInstance())
		{
			const FTransform Bone = Struck->GetUnrealWorldTransform();
			const FVector Axis = FVector::CrossProduct(Struck->GetCOMPosition() - Bone.GetLocation(), ImpulseNs).GetSafeNormal();
			if (!Axis.IsNearlyZero())
			{
				const FQuat Give(Bone.GetRotation().UnrotateVector(Axis), FMath::DegreesToRadians(Body.Tuning.Reactions.FlinchGiveDeg * Weight));
				MergeTurn(Turns, StruckIndex, Give);
			}
		}
	};
	// The flinch's pose offset: as strong as the hit, up to reactions.flinch_pose_full_ns, and gone by the time
	// the muscles are back to full strength. It fades by its own clock, not with the state: a hit that knocks
	// the body over ends the flinch at once, and an offset dropped in one step had the muscles snap the body
	// back (13.8 J put into a falling body). Once the body lies, nothing is left of it.
	if (Body.FlinchStartedS >= 0.0 && Body.ElapsedS >= Body.FlinchStartedS && Body.States.Now != ESandboxBodyState::Lying)
	{
		const FSandboxReactionTuning& Reactions = Body.Tuning.Reactions;
		const double Strength = FMath::Clamp(Body.FlinchImpulseNs.Size() / Reactions.FlinchPoseFullNs, 0.0, 1.0);
		const double Left = Reactions.FlinchRecoveryS > 0.0 ? FMath::Clamp(1.0 - (Body.ElapsedS - Body.FlinchStartedS) / Reactions.FlinchRecoveryS, 0.0, 1.0) : 0.0;
		const double Weight = Strength * Left;
		// Audit 10 (life.vary): this answer's size, and each arm's share of it. (What the anticipation adds beyond the flinch is
		// worked out from the varied weight, and its arms scaled alike: the independent reading.)
		FlinchPoseWeightNow = Weight * Body.VaryFlinch();
		Body.PoseRig.BuildTurns(Body.Tuning.Poses.Flinch, Weight * Body.VaryFlinch(), Turns);
		ScaleSideTurns(Turns);
		GiveStruck(Body.FlinchBone, Body.FlinchImpulseNs, Weight);
	}
	// Anticipation (N5): the flinch's pose before the contact, eased in and out by its own clock. Once the hit's own flinch is on, only
	// what this one has beyond it is added: the two are the same pose, and laid on each other they asked for twice of it.
	const double AnticipateExtra = FMath::SmoothStep(0.0, 1.0, Body.Perceiver->AnticipateWeight) - FlinchPoseWeightNow;
	FlinchPoseWeightNow = 0.0;
	if (AnticipateExtra > 0.0)
	{
		TArray<FSandboxPoseTurn> Drawn;
		Body.PoseRig.BuildTurns(Body.Tuning.Poses.Flinch, AnticipateExtra, Drawn);
		ScaleSideTurns(Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// The gaze (N5): the neck turned toward what the body looks at, as a turn in the component's frame made one of the neck's own.
	if (Body.NeckMeshIndex != INDEX_NONE && (Body.GazeYawDeg != 0.0 || Body.GazePitchDeg != 0.0))
	{
		const FQuat InComponent = (FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Body.GazeYawDeg)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Body.GazePitchDeg))).GetNormalized();
		const FQuat Look = (Body.NeckRefRotation.Inverse() * InComponent * Body.NeckRefRotation).GetNormalized();
		MergeTurn(Turns, Body.NeckMeshIndex, Look);
	}
	// Doubled over: the pose of it, as much as is on now (FeelFrame), on top of whatever else turns the joints.
	if (Body.DoubledWeight > 0.0)
	{
		TArray<FSandboxPoseTurn> Bend;
		Body.PoseRig.BuildTurns(Body.Tuning.Poses.DoubleOver, FMath::SmoothStep(0.0, 1.0, Body.DoubledWeight), Bend);
		for (const FSandboxPoseTurn& Each : Bend)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// The Morphix comparison (life.writhe): a felled body writhing as it lies, knees up, rocking from side to side.
	if (Body.Writhe && Body.Writhe->Weight() > 0.0)
	{
		TArray<FSandboxPoseTurn> Writhing;
		Body.Writhe->BuildTurns(Writhing);
		for (const FSandboxPoseTurn& Each : Writhing)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// R3 (items c and e): the head kept off the floor, the sit and the turn, as much of each as is on now.
	if (Body.FallRunner->Run.HeadShare > 0.0 || Body.FallRunner->Run.SitShare > 0.0 || Body.FallRunner->Run.KneelShare > 0.0 || Body.FallRunner->Run.TurnShare > 0.0 || Body.FallRunner->Run.CrouchShare > 0.0 || Body.FallRunner->Run.PalmIn[0] > 0.0 || Body.FallRunner->Run.PalmIn[1] > 0.0 ||
		Body.FallStepShare > 0.0)
	{
		Body.FallRunner->AddTurns(Turns);
	}
	// R6, breath (behaviour.breath; C18): a body that lies breathes, faster after its fall and settling; the breath comes in as it lies and
	// goes as it leaves the floor, never at once. Nothing at all while the switch is 0 and no breath is left.
	if (Body.Tuning.Behaviour.Breath > 0.0 || BreathWeight > 0.0)
	{
		const FSandboxBehaviourTuning& Life = Body.Tuning.Behaviour;
		const double StepS = BreathLastS >= 0.0 ? FMath::Max(Body.ElapsedS - BreathLastS, 0.0) : 0.0;
		BreathLastS = Body.ElapsedS;
		// Once the body has lain still for breath_after_s: not in the moment it comes to rest (its rest is read then) nor in the first
		// seconds a get-up looks at how it lies.
		// C18 (behaviour.breath_still_s): or once no part of it has gone further than breath_still_cm for breath_still_s, from then on
		// while it lies. (A fall that comes to rest flat, as the fall's blend lands, lay still for a second before breath_after_s.)
		if (Life.BreathStillS > 0.0 && Body.States.Now == ESandboxBodyState::Lying)
		{
			// Still as the measure has it (C18): by how far each part has gone, not how fast (on the floor a part's velocity trembles at a few
			// cm/s either way while it goes nowhere). Every part's centre of mass is held to where it was when the stillness began; one that has
			// gone breath_still_cm from there begins it anew.
			bool bMoved = BreathStillAt.Num() != Body.Sense.Bodies.Num();
			for (int32 Index = 0; !bMoved && Index < Body.Sense.Bodies.Num(); ++Index)
			{
				const FSandboxSensedBody& Each = Body.Sense.Bodies[Index];
				bMoved = Each.IsValidBodyInstance() && FVector::Dist(Each.GetCOMPosition(), BreathStillAt[Index]) > Life.BreathStillCm;
			}
			if (bMoved)
			{
				BreathStillAt.SetNum(Body.Sense.Bodies.Num());
				for (int32 Index = 0; Index < Body.Sense.Bodies.Num(); ++Index)
				{
					BreathStillAt[Index] = Body.Sense.Bodies[Index].IsValidBodyInstance() ? Body.Sense.Bodies[Index].GetCOMPosition() : FVector::ZeroVector;
				}
			}
			// (Its own clock: StepS is the breath's, which starts again in every tick no breath is on.)
			BreathStillForS = bMoved || BreathStillLastS < 0.0 ? 0.0 : BreathStillForS + FMath::Max(Body.ElapsedS - BreathStillLastS, 0.0);
			BreathStillLastS = Body.ElapsedS;
			if (!bBreathStillMet && BreathStillForS >= Life.BreathStillS)
			{
				bBreathStillMet = true;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: still for %.2f s at %.3f s, %.2f s after it lay down: it breathes"), BreathStillForS, Body.ElapsedS, Body.ElapsedS - Body.States.EnteredS);
			}
		}
		else
		{
			BreathStillForS = 0.0;
			bBreathStillMet = false;
			BreathStillAt.Reset();
			BreathStillLastS = -1.0;
		}
		const bool bBreathes = Body.States.Now == ESandboxBodyState::Lying && Life.Breath > 0.0 && (Body.ElapsedS - Body.States.EnteredS >= Life.BreathAfterS || bBreathStillMet);
		BreathWeight = Life.BreathInS > 0.0 ? FMath::Clamp(BreathWeight + (bBreathes ? StepS : -StepS) / Life.BreathInS, 0.0, 1.0) : (bBreathes ? 1.0 : 0.0);
		Body.BehaviourView.BreathWeightNow = BreathWeight;
		const double SinceS = bBreathes ? FMath::Max(Body.ElapsedS - Body.States.EnteredS, 0.0) : 0.0;
		const double Settled = Life.BreathSettleS > 0.0 ? FMath::Exp(-SinceS / Life.BreathSettleS) : 0.0;
		const double RatePerMin = Life.BreathRestPerMin + (Life.BreathEffortPerMin - Life.BreathRestPerMin) * Settled;
		Body.BreathPhase = FMath::Fmod(Body.BreathPhase + UE_DOUBLE_TWO_PI * RatePerMin / 60.0 * StepS, UE_DOUBLE_TWO_PI);
		// The depth the breath had while it was on: switched off, it goes by its weight alone, not at once.
		if (Life.Breath > 0.0)
		{
			BreathDepth = Life.Breath;
		}
		// Audit 10 (behaviour.breath_effort_depth): deeper after the fall as well as faster, settling as the rate does; kept as it was while
		// the breath goes, so that its depth does not step.
		if (bBreathes)
		{
			BreathEffortDepthNow = Life.BreathEffortDepth * Settled;
		}
		const double Depth = BreathDepth * (1.0 + BreathEffortDepthNow) * FMath::SmoothStep(0.0, 1.0, BreathWeight) * 0.5 * (1.0 - FMath::Cos(Body.BreathPhase));
		// L1, the breath of a body on its chest (behaviour.breath_front): how much of the breath is the front's pose follows how far the
		// trunk's front looks at the floor, and follows it slowly: a body rolled over while it breathes changes its breath over
		// breath_front_turn_s. A breath that is only coming in takes the share the body lies by at once (nothing of it shows yet), and a
		// breath that is going, as the body leaves the floor, goes as the pose it was. Nothing of this while the switch is 0 and no share
		// is left: the breath is poses.breath alone, as before.
		if (Life.BreathFront > 0.0 || BreathFrontShare > 0.0)
		{
			if (bBreathes)
			{
				double Wanted = 0.0;
				const FVector Front = Body.TrunkForward();
				if (Life.BreathFront > 0.0 && !Front.IsZero())
				{
					const double DownDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-Front.Z, -1.0, 1.0)));
					Wanted = Life.BreathFront * (Life.BreathFrontFullDeg > Life.BreathFrontFromDeg ?
						FMath::SmoothStep(Life.BreathFrontFromDeg, Life.BreathFrontFullDeg, DownDeg) : (DownDeg >= Life.BreathFrontFromDeg ? 1.0 : 0.0));
				}
				if (Depth <= 0.0 || Life.BreathFrontTurnS <= 0.0)
				{
					BreathFrontShare = Wanted;
				}
				else
				{
					const double MostStep = StepS / Life.BreathFrontTurnS;
					BreathFrontShare += FMath::Clamp(Wanted - BreathFrontShare, -MostStep, MostStep);
				}
			}
			else if (Depth <= 0.0)
			{
				BreathFrontShare = 0.0;
			}
			if (Depth > 0.0)
			{
				Body.BehaviourView.BreathFrontMax = FMath::Max(Body.BehaviourView.BreathFrontMax, BreathFrontShare);
			}
		}
		// Decision 204 (behaviour.breath_sit): a body that sits slumped against something breathes by its shoulders, chest and head, by how
		// upright its trunk (the pelvis to the neck) is; followed as the front's share is. Nothing while the switch is 0 and no share is left.
		if (Life.BreathSit > 0.0 || BreathSitShare > 0.0)
		{
			if (bBreathes)
			{
				double Wanted = 0.0;
				const FSandboxSensedBody* PelvisNow = Body.SenseBody(FName(TEXT("pelvis")));
				const FSandboxSensedBody* NeckNow = Body.SenseBody(FName(TEXT("neck_01")));
				if (Life.BreathSit > 0.0 && PelvisNow && PelvisNow->IsValidBodyInstance() && NeckNow && NeckNow->IsValidBodyInstance())
				{
					const FVector Line = (NeckNow->GetUnrealWorldTransform().GetLocation() - PelvisNow->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
					const double FromUpDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Line.Z, -1.0, 1.0)));
					Wanted = Life.BreathSit * (Life.BreathSitFromDeg > Life.BreathSitFullDeg ?
						1.0 - FMath::SmoothStep(Life.BreathSitFullDeg, Life.BreathSitFromDeg, FromUpDeg) : (FromUpDeg <= Life.BreathSitFullDeg ? 1.0 : 0.0));
				}
				if (Depth <= 0.0 || Life.BreathFrontTurnS <= 0.0)
				{
					BreathSitShare = Wanted;
				}
				else
				{
					const double MostStep = StepS / Life.BreathFrontTurnS;
					BreathSitShare += FMath::Clamp(Wanted - BreathSitShare, -MostStep, MostStep);
				}
			}
			else if (Depth <= 0.0)
			{
				BreathSitShare = 0.0;
			}
			if (Depth > 0.0)
			{
				Body.BehaviourView.BreathSitMax = FMath::Max(Body.BehaviourView.BreathSitMax, BreathSitShare);
			}
		}
		if (BreathWeight <= 0.0 && !bBreathes)
		{
			// Gone: the next breath starts from a breath out, and its clock from the tick it comes back in.
			Body.BreathPhase = 0.0;
			BreathLastS = -1.0;
		}
		if (Depth > 0.0)
		{
			const auto LayOn = [this, &Turns](const FSandboxPose& Pose, double Share)
			{
				TArray<FSandboxPoseTurn> In;
				Body.PoseRig.BuildTurns(Pose, Share, In);
				for (const FSandboxPoseTurn& Each : In)
				{
					MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
				}
			};
			// (Decision 204: the sitting body's share comes out of the plain breath's, never out of the front's.)
			const double SitShare = FMath::Clamp(FMath::Min(BreathSitShare, 1.0 - BreathFrontShare), 0.0, 1.0);
			if (BreathFrontShare <= 0.0 && SitShare <= 0.0)
			{
				LayOn(Body.Tuning.Poses.Breath, Depth);
			}
			else
			{
				if (BreathFrontShare + SitShare < 1.0)
				{
					LayOn(Body.Tuning.Poses.Breath, Depth * (1.0 - BreathFrontShare - SitShare));
				}
				if (BreathFrontShare > 0.0)
				{
					LayOn(Body.Tuning.Poses.BreathFront, Depth * BreathFrontShare);
				}
				if (SitShare > 0.0)
				{
					LayOn(Body.Tuning.Poses.BreathSit, Depth * SitShare);
				}
			}
		}
	}
	// Audit 10 (life.stir): an upright body that was struck, fell or got up a moment ago breathes with its chest and shoulders and
	// stands a little bent, by as much of the stir as it shows now (UpdateStir). Nothing at all while none is shown.
	if (Body.Stir)
	{
		TArray<FSandboxPoseAsk, TInlineAllocator<2>> Asks;
		Body.Stir->PoseAsks(Asks);
		for (const FSandboxPoseAsk& Ask : Asks)
		{
			if (Ask.Share <= 0.0)
			{
				continue;
			}
			TArray<FSandboxPoseTurn> In;
			Body.PoseRig.BuildTurns(*Ask.Pose, Ask.Share, In);
			for (const FSandboxPoseTurn& Each : In)
			{
				MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
			}
		}
	}
	// Decision 371 (life.hurt_leg_bend): the trunk bent to a hurt thigh while the hand lies on it (UpdateHurtLeg).
	if (Body.HurtLeg->BendShare > 0.0 && Body.Tuning.Life.HurtLegBend > 0.0)
	{
		TArray<FSandboxPoseTurn> In;
		// (Written for the left thigh.)
		Body.PoseRig.BuildTurns(Body.HurtLeg->BendSide == 1 ? FSandboxPoseTuning::Mirrored(Body.Tuning.Poses.HurtThigh) : Body.Tuning.Poses.HurtThigh,
			Body.Tuning.Life.HurtLegBend * FMath::SmoothStep(0.0, 1.0, Body.HurtLeg->BendShare), In);
		for (const FSandboxPoseTurn& Each : In)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// Decision 501 (behaviour.face_hold_stoop): the trunk bent forward while a hand holds the face (the stoop pose, by the share).
	if (Body.FaceHold->StoopShare > 0.0 && Body.Tuning.Behaviour.FaceHoldStoop > 0.0)
	{
		TArray<FSandboxPoseTurn> In;
		// (Decision 505, behaviour.face_hold_stoop_neck: the neck by a share of its own.)
		FSandboxPose Stoop = Body.Tuning.Poses.Stoop;
		for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
		{
			if (FCString::Strcmp(SandboxPoseJoints[Joint], TEXT("neck_01")) == 0)
			{
				Stoop.Joints[Joint].Swing1Deg *= Body.Tuning.Behaviour.FaceHoldStoopNeck;
				Stoop.Joints[Joint].Swing2Deg *= Body.Tuning.Behaviour.FaceHoldStoopNeck;
				Stoop.Joints[Joint].TwistDeg *= Body.Tuning.Behaviour.FaceHoldStoopNeck;
			}
		}
		Body.PoseRig.BuildTurns(Stoop, Body.Tuning.Behaviour.FaceHoldStoop * FMath::SmoothStep(0.0, 1.0, Body.FaceHold->StoopShare), In);
		for (const FSandboxPoseTurn& Each : In)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// Decision 441 (reactions.knee_give_bend_deg): a knee that gives to a blow from behind is asked to fold, the hip half as far,
	// fading as its strength comes back (KneeGiveScale's time).
	if (Body.Tuning.Reactions.KneeGiveBendDeg > 0.0 && Body.IsUpright())
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double LastsS = Body.Tuning.Reactions.KneeGiveS * Body.KneeGiveAmount[Side];
			const double Left = Body.KneeGiveAmount[Side] > 0.0 && LastsS > 0.0 ? FMath::Clamp(1.0 - (Body.ElapsedS - Body.KneeGiveS[Side]) / LastsS, 0.0, 1.0) : 0.0;
			if (Left <= 0.0)
			{
				KneeFoldShown[Side] = 0.0;
				continue;
			}
			FSandboxPose Fold;
			const int32 CalfJoint = Body.BoneTable.Of(Body.CalfBoneName[Side]).PoseJoint;
			const int32 ThighJoint = Body.BoneTable.Of(Body.ThighBoneName[Side]).PoseJoint;
			for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
			{
				if (Joint == CalfJoint)
				{
					Fold.Joints[Joint].Swing1Deg = Body.Tuning.Reactions.KneeGiveBendDeg;
				}
				else if (Joint == ThighJoint)
				{
					Fold.Joints[Joint].Swing1Deg = 0.5 * Body.Tuning.Reactions.KneeGiveBendDeg;
				}
			}
			// Brought in over a reflex's time, not in a frame (pose turns reach the muscles unblended): the fold shown rises at most
			// 1/FoldInS a second, so a give renewed by a second blow goes on from the fold it has (timed from the give's start, the
			// fold went to nothing in a frame and came back; the review of 7 December). Fixed: the knee's own give is at once, and the
			// fold follows it as a person's knee does under the weight.
			constexpr double FoldInS = 0.12;
			const double FrameS = KneeFoldAtS >= 0.0 ? FMath::Max(Body.ElapsedS - KneeFoldAtS, 0.0) : 0.0;
			KneeFoldShown[Side] = FMath::Min(Left, KneeFoldShown[Side] + FrameS / FoldInS);
			TArray<FSandboxPoseTurn> In;
			Body.PoseRig.BuildTurns(Fold, FMath::SmoothStep(0.0, 1.0, KneeFoldShown[Side]), In);
			for (const FSandboxPoseTurn& Each : In)
			{
				MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
			}
		}
	}
	else
	{
		KneeFoldShown[0] = KneeFoldShown[1] = 0.0;
	}
	KneeFoldAtS = Body.ElapsedS;
	// Decision 435 (life.cover_peek): over a peek the head's cover gives up its bow of the neck, so that the look toward the player
	// (let past the gaze's bounds, AskGazeToward) starts from a head that is not bowed: added on top, its own angle back. By the
	// peek's share alone: a peek begins only under the head's cover, and the share fades over cover_peek_in_s whatever ends it (gated
	// on the cover's pose as well, the turn was gone in a frame when a step back of the player or a command took the pose away while
	// its base pose blended out over protect_blend_s: the neck's target 40 degrees down at once; the review of 7 December).
	if (Body.Cover->PeekShare > 0.0)
	{
		FSandboxPose Unbow;
		for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
		{
			if (FCString::Strcmp(SandboxPoseJoints[Joint], TEXT("neck_01")) == 0)
			{
				const FSandboxPoseAngles& Bow = Body.Tuning.Poses.ProtectHead.Joints[Joint];
				Unbow.Joints[Joint] = FSandboxPoseAngles{ -Bow.Swing1Deg, -Bow.Swing2Deg, -Bow.TwistDeg };
			}
		}
		TArray<FSandboxPoseTurn> In;
		Body.PoseRig.BuildTurns(Unbow, FMath::SmoothStep(0.0, 1.0, Body.Cover->PeekShare), In);
		for (const FSandboxPoseTurn& Each : In)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// What the body adds for its balance and while it idles is its own, and gives way to a pose asked for from
	// outside (SetClipPose) as that pose comes in.
	const double Posed = Body.IsPosedFromOutside() ? Body.ClipWeight() : 0.0;
	if (Posed <= 0.0)
	{
		// The idle's motion, as much of it as the body carries now (UpdateIdle).
		if (Body.IdleShare > 0.0)
		{
			Body.IdleMotion.AddTurns(Body.IdleTimeS(), FMath::SmoothStep(0.0, 1.0, Body.IdleShare) * Body.Tuning.Poses.IdleWeight, Turns);
		}
		Body.Strategies->AddArmTurns(Turns);
		Body.ArmPull->AddTurns(Turns);
		Body.Strategies->AddTurns(Turns);
	}
	else if (Posed < 1.0)
	{
		TArray<FSandboxPoseTurn> Own;
		if (Body.IdleShare > 0.0)
		{
			Body.IdleMotion.AddTurns(Body.IdleTimeS(), FMath::SmoothStep(0.0, 1.0, Body.IdleShare) * Body.Tuning.Poses.IdleWeight, Own);
		}
		Body.Strategies->AddArmTurns(Own);
		Body.ArmPull->AddTurns(Own);
		Body.Strategies->AddTurns(Own);
		for (const FSandboxPoseTurn& Each : Own)
		{
			const FQuat Left = FQuat::MakeFromRotationVector(Each.Turn.ToRotationVector() * (1.0 - Posed));
			const int32 Bone = Each.MeshBoneIndex;
			MergeTurn(Turns, Bone, Left, /*bNormaliseNew*/ true);
		}
	}

	// Decision 247 (balance.clip_lead_trunk_upright): the leading clip's trunk turned back, on the first spine bone (its local turn that is the
	// world's turn about the level axis across the way).
	{
		const FQuat Upright = Body.PartBodyClips->ClipLeadUpright();
		const int32 SpineBone = Upright.Equals(FQuat::Identity) ? INDEX_NONE : Body.Mesh->GetBoneIndex(FName(TEXT("spine_01")));
		if (SpineBone != INDEX_NONE)
		{
			const FQuat BoneWorld = Body.Mesh->GetBoneQuaternion(FName(TEXT("spine_01")), EBoneSpaces::WorldSpace);
			const FQuat Local = (BoneWorld.Inverse() * Upright * BoneWorld).GetNormalized();
			MergeTurn(Turns, SpineBone, Local);
		}
	}
	// Nothing to hand over while there is no offset now and there was none before.
	if (Turns.Num() > 0 || bPoseTurnsSet)
	{
		Animation->SetTurns(Turns);
		bPoseTurnsSet = Turns.Num() > 0;
	}
}


void FSandboxBodyPose::UpdateFingers(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFingers);
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxFingerTuning& Fingers = Body.Tuning.Poses.Fingers;
	if (!Animation || !Body.FingerRig.IsValid())
	{
		return;
	}
	if (Fingers.Weight <= 0.0)
	{
		if (bFingersSet)
		{
			Animation->SetFingerTurns(TArray<FSandboxPoseTurn>());
			bFingersSet = false;
			FMemory::Memzero(FingerShare);
		}
		return;
	}
	static const FName HandBones[2] = { TEXT("hand_l"), TEXT("hand_r") };
	TArray<FSandboxPoseTurn> Turns;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// What the body does: at rest the hand is relaxed; a body that braces has it half closed; one that goes down has
		// the fingers spread; a hand that the world pushes on lies flat.
		double Goal[4] = { 1.0, 0.0, 0.0, 0.0 };
		const FSandboxSensedBody* Hand = Body.SenseBody(HandBones[Side]);
		const bool bCarries = Hand && Body.Sense.SupportImpulseNs.IsValidIndex(Hand->InstanceBodyIndex) && !Body.Sense.SupportImpulseNs[Hand->InstanceBodyIndex].IsZero();
		if (Body.PalmRun[Side].bOn)
		{
			// L3 (behaviour.palm_hold): a hand that lays its palm on a struck place has its fingers nearly flat (flat they stand
			// off a round head like a salute's).
			Goal[0] = 0.5;
			Goal[3] = 0.5;
		}
		else if (Body.States.Now == ESandboxBodyState::Falling && !Body.bHeldUp)
		{
			Goal[0] = 0.0;
			Goal[2] = 1.0;
		}
		else if (bCarries && Body.States.Now != ESandboxBodyState::Lying)
		{
			Goal[0] = 0.0;
			Goal[3] = 1.0;
		}
		else if (Body.States.Now == ESandboxBodyState::Stagger && Body.Tuning.Life.StaggerHands > 0.0)
		{
			// Audit 10 (life.stagger_hands): a body that catches its balance has its hands open and its fingers apart, as one that
			// goes down has; the half fist is the flinch's.
			Goal[0] = 1.0 - Body.Tuning.Life.StaggerHands;
			Goal[2] = Body.Tuning.Life.StaggerHands;
		}
		else if (Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger)
		{
			Goal[0] = 0.5;
			Goal[1] = 0.5;
		}
		// Decision 203: a hand the graded guard holds before the face, loosely half closed (nothing at all while it does not).
		if (Body.GradedFace[Side] > 0.0 && !Body.PalmRun[Side].bOn && Body.States.Now != ESandboxBodyState::Falling && !bCarries)
		{
			const double Closed = FMath::Clamp(Body.Tuning.Perception.GuardGradedFistShare * Body.GradedFace[Side], 0.0, 1.0);
			Goal[0] = 1.0 - Closed;
			Goal[1] = Closed;
			Goal[2] = 0.0;
			Goal[3] = 0.0;
		}
		// Toward it with a lag: no jump, whichever pose is asked for and however often that changes.
		const bool bFirst = !bFingersSet;
		const double Follow = bFirst || Fingers.BlendS <= 0.0 ? 1.0 : 1.0 - FMath::Exp(-3.0 * DeltaTime / Fingers.BlendS);
		for (int32 Pose = 0; Pose < 4; ++Pose)
		{
			FingerShare[Side][Pose] += (Goal[Pose] - FingerShare[Side][Pose]) * Follow;
		}
		const TPair<const FSandboxFingerPose*, double> Shares[] = {
			TPair<const FSandboxFingerPose*, double>(&Fingers.Rest, FingerShare[Side][0] * Fingers.Weight),
			TPair<const FSandboxFingerPose*, double>(&Fingers.Fist, FingerShare[Side][1] * Fingers.Weight),
			TPair<const FSandboxFingerPose*, double>(&Fingers.Splayed, FingerShare[Side][2] * Fingers.Weight),
			TPair<const FSandboxFingerPose*, double>(&Fingers.Flat, FingerShare[Side][3] * Fingers.Weight) };
		Body.FingerRig.BuildTurns(Side, FSandboxFingerRig::Blend(Shares), Turns);
	}
	Animation->SetFingerTurns(Turns);
	bFingersSet = true;
}


void FSandboxBodyPose::ScaleSideTurns(TArray<FSandboxPoseTurn>& Turns) const
{
	const double Scales[2] = { Body.Vary ? Body.Vary->Arm(0) : 1.0, Body.Vary ? Body.Vary->Arm(1) : 1.0 };
	if (Scales[0] == 1.0 && Scales[1] == 1.0)
	{
		return;
	}
	for (FSandboxPoseTurn& Turn : Turns)
	{
		const FSandboxBoneFacts Bone = Body.BoneTable.OfIndex(Turn.MeshBoneIndex);
		if (!Bone.bArmChain)
		{
			continue;
		}
		const double Scale = Bone.Side == 0 ? Scales[0] : Bone.Side == 1 ? Scales[1] : 1.0;
		if (Scale == 1.0)
		{
			continue;
		}
		FQuat Short = Turn.Turn;
		Short.EnforceShortestArcWith(FQuat::Identity);
		FVector Axis;
		double Angle = 0.0;
		Short.ToAxisAndAngle(Axis, Angle);
		// Fixed: past half a turn a scaled turn is the turn the other way round (the factors' ranges allow 1.9 times 2).
		constexpr double MostRad = 2.9670597283903604;
		Turn.Turn = FQuat(Axis, FMath::Min(Angle * Scale, MostRad));
	}
}


void FSandboxBodyPose::SetPalmAxes()
{
	if (bPalmAxesSet)
	{
		return;
	}
	bPalmAxesSet = true;
	// As the finger rig takes them: along the hand toward the middle finger, across the knuckles toward the thumb's side, the back of the
	// hand from the two (on the right the line across is the other way round), the palm the other way.
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const TCHAR* Suffix = Side == 0 ? TEXT("_l") : TEXT("_r");
		const int32 Hand = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("hand%s"), Suffix)));
		const int32 Middle = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("middle_01%s"), Suffix)));
		const int32 Index = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("index_01%s"), Suffix)));
		const int32 Pinky = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("pinky_01%s"), Suffix)));
		if (Hand == INDEX_NONE || Middle == INDEX_NONE || Index == INDEX_NONE || Pinky == INDEX_NONE)
		{
			continue;
		}
		const FTransform HandRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Hand);
		const FVector Along = (FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Middle).GetLocation() - HandRef.GetLocation()).GetSafeNormal();
		const FVector Across = (FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Index).GetLocation() -
			FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Pinky).GetLocation()).GetSafeNormal() * (Side == 0 ? 1.0 : -1.0);
		const FVector Back = FVector::CrossProduct(Along, Across).GetSafeNormal();
		Body.PalmLocal[Side] = HandRef.GetRotation().UnrotateVector(-Back);
		Body.HandAlongLocal[Side] = HandRef.GetRotation().UnrotateVector(Along);
		Body.HandMeshIndex[Side] = Hand;
	}
}


void FSandboxBodyPose::UpdateHeld(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHeld);
	// (getup.held_up_carry: a body getting up that the carry holds and nothing else touches is held by its own get-up, not by the
	// world: it is not taken for one held up (which gave up an attempt nearly stood, the body lifted clear of the floor by the carry).)
	// (Not one a hand holds, which is held up as before, nor one its clip lowers, which R10's step 5 lets down; the fifth reading.)
	const bool bCarried = Body.Tuning.GetUp.HeldUpCarry > 0.5 && Body.States.Now == ESandboxBodyState::GetUp && Body.Carry.GetShare() > 0.0 && Body.Sense.Holds.Num() == 0 &&
		!Body.GetUpRunner->Run.bLowering;
	const bool bTouched = Body.bWorldTouched || bCarried;
	Body.bWorldTouched = false;
	const bool bWasHeld = Body.bHeldUp;
	if (Body.IsUpright() || !Body.Sense.Balance.bValid)
	{
		Body.bHeldUp = false;
		HeldWatchS = 0.0;
		HeldLowestCm = Body.Sense.Balance.CenterOfMass.Z;
		// A body that stands again takes its stance by the state's own change of pose (EnterState).
		return;
	}
	// The floor under any part of the body, or the centre of mass lower than it has been: the fall goes on, or is
	// over on the floor. A body that swings from a hand goes up and down, but not below the lowest it has been.
	const double HeightCm = Body.Sense.Balance.CenterOfMass.Z;
	const bool bComesDown = HeightCm < HeldLowestCm - Body.Tuning.Thresholds.HeldDescentCm;
	HeldLowestCm = FMath::Min(HeldLowestCm, HeightCm);
	if (bTouched || bComesDown)
	{
		HeldWatchS = 0.0;
		Body.bHeldUp = false;
		if (bComesDown)
		{
			HeldLowestCm = HeightCm;
		}
	}
	else
	{
		HeldWatchS += DeltaTime;
		Body.bHeldUp = Body.bHeldUp || (Body.Tuning.Thresholds.HeldTimeS > 0.0 && HeldWatchS >= Body.Tuning.Thresholds.HeldTimeS - KINDA_SMALL_NUMBER);
	}
	if (Body.bHeldUp != bWasHeld)
	{
		if (!Body.bHeldUp)
		{
			Body.ChooseFallWay();
		}
		ApplyPose();
		UE_LOG(LogSandbox, Display, TEXT("Body controller: %s at %.3f s"),
			Body.bHeldUp ? TEXT("held up (nothing touched and no way down): the fall's pose is let go and the body hangs")
				: bTouched ? TEXT("no longer held up (the body touches the world): the fall's pose again") : TEXT("no longer held up (the body comes down): the fall's pose again"),
			Body.ElapsedS);
	}
}


void FSandboxBodyPose::UpdateIdle(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateIdle);
	if (!Body.IdleMotion.IsLoaded())
	{
		return;
	}
	// C22 (poses.idle.rate_wander): the clip's own clock, at a pace that wanders about 1 by two sines that never line up with the clip's
	// loop, so the stance's sway has no period; at 0 the run's time itself (IdleTimeS).
	const FSandboxPoseTuning& Poses = Body.Tuning.Poses;
	if (Poses.IdleRateWander <= 0.0)
	{
		// Switched off in a run: the clock runs on at the run's pace from where it is (back at the run's time, the clip jumped by what
		// the wander had gathered). Never switched on, it is the run's time itself.
		if (Body.bIdleClockOn)
		{
			Body.IdleClockS += DeltaTime;
		}
	}
	else
	{
		// Switched on in a run (a tuning reload): the clock starts where the clip was, not at 0.
		if (!Body.bIdleClockOn)
		{
			Body.IdleClockS = Body.ElapsedS;
			Body.bIdleClockOn = true;
		}
		const double A = Poses.IdleWanderAS > 0.0 ? FMath::Sin(UE_DOUBLE_TWO_PI * Body.ElapsedS / Poses.IdleWanderAS) : 0.0;
		const double B = Poses.IdleWanderBS > 0.0 ? FMath::Sin(UE_DOUBLE_TWO_PI * Body.ElapsedS / Poses.IdleWanderBS) : 0.0;
		Body.IdleClockS += DeltaTime * (1.0 + Poses.IdleRateWander * 0.5 * (A + B));
	}
	const double Step = Body.Tuning.Poses.BlendS > 0.0 ? DeltaTime / Body.Tuning.Poses.BlendS : 1.0;
	Body.IdleShare = FMath::Clamp(Body.IdleShare + (Body.States.Now == ESandboxBodyState::Standing ? Step : -Step), 0.0, 1.0);
	const double Weight = FMath::SmoothStep(0.0, 1.0, Body.IdleShare) * Body.Tuning.Poses.IdleSwayWeight;
	if (Weight <= 0.0)
	{
		Body.IdleSwayCm = FVector2D::ZeroVector;
		return;
	}
	// The clip's sway is in the body's own space; the body stands as its support does.
	FVector SupportLocation;
	FQuat SupportRotation;
	Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
	const FVector2D Sway = Body.IdleMotion.SwayCm(Body.IdleTimeS()) * Weight;
	const FVector World = SupportRotation.RotateVector(FVector(Sway.X, Sway.Y, 0.0));
	Body.IdleSwayCm = FVector2D(World.X, World.Y);
}


double FSandboxBodyPose::IdleDraw(FSandboxChance::EPurpose Purpose, int32& Count)
{
	// Fixed: the golden ratio's sequence, which never repeats and fills 0 to 1 evenly. A run without a seed (a scenario's) takes it
	// in place of a draw, so that it shows the idle life too and gives the same hashes every time.
	constexpr double Golden = 0.6180339887498949;
	const double Fixed = FMath::Frac(0.5 + Golden * static_cast<double>(++Count));
	return Body.Chance.Draw(Purpose, Fixed);
}

