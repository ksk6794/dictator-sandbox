#include "SandboxStepper.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyFeet.h"
#include "SandboxBodyMuscles.h"

#include "SandboxBodyController.h"
#include "SandboxRegroup.h"
#include "SandboxBodyProbe.h"
#include "PhysicsControlComponent.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxCover.h"
#include "SandboxGetUp.h"
#include "SandboxFall.h"
#include "SandboxPullWalk.h"
#include "SandboxCarryAim.h"
#include "SandboxOffer.h"
#include "SandboxStruggle.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::WholeSoleToleranceCm;
using SandboxBodyShared::KeepLatest;


void FSandboxStepper::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStep);
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	if (!Body.IsUpright())
	{
		// A body that falls has let go of its feet already (EnterState).
		Body.Swing.bActive = false;
		return;
	}
	// Legs placed from outside (a scenario's foot_target) are not the controller's to step with.
	if (Body.PlacedFeet.Num() > 0 || !Body.AnimInstance())
	{
		return;
	}

	if (Pending.bActive)
	{
		// The foot lifts once the weight is over the stance foot (the capture point within
		// balance.step_shift_ready_cm of its sole: it can carry the body alone while the other swings), or when
		// the shift has taken long enough.
		Pending.ElapsedS += DeltaTime;
		FVector2D Landing;
		if (Pending.Plan.bFollow)
		{
			// L2: the foot that follows is aimed, in every tick, at the place beside where the other foot stands now. While
			// the weight comes over, that foot may be drawn in under the body (16 cm after a step back of 51); aimed at
			// where it stood when the follow was asked for, a regrouping step had to put the stance right afterwards. The
			// lift below is judged on this target, the one the foot will go to.
			FVector FootAt[2];
			FVector Stance;
			Body.PartBodyFeet->StanceError(FootAt, Stance);
			const int32 StanceSide = 1 - Pending.Plan.Side;
			const FVector StanceAt = Body.PartBodyFeet->FlatFootPoint(StanceSide);
			const FVector NewTarget = Pending.Plan.Side == 0 ? StanceAt - Stance : StanceAt + Stance;
			const FVector2D Moved(NewTarget.X - Pending.Plan.Target.X, NewTarget.Y - Pending.Plan.Target.Y);
			for (FVector2D& Corner : Pending.TargetSole)
			{
				Corner += Moved;
			}
			Pending.Plan.Target = FVector(NewTarget.X, NewTarget.Y, Pending.Plan.Target.Z);
		}
		// A follow's swing takes balance.follow_time_s (a foot that catches up, not a step that is placed).
		double AskedTimeS = Pending.Plan.bFollow ? Limits.FollowTimeS : Limits.StepAskedTimeS;
		const double MarginCm = LandingMarginCm(Pending.Plan.Side, Pending.TargetSole, AskedTimeS, Landing);
		TArray<FVector2D> StanceSole;
		FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[1 - Pending.Plan.Side] }, Limits.SoleToleranceCm, StanceSole);
		const FVector2D Point = Body.CaptureWithHeldPush(Body.Sense.Balance);
		bool bOver = StanceSole.Num() > 0 && FSandboxBodyProbe::MarginInsidePolygon(StanceSole, Point) >= -Limits.StepShiftReadyCm;
		// R4 (balance.lift_by_com): and the centre of mass itself over the stance sole.
		if (bOver && Limits.LiftByCom > 0.5)
		{
			const double NeedCm = Limits.LiftComInsideCm > 0.0 ? Limits.LiftComInsideCm : -Limits.StepShiftReadyCm;
			bOver = FSandboxBodyProbe::MarginInsidePolygon(StanceSole, FVector2D(Body.Sense.Balance.CenterOfMass.X, Body.Sense.Balance.CenterOfMass.Y)) >= NeedCm;
		}
		if (Pending.Plan.bChosen)
		{
			// L2 (balance.chosen_step): a chosen step waits for its weight shift as an asked one does, but no longer than
			// balance.chosen_step_shift_max_s, and gives way to a step that is needed. It is planned anew as the foot
			// lifts (the body has gone with the push meanwhile) and is aimed anew while it swings, as a recovery step is.
			if (Body.bStepNeeded)
			{
				Pending.bActive = false;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the chosen step gives way after %.2f s: a step is needed (capture point %.1f cm outside the support)"),
					Pending.ElapsedS, -Body.LastDecisionMarginCm);
			}
			else if (bOver || Pending.ElapsedS >= Limits.ChosenStepShiftMaxS - KINDA_SMALL_NUMBER)
			{
				Pending.bActive = false;
				FSandboxStepRecord Plan;
				TArray<FVector2D> Sole;
				// The foot that was to carry the body may have left the floor meanwhile (a hand that holds an arm turned the
				// body onto the other foot): then that foot steps, the one that is free.
				int32 StepSide = Pending.Plan.Side;
				if (Body.Sense.Balance.FootForceN[1 - StepSide] <= 0.0 && Body.Sense.Balance.FootForceN[StepSide] > 0.0)
				{
					StepSide = 1 - StepSide;
				}
				if (Body.Sense.Balance.FootForceN[1 - StepSide] > 0.0 &&
					PlanStep(StepSide, Limits.StepTimeS, Plan, Sole, nullptr, nullptr, 2, nullptr, &PendingLeastMove))
				{
					Plan.bChosen = true;
					Plan.bLed = Pending.Plan.bLed;
					UE_LOG(LogSandbox, Display, TEXT("Body controller: weight shifted for %.3f s%s; the chosen step begins"), Pending.ElapsedS,
						bOver ? TEXT("") : TEXT(", not yet over the stance foot"));
					// The shift is held while the foot swings, unless the body went the other way and the other foot steps.
					bShiftHeld = StepSide == Pending.Plan.Side;
					ShiftAtLiftCm = ShiftCm;
					StartSwing(Plan, Sole, Limits.StepTimeS, true);
					Body.Swing.LeastMove = PendingLeastMove;
				}
				else
				{
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the chosen step is not made: no foot carries the body for it (left %.0f N, right %.0f N), at %.3f s"),
						Body.Sense.Balance.FootForceN[0], Body.Sense.Balance.FootForceN[1], Body.ElapsedS);
				}
			}
			else
			{
				return;
			}
		}
		else if (Pending.Plan.bRegroup)
		{
			// A regrouping step is not needed for balance, so its foot lifts only when the step will hold: the capture
			// point, where it will be when the foot lands, inside the support the step gives by balance.regroup_margin_cm.
			// That is a body on its way onto the stance foot, as a person pushes off the foot left behind, not one that
			// has come to rest over it. (Waiting for the centre of mass to stand over the stance sole took 0.5 to 1.2 s
			// and a pelvis's goal far beyond that foot; out of a deep lunge the body did not get there at all.) A body
			// that does not get that far keeps its feet where they are.
			bOver = MarginCm >= Limits.RegroupMarginCm;
			// Decision 370 (life.follow_lifted_s): a follow's foot that has left the floor already steps. The rule above keeps a loaded
			// foot down until the step will hold; from a wide straddle the body rose over the other foot with this one hanging
			// clear of the floor, the foreseen capture point (run away from the stance sole for the whole swing, as if nothing
			// held the body) never came inside, and the body tipped back onto the foot it had lifted.
			// The owner on the next film (the lift made "no difference"): what reads as dragging is before the swing. The foot, carrying
			// 230 N and then 35 N as the body rose over the other, slid 15 cm along the floor in 0.3 s before it had left it. A foot
			// that carries no more than life.follow_lifted_below_n counts as lifted.
			// Only a follow from a wide stance, life.follow_lifted_wide_cm or more to go: begun so early, the short follow after a
			// chosen step (16 cm, after 40 N*s into the back) left the body to a second step of 56 cm.
			const FSandboxSensedBody* PendingFoot = Body.SenseBody(Body.FootBoneName[Pending.Plan.Side]);
			const bool bWideFollow = Body.Tuning.Life.FollowLiftedWideCm > 0.0 && PendingFoot && PendingFoot->IsValidBodyInstance() &&
				FVector::Dist2D(PendingFoot->GetUnrealWorldTransform().GetLocation(), Pending.Plan.Target) >= Body.Tuning.Life.FollowLiftedWideCm;
			const double LiftedBelowN = bWideFollow ? Body.Tuning.Life.FollowLiftedBelowN : 0.0;
			const bool bInAir = Body.Sense.Balance.FootForceN[Pending.Plan.Side] <= LiftedBelowN && Body.Sense.Balance.FootForceN[1 - Pending.Plan.Side] > LiftedBelowN;
			// The owner on that step's film (5 December 2026: "at the end he strangely drags the right foot to the left"): the foot came
			// in from 53 cm in 0.3 s, lifted as any step's, 8 cm, under a leg that stayed straight while the pelvis rose. Such a
			// follow lifts its foot life.follow_lifted_lift_cm, which bends the knee.
			Pending.bLiftedFollow = false;
			Pending.LiftedS = bInAir ? Pending.LiftedS + DeltaTime : 0.0;
			if (!bOver && Pending.Plan.bFollow && Body.Tuning.Life.FollowLiftedS > 0.0 && Pending.LiftedS >= Body.Tuning.Life.FollowLiftedS - KINDA_SMALL_NUMBER && !Body.bStepNeeded)
			{
				// Only a body that is over where it will stand: the capture point as it is now inside the support the step gives.
				// (A body the push still carries has its rear foot off the floor too: followed at once, 0.15 s after its first
				// step came down, a body pushed with 80 N*s from a quarter was not caught by the foot set beside the first, and fell.)
				TArray<FVector2D> ToCome = StanceSole;
				ToCome.Append(Pending.TargetSole);
				TArray<FVector2D> Hull;
				FSandboxBodyProbe::ConvexHull2D(ToCome, Hull);
				const double NowCm = Hull.Num() > 0 ? FSandboxBodyProbe::MarginInsidePolygon(Hull, Point) : -1.0e6;
				// AQ-20's part (life.follow_lifted_margin_cm): a foot that hangs is set down once the body is that far inside.
				if (NowCm >= Body.Tuning.Life.FollowLiftedMarginCm)
				{
					bOver = true;
					Pending.bLiftedFollow = bWideFollow;
					AskedTimeS = FMath::Min(AskedTimeS, Body.Tuning.Life.FollowLiftedTimeS);
					++Body.BehaviourView.LiftedFollows;
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the step's foot has carried nothing for %.2f s: it steps, at %.3f s (the capture point %.1f cm inside the support to come, foreseen %.1f cm outside it)"),
						Pending.LiftedS, Body.ElapsedS, NowCm, -MarginCm);
				}
			}
			// Decision 123: a follow after a chosen step shifts the weight for balance.follow_shift_min_s at least. (A body
			// whose legs yielded to the push came to rest over its front foot with its capture point there for a moment: the
			// shift was "done" in 0.011 s, the other foot lifted, and the body, its centre of mass still between the feet,
			// fell toward the lifted foot while it swung: a step of 38 cm back.)
			if (bOver && Pending.Plan.bFollow && Body.bFollowAfterChosen && Pending.ElapsedS < Limits.FollowShiftMinS - KINDA_SMALL_NUMBER)
			{
				bOver = false;
			}
			// Audit 10 (life.regroup_shift_min_s): the same for a regrouping step that is no follow. (After a hand let go of an
			// arm the shift was "done" in 0.011 s with the stepping foot under 55% of the weight; the body went over the other
			// foot and out, and stepped 40 to 48 cm to the side with both arms out, in two runs of five.)
			if (bOver && !Pending.Plan.bFollow && Body.Tuning.Life.RegroupShiftMinS > 0.0 && Pending.ElapsedS < Body.Tuning.Life.RegroupShiftMinS - KINDA_SMALL_NUMBER)
			{
				bOver = false;
			}
			// L2 (balance.regroup_always, and every follow): a step that is needed is not kept waiting by one that is not.
			// (The body stood two seconds on one foot with the capture point 20 to 35 cm outside its support, waiting
			// for a weight shift that a wall did not let it make, and fell.)
			if (!bOver && Body.bStepNeeded && (Limits.RegroupAlways > 0.5 || Pending.Plan.bFollow))
			{
				Pending.bActive = false;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the step to the stance is given up after %.2f s: a step is needed (capture point %.1f cm outside the support)"),
					Pending.ElapsedS, -Body.LastDecisionMarginCm);
			}
			else if (!bOver && Pending.Plan.bFollow && Body.IsPushedOrHeld())
			{
				// A push or a hold that came after the follow was asked for: the body does not go on shifting its weight
				// against it; it stands (and leans into the push), and the regrouping step sees to the feet later.
				Pending.bActive = false;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the follow is given up after %.2f s: something pushes or holds the body"), Pending.ElapsedS);
				return;
			}
			else if (!bOver)
			{
				if (Pending.ElapsedS >= Limits.RegroupShiftMaxS - KINDA_SMALL_NUMBER)
				{
					Pending.bActive = false;
					if (!Pending.Plan.bFollow)
					{
						// A follow that is given up leaves the stance to the regrouping step of a body that stands quietly.
						Body.RegroupLeft = 0;
					}
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the weight did not come over the stance foot in %.2f s; the feet stay where they are (capture point (%.1f, %.1f), wanted at (%.1f, %.1f); at landing (%.1f, %.1f), %.1f cm inside the support to come; swing foot carries %.0f N; pelvis lowered %.1f cm)"),
						Pending.ElapsedS, Point.X, Point.Y, Body.RegroupPoint.X, Body.RegroupPoint.Y, Landing.X, Landing.Y, MarginCm, Body.Sense.Balance.FootForceN[Pending.Plan.Side], Body.LowerCm);
				}
				return;
			}
		}
		if (!Pending.bActive)
		{
			// Given up above for a step that is needed (it is planned below, in this tick), or a chosen step that has begun.
		}
		else if (bOver || Pending.ElapsedS >= Limits.StepShiftMaxS - KINDA_SMALL_NUMBER)
		{
			Pending.bActive = false;
			if (Pending.Plan.bFollow)
			{
				// The foot the follow comes to is anchored where it stands as the other lifts (the target above was taken from there).
				const int32 StanceSide = 1 - Pending.Plan.Side;
				Body.PartBodyFeet->AnchorFeet(StanceSide);
			}
			Pending.Plan.CapturePoint = Body.CaptureWithHeldPush(Body.Sense.Balance);
			Pending.Plan.CaptureAtLanding = Landing;
			Pending.Plan.PlannedMarginCm = MarginCm;
			Pending.Plan.From = Body.Mesh->GetBodyInstance(Body.FootBoneName[Pending.Plan.Side])->GetUnrealWorldTransform().GetLocation();
			UE_LOG(LogSandbox, Display, TEXT("Body controller: weight shifted for %.3f s%s"), Pending.ElapsedS,
				bOver ? TEXT("") : TEXT(", not yet over the stance foot; the foot lifts anyway"));
			bShiftHeld = true;
			ShiftAtLiftCm = ShiftCm;
			StartSwing(Pending.Plan, Pending.TargetSole, AskedTimeS, false);
			if (Pending.bLiftedFollow && Body.Tuning.Life.FollowLiftedLiftCm > 0.0)
			{
				Body.Swing.LiftCm = FMath::Max(Body.Swing.LiftCm, Body.Tuning.Life.FollowLiftedLiftCm);
			}
		}
		else
		{
			return;
		}
	}

	if (!Body.Swing.bActive)
	{
		// Recovery steps are the stagger's; a standing body steps only when asked to (RequestStep).
		// L2 (balance.chosen_step): or a step that a blow chose while no step was needed. A step that is needed takes the
		// chosen one's place.
		if (Body.StepChosen.bPending && Body.bStepNeeded)
		{
			Body.StepChosen.bPending = false;
		}
		const bool bChosenNow = Body.StepChosen.bPending && Body.States.Now == ESandboxBodyState::Stagger;
		if (Body.States.Now != ESandboxBodyState::Stagger || !(Body.bStepNeeded || bChosenNow))
		{
			return;
		}
		const FVector2D LeastMove = bChosenNow ? Body.StepChosen.Way * Body.StepChosen.LeastCm : FVector2D::ZeroVector;
		// A chosen step again (decision 124) goes its least move beyond the foot that stepped last, the way of the push: the
		// second blow carries the body further. (Measured from where the other foot stood, it went 8.6 cm and stopped short of
		// the first foot: the body went 9 cm in all, and the second blow was hardly seen again.)
		FVector2D LeastMoves[2] = { LeastMove, LeastMove };
		if (bChosenNow && Body.StepChosen.bAgain && Body.StepLog.Num() > 0)
		{
			const FVector Last = Body.PartBodyFeet->FlatFootPoint(Body.StepLog.Last().Side);
			for (int32 Each = 0; Each < 2; ++Each)
			{
				const FVector Here = Body.PartBodyFeet->FlatFootPoint(Each);
				const double BehindCm = FVector2D::DotProduct(FVector2D(Last.X - Here.X, Last.Y - Here.Y), Body.StepChosen.Way);
				LeastMoves[Each] = Body.StepChosen.Way * (Body.StepChosen.LeastCm + FMath::Max(BehindCm, 0.0));
			}
		}
		FSandboxStepRecord Plans[2];
		TArray<FVector2D> Soles[2];
		// Only a foot whose other foot is on the floor can step: the body has to stand on something meanwhile.
		// (A blow that lifts one foot leaves that foot as the only one that can.)
		bool bPlanned[2] = { false, false };
		for (int32 Each = 0; Each < 2; ++Each)
		{
			bPlanned[Each] = Body.Sense.Balance.FootForceN[1 - Each] > 0.0 &&
				PlanStep(Each, Limits.StepTimeS, Plans[Each], Soles[Each], nullptr, nullptr, 2, nullptr, bChosenNow ? &LeastMoves[Each] : nullptr);
			// L2: a chosen step is never made across the other foot. A push from a side takes the load off the far foot
			// for a moment, and the near foot, the one that should step out, has then nothing to stand on meanwhile: the
			// far foot's step across was the only one that could be planned (the push matrix's chest pushed to the left at
			// 30 N*s: a step across, and two more to undo it). Such a plan does not count; the request is kept and tried
			// again in the next tick, until the foot on the push's side can step or the request's time is up.
			// A chosen step again (decision 124) may pass the other foot the way of the push, never cross it: the foot that
			// stayed in front steps back past the one that stepped, as a person struck twice does.
			if (bChosenNow && bPlanned[Each] && (Plans[Each].Cross != 0 || (Plans[Each].Pass != 0 && !Body.StepChosen.bAgain)))
			{
				bPlanned[Each] = false;
			}
			// And it is the other foot's: the foot that has just stepped does not step again; the request waits for the other
			// to bear its weight. (In the tick of the second blow the foot that had just landed carried nothing yet, the
			// other foot "could not" step, and the same foot stepped back again, 23 cm further, with the other 44 cm behind.)
			if (bChosenNow && Body.StepChosen.bAgain && Body.StepLog.Num() > 0 && Each == Body.StepLog.Last().Side)
			{
				bPlanned[Each] = false;
			}
		}
		if (!bPlanned[0] && !bPlanned[1])
		{
			return;
		}
		int32 Side = 0;
		if (Body.StaggerSteps > 0 && Body.StepLog.Num() > 0 && bPlanned[1 - Body.StepLog.Last().Side])
		{
			// Step after step, the feet take turns.
			Side = 1 - Body.StepLog.Last().Side;
		}
		else if (Limits.LegStep > 0.5 && Body.StruckLeg >= 0 && Body.ElapsedS - Body.StruckLegS <= 0.5 && bPlanned[Body.StruckLeg])
		{
			// L2 (balance.leg_step; decision 97): a leg struck from the front or from behind a moment ago steps itself.
			Side = Body.StruckLeg;
		}
		else if (bChosenNow && bPlanned[0] && bPlanned[1] && Limits.StraightStepFoot > 0.5 &&
			FMath::Abs(Plans[0].PlannedMarginCm - Plans[1].PlannedMarginCm) <= 5.0 && [this]()
			{
				// L2: a chosen step straight ahead or back (within 17 degrees of it) is made by the foot the tuning names,
				// unless the other foot's step would leave the capture point 5 cm further inside (a body held by one arm).
				FVector SupportLocation;
				FQuat SupportRotation;
				Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
				const FVector Left3 = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
				return FMath::Abs(FVector2D::DotProduct(Body.StepChosen.Way, FVector2D(Left3.X, Left3.Y))) <= 0.3;
			}())
		{
			Side = Limits.StraightStepFoot > 1.5 ? 1 : 0;
		}
		else if (bPlanned[0] && bPlanned[1])
		{
			// The first step is made by the foot that catches the capture point better, and of two that catch it
			// alike, by the one that has less far to go. Mirror-image pushes have to choose mirror-image feet, so
			// near-equal figures count as equal, and then the foot on the side the capture point runs to steps, or,
			// straight ahead or back, the one that carries less.
			constexpr double SameCm = 1.0;
			const double Way[2] = { (Plans[0].Target - Plans[0].From).Size2D(), (Plans[1].Target - Plans[1].From).Size2D() };
			// A step across the other foot is not held back: with the weight already on the near foot, lifting it
			// leaves the body on the far one, from which the capture point runs away much faster (40 cm out instead
			// of 15 after a push to the pelvis's side: to 81 cm by the landing instead of 51).
			if (FMath::Abs(Plans[0].PlannedMarginCm - Plans[1].PlannedMarginCm) > SameCm)
			{
				Side = Plans[0].PlannedMarginCm > Plans[1].PlannedMarginCm ? 0 : 1;
			}
			else if (Limits.StraightStepFoot > 0.5 && [this, &Plans]()
				{
					// L2 (balance.straight_step_foot): two feet that catch the capture point alike, and it runs ahead or back
					// within 17 degrees: the named foot, before the shorter way is asked (the owner named the right foot for a
					// push of 80 N*s into the chest; by the shorter way it was the left by a centimetre).
					FVector SupportLocation;
					FQuat SupportRotation;
					Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
					const FVector Left3 = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
					const FVector2D Runs = Plans[0].CaptureAtLanding - FVector2D(Body.Sense.Balance.CenterOfMass.X, Body.Sense.Balance.CenterOfMass.Y);
					return !Runs.IsNearlyZero() && FMath::Abs(FVector2D::DotProduct(Runs.GetSafeNormal(), FVector2D(Left3.X, Left3.Y))) <= 0.3;
				}())
			{
				Side = Limits.StraightStepFoot > 1.5 ? 1 : 0;
			}
			else if (FMath::Abs(Way[0] - Way[1]) > SameCm)
			{
				Side = Way[0] < Way[1] ? 0 : 1;
			}
			else
			{
				FVector SupportLocation;
				FQuat SupportRotation;
				Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
				const FVector Left3 = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
				const FVector2D Runs = Plans[0].CaptureAtLanding - FVector2D(Body.Sense.Balance.CenterOfMass.X, Body.Sense.Balance.CenterOfMass.Y);
				const double Sideways = FVector2D::DotProduct(Runs.GetSafeNormal(), FVector2D(Left3.X, Left3.Y));
				constexpr double StraightCos = 0.1;
				// L2 (balance.straight_step_foot): straight ahead or back, the foot the tuning names (0: the one that carries less).
				const int32 StraightSide = Limits.StraightStepFoot > 1.5 ? 1 : Limits.StraightStepFoot > 0.5 ? 0 : (Body.Sense.Balance.FootForceN[0] <= Body.Sense.Balance.FootForceN[1] ? 0 : 1);
				Side = FMath::Abs(Sideways) > StraightCos ? (Sideways > 0.0 ? 0 : 1) : StraightSide;
			}
		}
		else
		{
			Side = bPlanned[0] ? 0 : 1;
		}
		const int32 Other = 1 - Side;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: feet to step with: left %s (margin %.1f cm%s), right %s (margin %.1f cm%s)"),
			bPlanned[0] ? TEXT("can") : TEXT("cannot"), Plans[0].PlannedMarginCm, Plans[0].Cross != 0 ? TEXT(", across") : TEXT(""),
			bPlanned[1] ? TEXT("can") : TEXT("cannot"), Plans[1].PlannedMarginCm, Plans[1].Cross != 0 ? TEXT(", across") : TEXT(""));
		// The other foot has to be on the floor to carry the body, and after a step it has to have taken weight.
		const double OtherMinN = Body.StaggerSteps > 0 ? Limits.FootContactMinN : 0.0;
		if (!bPlanned[Side] || Body.Sense.Balance.FootForceN[Other] <= OtherMinN)
		{
			return;
		}
		if (bChosenNow)
		{
			// L2: the foot is chosen now; the weight goes over onto the other one first (lifted at once, with half the body's
			// weight on it, the foot came down 8 cm away and the body tipped to its side). The legs are solved over the
			// pelvis's goal, which moves toward the stance foot (UpdateShift), as for a step asked for.
			Body.StepChosen.bPending = false;
			Plans[Side].bChosen = true;
			Plans[Side].bLed = Body.StepChosen.bLed;
			Pending.bActive = true;
			Pending.Plan = Plans[Side];
			Pending.TargetSole = Soles[Side];
			Pending.ElapsedS = 0.0;
	Pending.LiftedS = 0.0;
			PendingLeastMove = LeastMoves[Side];
			for (int32 Each = 0; Each < 2; ++Each)
			{
				const FVector Point = Body.Placement[Each].Mode != USandboxBodyController::EPlacement::None ? Body.Placement[Each].Point : Body.PartBodyFeet->FlatFootPoint(Each);
				Body.PartBodyFeet->PlaceFoot(Each, USandboxBodyController::EPlacement::Planted, Point, USandboxBodyController::EFrame::Stance, Limits.StepEaseS);
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: %s will make the chosen step, for %s %.1f %s (at least %.1f cm the way of the push); the weight goes over first, at %.3f s"),
				*Body.FootBoneName[Side].ToString(), Body.StepChosen.bLed ? TEXT("a pull of") : TEXT("a blow of"), Body.StepChosen.Ns, Body.StepChosen.bLed ? TEXT("N") : TEXT("N*s"), Body.StepChosen.LeastCm, Body.ElapsedS);
			return;
		}
		StartSwing(Plans[Side], Soles[Side], Limits.StepTimeS, true);
	}

	// The swing: the foot's point travels to the target, eased in and out, over an arc, and ends a little below
	// the floor, so that the leg sets the foot down on it whatever the pelvis has done meanwhile.
	Body.Swing.ElapsedS += DeltaTime;
	const double DurationS = FMath::Max(Body.Swing.DurationS, DeltaTime);
	const double Progress = FMath::Clamp(Body.Swing.ElapsedS / DurationS, 0.0, 1.0);
	// Over the target by StepOverShare of the swing: up in the first half of that, then across at the top, then
	// down to below the floor in the rest.
	const double Over = FMath::Clamp(Limits.StepOverShare, KINDA_SMALL_NUMBER, 1.0 - KINDA_SMALL_NUMBER);
	// A recovery step is aimed anew, over the time it has left, until its foot starts down. Aimed once at the lift,
	// the capture point was taken to run away from the stance foot, which a blow had lifted off the floor for the
	// first 0.15 s: the step went 17 cm to the side of where the capture point went.
	if (Body.Swing.bReaim && Progress < Over)
	{
		FSandboxStepRecord Aim;
		TArray<FVector2D> AimSole;
		const FVector2D KeepAim = Body.StepLog.Last().AimOffsetCm;
		// A chosen step keeps its least move while no step is needed. Once one is (another blow, from another side), it is
		// aimed as any recovery step: at the capture point.
		if (PlanStep(Body.Swing.Side, FMath::Max(DurationS - Body.Swing.ElapsedS, 0.0), Aim, AimSole, &Body.Swing.LiftSole, &Body.Swing.From, Body.Swing.Cross, &KeepAim,
			Body.Swing.LeastMove.IsNearlyZero() || Body.bStepNeeded ? nullptr : &Body.Swing.LeastMove))
		{
			// balance.reaim_max_cm_per_s: a new aim moves the foot's point (the target times how far across the swing is) no faster
			// than that; the target and its sole go that far toward the aim, and the rest of the way in later ticks while the step is
			// still aimed. (A push held for a second let go while the foot was over its target: the capture point lost the push's
			// share at once, the aim went back 21 cm in a tick, the foot's point with it, and the thigh's target turned 28 degrees
			// in a frame.)
			const FVector2D Move(Aim.Target.X - Body.Swing.Target.X, Aim.Target.Y - Body.Swing.Target.Y);
			const double AcrossNow = FMath::SmoothStep(0.0, 1.0, FMath::Min(Progress / Over, 1.0));
			if (Limits.ReaimMaxCmPerS > 0.0 && Move.Size() * AcrossNow > Limits.ReaimMaxCmPerS * DeltaTime)
			{
				const FVector2D Kept = Move.GetSafeNormal() * (Limits.ReaimMaxCmPerS * DeltaTime / AcrossNow);
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the step in the air aimed anew by %.1f cm in a tick at %.3f s, %.0f%% across; its target moves %.1f cm"),
					Move.Size(), Body.ElapsedS, 100.0 * AcrossNow, Kept.Size());
				for (FVector2D& Corner : AimSole)
				{
					Corner -= Move - Kept;
				}
				Aim.Target.X = Body.Swing.Target.X + Kept.X;
				Aim.Target.Y = Body.Swing.Target.Y + Kept.Y;
			}
			Body.Swing.Target = Aim.Target;
			Body.Swing.TargetSole = AimSole;
			FSandboxStepRecord& Record = Body.StepLog.Last();
			Record.Target = Aim.Target;
			Record.bReachLimited = Aim.bReachLimited;
			Record.bWidthLimited = Aim.bWidthLimited;
			Record.Cross = Aim.Cross;
		}
	}
	const double Across =FMath::SmoothStep(0.0, 1.0, FMath::Min(Progress / Over, 1.0));
	// Down from balance.step_descent_share of the swing, which may begin before the foot is over its target: down only
	// after it (in the last 20% of a 0.25 s swing), the foot met the floor at 1.7 m/s with 1400 N, the slanted leg threw
	// the pelvis back, and a 30 N*s push caught with 10 cm to spare took a second step out of the other side.
	const double DescentFrom = FMath::Clamp(Limits.StepDescentShare, KINDA_SMALL_NUMBER, 1.0 - KINDA_SMALL_NUMBER);
	const double Descent = Progress > DescentFrom ? FMath::SmoothStep(0.0, 1.0, (Progress - DescentFrom) / (1.0 - DescentFrom)) : 0.0;
	// The foot leaves the floor at rest and speeds up. (Raised along a sine, it started at its fastest, 1.8 m/s, and the
	// leg drove its toe into the floor as it lifted: up to 3800 N, the stance foot thrown off the floor.)
	const double Rise = FMath::SmoothStep(0.0, 1.0, FMath::Min(Progress / (0.5 * Over), 1.0));
	// The swing leg stiffens over the swing's ease (Swing.EaseS: balance.step_ease_s, longer for a tilted pelvis), not at once.
	if (Body.Swing.ElapsedS <= Body.Swing.EaseS + DeltaTime)
	{
		Body.PartBodyMuscles->PushTuningToControls();
	}
	const FVector LastPoint = Body.Swing.Point;
	Body.Swing.Across = Across;
	Body.Swing.Descent = Descent;
	Body.Swing.Point = FMath::Lerp(Body.Swing.From, Body.Swing.Target, Across) +
		FVector(0.0, 0.0, Body.Swing.LiftCm * Rise * (1.0 - Descent) - Limits.StepPressCm * Descent);
	if (Body.Swing.Pass != 0)
	{
		// Across the other foot: over the floor along a quadratic curve through the pass point (halfway), so that
		// the foot goes round the other foot instead of through it.
		const FVector2D From2(Body.Swing.From.X, Body.Swing.From.Y);
		const FVector2D Target2(Body.Swing.Target.X, Body.Swing.Target.Y);
		const FVector2D Control2 = 2.0 * Body.Swing.PassPoint - 0.5 * (From2 + Target2);
		const FVector2D Curve = From2 * FMath::Square(1.0 - Across) + Control2 * (2.0 * Across * (1.0 - Across)) + Target2 * FMath::Square(Across);
		Body.Swing.Point.X = Curve.X;
		Body.Swing.Point.Y = Curve.Y;
	}
	Body.Swing.Point += Body.Swing.StartOffset * (1.0 - Across);
	Body.Swing.VelocityCmS = DeltaTime > 0.0 ? (Body.Swing.Point - LastPoint) / DeltaTime : FVector::ZeroVector;
	Body.Placement[Body.Swing.Side].Point = Body.Swing.Point;
	// The swinging foot's assist follows the swing's point, moving: the world gives it no pull (PushTuningToControls), only its turn.
	for (const USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		if (Body.IsSwingFoot(Assist))
		{
			FPhysicsControlTarget Target;
			Target.TargetPosition = Body.Swing.Point;
			Target.TargetVelocity = Body.Swing.VelocityCmS;
			Target.TargetOrientation = Assist.Target.Rotator();
			Target.bApplyControlPointToTarget = true;
			Body.Control->SetControlTarget(Assist.Control, Target);
		}
	}

	// Down once the foot touches the floor on its way down over the target, or when the swing has run twice its
	// time. A toe that brushes the floor on the way across is not a landing. Waiting for the swing's end instead,
	// a foot that touched early with its toe (a step back) or its edge (a step to the side) was driven on into the
	// floor by the stiffened swing leg: 2900 N, both feet off the floor, the foot thrown off again.
	const bool bTouched = Progress >= FMath::Min(Over, DescentFrom) && Body.Sense.Balance.FootForceN[Body.Swing.Side] > 0.0;
	// (R4, balance.regroup_land_when_needed: a regrouping foot at the end of its swing in the air is set down once a step is needed.)
	const bool bRegroupHangs = Limits.RegroupLandWhenNeeded > 0.5 && Progress >= 1.0 && Body.bStepNeeded && !Body.StepLog.IsEmpty() && Body.StepLog.Last().bRegroup;
	if (bTouched || Body.Swing.ElapsedS >= 2.0 * DurationS || bRegroupHangs)
	{
		Body.Swing.bActive = false;
		bShiftHeld = false;
		FSandboxStepRecord& Record = Body.StepLog.Last();
		if (Record.bRegroup)
		{
			// The anchors glide to the new support from where the body is (FollowSupport), which is where the shift
			// took it: what is left of the shift would be counted twice.
			ShiftCm = FVector2D::ZeroVector;
		}
		const FSandboxSensedBody* Landed = Body.SenseBody(Body.FootBoneName[Body.Swing.Side]);
		Record.LandS = Body.ElapsedS;
		if (!Record.bRegroup && !Record.bAsked && Body.States.Now == ESandboxBodyState::Stagger)
		{
			Body.LastStaggerLandS = Body.ElapsedS;
			if (!Record.bChosen)
			{
				// R4 (balance.recoverable_after_step_cm): only a step that caught the capture point as it touched (led off by a hand that
				// let go, a body whose steps came down 20 to 50 cm from their targets stood on its allowance and went over). Caught as the
				// decisions judge it while the foot swings: against the support the step was aimed to give, not the landed sole (judged
				// against the landed sole and the stance foot's, the night's review's reading, 3 cells of the push matrix's 48 over the
				// bound for 1 and life_regroup_soon without its regrouping step: docs/testing.md, "The night's review").
				Body.StaggerNeededLandS = Body.LastDecisionMarginCm >= 0.0 ? Body.ElapsedS : -1.0;
				Body.LastNeededLandS = Body.ElapsedS;
				Body.LastNeededMarginCm = Body.LastDecisionMarginCm;
			}
		}
		Record.bTouched = bTouched;
		Record.Landed = Landed ? Landed->GetUnrealWorldTransform().GetLocation() : Body.Swing.Target;
		Record.CaptureAtTouch = Body.CaptureWithHeldPush(Body.Sense.Balance);
		Record.MarginAtTouchCm = Body.LastDecisionMarginCm;
		// L2 (balance.follow_step): after a step for balance the other foot follows; a later such step moves the follow to its own landing.
		// Not after a step that was asked for from outside (a scenario's step event, a session's): that step is the whole of what was asked.
		if (Limits.FollowStep > 0.5 && !Record.bRegroup && !Record.bAsked && Body.States.Now == ESandboxBodyState::Stagger && (Record.Cross != 0 || (Record.Pass != 0 && !Record.bChosen)))
		{
			// A step across the other foot is not followed: the legs stand crossed, and the foot that would follow has to
			// come round the one it follows. The regrouping step sees to crossed legs, by the foot whose move leaves the
			// stance under the body. (Followed, a body pushed sideways on a floor that grips took three more steps and was
			// still stepping when the run ended.) A chosen step that passed the other foot is followed: only the second of two
			// blows makes one (decision 124), and the foot it passed comes back beside it (not followed, the body stood and a
			// regrouping step brought that foot back 0.9 s later).
			Body.FollowDueS = -1.0;
			Body.LastBalanceStepSide = -1;
		}
		else if (Limits.FollowStep > 0.5 && !Record.bRegroup && !Record.bAsked && Body.States.Now == ESandboxBodyState::Stagger)
		{
			constexpr int32 MaxFollows = 2;
			// After a chosen step the follow is due at once (the quick follow is tried from the landing on); after a step
			// that was needed, balance.follow_wait_s later. (Asked for 0.02 s after the landing of a step that caught
			// 80 N*s, the follow lifted at once on a body still going back, and it took five more steps, once fell,
			// with command jumps of 540 N*m; a tenth of a second later the same follow takes one step.)
			Body.FollowDueS = Body.StaggerFollows < MaxFollows ? Body.ElapsedS + (Record.bChosen ? 0.0 : Limits.FollowWaitS) : -1.0;
			Body.FollowSide = 1 - Body.Swing.Side;
			Body.bFollowAfterChosen = Record.bChosen;
			// R4 (balance.quick_follow_after_needed): the quick follow may be tried after a needed step too (its gate alone; the
			// hold-back of the planted legs, the slow follow's shift and the width a follow is judged by stay a chosen step's).
			Body.bQuickFollowAllowed = Record.bChosen || Limits.QuickFollowAfterNeeded > 0.5;
			Body.LastBalanceStepSide = Body.Swing.Side;
			LastBalanceStepS = Body.ElapsedS;
		}
		else if (Record.bRegroup)
		{
			// The stance has been seen to: the next regrouping step, if one is needed, is the foot's whose move leaves the feet under the body.
			Body.LastBalanceStepSide = -1;
		}
		// Both feet stand where they are now, and both legs are solved as the stance leg was: the pelvis upright
		// at its height, balance.stance_follow of the way from its anchor (which glides to the new support from
		// now on) to where it is. Fully at the anchor, a leg reaching back toward a foot behind a body that is
		// ahead of its anchor is asked for too short a reach and lifts that foot. Over AnchorFollowS, so that no
		// leg's target jumps.
		// A body that is standing (a step asked for) goes straight over to the posture over its anchors.
		const int32 Other = 1 - Body.Swing.Side;
		const USandboxBodyController::EFrame Planted = Body.States.Now == ESandboxBodyState::Stagger ? USandboxBodyController::EFrame::Stance : USandboxBodyController::EFrame::Anchor;
		// Where the other foot stands now: it may have turned or slid under the body while this one swung.
		const FSandboxSensedBody* OtherFoot = Body.SenseBody(Body.FootBoneName[Other]);
		const FVector OtherAt = OtherFoot ? OtherFoot->GetUnrealWorldTransform().GetLocation() : Body.Placement[Other].Point;
		// Both points go over from where the legs were solved for to where the feet are, over AnchorFollowS as the frames
		// do. (Moved at once, a stance foot that had been carried 20 cm off its point while the body was off the floor
		// had its leg's target jump by that much, and the next step lifted that leg from there.)
		const FVector WasPoint[2] = { Body.Placement[0].GlidedPoint(), Body.Placement[1].GlidedPoint() };
		const bool bWasPlaced[2] = { Body.Placement[0].Mode != USandboxBodyController::EPlacement::None, Body.Placement[1].Mode != USandboxBodyController::EPlacement::None };
		Body.PartBodyFeet->PlaceFoot(Body.Swing.Side, USandboxBodyController::EPlacement::Planted, FVector(Record.Landed.X, Record.Landed.Y, Body.Swing.Target.Z), Planted, Limits.AnchorFollowS, nullptr, true);
		// From the height the bone touched at down to the planted one: the sole comes down onto the floor.
		// A swing that ran out of time without touching the floor has not landed where its bone hangs: it settles from where its leg
		// was solved for. (Settled from the bone, 11 cm over the point the leg was going to, the target rose that much in a tick, the
		// next step of the same foot began there, and the thigh's command jumped by 502 N*m: FR-67, the get-up held by two hands.)
		// (AQ-20's part, balance.settle_from_higher: from the higher of the two, so that a foot that touched halfway through its swing
		// does not have its leg's target dropped from the swing's height in a tick: the knee's target 29 degrees in a frame, 483 N*m.)
		const double TouchedOverCm = FMath::Max(Record.Landed.Z - Body.Swing.Target.Z, 0.0);
		Body.Placement[Body.Swing.Side].SettleCm = (Limits.SettleSmooth > 0.5 || !bTouched) ? WasPoint[Body.Swing.Side].Z - Body.Swing.Target.Z
			: Limits.SettleFromHigher > 0.5 ? FMath::Max(TouchedOverCm, WasPoint[Body.Swing.Side].Z - Body.Swing.Target.Z - Limits.SettleDropMostCm) : TouchedOverCm;
		Body.Placement[Body.Swing.Side].SettleS = Limits.StepSettleS;
		// The planned sole where the foot landed: what the decisions count as its support while it settles.
		Body.LandedSole = Body.Swing.TargetSole;
		for (FVector2D& Corner : Body.LandedSole)
		{
			Corner += FVector2D(Record.Landed.X - Body.Swing.Target.X, Record.Landed.Y - Body.Swing.Target.Y);
		}
		Body.LandedSoleSide = Body.Swing.Side;
		Body.LandedSoleUntilS = Body.ElapsedS + Limits.StepSettleS;
		Body.LandedSoleAtS = Body.ElapsedS;
		Body.bLandedSoleTouched = bTouched;
		Body.PartBodyFeet->PlaceFoot(Other, USandboxBodyController::EPlacement::Planted, FVector(OtherAt.X, OtherAt.Y, Body.PartBodyFeet->FlatFootPoint(Other).Z), Planted, Limits.AnchorFollowS, nullptr, true);
		for (int32 Each = 0; Each < 2; ++Each)
		{
			if (bWasPlaced[Each])
			{
				// The landed foot glides only across: its height is the settling's.
				USandboxBodyController::FFootPlacement& Foot = Body.Placement[Each];
				Foot.GlideFrom = Each == Body.Swing.Side ? FVector(WasPoint[Each].X, WasPoint[Each].Y, Foot.Point.Z) : WasPoint[Each];
				Foot.GlideElapsedS = 0.0;
				Foot.GlideS = Limits.AnchorFollowS;
			}
		}
		// The assist's control of the landed foot was led along the swing, with the swing's velocity: it is planted
		// where the foot is now (FollowSupport may have done so as the foot touched, before the swing's last
		// guidance in the same tick overwrote it).
		if (Landed && Landed->IsValidBodyInstance())
		{
			Body.PartBodyFeet->AnchorFeet(Body.Swing.Side);
		}
		Body.PartBodyMuscles->PushTuningToControls();
		UE_LOG(LogSandbox, Display, TEXT("Body controller: step %d landed at %.3f s, %.1f cm from its target%s"),
			Record.Number, Body.ElapsedS, FVector::Dist2D(Record.Landed, Record.Target), bTouched ? TEXT("") : TEXT(" (never touched the floor)"));
	}
}

