#include "SandboxAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

namespace
{
	// A leg counts as straight while the sine of its bend is at most this, as bent from the second on; blended in between.
	constexpr double KneeStraightSine = 0.05;
	constexpr double KneeBentSine = 0.15;
	// Two turns count as nearly half a turn apart while the product of their quaternions is under this (more than 151 degrees): there the
	// shorter and the longer way are near enough in length that which is shorter says nothing of which the joint can follow. Fixed: it
	// marks where the choice (balance.arm_blend_by_reference) is asked, and a joint that turns less is blended as it always was.
	constexpr double NearHalfTurnDot = 0.25;

	FQuat Blend(const FSandboxPosedBone& Bone, double Weight)
	{
		// The ends exactly, so that a finished blend leaves the very rotation it was given.
		if (Weight <= 0.0)
		{
			return Bone.From;
		}
		if (Weight >= 1.0)
		{
			return Bone.To;
		}
		return FQuat::Slerp(Bone.From, Bone.To, Weight).GetNormalized();
	}
}

void USandboxAnimInstance::SetTargetPose(const TArray<FSandboxPoseBone>& Pose, double InBlendS)
{
	bool bSame = true;
	for (const FSandboxPoseBone& Target : Pose)
	{
		const FSandboxPosedBone* Current = Bones.FindByPredicate([&Target](const FSandboxPosedBone& Bone) { return Bone.MeshBoneIndex == Target.MeshBoneIndex; });
		const FQuat CurrentTarget = Current ? Current->To : Target.Reference;
		if (!(CurrentTarget == Target.Rotation))
		{
			bSame = false;
			break;
		}
	}
	if (bSame)
	{
		return;
	}

	const double Weight = GetBlendWeight();
	for (const FSandboxPoseBone& Target : Pose)
	{
		FSandboxPosedBone* Current = Bones.FindByPredicate([&Target](const FSandboxPosedBone& Bone) { return Bone.MeshBoneIndex == Target.MeshBoneIndex; });
		if (!Current)
		{
			// A bone that has never been turned is not posed at all until a pose turns it.
			if (Target.Rotation == Target.Reference)
			{
				continue;
			}
			Current = &Bones.AddDefaulted_GetRef();
			Current->MeshBoneIndex = Target.MeshBoneIndex;
			Current->From = Target.Reference;
			Current->To = Target.Reference;
		}
		Current->From = Blend(*Current, Weight);
		Current->To = Target.Rotation;
	}
	BlendS = InBlendS;
	BlendElapsedS = 0.0;
}

double USandboxAnimInstance::GetBlendWeight() const
{
	if (BlendS <= 0.0 || BlendElapsedS >= BlendS)
	{
		return 1.0;
	}
	return FMath::SmoothStep(0.0, 1.0, BlendElapsedS / BlendS);
}

void USandboxAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (BlendElapsedS < BlendS)
	{
		BlendElapsedS = FMath::Min(BlendElapsedS + DeltaSeconds, BlendS);
	}
	for (int32 Index = LimbStates.Num() - 1; Index >= 0; --Index)
	{
		FLimbState& Limb = LimbStates[Index];
		Limb.ElapsedS = FMath::Min(Limb.ElapsedS + DeltaSeconds, FMath::Max(Limb.BlendS, 0.0));
		Limb.Target.Weight = Limb.CurrentWeight();
		// A limb let go is dropped once it is back in the pose.
		if (Limb.ToWeight <= 0.0 && Limb.Target.Weight <= 0.0)
		{
			LimbStates.RemoveAt(Index);
		}
	}
}

void FSandboxAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	++FrameCount;
	if (const USandboxAnimInstance* Instance = Cast<USandboxAnimInstance>(InAnimInstance))
	{
		Bones = Instance->Bones;
		LayerWeight = Instance->Layer.Num() > 0 ? Instance->LayerWeight : 0.0;
		if (LayerWeight > 0.0)
		{
			Layer = Instance->Layer;
		}
		else
		{
			Layer.Reset();
		}
		Turns = Instance->Turns;
		FingerTurns = Instance->FingerTurns;
		Limbs.Reset();
		for (const USandboxAnimInstance::FLimbState& Limb : Instance->LimbStates)
		{
			if (Limb.Target.Weight > 0.0)
			{
				FSandboxLimbTarget& Added = Limbs.Add_GetRef(Limb.Target);
				if (const TPair<FVector, FVector>* Bend = Instance->Bends.Find(Limb.Target.EndMeshBoneIndex))
				{
					Added.PoleDirection = Bend->Key;
					Added.HingeFallback = Bend->Value;
					Added.bArm = true;
					// An arm whose bend asked for it (SetLimbBend's bEaseTwice: the guard, the fall's catch, the palms on a tabletop and on the
					// body, the offered, held and struggling arms, an elbow-down PlaceArm) has its weight eased once more on top of the limb's
					// own ease (CurrentWeight) and is blended by its joints' turns (bJointBlend): the guard's arm, raised in 0.2 s, had its upper
					// arm's target turned 9 degrees beyond its motion as the weight began. (Other arms, and every leg, keep the limb's own ease.)
					if (Instance->EasedTwice.Contains(Limb.Target.EndMeshBoneIndex))
					{
						Added.Weight = FMath::SmoothStep(0.0, 1.0, FMath::Clamp(Added.Weight, 0.0, 1.0));
						Added.bJointBlend = true;
					}
					Added.bAnatomicHinge = Instance->AnatomicHinge.Contains(Limb.Target.EndMeshBoneIndex);
					Added.bTwistHold = Instance->ArmTwistHold > 0;
					Added.bBlendByReference = Instance->bArmBlendByReference;
					Added.bBlendByLift = Instance->bArmBlendByLift;
					Added.TwistHoldWay = Instance->ArmTwistHold;
				}
				else
				{
					Added.bBendFromPose = Instance->BendFromPose.Contains(Limb.Target.EndMeshBoneIndex);
				}
				if (!Instance->Bends.Contains(Limb.Target.EndMeshBoneIndex) && Instance->bLegAnatomicHinge)
				{
					// R4, the legs (balance.leg_anatomic_hinge): a leg's knee about its anatomical axis (PlaceLimbs).
					Added.bAnatomicHinge = true;
				}
				if (const TPair<FSandboxJointLimits, FSandboxJointLimits>* Range = Instance->Ranges.Find(Limb.Target.EndMeshBoneIndex))
				{
					Added.RootLimits = Range->Key;
					Added.MiddleLimits = Range->Value;
				}
				if (const FSandboxJointLimits* Limits = Instance->EndLimits.Find(Limb.Target.EndMeshBoneIndex))
				{
					Added.EndLimits = *Limits;
				}
			}
		}
		Weight = Instance->GetBlendWeight();
	}
}

