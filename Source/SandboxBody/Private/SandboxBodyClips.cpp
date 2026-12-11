#include "SandboxBodyClips.h"
#include "SandboxBodyFeet.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyController.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxPullWalk.h"
#include "Behaviours/SandboxCarryAim.h"
#include "Behaviours/SandboxGetUp.h"
#include "SandboxBodyShared.h"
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


namespace
{
	/**
	 * Every clip this process has read, by all that its reading depends on (AQ-2): the mesh's skeleton, the physics asset's joints,
	 * the pelvis, the joints the muscles hold and the clip's own key. Read the same, a clip is the same to the bit, so a body takes
	 * what another body of the process read before it (the first get-up took 0.18 s to read its library's 36 clips). The game
	 * thread's alone.
	 */
	TMap<FString, TSharedRef<const FSandboxClipPose>>& ProcessClips()
	{
		static TMap<FString, TSharedRef<const FSandboxClipPose>> Kept;
		return Kept;
	}
}

bool FSandboxBodyClips::SetClipPose(const FString& ClipPath, double TimeS, double Rate, FString& OutError, double LeadShare)
{
	if (!Body.bLaysOwnClip && (Body.PullWalker->Run.bActive || Body.bOwnLead))
	{
		// A pose asked for from outside ends a walk the body began by itself: the clip and its lead are the asker's, with the asker's
		// values, and nothing of the walk's rules is applied to them.
		Body.PullWalker->Run = FSandboxPullWalkRun();
		Body.bOwnLead = false;
	}
	if (Body.States.Now == ESandboxBodyState::GetUp)
	{
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::PosedFromOutside, TEXT("a pose was asked for from outside"));
	}
	// A lead that goes on from one that leads now: where the clip before had the pelvis, by its frame.
	const USandboxBodyController::FClipLead Before = Body.ClipLead;
	// (A chain is the asker's to set again after this: ChainClipPose.)
	Body.ClipChain = USandboxBodyController::FClipChain();
	const double BeforeTimeS = Body.ClipHold.TimeS;
	const bool bBeforeLed = Body.IsClipLed();
	if (!HoldClip(ClipPath, TimeS, Rate, OutError))
	{
		return false;
	}
	// Found after the hold: a clip read for the first time is added to the map, which may move every clip in it.
	const FSandboxClipPose* BeforeClip = bBeforeLed ? Body.FindClip(Before.Path) : nullptr;
	Body.ClipHold.bOutside = true;
	Body.ClipLead = USandboxBodyController::FClipLead();
	FTransform BeforePelvis;
	FTransform NextPelvis;
	const FSandboxClipPose* NextClip = Body.FindClip(Body.ClipHold.Path);
	if (LeadShare > 0.0 && BeforeClip && NextClip && BeforeClip->ReachedBodyAt(Body.Tuning.Rig.Pelvis, BeforeTimeS, BeforePelvis) &&
		NextClip->ReachedBodyAt(Body.Tuning.Rig.Pelvis, Body.ClipHold.TimeS, NextPelvis))
	{
		BeforePelvis.SetLocation(BeforePelvis.GetLocation() * Before.Scale);
		const FTransform BeforeWorld = BeforePelvis * Before.Frame;
		// Turned so that the next clip's pelvis faces as the clip before had it, by the axis of the pelvis that lies flattest.
		const FVector Axes[3] = { FVector::XAxisVector, FVector::YAxisVector, FVector::ZAxisVector };
		int32 Flat = 0;
		for (int32 Axis = 1; Axis < 3; ++Axis)
		{
			if (FMath::Abs(BeforeWorld.GetRotation().RotateVector(Axes[Axis]).Z) < FMath::Abs(BeforeWorld.GetRotation().RotateVector(Axes[Flat]).Z))
			{
				Flat = Axis;
			}
		}
		const FVector BeforeWay = BeforeWorld.GetRotation().RotateVector(Axes[Flat]);
		const FVector NextWay = NextPelvis.GetRotation().RotateVector(Axes[Flat]);
		const FQuat Turn(FVector::UpVector, FMath::Atan2(BeforeWay.Y, BeforeWay.X) - FMath::Atan2(NextWay.Y, NextWay.X));
		const FVector NextAt = Turn.RotateVector(NextPelvis.GetLocation() * Before.Scale);
		const FVector BeforeAt = BeforeWorld.GetLocation();
		Body.ClipLead.bActive = true;
		Body.ClipLead.Path = Body.ClipHold.Path;
		Body.ClipLead.Scale = Before.Scale;
		Body.ClipLead.Share = LeadShare;
		// Level from the clip before, height as the frame before had it.
		Body.ClipLead.Frame = FTransform(Turn, FVector(BeforeAt.X - NextAt.X, BeforeAt.Y - NextAt.Y, Before.Frame.GetLocation().Z));
		Body.ClipLead.bContinued = true;
		UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the clip leads on from the clip before, where it had the pelvis"));
	}
	else if (LeadShare > 0.0)
	{
		// Decision 243's trial: the clip laid at the body's feet, its feet at the time asked for onto the body's, turned about the vertical.
		const FSandboxClipPose* Clip = Body.FindClip(Body.ClipHold.Path);
		const FSandboxSensedBody* BodyFeet[2] = { Body.SenseBody(Body.Tuning.Rig.FootLeft), Body.SenseBody(Body.Tuning.Rig.FootRight) };
		FTransform ClipFeet[2];
		if (Clip && BodyFeet[0] && BodyFeet[1] && Clip->ReachedBodyAt(Body.Tuning.Rig.FootLeft, Body.ClipHold.TimeS, ClipFeet[0]) &&
			Clip->ReachedBodyAt(Body.Tuning.Rig.FootRight, Body.ClipHold.TimeS, ClipFeet[1]))
		{
			const FVector BodyAt[2] = { BodyFeet[0]->GetUnrealWorldTransform().GetLocation(), BodyFeet[1]->GetUnrealWorldTransform().GetLocation() };
			// The sample's actor is taller than this body: the clip's places are scaled by the pelvis's height over the feet.
			const FSandboxSensedBody* BodyPelvis = Body.SenseBody(Body.Tuning.Rig.Pelvis);
			FTransform ClipPelvis;
			double Scale = 1.0;
			const bool bPelvisReached = BodyPelvis && Clip->ReachedBodyAt(Body.Tuning.Rig.Pelvis, Body.ClipHold.TimeS, ClipPelvis);
			if (bPelvisReached)
			{
				const double BodyHigh = BodyPelvis->GetUnrealWorldTransform().GetLocation().Z - 0.5 * (BodyAt[0].Z + BodyAt[1].Z);
				const double ClipHigh = ClipPelvis.GetLocation().Z - 0.5 * (ClipFeet[0].GetLocation().Z + ClipFeet[1].GetLocation().Z);
				Scale = Body.LeadValues().Scale > 0.5 && ClipHigh > 1.0 ? FMath::Clamp(BodyHigh / ClipHigh, 0.5, 1.5) : 1.0;
			}
			const FVector ClipAt[2] = { ClipFeet[0].GetLocation() * Scale, ClipFeet[1].GetLocation() * Scale };
			// Turned by the pelvis (the clip's is this body's pelvis as the clip turns it): the pelvis's axis that lies flattest. (By the
			// feet, a clip whose feet do not stand side by side was laid 46 degrees off.)
			double Yaw = 0.0;
			if (bPelvisReached)
			{
				const FQuat BodyTurn = BodyPelvis->GetUnrealWorldTransform().GetRotation();
				const FQuat ClipTurn = ClipPelvis.GetRotation();
				const FVector Axes[3] = { FVector::XAxisVector, FVector::YAxisVector, FVector::ZAxisVector };
				int32 Flat = 0;
				for (int32 Axis = 1; Axis < 3; ++Axis)
				{
					if (FMath::Abs(BodyTurn.RotateVector(Axes[Axis]).Z) < FMath::Abs(BodyTurn.RotateVector(Axes[Flat]).Z))
					{
						Flat = Axis;
					}
				}
				const FVector BodyWay = BodyTurn.RotateVector(Axes[Flat]);
				const FVector ClipWay = ClipTurn.RotateVector(Axes[Flat]);
				Yaw = FMath::Atan2(BodyWay.Y, BodyWay.X) - FMath::Atan2(ClipWay.Y, ClipWay.X);
			}
			// R4's steps every way (balance.clip_lead_lay_facing): turned so that the clip's own facing, +y of the sample's root, is the body's,
			// not its pelvis onto the body's (the sample's stances turn the pelvis from the facing: the neutral set's by 15.6 degrees, which sent
			// a step to the left 15.6 degrees off its way).
			// (A pull's walk: by the facing that lays the clip's way along the pull, OwnLayFacing.)
			if (Body.Tuning.Balance.ClipLeadLayFacing > 0.5 || !Body.OwnLayFacing.IsZero())
			{
				const double ByPelvisDeg = FMath::RadiansToDegrees(Yaw);
				const FVector Facing = !Body.OwnLayFacing.IsZero() ? Body.OwnLayFacing : BodyFacing();
				Yaw = FMath::Atan2(Facing.Y, Facing.X) - FMath::Atan2(1.0, 0.0);
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the clip is turned by the body's facing, %.1f degrees (by the pelvis it would be %.1f)"),
					FMath::RadiansToDegrees(Yaw), ByPelvisDeg);
			}
			const FQuat Turn(FVector::UpVector, Yaw);
			const FVector BodyMiddle = 0.5 * (BodyAt[0] + BodyAt[1]);
			const FVector ClipMiddle = Turn.RotateVector(0.5 * (ClipAt[0] + ClipAt[1]));
			FVector Shift = BodyMiddle - ClipMiddle;
			// Decision 244's trial (balance.clip_lead_lay_by_stance): by the foot that stands, along the floor; the height as by the middle.
			if (Body.LeadValues().LayByStance > 0.5)
			{
				double Moves[2] = { 0.0, 0.0 };
				for (int32 Side = 0; Side < 2; ++Side)
				{
					FTransform Later;
					if (Clip->ReachedBodyAt(Side == 0 ? Body.Tuning.Rig.FootLeft : Body.Tuning.Rig.FootRight, Body.ClipHold.TimeS + 0.3, Later))
					{
						Moves[Side] = FVector::Dist2D(Later.GetLocation(), ClipFeet[Side].GetLocation());
					}
				}
				const int32 Stance = Moves[0] <= Moves[1] ? 0 : 1;
				const FVector ClipStance = Turn.RotateVector(ClipAt[Stance]);
				Shift = FVector(BodyAt[Stance].X - ClipStance.X, BodyAt[Stance].Y - ClipStance.Y, Shift.Z);
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the clip is laid by its %s foot, which stands (the other moves %.1f cm in its first 0.3 s)"),
					Stance == 0 ? TEXT("left") : TEXT("right"), Moves[1 - Stance]);
			}
			// R4's steps every way (balance.clip_lead_lay_pelvis): along the floor by the pelvis, the clip's over the body's; the height as before.
			// (The feet the clip has down stay where the body's stand, clip_lead_feet_own.)
			if (Body.LeadValues().LayPelvis > 0.5 && bPelvisReached)
			{
				const FVector BodyPelvisAt = BodyPelvis->GetUnrealWorldTransform().GetLocation();
				const FVector ClipPelvisAt = Turn.RotateVector(ClipPelvis.GetLocation() * Scale);
				const FVector ByFeet = Shift;
				Shift = FVector(BodyPelvisAt.X - ClipPelvisAt.X, BodyPelvisAt.Y - ClipPelvisAt.Y, Shift.Z);
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the clip is laid by its pelvis, %.1f cm along the floor from where its feet would lay it"),
					FVector::Dist2D(Shift, ByFeet));
			}
			Body.ClipLead.bActive = true;
			Body.ClipLead.Path = Body.ClipHold.Path;
			Body.ClipLead.Frame = FTransform(Turn, Shift);
			Body.ClipLead.Share = LeadShare;
			Body.ClipLead.Scale = Scale;
			// The legs are the clip's: the feet's placements, laid over the pose after it, are let go.
			Body.PartBodyFeet->ReleaseFootTargets();
			// (Read only: the clip's feet and pelvis over its length, in its own space, for choosing where two clips join.)
			for (double At = 0.0; At <= Clip->GetLengthS() + 1.0e-6; At += 0.05)
			{
				FTransform L, R, P, Top;
				if (Clip->ReachedBodyAt(Body.Tuning.Rig.FootLeft, At, L) && Clip->ReachedBodyAt(Body.Tuning.Rig.FootRight, At, R) && Clip->ReachedBodyAt(Body.Tuning.Rig.Pelvis, At, P) &&
					Clip->ReachedBodyAt(Body.Tuning.Rig.Chest, At, Top))
				{
					// (Decision 247, read only: the trunk's lean from the vertical, the pelvis to the chest, along the clip's way +y, degrees.)
					const FVector Trunk = Top.GetLocation() - P.GetLocation();
					const double LeanDeg = FMath::RadiansToDegrees(FMath::Atan2(Trunk.Y, Trunk.Z));
					// (Decision 246, read only: each foot's tilt from how the body's own foot is turned now, standing flat: the angle of the
					// foot's turn about a level axis, degrees, + toe up. The clip's frame turns about the vertical only.)
					double Tilt[2] = { 0.0, 0.0 };
					for (int32 Side = 0; Side < 2; ++Side)
					{
						const FSandboxSensedBody* Own = BodyFeet[Side];
						const FQuat Clipped = Turn * (Side == 0 ? L : R).GetRotation();
						const FQuat Delta = Clipped * Own->GetUnrealWorldTransform().GetRotation().Inverse();
						FQuat Level;
						FQuat Twist;
						Delta.ToSwingTwist(FVector::UpVector, Level, Twist);
						// (The body faces +y.)
						const FVector Moved = Level.RotateVector(FVector::YAxisVector);
						Tilt[Side] = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Moved.Z, -1.0, 1.0)));
					}
					UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: clip at %.2f s: left foot (%.1f, %.1f, %.1f), right foot (%.1f, %.1f, %.1f), pelvis (%.1f, %.1f, %.1f); tilts %+.1f and %+.1f; trunk %+.1f"), At,
						L.GetLocation().X, L.GetLocation().Y, L.GetLocation().Z, R.GetLocation().X, R.GetLocation().Y, R.GetLocation().Z,
						P.GetLocation().X, P.GetLocation().Y, P.GetLocation().Z, Tilt[0], Tilt[1], LeanDeg);
				}
			}
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the clip leads the body, laid at its feet turned by %.1f degrees and scaled by %.3f, up to %.2f of the carry"),
				FMath::RadiansToDegrees(Yaw), Scale, LeadShare);
		}
		else
		{
			UE_LOG(LogSandbox, Warning, TEXT("SensedBody controller: the clip cannot lead the body: its feet or the body's are not found"));
		}
	}
	return true;
}


