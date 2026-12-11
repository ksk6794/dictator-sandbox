#include "SandboxStruggle.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodyMuscles.h"

#include "SandboxBodyController.h"
#include "SandboxHeldArms.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxOffer.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::PlacesLimbItself;


namespace
{
	// Decision 492: a struggling limb's target nearer its root than this is moved along the straight line (no direction to turn); a
	// fixed tolerance of the arithmetic, under any limb's reach.
	constexpr double MinArcRadiusCm = 2.0;
	// A turn of the target by more than this goes over the top (the vertical's side), so that a heel or a hand turned to the other side
	// of its root rises over it rather than sweeping into the floor or the other limb; the nearer way below it. Fixed: only says "the
	// far side".
	constexpr double ArcOverDeg = 120.0;
}

void FSandboxStruggle::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStruggle);
	static const FName Ends[4] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")), FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	static const FName Chains[4][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) },
		{ FName(TEXT("foot_l")), FName(TEXT("calf_l")), FName(TEXT("thigh_l")) }, { FName(TEXT("foot_r")), FName(TEXT("calf_r")), FName(TEXT("thigh_r")) } };
	static const ESandboxLimb Limbs[4] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm, ESandboxLimb::LeftLeg, ESandboxLimb::RightLeg };
	const FSandboxBehaviourTuning& Limits = Body.Tuning.Behaviour;
	// A drag of a body that lies begins (hands that pull it with struggle_from_n in all for perception.react_s: decision 18's drag, which
	// waits for the pelvis to move at walking pace, came 1.7 s into a drag by the wrists): whether it struggles in it is drawn once
	// (decision 44: a share struggle_chance of drags; with no seed, the fixed answer: it does).
	// A body that lies, held by two hands at least (decisions 18 and 44: one hand does not drag a lying body; the hand that took a hand
	// offered helps it up). It struggles only while it lies: a get-up that begins ends the struggle (the independent reading found attempts
	// in the get-up, against the clip and the held arm's answer).
	const bool bDown = Body.States.Now == ESandboxBodyState::Lying;
	double PullN = 0.0;
	for (const FSandboxBodyHold& Each : Body.Sense.Holds)
	{
		PullN += Each.ForceN;
	}
	PulledS = PullsLying(bDown, Body.Sense.Holds.Num(), PullN, Limits.StruggleFromN) ? PulledS + DeltaTime : 0.0;
	// Which way the hands pull it, over the floor (a free leg digs in against it).
	FVector PullWay = FVector::ZeroVector;
	for (const FSandboxBodyHold& Each : Body.Sense.Holds)
	{
		PullWay += Each.PullN;
	}
	PullWay.Z = 0.0;
	const bool bDragged = IsDraggedLying(Limits.Struggle > 0.5, bDown, PulledS, Body.Tuning.Perception.ReactS);
	if (bDragged && !Run.bActive)
	{
		Run = FSandboxStruggleRun();
		Run.bActive = true;
		Run.bStruggles = Body.Chance.Choose(FSandboxChance::EPurpose::Struggle, Limits.StruggleChance, /*bFixedAnswer*/ true);
		Run.NextAttemptS = Body.ElapsedS + Body.Tuning.Perception.ReactS;
		FSandboxBehaviourView::FStruggle& Record = Body.BehaviourView.Struggles.AddDefaulted_GetRef();
		Record.StartS = Body.ElapsedS;
		Record.HoldsAtStart = Body.Sense.Holds.Num();
		Record.bStruggles = Run.bStruggles;
		Run.Record = Body.BehaviourView.Struggles.Num() - 1;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s it is dragged by %d hand(s) and %s"), Body.ElapsedS, Body.Sense.Holds.Num(),
			Run.bStruggles ? TEXT("struggles") : TEXT("does not struggle"));
	}
	if (Run.bActive)
	{
		FSandboxBehaviourView::FStruggle& Record = Body.BehaviourView.Struggles[Run.Record];
		Run.NoHoldS = Body.Sense.Holds.Num() == 0 ? Run.NoHoldS + DeltaTime : 0.0;
		if (PullWay.Size() >= Limits.StruggleFromN)
		{
			Run.DragWay = PullWay.GetSafeNormal();
		}
		// Free: every grip off, by the grips' own rules or let go, once it has struggled.
		if (Body.Sense.Holds.Num() == 0 && Record.FreedS < 0.0 && Record.Attempts > 0)
		{
			Record.FreedS = Body.ElapsedS;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s no hand holds it any more (%d attempt(s))"), Body.ElapsedS, Record.Attempts);
		}
		// Over once nothing has held it for struggle_every_s, or the switch is off, or it no longer lies (it gets up, or stands).
		if (Run.NoHoldS >= Limits.StruggleEveryS || Limits.Struggle <= 0.5 || Body.States.Now != ESandboxBodyState::Lying)
		{
			Record.EndedS = Body.ElapsedS;
			Run.bActive = false;
			Run.bAttempting = false;
		}
	}
	// The attempts: each with a vigour drawn from struggle_vigour_min to 1 (with no seed, 1).
	if (Run.bActive && Run.bStruggles && Body.Sense.Holds.Num() > 0)
	{
		if (!Run.bAttempting && Body.ElapsedS >= Run.NextAttemptS - KINDA_SMALL_NUMBER)
		{
			Run.bAttempting = true;
			Run.AttemptUntilS = Body.ElapsedS + Limits.StruggleAttemptS;
			Run.NextAttemptS = Run.AttemptUntilS + Limits.StruggleEveryS;
			Run.Vigour = FMath::Lerp(Limits.StruggleVigourMin, 1.0, Body.Chance.Draw(FSandboxChance::EPurpose::Vigour, 1.0));
			FSandboxBehaviourView::FStruggle& Record = Body.BehaviourView.Struggles[Run.Record];
			++Record.Attempts;
			Record.Vigours.Add(Run.Vigour);
			UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s it struggles (attempt %d, vigour %.2f)"), Body.ElapsedS, Record.Attempts, Run.Vigour);
		}
		if (Run.bAttempting && Body.ElapsedS >= Run.AttemptUntilS - KINDA_SMALL_NUMBER)
		{
			Run.bAttempting = false;
		}
	}
	else
	{
		Run.bAttempting = false;
	}
	// Each held limb pulled in while an attempt lasts (the hold's answer, as the arbiter gives it): an arm's hand toward its shoulder, a
	// leg's foot toward its hip, along the line to where it is held; let go over struggle_blend_s after, carried with the chest or the
	// pelvis until its weight has gone (unless another user has placed the limb since).
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	const FSandboxSensedBody* Pelvis = Body.SenseBody(Body.Tuning.Rig.Pelvis);
	bool bChanged = false;
	for (int32 Limb = 0; Limb < 4 && Animation; ++Limb)
	{
		const FSandboxBodyHold* Hold = nullptr;
		for (const FSandboxBodyHold& Each : Body.Sense.Holds)
		{
			if (Each.Bone == Chains[Limb][0] || Each.Bone == Chains[Limb][1] || Each.Bone == Chains[Limb][2])
			{
				Hold = &Each;
				break;
			}
		}
		const FSandboxSensedBody* Frame = Limb < 2 ? Chest : Pelvis;
		const bool bFrame = Frame && Frame->IsValidBodyInstance();
		// A free leg digs in: its heel set on the floor, struggle_leg_in_cm from its hip, away from where the hands pull (the struggle's
		// own pull against them, by the floor's friction under the heel).
		const bool bDigIn = Limb >= 2 && !Hold && !Run.DragWay.IsNearlyZero();
		const bool bWant = Run.bAttempting && (Hold || bDigIn) && Body.LimbClaims.WouldHold(Limbs[Limb], ESandboxLimbUser::HoldAnswer);
		const int32 End = Body.Mesh->GetBoneIndex(Ends[Limb]);
		if (bWant)
		{
			const FVector Root = Body.Mesh->GetBoneLocation(Chains[Limb][2]);
			FVector Point;
			if (Hold)
			{
				Point = Root + (Hold->PointCm - Root).GetSafeNormal() * (Limb < 2 ? Limits.StrugglePullInCm : Limits.StruggleLegInCm);
			}
			else
			{
				// The limb's end is the ankle, which stands FootStandHeightCm over the sole (on the floor itself, the leg was asked to push
				// the ankle into the floor: the independent reading).
				Point = Root - Run.DragWay * Limits.StruggleLegInCm;
				Point.Z = Body.GetUpFloorZ() + Body.FootStandHeightCm[Limb - 2];
			}
			if (!bPlaced[Limb])
			{
				PlaceLimb(Limb, Point, Run.Vigour, /*bNewPole*/ true);
				bPlaced[Limb] = true;
				bReleasing[Limb] = false;
			}
			else
			{
				// behaviour.struggle_target_mps: the target goes on toward where the attempt asks no faster than this (the way a free leg
				// digs in against turns at once when a grip of two goes).
				if (Limits.StruggleTargetMps > 0.0)
				{
					const double StepCm = Limits.StruggleTargetMps * 100.0 * DeltaTime;
					const FVector From = Target[Limb] - Root;
					const FVector To = Point - Root;
					// Decision 492 (behaviour.struggle_target_arc): round the root, not across it. Along the straight line a heel's target
					// turned from where the hand held it to where the free leg digs in passed 6 cm from the hip, and the thigh turned 70.8
					// degrees in a tick.
					if (Limits.StruggleTargetArc > 0.5 && From.Size() > MinArcRadiusCm && To.Size() > MinArcRadiusCm)
					{
						const FVector FromDir = From.GetSafeNormal();
						const FVector ToDir = To.GetSafeNormal();
						const double AngleRad = FMath::Acos(FMath::Clamp(FVector::DotProduct(FromDir, ToDir), -1.0, 1.0));
						// Over the top past ArcOverDeg (the plane of the target and the vertical, turned upward first), or the nearer way.
						FVector Axis = FVector::CrossProduct(FromDir, ToDir);
						if (AngleRad > FMath::DegreesToRadians(ArcOverDeg) || Axis.SizeSquared() < KINDA_SMALL_NUMBER)
						{
							Axis = FVector::CrossProduct(FromDir, FVector::UpVector);
						}
						const double ArcRad = StepCm / From.Size();
						FVector Dir = ToDir;
						if (Axis.Normalize() && AngleRad > ArcRad)
						{
							Dir = FQuat(Axis, ArcRad).RotateVector(FromDir);
						}
						Point = Root + Dir * (From.Size() + FMath::Clamp(To.Size() - From.Size(), -StepCm, StepCm));
					}
					else
					{
						Point = Target[Limb] + (Point - Target[Limb]).GetClampedToMaxSize(StepCm);
					}
				}
				Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::HoldAnswer, *Animation, End, Point);
				Target[Limb] = Point;
			}
		}
		else if (bPlaced[Limb])
		{
			// Taken by a user that places the limb itself (a scenario's target, the fall's, the steps', the guard's): that user's target is
			// the limb's now, and the struggle does not write over it (the independent reading); a leg's settings go at once.
			const ESandboxLimbUser Holder = Body.LimbClaims.Holder(Limbs[Limb]);
			const bool bPlacer = PlacesLimbItself(Holder);
			bPlaced[Limb] = false;
			if (bPlacer)
			{
				bReleasing[Limb] = false;
				if (Limb >= 2)
				{
					Animation->ClearLimbSettings(End);
				}
			}
			else
			{
				PlaceLimb(Limb, Target[Limb], 0.0, /*bNewPole*/ false);
				bReleasing[Limb] = true;
				if (bFrame)
				{
					ReleaseInFrame[Limb] = Frame->GetUnrealWorldTransform().InverseTransformPositionNoScale(Target[Limb]);
				}
			}
		}
		else if (bReleasing[Limb])
		{
			const ESandboxLimbUser Holder = Body.LimbClaims.Holder(Limbs[Limb]);
			// (An offered arm takes it back by placing it again, which ends this release: UpdateOffer. Stopped here while the offer had not
			// placed it, its target was left at a point of the world.)
			const bool bOthers = PlacesLimbItself(Holder) || (Limb < 2 && Body.HeldArms->Answer(Limb) != 0);
			if (bOthers || !bFrame || Animation->GetLimbWeight(End) <= 0.0)
			{
				bReleasing[Limb] = false;
				// A leg's own settings go with it, whoever has it now (the steps' feet and a scenario's leg target set none, and a limb with
				// settings is solved as an arm: the body staggered and fell after a struggle).
				if (Limb >= 2)
				{
					Animation->ClearLimbSettings(End);
				}
			}
			else
			{
				Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::HoldAnswer, *Animation, End, Frame->GetUnrealWorldTransform().TransformPositionNoScale(ReleaseInFrame[Limb]));
			}
		}
		// The limb's muscles: in by the vigour while it is pulled in, out over struggle_blend_s (nothing at all while every share is 0).
		const double Wanted = bPlaced[Limb] ? Run.Vigour : 0.0;
		if (Share[Limb] != Wanted)
		{
			const double Step = Limits.StruggleBlendS > 0.0 ? DeltaTime / Limits.StruggleBlendS : 1.0;
			Share[Limb] = Wanted > Share[Limb] ? FMath::Min(Share[Limb] + Step, Wanted) : FMath::Max(Share[Limb] - Step, Wanted);
			bChanged = true;
		}
	}
	if (bChanged)
	{
		Body.PartBodyMuscles->PushTuningToControls();
	}
}