bool FSandboxAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	const FBoneContainer& Container = Output.Pose.GetBoneContainer();
	for (const FSandboxPosedBone& Bone : Bones)
	{
		const FCompactPoseBoneIndex Index = Container.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bone.MeshBoneIndex));
		if (Index != INDEX_NONE)
		{
			Output.Pose[Index].SetRotation(Blend(Bone, Weight));
		}
	}
	// A pose laid over the base one (USandboxAnimInstance::SetLayer).
	for (const FSandboxPoseBone& Bone : Layer)
	{
		const FCompactPoseBoneIndex Index = Container.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bone.MeshBoneIndex));
		if (Index != INDEX_NONE)
		{
			const double BoneLayerWeight = LayerWeight * Bone.LayerShare;
			Output.Pose[Index].SetRotation(BoneLayerWeight >= 1.0 ? Bone.Rotation : FQuat::Slerp(Output.Pose[Index].GetRotation(), Bone.Rotation, BoneLayerWeight).GetNormalized());
		}
	}
	// Turns added on top, the body's and then the fingers'.
	for (const TArray<FSandboxPoseTurn>* Added : { &Turns, &FingerTurns })
	{
		for (const FSandboxPoseTurn& Turn : *Added)
		{
			const FCompactPoseBoneIndex Index = Container.MakeCompactPoseIndex(FMeshPoseBoneIndex(Turn.MeshBoneIndex));
			if (Index != INDEX_NONE)
			{
				Output.Pose[Index].SetRotation((Output.Pose[Index].GetRotation() * Turn.Turn).GetNormalized());
			}
		}
	}
	if (Limbs.Num() > 0)
	{
		PlaceLimbs(Output);
	}
	return true;
}

