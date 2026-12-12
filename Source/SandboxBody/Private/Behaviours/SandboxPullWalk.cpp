#include "SandboxPullWalk.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"

#include "SandboxBodyController.h"
#include "SandboxStepper.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxCover.h"
#include "SandboxGetUp.h"
#include "SandboxOffer.h"
#include "SandboxStruggle.h"
#include "SandboxFall.h"
#include "SandboxCarryAim.h"

void FSandboxPullWalk::TurnLead(double DeltaTime)
{
	if (FMath::IsNearlyZero(Run.TurnLeftDeg) || !Run.bActive || !Body.IsClipLed() || DeltaTime <= 0.0)
	{
		return;
	}
	const FSandboxClipPose* Clip = Body.FindClip(Body.ClipHold.Path);
	FTransform Pelvis;
	if (!Clip || !Clip->ReachedBodyAt(Body.Tuning.Rig.Pelvis, Body.ClipHold.TimeS, Pelvis))
	{
		return;
	}
	// By the clip's own time: a walk led slowly turns as slowly, step for step.
	const double Step = FMath::Sign(Run.TurnLeftDeg) * FMath::Min(FMath::Abs(Run.TurnLeftDeg), Run.TurnDegPerS * DeltaTime * FMath::Max(Body.ClipHold.Rate, 0.0));
	// About the clip's pelvis, level: the feet the clip has down stay where the body's stand (feet_own), the next ones land turned.
	const FVector About = Body.ClipLead.Frame.TransformPosition(Pelvis.GetLocation() * Body.ClipLead.Scale);
	// (Positive to the body's left, which is a turn from +y toward +x.)
	const FQuat Turn(FVector::UpVector, -FMath::DegreesToRadians(Step));
	Body.ClipLead.Frame = Body.ClipLead.Frame * FTransform(Turn, About - Turn.RotateVector(About));
	Run.TurnLeftDeg -= Step;
}