TSharedPtr<const FSandboxClipPose> FSandboxBodyClips::ProcessClip(const FString& Path, const FString& Key, bool bMirror, FString& OutError) const
{
	SANDBOX_SCOPE(ReadClip);
	// Every joint the muscles hold. The body of the head takes the head's own orientation; arms and legs point
	// where the clip's point.
	TArray<FSandboxClipJoint> Joints;
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	static const FName HeadBone(TEXT("head"));
	for (const USandboxBodyController::FMuscle& Muscle : Body.Muscles)
	{
		FSandboxClipJoint& Joint = Joints.AddDefaulted_GetRef();
		Joint.ChildBone = Muscle.ChildBone;
		Joint.ParentBone = Muscle.ParentBone;
		Joint.bAlignDirection = Muscle.Group == ESandboxMuscleGroup::Arms || Muscle.Group == ESandboxMuscleGroup::Legs;
		if (Muscle.ChildBone == Body.Tuning.Rig.Head && Muscle.ChildBone != HeadBone)
		{
			// Only a head bone that this body carries: below its bone, with no body of its own.
			for (int32 Bone = Skeleton.FindBoneIndex(HeadBone); Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
			{
				const FName Name = Skeleton.GetBoneName(Bone);
				if (Name == Muscle.ChildBone)
				{
					Joint.OrientationBone = HeadBone;
					break;
				}
				if (Body.Mesh->GetBodyInstance(Name))
				{
					break;
				}
			}
		}
	}
	TStringBuilder<1024> CacheKey;
	CacheKey << GetPathNameSafe(Body.Mesh->GetSkeletalMeshAsset()) << TEXT("|") << GetPathNameSafe(Body.Mesh->GetPhysicsAsset()) << TEXT("|")
		<< Body.Tuning.Rig.Pelvis << TEXT("|") << Key << TEXT("|");
	for (const FSandboxClipJoint& Joint : Joints)
	{
		CacheKey << Joint.ChildBone << TEXT(",") << Joint.ParentBone << TEXT(",") << Joint.OrientationBone << TEXT(",") << (Joint.bAlignDirection ? TEXT("1") : TEXT("0")) << TEXT(";");
	}
	const FString CacheName(CacheKey.ToView());
	if (const TSharedRef<const FSandboxClipPose>* Kept = ProcessClips().Find(CacheName))
	{
		return *Kept;
	}
	const UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *Path);
	if (!Sequence)
	{
		OutError = FString::Printf(TEXT("no animation at '%s' (the clips of Epic's Game Animation Sample come with Tools\\fetch-sample-anims.ps1)"), *Path);
		return nullptr;
	}
	FSandboxClipPose Clip;
	if (!Clip.Load(Sequence, Body.Mesh, Body.Tuning.Rig.Pelvis, Joints, OutError, bMirror))
	{
		return nullptr;
	}
	UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: clip '%s' read, %d keys over %.2f s"), *Key, Clip.GetKeyCount(), Clip.GetLengthS());
	const TSharedRef<const FSandboxClipPose> Made = MakeShared<const FSandboxClipPose>(MoveTemp(Clip));
	ProcessClips().Add(CacheName, Made);
	return Made;
}