void FSandboxAnimInstanceProxy::PlaceLimbs(FPoseContext& Output) const
{
	const FBoneContainer& Container = Output.Pose.GetBoneContainer();
	FCSPose<FCompactPose> ComponentPose;
	ComponentPose.InitPose(Output.Pose);
	// The pose is in the component's space, and the component follows the simulated body.
	const FTransform& Component = GetComponentTransform();

	for (const FSandboxLimbTarget& Limb : Limbs)
	{
		const FCompactPoseBoneIndex End = Container.MakeCompactPoseIndex(FMeshPoseBoneIndex(Limb.EndMeshBoneIndex));
		if (End == INDEX_NONE)
		{
			continue;
		}
		const FCompactPoseBoneIndex Middle = Container.GetParentBoneIndex(End);
		const FCompactPoseBoneIndex Root = Middle != INDEX_NONE ? Container.GetParentBoneIndex(Middle) : FCompactPoseBoneIndex(INDEX_NONE);
		if (Root == INDEX_NONE)
		{
			continue;
		}

		FTransform RootTransform = ComponentPose.GetComponentSpaceTransform(Root);
		FTransform MiddleTransform = ComponentPose.GetComponentSpaceTransform(Middle);
		FTransform EndTransform = ComponentPose.GetComponentSpaceTransform(End);
		const FCompactPoseBoneIndex FrameBone = Limb.FrameMeshBoneIndex != INDEX_NONE ?
			Container.MakeCompactPoseIndex(FMeshPoseBoneIndex(Limb.FrameMeshBoneIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
		const FVector Target = FrameBone != INDEX_NONE ? ComponentPose.GetComponentSpaceTransform(FrameBone).TransformPosition(Limb.FrameLocal) :
			(Limb.bInFrame ? Limb.Frame : Component).InverseTransformPosition(Limb.WorldLocation);
		// An arm is solved for the whole of its target, and the weight blends its joints' turns afterwards (below): blended by the end's place,
		// a hand on its way from the hip to before the face went past the shoulder, and the arm folded there in a frame (9 to 13 degrees).
		FVector Effector = Limb.bJointBlend ? Target : FMath::Lerp(EndTransform.GetLocation(), Target, FMath::Clamp(Limb.Weight, 0.0, 1.0));
		if (Limb.ReachShare > 0.0)
		{
			// Within reach (FSandboxLimbTarget::ReachShare), along the line from the root.
			const double ReachCm = Limb.ReachShare *(FVector::Dist(RootTransform.GetLocation(), MiddleTransform.GetLocation()) +
				FVector::Dist(MiddleTransform.GetLocation(), EndTransform.GetLocation()));
			const FVector FromRoot = Effector - RootTransform.GetLocation();
			if (FromRoot.SizeSquared() > ReachCm * ReachCm)
			{
				Effector = RootTransform.GetLocation() + FromRoot.GetSafeNormal() * ReachCm;
			}
		}
		// The knee bends toward the front of the mesh (+y, where the character faces), not the way the pose
		// happens to bend it: a standing leg is almost straight, and its knee could sit a hair behind the line
		// from hip to ankle and have the solver fold it backward.
		// Forward across the line from the root to where the end is to go, not to where the pose has it: with a pole
		// 50 cm ahead of the pose's knee, a foot sent 50 cm forward put that line almost through the pole, the plane of
		// the bend was all but undefined, and the thigh's twist jumped by up to 150 degrees from one frame to the next
		// (the body's thigh at 163 rad/s).
		const FVector Along = (EndTransform.GetLocation() - RootTransform.GetLocation()).GetSafeNormal();
		const FVector ToEffector = Effector - RootTransform.GetLocation();
		const FVector Line = ToEffector.IsNearlyZero() ? Along : ToEffector.GetSafeNormal();
		const FVector& PoleWay = Limb.PoleDirection;
		FVector Bend = (PoleWay - Line * (Line | PoleWay)).GetSafeNormal();
		if (Bend.IsNearlyZero())
		{
			Bend = (PoleWay - Along * (Along | PoleWay)).GetSafeNormal();
		}
		if ((Limb.bArm && !Limb.bJointBlend) || (Limb.bBendFromPose && Limb.Weight < 1.0))
		{
			// The elbow starts where the pose has it and goes over to the pole's side with the weight: taken at once, the
			// stance's elbow (back) was turned 22 degrees out about the arm in the first frame of a target. (A joint-blended arm's
			// elbow is on the pole's side in its solution; the weight's blend of the turns starts it from the pose's own.)
			const FVector Elbow = MiddleTransform.GetLocation() - RootTransform.GetLocation();
			const FVector OwnBend = (Elbow - Line * (Line | Elbow)).GetSafeNormal();
			if (!OwnBend.IsNearlyZero())
			{
				const FVector Mixed = OwnBend * (1.0 - FMath::Clamp(Limb.Weight, 0.0, 1.0)) + Bend * FMath::Clamp(Limb.Weight, 0.0, 1.0);
				Bend = Mixed.IsNearlyZero() ? Bend : Mixed.GetSafeNormal();
			}
		}
		const FVector Pole = RootTransform.GetLocation() + ToEffector * 0.5 + Bend * 50.0;

		const FTransform RootBefore = RootTransform;
		const FTransform MiddleBefore = MiddleTransform;
		const FVector EndBefore = EndTransform.GetLocation();
		const FQuat EndRotationBefore = EndTransform.GetRotation();
		AnimationCore::SolveTwoBoneIK(RootTransform, MiddleTransform, EndTransform, Pole, Effector, /*bAllowStretching*/ false, 1.0, 1.0);

		// The solver turns each bone by the least rotation that points it at its new end, which leaves the
		// thigh's twist as it was: for an end off to the side, the plane the knee then has to bend in is not
		// the one its hinge allows, the joint's limits hold the shin in the hinge's plane, and the foot lands
		// elsewhere (a step 10 cm out from the hip went 14 cm in). So both bones are turned as frames instead:
		// the bone's direction and the hinge's axis (across the leg, the mesh's x in a straight leg, otherwise
		// across the bend) from where they were to where they now are. The knee bends about its hinge alone,
		// and the thigh twists to carry the hinge into the plane of the bend.
		{
			const FVector Hip = RootBefore.GetLocation();
			const FVector KneeBefore = MiddleBefore.GetLocation();
			const FVector KneeNow = MiddleTransform.GetLocation();
			const FVector EndNow = EndTransform.GetLocation();
			const auto HingeOf = [](const FVector& Upper, const FVector& Lower, const FVector& Fallback)
			{
				// Across the bend, signed as the fallback for a leg bent forward at the knee; the fallback for
				// a leg too straight to tell, and a blend of the two in between. (Switched from one to the other
				// at a threshold, the hinge of a leg reaching out to the side jumped by 17 degrees as the leg
				// straightened, and a standing leg near the threshold had its thigh's twist flip every frame:
				// the foot was kicked off the floor with 5000 N.)
				const FVector Across = FVector::CrossProduct(Upper, Lower);
				const FVector Along = Upper.GetSafeNormal();
				const FVector Straight = (Fallback - Along * (Fallback | Along)).GetSafeNormal();
				const double Sine = Across.Size() / FMath::Max(Upper.Size() * Lower.Size(), UE_SMALL_NUMBER);
				if (Sine <= KneeStraightSine)
				{
					return Straight;
				}
				FVector Axis = Across.GetSafeNormal();
				Axis = (Axis | Fallback) >= 0.0 ? Axis : -Axis;
				const double Bent = FMath::SmoothStep(KneeStraightSine, KneeBentSine, Sine);
				return Bent >= 1.0 ? Axis : (Straight * (1.0 - Bent) + Axis * Bent).GetSafeNormal();
			};
			const auto Basis = [](const FVector& Along, const FVector& Hinge)
			{
				const FVector X = Along.GetSafeNormal();
				const FVector Y = (Hinge - X * (Hinge | X)).GetSafeNormal();
				return FQuat(FMatrix(X, Y, FVector::CrossProduct(X, Y), FVector::ZeroVector));
			};
			// The knee bends toward +y: thigh down and forward, shin down and back, so the hinge is -x.
			FVector HingeBefore = HingeOf(KneeBefore - Hip, EndBefore - KneeBefore, Limb.HingeFallback);
			const FQuat Least = FQuat::FindBetweenVectors(KneeBefore - Hip, KneeNow - Hip);
			FVector HingeNow = HingeOf(KneeNow - Hip, EndNow - KneeNow, Least.RotateVector(HingeBefore));
			if (Limb.bAnatomicHinge && !Limb.bArm)
			{
				// R4, the legs (balance.leg_anatomic_hinge; window 8): a knee bends about one axis of its thigh, the reference pose's hinge (the
				// mesh's fallback, -x: this mesh stands with straight legs) carried by the thigh's turn from the reference pose. A stance leg
				// whose pose bent the knee to the side after a kick from outside had the bend's axis across that hinge, signed against the
				// mesh's fallback by a product near nothing: the sign flipped from frame to frame, and the thigh's target with it (168 to 171
				// degrees in a frame, foot_l's command 586 to 636 N*m, the kick table of 1 December). So the hinge before is worked out again
				// for a leg: the bend's axis signed against the anatomical hinge, and counted as a bend only by how much it lies along that
				// hinge (all of it from a cosine of 0.95, none under 0.6); a bend to the side leaves the straight leg's axis. Where the bend
				// is about the hinge the figures are those of HingeOf, bit for bit. (A first version blended the mixed axis toward the hinge
				// and still let a small sideways bend flip it by up to 36 degrees: found by the reading of 2 December.)
				const FReferenceSkeleton& Reference = Container.GetReferenceSkeleton();
				const FQuat RootRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Reference, Container.MakeMeshPoseIndex(Root).GetInt()).GetRotation();
				const FVector Anatomic = RootBefore.GetRotation().RotateVector(RootRef.UnrotateVector(Limb.HingeFallback)).GetSafeNormal();
				const FVector Upper = KneeBefore - Hip;
				const FVector Lower = EndBefore - KneeBefore;
				const FVector Across = FVector::CrossProduct(Upper, Lower);
				const double Sine = Across.Size() / FMath::Max(Upper.Size() * Lower.Size(), UE_SMALL_NUMBER);
				if (!Anatomic.IsNearlyZero() && Sine > KneeStraightSine)
				{
					const FVector UpperAlong = Upper.GetSafeNormal();
					// The straight leg's axis on the anatomical hinge's side too (with the thigh turned far from the reference pose, the mesh's
					// fallback and the carried hinge can lie on opposite sides; the second reading). Where they agree it is HingeOf's, exactly.
					FVector Straight = (Limb.HingeFallback - UpperAlong * (Limb.HingeFallback | UpperAlong)).GetSafeNormal();
					Straight = (Straight | Anatomic) >= 0.0 ? Straight : -Straight;
					FVector Axis = Across.GetSafeNormal();
					const double OnHinge = Axis | Anatomic;
					Axis = OnHinge >= 0.0 ? Axis : -Axis;
					const double Bent = FMath::SmoothStep(KneeStraightSine, KneeBentSine, Sine) * FMath::SmoothStep(0.6, 0.95, FMath::Abs(OnHinge));
					const FVector Before = Bent >= 1.0 ? Axis : (Straight * (1.0 - Bent) + Axis * Bent).GetSafeNormal();
					if (!Before.IsNearlyZero() && Before != HingeBefore)
					{
						HingeBefore = Before;
						HingeNow = HingeOf(KneeNow - Hip, EndNow - KneeNow, Least.RotateVector(HingeBefore));
					}
				}
			}
			else if (Limb.bAnatomicHinge)
			{
				// An elbow bends about one axis of its upper arm (R3's catch, FSandboxLimbTarget::bAnatomicHinge): before, that axis as the
				// reference pose has it (bent there), carried by the upper arm; after, across the plane the pole put the elbow in, which for the
				// solved arm is the same flexion's axis. Neither depends on the pose's bend or on the least rotation from the pose's upper arm
				// to the solution's: signed against that rotation's fallback, the hinge turned over whenever the rotation was near half a turn,
				// and at the threshold where a nearly straight elbow takes its own axis (the catch: up to 173 degrees in a frame).
				const FReferenceSkeleton& Reference = Container.GetReferenceSkeleton();
				const FTransform RootRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Reference, Container.MakeMeshPoseIndex(Root).GetInt());
				const FVector MiddleRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Reference, Container.MakeMeshPoseIndex(Middle).GetInt()).GetLocation();
				const FVector EndRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Reference, Limb.EndMeshBoneIndex).GetLocation();
				// Only from a reference pose that bends the elbow (this mesh's by 37 degrees): of a straight one the axis would be noise.
				const FVector UpperRef = MiddleRef - RootRef.GetLocation();
				const FVector LowerRef = EndRef - MiddleRef;
				const FVector AcrossRef = FVector::CrossProduct(UpperRef, LowerRef);
				const bool bRefBent = AcrossRef.Size() >= 0.2 * UpperRef.Size() * LowerRef.Size();
				const FVector Flexion = RootRef.GetRotation().UnrotateVector(AcrossRef.GetSafeNormal());
				const FVector Before = RootBefore.GetRotation().RotateVector(Flexion);
				const FVector Now = FVector::CrossProduct(Bend, Line).GetSafeNormal();
				if (bRefBent && !Before.IsNearlyZero() && !Now.IsNearlyZero())
				{
					HingeBefore = Before;
					HingeNow = Now;
				}
			}
			const FQuat RootTurn = Basis(KneeNow - Hip, HingeNow) * Basis(KneeBefore - Hip, HingeBefore).Inverse();
			const FQuat MiddleTurn = Basis(EndNow - KneeNow, HingeNow) * Basis(EndBefore - KneeBefore, HingeBefore).Inverse();
			RootTransform.SetRotation((RootTurn * RootBefore.GetRotation()).GetNormalized());
			MiddleTransform.SetRotation((MiddleTurn * MiddleBefore.GetRotation()).GetNormalized());
			if (Limb.bArm)
			{
				// A hand goes with its forearm: kept as it hung, the wrist of an arm held out was asked for 90 degrees.
				EndTransform.SetRotation((MiddleTurn * EndRotationBefore).GetNormalized());
			}
		}
		if (Limb.bArm && Limb.RootLimits.bValid && Limb.MiddleLimits.bValid)
		{
			// Every joint within its range: a point the arm cannot reach inside it is not reached. Asked for anyway, a hand
			// over the head pushed the shoulder into its limit and bent the trunk back.
			const FCompactPoseBoneIndex Above = Container.GetParentBoneIndex(Root);
			if (Above != INDEX_NONE)
			{
				const auto Carry = [](const FQuat& Fix, const FVector& About, FTransform& Bone)
				{
					Bone.SetLocation(About + Fix.RotateVector(Bone.GetLocation() - About));
					Bone.SetRotation((Fix * Bone.GetRotation()).GetNormalized());
				};
				// By the target's weight, as the placement itself: held at once, a pose outside a range would snap into it in the
				// target's first frame and back as it is let go. (A joint-blended arm: the whole of the ranges on the whole solution,
				// the weight's blend below keeping the pose's own where the weight is small.)
				const double Hold = Limb.bJointBlend ? 1.0 : FMath::Clamp(Limb.Weight, 0.0, 1.0);
				// Audit 10's T16 (balance.arm_twist_hold): the end each twist was held at in the frame before, if this arm was placed then.
				FTwistSides* Sides = nullptr;
				if (Limb.bTwistHold)
				{
					Sides = &TwistSides.FindOrAdd(Limb.EndMeshBoneIndex);
					if (Limb.TwistHoldWay >= 2)
					{
						// The arc laid over the range: no memory needed (balance.arm_twist_hold 2).
						Sides->Root = 2.0;
						Sides->Middle = 2.0;
					}
					else if (Sides->Frame < FrameCount - 1 || Sides->Root >= 2.0 || Sides->Middle >= 2.0)
					{
						// (Also after the second way, switched to the first while the arm is placed: the review of 7 December.)
						Sides->Root = 0.0;
						Sides->Middle = 0.0;
					}
					Sides->Frame = FrameCount;
				}
				const FQuat RootClamped = FSandboxPoseRig::ClampToLimits(ComponentPose.GetComponentSpaceTransform(Above).GetRotation(), RootTransform.GetRotation(), Limb.RootLimits,
					Sides ? &Sides->Root : nullptr);
				const FQuat RootHeld = FQuat::Slerp(RootTransform.GetRotation(), RootClamped, Hold).GetNormalized();
				const FQuat RootFix = (RootHeld * RootTransform.GetRotation().Inverse()).GetNormalized();
				Carry(RootFix, RootTransform.GetLocation(), MiddleTransform);
				Carry(RootFix, RootTransform.GetLocation(), EndTransform);
				RootTransform.SetRotation(RootHeld);
				const FQuat MiddleClamped = FSandboxPoseRig::ClampToLimits(RootHeld, MiddleTransform.GetRotation(), Limb.MiddleLimits, Sides ? &Sides->Middle : nullptr);
				const FQuat MiddleHeld = FQuat::Slerp(MiddleTransform.GetRotation(), MiddleClamped, Hold).GetNormalized();
				const FQuat MiddleFix = (MiddleHeld * MiddleTransform.GetRotation().Inverse()).GetNormalized();
				Carry(MiddleFix, MiddleTransform.GetLocation(), EndTransform);
				MiddleTransform.SetRotation(MiddleHeld);
			}
		}
		if (Limb.bJointBlend && Limb.Weight < 1.0)
		{
			// The weight blends the turns of the arm's joints from the pose's to the solution's, each in its parent's frame; the bones keep their lengths.
			const double Share = FMath::Clamp(Limb.Weight, 0.0, 1.0);
			// Each blend goes on the way it went in the frame before (FBlendWay): the shorter way while that is the same way, which
			// is the blend as it always was, bit for bit; the longer one once the two turns have passed each other's opposite.
			FBlendWay& Way = BlendWays.FindOrAdd(Limb.EndMeshBoneIndex);
			const bool bGoesOn = Way.Frame >= FrameCount - 1;
			// The shoulder's turn begun by the way that stays nearer the joint's reference (balance.arm_blend_by_reference): from the pose to a
			// solution nearly half a turn away the two ways are all but as long, and the shorter was taken by the sign of a product near
			// nothing. A palm laid on the face of a body that lay on its back went from an arm along the body to one before the face, the
			// two turns 179 degrees apart: one way passed 47 degrees from the shoulder's reference and the arm followed it; the other, taken
			// with the decisions a frame sooner (AQ-20), passed 130 degrees from it, the target went to 166 degrees and the arm stayed caught
			// 40 cm from the face. Chosen once, in the blend's first frame, and gone on with as every blend goes on (FBlendWay).
			bool bRootLonger = false;
			if ((Limb.bBlendByReference || Limb.bBlendByLift) && !bGoesOn)
			{
				const FQuat From = RootBefore.GetRotation();
				const FQuat To = RootTransform.GetRotation();
				const FCompactPoseBoneIndex Above = Container.GetParentBoneIndex(Root);
				if (FMath::Abs(From | To) < NearHalfTurnDot && Above != INDEX_NONE)
				{
					const FQuat AboveRotation = ComponentPose.GetComponentSpaceTransform(Above).GetRotation();
					const FQuat Reference = Container.GetRefPoseTransform(Root).GetRotation();
					const FQuat Shorter = FQuat::Slerp(From, To, 0.5).GetNormalized();
					const FQuat Longer = FQuat::SlerpFullPath(From, (From | To) >= 0.0 ? To * -1.0 : To, 0.5).GetNormalized();
					if (Limb.bBlendByLift)
					{
						// (balance.arm_blend_by_lift) The way on which the elbow's lowest point over the floor, at a quarter, a half and three
						// quarters of the turn, is the higher. A floor or a trunk is what stops an arm: the way nearer the reference took the
						// elbow of an arm along the side of a body on its back down into them, and the arm stayed caught there for 2.4 s.
						const FVector Up = Component.GetRotation().UnrotateVector(FVector::UpVector);
						const FVector ElbowLocal = From.UnrotateVector(MiddleBefore.GetLocation() - RootBefore.GetLocation());
						const FQuat Far = (From | To) >= 0.0 ? To * -1.0 : To;
						const auto Lowest = [&From, &To, &Far, &ElbowLocal, &Up](bool bLonger)
						{
							double Least = TNumericLimits<double>::Max();
							for (const double At : { 0.25, 0.5, 0.75 })
							{
								const FQuat Turn = (bLonger ? FQuat::SlerpFullPath(From, Far, At) : FQuat::Slerp(From, To, At)).GetNormalized();
								Least = FMath::Min(Least, Turn.RotateVector(ElbowLocal) | Up);
							}
							return Least;
						};
						bRootLonger = Lowest(true) > Lowest(false);
					}
					else
					{
						bRootLonger = (AboveRotation.Inverse() * Longer).GetNormalized().AngularDistance(Reference) <
							(AboveRotation.Inverse() * Shorter).GetNormalized().AngularDistance(Reference);
					}
				}
			}
			const auto Blend = [&Way, bGoesOn, Share, bRootLonger](int32 Which, const FQuat& From, const FQuat& To)
			{
				if (Which == 0 && bRootLonger)
				{
					// Kept on the far side, so that the frames after go on the longer way (bLonger below).
					const FQuat Far = (From | To) >= 0.0 ? To * -1.0 : To;
					Way.From[Which] = From;
					Way.To[Which] = Far;
					return FQuat::SlerpFullPath(From, Far, Share).GetNormalized();
				}
				const FQuat FromAs = bGoesOn && (From | Way.From[Which]) < 0.0 ? From * -1.0 : From;
				const FQuat ToAs = bGoesOn && (To | Way.To[Which]) < 0.0 ? To * -1.0 : To;
				// The longer way while the two turns are apart on it. Turns that have come to agree from the far side begin anew, by
				// the shorter way (there the longer arc is a whole turn about no axis, and the engine's arithmetic divides by the
				// sine of nearly pi: the fifth reading).
				const double Side = FromAs | ToAs;
				const bool bLonger = bGoesOn && Side < 0.0 && Side > -1.0 + UE_KINDA_SMALL_NUMBER;
				// What goes on is kept as it was blended: the two turns on one side wherever the shorter way was taken.
				Way.From[Which] = FromAs;
				Way.To[Which] = bLonger || Side >= 0.0 ? ToAs : ToAs * -1.0;
				return (bLonger ? FQuat::SlerpFullPath(FromAs, ToAs, Share) : FQuat::Slerp(From, To, Share)).GetNormalized();
			};
			const FQuat RootTurned = Blend(0, RootBefore.GetRotation(), RootTransform.GetRotation());
			const FQuat MiddleLocal = Blend(1, RootBefore.GetRotation().Inverse() * MiddleBefore.GetRotation(), RootTransform.GetRotation().Inverse() * MiddleTransform.GetRotation());
			const FQuat EndLocal = Blend(2, MiddleBefore.GetRotation().Inverse() * EndRotationBefore, MiddleTransform.GetRotation().Inverse() * EndTransform.GetRotation());
			Way.Frame = FrameCount;
			const FVector MiddleOffset = RootBefore.GetRotation().UnrotateVector(MiddleBefore.GetLocation() - RootBefore.GetLocation());
			const FVector EndOffset = MiddleBefore.GetRotation().UnrotateVector(EndBefore - MiddleBefore.GetLocation());
			RootTransform.SetRotation(RootTurned);
			MiddleTransform.SetRotation((RootTurned * MiddleLocal).GetNormalized());
			MiddleTransform.SetLocation(RootTransform.GetLocation() + RootTurned.RotateVector(MiddleOffset));
			EndTransform.SetRotation((MiddleTransform.GetRotation() * EndLocal).GetNormalized());
			EndTransform.SetLocation(MiddleTransform.GetLocation() + MiddleTransform.GetRotation().RotateVector(EndOffset));
		}
		if (Limb.bEndAim)
		{
			// L3's palm: the hand's own two axes turned to the two ways given, by the weight, and no further than the wrist goes.
			const auto Frame = [](const FVector& Along, const FVector& Palm, FQuat& Out)
			{
				const FVector X = Along.GetSafeNormal();
				const FVector Y = (Palm - X * (Palm | X)).GetSafeNormal();
				if (X.IsNearlyZero() || Y.IsNearlyZero())
				{
					return false;
				}
				Out = FQuat(FMatrix(X, Y, FVector::CrossProduct(X, Y), FVector::ZeroVector));
				return true;
			};
			FQuat Wanted;
			FQuat Own;
			if (Frame(Component.GetRotation().UnrotateVector(Limb.AimAlong), Component.GetRotation().UnrotateVector(Limb.AimPalm), Wanted) &&
				Frame(Limb.AimAlongLocal, Limb.AimPalmLocal, Own))
			{
				// Held to the wrist's range first, and then blended by the weight: blended first, a hand whose arm went back to
				// the pose while its aim stayed with the chest came near half a turn from where the forearm had it, and its target
				// turned over by 154 degrees in a frame as a palm was let go (a kick at the thigh of a body that lay).
				FQuat Aimed = (Wanted * Own.Inverse()).GetNormalized();
				// A turn the wrist cannot make is not asked for: beyond AimFadeFromDeg from where the forearm has the hand the aim
				// fades, and from AimFadeToDeg it is none (the palm on the body: 90 and 130 degrees in the files; on a tabletop: 0 and 0, never faded). (Held to the range from near half a turn away, the result went from one end of
				// the range to the other between two frames: a palm on a struck thigh, its fingers asked across the forearm.)
				const double AwayDeg = FMath::RadiansToDegrees(EndTransform.GetRotation().AngularDistance(Aimed));
				const double Reachable = Limb.AimFadeToDeg > Limb.AimFadeFromDeg ? 1.0 - FMath::SmoothStep(Limb.AimFadeFromDeg, Limb.AimFadeToDeg, AwayDeg) : 1.0;
				if (Limb.AimLimits.bValid)
				{
					Aimed = FSandboxPoseRig::ClampToLimits(MiddleTransform.GetRotation(), Aimed, Limb.AimLimits);
				}
				EndTransform.SetRotation(FQuat::Slerp(EndTransform.GetRotation(), Aimed, FMath::Clamp(Limb.Weight * Limb.AimShare * Reachable, 0.0, 1.0)).GetNormalized());
			}
		}
		if (Limb.bEndInFrame)
		{
			// The pose's orientation of the end, taken relative to the given frame rather than to the component.
			const FQuat Level = (Component.GetRotation().Inverse() * Limb.EndFrame * EndTransform.GetRotation()).GetNormalized();
			EndTransform.SetRotation(FQuat::Slerp(EndTransform.GetRotation(), Level, FMath::Clamp(Limb.Weight, 0.0, 1.0)).GetNormalized());
		}
		if (Limb.EndLimits.bValid)
		{
			// Not more than the ankle can do (FSandboxLimbTarget::EndLimitWeight): the rest of the turn stays with the
			// leg. Its twist is never asked for beyond its range, on the floor either: the floor holds a foot flat,
			// but only friction holds it from turning about the shin, and a planted foot asked for 30 degrees of
			// twist against 15 was spun round by its own ankle and slid 9 cm out under the body's weight.
			FSandboxJointLimits TwistOnly = Limb.EndLimits;
			TwistOnly.bSwing1Free = true;
			TwistOnly.bSwing2Free = true;
			const FQuat Twisted = FSandboxPoseRig::ClampToLimits(MiddleTransform.GetRotation(), EndTransform.GetRotation(), TwistOnly);
			if (Limb.EndLimitWeight <= 0.0)
			{
				EndTransform.SetRotation(Twisted);
			}
			else
			{
				const FQuat Limited = FSandboxPoseRig::ClampToLimits(MiddleTransform.GetRotation(), EndTransform.GetRotation(), Limb.EndLimits);
				EndTransform.SetRotation(Limb.EndLimitWeight >= 1.0 ? Limited : FQuat::Slerp(Twisted, Limited, Limb.EndLimitWeight).GetNormalized());
			}
		}
		const FBoneTransform Placed[] = { FBoneTransform(Root, RootTransform), FBoneTransform(Middle, MiddleTransform), FBoneTransform(End, EndTransform) };
		ComponentPose.SafeSetCSBoneTransforms(Placed);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(ComponentPose), Output.Pose);
}