void FSandboxStruggle::PlaceLimb(int32 Limb, const FVector& Point, double Weight, bool bNewPole)
{
	static const FName Ends[4] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")), FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(Ends[Limb]);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	const FSandboxSensedBody* Upper = Root != INDEX_NONE ? Body.SenseBody(Skeleton.GetBoneName(Root)) : nullptr;
	if (!Animation || !Upper || !Upper->IsValidBodyInstance())
	{
		return;
	}
	// (AQ-12, the night's review: a limb the claims refuse is not bent or ranged either, and keeps its target.)
	if (!Body.PartBodyLimbs->MayWriteLimb(ESandboxLimbUser::HoldAnswer, End, Weight > 0.0 ? FSandboxLimbClaims::EWrite::Place : FSandboxLimbClaims::EWrite::LetGo))
	{
		return;
	}
	if (bNewPole || LimbPole[Limb].IsNearlyZero())
	{
		if (Limb < 2)
		{
			LimbPole[Limb] = Body.PartBodyLimbs->ArmPoleAcross(Limb, Point);
		}
		else
		{
			// A leg drawn up: the knee forward and a little out (the mesh's space, forward +y), only its part across the line from the hip.
			const FVector Reach = Body.Mesh->GetComponentTransform().InverseTransformVectorNoScale(Point - Upper->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
			const FVector Across = FVector(Limb == 2 ? 0.2 : -0.2, 1.0, 0.0).GetSafeNormal();
			const FVector Pole = (Across - Reach * (Across | Reach)).GetSafeNormal();
			LimbPole[Limb] = Pole.IsNearlyZero() ? Across : Pole;
		}
	}
	Animation->SetLimbBend(End, LimbPole[Limb], FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
	FSandboxJointLimits RootLimits;
	FSandboxJointLimits MiddleLimits;
	if (FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Root), RootLimits) && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Middle), MiddleLimits))
	{
		Animation->SetLimbRanges(End, RootLimits, MiddleLimits);
	}
	Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::HoldAnswer, TEXT("Struggle"), *Animation, End, Point, Weight, Body.Tuning.Behaviour.StruggleBlendS);
	Target[Limb] = Point;
}