const FSandboxClipPose* FSandboxBodyClips::FindOrReadClip(const FString& ClipPath, FString& OutPath, FString& OutError)
{
	USandboxAnimInstance* Animation = Body.bStarted ? Body.AnimInstance() : nullptr;
	if (!Animation)
	{
		OutError = TEXT("The body is not started, or its mesh has no sandbox animation instance");
		return nullptr;
	}
	FString Path;
	FString Key;
	bool bMirror = false;
	Body.ClipPathOf(ClipPath, Path, Key, bMirror);
	if (!Body.Clips.Contains(Key))
	{
		const TSharedPtr<const FSandboxClipPose> Clip = ProcessClip(Path, Key, bMirror, OutError);
		if (!Clip)
		{
			return nullptr;
		}
		Body.Clips.Add(Key, Clip.ToSharedRef());
	}
	OutPath = Key;
	return Body.FindClip(Key);
}


void FSandboxBodyClips::WarmClips()
{
	// AQ-2: the clips the get-up's library reads, read now into the process's clips (and not into this body's: the body takes them
	// when it first asks, as before), so that the first get-up does not stop for them. Read here as ReadMotionSpec reads it; a spec
	// that cannot be read is told of by the first get-up, as before.
	SANDBOX_SCOPE(WarmClips);
	const FString File = FPaths::IsRelative(Body.Tuning.Motion.Library) ? FPaths::Combine(FPaths::ProjectDir(), Body.Tuning.Motion.Library) : Body.Tuning.Motion.Library;
	FSandboxMotionSpec Spec;
	FString Error;
	if (!FSandboxMotionSpec::Read(File, Spec, Error))
	{
		return;
	}
	int32 Read = 0;
	for (int32 ClipIndex = 0; ClipIndex < Spec.Clips.Num(); ++ClipIndex)
	{
		for (int32 Mirrored = 0; Mirrored < (Spec.Clips[ClipIndex].bMirror ? 2 : 1); ++Mirrored)
		{
			FString Path;
			FString Key;
			bool bMirror = false;
			Body.ClipPathOf(Spec.KeyOf(ClipIndex, Mirrored != 0), Path, Key, bMirror);
			Read += ProcessClip(Path, Key, bMirror, Error) ? 1 : 0;
		}
	}
	UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: %d clips of the get-up's library at hand"), Read);
}


const FSandboxClipPose* FSandboxBodyClips::ReadClip(const FString& ClipPath, FString& OutError)
{
	FString Path;
	return FindOrReadClip(ClipPath, Path, OutError);
}


bool FSandboxBodyClips::HoldClip(const FString& ClipPath, double TimeS, double Rate, FString& OutError)
{
	SANDBOX_SCOPE(HoldClip);
	FString Path;
	const FSandboxClipPose* Read = FindOrReadClip(ClipPath, Path, OutError);
	if (!Read)
	{
		return false;
	}
	const FSandboxClipPose& Clip = *Read;
	if (!Body.ClipHold.Path.IsEmpty() && Body.ClipHold.Last.Num() > 0)
	{
		// From the clip pose the target has now, so that it does not jump.
		Body.ClipHold.From = Body.ClipHold.Last;
		Body.ClipHold.FromPart.Reset();
		Body.ClipHold.FromPelvis = Body.ClipHold.LastPelvis;
		Body.ClipHold.CrossShare = 0.0;
	}
	else
	{
		Body.ClipHold = USandboxBodyController::FClipHold();
	}
	Body.ClipHold.Path = Path;
	Body.ClipHold.TimeS = FMath::Clamp(TimeS, 0.0, Clip.GetLengthS());
	Body.ClipHold.Rate = Rate;
	Body.ClipHold.CrossS = 0.0;
	Body.ClipHold.bReleased = false;
	Body.ClipHold.bOutside = false;
	if (Body.ClipHold.CrossShare >= 1.0)
	{
		Body.ClipHold.LastPelvis = Clip.PelvisAt(Body.ClipHold.TimeS);
	}
	UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the pose of clip '%s' at %.2f s is asked for at %.3f s (rate %.2f)"), *Path, Body.ClipHold.TimeS, Body.ElapsedS, Rate);
	return true;
}


void FSandboxBodyClips::ChainClipPose(const FString& ThenPath, double LeaveS, double FromS, bool bReleaseAtEnd)
{
	Body.ClipChain.Path = ThenPath;
	Body.ClipChain.LeaveS = LeaveS;
	Body.ClipChain.FromS = FromS;
	Body.ClipChain.bReleaseAtEnd = bReleaseAtEnd;
}