void USandboxAnimInstance::SetLimbTarget(int32 EndMeshBoneIndex, const FVector& WorldLocation, double Weight, double InBlendS)
{
	FLimbState* State = LimbStates.FindByPredicate([EndMeshBoneIndex](const FLimbState& Limb) { return Limb.Target.EndMeshBoneIndex == EndMeshBoneIndex; });
	if (!State)
	{
		if (Weight <= 0.0)
		{
			return;
		}
		State = &LimbStates.AddDefaulted_GetRef();
		State->Target.EndMeshBoneIndex = EndMeshBoneIndex;
	}
	State->FromWeight = State->CurrentWeight();
	State->ToWeight = FMath::Clamp(Weight, 0.0, 1.0);
	State->BlendS = InBlendS;
	State->ElapsedS = 0.0;
	State->Target.WorldLocation = WorldLocation;
	if (Weight > 0.0)
	{
		// A new placement is not the one that aimed the end (SetLimbEndAim); a limb being let go keeps its aim while its weight goes.
		State->Target.bEndAim = false;
		State->Target.FrameMeshBoneIndex = INDEX_NONE;
	}
}

void USandboxAnimInstance::SetLimbBoneFrame(int32 EndMeshBoneIndex, int32 FrameMeshBoneIndex, const FVector& Local)
{
	FLimbState* State = LimbStates.FindByPredicate([EndMeshBoneIndex](const FLimbState& Limb) { return Limb.Target.EndMeshBoneIndex == EndMeshBoneIndex; });
	if (!State)
	{
		return;
	}
	State->Target.FrameMeshBoneIndex = FrameMeshBoneIndex;
	State->Target.FrameLocal = Local;
}