bool FSandboxStepper::PlanStep(int32 Side, double TimeS, FSandboxStepRecord& OutPlan, TArray<FVector2D>& OutTargetSole,
	const TArray<FVector2D>* LiftSole, const FVector* LiftFrom, int32 KeepCross, const FVector2D* KeepAim, const FVector2D* LeastMove) const
{
	const int32 Other = 1 - Side;
	const FSandboxSensedBody* Foot = Body.SenseBody(Body.FootBoneName[Side]);
	const FSandboxSensedBody* Stance = Body.SenseBody(Body.FootBoneName[Other]);
	if (!Foot || !Stance || !Foot->IsValidBodyInstance() || !Stance->IsValidBodyInstance() || !Body.Sense.Balance.bValid)
	{
		return false;
	}
	const double Tolerance = Body.Tuning.Balance.SoleToleranceCm;
	TArray<FVector2D> SwingSole, StanceSole;
	if (LiftSole)
	{
		SwingSole = *LiftSole;
	}
	else
	{
		FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[Side] }, Tolerance, SwingSole);
	}
	FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[Other] }, Tolerance, StanceSole);
	if (SwingSole.Num() == 0 || StanceSole.Num() == 0)
	{
		return false;
	}
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;

	// The capture point the step has to catch, and where it will be when the foot lands.
	const FVector2D Point = Body.CaptureWithHeldPush(Body.Sense.Balance);
	const FVector2D Pivot = FSandboxBodyProbe::NearestPointOfPolygon(StanceSole, Point);
	const FVector2D Landing = CaptureAtLanding(Other, TimeS);
	FVector2D Way = (Landing - Pivot).GetSafeNormal();
	if (Way.IsNearlyZero())
	{
		Way = (Point - FVector2D(Body.Sense.Balance.CenterOfMass.X, Body.Sense.Balance.CenterOfMass.Y)).GetSafeNormal();
	}
	FVector2D Wanted = Landing + Way * Limits.StepMarginCm;

	// The sole's middle goes there; the bone moves with it.
	FVector2D SoleMiddle = FVector2D::ZeroVector;
	for (const FVector2D& Corner : SwingSole)
	{
		SoleMiddle += Corner;
	}
	SoleMiddle /= SwingSole.Num();
	if (LeastMove && !LeastMove->IsNearlyZero())
	{
		// L2, a chosen step: the capture point is inside the support and asks for little or nothing. The foot goes the
		// way of the push, on its own side of the body, by the least length or by what the capture point asks along that
		// way if it is more. (Sent to the capture point's line, it would come in under the body's middle.)
		const FVector2D Along = LeastMove->GetSafeNormal();
		Wanted = SoleMiddle + Along * FMath::Max(LeastMove->Size(), FVector2D::DotProduct(Wanted - SoleMiddle, Along));
		// And the offsets tried around that point lie along the push and across it: the capture point's own way is
		// undefined while it is inside the stance sole, and an offset kept from the lift would turn with it.
		Way = Along;
	}

	// A foot that steps to its own side of the other keeps a stance's width from it. One whose target lies past the
	// other foot's line crosses over (the owner's decision): it goes in front of the other foot, or behind it when
	// the step goes back, and lands at least balance.cross_offset_cm ahead or behind, since calves and feet collide.
	FVector SupportLocation;
	FQuat SupportRotation;
	Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
	const FVector Left3 = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
	const FVector2D Outward = FVector2D(Left3.X, Left3.Y) * (Side == 0 ? 1.0 : -1.0);
	const FVector2D Forward = CrossForward(Other);
	const FVector From = LiftFrom ? *LiftFrom : Foot->GetUnrealWorldTransform().GetLocation();
	const FVector StanceBone = Stance->GetUnrealWorldTransform().GetLocation();
	const FVector2D FromToStance = FVector2D(From.X, From.Y) - FVector2D(StanceBone.X, StanceBone.Y);
	// In front or behind: the side that needs the smaller correction, in front when the two are near alike (a push
	// straight to the side). Chosen for the step as cut to the reach: chosen before, a foot far behind the other
	// was sent 60 cm forward to land in front of it.
	const auto Choose = [&Limits](double AheadCm)
	{
		const double FrontCm = FMath::Max(Limits.CrossOffsetCm - AheadCm, 0.0);
		const double BehindCm = FMath::Max(Limits.CrossOffsetCm + AheadCm, 0.0);
		return FrontCm <= BehindCm + 0.5 * Limits.CrossOffsetCm ? 1 : -1;
	};
	// The limits on a move: the reach, the stance's width on its own side, ahead of or behind the other foot on the
	// far side. Which side of the other foot the step lands on is decided once (Cross, -1 to 1, or anything else to
	// decide it here), when the foot lifts; a step aimed anew keeps it, or its swing's path would jump from one side
	// of the other foot to the other.
	const auto Constrain = [&](FVector2D Move, int32 InCross, FSandboxStepRecord& Flags)
	{
		Flags.bWidthLimited = false;
		Flags.bReachLimited = Move.Size() > Limits.StepReachCm;
		if (Flags.bReachLimited)
		{
			Move = Move.GetSafeNormal() * Limits.StepReachCm;
		}
		double Apart = FVector2D::DotProduct(FromToStance + Move, Outward);
		const bool bKept = InCross >= -1 && InCross <= 1;
		const bool bAcross = bKept ? InCross != 0 : Apart < 0.0;
		int32 Cross = 0;
		if (!bAcross)
		{
			if (Apart < Limits.StepWidthMinCm)
			{
				Flags.bWidthLimited = true;
				Move += Outward * (Limits.StepWidthMinCm - Apart);
			}
		}
		else
		{
			// Kept on the far side it was aimed at.
			if (Apart > 0.0)
			{
				Move -= Outward * Apart;
				Apart = 0.0;
			}
			// And no further past the other foot than balance.cross_past_cm: a leg reaches across the body only so far,
			// and the step across is the first of two (the other foot, unloaded by it, steps out next). Sent to catch the
			// capture point alone, it was cut to the reach in three of four long chains of steps and landed short.
			if (-Apart > Limits.CrossPastCm)
			{
				Move += Outward * (-Apart - Limits.CrossPastCm);
				Apart = -Limits.CrossPastCm;
				Flags.bReachLimited = true;
			}
			Cross = bKept ? InCross : Choose(FVector2D::DotProduct(FromToStance + Move, Forward));
			// Ahead of (or behind) the other foot by the offset, while it is not a stance's width to the side of it.
			const double Ahead = FVector2D::DotProduct(FromToStance + Move, Forward) * Cross;
			if (-Apart < Limits.StepWidthMinCm && Ahead < Limits.CrossOffsetCm)
			{
				Move += Forward * (Cross * (Limits.CrossOffsetCm - Ahead));
				Flags.bWidthLimited = true;
			}
		}
		Flags.Cross = Cross;
		// The swing goes round the other foot when it starts on one side of it and ends on the other: over to the far
		// side on the side it lands, back from the far side on the side the foot is.
		const double FromApart = FVector2D::DotProduct(FromToStance, Outward);
		Flags.Pass = 0;
		if ((FromApart < 0.0) != bAcross)
		{
			Flags.Pass = bAcross ? Cross : Choose(FVector2D::DotProduct(FromToStance, Forward));
		}
		// Within reach whatever the corrections asked for.
		if (Move.Size() > Limits.StepReachCm)
		{
			Move = Move.GetSafeNormal() * Limits.StepReachCm;
			Flags.bReachLimited = true;
		}
		// (Not after a hit of life.straddle_below_ns or more in the last two seconds: a body struck that hard takes whatever step
		// reaches. Held to the ellipse, a body struck with 160 to 200 N*s into a wall fell in 9 runs of 20 for 4.)
		constexpr double HardHitS = 2.0;
		const bool bHardHit = Body.RecentHitS >= 0.0 && Body.ElapsedS - Body.RecentHitS <= HardHitS && Body.RecentHitNs >= Body.Tuning.Life.StraddleBelowNs;
		// Decision 370 (life.straddle_side_cm, straddle_fore_cm): and no further from the other foot than a person's legs stand
		// apart, an ellipse across the body and along it. Not for a step that begins or ends with the feet crossed: the step out
		// of a cross is the one that catches a body struck to a side (held to the ellipse, a body struck with 200 N*s into a
		// wall fell in 6 runs of 10 for 3).
		if (Body.Tuning.Life.StraddleSideCm > 0.0 && Body.Tuning.Life.StraddleForeCm > 0.0 && !bHardHit)
		{
			const FVector2D Apart2 = FromToStance + Move;
			const FVector2D AlongBody(-Outward.Y, Outward.X);
			const double Share = FMath::Sqrt(FMath::Square(FVector2D::DotProduct(Apart2, Outward) / Body.Tuning.Life.StraddleSideCm) +
				FMath::Square(FVector2D::DotProduct(Apart2, AlongBody) / Body.Tuning.Life.StraddleForeCm));
			if (Share > 1.0)
			{
				// Brought in along the line to the other foot. (Kept whole the way the body goes and brought in across it, a
				// step to a side out of a lunge came down under a body that was not caught: 10 falls in 48 runs for 0.)
				Move = Apart2 / Share - FromToStance;
				Flags.bReachLimited = true;
			}
		}
		return Move;
	};
	// How far inside the support a move would put the capture point at landing: the least over the way from where
	// it is now to where it is predicted. The prediction (running away from the stance sole's nearest point) is the
	// best the stance foot can do and can be far off in direction when the capture point is near that sole; scored
	// on the prediction alone, a capture point 5 cm ahead of both feet sent the stepping foot 8 cm back.
	const FVector2D Midway = 0.5 * (Point + Landing);
	const auto MarginOf = [&](const FVector2D& Move)
	{
		TArray<FVector2D> Points = StanceSole;
		for (const FVector2D& Corner : SwingSole)
		{
			Points.Add(Corner + Move);
		}
		TArray<FVector2D> Hull;
		FSandboxBodyProbe::ConvexHull2D(Points, Hull);
		if (Hull.Num() == 0)
		{
			return -1.0e6;
		}
		return FMath::Min3(FSandboxBodyProbe::MarginInsidePolygon(Hull, Landing), FSandboxBodyProbe::MarginInsidePolygon(Hull, Midway),
			FSandboxBodyProbe::MarginInsidePolygon(Hull, Point));
	};

	// The aimed point, and around it a few others along the capture point's way and across it: the one that leaves
	// the capture point at least balance.step_margin_goal_cm inside the new support, as near the aimed point as
	// can be. (Aimed at the point alone, a step to the side and back put the feet in a line along the way, the
	// capture point landed on the edge of their narrow hull, and the body stepped ten times before it stood.) A step
	// aimed anew keeps the offset it was given at the lift (KeepAim), so that its target does not hop between them.
	const FVector2D Across(-Way.Y, Way.X);
	FSandboxStepRecord Nominal;
	FVector2D Move = Constrain(Wanted - SoleMiddle, KeepCross, Nominal);
	const int32 Cross = Nominal.Cross;
	FVector2D BestAim = FVector2D::ZeroVector;
	if (KeepAim)
	{
		BestAim = *KeepAim;
		Move = Constrain(Wanted + Way * BestAim.X + Across * BestAim.Y - SoleMiddle, Cross, Nominal);
	}
	else if (Limits.StepMarginGoalCm > 0.0)
	{
		double BestScore = -1.0e9;
		static const double Offsets[] = { 0.0, -5.0, 5.0, -10.0, 10.0, -15.0, 15.0 };
		for (const double AlongCm : { 0.0, 5.0, 10.0, 15.0, -5.0 })
		{
			for (const double AcrossCm : Offsets)
			{
				FSandboxStepRecord Flags;
				const FVector2D Candidate = Constrain(Wanted + Way * AlongCm + Across * AcrossCm - SoleMiddle, Cross, Flags);
				// Of two offsets alike, the one toward the other foot: a rule that mirror-image pushes mirror.
				const double Inward = FVector2D::DotProduct(Across, Outward) > 0.0 ? -AcrossCm : AcrossCm;
				const double Score = FMath::Min(MarginOf(Candidate), Limits.StepMarginGoalCm) - 0.05 * (FMath::Abs(AlongCm) + FMath::Abs(AcrossCm))
					+ 0.001 * Inward;
				if (Score > BestScore + KINDA_SMALL_NUMBER)
				{
					BestScore = Score;
					BestAim = FVector2D(AlongCm, AcrossCm);
					Move = Candidate;
					Nominal = Flags;
				}
			}
		}
	}
	OutPlan.bWidthLimited = Nominal.bWidthLimited;
	OutPlan.bReachLimited = Nominal.bReachLimited;
	OutPlan.Cross = Nominal.Cross;
	OutPlan.Pass = Nominal.Pass;
	OutPlan.AimOffsetCm = BestAim;

	// Down at the height the foot's bone has standing flat on the floor the body stands on. (The height of the
	// foot's anchor was that of a foot planted on its toe, 4 cm up, and the step never reached the floor.)
	const double PlantedZ = Body.Sense.Balance.SupportHeightCm + Body.FootStandHeightCm[Side];
	OutPlan.Side = Side;
	OutPlan.Foot = Body.FootBoneName[Side];
	OutPlan.From = From;
	OutPlan.Target = FVector(From.X + Move.X, From.Y + Move.Y, PlantedZ);
	OutPlan.CapturePoint = Point;
	OutPlan.CaptureAtLanding = Landing;

	// What the step would give: the stance sole and this one at its target, and the capture point in it.
	OutTargetSole = SwingSole;
	for (FVector2D& Corner : OutTargetSole)
	{
		Corner += Move;
	}
	FVector2D Unused;
	OutPlan.PlannedMarginCm = LandingMarginCm(Side, OutTargetSole, TimeS, Unused);
	return true;
}

