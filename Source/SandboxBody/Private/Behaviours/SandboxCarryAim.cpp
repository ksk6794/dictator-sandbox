#include "SandboxCarryAim.h"

#include "SandboxBodyController.h"
#include "SandboxPullWalk.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxCover.h"
#include "SandboxGetUp.h"
#include "SandboxTablePalms.h"
#include "SandboxOffer.h"
#include "SandboxStruggle.h"
#include "SandboxFall.h"

void FSandboxCarryAim::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateCarry);
	// Decision 243's trial: a clip asked for from outside that leads the standing body (SetClipPose with a lead).
	const bool bClipLed = Body.IsClipLed();
	// R4 after decision 248 (balance.clip_lead_assist_off): the assist let go as a lead begins and given back as it ends, in the tick it does
	// (a lead's end by its release or a hit also pushes them as it stands the body anew, EnterState).
	if (Body.IsClipLedAssistOff() != Body.bAssistLetForLead)
	{
		Body.bAssistLetForLead = Body.IsClipLedAssistOff();
		Body.PushTuningToControls();
	}
	bool bLed = Body.IsLed() || bClipLed;
	if (bLed && !Body.Carry.IsCreated())
	{
		FString Error;
		if (!Body.Carry.Create(Body.Control, Body.Mesh, Error))
		{
			Body.bCarryBroken = true;
			Body.CarryBrokenReason = FString::Printf(TEXT("the carry's springs could not be made: %s"), *Error);
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: the get-up is not led: %s"), *Error);
			bLed = false;
		}
	}
	// Audit 10 (getup.carry_step_mps): what counts as a step of a target, and how many there were.
	Body.Carry.SetStepLimit(Body.Tuning.GetUp.CarryStepMps * 100.0);
	Body.BehaviourView.CarrySteps = Body.Carry.GetSteps();
	if (Body.States.Now == ESandboxBodyState::GetUp)
	{
		CountLed(bLed);
	}
	if (!bLed && CarryShare <= 0.0)
	{
		// Nothing is carried and nothing fades: a run that never got up does nothing here.
		bCarryAimed = false;
		return;
	}
	if (Body.bCarryBroken)
	{
		return;
	}
	// Decision 274 (balance.clip_lead_finish): a lead that finishes its step after a hit is dropped as the clip sets that foot down, or at the
	// longest.
	if (bClipLed && Body.ClipLead.FinishSide != INDEX_NONE && !Body.ClipLead.bFinishToStop)
	{
		const int32 Swinging = Body.ClipSwingingFoot();
		if (Swinging != Body.ClipLead.FinishSide || Body.ElapsedS >= Body.ClipLead.FinishUntilS - 1.0e-6)
		{
			Body.DropClipLead(Swinging != Body.ClipLead.FinishSide ? FString(TEXT("the step the hit found is finished")) : FString(TEXT("the step the hit found took too long")));
			return;
		}
	}
	const FSandboxClipPose* Clip = bClipLed ? Body.FindClip(Body.ClipLead.Path) : bLed ? Body.FindClip(Body.GetUpRunner->State().Path) : nullptr;
	if (Clip && bClipLed)
	{
		if (!bCarryAimed)
		{
			Body.Carry.ForgetTargets();
		}
		// Decision 244's trial (balance.clip_lead_anchor_s): a foot the clip sets down is where the body's foot came down. The clip's frame
		// is moved along the floor, over anchor_s, by how far the body's foot is from the clip's as the clip plants it, so that the pelvis is
		// led over the foot that stands and not away from it (led as laid, the foot that bore the weight slid while the body went on). The
		// first lead's feet are where it was laid; a lead that goes on from another anchors to the foot it begins on.
		if (Body.Tuning.Balance.ClipLeadAnchorS > 0.0 || Body.Tuning.Balance.ClipLeadFeetHeld > 0.5 || Body.Tuning.Balance.ClipLeadFootIk > 0.5 ||
			Body.LeadValues().FeetOwn > 0.5)
		{
			const FName FootBones[2] = { Body.Tuning.Rig.FootLeft, Body.Tuning.Rig.FootRight };
			const double BackS = 1.0 / 30.0;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				FTransform Now;
				FTransform Before;
				const FSandboxSensedBody* Foot = Body.SenseBody(FootBones[Side]);
				if (!Foot || !Clip->ReachedBodyAt(FootBones[Side], Body.ClipHold.TimeS, Now) ||
					!Clip->ReachedBodyAt(FootBones[Side], FMath::Max(Body.ClipHold.TimeS - BackS, 0.0), Before))
				{
					continue;
				}
				const double SpeedMps = FVector::Dist2D(Now.GetLocation(), Before.GetLocation()) * Body.ClipLead.Scale * 0.01 / BackS;
				const bool bPlanted = SpeedMps < Body.Tuning.Balance.ClipLeadPlantMps;
				// (balance.clip_lead_feet_held) The assist's foot is anchored where the body's foot is as the clip sets it down, and at the lead's start.
				if (bPlanted && (!Body.ClipLead.bPlantsSeen || !Body.ClipLead.bPlanted[Side]) && Body.Tuning.Balance.ClipLeadFeetHeld > 0.5)
				{
					Body.AnchorFeet(Side);
				}
				// (balance.clip_lead_feet_own) Where the body's foot is as the clip sets it down, or as the body's touches while the clip's slows
				// (clip_lead_touch_mps), and at the lead's start.
				// (A foot that bears a fifth of the weight is down: a fixed design constant, decision 261.)
				constexpr double BearingShare = 0.2;
				const bool bTouched = Body.Tuning.Balance.ClipLeadTouchMps > 0.0 && Body.WeightN > 0.0 && SpeedMps < Body.Tuning.Balance.ClipLeadTouchMps &&
					Body.Sense.Balance.FootForceN[Side] >= BearingShare * Body.WeightN;
				const bool bHold = bPlanted || bTouched;
				if (bHold && !Body.ClipLead.bOwnHeld[Side])
				{
					Body.ClipLead.FootHold[Side] = Foot->GetUnrealWorldTransform();
					Body.ClipLead.FootHold[Side].SetScale3D(FVector::OneVector);
				}
				// Held while the clip's foot is down or the body's bears on it while the clip's is slow; let go as the clip's moves on.
				Body.ClipLead.bOwnHeld[Side] = bHold;
				// (balance.clip_lead_foot_ik) The legs place the feet: one in the air where the clip has it, higher by the lift; one set down where it came down.
				if (Body.Tuning.Balance.ClipLeadFootIk > 0.5)
				{
					if (!bPlanted)
					{
						const FVector World = Body.ClipLead.Frame.TransformPosition(Now.GetLocation() * Body.ClipLead.Scale);
						const double Lift = Body.Tuning.Balance.ClipLeadSwingLiftCm * FMath::Clamp((SpeedMps - Body.Tuning.Balance.ClipLeadPlantMps) / 0.5, 0.0, 1.0);
						Body.PlaceFoot(Side, USandboxBodyController::EPlacement::Swing, World + FVector(0.0, 0.0, Lift), USandboxBodyController::EFrame::Actual, Body.Tuning.Balance.ClipLeadFootIkBlendS);
					}
					else if (!Body.ClipLead.bPlantsSeen || !Body.ClipLead.bPlanted[Side])
					{
						Body.PlaceFoot(Side, USandboxBodyController::EPlacement::Planted, Body.FlatFootPoint(Side), USandboxBodyController::EFrame::Actual, Body.Tuning.Balance.ClipLeadFootIkBlendS);
					}
				}
				if (Body.Tuning.Balance.ClipLeadAnchorS > 0.0 && bPlanted && (Body.ClipLead.bPlantsSeen ? !Body.ClipLead.bPlanted[Side] : Body.ClipLead.bContinued))
				{
					const FVector ClipWorld = Body.ClipLead.Frame.TransformPosition(Now.GetLocation() * Body.ClipLead.Scale);
					const FVector BodyAt = Foot->GetUnrealWorldTransform().GetLocation();
					Body.ClipLead.PendingCm = FVector(BodyAt.X - ClipWorld.X, BodyAt.Y - ClipWorld.Y, 0.0);
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip sets the %s foot down at %.2f s; its frame goes %.1f cm along the floor to the body's foot"),
						Side == 0 ? TEXT("left") : TEXT("right"), Body.ClipHold.TimeS, Body.ClipLead.PendingCm.Size());
				}
				Body.ClipLead.bPlanted[Side] = bPlanted;
				Body.ClipLead.bLifted = Body.ClipLead.bLifted || (!bPlanted && Body.ClipLead.bPlantsSeen);
			}
			Body.ClipLead.bPlantsSeen = true;
			const FVector Move = Body.Tuning.Balance.ClipLeadAnchorS > 0.0 ? Body.ClipLead.PendingCm * FMath::Min(DeltaTime / Body.Tuning.Balance.ClipLeadAnchorS, 1.0) : FVector::ZeroVector;
			Body.ClipLead.Frame.AddToTranslation(Move);
			Body.ClipLead.PendingCm -= Move;
		}
		// Decision 247 (balance.clip_lead_trunk_upright): the bodies above the pelvis turned back about the pelvis's target.
		const FQuat Upright = Body.ClipLeadUpright();
		FTransform PelvisGoal;
		const bool bUpright = !Upright.Equals(FQuat::Identity) && Clip->ReachedBodyAt(Body.Tuning.Rig.Pelvis, Body.ClipHold.TimeS, PelvisGoal);
		if (bUpright)
		{
			PelvisGoal.SetLocation(PelvisGoal.GetLocation() * Body.ClipLead.Scale);
			PelvisGoal = PelvisGoal * Body.ClipLead.Frame;
		}
		// R4's steps every way (balance.clip_lead_legs_own): how far, along the floor, each foot that feet_own holds stands from where the clip
		// has it; its calf's and thigh's targets go that way too (a foot held while the leg above it was led to the clip's place was dragged
		// by its own leg: the neutral starts' stance is 43 cm on a diagonal, the body's side by side).
		FVector LegsOwn[2] = { FVector::ZeroVector, FVector::ZeroVector };
		if (Body.LeadValues().LegsOwn > 0.0 && Body.LeadValues().FeetOwn > 0.5)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				FTransform ClipFoot;
				if (Body.ClipLead.bOwnHeld[Side] && Clip->ReachedBodyAt(Side == 0 ? Body.Tuning.Rig.FootLeft : Body.Tuning.Rig.FootRight, Body.ClipHold.TimeS, ClipFoot))
				{
					const FVector ClipAt = Body.ClipLead.Frame.TransformPosition(ClipFoot.GetLocation() * Body.ClipLead.Scale);
					const FVector Hold = Body.ClipLead.FootHold[Side].GetLocation();
					LegsOwn[Side] = FVector(Hold.X - ClipAt.X, Hold.Y - ClipAt.Y, 0.0) * Body.LeadValues().LegsOwn;
				}
			}
		}
		for (int32 Index = 0; Index < Body.Carry.Num(); ++Index)
		{
			FTransform InClip;
			if (Clip->ReachedBodyAt(Body.Carry.BoneAt(Index), Body.ClipHold.TimeS, InClip))
			{
				InClip.SetLocation(InClip.GetLocation() * Body.ClipLead.Scale);
				FTransform Goal = InClip * Body.ClipLead.Frame;
				if (!LegsOwn[0].IsZero() || !LegsOwn[1].IsZero())
				{
					// The calf whole, the thigh half: it hangs from the pelvis, which the clip leads (fixed design shares, decision 261).
					constexpr double CalfShare = 1.0;
					constexpr double ThighShare = 0.5;
					const FName Bone = Body.Carry.BoneAt(Index);
					for (int32 Side = 0; Side < 2; ++Side)
					{
						const double Share = Bone == Body.CalfBoneName[Side] ? CalfShare : Bone == Body.ThighBoneName[Side] ? ThighShare : 0.0;
						Goal.AddToTranslation(LegsOwn[Side] * Share);
					}
				}
				if (bUpright)
				{
					const bool bBelow = Body.Carry.BoneAt(Index) == Body.Tuning.Rig.Pelvis || Body.BoneTable.Of(Body.Carry.BoneAt(Index)).bLegSegment;
					if (!bBelow)
					{
						const FVector About = PelvisGoal.GetLocation();
						Goal = FTransform((Upright * Goal.GetRotation()).GetNormalized(), About + Upright.RotateVector(Goal.GetLocation() - About));
					}
				}
				// Decision 245 (balance.clip_lead_feet_own): a foot the clip has down stays where the body's foot came down, along the floor; its
				// height and its turn are the clip's, flat. (Held whole as it came down, a foot set down on its toe was held on it, 14 cm up, to
				// the end of the walk.)
				if (Body.LeadValues().FeetOwn > 0.5)
				{
					for (int32 Side = 0; Side < 2; ++Side)
					{
						if (Body.ClipLead.bOwnHeld[Side] && Body.Carry.BoneAt(Index) == (Side == 0 ? Body.Tuning.Rig.FootLeft : Body.Tuning.Rig.FootRight))
						{
							const FVector Hold = Body.ClipLead.FootHold[Side].GetLocation();
							Goal.SetLocation(FVector(Hold.X, Hold.Y, Goal.GetLocation().Z));
						}
					}
				}
				// Decision 245 (balance.clip_lead_start_blend_s): from where each body was as the lead began, eased.
				if (Body.LeadValues().StartBlendS > 0.0 && !Body.ClipLead.bContinued)
				{
					if (Body.ClipLead.StartS < 0.0)
					{
						Body.ClipLead.StartS = Body.ElapsedS;
					}
					const FSandboxSensedBody* Now = Body.SenseBody(Body.Carry.BoneAt(Index));
					if (!Body.ClipLead.StartBodies.Contains(Body.Carry.BoneAt(Index)) && Now && Now->IsValidBodyInstance())
					{
						FTransform Was = Now->GetUnrealWorldTransform();
						Was.SetScale3D(FVector::OneVector);
						Body.ClipLead.StartBodies.Add(Body.Carry.BoneAt(Index), Was);
					}
					const double Over = FMath::SmoothStep(0.0, 1.0, FMath::Min((Body.ElapsedS - Body.ClipLead.StartS) / Body.LeadValues().StartBlendS, 1.0));
					if (const FTransform* Was = Over < 1.0 ? Body.ClipLead.StartBodies.Find(Body.Carry.BoneAt(Index)) : nullptr)
					{
						Goal = FTransform(FQuat::Slerp(Was->GetRotation(), Goal.GetRotation(), Over).GetNormalized(), FMath::Lerp(Was->GetLocation(), Goal.GetLocation(), Over));
					}
				}
				// Decision 244's trial (balance.clip_lead_unload_share): above the legs, toward the foot that stands while the clip waits.
				if (!Body.ClipLead.ShiftCm.IsNearlyZero())
				{
					if (!Body.BoneTable.Of(Body.Carry.BoneAt(Index)).bLegSegment)
					{
						Goal.AddToTranslation(Body.ClipLead.ShiftCm);
					}
				}
				// Audit 10 (balance.clip_lead_cross_s): a lead that goes on from another clip crosses from where the clip before had
				// each body, moved on as it went, to where this clip has it. (At once, the targets of the hands and the feet stepped
				// by centimetres in the handover's frame, and the carry's damping toward its target's velocity, which is that step
				// over a frame, struck every body: a hand from 2.3 to 6.3 m/s in one frame and back, a foot 4 cm along the floor.)
				if (Body.Tuning.Balance.ClipLeadCrossS > 0.0 && Body.ClipLead.bContinued)
				{
					if (Body.ClipLead.CrossFromS < 0.0)
					{
						FTransform Onward;
						if (Body.Carry.TargetOnward(Index, DeltaTime, Onward))
						{
							Body.ClipLead.CrossOff.Add(Index, FTransform((Onward.GetRotation() * Goal.GetRotation().Inverse()).GetShortestArcWith(FQuat::Identity),
								Onward.GetLocation() - Goal.GetLocation()));
						}
					}
					const double Left = Body.ClipLead.CrossFromS < 0.0 ? 1.0 : 1.0 - FMath::SmoothStep(0.0, 1.0, (Body.ElapsedS - Body.ClipLead.CrossFromS) / Body.Tuning.Balance.ClipLeadCrossS);
					if (const FTransform* Off = Left > 0.0 ? Body.ClipLead.CrossOff.Find(Index) : nullptr)
					{
						Goal = FTransform((FQuat::Slerp(FQuat::Identity, Off->GetRotation(), Left) * Goal.GetRotation()).GetNormalized(), Goal.GetLocation() + Off->GetLocation() * Left);
					}
				}
				// Decision 481 (balance.pull_walk_held_yield): while a turned walk's stop past a hand that holds on sets its foot down, no body
				// but that foot, its calf and its toes is led further along the walk's way than it is. (Led on, the stop's carry pushed the body
				// past the hand with 1000 to 2300 N for 0.54 s while the hand pulled back with up to 1070 N, and the body, let go, reeled back
				// off it. Held back above the legs alone, the standing leg was led on and the body stepped more.)
				if (Body.Tuning.Balance.PullWalkHeldYield > 0.5 && Body.PullWalker->State().bActive && Body.PullWalker->State().bPastHeld &&
					Body.ClipLead.FinishSide != INDEX_NONE && !Body.PullWalker->State().Dir.IsNearlyZero())
				{
					const FName At = Body.Carry.BoneAt(Index);
					const FSandboxSensedBody* Now = Body.SenseBody(At);
					if (Now && Now->IsValidBodyInstance() && At != Body.FootBoneName[Body.ClipLead.FinishSide] && At != Body.CalfBoneName[Body.ClipLead.FinishSide] &&
						(Body.ToeBoneName[Body.ClipLead.FinishSide].IsNone() || At != Body.ToeBoneName[Body.ClipLead.FinishSide]))
					{
						const FVector Way(Body.PullWalker->State().Dir.GetSafeNormal(), 0.0);
						const double AheadCm = FVector::DotProduct(Goal.GetLocation() - Now->GetUnrealWorldTransform().GetLocation(), Way);
						if (AheadCm > 0.0)
						{
							Goal.AddToTranslation(-Way * AheadCm);
						}
					}
				}
				Body.Carry.SetTarget(Index, Goal, DeltaTime);
			}
		}
		if (Body.ClipLead.bContinued && Body.ClipLead.CrossFromS < 0.0)
		{
			Body.ClipLead.CrossFromS = Body.ElapsedS;
		}
		// Up over poses.blend_s to the lead's share.
		const double Step = Body.Tuning.Poses.BlendS > 0.0 ? DeltaTime / Body.Tuning.Poses.BlendS : 1.0;
		CarryShare = FMath::Min(CarryShare + Step, Body.ClipLead.Share);
		// (Read only, decision 244's trial: every 0.05 s of the clip, how far the pelvis and each foot are from where the clip has them,
		// along the clip's way (+ ahead) and across it, and the floor's push on each foot.)
		const int32 Tenth = FMath::FloorToInt32(Body.ClipHold.TimeS / 0.05);
		if (Tenth != Body.ClipLeadLogged)
		{
			Body.ClipLeadLogged = Tenth;
			const FVector Way = Body.ClipLead.Frame.GetRotation().RotateVector(FVector::YAxisVector);
			FString Line;
			const FName Bones[3] = { Body.Tuning.Rig.Pelvis, Body.Tuning.Rig.FootLeft, Body.Tuning.Rig.FootRight };
			for (const FName& Bone : Bones)
			{
				const int32 Index = Body.Carry.IndexOf(Bone);
				FVector Goal;
				FVector At;
				if (Index != INDEX_NONE && Body.Carry.ComOf(Index, Goal, At))
				{
					const FVector Off = At - Goal;
					const double Along = FVector::DotProduct(FVector(Off.X, Off.Y, 0.0), Way);
					const double Across = FVector::CrossProduct(Way, FVector(Off.X, Off.Y, 0.0)).Z;
					Line += FString::Printf(TEXT(" %s %+.1f along %+.1f across %+.1f up;"), *Bone.ToString(), Along, Across, Off.Z);
				}
			}
			FVector NetN = FVector::ZeroVector;
			Body.Carry.LoadN(Settings(), Body.Carry.GetShare(), &NetN);
			const TCHAR* Modes[4] = { TEXT("none"), TEXT("swing"), TEXT("planted"), TEXT("other") };
			UE_LOG(LogSandbox, Display, TEXT("Body controller: led at %.2f s:%s feet %.0f and %.0f N; the carry %+.0f N along, %+.0f N up; placements %s, %s; clip feet %s, %s"),
				Body.ClipHold.TimeS, *Line, Body.Sense.Balance.FootForceN[0], Body.Sense.Balance.FootForceN[1], FVector::DotProduct(FVector(NetN.X, NetN.Y, 0.0), Way), NetN.Z,
				Modes[FMath::Min(static_cast<int32>(Body.Placement[0].Mode), 3)], Modes[FMath::Min(static_cast<int32>(Body.Placement[1].Mode), 3)],
				Body.ClipLead.bPlanted[0] ? TEXT("down") : TEXT("air"), Body.ClipLead.bPlanted[1] ? TEXT("down") : TEXT("air"));
		}
	}
	else if (Clip)
	{
		if (!bCarryAimed)
		{
			Body.Carry.ForgetTargets();
		}
		// Decision 22 (getup.start_blend_s): from where each body lay to where the clip has it, by the clip layer's own cross.
		const double WholeOver = Body.GetUpRunner->State().bStartBlend && Body.ClipHold.CrossShare < 1.0 ? FMath::SmoothStep(0.0, 1.0, Body.ClipHold.CrossShare) : 1.0;
		// L6 (getup.start_order): each body's target goes with its own part of the start.
		const bool bByPart = Body.GetUpRunner->State().bStartBlend && Body.ClipHold.CrossShare < 1.0 && Body.ClipHold.FromPart.Num() > 0;
		const FReferenceSkeleton& CarrySkeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		for (int32 Index = 0; Index < Body.Carry.Num(); ++Index)
		{
			FTransform InClip;
			if (Clip->ReachedBodyAt(Body.Carry.BoneAt(Index), Body.ClipHold.TimeS, InClip))
			{
				FTransform Goal = InClip * Body.GetUpRunner->State().Frame;
				if (Body.Tuning.GetUp.FitFloor > 0.0)
				{
					Goal.AddToTranslation(FVector(0.0, 0.0, Body.GetUpRunner->State().FitCm));
				}
				const double StartOver = bByPart ? Body.StartPartOver(Body.StartPartOf(CarrySkeleton.FindBoneIndex(Body.Carry.BoneAt(Index)))) : WholeOver;
				const FTransform* Lay = StartOver < 1.0 ? Body.GetUpRunner->State().StartBodies.Find(Body.Carry.BoneAt(Index)) : nullptr;
				if (Lay)
				{
					Goal = FTransform(FQuat::Slerp(Lay->GetRotation(), Goal.GetRotation(), StartOver).GetNormalized(),
						FMath::Lerp(Lay->GetLocation(), Goal.GetLocation(), StartOver));
				}
				Body.Carry.SetTarget(Index, Goal, DeltaTime);
			}
		}
		// C27 of the reference itself, as the body's own is measured (MeasureGetUpShape): read only, for a subscriber (AQ-13).
		if (Body.Telemetry.IsRead() && Body.GetUpView.RiseClipTrunkDeg < 0.0)
		{
			FTransform Pelvis;
			FTransform Chest;
			FTransform Feet[2];
			if (Clip->ReachedBodyAt(Body.Tuning.Rig.Pelvis, Body.ClipHold.TimeS, Pelvis) && Clip->ReachedBodyAt(Body.Tuning.Rig.Chest, Body.ClipHold.TimeS, Chest) &&
				Clip->ReachedBodyAt(Body.Tuning.Rig.FootLeft, Body.ClipHold.TimeS, Feet[0]) && Clip->ReachedBodyAt(Body.Tuning.Rig.FootRight, Body.ClipHold.TimeS, Feet[1]))
			{
				const FVector PelvisCm = (Pelvis * Body.GetUpRunner->State().Frame).GetLocation();
				const double FitCm = Body.Tuning.GetUp.FitFloor > 0.0 ? Body.GetUpRunner->State().FitCm : 0.0;
				if (PelvisCm.Z + FitCm - Body.GetUpFloorZ() >= 70.0)
				{
					const FVector Trunk = (Chest * Body.GetUpRunner->State().Frame).GetLocation() - PelvisCm;
					Body.GetUpView.RiseClipTrunkDeg = FMath::RadiansToDegrees(FMath::Atan2(Trunk.Size2D(), Trunk.Z));
					Body.GetUpView.RiseClipFeetCm = FMath::Max(FVector::Dist2D((Feet[0] * Body.GetUpRunner->State().Frame).GetLocation(), PelvisCm),
						FVector::Dist2D((Feet[1] * Body.GetUpRunner->State().Frame).GetLocation(), PelvisCm));
				}
			}
		}
		// Up with the get-up's ease (after a roll, from when the clip began); a share left from a get-up that has just ended is not
		// taken down by a new one.
		CarryShare = FMath::Max(CarryShare, Body.CarryEase());
	}
	else if (bLed && Body.TablePalms->State().bPalming && Body.TablePalms->State().LayBodies.Num() > 0)
	{
		// Decision 202: while the palms come onto the tabletop the world holds every body where it lay (as a clip's start holds it at its
		// first tick, decision 22), the palms' arms left out (FSandboxTablePalms::CarryShare): an arm whose hand the edge or the tabletop holds back
		// pushed the body over the tabletop. Up with the get-up's ease.
		if (!bCarryAimed)
		{
			Body.Carry.ForgetTargets();
		}
		for (int32 Index = 0; Index < Body.Carry.Num(); ++Index)
		{
			if (const FTransform* Lay = Body.TablePalms->State().LayBodies.Find(Body.Carry.BoneAt(Index)))
			{
				Body.Carry.SetTarget(Index, *Lay, DeltaTime);
			}
		}
		CarryShare = FMath::Max(CarryShare, Body.GetUpEase());
	}
	else
	{
		// Down by its own clock, the last targets kept: let go in one step, the body would drop what the world still held.
		if (bCarryAimed)
		{
			Body.Carry.ForgetTargets();
		}
		// R10, step 5: after an attempt given up afraid the world's pull goes over behaviour.lower_release_s, so that a body lowered to a
		// pose it began from sitting sinks the rest of the way instead of dropping (exact otherwise: the get-up's own release).
		// (Not after a cover of a struck place, behaviour.protect: a hit takes authority away, and the get-up's own release is kept; the independent
		// reading's find.)
		// getup.strict_release 2 (c): a body that lies keeps the rest only for the get-up's own release (the budget of a lying body is 0).
		const bool bLyingRelease = Body.Tuning.GetUp.StrictRelease > 1.5 && Body.States.Now == ESandboxBodyState::Lying;
		// The same after an attempt turned back for a hand offered (decision 94), lowered by the same way.
		const double ReleaseS = (Body.bAfraidGivenUp || Body.bOfferedGivenUp) && !bLyingRelease && Body.Tuning.Behaviour.LowerReleaseS > 0.0 ? Body.Tuning.Behaviour.LowerReleaseS : Body.Tuning.GetUp.CarryReleaseS;
		CarryShare = ReleaseS > 0.0 ? FMath::Max(CarryShare - DeltaTime / ReleaseS, 0.0) : 0.0;
	}
	bCarryAimed = Clip != nullptr || (bLed && Body.TablePalms->State().bPalming && Body.TablePalms->State().LayBodies.Num() > 0);
	// A press or a hold from outside takes the world's pull away, in proportion: what a hand does to a body getting up is for the
	// body's own muscles to answer. At the force that holds a get-up down (getup.hold_force_n) nothing is left of it. It goes at
	// once and comes back by the release's clock. (Without this, one hand that held the chest was torn off and two that pressed
	// did not slow the body: the world got it up against them.)
	//
	// A hold is not part of that press (decision 14): it takes the springs off its own chain instead, the held body and the bodies
	// between it and the pelvis, at once; the rest of the body is led as before. (R1's hold, part of the press, took the pull off the
	// whole body; getup.hold_by_body chose between the two until the audit of 28 November 2026.)
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	const double Pressed = Limits.HoldForceN > 0.0 ? FMath::Clamp(Body.SustainedContactN.Size() / Limits.HoldForceN, 0.0, 1.0) : 0.0;
	const double Free = 1.0 - Pressed;
	// Nothing of the pull comes back once the attempt has ended and the share only goes down (a hand still holding a body that gave
	// up, or a blow that felled it, was pulled at again as the shares recovered over the fade; found in the review of the whole night,
	// 27 November 2026).
	const bool bFading = !bLed;
	CarryFree = Free < CarryFree || Limits.CarryReleaseS <= 0.0 ? Free : bFading ? CarryFree : FMath::Min(Free, CarryFree + DeltaTime / Limits.CarryReleaseS);
	// How far a blow moves the struck body from where the carry has it, for a second after it (read only, in every mode).
	if (Clip && Body.States.Now == ESandboxBodyState::GetUp && Body.HitWatchUntilS >= Body.ElapsedS)
	{
		const int32 Struck = Body.Carry.IndexOf(Body.HitWatchBone);
		FVector TargetComCm;
		FVector ComCm;
		if (Struck != INDEX_NONE && Body.Carry.ComOf(Struck, TargetComCm, ComCm))
		{
			Body.GetUpView.HitOffCm = FMath::Max(Body.GetUpView.HitOffCm, FVector::Dist(TargetComCm, ComCm));
		}
	}
	// Decision 20: what the hits left of the share, which then comes back by its own clock.
	// R7's question (getup.lift_cap_share, 0.9 in the files): a carry that holds the whole body in the air (both feet carrying nothing, the world giving
	// more than that share of its weight upward) eases off over lift_drop_s, and comes back over lift_back_s once it does not.
	if (Limits.LiftCapShare > 0.0 && !bFading && Body.Sense.Balance.bValid)
	{
		FVector LiftNetN = FVector::ZeroVector;
		Body.Carry.LoadN(Settings(), Body.Carry.GetShare(), &LiftNetN);
		// (Once easing, it eases on down to lift_release_share of the cap: a limiter without a gap switched on and off every frame; the reading.)
		const double CapN = (LiftFree < 1.0 ? Limits.LiftReleaseShare : 1.0) * Limits.LiftCapShare * Body.WeightN;
		const bool bLifting = Body.Sense.Balance.FootForceN[0] <= 0.0 && Body.Sense.Balance.FootForceN[1] <= 0.0 && LiftNetN.Z > CapN;
		LiftFree = bLifting ? FMath::Max(LiftFree - (Limits.LiftDropS > 0.0 ? DeltaTime / Limits.LiftDropS : 1.0), 0.0)
			: FMath::Min(LiftFree + (Limits.LiftBackS > 0.0 ? DeltaTime / Limits.LiftBackS : 1.0), 1.0);
	}
	const double Share = FMath::SmoothStep(0.0, 1.0, CarryShare) * CarryFree * FMath::Clamp(Body.HitFree, 0.0, 1.0) * LiftFree;
	// R4's stumble within the lead (balance.clip_stumble_led): the share comes back at the stumble's pace, and the stumble is over once the
	// share is whole or the lead has ended.
	Body.bLedStumble = Body.bLedStumble && Body.IsClipLed();
	const double HitBackS = Body.bLedStumble ? Body.Tuning.Balance.ClipStumbleLedBackS : Limits.HitBackS;
	if (!bFading)
	{
		Body.HitFree = HitBackS > 0.0 ? FMath::Min(Body.HitFree + DeltaTime / HitBackS, 1.0) : 1.0;
		Body.bLedStumble = Body.bLedStumble && Body.HitFree < 1.0;
	}
	// R2, step 10 (getup.fit_free_z): a body the clip has on its floor that touches the world is carried by the floor, not pulled up or
	// down by the world.
	TArray<double> Verticals;
	if (Limits.FitFreeZ > 0.5)
	{
		// Without a clip (the fade after an attempt) every body has its vertical spring back.
		if (Clip)
		{
			Body.FreeVerticals(Verticals);
		}
		else
		{
			Verticals.Init(1.0, Body.Carry.Num());
		}
	}
	// Decision 244's trial (balance.clip_lead_vertical): a body a clip leads bears its weight on its legs; the world lifts it by this share.
	if (bClipLed && Body.Tuning.Balance.ClipLeadVertical < 1.0)
	{
		Verticals.Init(Body.Tuning.Balance.ClipLeadVertical, Body.Carry.Num());
	}
	if (CarryBodyFree.Num() != Body.Carry.Num())
	{
		CarryBodyFree.Init(1.0, Body.Carry.Num());
	}
	TArray<double, TInlineAllocator<32>> Held;
	Held.Init(0.0, Body.Carry.Num());
	double HeldN = 0.0;
	// Counted while any pull is left, the fade after an attempt included.
	for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
	{
		const int32 Index = Body.Carry.IndexOf(Hold.Bone);
		if (Index != INDEX_NONE && Limits.HoldChainFullN > 0.0)
		{
			FSandboxCarry::ChainHolds(Body.Carry.GetParents(), Index, FMath::RoundToInt32(Limits.HoldChain), Hold.ForceN / Limits.HoldChainFullN, Held);
			HeldN += Hold.ForceN;
		}
		// L4 (getup.hit_frees_part): a part a hand holds is the hold's to answer (above), not the hit's: the hand that struck it as it
		// took hold does not leave it without the pull.
		if (Index != INDEX_NONE && CarryHitFree.IsValidIndex(Index))
		{
			CarryHitFree[Index] = 1.0;
		}
	}
	// What every body keeps at most, in a chain or not (getup.hold_rest_full_n; 0: the rest is led whole).
	const double RestKept = Limits.HoldRestFullN > 0.0 ? 1.0 - FMath::Clamp(HeldN / Limits.HoldRestFullN, 0.0, 1.0) : 1.0;
	for (int32 Index = 0; Index < Body.Carry.Num(); ++Index)
	{
		const double Wanted = FMath::Min(1.0 - (1.0 - Limits.HoldChainShare) * Held[Index], RestKept);
		double& Kept = CarryBodyFree[Index];
		Kept = Wanted < Kept || Limits.CarryReleaseS <= 0.0 ? Wanted : bFading ? Kept : FMath::Min(Wanted, Kept + DeltaTime / Limits.CarryReleaseS);
	}
	// L4 (getup.hit_frees_part): a struck part's own share, coming back over hit_back_s.
	// Decision 202: the arms whose palms lie on the tabletop are the palms' (nothing at all while none does).
	const bool bTableArms = Body.TablePalms->State().bPlaced[0] || Body.TablePalms->State().bPlaced[1] || Body.TablePalms->State().bReleasing[0] || Body.TablePalms->State().bReleasing[1] ||
		Body.TablePalms->State().bStepPlaced || Body.TablePalms->State().bStepReleasing;
	if (bTableArms && CarryHitFree.Num() != Body.Carry.Num())
	{
		TArray<double, TInlineAllocator<32>> Shares;
		for (int32 Index = 0; Index < Body.Carry.Num(); ++Index)
		{
			Shares.Add(CarryBodyFree[Index] * Body.TablePalms->CarryShare(Body.Carry.BoneAt(Index)));
		}
		Body.Carry.Apply(Settings(), Share, Shares, Verticals);
		return;
	}
	if (CarryHitFree.Num() == Body.Carry.Num())
	{
		TArray<double, TInlineAllocator<32>> Shares;
		for (int32 Index = 0; Index < Body.Carry.Num(); ++Index)
		{
			Shares.Add(CarryBodyFree[Index] * CarryHitFree[Index] * (bTableArms ? Body.TablePalms->CarryShare(Body.Carry.BoneAt(Index)) : 1.0));
			// (Not while the pull fades after an attempt, as HitFree does not come back then.)
			if (!bFading)
			{
				CarryHitFree[Index] = HitBackS > 0.0 ? FMath::Min(CarryHitFree[Index] + DeltaTime / HitBackS, 1.0) : 1.0;
			}
		}
		Body.Carry.Apply(Settings(), Share, Shares, Verticals);
		return;
	}
	Body.Carry.Apply(Settings(), Share, CarryBodyFree, Verticals);
}