void USandboxAnimInstance::SetLimbEndAim(int32 EndMeshBoneIndex, const FVector& AlongWorld, const FVector& PalmWorld, const FVector& AlongLocal, const FVector& PalmLocal,
	const FSandboxJointLimits& Limits, double Share, double FadeFromDeg, double FadeToDeg)
{
	FLimbState* State = LimbStates.FindByPredicate([EndMeshBoneIndex](const FLimbState& Limb) { return Limb.Target.EndMeshBoneIndex == EndMeshBoneIndex; });
	if (!State)
	{
		return;
	}
	State->Target.bEndAim = Share > 0.0;
	State->Target.AimShare = FMath::Clamp(Share, 0.0, 1.0);
	State->Target.AimFadeFromDeg = FadeFromDeg;
	State->Target.AimFadeToDeg = FadeToDeg;
	State->Target.AimAlong = AlongWorld;
	State->Target.AimPalm = PalmWorld;
	State->Target.AimAlongLocal = AlongLocal;
	State->Target.AimPalmLocal = PalmLocal;
	State->Target.AimLimits = Limits;
}

void USandboxAnimInstance::MoveLimbTarget(int32 EndMeshBoneIndex, const FVector& WorldLocation, const FTransform* Frame, const FQuat* EndFrame,
	double EndLimitWeight, double ReachShare)
{
	FLimbState* State = LimbStates.FindByPredicate([EndMeshBoneIndex](const FLimbState& Limb) { return Limb.Target.EndMeshBoneIndex == EndMeshBoneIndex; });
	if (!State)
	{
		return;
	}
	State->Target.WorldLocation = WorldLocation;
	State->Target.FrameMeshBoneIndex = INDEX_NONE;
	State->Target.bInFrame = Frame != nullptr;
	State->Target.Frame = Frame ? *Frame : FTransform::Identity;
	State->Target.bEndInFrame = EndFrame != nullptr;
	State->Target.EndFrame = EndFrame ? *EndFrame : FQuat::Identity;
	State->Target.EndLimitWeight = FMath::Clamp(EndLimitWeight, 0.0, 1.0);
	State->Target.ReachShare = FMath::Max(ReachShare, 0.0);
}

double USandboxAnimInstance::GetLimbGoalWeight(int32 EndMeshBoneIndex) const
{
	const FLimbState* State = LimbStates.FindByPredicate([EndMeshBoneIndex](const FLimbState& Limb) { return Limb.Target.EndMeshBoneIndex == EndMeshBoneIndex; });
	return State ? State->ToWeight : 0.0;
}

double USandboxAnimInstance::GetLimbWeight(int32 EndMeshBoneIndex) const
{
	const FLimbState* State = LimbStates.FindByPredicate([EndMeshBoneIndex](const FLimbState& Limb) { return Limb.Target.EndMeshBoneIndex == EndMeshBoneIndex; });
	return State ? State->CurrentWeight() : 0.0;
}

FAnimInstanceProxy* USandboxAnimInstance::CreateAnimInstanceProxy()
{
	return new FSandboxAnimInstanceProxy(this);
}

void USandboxAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}