void FSandboxStepper::StartSwing(const FSandboxStepRecord& Plan, const TArray<FVector2D>& TargetSole, double DurationS, bool bReaim)
{
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	const int32 Side = Plan.Side;
	const int32 Other = 1 - Side;
	KeepLatest(Body.StepLog, Body.Telemetry.LogLimit);
	FSandboxStepRecord& Record = Body.StepLog.Add_GetRef(Plan);
	Record.Number = ++Body.StaggerSteps;
	Record.StartS = Body.ElapsedS;
	Body.Swing.bActive = true;
	Body.Swing.LiftCm = Body.Tuning.Balance.StepLiftCm;
	Body.Swing.Side = Side;
	Body.Swing.ElapsedS = 0.0;
	// The swing leg's placement goes from the stance's frame to the body's own over the ease, which turns the leg's targets
	// by about the pelvis's tilt. In a body tilted by 21 degrees and going down, over 0.05 s the knee's target went 22 degrees
	// in a frame while the leg's strength doubled: the suite's largest jump of a command (439 N*m, a calf, two frames into a
	// second step). With balance.step_ease_tilt_deg_per_s the ease is as long as the tilt over that rate, when that is longer.
	// (The tilt is this tick's, measured in UpdateState before the steps; -1 while the body is not judged.)
	// Never longer than the swing's first 0.8, its earliest landing: an ease still under way as the foot lands would end in
	// one frame (the landed leg's strength and the settling foot's level take over whole), the jump the rule is for.
	Body.Swing.EaseS = Limits.StepEaseS;
	const double TiltEaseS = Limits.StepEaseTiltDegPerS > 0.0 ? FMath::Min(Body.LastTiltDeg / Limits.StepEaseTiltDegPerS, 0.8 * DurationS) : 0.0;
	if (TiltEaseS > Body.Swing.EaseS)
	{
		Body.Swing.EaseS = TiltEaseS;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the step begun at %.3f s with the pelvis tilted by %.1f degrees eases in over %.3f s"),
			Body.ElapsedS, Body.LastTiltDeg, Body.Swing.EaseS);
	}
	Body.Swing.From = Record.From;
	Body.Swing.Target = Record.Target;
	// Where the leg was solved for until now. (Started from where the foot was, the target of a leg whose foot had been
	// carried 20 cm from its point while the body was off the floor jumped by that much, and the stiffened swing leg
	// snapped its calf at 31 to 48 rad/s.)
	Body.Swing.StartOffset = Body.Placement[Side].Mode != USandboxBodyController::EPlacement::None ? Body.Placement[Side].SettledPoint() - Record.From : FVector::ZeroVector;
	Body.Swing.Point = Record.From + Body.Swing.StartOffset;
	// AQ-20's part (balance.step_ease_knee_deg_per_s): and as long as the swing knee's change between the frame the leg was solved in
	// and the body's own over that rate, when that is longer. The knee's bend from the hip's distance to the foot's point, the leg
	// taken as two equal halves and held to its reach. (A body going down over a chair: 67 cm from the hip in the stance's frame, 97
	// in its own, out of the leg's reach; the knee's target straightened 44 degrees in a frame, 477 N*m.)
	if (Limits.StepEaseKneeDegPerS > 0.0 && Body.LegLengthCm[Side] > 0.0)
	{
		const USandboxBodyController::FFootPlacement& Placed = Body.Placement[Side];
		const FTransform FromFrame = Placed.bHasLastFrame ? Placed.LastFrame : Body.PartBodyFeet->FrameTransform(USandboxBodyController::EFrame::Stance, Side);
		const double LengthCm = Body.LegLengthCm[Side];
		const double ReachCm = Limits.LegExtensionMax * LengthCm;
		const auto KneeBendDeg = [&](const FTransform& Frame)
		{
			const double DistanceCm = FMath::Min(FVector::Dist(Frame.TransformPosition(Body.HipReferenceCs[Side]), Body.Swing.Point), ReachCm);
			return 180.0 - FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(1.0 - 2.0 * FMath::Square(DistanceCm / LengthCm), -1.0, 1.0)));
		};
		const double KneeChangeDeg = FMath::Abs(KneeBendDeg(FromFrame) - KneeBendDeg(Body.Mesh->GetComponentTransform()));
		const double KneeEaseS = FMath::Min(KneeChangeDeg / Limits.StepEaseKneeDegPerS, 0.8 * DurationS);
		if (KneeEaseS > Body.Swing.EaseS)
		{
			Body.Swing.EaseS = KneeEaseS;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the step begun at %.3f s with its knee %.1f degrees apart in the two frames eases in over %.3f s"),
				Body.ElapsedS, KneeChangeDeg, Body.Swing.EaseS);
		}
	}
	Body.Swing.VelocityCmS = FVector::ZeroVector;
	Body.Swing.Across = 0.0;
	Body.Swing.Descent = 0.0;
	Body.Swing.DurationS = DurationS;
	Body.Swing.TargetSole = TargetSole;
	// The sole at the lift, which the aim moves: the target sole less the plan's move.
	const FVector2D Move(Record.Target.X - Record.From.X, Record.Target.Y - Record.From.Y);
	Body.Swing.LiftSole = TargetSole;
	for (FVector2D& Corner : Body.Swing.LiftSole)
	{
		Corner -= Move;
	}
	Body.Swing.bReaim = bReaim;
	Body.Swing.LeastMove = FVector2D::ZeroVector;
	Body.Swing.Cross = Record.Cross;
	Body.Swing.Pass = Record.Pass;
	if (Body.Swing.Pass != 0)
	{
		// The swing passes the other foot's bone this far ahead of it (or behind).
		const FVector StanceAt = Body.Mesh->GetBodyInstance(Body.FootBoneName[Other])->GetUnrealWorldTransform().GetLocation();
		Body.Swing.PassPoint = FVector2D(StanceAt.X, StanceAt.Y) + CrossForward(Other) * (Body.Swing.Pass * Limits.CrossOffsetCm);
	}
	Body.PartBodyFeet->PlaceFoot(Side, USandboxBodyController::EPlacement::Swing, Body.Swing.Point, USandboxBodyController::EFrame::Actual, Body.Swing.EaseS, nullptr, Limits.LiftSmooth > 0.5);
	// The other leg carries the body while the foot is in the air.
	const FVector StancePoint = Body.Placement[Other].Mode != USandboxBodyController::EPlacement::None ? Body.Placement[Other].Point : Body.PartBodyFeet->FlatFootPoint(Other);
	Body.PartBodyFeet->PlaceFoot(Other, USandboxBodyController::EPlacement::Planted, StancePoint, USandboxBodyController::EFrame::Stance, Limits.StepEaseS);
	Body.PartBodyMuscles->PushTuningToControls();
	UE_LOG(LogSandbox, Display, TEXT("Body controller: step %d with %s at %.3f s, %.1f cm toward (%.1f, %.1f)%s%s"),
		Record.Number, *Record.Foot.ToString(), Body.ElapsedS, (Record.Target - Record.From).Size2D(), Record.Target.X, Record.Target.Y,
		Record.bReachLimited ? TEXT(", cut to the reach") : TEXT(""),
		Record.Pass > 0 ? TEXT(", round the other foot in front") : Record.Pass < 0 ? TEXT(", round the other foot behind")
			: Record.Cross != 0 ? TEXT(", on the far side") : Record.bWidthLimited ? TEXT(", kept to its side") : TEXT(""));
}