void FSandboxBodyClips::ReleaseClipPose()
{
	Body.ClipChain = USandboxBodyController::FClipChain();
	if (Body.ClipLead.bActive)
	{
		// Decision 243's trial: the body stands where the clip led it: its feet placed where they are, and the assist's anchors planted
		// there anew at the next tick (as after a step, FollowSupport), not left where the body stood before the clip.
		Body.ClipLead.bActive = false;
		Body.bPlacingAfterLead = !Body.bLeadDroppedEarly;
		for (int32 Each = 0; Each < 2; ++Each)
		{
			Body.PartBodyFeet->PlaceFoot(Each, USandboxBodyController::EPlacement::Planted, Body.PartBodyFeet->FlatFootPoint(Each), USandboxBodyController::EFrame::Anchor, Body.Tuning.Balance.AnchorFollowS);
		}
		Body.bPlacingAfterLead = false;
		// The anchors where the body stands now, as a body that stands after a stagger has them (EnterState).
		if (Body.IsUpright())
		{
			Body.bClipLeadEnding = true;
			Body.PartBodyStateFlow->EnterState(ESandboxBodyState::Standing, TEXT("the clip's lead ends; the feet are planted where they stand"));
			Body.bClipLeadEnding = false;
		}
	}
	if (!Body.ClipHold.Path.IsEmpty() && !Body.ClipHold.bReleased)
	{
		Body.ClipHold.bReleased = true;
		Body.ClipHold.Rate = 0.0;
		// Decision 436 (balance.pull_walk_turn_fade_s): a turned walk's clip, let go, fades over a time of its own. Over poses.blend_s's
		// 0.4 s, from a step set down or dropped behind a hand that holds on, the leg's placement bent a knee the other way for three
		// frames as the layer came down through a third of its weight (calf_r 28, then -30, then 36 degrees): a thigh's or a foot's
		// command jumped 520 to 616 N*m in 10 of 26 pulls to a side that stopped.
		Body.ClipHold.FadeS = (Body.PullWalker->Run.bTurned || Body.bTurnedRelease) && Body.Tuning.Balance.PullWalkTurnFadeS > 0.0 ? FMath::Max(Body.Tuning.Poses.BlendS, Body.Tuning.Balance.PullWalkTurnFadeS) : 0.0;
		// L6 (getup.start_order): a layer let go in the middle of a start that crosses part by part goes on from the pose it
		// handed over last, by one share and at the start's own pace. (Switched from each part's share to one share of the
		// same cross, the trunk's target stepped back and the legs' forward by up to 0.43 of the way in one frame; and at the
		// ordered start's longer pace an attempt given up at its first tick left the body lying exactly as it had, the matcher
		// chose the same start, and it was given up again: 30 such attempts on three seeds for 6.)
		if (Body.ClipHold.FromPart.Num() > 0 && Body.ClipHold.CrossShare < 1.0)
		{
			// (Last is this cross's own or empty: the ordered start empties it. Given up before a pose was handed over, the
			// layer goes on from the body's own pose, as it began.)
			if (Body.ClipHold.Last.Num() == Body.ClipHold.From.Num())
			{
				Body.ClipHold.From = Body.ClipHold.Last;
				Body.ClipHold.FromPelvis = Body.ClipHold.LastPelvis;
				Body.ClipHold.CrossShare = 0.0;
			}
			Body.ClipHold.CrossS = Body.Tuning.GetUp.StartBlendS;
		}
		Body.ClipHold.FromPart.Reset();
		UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the clip's pose is let go at %.3f s"), Body.ElapsedS);
	}
}


void FSandboxBodyClips::DropClipLead(const FString& Why)
{
	if (!Body.IsClipLed())
	{
		return;
	}
	++Body.ClipLeadDrops;
	Body.ClipLeadLastDropS = Body.ElapsedS;
	if (Body.ClipLeadDroppedS < 0.0)
	{
		Body.ClipLeadDroppedS = Body.ElapsedS;
	}
	UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the clip's lead is dropped at %.3f s, the body its own: %s"), Body.ElapsedS, *Why);
	// The world's pull goes in this tick (a hit takes authority away at once: the authority rule), not over the release's clock: what the
	// hits leave of the share is nothing, and it does not come back while the pull fades (FSandboxCarryAim::Update).
	Body.HitFree = FMath::Min(Body.HitFree, 0.0);
	// As at a lead's end: the feet planted where they stand, the body stood anew where it is (the assist anchored there), the clip's pose let
	// go over poses.blend_s from where it was.
	ReleaseClipPose();
	// The body judges its balance again in this tick: the pose that fades is no longer one asked for from outside (UpdateState).
	Body.ClipHold.bOutside = false;
}


int32 FSandboxBodyClips::ClipSwingingFoot() const
{
	const FSandboxClipPose* Clip = Body.IsClipLed() ? Body.FindClip(Body.ClipLead.Path) : nullptr;
	if (!Clip)
	{
		return INDEX_NONE;
	}
	constexpr double BackS = 1.0 / 30.0;
	const FName FootBones[2] = { Body.Tuning.Rig.FootLeft, Body.Tuning.Rig.FootRight };
	int32 Fastest = INDEX_NONE;
	double FastestMps = Body.Tuning.Balance.ClipLeadPlantMps;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FTransform Now;
		FTransform Before;
		if (Clip->ReachedBodyAt(FootBones[Side], Body.ClipHold.TimeS, Now) && Clip->ReachedBodyAt(FootBones[Side], FMath::Max(Body.ClipHold.TimeS - BackS, 0.0), Before))
		{
			const double SpeedMps = FVector::Dist2D(Now.GetLocation(), Before.GetLocation()) * Body.ClipLead.Scale * 0.01 / BackS;
			if (SpeedMps >= FastestMps)
			{
				Fastest = Side;
				FastestMps = SpeedMps;
			}
		}
	}
	return Fastest;
}


bool FSandboxBodyClips::GetClipPose(FString& OutClipPath, double& OutTimeS, double& OutWeight) const
{
	OutClipPath = Body.ClipHold.Path;
	OutTimeS = Body.ClipHold.TimeS;
	OutWeight = Body.ClipWeight();
	return !Body.ClipHold.Path.IsEmpty();
}


bool FSandboxBodyClips::GetClipPelvis(FTransform& OutPelvis, double& OutWeight) const
{
	OutPelvis = Body.ClipHold.LastPelvis;
	OutWeight = Body.ClipWeight();
	return !Body.ClipHold.Path.IsEmpty();
}


