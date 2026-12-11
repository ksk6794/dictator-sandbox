#include "SandboxOffer.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodyMuscles.h"

#include "SandboxBodyController.h"
#include "SandboxGetUp.h"
#include "SandboxCover.h"
#include "SandboxHeldArms.h"
#include "SandboxStruggle.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::ArmLimbs;
using SandboxBodyShared::HeldChain;
using SandboxBodyShared::PlacesLimbItself;

void FSandboxOffer::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateOffer);
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxBehaviourTuning& Limits = Body.Tuning.Behaviour;
	if (Run.bActive && !Run.bTaken)
	{
		// Told while it got up: the get-up is turned back a reaction after the command, its first motion for it (C39).
		if (Run.TurnBackAtS >= 0.0 && Body.ElapsedS >= Run.TurnBackAtS - KINDA_SMALL_NUMBER)
		{
			Run.TurnBackAtS = -1.0;
			if (Body.States.Now == ESandboxBodyState::GetUp && !Body.GetUpRunner->State().bLowering)
			{
				if (Body.BehaviourView.Commands.IsValidIndex(Run.CommandIndex) && Body.BehaviourView.Commands[Run.CommandIndex].FirstMotionS < 0.0)
				{
					Body.BehaviourView.Commands[Run.CommandIndex].FirstMotionS = Body.ElapsedS;
				}
				Body.GetUpRunner->TurnBack(ESandboxGiveUp::Offered, Run.TellS,
					Body.GetUpRunner->State().bRolling ? TEXT("a hand is offered as it rolls") : TEXT("a hand is offered, and the get-up has no way down but at once"));
			}
		}
		// Told before it lay (falling, or getting up and turned back for it): it waits until it lies, and its time runs from then.
		if (Run.bWaitLying && Body.States.Now == ESandboxBodyState::Lying)
		{
			Run.bWaitLying = false;
			Run.UntilS = FMath::Max(Body.ElapsedS, Run.WaitCoverUntilS) + Limits.OfferS;
		}
		const bool bWaitingToLie = Run.bWaitLying && (Body.States.Now == ESandboxBodyState::Falling ||
			(Body.States.Now == ESandboxBodyState::GetUp && (Body.GetUpRunner->State().bLowering || Run.TurnBackAtS >= 0.0)));
		// A cover that ran as it was told is waited out; a hit after it, which covers anew until later, ends it (as any cover did before).
		const bool bNewCover = Limits.Protect > 0.5 && Body.ElapsedS < Body.Cover->Until() && Body.Cover->Until() > Run.WaitCoverUntilS + KINDA_SMALL_NUMBER;
		// Ended before a hand took it: switched off, a cover after a hit, the body no longer lying (nor on its way down to it), its time up
		// (counted once it lies: the reading found it running out while the body was lowered).
		const EEnd Ends = JudgeEnd(Limits.GiveHand > 0.5 && Limits.Commands > 0.5, bNewCover, Body.States.Now == ESandboxBodyState::Lying, bWaitingToLie, Run.bWaitLying,
			Body.ElapsedS >= Run.UntilS);
		const FString Why = Ends == EEnd::SwitchedOff ? FString(TEXT("interrupted: switched off")) :
			Ends == EEnd::Hit ? FString(TEXT("interrupted: hit")) :
			Ends == EEnd::NotLying ? FString::Printf(TEXT("interrupted: %s"), FSandboxBodyTuning::StateName(Body.States.Now)) :
			Ends == EEnd::NotTaken ? FString(TEXT("not taken")) : FString();
		if (!Why.IsEmpty())
		{
			End(Why);
		}
	}
	if (Run.bActive && !Run.bTaken)
	{
		FSandboxBehaviourView::FOffer& Record = Body.BehaviourView.Offers[Run.Record];
		// Taken: the hand it reaches for holds the offering arm (another hand that held the arm before is no taking: the independent
		// reading). It gets up on it as told get_up, the offer's command its command (done when it stands).
		bool bTaken = false;
		for (const FSandboxBodyHold& Each : Body.Sense.Holds)
		{
			bTaken = bTaken || ((Run.Side == 0 || Run.Side == 1) && !Run.Hand.IsNone() && Each.Holder == Run.Hand &&
				(Each.Bone == HeldChain[Run.Side][0] || Each.Bone == HeldChain[Run.Side][1] || Each.Bone == HeldChain[Run.Side][2]));
		}
		if (bTaken)
		{
			Run.bTaken = true;
			Run.TakenS = Body.ElapsedS;
			Record.TakenS = Body.ElapsedS;
			Record.Ended = TEXT("taken");
			Record.EndedS = Body.ElapsedS;
			// The arm stays placed: it holds on to the hand that took it while it rises (left to the clip, it went where the clip has it,
			// against the helping hand, whose grip slipped a second into the get-up and whose pull slowed the clip to 0.29).
			Body.bGetUpCommanded = true;
			Body.CommandRecord = Run.CommandIndex;
			Body.CommandInterruptedS = -1.0e9;
			Body.LyingS = 0.0;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s a hand takes the hand offered: the body gets up on it"), Body.ElapsedS);
		}
		else
		{
			// The player's nearest open hand within reach of a shoulder; the arm and the hand, once chosen by the first hand in reach, stay
			// those (the other hand passing nearer on its way to the other forearm turned the arm's target over by 126 degrees in a frame,
			// offer_phase_hold).
			int32 BestSide = -1;
			double BestCm = Limits.OfferReachCm;
			FVector BestPoint = FVector::ZeroVector;
			FName BestHand;
			for (const FSandboxSeen& Thing : Body.Sense.Seen)
			{
				// Open to be chosen; once chosen, followed whatever its grip (it closes to take the hand: let go as it closed, the arm was
				// released a tick before the take).
				if (Thing.Kind != ESandboxSeenKind::Hand || (Run.Hand.IsNone() && Thing.Grip >= Limits.OfferOpenGrip) || (!Run.Hand.IsNone() && Thing.Name != Run.Hand))
				{
					continue;
				}
				for (int32 Side = 0; Side < 2; ++Side)
				{
					if (Run.Side >= 0 && Side != Run.Side)
					{
						continue;
					}
					const double Cm = FVector::Dist(Thing.LocationCm, Body.Mesh->GetBoneLocation(HeldChain[Side][2]));
					if (Cm <= BestCm)
					{
						BestCm = Cm;
						BestSide = Side;
						BestPoint = Thing.LocationCm;
						BestHand = Thing.Name;
					}
				}
			}
			// The arm moves a spoken word's reaction after the command (C39; behaviour.command_react_s, as for get_up), not in the next tick,
			// and not before the body lies and the cover it was told in is over.
			const bool bReacted = HasReacted(Body.ElapsedS - Run.TellS, Limits.CommandReactS, Run.bWaitLying, Limits.Protect > 0.5 && Body.ElapsedS < Body.Cover->Until(),
				Body.Cover->IsLegPending());
			if (bReacted && BestSide >= 0 && Body.LimbClaims.WouldHold(ArmLimbs[BestSide], ESandboxLimbUser::Command))
			{
				if (Run.Side < 0)
				{
					Run.Side = BestSide;
					Run.Hand = BestHand;
					Record.Side = BestSide == 0 ? TEXT("left") : TEXT("right");
				}
				// Placed again only once a release of that arm has let go: placed while the release still had weight, the target moved from
				// where the release had it to the player's hand with the weight on (the first reading of the window's code). The arm goes down,
				// then reaches again, within offer_blend_s.
				// Any weight left on the hand is a release's (while the arbiter gives the offer the arm, no user above it places it): the offer's,
				// the struggle's, R2's held arm's (the fourth reading), as the catch waits for any (FSandboxFallRun).
				const int32 HandEnd = Body.Mesh->GetBoneIndex(Hands[BestSide]);
				const USandboxAnimInstance* Fading = Body.AnimInstance();
				const bool bStillLetGo = !Run.bPlaced && Fading && Fading->GetLimbWeight(HandEnd) > 0.0;
				if (!Run.bPlaced && !bStillLetGo)
				{
					// Placed (again): its own release, and a struggle's that had the arm, are over (the offer's target is the arm's).
					bReleasing[BestSide] = false;
					Body.Struggle->StopReleasing(BestSide);
					PlaceArm(BestSide, BestPoint, 1.0);
					Run.bPlaced = true;
					if (Record.ReachS < 0.0)
					{
						Record.ReachS = Body.ElapsedS;
						UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the %s hand reaches for the player's open hand, %.0f cm from its shoulder"),
							Body.ElapsedS, *Record.Side, BestCm);
					}
					if (Body.BehaviourView.Commands.IsValidIndex(Run.CommandIndex) && Body.BehaviourView.Commands[Run.CommandIndex].FirstMotionS < 0.0)
					{
						Body.BehaviourView.Commands[Run.CommandIndex].FirstMotionS = Body.ElapsedS;
					}
				}
				else if (USandboxAnimInstance* Animation = Run.bPlaced ? Body.AnimInstance() : nullptr)
				{
					Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Command, *Animation, Body.Mesh->GetBoneIndex(Hands[BestSide]), BestPoint);
					Target[BestSide] = BestPoint;
				}
				// C39 for give_hand (read only): the body's hand's least gap to the hand it reaches for (while it reaches: not while it waits for
				// a release to let go, the fourth reading).
				const FSandboxSensedBody* HandBody = Body.SenseBody(Hands[BestSide]);
				if (Run.bPlaced && HandBody && HandBody->IsValidBodyInstance())
				{
					const double GapCm = FVector::Dist(HandBody->GetCOMPosition(), BestPoint);
					Record.GapMinCm = Record.GapMinCm < 0.0 ? GapCm : FMath::Min(Record.GapMinCm, GapCm);
				}
			}
			else if (Run.bPlaced)
			{
				// No open hand in reach (or the arm another's): the arm goes back until one is.
				ReleaseArm(Run.Side);
				Run.bPlaced = false;
			}
		}
	}
	else if (Run.bActive && Run.bTaken)
	{
		// The get-up it began, as the command's: its slowest pace (decision 47: a helping pull does not slow it). The offer is over with
		// that get-up, however it ends (a later attempt for the command is a get_up's, with its rest, and no help: the independent
		// reading found a taken offer kept for the command's every attempt, each begun at once, still or not).
		if (Body.States.Now == ESandboxBodyState::GetUp && Body.BehaviourView.Offers.IsValidIndex(Run.Record))
		{
			Body.BehaviourView.Offers[Run.Record].PaceMin = FMath::Min(Body.BehaviourView.Offers[Run.Record].PaceMin, Body.HoldPace);
			Run.bGetUpBegun = true;
		}
		// The arm holds on to the hand that took it, which it follows, while that hand holds it.
		bool bStillHeld = false;
		for (const FSandboxBodyHold& Each : Body.Sense.Holds)
		{
			bStillHeld = bStillHeld || (Each.Holder == Run.Hand &&
				(Each.Bone == HeldChain[Run.Side][0] || Each.Bone == HeldChain[Run.Side][1] || Each.Bone == HeldChain[Run.Side][2]));
		}
		const FSandboxSeen* Taker = Body.Sense.Seen.FindByPredicate([this](const FSandboxSeen& Thing) { return Thing.Name == Run.Hand; });
		// The arm is the offer's while no user above it asks for it (the struggle's attempt, a cover, the fall's catch); lost, it is let go
		// (not written over, ReleaseOfferArm), and placed again once it is the offer's (the independent reading: a struggle's release
		// faded the arm out and the offer's moves of a target with no weight left it free for good).
		const bool bArmOurs = Body.LimbClaims.WouldHold(ArmLimbs[Run.Side], ESandboxLimbUser::Command);
		if (bStillHeld && Taker && bArmOurs)
		{
			// Placed again only once a release of the arm has let go (as above).
			const USandboxAnimInstance* Fading = Body.AnimInstance();
			const bool bStillLetGo = !Run.bPlaced && Fading && Fading->GetLimbWeight(Body.Mesh->GetBoneIndex(Hands[Run.Side])) > 0.0;
			if (!Run.bPlaced && !bStillLetGo)
			{
				bReleasing[Run.Side] = false;
				Body.Struggle->StopReleasing(Run.Side);
				PlaceArm(Run.Side, Taker->LocationCm, 1.0);
				Run.bPlaced = true;
			}
			else if (USandboxAnimInstance* Animation = Run.bPlaced ? Body.AnimInstance() : nullptr)
			{
				Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Command, *Animation, Body.Mesh->GetBoneIndex(Hands[Run.Side]), Taker->LocationCm);
				Target[Run.Side] = Taker->LocationCm;
			}
		}
		else if (Run.bPlaced)
		{
			ReleaseArm(Run.Side);
			Run.bPlaced = false;
		}
		if (!Body.bGetUpCommanded || (Run.bGetUpBegun && Body.States.Now != ESandboxBodyState::GetUp))
		{
			if (Run.bPlaced)
			{
				ReleaseArm(Run.Side);
			}
			Run = FSandboxOfferRun();
		}
	}
	// An arm let go: its fading target is carried with the chest until its weight has gone, unless another user has placed the arm since
	// (the held arm's answer once a hand took it, a scenario's target, the fall's, the guard's).
	if (USandboxAnimInstance* Animation = Body.AnimInstance())
	{
		const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (!bReleasing[Side])
			{
				continue;
			}
			const int32 End = Body.Mesh->GetBoneIndex(Hands[Side]);
			const ESandboxLimbUser Holder = Body.LimbClaims.Holder(ArmLimbs[Side]);
			const bool bOthers = Body.HeldArms->Answer(Side) != 0 || PlacesLimbItself(Holder) ||
				Body.Struggle->IsPlaced(Side);
			if (bOthers || Animation->GetLimbWeight(End) <= 0.0 || !Chest || !Chest->IsValidBodyInstance())
			{
				bReleasing[Side] = false;
				continue;
			}
			Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Command, *Animation, End, Chest->GetUnrealWorldTransform().TransformPositionNoScale(ReleaseInChest[Side]));
		}
	}
	// The offering arm's muscles: in while its hand is placed, out over offer_blend_s (nothing at all while both shares are 0).
	bool bChanged = false;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Wanted = Run.bActive && Run.bPlaced && Run.Side == Side ? 1.0 : 0.0;
		if (Share[Side] != Wanted)
		{
			Share[Side] = SandboxBodyShared::EaseShare(Share[Side], Wanted, Limits.OfferBlendS, DeltaTime);
			bChanged = true;
		}
	}
	if (bChanged)
	{
		Body.PartBodyMuscles->PushTuningToControls();
	}
}