int32 FSandboxStepper::ChosenPlace(FName Bone, const FVector& PointCm, const FVector& HitNs) const
{
	static const FName PelvisName(TEXT("pelvis"));
	static const FName NeckName(TEXT("neck_01"));
	const ESandboxMuscleGroup Group = Body.GroupOf(Bone);
	if (Group == ESandboxMuscleGroup::Neck)
	{
		// The head, from the front: a blow that pushes it back along the trunk's own forward.
		return IsHeadFromFront(HitNs, Body.TrunkForward()) ? 2 : 0;
	}
	if (Bone != PelvisName && Group != ESandboxMuscleGroup::Spine)
	{
		return 0;
	}
	const FSandboxSensedBody* Pelvis = Body.SenseBody(PelvisName);
	const FSandboxSensedBody* Neck = Body.SenseBody(NeckName);
	if (!Pelvis || !Neck || !Pelvis->IsValidBodyInstance() || !Neck->IsValidBodyInstance())
	{
		return 0;
	}
	// How far up the trunk, as IsIntoBelly measures it: the chest and the upper back, from any side, not the belly, the
	// small of the back or the pelvis.
	return IsUpperTrunk(PointCm, Pelvis->GetUnrealWorldTransform().GetLocation(), Neck->GetUnrealWorldTransform().GetLocation(), Body.Tuning.Balance.ChosenStepAbove) ? 1 : 0;
}

