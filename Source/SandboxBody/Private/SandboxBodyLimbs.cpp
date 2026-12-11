#include "SandboxBodyLimbs.h"
#include "SandboxBodyController.h"
#include "SandboxBodyGaze.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyFeet.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxPullWalk.h"
#include "Behaviours/SandboxGetUp.h"
#include "Behaviours/SandboxTablePalms.h"
#include "Behaviours/SandboxFall.h"
#include "Behaviours/SandboxCover.h"
#include "Behaviours/SandboxStruggle.h"
#include "Behaviours/SandboxOffer.h"
#include "Behaviours/SandboxCoverPalms.h"
#include "Behaviours/SandboxKnockdownFace.h"
#include "SandboxBodyShared.h"
#include "Behaviours/SandboxHurtTrunk.h"
#include "Behaviours/SandboxHurtLeg.h"
#include "Behaviours/SandboxHoldHand.h"
#include "Behaviours/SandboxBellyHold.h"
#include "Behaviours/SandboxFaceHold.h"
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

using SandboxBodyShared::ArmLimbs;
using SandboxBodyShared::HeldChain;
using SandboxBodyShared::LegLimbs;

void FSandboxBodyLimbs::UpdateLimbClaims(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateLimbClaims);
	// R10, step 3: every user's ask, made from its own state as this tick's decisions are taken (after the fall's run and the get-up's,
	// before the held arm, the steps and the fall's reach of this tick, whose asks are then a tick old in the record). Read only: nothing
	// here changes a target; the held arm asks whether it holds its arm (UpdateHeldArms).
	Body.LimbClaims.BeginTick();
	// A scenario's own targets (SetFootTarget from outside), and the fall's reach (N6), which places the hands through the same call.
	static const FName Ends[4] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")), FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	static const ESandboxLimb EndLimbs[4] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm, ESandboxLimb::LeftLeg, ESandboxLimb::RightLeg };
	for (int32 End = 0; End < 4 && Body.PlacedFeet.Num() > 0; ++End)
	{
		if (Body.PlacedFeet.Contains(Body.Mesh->GetBoneIndex(Ends[End])))
		{
			Body.LimbClaims.Ask(EndLimbs[End], ESandboxLimbUser::Script);
		}
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// R3's catch, coming in, holding or easing out.
		if (Body.FallRunner->Run.bCatching[Side] || Body.FallRunner->Run.bReleasing[Side])
		{
			Body.LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Fall);
		}
		// The steps' feet, swinging or planted, of a body that stands (a lying body keeps the placement its standing left: the struggle
		// found its legs held by balance in the record).
		if (Body.Placement[Side].Mode != USandboxBodyController::EPlacement::None && Body.IsUpright())
		{
			Body.LimbClaims.Ask(LegLimbs[Side], ESandboxLimbUser::Balance);
		}
	}
	// The cover of a struck place, and a get-up turned back and lowered (the whole body: the protective pose, or the clip run back).
	const bool bCovering = Body.Tuning.Behaviour.Protect > 0.5 && Body.ElapsedS < Body.Cover->UntilS;
	const bool bLowering = Body.States.Now == ESandboxBodyState::GetUp && Body.GetUpRunner->Run.bLowering;
	if ((Body.Cover->bPosed && bCovering) || bLowering)
	{
		Body.LimbClaims.AskAll(ESandboxLimbUser::Protect);
	}
	// Staying down covered while afraid with the player near.
	if (Body.Cover->bPosed && !bCovering)
	{
		Body.LimbClaims.AskAll(ESandboxLimbUser::Disposition);
	}
	if (Body.GuardSide == 0 || Body.GuardSide == 1)
	{
		Body.LimbClaims.Ask(ArmLimbs[Body.GuardSide], ESandboxLimbUser::Guard);
	}
	// L7 (perception.guard_both): the second guarding arm too.
	if (Body.GuardSecond == 0 || Body.GuardSecond == 1)
	{
		Body.LimbClaims.Ask(ArmLimbs[Body.GuardSecond], ESandboxLimbUser::Guard);
	}
	// R5, C37: the hand that holds the face is an arm to the face, as the guard's; C38's two hands at the belly the same. Laid as a palm
	// (L3), they are the palm's (decision 140, item 3: above the cover and the guard).
	if (Body.FaceHold->HandSide == 0 || Body.FaceHold->HandSide == 1)
	{
		Body.LimbClaims.Ask(ArmLimbs[Body.FaceHold->HandSide], Body.PalmRun[Body.FaceHold->HandSide].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard);
	}
	if (Body.BellyHold->bOn && Body.BellyHold->bPlaced)
	{
		Body.LimbClaims.Ask(ArmLimbs[0], Body.PalmRun[0].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard);
		Body.LimbClaims.Ask(ArmLimbs[1], Body.PalmRun[1].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard);
	}
	// Audit 10 (life.hold_hand, life.hurt_leg): the hand at what holds the trunk and the hand on a hurt thigh are palms too.
	if (Body.HoldHand->HandSide >= 0 && Body.PalmRun[Body.HoldHand->HandSide].bOn)
	{
		Body.LimbClaims.Ask(ArmLimbs[Body.HoldHand->HandSide], ESandboxLimbUser::Palm);
	}
	if (Body.HurtLeg->HandSide >= 0 && Body.PalmRun[Body.HurtLeg->HandSide].bOn)
	{
		Body.LimbClaims.Ask(ArmLimbs[Body.HurtLeg->HandSide], ESandboxLimbUser::Palm);
	}
	if (Body.HurtTrunk->HandSide >= 0 && Body.PalmRun[Body.HurtTrunk->HandSide].bOn)
	{
		Body.LimbClaims.Ask(ArmLimbs[Body.HurtTrunk->HandSide], ESandboxLimbUser::Palm);
	}
	// L3: the palms on the face after a knockdown and over a cover on the floor (nothing while neither is on).
	for (int32 Side = 0; Side < 2 && (Body.KnockdownFace->bOn || Body.CoverPalms->bOn); ++Side)
	{
		if ((Body.KnockdownFace->bOn && Body.KnockdownFace->bPalm[Side]) || (Body.CoverPalms->bOn && Body.CoverPalms->bPalm[Side]))
		{
			Body.LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Palm);
		}
	}
	// And a hold's hand while it is let go (ReleaseHoldHand), as R3's catch easing out: it still has weight; a palm's the same, as a palm.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Body.PalmRun[Side].bLetting)
		{
			Body.LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Palm);
		}
		else if (Body.bHoldReleasing[Side])
		{
			Body.LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Guard);
		}
	}
	// R2's held arm: a hand on its chain while a clip leads the body (UpdateHeldArms answers it if it holds the arm). Not the arm of a hand
	// offered and taken: that hand helps the body up (give_hand), and the arm goes with the clip, held where the player's hand has it.
	// The same for the arm by which a pull leads the body through a walk (balance.pull_walk): it goes with the hand.
	const bool bArmAnsweredGettingUp = Body.States.Now == ESandboxBodyState::GetUp && !Body.GetUpRunner->Run.bRolling && !Body.GetUpRunner->Run.Path.IsEmpty();
	if ((bArmAnsweredGettingUp || Body.PullWalker->Run.bActive) && FMath::RoundToInt32(Body.Tuning.GetUp.ArmAnswer) > 0)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (Body.Offer->Run.bActive && Body.Offer->Run.bTaken && Side == Body.Offer->Run.Side)
			{
				continue;
			}
			for (const FSandboxBodyHold& Each : Body.Sense.Holds)
			{
				if (Each.Bone == HeldChain[Side][0] || Each.Bone == HeldChain[Side][1] || Each.Bone == HeldChain[Side][2])
				{
					Body.LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::HoldAnswer);
					break;
				}
			}
		}
	}
	// A commanded get-up under way, and the arm of a hand offered (its side as chosen by the last tick).
	if (Body.bGetUpCommanded && Body.States.Now == ESandboxBodyState::GetUp)
	{
		Body.LimbClaims.AskAll(ESandboxLimbUser::Command);
	}
	if (Body.Offer->Run.bActive && Body.Offer->Run.bPlaced && (Body.Offer->Run.Side == 0 || Body.Offer->Run.Side == 1))
	{
		Body.LimbClaims.Ask(ArmLimbs[Body.Offer->Run.Side], ESandboxLimbUser::Command);
	}
	// A struggle's attempt: the limbs it pulls in, as the hold's answer (the arms and the legs held).
	for (int32 Side = 0; Side < 2 && Body.Struggle->Run.bAttempting; ++Side)
	{
		if (Body.Struggle->bPlaced[Side])
		{
			Body.LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::HoldAnswer);
		}
		if (Body.Struggle->bPlaced[2 + Side])
		{
			Body.LimbClaims.Ask(LegLimbs[Side], ESandboxLimbUser::HoldAnswer);
		}
	}
	// Decision 202: the palms on the tabletop, laid and being let go.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Body.TablePalms->Run.bPlaced[Side] || Body.TablePalms->Run.bReleasing[Side])
		{
			Body.LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Palm);
		}
		if ((Body.TablePalms->Run.bStepPlaced || Body.TablePalms->Run.bStepReleasing) && Body.TablePalms->Run.StepSide == Side)
		{
			Body.LimbClaims.Ask(LegLimbs[Side], ESandboxLimbUser::Palm);
		}
		// Decision 203: the graded guard's arms.
		if (Body.bGradedPlaced[Side])
		{
			Body.LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Guard);
		}
	}
	Body.LimbClaims.EndTick(Body.ElapsedS, DeltaTime);
	// Measuring only (decision 137): palms that hold a place of a body that lies, or are being let go from one.
	Body.BehaviourView.bPalmsHoldLyingNow = Body.States.Now == ESandboxBodyState::Lying &&
		(Body.KnockdownFace->bOn || Body.CoverPalms->bOn || ((Body.PalmRun[0].bOn || Body.PalmRun[0].bLetting || Body.PalmRun[1].bOn || Body.PalmRun[1].bLetting) && !Body.IsUpright()));
}