void FSandboxBodyClips::UpdateClipPose(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateClipPose);
	if (Body.ClipHold.Path.IsEmpty())
	{
		return;
	}
	// Decision 244's trial (ChainClipPose): the next clip leads on where this one is left; the chain's last is let go at its end.
	if (Body.IsClipLed() && !Body.ClipChain.Path.IsEmpty() && Body.ClipHold.TimeS >= Body.ClipChain.LeaveS - 1.0e-6)
	{
		const FString Next = Body.ClipChain.Path;
		const bool bRelease = Body.ClipChain.bReleaseAtEnd;
		const double Rate = Body.ClipHold.Rate;
		// (Decision 274: a step the lead finishes after a hit is finished in the next clip as well.)
		const int32 FinishSide = Body.ClipLead.FinishSide;
		const double FinishUntilS = Body.ClipLead.FinishUntilS;
		const bool bFinishToStop = Body.ClipLead.bFinishToStop;
		FString Error;
		Body.ClipChain.Path.Reset();
		// (The chain's next clip is asked for by whoever chained it: not an ask from outside.)
		TGuardValue<bool> OwnClip(Body.bLaysOwnClip, true);
		if (!SetClipPose(Next, Body.ClipChain.FromS, Rate, Error, Body.ClipLead.Share))
		{
			UE_LOG(LogSandbox, Warning, TEXT("SensedBody controller: the next clip of the chain cannot lead: %s"), *Error);
		}
		Body.ClipLead.FinishSide = FinishSide;
		Body.ClipLead.FinishUntilS = FinishUntilS;
		Body.ClipLead.bFinishToStop = bFinishToStop;
		Body.ClipChain.bReleaseAtEnd = bRelease;
	}
	else if (Body.IsClipLed() && Body.ClipChain.Path.IsEmpty() && Body.ClipChain.bReleaseAtEnd)
	{
		const FSandboxClipPose* Ending = Body.FindClip(Body.ClipHold.Path);
		if (Ending && Body.ClipHold.TimeS >= Ending->GetLengthS() - 1.0e-6)
		{
			ReleaseClipPose();
		}
	}
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxClipPose* Clip = Body.FindClip(Body.ClipHold.Path);
	if (!Animation || !Clip)
	{
		Body.ClipHold = USandboxBodyController::FClipHold();
		return;
	}
	const double Step = Body.Tuning.Poses.BlendS > 0.0 ? DeltaTime / Body.Tuning.Poses.BlendS : 1.0;
	const double OutStep = Body.ClipHold.bReleased && Body.ClipHold.FadeS > 0.0 ? DeltaTime / Body.ClipHold.FadeS : Step;
	Body.ClipHold.Share = FMath::Clamp(Body.ClipHold.Share + (Body.ClipHold.bReleased ? -OutStep : Step), 0.0, 1.0);
	Body.ClipHold.CrossShare = FMath::Min(Body.ClipHold.CrossShare + (Body.ClipHold.CrossS > 0.0 ? DeltaTime / Body.ClipHold.CrossS : Step), 1.0);
	if (Body.ClipHold.bReleased && Body.ClipHold.Share <= 0.0)
	{
		Animation->SetLayer(TArray<FSandboxPoseBone>(), 0.0);
		Body.ClipHold = USandboxBodyController::FClipHold();
		return;
	}
	Body.ClipHold.TimeS = FMath::Clamp(Body.ClipHold.TimeS + Body.ClipHold.Rate * DeltaTime * ClipLeadPace(DeltaTime), 0.0, Clip->GetLengthS());
	TArray<FSandboxPoseBone> Bones;
	Clip->Evaluate(Body.ClipHold.TimeS, Bones);
	Body.ClipHold.LastPelvis = Clip->PelvisAt(Body.ClipHold.TimeS);
	if (Body.ClipHold.CrossShare < 1.0 && Body.ClipHold.From.Num() == Bones.Num())
	{
		// L6 (getup.start_order): a get-up's start crosses part by part, each part by its own share; the pelvis with the trunk.
		// (A layer that is let go has no parts: ReleaseClipPose.)
		const bool bByPart = Body.ClipHold.FromPart.Num() == Bones.Num();
		const double Over = bByPart ? StartPartOver(0) : FMath::SmoothStep(0.0, 1.0, Body.ClipHold.CrossShare);
		Body.ClipHold.LastPelvis = FTransform(FQuat::Slerp(Body.ClipHold.FromPelvis.GetRotation(), Body.ClipHold.LastPelvis.GetRotation(), Over).GetNormalized(),
			FMath::Lerp(Body.ClipHold.FromPelvis.GetLocation(), Body.ClipHold.LastPelvis.GetLocation(), Over));
		for (int32 Index = 0; Index < Bones.Num(); ++Index)
		{
			const double BoneOver = bByPart ? StartPartOver(Body.ClipHold.FromPart[Index]) : Over;
			Bones[Index].Rotation = FQuat::Slerp(Body.ClipHold.From[Index].Rotation, Bones[Index].Rotation, BoneOver).GetNormalized();
		}
	}
	Animation->SetLayer(Bones, Body.ClipWeight());
	Body.ClipHold.Last = MoveTemp(Bones);
}


FQuat FSandboxBodyClips::ClipLeadUpright() const
{
	const FSandboxClipPose* Clip = Body.LeadValues().TrunkUpright > 0.0 && Body.IsClipLed() ? Body.FindClip(Body.ClipLead.Path) : nullptr;
	FTransform Pelvis;
	FTransform Chest;
	if (!Clip || !Clip->ReachedBodyAt(Body.Tuning.Rig.Pelvis, Body.ClipHold.TimeS, Pelvis) || !Clip->ReachedBodyAt(Body.Tuning.Rig.Chest, Body.ClipHold.TimeS, Chest))
	{
		return FQuat::Identity;
	}
	// In the clip's space its way is +y and the level axis across it +x: a trunk leaning along +y is turned back by a turn about +x.
	const FVector Trunk = Chest.GetLocation() - Pelvis.GetLocation();
	const double Lean = FMath::Atan2(Trunk.Y, Trunk.Z);
	if (Lean <= 0.0)
	{
		return FQuat::Identity;
	}
	const FVector Across = Body.ClipLead.Frame.GetRotation().RotateVector(FVector::XAxisVector);
	return FQuat(Across, Body.LeadValues().TrunkUpright * Lean);
}


FVector FSandboxBodyClips::BodyFacing() const
{
	// Each foot's turn about the vertical since Start, as the support frame takes it (each later foot on the first one's side of the seam),
	// read from the feet's bodies, not the assist's targets: a lead lets the assist go.
	double YawSum = 0.0;
	double FirstYaw = 0.0;
	int32 Feet = 0;
	for (const USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		const FSandboxSensedBody* Foot = Assist.Slot == USandboxBodyController::EAssistSlot::Feet ? Body.SenseBody(Body.FootBoneName[Assist.Side]) : nullptr;
		if (!Foot || !Foot->IsValidBodyInstance())
		{
			continue;
		}
		FQuat Tilt;
		FQuat Twist;
		(Foot->GetUnrealWorldTransform().GetRotation() * Assist.StartRotation.Inverse()).ToSwingTwist(FVector::UpVector, Tilt, Twist);
		const double Yaw = Twist.GetTwistAngle(FVector::UpVector);
		if (Feet == 0)
		{
			FirstYaw = Yaw;
		}
		YawSum += FSandboxBodyProbe::OnSideOf(Yaw, FirstYaw);
		++Feet;
	}
	const FQuat Turned = FQuat(FVector::UpVector, Feet > 0 ? YawSum / Feet : 0.0) * Body.StartSpace.GetRotation();
	FVector Facing = Turned.RotateVector(FVector::YAxisVector);
	Facing.Z = 0.0;
	return Facing.GetSafeNormal(UE_SMALL_NUMBER, FVector::YAxisVector);
}


double FSandboxBodyClips::ClipLeadPace(double DeltaTime)
{
	const FSandboxClipPose* Clip = Body.IsClipLed() && Body.LeadValues().UnloadShare > 0.0 && Body.Sense.Balance.bValid && Body.WeightN > 0.0 ? Body.FindClip(Body.ClipLead.Path) : nullptr;
	if (!Clip)
	{
		return 1.0;
	}
	// (balance.clip_lead_unload_first) Only before the first step from standing.
	if (Body.LeadValues().UnloadFirst > 0.5 && (Body.ClipLead.bContinued || Body.ClipLead.bLifted) && Body.ClipLead.WaitSide < 0)
	{
		Body.ClipLead.ShiftCm -= Body.ClipLead.ShiftCm.GetClampedToMaxSize(Body.Tuning.Balance.ClipLeadShiftCmPerS * DeltaTime);
		return 1.0;
	}
	const FName FootBones[2] = { Body.Tuning.Rig.FootLeft, Body.Tuning.Rig.FootRight };
	int32 Lifting = INDEX_NONE;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FTransform Now;
		FTransform Soon;
		if (!Body.ClipLead.bPlanted[Side] || !Clip->ReachedBodyAt(FootBones[Side], Body.ClipHold.TimeS, Now) ||
			!Clip->ReachedBodyAt(FootBones[Side], FMath::Min(Body.ClipHold.TimeS + 0.1, Clip->GetLengthS()), Soon))
		{
			continue;
		}
		const bool bLifts = FVector::Dist2D(Now.GetLocation(), Soon.GetLocation()) * Body.ClipLead.Scale > 2.0 ||
			(Soon.GetLocation().Z - Now.GetLocation().Z) * Body.ClipLead.Scale > 1.5;
		// Only onto a foot the clip has down and the body has on the floor: a heel that rises while the other foot is still in the air is
		// the clip's push off, not a foot to unload (waited for, the clip stood 0.6 s with the other foot held up).
		const bool bOtherDown = Body.ClipLead.bPlanted[1 - Side] && Body.Sense.Balance.FootForceN[1 - Side] > 0.0;
		if (bLifts && bOtherDown && Body.Sense.Balance.FootForceN[Side] > Body.LeadValues().UnloadShare * Body.WeightN)
		{
			Lifting = Side;
		}
	}
	const bool bWait = Lifting != INDEX_NONE && Body.ClipLead.WaitS < Body.Tuning.Balance.ClipLeadWaitMaxS;
	const double Move = Body.Tuning.Balance.ClipLeadShiftCmPerS * DeltaTime;
	if (bWait)
	{
		if (Body.ClipLead.WaitSide != Lifting)
		{
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the clip waits at %.2f s for the %s foot to unload (%.0f N)"), Body.ClipHold.TimeS,
				Lifting == 0 ? TEXT("left") : TEXT("right"), Body.Sense.Balance.FootForceN[Lifting]);
		}
		Body.ClipLead.WaitSide = Lifting;
		Body.ClipLead.WaitS += DeltaTime;
		const FSandboxSensedBody* From = Body.SenseBody(FootBones[Lifting]);
		const FSandboxSensedBody* To = Body.SenseBody(FootBones[1 - Lifting]);
		if (From && To)
		{
			FVector Toward = To->GetUnrealWorldTransform().GetLocation() - From->GetUnrealWorldTransform().GetLocation();
			Toward.Z = 0.0;
			Body.ClipLead.ShiftCm = (Body.ClipLead.ShiftCm + Toward.GetSafeNormal() * Move).GetClampedToMaxSize(Body.Tuning.Balance.ClipLeadShiftMaxCm);
		}
		return 0.0;
	}
	if (Body.ClipLead.WaitSide >= 0)
	{
		UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the clip goes on after %.2f s (the %s foot %.0f N; the targets %.1f cm toward the other)"), Body.ClipLead.WaitS,
			Body.ClipLead.WaitSide == 0 ? TEXT("left") : TEXT("right"), Body.Sense.Balance.FootForceN[Body.ClipLead.WaitSide], Body.ClipLead.ShiftCm.Size());
		Body.ClipLead.WaitSide = -1;
	}
	// Waited out on this foot: not again until the clip lifts none.
	if (Lifting == INDEX_NONE)
	{
		Body.ClipLead.WaitS = 0.0;
	}
	Body.ClipLead.ShiftCm -= Body.ClipLead.ShiftCm.GetClampedToMaxSize(Move);
	return 1.0;
}