void FSandboxCarryAim::TakeByHit(double ImpulseNs, const TCHAR* When, FName StruckBone)
{
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	if (Limits.CarryYieldNs <= 0.0)
	{
		return;
	}
	// L4's half while getting up (getup.hit_frees_part): the struck body and its neighbours are let go of the world's pull at once and
	// whole, on every way a hit takes the pull (while led, as an attempt is given up, as it is given up to cover the struck place).
	const int32 Struck = Limits.HitFreesPart > 0.5 && !StruckBone.IsNone() ? Body.Carry.IndexOf(StruckBone) : INDEX_NONE;
	if (Struck != INDEX_NONE)
	{
		if (CarryHitFree.Num() != Body.Carry.Num())
		{
			CarryHitFree.Init(1.0, Body.Carry.Num());
		}
		// The struck body, then getup.hit_frees_links steps of the carry's tree from it (its parent and children, theirs, ...).
		TArray<bool, TInlineAllocator<32>> Freed;
		SpreadFreed(Body.Carry.GetParents(), Body.Carry.Num(), Struck, FMath::RoundToInt32(Limits.HitFreesLinks), Freed);
		// Whole from getup.hit_frees_full_ns, in proportion below it (a hand that closes on the trunk is felt as hits of a few N*s).
		const double Kept = KeptOfStruck(ImpulseNs, Limits.HitFreesFullNs);
		for (int32 Index = 0; Index < Body.Carry.Num(); ++Index)
		{
			if (Freed[Index])
			{
				CarryHitFree[Index] = FMath::Min(CarryHitFree[Index], Kept);
			}
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the struck %s and the bodies next to it are let go of the world's pull at %.3f s"), *StruckBone.ToString(), Body.ElapsedS);
	}
	// What a hit takes beyond the whole share is owed (decision 34): the share stays at 0 until its clock has given that much back (a
	// blow of 200 N*s keeps the world off for 2.3 times hit_back_s). At most ten shares are owed.
	Body.HitFree = HitFreeAfter(Body.HitFree, ImpulseNs, Limits.CarryYieldNs);
	// The get-up's figure counts the hits of a get-up, not those of the fade after it (getup.strict_release).
	if (Body.IsLed())
	{
		Body.GetUpView.HitFreeMin = FMath::Min(Body.GetUpView.HitFreeMin, FMath::Max(Body.HitFree, 0.0));
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: a hit of %.1f N*s %s leaves %.2f of the world's pull (%.2f)"), ImpulseNs, When, FMath::Max(Body.HitFree, 0.0), Body.HitFree);
}

FSandboxCarrySettings FSandboxCarryAim::Settings() const
{
	FSandboxCarrySettings Settings;
	if (Body.bOwnLead)
	{
		// A lead the body began by itself (a pull's walk) has its own springs and caps.
		Settings.LinearNPerMPerKg = Body.Tuning.Balance.OwnLeadCarryNPerMPerKg;
		Settings.AngularNmPerRadPerKg = Body.Tuning.Balance.OwnLeadCarryNmPerRadPerKg;
		Settings.DampingS = Body.Tuning.Balance.OwnLeadCarryDampingS;
		Settings.MaxWeights = Body.Tuning.Balance.OwnLeadCarryMaxWeights;
		Settings.MaxUpWeights = Body.Tuning.Balance.OwnLeadCarryMaxUpWeights;
		Settings.MaxNmPerKg = Body.Tuning.Balance.OwnLeadCarryMaxNmPerKg;
		return Settings;
	}
	Settings.LinearNPerMPerKg = Body.Tuning.GetUp.CarryNPerMPerKg;
	Settings.AngularNmPerRadPerKg = Body.Tuning.GetUp.CarryNmPerRadPerKg;
	Settings.DampingS = Body.Tuning.GetUp.CarryDampingS;
	Settings.MaxWeights = Body.Tuning.GetUp.CarryMaxWeights;
	Settings.MaxUpWeights = Body.Tuning.GetUp.CarryMaxUpWeights;
	Settings.MaxNmPerKg = Body.Tuning.GetUp.CarryMaxNmPerKg;
	// The caps stay whole under a press (CapShare 1); only the springs' share goes down with it. With the caps taken down as well,
	// 2 bodies of 50 stood under a press of 300 N (15 without, 13 before the led get-up) and one hand still did not hold.
	return Settings;
}

void FSandboxCarryAim::CountLed(bool bLed)
{
	// Decision 17: every attempt that asked for the led get-up is counted, once, as led or not, with the reason. Read only.
	if (!Body.GetUpRunner->State().bCarryAsked || Body.GetUpRunner->State().bLedCounted)
	{
		return;
	}
	Body.GetUpRunner->MarkLedCounted();
	if (bLed)
	{
		++Body.GetUpView.LedAttempts;
		return;
	}
	++Body.GetUpView.NotLedAttempts;
	Body.GetUpView.NotLed = Body.CarryBrokenReason;
	UE_LOG(LogSandbox, Warning, TEXT("Body controller: the get-up at %.2f s cannot be led: %s; it is given up and the body stays down"),
		Body.ElapsedS, *Body.GetUpView.NotLed);
}

double FSandboxCarryAim::HoldPaceForceN() const
{
	// The press from contacts and what the hands pull with (decision 14): their sum as vectors, as SustainedN adds them (decision 31's
	// sum of their sizes, getup.hold_sum, went on 29 November, decision 87). The press counts at getup.hold_press_pace of its force.
	const double PressShare = Body.Tuning.GetUp.HoldPressPace;
	// R10, step 8's rest (decision 47): in the get-up a hand offered and taken began, a hand that pulls within offer_along_deg of straight up
	// helps the body up: it does not slow the clip (every get-up clip lifts the body; a pull down or along the floor is a hold as ever).
	const bool bHelped = Body.Offer->State().bActive && Body.Offer->State().bTaken && Body.States.Now == ESandboxBodyState::GetUp;
	const double CosAlong = FMath::Cos(FMath::DegreesToRadians(Body.Tuning.Behaviour.OfferAlongDeg));
	// Only the hand that took the hand offered helps (decision 47 speaks of that pull; any other hand is a hold as ever).
	const FName Helper = Body.Offer->State().Hand;
	const auto Helps = [bHelped, CosAlong, Helper](const FSandboxBodyHold& Hold)
	{
		return bHelped && Hold.Holder == Helper && !Hold.PullN.IsNearlyZero() && Hold.PullN.GetSafeNormal().Z >= CosAlong;
	};
	FVector SumN = Body.SustainedContactN * PressShare;
	for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
	{
		SumN += Helps(Hold) ? FVector::ZeroVector : Hold.PullN;
	}
	return SumN.Size();
}

void FSandboxCarryAim::SpreadFreed(const TArray<int32>& Parents, int32 Num, int32 Struck, int32 Links, TArray<bool, TInlineAllocator<32>>& OutFreed)
{
	OutFreed.Init(false, Num);
	OutFreed[Struck] = true;
	for (int32 Step = 0; Step < Links; ++Step)
	{
		TArray<bool, TInlineAllocator<32>> Next = OutFreed;
		for (int32 Index = 0; Index < Num; ++Index)
		{
			const int32 Parent = Parents.IsValidIndex(Index) ? Parents[Index] : INDEX_NONE;
			if (Parent != INDEX_NONE && Parent < Num && (OutFreed[Index] || OutFreed[Parent]))
			{
				Next[Index] = true;
				Next[Parent] = true;
			}
		}
		OutFreed = Next;
	}
}