bool FSandboxBodyLimbs::ClaimLimbWrite(ESandboxLimbUser User, int32 EndMeshBoneIndex, FSandboxLimbClaims::EWrite Kind)
{
	static const FName Ends[4] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")), FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	static const ESandboxLimb EndLimbs[4] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm, ESandboxLimb::LeftLeg, ESandboxLimb::RightLeg };
	const FName EndBone = Body.Mesh ? Body.Mesh->GetBoneName(EndMeshBoneIndex) : NAME_None;
	for (int32 Slot = 0; Slot < 4; ++Slot)
	{
		if (EndBone != Ends[Slot])
		{
			continue;
		}
		const ESandboxLimbUser Holder = Body.LimbClaims.Holder(EndLimbs[Slot]);
		const ESandboxLimbUser Placer = Body.LimbClaims.GetPlacer(EndLimbs[Slot]);
		const bool bRefuse = Body.Tuning.Behaviour.LimbsByClaims > 0.5;
		// The first write against the claims of each kind in a run, in the log (the counts are the record's): logged when the write was
		// counted against the claims, so that the log and the count agree (the night's review: a move of a target its user lets go is not).
		const ESandboxLimbUser Against = Kind == FSandboxLimbClaims::EWrite::LetGo ? Placer : Holder;
		const int32 AgainstBefore = Against != ESandboxLimbUser::None ? Body.LimbClaims.GetWritesAgainst(EndLimbs[Slot], User, Against) : 0;
		const bool bAhead = Body.LimbClaims.Write(EndLimbs[Slot], User, Kind, bRefuse);
		if (Against != ESandboxLimbUser::None && Body.LimbClaims.GetWritesAgainst(EndLimbs[Slot], User, Against) > AgainstBefore)
		{
			static const TCHAR* Kinds[3] = { TEXT("places"), TEXT("moves"), TEXT("lets go")};
			const FString Key = FString::Printf(TEXT("%s|%s|%s|%d"), FSandboxLimbClaims::UserName(User), FSandboxLimbClaims::UserName(Against),
				FSandboxLimbClaims::LimbName(EndLimbs[Slot]), static_cast<int32>(Kind));
			if (!LimbWritersLogged.Contains(Key))
			{
				LimbWritersLogged.Add(Key);
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: AQ-12 at %.3f s: %s %s the %s against the claims, which give it to %s%s"), Body.ElapsedS,
					FSandboxLimbClaims::UserName(User), Kinds[static_cast<int32>(Kind)], FSandboxLimbClaims::LimbName(EndLimbs[Slot]),
					FSandboxLimbClaims::UserName(Against), bAhead ? TEXT("") : TEXT(" (refused)"));
			}
		}
		return bAhead;
	}
	return true;
}