FVector2D FSandboxStepper::CrossForward(int32 StanceSide) const
{
	// The foot's own turn, not the support's: after steps across, the two feet can point apart, and the calves to be
	// passed stand along the stance foot.
	const USandboxBodyController::FAssist* FootAssist = Body.Assists.FindByPredicate([StanceSide](const USandboxBodyController::FAssist& Assist) { return Assist.Slot == USandboxBodyController::EAssistSlot::Feet && Assist.Side == StanceSide; });
	const FSandboxSensedBody* Foot = Body.SenseBody(Body.FootBoneName[StanceSide]);
	FQuat Yaw = FQuat::Identity;
	if (FootAssist && Foot && Foot->IsValidBodyInstance())
	{
		FQuat Tilt;
		(Foot->GetUnrealWorldTransform().GetRotation() * FootAssist->StartRotation.Inverse()).ToSwingTwist(FVector::UpVector, Tilt, Yaw);
	}
	// The character faces +y at Start.
	const FVector Forward3 = Yaw.RotateVector(FVector(0.0, 1.0, 0.0));
	return FVector2D(Forward3.X, Forward3.Y).GetSafeNormal();
}

FVector2D FSandboxStepper::CaptureAtLanding(int32 StanceSide, double TimeS) const
{
	// Moved by a held push as the decision moves it; it runs away from the stance sole (the centre of pressure as
	// far toward it as the foot reaches) by e^(omega t).
	const FVector2D Point = Body.CaptureWithHeldPush(Body.Sense.Balance);
	TArray<FVector2D> StanceSole;
	FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[StanceSide] }, Body.Tuning.Balance.SoleToleranceCm, StanceSole);
	if (StanceSole.Num() == 0 || !Body.Sense.Balance.bValid)
	{
		return Point;
	}
	const FVector2D Pivot = FSandboxBodyProbe::NearestPointOfPolygon(StanceSole, Point);
	const double HeightCm = FMath::Max(Body.Sense.Balance.CenterOfMass.Z - Body.Sense.Balance.SupportHeightCm, 1.0);
	const double Growth = FMath::Exp(FMath::Sqrt(Body.GravityCmS2 / HeightCm) * TimeS);
	return Pivot + (Point - Pivot) * Growth;
}

