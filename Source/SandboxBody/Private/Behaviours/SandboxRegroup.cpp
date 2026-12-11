#include "SandboxRegroup.h"
#include "SandboxBodyFeet.h"

#include "SandboxBodyController.h"
#include "SandboxBodyProbe.h"
#include "SandboxBodyShared.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxCover.h"
#include "SandboxGetUp.h"
#include "SandboxFall.h"
#include "SandboxPullWalk.h"
#include "SandboxCarryAim.h"
#include "SandboxOffer.h"
#include "SandboxStruggle.h"
#include "SandboxStepper.h"

using SandboxBodyShared::WholeSoleToleranceCm;
void FSandboxRegroup::TickFollow(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFollow);
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	if (Body.FollowDueS < 0.0)
	{
		return;
	}
	// How long a follow that is due may wait to be asked for: a body that goes on stepping for longer keeps its feet
	// where they are, and the regrouping step sees to them later (FollowLapses).
	// (R4, balance.clip_lead_drop_needed_s: nor on a body just let go in the middle of a led step; a follow stood it on one foot while it
	// went on.)
	if (FollowLapses(Limits.FollowStep > 0.5, Body.IsUpright(), Body.PlacedFeet.Num() > 0, Body.ElapsedS, Body.FollowDueS, Body.IsNeededStepsOnly()))
	{
		Body.FollowDueS = -1.0;
		return;
	}
	if (Body.IsPushedOrHeld())
	{
		// Let go at once, not kept due: while a follow is due the body does not go back to standing, and a body that is
		// pushed needs to (standing, it leans into the push; staggering on, it was pushed off its feet again).
		Body.FollowDueS = -1.0;
		return;
	}
	if (!FollowReady(Body.ElapsedS, Body.FollowDueS, Body.States.Now == ESandboxBodyState::Stagger, Body.IsStepUnderWay(), Body.bStepNeeded, Body.StepChosen.bPending,
		Body.Sense.Balance.bValid, Body.Sense.Balance.FootForceN[0], Body.Sense.Balance.FootForceN[1]))
	{
		return;
	}
	// R4 (balance.follow_wait_tilt_deg_per_s): not while the trunk still swings over the stance leg.
	if (Limits.FollowWaitTiltDegPerS > 0.0)
	{
		const USandboxBodyController::FAssist* Pelvis = Body.FindPelvisAssist();
		const FSandboxSensedBody* Sensed = Pelvis ? Body.SenseBody(Pelvis->Bone) : nullptr;
		if (Sensed && Sensed->IsValidBodyInstance())
		{
			const FVector Spin = Sensed->GetUnrealWorldAngularVelocityInRadians();
			if (FMath::RadiansToDegrees(FVector2D(Spin.X, Spin.Y).Size()) > Limits.FollowWaitTiltDegPerS)
			{
				return;
			}
		}
	}
	// The quick follow (the owner, 29 November 2026: "the second foot must follow the first faster, as when a person has
	// been pushed; it should catch its balance with its feet, not just take a step"). A body that was pushed is still on
	// its way as its first foot comes down: the other foot lifts at once, with no weight shift, and swings as fast as a
	// recovery step to stand beside the first, if the capture point will be inside the support that gives when it
	// lands (balance.follow_quick_margin_cm). Tried in every tick for balance.follow_quick_s after the follow is due;
	// a body that is not carried over its first foot in that time follows the slow way below, with a weight shift.
	// Only after a chosen step, where the capture point was inside the support all along. After a step that was needed
	// the body is still being caught: followed at once after 80 N*s into the chest, it took five more steps where the
	// follow with its weight shift takes one.
	if (Body.bQuickFollowAllowed && Limits.FollowQuickS > 0.0 && Body.ElapsedS <= Body.FollowDueS + Limits.FollowQuickS)
	{
		FVector QuickFootAt[2];
		FVector QuickStance;
		Body.PartBodyFeet->StanceError(QuickFootAt, QuickStance);
		const FVector SteppedAt = Body.PartBodyFeet->FlatFootPoint(1 - Body.FollowSide);
		const FVector QuickTarget = Body.FollowSide == 0 ? SteppedAt - QuickStance : SteppedAt + QuickStance;
		const FSandboxSensedBody* Foot = Body.SenseBody(Body.FootBoneName[Body.FollowSide]);
		const double AwayCm = Foot && Foot->IsValidBodyInstance() ? FVector::Dist2D(Foot->GetUnrealWorldTransform().GetLocation(), QuickTarget) : 0.0;
		if (AwayCm <= (Body.StepChosen.bAgain ? Limits.FollowQuickWidthCm : Limits.RegroupToleranceCm))
		{
			Body.FollowDueS = -1.0;
			return;
		}
		FSandboxStepRecord Plan;
		TArray<FVector2D> Sole;
		if (Body.Stepper->PlanStep(Body.FollowSide, Limits.StepTimeS, Plan, Sole))
		{
			// Decision 123: the quick follow is for a body the push still carries, going the way its first foot stepped as that
			// foot came down (0.35 m/s after 40 N*s into the back). One that is not (0.14 m/s after the step back from 30 N*s
			// into the chest, its capture point running forward, away from the back foot) is followed the slow way, with its
			// weight shift: the follow the owner said yes to on the first film. (Asked of it, the quick follow put the second
			// foot 15 cm forward, where a body that comes back over its front foot needed it, and a regrouping step after.)
			if (Body.StepLog.Num() > 0)
			{
				const FSandboxStepRecord& First = Body.StepLog.Last();
				const FVector2D StepWay = FVector2D(First.Target.X - First.From.X, First.Target.Y - First.From.Y).GetSafeNormal();
				const double AlongMps = FVector2D::DotProduct(FVector2D(Body.Sense.Balance.Velocity.X, Body.Sense.Balance.Velocity.Y), StepWay) / 100.0;
				if (!StepWay.IsNearlyZero() && AlongMps < Limits.FollowQuickCarriedMps)
				{
					Body.FollowDueS = FMath::Min(Body.FollowDueS, Body.ElapsedS - Limits.FollowQuickS);
					return;
				}
			}
			// And it catches the body as well as standing beside the first foot: set down by balance.follow_quick_catch of
			// the way from beside the first foot to where a recovery step to the capture point would go. (Set down beside
			// it, the second foot stood under a body that went on at 0.3 m/s; and lifted with no weight shift, it left the
			// body over neither foot, which fell toward the lifted foot's side while it swung: a third step that way.)
			const FVector RecoveryAt = Plan.Target;
			FVector CatchTarget = QuickTarget;
			if (Limits.FollowQuickCatch > 0.0)
			{
				CatchTarget = FMath::Lerp(QuickTarget, FVector(Plan.Target.X, Plan.Target.Y, QuickTarget.Z), Limits.FollowQuickCatch);
				// Across the stance within balance.follow_quick_width_cm of its width from the first foot (decision 125's bound):
				// pushed sideways, the catch put the second foot 18.7 cm from the first for a stance of 26.4.
				const FVector2D Across = FVector2D(QuickTarget.X - SteppedAt.X, QuickTarget.Y - SteppedAt.Y);
				const double WidthCm = Across.Size();
				if (WidthCm > 1.0)
				{
					const FVector2D AcrossDir = Across / WidthCm;
					const FVector2D Offset(CatchTarget.X - SteppedAt.X, CatchTarget.Y - SteppedAt.Y);
					const double Now = FVector2D::DotProduct(Offset, AcrossDir);
					const double Kept = FMath::Clamp(Now, WidthCm - Limits.FollowQuickWidthCm, WidthCm + Limits.FollowQuickWidthCm);
					// And along the stance, fore and aft of the first foot, no more than balance.follow_quick_fore_aft_cm, so
					// that the catch ends with the feet even (the owner, 30 November 2026: "better that the catch of balance
					// ends with the feet even"; set where a recovery step would go, the second foot came down 17 cm short of
					// the first after 40 N*s into the back, and a regrouping step was made two seconds later).
					const FVector2D AlongDir(-AcrossDir.Y, AcrossDir.X);
					const double Along = FVector2D::DotProduct(Offset, AlongDir);
					const double AlongKept = FMath::Clamp(Along, -Limits.FollowQuickForeAftCm, Limits.FollowQuickForeAftCm);
					const FVector2D Moved2 = AcrossDir * (Kept - Now) + AlongDir * (AlongKept - Along);
					CatchTarget += FVector(Moved2, 0.0);
				}
			}
			const FVector2D Moved(CatchTarget.X - Plan.Target.X, CatchTarget.Y - Plan.Target.Y);
			for (FVector2D& Corner : Sole)
			{
				Corner += Moved;
			}
			FVector2D Landing;
			const double MarginCm = Body.Stepper->LandingMarginCm(Body.FollowSide, Sole, Limits.StepTimeS, Landing);
			if (MarginCm >= Limits.FollowQuickMarginCm)
			{
				Plan.Target = FVector(CatchTarget.X, CatchTarget.Y, Plan.Target.Z);
				Plan.bReachLimited = false;
				Plan.bWidthLimited = false;
				Plan.Cross = 0;
				Plan.Pass = 0;
				Plan.AimOffsetCm = FVector2D::ZeroVector;
				Plan.bAsked = true;
				Plan.bRegroup = true;
				Plan.bFollow = true;
				Plan.bQuickFollow = true;
				Plan.CaptureAtLanding = Landing;
				Plan.PlannedMarginCm = MarginCm;
				Body.FollowDueS = -1.0;
				++Body.StaggerFollows;
				// The foot it comes to is anchored where it stands now, as for the slow follow.
				Body.PartBodyFeet->AnchorFeet(1 - Body.FollowSide);
				Body.Stepper->LetShiftGo();
				UE_LOG(LogSandbox, Display, TEXT("Body controller: %s follows at once, %.1f cm to beside the foot that stepped (the capture point %.1f cm inside the support to come), at %.3f s; a recovery step would go to (%.1f, %.1f), set down at (%.1f, %.1f); the capture point (%.1f, %.1f), the body going (%.2f, %.2f) m/s"),
					*Body.FootBoneName[Body.FollowSide].ToString(), AwayCm, MarginCm, Body.ElapsedS, RecoveryAt.X, RecoveryAt.Y, CatchTarget.X, CatchTarget.Y,
					Body.Sense.Balance.CapturePoint.X, Body.Sense.Balance.CapturePoint.Y, Body.Sense.Balance.Velocity.X / 100.0, Body.Sense.Balance.Velocity.Y / 100.0);
				Body.Stepper->StartSwing(Plan, Sole, Limits.StepTimeS, false);
				return;
			}
		}
		return;
	}
	Body.FollowDueS = -1.0;
	// The foot that stepped is anchored where it stands now: its anchor was set as it touched the floor, and a foot that
	// touches while the body still travels slides on (15 cm after a push of 80 N*s; the other foot then came to where
	// the anchor was, 18 cm behind the foot it was to stand beside, and a regrouping step had to put that right).
	Body.PartBodyFeet->AnchorFeet(1 - Body.FollowSide);
	FVector FootAt[2];
	FVector Stance;
	const FVector Off = Body.PartBodyFeet->StanceError(FootAt, Stance);
	// After the second of two blows (decision 124) the passed foot comes back unless it is within balance.follow_quick_width_cm
	// already: 9 to 12 cm off counted as beside it by the regrouping step's tolerance, the body stood, and a regrouping step
	// brought the foot back 0.7 s later, the pause the owner had asked away ("at the end the right foot set back to the left").
	if (Off.Size2D() <= (Body.StepChosen.bAgain && Body.bFollowAfterChosen ? Limits.FollowQuickWidthCm : Limits.RegroupToleranceCm))
	{
		return;
	}
	const FVector Targets[2] = { FootAt[1] - Stance, FootAt[0] + Stance };
	if (RequestRegroupStep(Body.FollowSide, Targets[Body.FollowSide], true))
	{
		++Body.StaggerFollows;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the feet stand %.1f cm from their stance; %s follows the foot that stepped, at %.3f s"),
			Off.Size2D(), *Body.FootBoneName[Body.FollowSide].ToString(), Body.ElapsedS);
	}
}