bool FSandboxBodyLimbs::MayWriteLimb(ESandboxLimbUser User, int32 EndMeshBoneIndex, FSandboxLimbClaims::EWrite Kind)
{
	static const FName Ends[4] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")), FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	static const ESandboxLimb EndLimbs[4] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm, ESandboxLimb::LeftLeg, ESandboxLimb::RightLeg };
	if (Body.Tuning.Behaviour.LimbsByClaims <= 0.5)
	{
		return true;
	}
	const FName EndBone = Body.Mesh ? Body.Mesh->GetBoneName(EndMeshBoneIndex) : NAME_None;
	for (int32 Slot = 0; Slot < 4; ++Slot)
	{
		if (EndBone == Ends[Slot])
		{
			return !Body.LimbClaims.IsAgainst(EndLimbs[Slot], User, Kind) || ClaimLimbWrite(User, EndMeshBoneIndex, Kind);
		}
	}
	return true;
}


bool FSandboxBodyLimbs::WriteLimbTarget(ESandboxLimbUser User, const TCHAR* Writer, USandboxAnimInstance& Animation, int32 EndMeshBoneIndex, const FVector& WorldLocation,
	double Weight, double BlendS)
{
	if (!ClaimLimbWrite(User, EndMeshBoneIndex, Weight > 0.0 ? FSandboxLimbClaims::EWrite::Place : FSandboxLimbClaims::EWrite::LetGo))
	{
		return false;
	}
	WriteLimbTargetClaimed(Writer, Animation, EndMeshBoneIndex, WorldLocation, Weight, BlendS);
	return true;
}