void FSandboxPullWalk::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePullWalk);
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	// The own lead's values stand until its carry has gone (a get-up's carry is the get-up's).
	const bool bWasOwnLead = Body.bOwnLead;
	Body.bOwnLead = Body.bOwnLead && (Body.ClipLead.bActive || Body.CarryAim->Share() > 0.0) && Body.States.Now != ESandboxBodyState::GetUp;
	if (bWasOwnLead && !Body.bOwnLead)
	{
		// (The legs' muscles have the files' velocity share again: the lead's last push of the controls was the own lead's.)
		Body.PartBodyMuscles->PushTuningToControls();
	}
	if (DeltaTime <= 0.0)
	{
		return;
	}
	if (Limits.PullWalk <= 0.5)
	{
		// (Switched off in a walk: the walk ends as one whose hand has stopped, not led on by nobody to its start's end.)
		const bool bWalked = Run.bActive;
		Run = FSandboxPullWalkRun();
		if (bWalked)
		{
			Body.PartBodyClips->DropClipLead(TEXT("balance.pull_walk is switched off"));
		}
		return;
	}
	// Shares that only say "along": a pull is along a way within 60 degrees of it, and back along it within 60 degrees of its opposite.
	constexpr double AlongCos = 0.5;
	// The walk is led with the carry's whole share, as the scenarios' led walks are: how hard the carry pulls is balance.own_lead_carry_*.
	constexpr double WholeShare = 1.0;
	// How long the held point's velocity and the pull are smoothed over: a hand's waver and a footfall's jolt are no change of the pull.
	constexpr double VelocitySmoothS = 0.1;
	constexpr double ForceSmoothS = 0.05;
	const auto Follow = [&](const FSandboxBodyHold& Hold)
	{
		const FVector2D At(Hold.PointCm.X, Hold.PointCm.Y);
		Run.HoldVel = FMath::Lerp(Run.HoldVel, (At - Run.HoldLast) / DeltaTime, FMath::Min(DeltaTime / VelocitySmoothS, 1.0));
		Run.HoldLast = At;
		Run.HoldVelUp = FMath::Lerp(Run.HoldVelUp, (Hold.PointCm.Z - Run.HoldUpLast) / DeltaTime, FMath::Min(DeltaTime / VelocitySmoothS, 1.0));
		Run.HoldUpLast = Hold.PointCm.Z;
		Run.FeltN = FMath::Lerp(Run.FeltN, FVector2D(Hold.PullN.X, Hold.PullN.Y), FMath::Min(DeltaTime / ForceSmoothS, 1.0));
	};
	// The hold of a walk under way whose hand has turned: a new walk begins from the walk itself.
	const FSandboxBodyHold* Turned = nullptr;
	if (Run.bActive)
	{
		if (!Body.IsClipLed())
		{
			// Ended by its stop's end, or dropped by a hit or a fall: the body is its own.
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk after the pull is over at %.3f s"), Body.ElapsedS);
			if (!Body.ClipHold.Path.IsEmpty() && !Body.ClipHold.bReleased)
			{
				// (A lead a hit has left no share of is no lead, and its clip would stay as a pose nobody lets go.)
				Body.ReleaseClipPose();
			}
			Run = FSandboxPullWalkRun();
			return;
		}
		TurnLead(DeltaTime);
		if (Run.bStopping)
		{
			// The stop is walked at the pace the walk had of late (at the clip's own, a body led slowly hurried off as it was let go):
			// over to it from the pace the pull's end left.
			constexpr double StopPaceS = 0.3;
			Body.ClipHold.Rate = FMath::FInterpConstantTo(Body.ClipHold.Rate, Run.Pace > 0.0 ? Run.Pace : 1.0, DeltaTime, 1.0 / StopPaceS);
			// Decision 434: a turned walk's stop behind a hand that stopped and holds on is a recorded stop of a brisk walk, 0.7 m past
			// the hand in the median and 1.2 m at most, the held arm drawn back in a lunge. Once its pelvis is past the held point by
			// pull_walk_turn_stop_past_cm the hand holds it back: the foot in the air is set down, led, and the lead is dropped.
			if (Run.bHeldStop && Limits.PullWalkTurnStopPastCm > 0.0 && Body.ClipLead.FinishSide == INDEX_NONE)
			{
				const FSandboxBodyHold* Held = Body.Sense.Holds.FindByPredicate([this](const FSandboxBodyHold& Hold) { return Hold.Holder == Run.Holder && Hold.Bone == Run.Bone; });
				const FSandboxSensedBody* PelvisBody = Body.SenseBody(Body.Tuning.Rig.Pelvis);
				const double PastCm = Held && PelvisBody && PelvisBody->IsValidBodyInstance() ? (FVector2D(PelvisBody->GetUnrealWorldTransform().GetLocation()) - FVector2D(Held->PointCm.X, Held->PointCm.Y)) | Run.Dir : 0.0;
				if (PastCm > Limits.PullWalkTurnStopPastCm)
				{
					const int32 Swinging = Body.PartBodyClips->ClipSwingingFoot();
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the turned walk's stop is %.0f cm past the hand that holds on at %.3f s: %s"), PastCm, Body.ElapsedS,
						Swinging == INDEX_NONE ? TEXT("its lead is dropped") : Swinging == 0 ? TEXT("its left foot is set down before its lead is dropped") : TEXT("its right foot is set down before its lead is dropped"));
					if (Swinging == INDEX_NONE)
					{
						Body.PartBodyClips->DropClipLead(TEXT("the hand holds back the body that has passed it"));
						return;
					}
					Body.ClipLead.FinishSide = Swinging;
					Body.ClipLead.FinishUntilS = Body.ElapsedS + Body.Tuning.Balance.ClipLeadFinishMaxS;
					Body.ClipLead.bFinishToStop = false;
					Run.StopStandsS = TNumericLimits<double>::Max();
					Run.bPastHeld = true;
					return;
				}
			}
			// A stop that only stands leads nothing any more: the body is its own again, and a new pull can lead it.
			if (Body.ClipChain.Path.IsEmpty() && (Body.ClipHold.Path != Run.StartPath || Run.bPushFirst) && Body.ClipHold.TimeS >= Run.StopStandsS)
			{
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk's stop stands at %.3f s (%.2f s of it): the lead is let go"), Body.ElapsedS, Body.ClipHold.TimeS);
				Body.ReleaseClipPose();
				Run = FSandboxPullWalkRun();
				return;
			}
			// (On to what begins a walk: a pull that is enough again leads the body anew from where its stop has it.)
		}
		else if (!WalkSpec.Ways.IsValidIndex(Run.Way))
		{
			return;
		}
		else
		{
			if (Body.ClipHold.Path != Run.StartPath)
			{
				// The start has run out under a pull that goes on: its last join's stop leads, as after any end of the pull.
				const FSandboxWalkJoin& Last = WalkSpec.Ways[Run.Way].Joins.Last();
				Run.StopStandsS = Last.StandsS;
				Run.bStopping = true;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk after the pull has no more of its start at %.3f s: it goes to its stop under the pull"), Body.ElapsedS);
				return;
			}
			const FSandboxBodyHold* Held = Body.Sense.Holds.FindByPredicate([this](const FSandboxBodyHold& Hold) { return Hold.Holder == Run.Holder && Hold.Bone == Run.Bone; });
			if (!Held)
			{
				// Decision 480 (balance.pull_walk_early_release_s): a hand that lets go as the walk begins threw or yanked the body; the
				// body answers by its own legs and states. (Walked out, a throw let go 0.02 s into the start was a calm walk of 2.4 s
				// that the lead took to 1.3 m/s, faster than the throw had sent the body.)
				// (Timed from the walk's begin on a body that stood: the clip's own time runs at the walk's rate, and a walk led on from another
				// begins its clip at 0 too, mid-stride.)
				if (Limits.PullWalkEarlyReleaseS > 0.0 && Run.BegunFromStandS >= 0.0 && Body.ElapsedS - Run.BegunFromStandS < Limits.PullWalkEarlyReleaseS)
				{
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the hand let go %.2f s into the walk at %.3f s: the lead is dropped"), Body.ElapsedS - Run.BegunFromStandS, Body.ElapsedS);
					const FVector2D ThrownWay = Run.Dir;
					const double ThrownN = FMath::Max(Run.FeltN | Run.Dir, 0.0);
					// A turned walk's pose fades over the turn's time as at every drop of one (decision 436).
					Body.bTurnedRelease = Run.bTurned;
					Run = FSandboxPullWalkRun();
					Body.bLeadDroppedEarly = true;
					// Not a drop in the middle of a led step (balance.clip_lead_drop_*'s rules): the body answers the throw with its chosen
					// step and the other foot's follow.
					const double BeforeS = Body.ClipLeadDropForStepsS();
					Body.PartBodyClips->DropClipLead(TEXT("the hand let go as the walk began"));
					Body.ClipLeadEarlyDropS = Body.ClipLeadLastDropS;
					Body.ClipLeadBeforeEarlyS = BeforeS;
					Body.bLeadDroppedEarly = false;
					Body.bTurnedRelease = false;
					// The throw is answered by a step its way, as a pull that leads asks for one (UpdateLed): dropped and left to the balance's
					// own needs, a body thrown at 0.5 m/s stood where it was without a step.
					if (!ThrownWay.IsNearlyZero() && !Body.Swing.bActive && !Body.Stepper->PendingStep().bActive && !Body.StepChosen.bPending && !Body.bStepNeeded && !Body.InMechanics())
					{
						Body.StepChosen.bPending = true;
						Body.StepChosen.bBegun = false;
						Body.StepChosen.bAgain = false;
						Body.StepChosen.bLed = true;
						Body.StepChosen.Way = ThrownWay.GetSafeNormal();
						Body.StepChosen.Ns = ThrownN;
						Body.StepChosen.LeastCm = Limits.LedStepCm;
						Body.StepChosen.AskedS = Body.ElapsedS;
					}
					return;
				}
				// (The recorded stop, not the body's own legs: let go in a stride with the lead dropped, of sixteen pulls two bodies fell
				// and three staggered on to the run's end.)
				Stop(TEXT("the hand has let go"));
				return;
			}
			Follow(*Held);
			const FSandboxWalkWay& Way = WalkSpec.Ways[Run.Way];
			// An arm with slack in it goes as the hand does, so the held point's speed is the hand's; an arm pulled taut goes as the body
			// does, and then the pull says the body lags. A hand that has stopped: the held point slow and no pull forward. A body that has
			// passed the hand is pulled back.
			const double AlongN = Run.FeltN | Run.Dir;
			const double AlongCmPerS = Run.HoldVel | Run.Dir;
			const bool bSlack = AlongCmPerS < Limits.PullWalkStopMps * 100.0 && AlongN < Limits.PullWalkStopN;
			// Decision 434: a turned walk's body walks toward the hand that leads it, its held arm out in front, and a stride that comes
			// down on the arm pulls it back for a moment: it has passed the hand only once its pelvis is within pull_walk_turn_passed_cm
			// of the held point along the way, or ahead of it (on the force alone a body a stride behind the hand was taken for one that
			// had passed it, and its lead dropped mid-walk).
			const FSandboxSensedBody* PelvisBody = Body.SenseBody(Body.Tuning.Rig.Pelvis);
			const double AheadCm = PelvisBody && PelvisBody->IsValidBodyInstance() ? (FVector2D(PelvisBody->GetUnrealWorldTransform().GetLocation()) - FVector2D(Held->PointCm.X, Held->PointCm.Y)) | Run.Dir : 0.0;
			const bool bPassed = !Run.bTurned || AheadCm > -Limits.PullWalkTurnPassedCm;
			const bool bBack = AlongN <= -Limits.PullWalkFromN && bPassed;
			// A hand that has turned: the held point goes another way at a walk's pace. (The pull's own direction says nothing of a turn: a
			// body that has caught the hand up is pulled a little to a side by a hand that still goes its way, and one beside a hand that has
			// stopped is pulled across the way it came; read as a turn, that sent the body on through a recorded stop past the hand.)
			const double AsideCmPerS = FMath::Abs(Run.HoldVel ^ Run.Dir);
			const bool bAside = Run.HoldVel.Size() >= Limits.PullWalkMinMps * 100.0 &&
				FMath::RadiansToDegrees(FMath::Atan2(AsideCmPerS, AlongCmPerS)) > Limits.PullWalkConeDeg;
			Run.SlowS = bSlack ? Run.SlowS + DeltaTime : 0.0;
			Run.BackS = bBack ? Run.BackS + DeltaTime : 0.0;
			Run.AsideS = bAside ? Run.AsideS + DeltaTime : 0.0;
			if (Run.BackS >= Limits.PullWalkStopS || Run.SlowS >= Limits.PullWalkStopS)
			{
				// A hand that has stopped and holds on stops the body as a held arm does: the lead ends at once and the body is its own,
				// on its own legs (a recorded stop walked on from here went half a metre and more past the hand, which then pulled the
				// standing body back off its feet, or lost its grip).
				const bool bBackNow = Run.BackS >= Limits.PullWalkStopS;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk's pelvis is %.0f cm along its way from the held point (pulled with %.0f N along it)"), AheadCm, AlongN);
				// Decision 434 (balance.pull_walk_turn_stop): a turned walk walks on toward a hand that stops; dropped there, its body went
				// on on its own legs and fell in 3 of 75 pulls (the step under way finished by the lead first made no difference). Once it
				// walks (its start past its first join) it brakes as a person does behind one who leads, by its recorded stop.
				if (Run.bTurned && !bBackNow && Limits.PullWalkTurnStop > 0.5 && Body.ClipHold.TimeS >= Way.Joins[0].LeaveS - KINDA_SMALL_NUMBER)
				{
					Stop(TEXT("the hand has stopped and holds on"));
					Run.bHeldStop = true;
					++Body.PullWalkHeldStops;
					return;
				}
				// In its first step it sets the foot it has in the air down, led, and its lead is dropped then (decision 274's finish, its
				// whole share, not through the stop): the stop after a tug of 30 cm walked the body 1.3 m on, and dropped with a foot in the
				// air, half turned, it stood in a lunge and stepped about for five seconds.
				const int32 Swinging = Run.bTurned && !bBackNow && Limits.PullWalkTurnStop > 0.5 ? Body.PartBodyClips->ClipSwingingFoot() : INDEX_NONE;
				if (Swinging != INDEX_NONE)
				{
					Body.ClipLead.FinishSide = Swinging;
					Body.ClipLead.FinishUntilS = Body.ElapsedS + Body.Tuning.Balance.ClipLeadFinishMaxS;
					Body.ClipLead.bFinishToStop = false;
					Run.bHeldStop = true;
					Run.bStopping = true;
					++Body.PullWalkHeldStops;
					Run.StopStandsS = TNumericLimits<double>::Max();
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the turned walk sets its %s foot down at %.3f s before its lead is dropped (the hand has stopped and holds on in its first step)"),
						Swinging == 0 ? TEXT("left") : TEXT("right"), Body.ElapsedS);
					return;
				}
				Body.bTurnedRelease = Run.bTurned;
				Run = FSandboxPullWalkRun();
				Body.PartBodyClips->DropClipLead(bBackNow ? TEXT("the hand holds back the body that has passed it") : TEXT("the hand has stopped and holds on"));
				Body.bTurnedRelease = false;
				return;
			}
			const double Taut = TautShare(AlongN, Limits.PullWalkTautN, Limits.PullWalkFullN);
			Body.ClipHold.Rate = WalkRate(AlongCmPerS, Way.SpeedMps, Limits.PullWalkCatchUp, Taut, Limits.PullWalkRateMin, Limits.PullWalkRateMax);
			// (The pace of late, for the stop: a hand that halts a moment before it opens is not the walk's pace.)
			constexpr double PaceSmoothS = 0.5;
			Run.Pace = Run.Pace > 0.0 ? FMath::Lerp(Run.Pace, Body.ClipHold.Rate, FMath::Min(DeltaTime / PaceSmoothS, 1.0)) : Body.ClipHold.Rate;
			// (A turn is read once the held point's smoothed velocity has come round to the new way: a walk begun as the turn was first
			// seen was laid 30 degrees short of it.)
			constexpr double TurnSettleS = 1.5 * VelocitySmoothS;
			if (Run.AsideS < Limits.PullWalkStopS + TurnSettleS)
			{
				return;
			}
			// (On to what begins a walk: the way the hand has turned, once the pull is that way too; until then this walk goes on.)
			Turned = Held;
		}
	}
	// R4 (balance.push_walk): a blow that asks for a step is walked off by the recorded walk of its way.
	if (!Run.bActive && Limits.PushWalk > 0.5 && StartPushWalk())
	{
		return;
	}
	// A pull that begins a walk: the hold that pulls hardest along the floor, on a body that stands with nothing else under way.
	const FSandboxBodyHold* Pulling = Turned;
	double PullN = Turned ? FVector2D(Turned->PullN.X, Turned->PullN.Y).Size() : 0.0;
	// (The hold a pull is tracked by is kept while it pulls enough: two hands that pull alike would begin the tracking anew by turns.)
	const FSandboxBodyHold* Kept = Turned || Run.SinceS < 0.0 ? nullptr :
		Body.Sense.Holds.FindByPredicate([this](const FSandboxBodyHold& Hold) { return Hold.Holder == Run.Holder && Hold.Bone == Run.Bone; });
	const bool bKeeps = Kept && FVector2D(Kept->PullN.X, Kept->PullN.Y).Size() >= Limits.PullWalkFromN;
	if (bKeeps)
	{
		Pulling = Kept;
		PullN = FVector2D(Kept->PullN.X, Kept->PullN.Y).Size();
	}
	for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
	{
		const double LevelN = FVector2D(Hold.PullN.X, Hold.PullN.Y).Size();
		if (!Turned && !bKeeps && LevelN > PullN)
		{
			PullN = LevelN;
			Pulling = &Hold;
		}
	}
	// (A body that staggers under the pull, between two of its own steps, as well: a pull that goes on leads it from there.)
	const bool bOnFeet = (Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger) && Body.IsUpright();
	// Decision 522 (balance.lead_trip_ns): a tripped body is not led by a pull again until every hand has let go of it, or it has gone down
	// and is its own (a body that kept its feet was walked into the thing again by the same pull, trip after trip).
	if (Body.bLeadTripped && (Body.Sense.Holds.Num() == 0 || Body.States.Now == ESandboxBodyState::Lying || Body.States.Now == ESandboxBodyState::GetUp))
	{
		Body.bLeadTripped = false;
	}
	const bool bFree = Run.bActive ? bOnFeet : bOnFeet && !Body.bLeadTripped && !Body.IsClipLed() && Body.ClipHold.Path.IsEmpty() && !Body.Swing.bActive &&
		(Body.States.Now == ESandboxBodyState::Stagger || (Body.PlacedFeet.Num() == 0 && !Body.Stepper->PendingStep().bActive));
	if (!Pulling || PullN < Limits.PullWalkFromN)
	{
		Run.SinceS = Turned ? Run.SinceS : -1.0;
		return;
	}
	if (Run.SinceS < 0.0 || Run.Holder != Pulling->Holder || Run.Bone != Pulling->Bone)
	{
		// (A walk that goes to its stop stays as it is: only what is known of the pull begins anew.)
		Run.HoldVel = FVector2D::ZeroVector;
		Run.SinceS = Body.ElapsedS;
		Run.Holder = Pulling->Holder;
		Run.Bone = Pulling->Bone;
		Run.HoldLast = FVector2D(Pulling->PointCm.X, Pulling->PointCm.Y);
		Run.HoldUpLast = Pulling->PointCm.Z;
		Run.HoldVelUp = 0.0;
		Run.FeltN = FVector2D(Pulling->PullN.X, Pulling->PullN.Y);
		return;
	}
	if (!Turned)
	{
		Follow(*Pulling);
	}
	// (The pull is followed whatever the body does; a walk begins once the body can be led. Before the walk the held part gives to the
	// hand, an arm stretching out: its point goes as the hand does. A tug is not told from a pull as it begins: the walk a tug begins
	// ends as the hand stops and holds on, in the first step.)
	if (!bFree || Body.ElapsedS - Run.SinceS < Limits.PullWalkWaitS - KINDA_SMALL_NUMBER || Run.HoldVel.Size() < Limits.PullWalkMinMps * 100.0)
	{
		return;
	}
	// The way is the one the hand goes, if the pull is that way too (a hand that pushes the held part back is no pull along).
	const FVector2D Dir = Run.HoldVel.GetSafeNormal();
	if ((Run.FeltN.GetSafeNormal() | Dir) < AlongCos || !ReadSpec())
	{
		return;
	}
	// A pull along the floor: a held point that goes up or down as much as along is an arm lifted, or the body's own arm moving in a
	// hand that stays, and neither leads the legs (an arm lifted by its forearm went 56 degrees from level and began a walk forward
	// that ended with the feet one before the other; a guarding arm drawn back in a hand that held it, 46 degrees, a walk back; the
	// sixteen pulls of the suite and the pull table's go 1 to 35 degrees from level as their walks begin). (A walk under way has shown it.)
	const double SteepDeg = FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(Run.HoldVelUp), Run.HoldVel.Size()));
	if (!Run.bActive && SteepDeg > Limits.PullWalkLevelDeg)
	{
		return;
	}
	// (A walk that goes to its stop is not turned back on itself: what pulls it back is the hand it has passed. Nor is a turned walk's
	// stop behind a hand that stopped and holds on led anew at all, decision 434: braking, its body drags the hand that holds it, and that
	// began a walk back to the hand and a second stop away from it.)
	if (Run.bActive && ((Dir | Run.Dir) < -AlongCos || Run.bHeldStop))
	{
		return;
	}
	const FVector Facing = Body.PartBodyClips->BodyFacing();
	const FVector2D Facing2(Facing.X, Facing.Y);
	// (The body's left is the facing turned from +y toward +x.)
	const double AngleDeg = -FMath::RadiansToDegrees(FMath::Atan2(Facing2 ^ Dir, Facing2 | Dir));
	double OffDeg = 0.0;
	const int32 WayIndex = WalkSpec.NearestWay(AngleDeg, OffDeg);
	if (!WalkSpec.Ways.IsValidIndex(WayIndex))
	{
		return;
	}
	// Decision 434 (balance.pull_walk_turn): a pull to a side is walked facing the hand, as a person pulled by the wrist walks: the way's
	// turned walk, a walk straight ahead laid part of the way round from the facing, its lay turning the rest over its first steps.
	const int32 TurnIndex = Limits.PullWalkTurn > 0.5 ? WalkSpec.TurnedWay(WayIndex) : INDEX_NONE;
	const int32 LedIndex = TurnIndex != INDEX_NONE ? TurnIndex : WayIndex;
	const FSandboxWalkWay& Way = WalkSpec.Ways[LedIndex];
	const bool bWalkFromStanding = !Run.bActive;
	if (Run.bActive)
	{
		// The lead ends where it is, its feet planted there, and the new walk is laid from that stance.
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk%s is left at %.3f s (%.2f s of it) for %s"), Run.bStopping ? TEXT("'s stop") : TEXT(""), Body.ElapsedS, Body.ClipHold.TimeS,
			Run.bStopping ? TEXT("a pull that leads again") : TEXT("the way the hand has turned"));
		Body.ReleaseClipPose();
		const FSandboxPullWalkRun Tracked = Run;
		Run = FSandboxPullWalkRun();
		Run.SinceS = Tracked.SinceS;
		Run.Holder = Tracked.Holder;
		Run.Bone = Tracked.Bone;
		Run.HoldLast = Tracked.HoldLast;
		Run.HoldUpLast = Tracked.HoldUpLast;
		Run.HoldVelUp = Tracked.HoldVelUp;
		Run.HoldVel = Tracked.HoldVel;
		Run.FeltN = Tracked.FeltN;
	}
	// The clip is laid so that its own way lies along the pull: by the pull's way turned back by the way's angle.
	FString Error;
	Body.bOwnLead = true;
	// (A turned walk's own way is straight ahead: laid with the first share of the angle from the facing to the pull, the rest to come.)
	const double TurnRestDeg = TurnIndex != INDEX_NONE ? (1.0 - Limits.PullWalkTurnFirstShare) * AngleDeg : 0.0;
	Body.OwnLayFacing = TurnIndex != INDEX_NONE ? FQuat(FVector::UpVector, FMath::DegreesToRadians(TurnRestDeg)).RotateVector(FVector(Dir.X, Dir.Y, 0.0)) :
		FQuat(FVector::UpVector, FMath::DegreesToRadians(Way.AngleDeg)).RotateVector(FVector(Dir.X, Dir.Y, 0.0));
	Body.bLaysOwnClip = true;
	bool bLed = Body.SetClipPose(WalkSpec.ClipPath(Way.Start), 0.0, 1.0, Error, WholeShare);
	Body.bLaysOwnClip = false;
	Body.OwnLayFacing = FVector::ZeroVector;
	if (bLed && !Body.IsClipLed())
	{
		// (The pose was taken and cannot lead: nothing of it stays.)
		Body.ReleaseClipPose();
		bLed = false;
		Error = TEXT("the clip cannot lead the body");
	}
	if (!bLed)
	{
		Body.bOwnLead = false;
		Run = FSandboxPullWalkRun();
		UE_LOG(LogSandbox, Warning, TEXT("Body controller: the pull's walk cannot be led: %s"), *Error);
		return;
	}
	// Until the pull is over the start runs on; it is never run out of: its last join is its end.
	const FSandboxWalkJoin& Last = Way.Joins.Last();
	Body.ChainClipPose(WalkSpec.ClipPath(Last.Stop), Last.LeaveS, Last.FromS, true);
	// (The legs' muscles take the own lead's velocity share now, whatever else the lead's start pushes.)
	Body.PartBodyMuscles->PushTuningToControls();
	Run.bActive = true;
	Run.BegunFromStandS = bWalkFromStanding ? Body.ElapsedS : -1.0;
	Run.StartPath = Body.ClipHold.Path;
	Run.Way = LedIndex;
	Run.Dir = Dir;
	Run.bTurned = TurnIndex != INDEX_NONE;
	Run.TurnLeftDeg = TurnRestDeg;
	Run.TurnDegPerS = Limits.PullWalkTurnS > 0.0 ? FMath::Abs(TurnRestDeg) / Limits.PullWalkTurnS : 0.0;
	if (TurnIndex != INDEX_NONE && Limits.PullWalkTurnS <= 0.0)
	{
		// (No time to turn over: the whole turn at once.)
		Run.TurnDegPerS = FMath::Abs(TurnRestDeg) / FMath::Max(DeltaTime, KINDA_SMALL_NUMBER);
	}
	++Body.PullWalks;
	if (TurnIndex != INDEX_NONE)
	{
		++Body.PullWalkTurns;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk is turned to the hand: '%s' laid %.0f degrees round from the facing, %.0f degrees more over %.2f s of the clip"),
			*Way.Name, AngleDeg - TurnRestDeg, TurnRestDeg, Limits.PullWalkTurnS);
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: a pull of %.0f N on %s leads the body from %.3f s: the hand goes %.2f m/s, %.0f degrees to the left of the facing, the way '%s' (%.0f degrees off it), through %s; the held point goes %.0f degrees from level"),
		PullN, *Pulling->Bone.ToString(), Body.ElapsedS, Run.HoldVel.Size() * 0.01, AngleDeg, *Way.Name, OffDeg, *Way.Start, SteepDeg);
}