bool FSandboxRegroup::RequestRegroupStep(int32 Side, const FVector& Target, bool bFollow)
{
	FString Error;
	if (!Body.RequestStep(Body.FootBoneName[Side], Target, Error))
	{
		return false;
	}
	Body.Stepper->MarkPendingRegroup(bFollow);
	Body.bRegroupIsFollow = bFollow;
	Body.RegroupIntegralCm = FVector2D::ZeroVector;
	// The whole sole where it will stand: a foot left behind in a lunge stands on its toes, and the part of its
	// sole that touches the floor is not what it will stand on.
	TArray<FVector2D> WholeSole;
	FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[Side] }, WholeSoleToleranceCm, WholeSole);
	const FSandboxSensedBody* Foot = Body.SenseBody(Body.FootBoneName[Side]);
	if (WholeSole.Num() > 0 && Foot && Foot->IsValidBodyInstance())
	{
		const FVector At = Foot->GetUnrealWorldTransform().GetLocation();
		const FVector2D Move(Target.X - At.X, Target.Y - At.Y);
		for (FVector2D& Corner : WholeSole)
		{
			Corner += Move;
		}
		Body.Stepper->SetPendingSole(WholeSole);
	}
	return true;
}

void FSandboxRegroup::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateRegroup);
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	// Only a body that stands quietly after steps of its own brings its feet together: both feet on the floor, at
	// rest, the capture point inside the support, and nothing pushing it (a body braced against a held push keeps
	// the stance it braced in).
	constexpr double BracedCm = 1.0;
	// L2 (balance.regroup_always): not while a wall, a table or a thing holds the body: the weight would have to go over
	// onto one foot against what it leans on (pushed into a wall, the body stood two seconds on the foot by the wall and fell).
	const bool bHeldByWorld = Limits.RegroupAlways > 0.5 && Limits.RegroupHeldN > 0.0 && Body.HeldByWorldN >= Limits.RegroupHeldN;
	const bool bQuiet = Body.States.Now == ESandboxBodyState::Standing && Body.RegroupLeft > 0 && Limits.RegroupWaitS > 0.0 && Body.PlacedFeet.Num() == 0 &&
		Body.LeanCm.Size() < BracedCm && !bHeldByWorld &&
		!Body.IsStepUnderWay() && Body.Sense.Balance.bValid && Body.Sense.Balance.FootForceN[0] > 0.0 && Body.Sense.Balance.FootForceN[1] > 0.0 &&
		Body.Sense.Balance.Velocity.Size2D() <= Limits.RecoverSpeedMps * 100.0 && Body.LastDecisionMarginCm > 0.0;
	RegroupQuietS = bQuiet ? RegroupQuietS + DeltaTime : 0.0;
	if (!bQuiet)
	{
		return;
	}
	FVector FootAt[2];
	FVector Stance;
	const FVector Off = Body.PartBodyFeet->StanceError(FootAt, Stance);
	// (R4, balance.clip_lead_drop_regroup_wait_s: soon after a lead's drop, a stance not too wide is closed sooner, as the end of the step the
	// hit broke off rather than a step of its own after it.)
	const bool bSoon = Limits.ClipLeadDropRegroupWaitS > 0.0 && Body.IsNeededStepsOnly() && Off.Size2D() <= Limits.ClipLeadDropRegroupMaxCm;
	// Audit 10 (life.regroup_soon): soon after a step for balance of this stand the stance is closed as the end of the recovery.
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const bool bSoonAfterStep = Life.RegroupSoon > 0.5 && !Body.bRisenStance && !Body.ClipLead.bActive && Body.LastStaggerLandS >= 0.0 &&
		Body.ElapsedS - Body.LastStaggerLandS <= Life.RegroupSoonWithinS && Off.Size2D() <= Life.RegroupSoonMaxCm;
	double WaitS = bSoon ? FMath::Min(Limits.ClipLeadDropRegroupWaitS, Limits.RegroupWaitS) : Limits.RegroupWaitS;
	if (bSoonAfterStep && Life.RegroupSoonWaitS < WaitS)
	{
		WaitS = Life.RegroupSoonWaitS;
	}
	if (RegroupQuietS < WaitS - KINDA_SMALL_NUMBER)
	{
		return;
	}
	const bool bAskedSoon = bSoonAfterStep && RegroupQuietS < Limits.RegroupWaitS - KINDA_SMALL_NUMBER;
	RegroupQuietS = 0.0;
	// (Decision 201, getup.keep_risen_stance_cm: after a get-up the stance it rose in is a stance too, within its own tolerance.)
	const bool bKeepRisen = Body.bRisenStance && Body.Tuning.GetUp.KeepRisenStanceCm > 0.0 && Off.Size2D() <= Body.Tuning.GetUp.KeepRisenStanceCm;
	if (Off.Size2D() <= Limits.RegroupToleranceCm || bKeepRisen)
	{
		Body.RegroupLeft = 0;
		Body.PullFootPulledSide = -1;
		return;
	}
	// Either foot can close the stance. The one to move is the one whose move leaves the feet under the body: the
	// middle of the stance it would make is nearer the centre of mass.
	const FVector Targets[2] = { FootAt[1] - Stance, FootAt[0] + Stance };
	const FVector Middle[2] = { FootAt[1] - Stance * 0.5, FootAt[0] + Stance * 0.5 };
	int32 Side = FVector::DistSquared2D(Middle[0], Body.Sense.Balance.CenterOfMass) <= FVector::DistSquared2D(Middle[1], Body.Sense.Balance.CenterOfMass) ? 0 : 1;
	// L2 (balance.follow_step): the foot that did not step last comes to the one that did, so that the body stays where
	// its steps took it. (By the rule above, after a step back of 47 cm the same foot came forward again and the body
	// ended 6 cm from where it had stood.)
	// Only after a step of this stand that came down a moment ago: the last step of the log may be one from before a fall
	// (a body that had got up was told to bring a foot to the one that had stepped before it fell; the step never
	// reached the floor and the body walked for the rest of the run).
	if (Limits.FollowStep > 0.5 && Body.LastBalanceStepSide >= 0 && Body.ElapsedS - Body.Stepper->LastBalanceStep() <= 10.0)
	{
		Side = 1 - Body.LastBalanceStepSide;
	}
	Body.LastBalanceStepSide = -1;
	// Decision 532 (life.pull_foot_out_cm): after a foot was pulled out from under a thing, the other foot comes to it (the rule above
	// brought the pulled foot back forward, onto the thing again).
	constexpr double PulledWithinS = 5.0;
	// (Not after a step for balance taken since the pull: the follow's rule above has the foot that did not step come to it.)
	if (Body.PullFootPulledSide >= 0 && Body.ElapsedS - Body.PullFootPulledS <= PulledWithinS && Body.Stepper->LastBalanceStep() <= Body.PullFootPulledS)
	{
		Side = 1 - Body.PullFootPulledSide;
	}
	Body.PullFootPulledSide = -1;
	--Body.RegroupLeft;
	if (RequestRegroupStep(Side, Targets[Side], false))
	{
		Body.BehaviourView.RegroupsSoon += bAskedSoon ? 1 : 0;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the feet stand %.1f cm from their stance; %s steps back to its place"),
			Off.Size2D(), *Body.FootBoneName[Side].ToString());
	}
}