void FSandboxOffer::End(const FString& How)
{
	if (!Run.bActive)
	{
		return;
	}
	// The arm goes back to the pose over offer_blend_s, from the point it reached for, carried with the chest (ReleaseOfferArm).
	if (Run.bPlaced && (Run.Side == 0 || Run.Side == 1))
	{
		ReleaseArm(Run.Side);
	}
	if (Body.BehaviourView.Offers.IsValidIndex(Run.Record) && Body.BehaviourView.Offers[Run.Record].Ended.IsEmpty())
	{
		Body.BehaviourView.Offers[Run.Record].Ended = How;
		Body.BehaviourView.Offers[Run.Record].EndedS = Body.ElapsedS;
	}
	// Before a hand took it the command is the offer's own; after, it is the get-up's (EndCommand answers it).
	if (!Run.bTaken && Body.BehaviourView.Commands.IsValidIndex(Run.CommandIndex))
	{
		Body.BehaviourView.Commands[Run.CommandIndex].Answer = How;
		Body.BehaviourView.Commands[Run.CommandIndex].AnsweredS = Body.ElapsedS;
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the hand offered is %s"), Body.ElapsedS, *How);
	Run = FSandboxOfferRun();
}

void FSandboxOffer::PlaceArm(int32 Side, const FVector& Point, double Weight)
{
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(HeldChain[Side][0]);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	const FSandboxSensedBody* Upper = Root != INDEX_NONE ? Body.SenseBody(Skeleton.GetBoneName(Root)) : nullptr;
	if (!Animation || !Upper || !Upper->IsValidBodyInstance())
	{
		return;
	}
	// (AQ-12, the night's review: an arm the claims refuse is not bent or ranged either, and keeps its target.)
	if (!Body.PartBodyLimbs->MayWriteLimb(ESandboxLimbUser::Command, End, Weight > 0.0 ? FSandboxLimbClaims::EWrite::Place : FSandboxLimbClaims::EWrite::LetGo))
	{
		return;
	}
	// The elbow's pole as R3's catch chooses it (the mesh's space): back and out, unless that lies nearly along the line from the shoulder
	// to the point; then out and down, or out and up, whichever lies more across it; only its part across the line. Chosen as the arm is
	// placed and kept as it is let go (worked out again for the point it is let go from, it turned the upper arm's target over by 129
	// degrees in a frame, offer_phase_hold).
	// A new pole only as an offer first places its arm: placed again after a release (a hand that left reach and came back), the pole is
	// kept, so that the target does not turn over between the two (the independent reading).
	if ((Weight > 0.0 && !Run.bPoleSet) || Pole[Side].IsNearlyZero())
	{
		Pole[Side] = Body.PartBodyLimbs->ArmPoleAcross(Side, Point);
		Run.bPoleSet = Weight > 0.0;
	}
	Animation->SetLimbBend(End, Pole[Side], FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
	FSandboxJointLimits ShoulderLimits;
	FSandboxJointLimits ElbowLimits;
	if (FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Root), ShoulderLimits) && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Middle), ElbowLimits))
	{
		Animation->SetLimbRanges(End, ShoulderLimits, ElbowLimits);
	}
	Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Command, TEXT("Offer"), *Animation, End, Point, Weight, Body.Tuning.Behaviour.OfferBlendS);
	Target[Side] = Point;
}