void FSandboxPullWalk::Stop(const TCHAR* Why)
{
	if (!Run.bActive || Run.bStopping || !WalkSpec.Ways.IsValidIndex(Run.Way))
	{
		return;
	}
	// The start is left where a recorded stop joins it next: a stance later at most.
	const FSandboxWalkWay& Way = WalkSpec.Ways[Run.Way];
	const int32 Next = FSandboxWalkSpec::NextJoin(Way, Body.ClipHold.TimeS);
	if (Way.Joins.IsValidIndex(Next))
	{
		const FSandboxWalkJoin& Join = Way.Joins[Next];
		Body.ChainClipPose(WalkSpec.ClipPath(Join.Stop), Join.LeaveS, Join.FromS, true);
		Run.StopStandsS = Join.StandsS;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk after the pull goes to its stop at %.3f s (%s; pulled with %.0f N along its way, the held point at %.2f m/s, pace %.2f): the start at %.2f s is left at %.2f s for %s from %.2f s"),
			Body.ElapsedS, Why, Run.FeltN | Run.Dir, (Run.HoldVel | Run.Dir) * 0.01, Body.ClipHold.Rate, Body.ClipHold.TimeS, Join.LeaveS, *Join.Stop, Join.FromS);
	}
	Run.bStopping = true;
}