FVector2D FSandboxRegroup::Lead(double DeltaTime)
{
	// The pelvis's goal is moved for as long as the capture point is not where the body is to stand: the legs' frames
	// follow the body, and the leg left behind in a lunge holds it back, so a goal set once is not reached.
	// By the distance still to go, plus a part that grows while it stays (balance.regroup_shift_gain_per_s), no
	// further than balance.regroup_lead_max_cm: a goal far beyond the stance foot folds the leg under it.
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	const FVector2D ErrorCm = Body.RegroupPoint - Body.Sense.Balance.CapturePoint;
	// L2: a follow's goal grows by its own rate (balance.follow_shift_gain_per_s). It brings the body back onto a heel,
	// which leaves a few centimetres to stop in where a step forward onto the toes leaves 17: at the regrouping step's
	// rate a body struck in the face was carried through its rear foot at 0.5 m/s and made four more steps.
	const double GainPerS = Body.bRegroupIsFollow ? Limits.FollowShiftGainPerS : Limits.RegroupShiftGainPerS;
	Body.RegroupIntegralCm += ErrorCm * (GainPerS * DeltaTime);
	if (Body.RegroupIntegralCm.Size() > Limits.RegroupLeadMaxCm)
	{
		Body.RegroupIntegralCm = Body.RegroupIntegralCm.GetSafeNormal() * Limits.RegroupLeadMaxCm;
	}
	FVector2D LeadCm = ErrorCm * Limits.RegroupLeadGain + Body.RegroupIntegralCm;
	if (LeadCm.Size() > Limits.RegroupLeadMaxCm)
	{
		LeadCm = LeadCm.GetSafeNormal() * Limits.RegroupLeadMaxCm;
	}
	return LeadCm;
}