bool FSandboxStruggle::IsActive() const
{
	return Body.Tuning.Behaviour.Struggle > 0.5 || Run.bActive || Share[0] > 0.0 || Share[1] > 0.0 || Share[2] > 0.0 || Share[3] > 0.0 ||
		bReleasing[0] || bReleasing[1] || bReleasing[2] || bReleasing[3];
}

void FSandboxStruggle::ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const
{
	// R10, step 7: a limb pulled in by a struggle, by muscles of the struggle's, in by its share (the attempt's vigour).
	static const FName StruggleBones[4][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) },
		{ FName(TEXT("foot_l")), FName(TEXT("calf_l")), FName(TEXT("thigh_l")) }, { FName(TEXT("foot_r")), FName(TEXT("calf_r")), FName(TEXT("thigh_r")) } };
	for (int32 Limb = 0; Limb < 4; ++Limb)
	{
		if (Share[Limb] > 0.0 && (ChildBone == StruggleBones[Limb][0] || ChildBone == StruggleBones[Limb][1] || ChildBone == StruggleBones[Limb][2]))
		{
			const double Wanted = Limb < 2 ? Body.Tuning.Behaviour.StruggleArmsNmPerRad : Body.Tuning.Behaviour.StruggleLegsNmPerRad;
			const double LimbShare = FMath::Min(Share[Limb], 1.0);
			Values.StiffnessNmPerRad = FMath::Lerp(Values.StiffnessNmPerRad, FMath::Max(Values.StiffnessNmPerRad, Wanted), LimbShare);
			// A yank: the cap on torque comes up with the vigour (0 is no cap: left as it is).
			if (Values.MaxTorqueNm > 0.0)
			{
				Values.MaxTorqueNm = FMath::Lerp(Values.MaxTorqueNm, FMath::Max(Values.MaxTorqueNm, Body.Tuning.Behaviour.StruggleMaxTorqueNm), LimbShare);
			}
		}
	}
}