bool FSandboxPullWalk::StartPushWalk()
{
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	const USandboxBodyController::FChosenStep& Chosen = Body.StepChosen;
	// A step a blow chose in this tick (balance.chosen_step), within the blows that are walked off: lighter ones are the body's own small
	// step, heavier ones its own stagger and fall.
	if (!Chosen.bPending || Chosen.bLed || Chosen.Place != 1 || Chosen.bAgain || Chosen.bBegun || Chosen.AskedS < Body.ElapsedS - KINDA_SMALL_NUMBER ||
		Chosen.Ns < Limits.PushWalkFromNs || Chosen.Ns > Limits.PushWalkToNs || Chosen.Way.IsNearlyZero())
	{
		return false;
	}
	// On its feet, its own: no hand holds it, nothing leads it or places its feet, no foot in the air, no mechanism under way.
	const bool bOnFeet = (Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger) &&
		Body.IsUpright();
	if (!bOnFeet || Body.Sense.Holds.Num() > 0 || Body.IsClipLed() || !Body.ClipHold.Path.IsEmpty() || Body.Swing.bActive || Body.PlacedFeet.Num() > 0 ||
		Body.Stepper->PendingStep().bActive || Body.InMechanics() || Body.bLeadTripped || !ReadSpec())
	{
		return false;
	}
	const FVector2D Dir = Chosen.Way.GetSafeNormal();
	const FVector Facing = Body.PartBodyClips->BodyFacing();
	const FVector2D Facing2(Facing.X, Facing.Y);
	// (The body's left is the facing turned from +y toward +x, as for a pull.)
	const double AngleDeg = -FMath::RadiansToDegrees(FMath::Atan2(Facing2 ^ Dir, Facing2 | Dir));
	double OffDeg = 0.0;
	const int32 WayIndex = WalkSpec.NearestWay(AngleDeg, OffDeg);
	if (!WalkSpec.Ways.IsValidIndex(WayIndex) || WalkSpec.Ways[WayIndex].Joins.Num() == 0)
	{
		return false;
	}
	const FSandboxWalkWay& Way = WalkSpec.Ways[WayIndex];
	const bool bFirstOnly = Limits.PushWalkFirstStep > 0.5;
	// The pace: the speed the blow gives the whole body against the walk's own; the first steps alone at the clip's own pace (a step
	// caught after a shove is quick: led slower, at 0.45 of it, it took two steps more forward).
	const double MassKg = Body.WeightN / FMath::Max(Body.GravityCmS2 * 0.01, KINDA_SMALL_NUMBER);
	const double BlowMps = MassKg > 0.0 ? Chosen.Ns / MassKg : 0.0;
	const double Rate = bFirstOnly ? 1.0 : FMath::Clamp(BlowMps / FMath::Max(Way.SpeedMps, KINDA_SMALL_NUMBER), Limits.PullWalkRateMin, Limits.PullWalkRateMax);
	// How far: a later join of the start for a harder blow.
	const int32 JoinIndex = Limits.PushWalkNsPerJoin > 0.0 ? FMath::Clamp(FMath::FloorToInt32(Chosen.Ns / Limits.PushWalkNsPerJoin), 0, Way.Joins.Num() - 1) : 0;
	const FSandboxWalkJoin& Join = Way.Joins[JoinIndex];
	// The walk is led with the carry's whole share, as the pull's.
	constexpr double WholeShare = 1.0;
	FString Error;
	Body.bOwnLead = true;
	Body.OwnLayFacing = FQuat(FVector::UpVector, FMath::DegreesToRadians(Way.AngleDeg)).RotateVector(FVector(Dir.X, Dir.Y, 0.0));
	Body.bLaysOwnClip = true;
	bool bLed = Body.SetClipPose(WalkSpec.ClipPath(Way.Start), 0.0, 1.0, Error, WholeShare);
	Body.bLaysOwnClip = false;
	Body.OwnLayFacing = FVector::ZeroVector;
	if (bLed && !Body.IsClipLed())
	{
		Body.ReleaseClipPose();
		bLed = false;
		Error = TEXT("the clip cannot lead the body");
	}
	if (!bLed)
	{
		Body.bOwnLead = false;
		Run = FSandboxPullWalkRun();
		UE_LOG(LogSandbox, Warning, TEXT("Body controller: the blow's walk cannot be led: %s"), *Error);
		return false;
	}
	if (!bFirstOnly)
	{
		Body.ChainClipPose(WalkSpec.ClipPath(Join.Stop), Join.LeaveS, Join.FromS, true);
	}
	Body.ClipHold.Rate = Rate;
	Body.PartBodyMuscles->PushTuningToControls();
	// Walked to its stop from the start: the stop's end lets the lead go (Update's stopping branch), a hit or a fall drops it.
	Run.bActive = true;
	Run.bStopping = true;
	Run.StopStandsS = bFirstOnly ? Join.LeaveS : Join.StandsS;
	Run.bPushFirst = bFirstOnly;
	Run.bPushWalk = true;
	Run.StartPath = Body.ClipHold.Path;
	Run.Way = WayIndex;
	Run.Dir = Dir;
	Run.Pace = Rate;
	Body.StepChosen.bPending = false;
	// The contact that brought the blow goes on for a few frames: it is the walk's, not a hit that ends it (FSandboxBodyFeel::Frame).
	Body.PushWalkContactS = Body.PartBodyFeel->ContactUnderWayBeganS();
	Body.PushWalkContactNs = Body.PartBodyFeel->ContactUnderWayHitNs();
	UE_LOG(LogSandbox, Display, TEXT("Body controller: a blow of %.1f N*s at %.3f s is walked off: the way '%s' (%.0f degrees off the blow's), %s to %.2f s and %s from %.2f s, pace %.2f (the blow %.2f m/s)"),
		Chosen.Ns, Body.ElapsedS, *Way.Name, OffDeg, *Way.Start, Join.LeaveS, *Join.Stop, Join.FromS, Rate, BlowMps);
	return true;
}

bool FSandboxPullWalk::ReadSpec()
{
	if (!bWalkSpecTried)
	{
		bWalkSpecTried = true;
		const FString& Path = Body.Tuning.Balance.PullWalkWays;
		const FString File = FPaths::IsRelative(Path) ? FPaths::Combine(FPaths::ProjectDir(), Path) : Path;
		FString Error;
		bWalkSpecRead = FSandboxWalkSpec::Read(File, WalkSpec, Error);
		if (!bWalkSpecRead)
		{
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: %s"), *Error);
		}
	}
	return bWalkSpecRead;
}