uint8 FSandboxBodyClips::StartPartOf(int32 MeshBoneIndex) const
{
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Bone = MeshBoneIndex; Skeleton.IsValidIndex(Bone); Bone = Skeleton.GetParentIndex(Bone))
	{
		const FSandboxBoneFacts Facts = Body.BoneTable.OfIndex(Bone);
		if (Facts.StartLimb == 1)
		{
			return 1;
		}
		if (Facts.StartLimb == 2)
		{
			// (getup.start_knees_first: what lies below the thigh is a part of its own, 3; the thigh itself stays 2.)
			return Body.Tuning.GetUp.StartKneesFirst > 0.5 && Bone != MeshBoneIndex ? 3 : 2;
		}
		// Decision 211 (the push from a tabletop): the trunk in three parts of its own, from the bottom up: the lower back (4), the chest
		// (5), the neck and the head (6). One part, the whole body rose from the tabletop as one piece about its feet.
		if (Body.GetUpRunner->Run.bTablePush && Facts.StartTrunk != 0)
		{
			return Facts.StartTrunk;
		}
	}
	return 0;
}


double FSandboxBodyClips::StartPartOver(uint8 Part) const
{
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	// Decision 202 (the push from a tabletop, getup.table_palms): the arms (placed on the tabletop) over the whole push; the pelvis and
	// the legs from table_push_legs_at, the lower back, the chest and the head later, each over table_push_part_share.
	if (Body.GetUpRunner->Run.bTablePush)
	{
		// (Decision 211: the pelvis first, back over the feet with the legs, then the lower back, the chest and the head last, each over
		// table_push_part_share of the push from its own start; the arms, laid on the tabletop, over all of it.)
		if (Part == 1)
		{
			return FMath::SmoothStep(0.0, 1.0, FMath::Clamp(Body.ClipHold.CrossShare, 0.0, 1.0));
		}
		const double PushAt = FMath::Clamp(Part == 2 || Part == 3 ? Limits.TablePushLegsAt : Part == 4 ? Limits.TablePushSpineAt :
			Part == 5 ? Limits.TablePushChestAt : Part == 6 ? Limits.TablePushHeadAt : 0.0, 0.0, 0.9);
		const double PushEnd = FMath::Min(PushAt + FMath::Max(Limits.TablePushPartShare, 0.1), 1.0);
		return FMath::SmoothStep(0.0, 1.0, FMath::Clamp((Body.ClipHold.CrossShare - PushAt) / (PushEnd - PushAt), 0.0, 1.0));
	}
	// No part's own cross is shorter than a tenth of the whole, whatever the values: a part that began at the whole's end, or
	// with no length, would go in one frame. A part whose own cross would run past the whole's end ends with it.
	const double At = FMath::Clamp(Part == 1 ? Limits.StartArmsAt : Part == 2 ? Limits.StartLegsAt : Part == 3 ? Limits.StartKneesAt : 0.0, 0.0, 0.9);
	const double End = FMath::Min(At + FMath::Max(Limits.StartPartShare, 0.1), 1.0);
	return FMath::SmoothStep(0.0, 1.0, FMath::Clamp((Body.ClipHold.CrossShare - At) / (End - At), 0.0, 1.0));
}


bool FSandboxBodyClips::ReadMotionSpec(FString& OutError)
{
	if (!bMotionSpecTried)
	{
		bMotionSpecTried = true;
		const FString File = FPaths::IsRelative(Body.Tuning.Motion.Library) ? FPaths::Combine(FPaths::ProjectDir(), Body.Tuning.Motion.Library) : Body.Tuning.Motion.Library;
		bMotionSpecRead = FSandboxMotionSpec::Read(File, MotionSpec, MotionLibraryError);
		if (!bMotionSpecRead)
		{
			UE_LOG(LogSandbox, Warning, TEXT("SensedBody controller: %s"), *MotionLibraryError);
		}
	}
	if (!bMotionSpecRead)
	{
		OutError = MotionLibraryError;
	}
	return bMotionSpecRead;
}


FSandboxMatchSettings FSandboxBodyClips::MatchSettings() const
{
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	// FR-63 (getup.over_surface): a body over a surface is matched by its feet and knees alone: its hands and elbows lie on the surface
	// and its pelvis and trunk over it, where no clip has them; the clip is laid so that its feet are this body's.
	const bool bAll = !Body.bChoosingOverSurface;
	const double ByGroup[FSandboxMotionSpec::GroupCount] = { bAll ? Limits.MatchPelvis : 0.0, bAll ? Limits.MatchTrunk : 0.0, bAll ? Limits.MatchHands : 0.0,
		bAll ? Limits.MatchElbows : 0.0, Limits.MatchFeet, Limits.MatchKnees };
	FSandboxMatchSettings Settings;
	for (const int32 Group : MotionSpec.FeatureGroups)
	{
		Settings.Weights.Add(ByGroup[Group]);
	}
	Settings.UpCmPerDeg = Limits.MatchUpCmPerDeg;
	return Settings;
}