double FSandboxStepper::LandingMarginCm(int32 Side, const TArray<FVector2D>& TargetSole, double TimeS, FVector2D& OutLanding) const
{
	const int32 Other = 1 - Side;
	TArray<FVector2D> Points;
	FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[Other] }, Body.Tuning.Balance.SoleToleranceCm, Points);
	Points.Append(TargetSole);
	TArray<FVector2D> Planned;
	FSandboxBodyProbe::ConvexHull2D(Points, Planned);
	OutLanding = CaptureAtLanding(Other, TimeS);
	return Planned.Num() > 0 ? FSandboxBodyProbe::MarginInsidePolygon(Planned, OutLanding) : 0.0;
}

void FSandboxStepper::PlannedSupport(TArray<FVector2D>& OutPolygon) const
{
	OutPolygon.Reset();
	if (!Body.Swing.bActive)
	{
		return;
	}
	TArray<FVector2D> Points;
	FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[1 - Body.Swing.Side] }, Body.Tuning.Balance.SoleToleranceCm, Points);
	Points.Append(Body.Swing.TargetSole);
	FSandboxBodyProbe::ConvexHull2D(Points, OutPolygon);
}

void FSandboxStepper::TickShift(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateShift);
	ShiftGoalCm = FVector2D::ZeroVector;
	// The centre of mass's lead of a weight shift lasts while a step is pending or swings, and is let go with the shift.
	if (!Pending.bActive && !Body.Swing.bActive)
	{
		Body.ShiftComCm = FVector2D::ZeroVector;
	}
	if (Pending.bActive)
	{
		// From the middle of the two soles toward the middle of the stance sole: sideways when the feet stand side
		// by side, forward or back too when one stands ahead of the other.
		TArray<FVector2D> Soles[2];
		for (int32 Each = 0; Each < 2; ++Each)
		{
			FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[Each] }, Body.Tuning.Balance.SoleToleranceCm, Soles[Each]);
		}
		if (Soles[0].Num() > 0 && Soles[1].Num() > 0)
		{
			const auto Middle = [](const TArray<FVector2D>& Sole)
			{
				FVector2D Sum = FVector2D::ZeroVector;
				for (const FVector2D& Corner : Sole)
				{
					Sum += Corner;
				}
				return Sum / Sole.Num();
			};
			const int32 Stance = 1 - Pending.Plan.Side;
			ShiftGoalCm = (Middle(Soles[Stance]) - Middle(Soles[Pending.Plan.Side])) * (0.5 * Body.Tuning.Balance.StepShiftShare);
			// R4 (balance.shift_com_gain): led on by what the centre of mass still lacks of the stance sole's middle (not for a regrouping step,
			// which has its own lead below).
			if (Body.Tuning.Balance.ShiftComGain > 0.0 && !Pending.Plan.bRegroup && Body.Sense.Balance.bValid)
			{
				const FVector2D Lacks = Middle(Soles[Stance]) - FVector2D(Body.Sense.Balance.CenterOfMass.X, Body.Sense.Balance.CenterOfMass.Y);
				Body.ShiftComCm += Lacks * (Body.Tuning.Balance.ShiftComGain * DeltaTime);
				if (Body.ShiftComCm.Size() > Body.Tuning.Balance.ShiftComMaxCm)
				{
					Body.ShiftComCm = Body.ShiftComCm.GetSafeNormal() * Body.Tuning.Balance.ShiftComMaxCm;
				}
				ShiftGoalCm += Body.ShiftComCm;
			}
			if (Pending.Plan.bRegroup && Pending.TargetSole.Num() > 0)
			{
				// A regrouping step starts from wherever the recovery steps left the feet (a lunge of 50 cm), and ends
				// with the feet side by side. The body goes to the stance foot, short of its middle on the side the other
				// foot will come down on (balance.regroup_inside_share of the way to that foot's place): on one leg it
				// then leans toward the foot that is coming, as in a walking step, not away from it. The goal is moved
				// further for as long as the capture point is not there (RegroupLead).
				// The whole sole of the stance foot, also the part a raised heel has lifted off the floor.
				TArray<FVector2D> WholeSole;
				FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[Stance] }, WholeSoleToleranceCm, WholeSole);
				const FVector2D StanceMiddle = WholeSole.Num() > 0 ? Middle(WholeSole) : Middle(Soles[Stance]);
				const FVector2D Between = (StanceMiddle + Middle(Soles[Pending.Plan.Side])) * 0.5;
				// R4 (balance.regroup_inside_after_step): further toward the coming foot soon after a needed step of this stand has landed
				// (within life.regroup_soon_within_s, the regrouping step that ends the recovery), and as life.regroup_soon is, not in a
				// stance just risen into nor under a clip's lead (the night's review).
				const bool bAfterStep = Body.Tuning.Balance.RegroupInsideAfterStep > 0.0 && !Body.bRisenStance && !Body.ClipLead.bActive && Body.LastNeededLandS >= 0.0 &&
					Body.ElapsedS - Body.LastNeededLandS <= Body.Tuning.Life.RegroupSoonWithinS &&
					(Body.Tuning.Balance.RegroupInsideMarginCm <= 0.0 || Body.LastNeededMarginCm < Body.Tuning.Balance.RegroupInsideMarginCm);
				// (A step whose capture point was still outside as it touched counts as narrow too: the body is no further from its edge.)
				const double InsideShare = bAfterStep ? Body.Tuning.Balance.RegroupInsideAfterStep : Body.Tuning.Balance.RegroupInsideShare;
				Body.RegroupPoint = FMath::Lerp(StanceMiddle, Middle(Pending.TargetSole), InsideShare);
				Body.RegroupBaseCm = Body.RegroupPoint - Between;
				ShiftGoalCm = Body.RegroupBaseCm + Body.Regroup->Lead(DeltaTime);
			}
		}
	}
	else if (Body.Swing.bActive && bShiftHeld && Body.StepLog.Num() > 0 && Body.StepLog.Last().bRegroup)
	{
		// A regrouping step ends with the feet side by side under the body: the body is held where the shift took it
		// while the foot swings, the same way. (Let go along the step like any other shift, the goal went back toward
		// the place the foot had left.)
		ShiftGoalCm = Body.RegroupBaseCm + Body.Regroup->Lead(DeltaTime);
	}
	else if (Body.Swing.bActive && bShiftHeld)
	{
		// The weight stays on the stance foot while the other swings, and what of the shift lies along the step
		// goes over to the new foot as it comes down. (Let go along the step from the start, the body went with it,
		// and a prediction of where over 0.4 s of swing, grown by e^(omega t) = 3.7, put it 10 to 15 cm past the
		// new feet. Held whole, a step to the side landed 51 cm from the stance foot with the pelvis still over
		// it: the new leg could not reach its foot and pushed the body away.) A step forward or back from feet
		// side by side has no shift along it.
		const FVector2D Along = FVector2D(Body.Swing.Target.X - Body.Swing.From.X, Body.Swing.Target.Y - Body.Swing.From.Y).GetSafeNormal();
		const FVector2D AlongCm = Along * FVector2D::DotProduct(ShiftAtLiftCm, Along);
		ShiftGoalCm = ShiftAtLiftCm - AlongCm * Body.Swing.Descent;
	}
	// R4 (balance.asked_step_carry): an asked step carries the body with it as the foot travels.
	if (Body.Swing.bActive && Body.Tuning.Balance.AskedStepCarry > 0.0 && Body.StepLog.Num() > 0 && Body.StepLog.Last().bAsked && !Body.StepLog.Last().bChosen &&
		!Body.StepLog.Last().bRegroup)
	{
		ShiftGoalCm += FVector2D(Body.Swing.Target.X - Body.Swing.From.X, Body.Swing.Target.Y - Body.Swing.From.Y) * (Body.Tuning.Balance.AskedStepCarry * Body.Swing.Across);
	}
	if (Body.Swing.bActive && Body.Tuning.Balance.ChosenStepCarry > 0.0 && Body.StepLog.Num() > 0 && Body.StepLog.Last().bChosen)
	{
		// L2: a chosen step carries the body with it. The pelvis's goal goes the way of the step, by
		// balance.chosen_step_carry of its length, as the foot travels: the stance leg pushes the body after the foot,
		// as a person pushed in the back goes with the push. (Left where it stood, the body was braked by its legs, the
		// foot came down ahead of it, and the other foot could follow only after a weight shift of half a second: "it
		// just takes a step", the owner, where a pushed person catches the balance with the feet.)
		ShiftGoalCm += FVector2D(Body.Swing.Target.X - Body.Swing.From.X, Body.Swing.Target.Y - Body.Swing.From.Y) * (Body.Tuning.Balance.ChosenStepCarry * Body.Swing.Across);
	}
	// Out of the shift as the anchors glide to the new support (balance.anchor_follow_s): let go sooner, the
	// pelvis's goal went back toward the old support first and the legs threw the body sideways.
	const double LagS = ShiftGoalCm.IsZero() ? Body.Tuning.Balance.AnchorFollowS : Body.Tuning.Balance.StepShiftS;
	const double Follow = LagS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / LagS) : 1.0;
	ShiftCm += (ShiftGoalCm - ShiftCm) * Follow;
	if (ShiftGoalCm.IsZero() && ShiftCm.Size() < 1.0e-4)
	{
		ShiftCm = FVector2D::ZeroVector;
	}
}

void FSandboxStepper::JudgeStepNeed(FStepNeed& Need)
{
	// Where the capture point will be when a step started now has landed: it runs away from the support's edge by e^(omega t). While a
	// step is under way, the margin is to the support the step will give, and the capture point runs away only for the rest of the swing.
	const double HeightCm = FMath::Max(Need.HeightCm, 1.0);
	const double StepLeftS = Need.bSwinging ? FMath::Max(Need.SwingLeftS, 0.0) : Need.StepTimeS;
	const double Growth = FMath::Exp(FMath::Sqrt(Need.GravityCmS2 / HeightCm) * StepLeftS);
	Need.AtLandingCm = -Need.MarginCm * Growth;
	// A step being needed has to last a moment. Balance beyond a step's reach is lost at once.
	Need.StepNeededS = Need.MarginCm < -Need.RecoverableCm ? Need.StepNeededS + Need.DeltaTime : 0.0;
	Need.LostS = Need.AtLandingCm > Need.StepReachCm ? Need.LostS + Need.DeltaTime : 0.0;
	Need.bStepNeeded = Need.StepNeededS >= Need.DecisionS - KINDA_SMALL_NUMBER || (Need.bCanStep && Need.LostS > 0.0);
}