void FSandboxOffer::ReleaseArm(int32 Side)
{
	// Let go from its last target, as R3's catch is (moved to where its hand is instead, the target stepped by the hand's gap to it and the
	// upper arm's turned over by 131 degrees in a frame, offer_phase_hold), and that point carried with the chest until the weight has
	// gone (a target let go at a point of the world jumps while the body moves under it: docs/pitfalls.md).
	// Taken by a user that places the arm itself (a scenario's target, the fall's catch, the guard's, the held arm's answer, the struggle's):
	// that user's target is the arm's now, and the release does not write over it (the independent reading of the window's diff: a catch
	// begun in the tick a cover gave the get-up up was faded to 0 by the offer's release).
	const ESandboxLimbUser Holder = Body.LimbClaims.Holder(ArmLimbs[Side]);
	if (PlacesLimbItself(Holder) || Body.HeldArms->Answer(Side) != 0 ||
		Body.Struggle->IsPlaced(Side))
	{
		bReleasing[Side] = false;
		return;
	}
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	if (!Chest || !Chest->IsValidBodyInstance())
	{
		return;
	}
	ReleaseInChest[Side] = Chest->GetUnrealWorldTransform().InverseTransformPositionNoScale(Target[Side]);
	bReleasing[Side] = true;
	PlaceArm(Side, Target[Side], 0.0);
}

bool FSandboxOffer::IsActive() const
{
	return Run.bActive || Share[0] > 0.0 || Share[1] > 0.0 || bReleasing[0] || bReleasing[1];
}

void FSandboxOffer::ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const
{
	// R10, step 8's rest: the arm of a hand offered (its shoulder, elbow and wrist) is lifted by muscles of its own, in by its share.
	static const FName HeldArmBones[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Share[Side] > 0.0 && (ChildBone == HeldArmBones[Side][0] || ChildBone == HeldArmBones[Side][1] || ChildBone == HeldArmBones[Side][2]))
		{
			Values.StiffnessNmPerRad = FMath::Lerp(Values.StiffnessNmPerRad, Body.Tuning.Behaviour.OfferArmsNmPerRad, Share[Side]);
			Values.DampingS = FMath::Lerp(Values.DampingS, Body.Tuning.Behaviour.OfferDampingS, Share[Side]);
		}
	}
}