bool FSandboxBodyClips::BuildMotionLibrary(FString& OutError)
{
	SANDBOX_SCOPE(BuildMotionLibrary);
	if (Body.MotionLibrary.IsBuilt())
	{
		return true;
	}
	if (bMotionLibraryFailed)
	{
		OutError = MotionLibraryError;
		return false;
	}
	if (!ReadMotionSpec(OutError))
	{
		bMotionLibraryFailed = true;
		return false;
	}
	FSandboxMotionLibrary::FBuildSettings Settings;
	Settings.Pelvis = Body.Tuning.Rig.Pelvis;
	Settings.Chest = Body.Tuning.Rig.Chest;
	Settings.ContactCm = Body.Tuning.Motion.ContactCm;
	Settings.ContactMps = Body.Tuning.Motion.ContactMps;
	Settings.WindowS = Body.Tuning.GetUp.MatchWindowS;
	Settings.Match = MatchSettings();
	if (!Body.MotionLibrary.Build(MotionSpec, Body.Mesh, Settings, [this](const FString& Key, FString& OutKey, FString& OutReadError) { return FindOrReadClip(Key, OutKey, OutReadError); }, MotionLibraryError))
	{
		bMotionLibraryFailed = true;
		MotionLibraryError = FString::Printf(TEXT("the motion library cannot be built: %s"), *MotionLibraryError);
		OutError = MotionLibraryError;
		return false;
	}
	UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the motion library holds %d motions from %d clips, %d of them for the matcher; mirror images within %.2f cm"),
		Body.MotionLibrary.GetVariants().Num(), MotionSpec.Clips.Num(),
		Body.MotionLibrary.GetVariants().FilterByPredicate([](const FSandboxMotionVariant& Variant) { return Variant.bMatch; }).Num(), Body.MotionLibrary.MirrorErrorMaxCm());
	return true;
}


void FSandboxBodyClips::MatchBody(FSandboxMatchBody& OutBody) const
{
	OutBody = FSandboxMatchBody();
	for (const FName Bone : MotionSpec.FeatureBones)
	{
		const FSandboxSensedBody* Instance = Body.SenseBody(Bone);
		OutBody.Places.Add(Instance && Instance->IsValidBodyInstance() ? Instance->GetUnrealWorldTransform().GetLocation() : FVector::ZeroVector);
	}
	const FSandboxSensedBody* Pelvis = Body.SenseBody(Body.Tuning.Rig.Pelvis);
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	if (Pelvis && Pelvis->IsValidBodyInstance())
	{
		OutBody.PelvisUp = Pelvis->GetUnrealWorldTransform().GetRotation().UnrotateVector(FVector::UpVector);
	}
	if (Chest && Chest->IsValidBodyInstance())
	{
		OutBody.ChestUp = Chest->GetUnrealWorldTransform().GetRotation().UnrotateVector(FVector::UpVector);
	}
	OutBody.SupportZ = Body.bChoosingFloorSet ? Body.ChoosingFloorZ : Body.LastSupportHeightCm;
}


bool FSandboxBodyClips::SurfaceUnderPelvis(double& OutZ) const
{
	const FSandboxSensedBody* Pelvis = Body.SenseBody(Body.Tuning.Rig.Pelvis);
	if (!Pelvis || !Pelvis->IsValidBodyInstance() || !Body.GetWorld())
	{
		return false;
	}
	// Read only, as SenseFall's sweeps: the static world and things that move or simulate (a table's top, furniture with mass), the
	// character itself left out. A ball of a few cm, so that a gap between two boards is not taken for the floor under them.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SandboxGetUpSurface), false, Body.GetOwner());
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	const FVector From = Pelvis->GetCOMPosition();
	// Fixed design constants (decision 261): looked for well below any floor a body lies on, by a small sphere that finds a thin edge.
	constexpr double LookDownCm = 250.0;
	constexpr double ProbeRadiusCm = 3.0;
	FHitResult Hit;
	if (!Body.GetWorld()->SweepSingleByObjectType(Hit, From, From - FVector(0.0, 0.0, LookDownCm), FQuat::Identity, Objects, FCollisionShape::MakeSphere(ProbeRadiusCm), Query))
	{
		return false;
	}
	OutZ = Hit.ImpactPoint.Z;
	return true;
}


double FSandboxBodyClips::FitAtCm(double TimeS) const
{
	const TArray<FSandboxMotionVariant>& Variants = Body.MotionLibrary.GetVariants();
	if (!Variants.IsValidIndex(Body.GetUpRunner->Run.Variant))
	{
		return 0.0;
	}
	const FSandboxMotionVariant& Variant = Variants[Body.GetUpRunner->Run.Variant];
	if (Variant.FitCm.Num() == 0 || Variant.KeyS <= 0.0)
	{
		return 0.0;
	}
	const double Key = FMath::Clamp(TimeS / Variant.KeyS, 0.0, static_cast<double>(Variant.FitCm.Num() - 1));
	const int32 Before = FMath::FloorToInt32(Key);
	const int32 After = FMath::Min(Before + 1, Variant.FitCm.Num() - 1);
	return FMath::Lerp(Variant.FitCm[Before], Variant.FitCm[After], Key - Before);
}


void FSandboxBodyClips::FreeVerticals(TArray<double>& OutShares) const
{
	OutShares.Init(1.0, Body.Carry.Num());
	const TArray<FSandboxMotionVariant>& Variants = Body.MotionLibrary.GetVariants();
	if (!Variants.IsValidIndex(Body.GetUpRunner->Run.Variant))
	{
		return;
	}
	const FSandboxMotionVariant& Variant = Variants[Body.GetUpRunner->Run.Variant];
	if (Variant.Touches.Num() == 0 || Variant.KeyS <= 0.0)
	{
		return;
	}
	const int32 Key = FMath::Clamp(FMath::RoundToInt32(Body.ClipHold.TimeS / Variant.KeyS), 0, Variant.Touches.Num() - 1);
	for (int32 Feature = 0; Feature < MotionSpec.FeatureBones.Num(); ++Feature)
	{
		if ((Variant.Touches[Key] & (1u << Feature)) == 0)
		{
			continue;
		}
		const int32 Index = Body.Carry.IndexOf(MotionSpec.FeatureBones[Feature]);
		const FSandboxSensedBody* SensedBody = Body.SenseBody(MotionSpec.FeatureBones[Feature]);
		if (Index != INDEX_NONE && SensedBody && Body.TouchedWorld.IsValidIndex(SensedBody->InstanceBodyIndex) && Body.TouchedWorld[SensedBody->InstanceBodyIndex])
		{
			OutShares[Index] = 0.0;
		}
	}
}