bool FSandboxBodyLimbs::MoveLimb(ESandboxLimbUser User, USandboxAnimInstance& Animation, int32 EndMeshBoneIndex, const FVector& WorldLocation, const FTransform* Frame,
	const FQuat* EndFrame, double EndLimitWeight, double ReachShare)
{
	if (!ClaimLimbWrite(User, EndMeshBoneIndex, FSandboxLimbClaims::EWrite::Move))
	{
		return false;
	}
	Animation.MoveLimbTarget(EndMeshBoneIndex, WorldLocation, Frame, EndFrame, EndLimitWeight, ReachShare);
	return true;
}


void FSandboxBodyLimbs::WriteLimbTargetClaimed(const TCHAR* Writer, USandboxAnimInstance& Animation, int32 EndMeshBoneIndex, const FVector& WorldLocation,
	double Weight, double BlendS)
{
	static const FName Ends[4] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")), FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	const FName EndBone = Body.Mesh ? Body.Mesh->GetBoneName(EndMeshBoneIndex) : NAME_None;
	for (int32 Slot = 0; Slot < 4; ++Slot)
	{
		if (EndBone != Ends[Slot])
		{
			continue;
		}
		if (LimbWriterAtS[Slot] == Body.ElapsedS && LimbWriter[Slot] && FCString::Strcmp(LimbWriter[Slot], Writer) != 0)
		{
			const FString Pair = FString::Printf(TEXT("%s then %s on %s"), LimbWriter[Slot], Writer, *EndBone.ToString());
			if (!LimbWritersLogged.Contains(Pair))
			{
				LimbWritersLogged.Add(Pair);
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: AQ-12 limb writers at %.3f s: %s (weight %.2f) in one tick"), Body.ElapsedS, *Pair, Weight);
			}
		}
		LimbWriter[Slot] = Writer;
		LimbWriterAtS[Slot] = Body.ElapsedS;
	}
	Animation.SetLimbTarget(EndMeshBoneIndex, WorldLocation, Weight, BlendS);
}


FVector FSandboxBodyLimbs::ArmPoleAcross(int32 Side, const FVector& Point) const
{
	const FSandboxSensedBody* Upper = Body.SenseBody(HeldChain[Side][2]);
	const FVector Shoulder = Upper && Upper->IsValidBodyInstance() ? Upper->GetUnrealWorldTransform().GetLocation() : Body.Mesh->GetBoneLocation(HeldChain[Side][2]);
	const bool bLeft = Side == 0;
	const FVector Reach = Body.Mesh->GetComponentTransform().InverseTransformVectorNoScale(Point - Shoulder).GetSafeNormal();
	const FVector Ways[3] = { FVector(bLeft ? 0.4 : -0.4, -1.0, -0.3).GetSafeNormal(), FVector(bLeft ? 0.6 : -0.6, 0.0, -1.0).GetSafeNormal(),
		FVector(bLeft ? 1.0 : -1.0, 0.0, 0.3).GetSafeNormal() };
	constexpr double AlongArm = 0.8;
	FVector Across = Ways[0];
	if (FMath::Abs(Ways[0] | Reach) >= AlongArm)
	{
		Across = FMath::Abs(Ways[1] | Reach) <= FMath::Abs(Ways[2] | Reach) ? Ways[1] : Ways[2];
	}
	const FVector Pole = (Across - Reach * (Across | Reach)).GetSafeNormal();
	return Pole.IsNearlyZero() ? Across : Pole;
}