void FSandboxRegroup::TickLed()
{
	SANDBOX_SCOPE(UpdateLed);
	// R4, the legs (C29, FR-45, decision 48: after the reflex's delay a standing body yields and its legs follow the pull). What
	// the holds pull the body with, level: a hand that pulls a standing body along leads it, a chosen step at a time, the way of
	// the pull. The steps are L2's chosen steps (never across the other foot, the feet taking turns, the weight over first), so
	// a step that is needed still comes first and a body that falls is let go.
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	FVector2D PullN = FVector2D::ZeroVector;
	for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
	{
		PullN += FVector2D(Hold.PullN.X, Hold.PullN.Y);
	}
	const bool bPulled = Limits.LedFromN > 0.0 && Body.IsUpright() && Body.PlacedFeet.Num() == 0 && PullN.Size() >= Limits.LedFromN;
	if (!bPulled)
	{
		if (bLedByPull)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: no longer led by a pull at %.3f s (%d steps asked)"), Body.ElapsedS, LedAsks);
		}
		LedSinceS = -1.0;
		bLedByPull = false;
		return;
	}
	if (LedSinceS < 0.0)
	{
		LedSinceS = Body.ElapsedS;
	}
	if (Body.ElapsedS - LedSinceS < Limits.LedWaitS - KINDA_SMALL_NUMBER)
	{
		return;
	}
	if (!bLedByPull)
	{
		bLedByPull = true;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: led by a pull of %.0f N toward (%.2f, %.2f) from %.3f s"), PullN.Size(),
			PullN.GetSafeNormal().X, PullN.GetSafeNormal().Y, Body.ElapsedS);
	}
	if (Body.Swing.bActive || Body.Stepper->PendingStep().bActive || Body.StepChosen.bPending || Body.bStepNeeded || Body.InMechanics())
	{
		return;
	}
	Body.StepChosen.bPending = true;
	Body.StepChosen.bBegun = false;
	Body.StepChosen.bAgain = false;
	Body.StepChosen.bLed = true;
	Body.StepChosen.Way = PullN.GetSafeNormal();
	Body.StepChosen.Ns = PullN.Size();
	Body.StepChosen.LeastCm = Limits.LedStepCm;
	Body.StepChosen.AskedS = Body.ElapsedS;
	++LedAsks;
}