bool FSandboxBodyClips::ChooseByMatch(FString& OutKey, double& OutTimeS, FTransform& OutFrame, FSandboxGetUpStart& InOutStart, FString& OutError)
{
	SANDBOX_SCOPE(ChooseByMatch);
	if (!BuildMotionLibrary(OutError))
	{
		return false;
	}
	const TArray<FSandboxMotionVariant>& Variants = Body.MotionLibrary.GetVariants();
	FSandboxMatchBody SensedBody;
	MatchBody(SensedBody);
	FSandboxMatchSettings Settings = MatchSettings();
	// The same clip from the same place fails the same way: the variant just given up costs more, and so does its mirror image (on the
	// stand a body by the table went from the clip from the front to its mirror and back four times, losing the pelvis each time).
	const int32 GivenUp = Body.GivenUpClip.IsEmpty() ? INDEX_NONE : Body.MotionLibrary.FindVariant(Body.GivenUpClip);
	if (GivenUp != INDEX_NONE)
	{
		Settings.PenalizedVariants.Add(GivenUp);
		if (Body.MotionLibrary.CounterpartOf(GivenUp) != INDEX_NONE)
		{
			Settings.PenalizedVariants.Add(Body.MotionLibrary.CounterpartOf(GivenUp));
		}
	}
	Settings.PenaltyCm = Body.Tuning.GetUp.MatchGivenUpCm;
	Settings.LateCmPerS = Body.bChoosingOverSurface ? 0.0 : Body.Tuning.GetUp.MatchLateCmPerS;
	const TArray<int32> PenalizedBefore = Settings.PenalizedVariants;
	TArray<FSandboxMatchSample> Samples;
	// FR-63 (getup.over_surface): a body over a surface is matched against the part of every clip between getup.over_from_s and over_to_s (table_from_s and table_to_s after the palms on a tabletop).
	constexpr double WholeClipS = 1000.0;
	Body.MotionLibrary.Samples(Body.StartSpace.GetRotation(), Body.bChoosingOverSurface ? WholeClipS : Body.Tuning.GetUp.MatchWindowS, Samples);
	if (Body.bChoosingOverSurface)
	{
		// (Decision 202, getup.table_legs: after the push from a tabletop, a later part of the clip, its legs nearly straight: from the
		// over-surface part's own start the body, already up on its arms, sank into the clip's crouch and rose again.)
		const double FromS = Body.bChoosingTableLegs ? Body.Tuning.GetUp.TableFromS : Body.Tuning.GetUp.OverFromS;
		const double ToS = Body.bChoosingTableLegs ? Body.Tuning.GetUp.TableToS : Body.Tuning.GetUp.OverToS;
		Samples.RemoveAll([FromS, ToS](const FSandboxMatchSample& Sample) { return Sample.TimeS < FromS - KINDA_SMALL_NUMBER || Sample.TimeS > ToS + KINDA_SMALL_NUMBER; });
		// (No clip that long: matched as any body, rather than no get-up at all; the independent reading.)
		if (Samples.Num() == 0)
		{
			Body.bChoosingOverSurface = false;
			Body.bChoosingFloorSet = Body.Tuning.GetUp.FitSurface > 0.5 && SurfaceUnderPelvis(Body.ChoosingFloorZ);
			MatchBody(SensedBody);
			Settings = MatchSettings();
			Settings.PenalizedVariants.Append(PenalizedBefore);
			Settings.PenaltyCm = Body.Tuning.GetUp.MatchGivenUpCm;
			Settings.LateCmPerS = Body.Tuning.GetUp.MatchLateCmPerS;
			Body.MotionLibrary.Samples(Body.StartSpace.GetRotation(), Body.Tuning.GetUp.MatchWindowS, Samples);
		}
	}
	// Decision 491 (getup.turn_prop_from_s): a body a turn has left propped on its hand rises from the prop, not from a clip's first frame.
	if (!Body.bChoosingOverSurface && Body.GetUpRunner->Run.bTurnPropped && Body.Tuning.GetUp.TurnPropFromS > 0.0)
	{
		const double FromS = Body.Tuning.GetUp.TurnPropFromS;
		TArray<FSandboxMatchSample> Later = Samples;
		Later.RemoveAll([FromS](const FSandboxMatchSample& Sample) { return Sample.TimeS < FromS - KINDA_SMALL_NUMBER; });
		// (No clip that long within the window: every key, rather than no get-up at all.)
		if (Later.Num() > 0)
		{
			Samples = MoveTemp(Later);
		}
	}
	TArray<FSandboxMatch> Best;
	FSandboxMotionMatcher::BestByVariant(SensedBody, Samples, Variants.Num(), Settings, Best);
	TArray<bool> Allowed;
	TArray<bool> GetUps;
	TArray<bool> Rolls;
	// With the roll (getup.roll, decision 50) a body gets up by the clips from the back and the front only: one on its side rolls first.
	const bool bNoSides = Body.Tuning.GetUp.Roll > 0.5;
	for (const FSandboxMotionVariant& Variant : Variants)
	{
		// (Decision 387: a body that a turn has brought over, its front down, rises by a clip from the front, flat or propped on a hand.)
		Allowed.Add(Variant.bMatch && !(bNoSides && (Variant.Lies == TEXT("left") || Variant.Lies == TEXT("right"))) &&
			(!Body.GetUpRunner->Run.bTurnedOver || Variant.Lies == TEXT("front")));
		GetUps.Add(Variant.Kind == TEXT("getup"));
		Rolls.Add(Variant.Kind == TEXT("roll"));
	}
	FSandboxMatch Chosen;
	FSandboxMatch Next;
	FSandboxMotionMatcher::Choose(Best, Allowed, Chosen, Next);
	if (!Chosen.bValid)
	{
		OutError = TEXT("the motion library has no get-up the matcher may choose ('match' in motion.library)");
		return false;
	}
	OutKey = Variants[Chosen.Variant].Key;
	OutTimeS = Chosen.TimeS;
	OutFrame = FSandboxMotionMatcher::Frame(Chosen, Body.StartSpace.GetRotation(), SensedBody.SupportZ);
	InOutStart.bMatched = true;
	InOutStart.CostCm = Chosen.CostCm;
	InOutStart.PlacesCm = Chosen.PlacesCm;
	InOutStart.UpDeg = Chosen.UpDeg;
	InOutStart.YawDeg = FMath::RadiansToDegrees(Chosen.YawRad);
	if (Next.bValid)
	{
		InOutStart.Next = Variants[Next.Variant].Name;
		InOutStart.NextCostCm = Next.CostCm;
	}
	FSandboxMatch Any;
	FSandboxMatch Unused;
	FSandboxMotionMatcher::Choose(Best, GetUps, Any, Unused);
	if (Any.bValid)
	{
		InOutStart.BestAny = Variants[Any.Variant].Name;
		InOutStart.BestAnyCostCm = Any.CostCm;
	}
	FSandboxMatch Roll;
	FSandboxMotionMatcher::Choose(Best, Rolls, Roll, Unused);
	if (Roll.bValid)
	{
		InOutStart.BestRoll = Variants[Roll.Variant].Name;
		InOutStart.BestRollCostCm = Roll.CostCm;
	}
	return true;
}


void FSandboxBodyClips::MeasureStart(const FSandboxClipPose& Clip, double TimeS, const FTransform& Frame, FSandboxGetUpStart& InOutStart)
{
	// Read only: the bodies' transforms, the mesh's pose, the clip.
	const FSandboxSensedBody* PelvisBody = Body.SenseBody(Body.Tuning.Rig.Pelvis);
	FTransform InClip;
	if (PelvisBody && PelvisBody->IsValidBodyInstance() && Clip.ReachedBodyAt(Body.Tuning.Rig.Pelvis, TimeS, InClip))
	{
		InOutStart.PelvisOffCm = FVector::Dist((InClip * Frame).GetLocation(), PelvisBody->GetUnrealWorldTransform().GetLocation());
	}
	FString Ignored;
	if (ReadMotionSpec(Ignored))
	{
		FSandboxMatchBody SensedBody;
		MatchBody(SensedBody);
		const FSandboxMatchSettings Settings = MatchSettings();
		double Total = 0.0;
		double Squared = 0.0;
		bool bAll = true;
		for (int32 Index = 0; Index < MotionSpec.FeatureBones.Num(); ++Index)
		{
			if (!Clip.ReachedBodyAt(MotionSpec.FeatureBones[Index], TimeS, InClip))
			{
				bAll = false;
				break;
			}
			Total += Settings.Weights[Index];
			Squared += Settings.Weights[Index] * FVector::DistSquared((InClip * Frame).GetLocation(), SensedBody.Places[Index]);
		}
		InOutStart.OffCm = bAll && Total > 0.0 ? FMath::Sqrt(Squared / Total) : -1.0;
	}
	// The pose: each joint's bone as the body has it now against the clip's, both relative to the bone's parent.
	TArray<FSandboxPoseBone> Bones;
	Clip.Evaluate(TimeS, Bones);
	const TArray<FTransform>& Space = Body.Mesh->GetComponentSpaceTransforms();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	double SumDeg = 0.0;
	int32 Counted = 0;
	for (const FSandboxPoseBone& Bone : Bones)
	{
		if (!Space.IsValidIndex(Bone.MeshBoneIndex))
		{
			continue;
		}
		const int32 Parent = Skeleton.GetParentIndex(Bone.MeshBoneIndex);
		const FQuat ParentRotation = Space.IsValidIndex(Parent) ? Space[Parent].GetRotation() : FQuat::Identity;
		const FQuat Own = (ParentRotation.Inverse() * Space[Bone.MeshBoneIndex].GetRotation()).GetNormalized();
		SumDeg += FMath::RadiansToDegrees(Own.AngularDistance(Bone.Rotation));
		++Counted;
	}
	InOutStart.PoseDeg = Counted > 0 ? SumDeg / Counted : -1.0;
}

