#include "SandboxBodyStateFlow.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyFeet.h"
#include "SandboxBodyController.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxStir.h"
#include "Behaviours/SandboxRegroup.h"
#include "Behaviours/SandboxStepper.h"
#include "Behaviours/SandboxCarryAim.h"
#include "Behaviours/SandboxGetUp.h"
#include "Behaviours/SandboxTablePalms.h"
#include "Behaviours/SandboxFall.h"
#include "Behaviours/SandboxCover.h"
#include "Behaviours/SandboxStayDown.h"
#include "Behaviours/SandboxFear.h"
#include "Behaviours/SandboxOffer.h"
#include "Behaviours/SandboxKnockdownFace.h"
#include "SandboxBodyShared.h"
#include "Behaviours/SandboxHurtTrunk.h"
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

using SandboxBodyShared::IsPlank;

void FSandboxBodyStateFlow::UpdateState(float DeltaTime)
{
	SANDBOX_SCOPE(UpdateState);
	Body.PartBodySupport->MeasureFallSign(DeltaTime);
	// A body whose pose is asked for from outside (SetClipPose) does not judge its balance, by the capture point or
	// by its posture: it cannot step for it, the pose may be one of lying down, and whoever asks for it holds the body.
	// (Carried through a get-up by its pelvis, it took itself for fallen as the pelvis was laid down, and hung limp.)
	// Audit 10 (life.lead_fall): but a standing body that a clip leads and whose pelvis has sunk under where the clip has it, by the
	// standing body's own limit, is going down, and the lead is dropped for it: the body then judges itself in this tick and falls by
	// its own rule. (A walker struck with 200 N*s lay on the floor for 2 s in the state Standing, its lead finishing the clip's stop
	// with none of its share, and fell by name only when the clip ended: no catch, no fall's pose, and the feet planted under a body
	// that lay. Held to the clip's pelvis, not the standing one: a stumble's clip takes the pelvis down itself.)
	if (Body.Tuning.Life.LeadFall > 0.5 && Body.IsUpright() && Body.IsClipLed())
	{
		const FSandboxClipPose* LedClip = Body.FindClip(Body.ClipLead.Path);
		const USandboxBodyController::FAssist* LedPelvis = Body.FindPelvisAssist();
		const FSandboxSensedBody* LedBody = LedPelvis ? Body.SenseBody(LedPelvis->Bone) : nullptr;
		FTransform ClipPelvis;
		if (LedClip && LedBody && LedBody->IsValidBodyInstance() && LedClip->ReachedBodyAt(LedPelvis->Bone, Body.ClipHold.TimeS, ClipPelvis))
		{
			const double LedDropCm = Body.ClipLead.Frame.TransformPositionNoScale(ClipPelvis.GetLocation() * Body.ClipLead.Scale).Z - LedBody->GetUnrealWorldTransform().GetLocation().Z;
			if (LedDropCm > Body.Tuning.Thresholds.FallPelvisDropCm)
			{
				Body.PartBodyClips->DropClipLead(FString::Printf(TEXT("the pelvis %.1f cm below where the clip has it"), LedDropCm));
			}
		}
	}
	const bool bJudged = Body.IsUpright() && !Body.IsPosedFromOutside();
	if (bJudged)
	{
		// The capture point decides. Inside the support, or outside by no more than the ankles and the hips
		// can bring back, the body stands. Further out it needs a step, and staggers. Beyond a step's reach
		// balance is lost. A step being needed holds only after decision_s, so that a foot that loses its load
		// for one frame decides nothing.
		const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
		Body.LastDecisionMarginCm = Body.PartBodySupport->DecisionMarginCm();
		// Where the capture point will be when a step started now has landed: it runs away from the support's
		// edge by e^(omega t) (linear inverted pendulum).
		// While a step is under way, the margin is to the support the step will give, and the capture point runs
		// away only for the rest of the swing.
		// A step being needed has to last a moment. Balance beyond a step's reach is lost at once: the capture
		// point is the whole body's momentum, which a blow gives it in one step, and waiting would only let
		// the assist take back what the body could not.
		// Beyond one step's reach the body does not wait either, and it does not give up: it steps as far as it can,
		// and again, and falls when its posture gives way (below), as a person does. (Deciding here that balance was
		// lost, it let go at once and went over like a plank, without having moved a foot.)
		// AQ-14: the arithmetic is FSandboxStepper::JudgeStepNeed's.
		const bool bCanStep = Body.PlacedFeet.Num() == 0;
		FSandboxStepper::FStepNeed Need;
		Need.MarginCm = Body.LastDecisionMarginCm;
		Need.HeightCm = Body.Sense.Balance.CenterOfMass.Z - Body.Sense.Balance.SupportHeightCm;
		Need.GravityCmS2 = Body.GravityCmS2;
		Need.bSwinging = Body.Swing.bActive;
		Need.SwingLeftS = Body.Swing.DurationS - Body.Swing.ElapsedS;
		Need.StepTimeS = Limits.StepTimeS;
		Need.RecoverableCm = Limits.RecoverableCm;
		// R4 (balance.recoverable_after_step_cm): once a needed step of this stagger has come down, the long support between the
		// feet is given the allowance of a body that has caught itself. Not for a body a hand holds or something keeps pushing:
		// that one has to go on stepping after the pull (led back by a hand at the upper arm, it stood on and went over).
		// (AQ-20's part, balance.recoverable_after_step_both_feet: only while both feet carry the body; with one in the air there is no
		// long support. A body pushed from the side at 80 N*s stood 0.4 s on one foot with the other hanging and the capture point 1 to
		// 8 cm outside the stance foot, under the allowance, and then stepped across with the hanging foot.)
		if (Limits.RecoverableAfterStepCm > 0.0 && Body.States.Now == ESandboxBodyState::Stagger && Body.StaggerNeededLandS >= 0.0 && !Body.IsPushedOrHeld() &&
			(Limits.RecoverableAfterStepBothFeet <= 0.5 || (Body.Sense.Balance.FootForceN[0] > 0.0 && Body.Sense.Balance.FootForceN[1] > 0.0)))
		{
			Need.RecoverableCm = FMath::Max(Limits.RecoverableCm, Limits.RecoverableAfterStepCm);
		}
		Need.StepReachCm = Limits.StepReachCm;
		Need.DecisionS = Limits.DecisionS;
		Need.bCanStep = bCanStep;
		Need.DeltaTime = DeltaTime;
		Need.StepNeededS = Body.StepNeededS;
		Need.LostS = Body.LostS;
		FSandboxStepper::JudgeStepNeed(Need);
		const double AtLandingCm = Need.AtLandingCm;
		Body.StepNeededS = Need.StepNeededS;
		Body.LostS = Need.LostS;
		Body.bStepNeeded = Need.bStepNeeded;
		// A staggering body that has come to rest off its support needs a step too. The allowance above
		// (balance.recoverable_cm, measured to the whole soles) is for a body in motion, which the ankles and the hips
		// bring back; at rest the capture point is the centre of mass, nothing brings it back, and a body whose centre
		// of mass is not over what touches the floor is kept up by the stagger's upright hold on the pelvis alone. Such
		// a body did not step (2.4 cm outside its whole soles, under the allowance) and did not stand (6 cm outside the
		// edges of the soles it stood on, so never "over its support"): after two steps across it stayed on crossed
		// legs, one foot before the other, in Stagger for good. In a recovery that goes well this lasts 0.09 s at most.
		const bool bRestsOff = Body.States.Now == ESandboxBodyState::Stagger && bCanStep && !Body.IsStepUnderWay() && Body.Sense.Balance.bValid && Body.Sense.Balance.IsSupported() &&
			Body.Sense.Balance.FootForceN[0] > 0.0 && Body.Sense.Balance.FootForceN[1] > 0.0 &&
			Body.Sense.Balance.Velocity.Size2D() <= Limits.RecoverSpeedMps * 100.0 &&
			Body.Sense.Balance.CenterOfMassMarginCm <= 0.0 && Body.Sense.Balance.CaptureMarginCm <= 0.0;
		const double RestedOffS = RestOffSupportS;
		RestOffSupportS = bRestsOff ? RestOffSupportS + DeltaTime : 0.0;
		if (Limits.RestStepS > 0.0 && RestOffSupportS >= Limits.RestStepS - KINDA_SMALL_NUMBER)
		{
			Body.bStepNeeded = true;
			if (RestedOffS < Limits.RestStepS - KINDA_SMALL_NUMBER)
			{
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: at rest for %.2f s with the centre of mass %.1f cm outside the support (capture point %.1f cm %s the whole soles): a step is needed, at %.3f s"),
					RestOffSupportS, -Body.Sense.Balance.CenterOfMassMarginCm, FMath::Abs(Body.LastDecisionMarginCm), Body.LastDecisionMarginCm >= 0.0 ? TEXT("inside") : TEXT("outside"), Body.ElapsedS);
			}
		}
		// AQ-10: the decision is the machine's (FSandboxBodyStateMachine::JudgeCapture), on what this tick measured.
		const FSandboxBodyStateMachine::ECapture Capture = FSandboxBodyStateMachine::JudgeCapture(Body.LostS > 0.0, bCanStep, Body.bStepNeeded,
			Body.States.Now == ESandboxBodyState::Stagger, Body.InMechanics());
		if (Capture == FSandboxBodyStateMachine::ECapture::Falls)
		{
			Body.bStepNeeded = false;
			EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("capture point %.1f cm outside the support, %.0f cm by the time a step lands: beyond a step"),
				-Body.LastDecisionMarginCm, AtLandingCm));
		}
		else if (Capture == FSandboxBodyStateMachine::ECapture::Staggers)
		{
			// A body whose legs are placed from outside (a scenario's foot_target) cannot step: a step it needs is held
			// by the assist and reported, as before the stagger existed. (Staggering, it lost the assist's pull and fell
			// over the foot it had been told to hold up.)
			Body.RecoveredS = 0.0;
			Body.StaggerSteps = 0;
			Body.RegroupLeft = FMath::RoundToInt32(Limits.RegroupMaxSteps);
			EnterState(ESandboxBodyState::Stagger, FString::Printf(TEXT("capture point %.1f cm outside the support: a step is needed"), -Body.LastDecisionMarginCm));
		}
		else if (Body.StepChosen.bPending)
		{
			// L2 (balance.chosen_step): a blow into the upper trunk chose a step while none was needed. The body staggers for
			// it as for a needed one (the assist lets go, the legs brake) and FSandboxStepper::Update starts it; after a reflex's delay
			// when there is one (N4). One that cannot begin within half a second of the blow is dropped.
			constexpr double KeepS = 0.5;
			// It waits balance.chosen_step_wait_s, the time the decision on a needed step takes: a blow that calls for a step
			// by the capture point is answered as it always was, in the same tick. (Begun at once, the stagger started a
			// tick earlier, and two pushes of 200 N*s into the chest were run off with 9 and 13 steps where the body had fallen.)
			// Decision 124 (balance.chosen_step_again): a blow that chooses a step while the body still staggers from a chosen
			// step, with no foot in the air, is answered by a step of its own, and the follow that waited is given up: both
			// blows are seen, the second carrying the body a step further. (Dropped, the second of two blows of 30 N*s 0.4 s
			// apart came on a body that had just stepped, and nothing of it showed: "the second push is not even seen".)
			const bool bAgain = Limits.ChosenStepAgain > 0.5 && Body.States.Now == ESandboxBodyState::Stagger && !Body.StepChosen.bBegun && bCanStep && !Body.bStepNeeded &&
				!Body.Swing.bActive && Body.StepLog.Num() > 0 && (Body.StepLog.Last().bChosen || Body.StepChosen.bLed) && Body.StepLog.Last().LandS >= 0.0;
			if (bAgain)
			{
				Body.StepChosen.bBegun = true;
				Body.StepChosen.bAgain = true;
				Body.FollowDueS = -1.0;
				if (Body.Stepper->Pending.bActive && Body.Stepper->Pending.Plan.bRegroup)
				{
					Body.Stepper->Pending.bActive = false;
				}
				Body.Stepper->bShiftHeld = false;
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: %s %.1f %s while staggering from a chosen step chooses another, at %.3f s"),
					Body.StepChosen.bLed ? TEXT("a pull of") : TEXT("a blow of"), Body.StepChosen.Ns, Body.StepChosen.bLed ? TEXT("N") : TEXT("N*s"), Body.ElapsedS);
			}
			else if (!bCanStep || Body.bStepNeeded || (Body.States.Now == ESandboxBodyState::Stagger && !Body.StepChosen.bBegun) ||
				Body.ElapsedS - Body.StepChosen.AskedS > KeepS + FMath::Max(Body.Tuning.Reactions.ReflexDelayS, 0.0))
			{
				// A body that staggers already steps as its balance asks. (One that staggers for this very step keeps it
				// until FSandboxStepper::Update can start it, or until its time is up.)
				Body.StepChosen.bPending = false;
			}
			else if (!Body.StepChosen.bBegun && !Body.InMechanics() && Body.ElapsedS - Body.StepChosen.AskedS >= Limits.ChosenStepWaitS - KINDA_SMALL_NUMBER)
			{
				Body.RecoveredS = 0.0;
				Body.StaggerSteps = 0;
				Body.RegroupLeft = FMath::RoundToInt32(Limits.RegroupMaxSteps);
				Body.StepChosen.bBegun = true;
				EnterState(ESandboxBodyState::Stagger, Body.StepChosen.bLed ? FString::Printf(TEXT("led by a pull of %.0f N: a step is chosen"), Body.StepChosen.Ns) :
					FString::Printf(TEXT("a blow of %.1f N*s into the upper trunk: a step is chosen"), Body.StepChosen.Ns));
			}
		}
	}
	else
	{
		Body.bStepNeeded = false;
		Body.StepNeededS = 0.0;
		Body.LostS = 0.0;
		RestOffSupportS = 0.0;
		Body.StepChosen.bPending = false;
	}

	Body.LastTiltDeg = -1.0;
	if (bJudged && Body.IsUpright())
	{
		// Whatever the capture point says, the posture itself can give way: the legs fold (the pelvis sinks) or
		// the body bends over too far to stand.
		const USandboxBodyController::FAssist* Pelvis = Body.FindPelvisAssist();
		const FSandboxSensedBody* SensedBody = Pelvis ? Body.SenseBody(Pelvis->Bone) : nullptr;
		if (SensedBody && SensedBody->IsValidBodyInstance())
		{
			const FTransform Now = SensedBody->GetUnrealWorldTransform();
			// Below the height the legs' posture holds it at: in a wide stance after a step that is lower than
			// standing by LowerCm, on purpose (a lunge of 50 cm held the pelvis 20 cm down and was taken for a fall).
			const double DropCm = Pelvis->Target.GetLocation().Z - Body.LowerCm - Now.GetLocation().Z;
			// How far the direction that pointed up when standing has turned away from up.
			const FVector Up = Now.GetRotation().RotateVector(Pelvis->Target.GetRotation().UnrotateVector(FVector::UpVector));
			const double TiltDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up.Z, -1.0, 1.0)));
			Body.LastTiltDeg = TiltDeg;
			Body.LastDropCm = DropCm;

			const FSandboxThresholdTuning& Limits = Body.Tuning.Thresholds;
			// R4, decision 11 (thresholds.fall_tilt_by_pose): judged against the pose asked of the muscles, a body asked to double over may
			// tilt by that share of the trunk's forward bend the pose asks for now, beyond the stance's limit.
			double AllowedTiltDeg = Limits.FallTiltDeg;
			// Only a tilt along the trunk's own front-back line, within 60 degrees of it, not across it (a doubled-over body shoved sideways
			// gets no more than the stance's). The doubling itself tips the pelvis back as the blow pushes the body back: the belly punches
			// and the kick leaned 173 to 174 degrees from the trunk's forward as they crossed 35 degrees (the fifth window, logged), so a
			// forward-only test took the allowance from the very bodies it is for. (Judged by where the chest is over the pelvis, the test
			// was always true: a body that tilts as a whole has its chest the way it leans; the independent reading of the fifth window.)
			const FVector Ahead = Body.TrunkForward();
			const FVector2D Lean(Up.X, Up.Y);
			const FVector2D Front(Ahead.X, Ahead.Y);
			const bool bBendsForward = !Lean.IsNearlyZero() && !Front.IsNearlyZero() && FMath::Abs(FVector2D::DotProduct(Lean.GetSafeNormal(), Front.GetSafeNormal())) > 0.5;
			if (Limits.FallTiltByPose > 0.0 && Body.DoubledWeight > 0.0 && bBendsForward)
			{
				double TrunkBendDeg = 0.0;
				for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
				{
					if (FCString::Strncmp(SandboxPoseJoints[Joint], TEXT("spine_"), 6) == 0)
					{
						TrunkBendDeg += FMath::Max(-Body.Tuning.Poses.DoubleOver.Joints[Joint].Swing1Deg, 0.0);
					}
				}
				AllowedTiltDeg += Limits.FallTiltByPose * FMath::SmoothStep(0.0, 1.0, Body.DoubledWeight) * TrunkBendDeg;
			}
			const FSandboxBodyStateMachine::EPosture Posture = FSandboxBodyStateMachine::JudgePosture(DropCm, Limits.FallPelvisDropCm, TiltDeg, AllowedTiltDeg);
			if (Posture == FSandboxBodyStateMachine::EPosture::Sinks)
			{
				EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("pelvis %.1f cm below its standing height"), DropCm));
			}
			else if (Posture == FSandboxBodyStateMachine::EPosture::Tilts)
			{
				EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("pelvis tilted by %.1f degrees (%.1f allowed)"), TiltDeg, AllowedTiltDeg));
			}
		}
	}

	if (Body.States.Now == ESandboxBodyState::Flinch)
	{
		if (FSandboxBodyStateMachine::FlinchRecovered(Body.ElapsedS, Body.States.EnteredS, Body.FlinchStartedS, Body.Tuning.Reactions.FlinchRecoveryS))
		{
			Body.bFlinchWeakeningOver = true;
			EnterState(ESandboxBodyState::Standing, TEXT("recovered from the hit"));
		}
		else
		{
			// The hit muscles regain strength every tick.
			Body.PartBodyMuscles->PushTuningToControls();
		}
	}
	else if (Body.States.Now == ESandboxBodyState::Stagger)
	{
		// A flinch that turned into a stagger goes on weakening the hit muscles, by its own clock, until they are
		// back to full strength (the last push of them is at full strength).
		if (!Body.bFlinchWeakeningOver)
		{
			Body.PartBodyMuscles->PushTuningToControls();
			Body.bFlinchWeakeningOver = Body.ElapsedS - Body.FlinchStartedS >= Body.Tuning.Reactions.FlinchRecoveryS;
		}
		// Balance is back once the centre of mass is over the support and the capture point within what the
		// ankles and hips bring back, for a while.
		// And both feet are on the floor: the assist anchors them where they are when the body stands again, and a
		// foot that had bounced off the floor after its step was anchored 3 cm up in the air, tilted, and the
		// pelvis's anchor with it.
		// And the body has come to rest over its feet (balance.recover_speed_mps): the assist's springs take hold
		// again at full strength, and a body still on its way was thrown by them into the next stagger.
		// L2 (balance.follow_step): and no follow is due: the other foot comes first (FSandboxRegroup::TickFollow lets a due one go after a while).
		// (AQ-10: judged by the machine, FSandboxBodyStateMachine::StaggerRecoveredNow.)
		FSandboxBodyStateMachine::FStaggerRecovery Recovery;
		Recovery.bBalanceValid = Body.Sense.Balance.bValid;
		Recovery.bSupported = Body.Sense.Balance.IsSupported();
		Recovery.CenterOfMassMarginCm = Body.Sense.Balance.CenterOfMassMarginCm;
		Recovery.DecisionMarginCm = Body.LastDecisionMarginCm;
		Recovery.RecoverableCm = Body.Tuning.Balance.RecoverableCm;
		Recovery.bStepNeeded = Body.bStepNeeded;
		Recovery.bStepUnderWay = Body.IsStepUnderWay();
		Recovery.FootForceN[0] = Body.Sense.Balance.FootForceN[0];
		Recovery.FootForceN[1] = Body.Sense.Balance.FootForceN[1];
		Recovery.SpeedCmS = Body.Sense.Balance.Velocity.Size2D();
		Recovery.RecoverSpeedCmS = Body.Tuning.Balance.RecoverSpeedMps * 100.0;
		Recovery.bFollowDue = Body.FollowDueS >= 0.0;
		Recovery.bChosenStepPending = Body.StepChosen.bPending;
		const bool bRecovered = FSandboxBodyStateMachine::StaggerRecoveredNow(Recovery);
		Body.RecoveredS = bRecovered ? Body.RecoveredS + DeltaTime : 0.0;
		if (Body.RecoveredS >= Body.Tuning.Balance.RecoverS - KINDA_SMALL_NUMBER && Body.bFlinchWeakeningOver)
		{
			EnterState(ESandboxBodyState::Standing, FString::Printf(TEXT("centre of mass over the support for %.2f s"), Body.RecoveredS));
		}
	}
	else if (Body.States.Now == ESandboxBodyState::Falling)
	{
		// The speed of the body as a whole: the root mean square over its bodies, weighted by mass. A hand
		// that trembles against the floor does not keep an 80 kg character from being at rest; a moving
		// trunk does.
		const bool bAtRest = IsAtRest();
		Body.RestS = bAtRest ? Body.RestS + DeltaTime : 0.0;
		// Or the fall is over because the trunk or the head has met the floor: the pose of the fall was for that
		// moment, and the muscles let go a little after it (thresholds.impact_let_go_s), at rest or not. (Held until
		// the body was at rest, the pose made a stiff shape of it: knocked over by the head, it stood on its head
		// with its legs in the air for a second.) A body that is held up has not fallen.
		if (Body.bTrunkTouched && Body.TrunkTouchedS < 0.0)
		{
			Body.TrunkTouchedS = Body.ElapsedS;
		}
		const bool bLetGo = Body.Tuning.Thresholds.ImpactLetGoS > 0.0 && Body.TrunkTouchedS >= 0.0 && !Body.bHeldUp &&
			Body.ElapsedS - Body.TrunkTouchedS >= Body.Tuning.Thresholds.ImpactLetGoS - KINDA_SMALL_NUMBER;
		// fall.dragged_lies: a body on the floor that the holds drag (UpdateDrag's DragS, a tick old) is no longer falling, whatever its
		// arms prop: it lies and is dragged (decision 18), and the lying body answers the drag.
		const bool bDragged = Body.Tuning.FallAim.DraggedLies > 0.5 && Body.DragS >= Body.Tuning.GetUp.DragS && Body.Sense.Holds.Num() > 0 &&
			(Body.FallRunner->Run.TouchS[0] >= 0.0 || Body.FallRunner->Run.TouchS[1] >= 0.0 || Body.TrunkTouchedS >= 0.0);
		// (AQ-10: judged by the machine, FSandboxBodyStateMachine::JudgeLying.)
		const FSandboxBodyStateMachine::ELies Lies = FSandboxBodyStateMachine::JudgeLying(bAtRest, Body.RestS, Body.Tuning.Thresholds.RestTimeS, bLetGo, bDragged);
		if (Lies == FSandboxBodyStateMachine::ELies::AtRest)
		{
			EnterState(ESandboxBodyState::Lying, FString::Printf(TEXT("at rest for %.2f s"), Body.RestS));
		}
		else if (Lies == FSandboxBodyStateMachine::ELies::LetGo)
		{
			EnterState(ESandboxBodyState::Lying, FString::Printf(TEXT("the trunk met the floor %.2f s ago"), Body.ElapsedS - Body.TrunkTouchedS));
		}
		else if (Lies == FSandboxBodyStateMachine::ELies::Dragged)
		{
			EnterState(ESandboxBodyState::Lying, FString::Printf(TEXT("dragged along the floor for %.2f s, a hand or the trunk on it"), Body.DragS));
		}
	}
	else
	{
		Body.TrunkTouchedS = -1.0;
	}
	Body.bTrunkTouched = false;

	// A body that has lain still for a while gets up, unless something holds it up or it has been told to stay down.
	// R10, step 8 in part: a get_up in force ends when the body can no longer get up (its get-up broken where the attempt was given up),
	// or when commands are switched off.
	if (Body.bGetUpCommanded && (Body.bGetUpBroken || Body.Tuning.Behaviour.Commands <= 0.5))
	{
		Body.EndCommand(Body.bGetUpBroken ? TEXT("given up: unable") : TEXT("ended: commands switched off"));
	}
	if (Body.States.Now == ESandboxBodyState::Lying)
	{
		// R10, step 8 in part: told to get up, before the first attempt for the command it waits behaviour.command_react_s from the command
		// (C39) and lies still for perception.react_s (begun while it still moved after its cover was let go, the largest target step went from
		// 44 to 99 degrees); after an attempt given up it rests as always (with the short rest every time, a body by the chair tried seven
		// times in quick succession and never stood: the stand of 150 with a command, 28 November).
		Body.LyingS = IsAtRest() && !Body.bHeldUp ? Body.LyingS + DeltaTime : 0.0;
		const bool bQuickRest = Body.bGetUpCommanded && Body.BehaviourView.Commands.IsValidIndex(Body.CommandRecord) && Body.BehaviourView.Commands[Body.CommandRecord].FirstMotionS < 0.0;
		// A hand offered and taken (give_hand): it rises on it command_react_s after the hand took it, still or not (the hand that pulls
		// moves the body; it would never lie still under it).
		const bool bOfferTaken = Body.Offer->Run.bActive && Body.Offer->Run.bTaken && Body.bGetUpCommanded;
		const bool bRested = bOfferTaken ? Body.ElapsedS - Body.Offer->Run.TakenS >= Body.Tuning.Behaviour.CommandReactS - KINDA_SMALL_NUMBER : bQuickRest
			? Body.LyingS >= FMath::Min(Body.Tuning.Perception.ReactS, GetUpRestS()) - KINDA_SMALL_NUMBER &&
				Body.ElapsedS - Body.BehaviourView.Commands[Body.CommandRecord].TellS >= Body.Tuning.Behaviour.CommandReactS - KINDA_SMALL_NUMBER
			: Body.LyingS >= GetUpRestS() - KINDA_SMALL_NUMBER;
		FString Why;
		if (Body.bGetUpAllowed && !Body.bGetUpBroken && !Body.IsPosedFromOutside() && Body.Tuning.GetUp.RestS > 0.0 && bRested &&
			!CanBeginGetUp(Why))
		{
			// Held back (decision 18; R10 adds its reasons in CanBeginGetUp): it begins as soon as it may, its rest already lain.
			if (HeldBackWhy.IsEmpty())
			{
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: at %.2f s the get-up waits: %s"), Body.ElapsedS, *Why);
			}
			HeldBackWhy = Why;
		}
		else if (Body.bGetUpAllowed && !Body.bGetUpBroken && !Body.IsPosedFromOutside() && Body.Tuning.GetUp.RestS > 0.0 && bRested)
		{
			// R10, C33 (read only, whenever fear is on): an attempt begun while afraid with the player near (not one it was told to make).
			if (Body.Tuning.Behaviour.Fear > 0.5 && Body.IsAfraid() && Body.StayDown->bNear && !Body.bGetUpCommanded)
			{
				++Body.BehaviourView.BegunNearAfraid;
			}
			HeldBackWhy.Reset();
			Body.LyingS = 0.0;
			FString Error;
			if (!Body.GetUpRunner->Begin(Error))
			{
				Body.bGetUpBroken = true;
				UE_LOG(LogSandbox, Error, TEXT("SensedBody controller: the body cannot get up and stays down: %s"), *Error);
				if (Body.bGetUpCommanded)
				{
					Body.EndCommand(TEXT("given up: unable"));
				}
			}
			else if (Body.bGetUpCommanded && Body.BehaviourView.Commands.IsValidIndex(Body.CommandRecord) && Body.BehaviourView.Commands[Body.CommandRecord].FirstMotionS < 0.0)
			{
				// C39: the first motion for the command.
				Body.BehaviourView.Commands[Body.CommandRecord].FirstMotionS = Body.ElapsedS;
			}
		}
	}
	else
	{
		Body.LyingS = 0.0;
	}
}


void FSandboxBodyStateFlow::EnterState(ESandboxBodyState NewState, const FString& Reason)
{
	SANDBOX_TIMED_SCOPE(EnterState, BodyEnterState);
	// AQ-10: what the state that ends leaves, the machine's change (the state, its time, its log), then every step that hears the
	// transition, in the order they ran in before.
	LeaveState(NewState, Reason);
	const FSandboxStateTransition Transition = Body.States.Enter(NewState, Body.ElapsedS, Reason);
	if (!Transition.bAllowed)
	{
		UE_LOG(LogSandbox, Warning, TEXT("SensedBody controller: %s to %s is not in the table of transitions (FSandboxBodyStateMachine); made all the same"),
			FSandboxBodyTuning::StateName(Transition.From), FSandboxBodyTuning::StateName(Transition.To));
	}
	if (Body.Stir)
	{
		Body.Stir->Entered(Transition);
	}
	EnteredCommand(Transition);
	EnteredCounts(Transition);
	EnteredTell(Transition, Reason);
	EnteredFalling(Transition);
	EnteredTuning(Transition);
	EnteredFallingFeet(Transition);
	EnteredMarks(Transition);
	EnteredAssist(Transition);
}


// What the state that ends leaves before the change: the lead a fall or a stagger ends, the stagger's hold, the get-up's hands.
void FSandboxBodyStateFlow::LeaveState(ESandboxBodyState NewState, const FString& Reason)
{
	// R4 after decision 248 (balance.clip_lead_yield): a body that falls or staggers while a clip leads is its own (a knockdown by a fist's
	// speed, a leg swept, a step asked for), the lead ended first.
	if (Body.Tuning.Balance.ClipLeadYield > 0.5 && Body.IsClipLed() && (NewState == ESandboxBodyState::Falling || NewState == ESandboxBodyState::Stagger))
	{
		Body.PartBodyClips->DropClipLead(FString::Printf(TEXT("going to %s: %s"), FSandboxBodyTuning::StateName(NewState), *Reason));
	}
	// The stagger's hold as it is this tick (the hit that begins a stagger was felt after the tick's first update of it).
	Body.PartBodyMuscles->UpdateStaggerHold(true);
	const ESandboxBodyState OldState = Body.States.Now;
	// Decision 202: a get-up that ends (stood or given up) lets go of the tabletop (nothing at all while no palm was laid on it).
	// Decision 387: the hands a turn laid on the floor are let go with the get-up, however it ends.
	if (OldState == ESandboxBodyState::GetUp && NewState != ESandboxBodyState::GetUp)
	{
		Body.GetUpRunner->ReleaseTurnPalms(true);
	}
	if (OldState == ESandboxBodyState::GetUp && NewState != ESandboxBodyState::GetUp && Body.TablePalms->Run.Any())
	{
		Body.TablePalms->End();
	}
}


// R10, step 8 in part: a get_up in force is done when the body stands from its get-up.
void FSandboxBodyStateFlow::EnteredCommand(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	// R10, step 8 in part: a get_up in force is done when the body stands from its get-up.
	if (Body.bGetUpCommanded && NewState == ESandboxBodyState::Standing && OldState == ESandboxBodyState::GetUp)
	{
		Body.EndCommand(TEXT("done"));
	}
}


// The counts a state begins anew: the rest, a new stagger's follows.
void FSandboxBodyStateFlow::EnteredCounts(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	Body.RestS = 0.0;
	if (NewState == ESandboxBodyState::Stagger && OldState != ESandboxBodyState::Stagger)
	{
		// L2: a new stagger has its own count of follows (read only with balance.follow_step).
		Body.StaggerFollows = 0;
	}
}


// The change told to the log and to every listener of the body's events.
void FSandboxBodyStateFlow::EnteredTell(const FSandboxStateTransition& Transition, const FString& Reason)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: %s at %.3f s (%s)"), FSandboxBodyTuning::StateName(NewState), Body.ElapsedS, *Reason);
	{
		FSandboxBodyEvent Event;
		Event.Type = ESandboxBodyEventType::StateChanged;
		Event.TimeS = Body.ElapsedS;
		Event.State = NewState;
		Event.PreviousState = OldState;
		Event.Reason = Reason;
		Body.TellEvent(Event);
	}
}


// A fall begun: what felled it, the strengths it eases from, its measures, what it ends and its way.
void FSandboxBodyStateFlow::EnteredFalling(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState NewState = Transition.To;
	if (NewState == ESandboxBodyState::Falling)
	{
		Body.FellByNs = Body.RecentHitS >= 0.0 && Body.ElapsedS - Body.RecentHitS <= 1.0 ? Body.RecentHitNs : 0.0;
		// The strengths the muscles have now, which go over to the fall's (balance.fall_ease_s): each muscle's own, as last
		// handed to its drive, the leg of a step under way and a flinch's weakening included. (Taken from the groups'
		// values, a fall during a swing dropped the swinging leg to half its stiffness in one step.)
		for (USandboxBodyController::FMuscle& Muscle : Body.Muscles)
		{
			Muscle.FallFromStiffness = Muscle.StiffnessNmPerRad;
			Muscle.FallFromDamping = Muscle.DampingNmsPerRad;
			Muscle.FallFromVelocityShare = Muscle.PoseVelocityShare;
		}
		Body.bFallEaseFromSet = true;
		// R3's measures of the fall (read only): what reached it while an arm reached for the floor, and how many arms caught.
		// (Not for a run begun at the sign, fall.ready, that goes on into this fall: its arms caught already; the ninth reading.)
		if (!Body.FallRunner->Run.bActive)
		{
			Body.FallRunner->Run.HitsWhileCatching = 0;
			Body.FallRunner->Run.bHeldWhileCatching = false;
			Body.FallRunner->Run.LastHitSeenS = Body.LastHitS;
			Body.FallRunner->Run.ArmsCaught = 0;
		}
		// The strategies' goals let go of as in any fall, not held to the end of a reflex's delay (N4).
		Body.MechanicsUntilS = -1.0;
		// L2: a fall ends what the steps before it left to do.
		Body.LastBalanceStepSide = -1;
		Body.FollowDueS = -1.0;
		Body.StepChosen.bPending = false;
		// (Decision 532: and a foot's pull from under a thing, with the side it gave the next regrouping.)
		Body.PullFootSide = -1;
		Body.PullFootPulledSide = -1;
		// The pose of the fall is chosen once, as the fall starts (ApplyTuning below asks for it).
		Body.ChooseFallWay();
		static const TCHAR* const WayNames[] = { TEXT("backward"), TEXT("forward"), TEXT("to the left"), TEXT("to the right") };
		UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: going down %s"), WayNames[static_cast<int32>(Body.FallWay)]);
	}
}


// Each state has its own tuning.
void FSandboxBodyStateFlow::EnteredTuning(const FSandboxStateTransition& Transition)
{
	// Each state has its own values. The store has checked every state that sets any, so this reads.
	FSandboxBodyTuning NewTuning;
	FString Error;
	if (!ReadStateTuning(NewTuning, Error) || !Body.ApplyTuning(NewTuning, Error))
	{
		UE_LOG(LogSandbox, Error, TEXT("SensedBody controller keeps the previous state's tuning: %s"), *Error);
	}
}


// A fall lets go of the feet held at points of the floor.
void FSandboxBodyStateFlow::EnteredFallingFeet(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	// A falling body has no use for a foot held at a point of the floor: its legs would keep reaching for it
	// as the body goes down, and feed it.
	if (NewState == ESandboxBodyState::Falling)
	{
		// Audit 10 (life.fall_step): what the fall begins from, kept for its first tick (the swing is ended here; the independent
		// reading: asked there, no foot was ever in the air; and a get-up given up is no fall from the feet).
		Body.FallSwingSide = Body.Swing.bActive ? static_cast<int32>(Body.Swing.Side) : -1;
		Body.bFallFromFeet = OldState == ESandboxBodyState::Standing || OldState == ESandboxBodyState::Flinch || OldState == ESandboxBodyState::Stagger;
		Body.PartBodyFeet->ReleaseFootTargets();
	}
}


// What a state ends of the stances, signs and steps before it.
void FSandboxBodyStateFlow::EnteredMarks(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	if (OldState == ESandboxBodyState::GetUp && NewState == ESandboxBodyState::Standing)
	{
		// The feet stand where the get-up left them: brought back together like after a step.
		Body.RegroupLeft = FMath::RoundToInt32(Body.Tuning.Balance.RegroupMaxSteps);
	}
	// L5 (fall.ready; the ninth reading's fourth finding): a sign of a fall is done with once the body stands, in the tick it does, so
	// that a hit in the next tick does not begin a run on a plain flinch with the old sign (MeasureFallSign counts it as stood).
	if (NewState == ESandboxBodyState::Standing && Body.FallSignS >= 0.0)
	{
		++Body.FallSignView.Stood;
		Body.FallSignS = -1.0;
	}
	// Audit 10 (life.rise_hit): the stop is the get-up's.
	if (NewState != ESandboxBodyState::GetUp)
	{
		Body.RiseHitS = -1.0;
		Body.RiseHitPace = 1.0;
	}
	// Audit 10 (life.regroup_soon): a step for balance counts for the stand it was made in.
	if (NewState == ESandboxBodyState::Falling || NewState == ESandboxBodyState::Lying || NewState == ESandboxBodyState::GetUp)
	{
		Body.LastStaggerLandS = -1.0;
		Body.LastNeededLandS = -1.0;
	}
	// R4 (balance.recoverable_after_step_cm): a needed step counts for the stagger it was made in.
	if (NewState != ESandboxBodyState::Stagger || OldState != ESandboxBodyState::Stagger)
	{
		Body.StaggerNeededLandS = -1.0;
	}
	// Decision 201 (getup.keep_risen_stance_cm): a body stands in the stance it rose in until anything else makes it leave Standing.
	if (NewState != ESandboxBodyState::Standing)
	{
		Body.bRisenStance = false;
	}
	else if (OldState == ESandboxBodyState::GetUp)
	{
		Body.bRisenStance = true;
	}
}


// Back to standing: the assist takes hold again from where the body is.
void FSandboxBodyStateFlow::EnteredAssist(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	// Back to standing from a stagger, a flinch, a get-up or a clip's lead, the assist takes hold again,
	// at full strength. Its anchors of pelvis, chest and head start where those bodies are and glide to their
	// places over the support, so that the pull grows from nothing instead of arriving at once.
	if ((OldState == ESandboxBodyState::Stagger || OldState == ESandboxBodyState::Flinch || OldState == ESandboxBodyState::GetUp || Body.bClipLeadEnding) && NewState == ESandboxBodyState::Standing)
	{
		// The feet are anchored where they stand: without the assist's pull they may have turned or slid a little.
		// (After a flinch too: a foot that had slid 7 cm under a push to the pelvis was pulled back by its spring, and
		// the pelvis's anchor was taken from where the feet had been.)
		Body.PartBodyFeet->AnchorFeet(INDEX_NONE);
		FVector SupportLocation;
		FQuat SupportRotation;
		Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
		for (USandboxBodyController::FAssist& Assist : Body.Assists)
		{
			const FSandboxSensedBody* SensedBody = Assist.Slot != USandboxBodyController::EAssistSlot::Feet ? Body.SenseBody(Assist.Bone) : nullptr;
			if (!SensedBody || !SensedBody->IsValidBodyInstance())
			{
				continue;
			}
			FTransform Now = SensedBody->GetUnrealWorldTransform();
			Now.SetScale3D(FVector::OneVector);
			// The lean is added on top of the anchor (AssistGoal); the glide starts from the body less the lean.
			Now.AddToTranslation(-FVector(Assist.AppliedLeanCm * Assist.LeanFactor, 0.0));
			Assist.FollowTo = FTransform((SupportRotation * Assist.SupportRotation).GetNormalized(), SupportLocation + SupportRotation.RotateVector(Assist.SupportLocation));
			// Over the floor from where the body is, but at the standing height: the legs' frames are lowered from
			// it as far as the feet need (UpdateLowering), and an anchor at the height of a pelvis that the legs
			// already hold lower would lower them twice, at once (the knees gave, both feet left the floor).
			Now.SetLocation(FVector(Now.GetLocation().X, Now.GetLocation().Y, Assist.FollowTo.GetLocation().Z));
			Assist.FollowFrom = Now;
			Assist.FollowElapsedS = 0.0;
			Assist.FollowS = Body.PartBodyFeet->GlideSeconds(Assist.FollowFrom.GetLocation(), Assist.FollowTo.GetLocation(),
				OldState == ESandboxBodyState::GetUp && Body.Tuning.Balance.GlideLoadedSoles > 0.5);
			// Decision 115: after a stagger, over balance.settle_follow_s when it is set, whatever room the support leaves. (Bounded
			// by balance.anchor_room_share, the anchors took a body that had stepped back from a blow into its thigh five seconds
			// to come upright over its new feet: "it stands leaning slightly forward". Every glide that fast made five scenarios fail.)
			if (OldState == ESandboxBodyState::Stagger && Body.Tuning.Balance.SettleFollowS > 0.0)
			{
				Assist.FollowS = Body.Tuning.Balance.SettleFollowS;
			}
			Assist.Target = Now;
			Body.PartBodySupport->SetAssistTarget(Assist);
			if (Assist.Slot == USandboxBodyController::EAssistSlot::Pelvis)
			{
				UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the pelvis's anchor glides %.1f cm back over the support in %.2f s"),
					FVector::Dist2D(Assist.FollowFrom.GetLocation(), Assist.FollowTo.GetLocation()), Assist.FollowS);
			}
		}
		// What is left of a weight shift is where the body is now, and so in the anchors already: kept on top of
		// them, it moved the legs' upright frame 5 cm off the body, the far leg was asked for more than its length
		// and kicked the body off the floor (4800 N).
		Body.Stepper->ShiftCm = FVector2D::ZeroVector;
		Body.Stepper->ShiftGoalCm = FVector2D::ZeroVector;
		Body.Stepper->bShiftHeld = false;
		// The legs go over to the posture over the anchors, which starts where the body is, from the frame they were
		// solved in until now. (From a frame worked out anew, every frame moved with the anchors' jump to the body:
		// 16 cm after a step to the side, and the legs struck the floor with 5000 N each.)
		for (int32 Side = 0; Side < 2; ++Side)
		{
			USandboxBodyController::FFootPlacement& Foot = Body.Placement[Side];
			if (Foot.Mode != USandboxBodyController::EPlacement::Planted)
			{
				continue;
			}
			// The leg's point goes over to where the foot is now, as the frame does. Kept where the foot was set
			// down, a foot that had slid 15 cm on its edge after a step across was pulled back toward it by its leg,
			// which pushed the body off its support and into the next stagger; moved there at once, the leg's reach
			// jumped past its length and the knee straightened in one step.
			const FVector Was = Foot.GlidedPoint();
			FVector Now = Was;
			for (const USandboxBodyController::FAssist& Assist : Body.Assists)
			{
				if (Assist.Slot == USandboxBodyController::EAssistSlot::Feet && Assist.Side == Side)
				{
					Now = FVector(Assist.Target.GetLocation().X, Assist.Target.GetLocation().Y, Was.Z);
				}
			}
			Body.PartBodyFeet->PlaceFoot(Side, USandboxBodyController::EPlacement::Planted, Now, USandboxBodyController::EFrame::Anchor, Body.Tuning.Balance.AnchorFollowS, nullptr, true);
			Foot.GlideFrom = Was;
			Foot.GlideElapsedS = 0.0;
			Foot.GlideS = Body.Tuning.Balance.AnchorFollowS;
		}
	}
}


void FSandboxBodyStateFlow::GiveUpGetUp(ESandboxGiveUp Kind, const FString& Reason)
{
	if (Body.States.Now != ESandboxBodyState::GetUp)
	{
		return;
	}
	Body.GetUpRunner->ReleaseTurnPalms(true);
	// getup.strict_release: a hit the get-up's flinch judged in this tick, which FSandboxGetUp::Update would take later in it, takes the pull now when
	// the attempt is given up in between (a leg's cover come due, an afraid give-up, a drag; the independent reading of the window).
	// (Not in a roll: a hit while it rolls has no authority to take, FSandboxGetUp::TickRoll.)
	if (Body.Tuning.GetUp.StrictRelease > 0.5 && Body.IsLed() && !Body.GetUpRunner->Run.bRolling && Body.Tuning.GetUp.CarryYieldNs > 0.0 && Body.FlinchStartedS >= Body.States.EnteredS && Body.FlinchStartedS > Body.CarryYieldSeenS)
	{
		Body.CarryYieldSeenS = Body.FlinchStartedS;
		Body.CarryAim->TakeByHit(Body.FlinchImpulseNs.Size(), TEXT("as the attempt is given up"), Body.FlinchBone);
	}
	++Body.GetUpView.GivenUpBy[static_cast<int32>(Kind)];
	Body.GetUpView.GivenUp = Reason;
	Body.bGaveUpToCover = Kind == ESandboxGiveUp::Protect;
	// R10, step 8 in part: an attempt made for get_up and given up interrupts the command.
	Body.InterruptCommand(TEXT("get-up given up"));
	// R10, step 5: a turned-back attempt ends here, lowered or not; its fall is watched for a second more, and an attempt given up afraid
	// is protected while it goes down.
	const bool bTurnedBack = Kind == ESandboxGiveUp::Afraid || Kind == ESandboxGiveUp::Offered;
	if (bTurnedBack || Body.GetUpRunner->Run.bLowering)
	{
		if (Body.BehaviourView.Lowerings.Num() > 0 && Body.BehaviourView.Lowerings.Last().EndedS < 0.0)
		{
			Body.BehaviourView.Lowerings.Last().EndedS = Body.ElapsedS;
			Body.BehaviourView.Lowerings.Last().Ended = bTurnedBack ? (Body.GetUpRunner->Run.bLowering ? TEXT("lowered") : TEXT("at_once")) : Reason;
		}
		Body.LoweringWatchUntilS = Body.ElapsedS + 1.0;
		Body.bAfraidGivenUp = Kind == ESandboxGiveUp::Afraid;
		Body.bOfferedGivenUp = Kind == ESandboxGiveUp::Offered;
		Body.GetUpRunner->Run.bLowering = false;
	}
	if (Body.GetUpView.Starts.IsValidIndex(Body.GetUpRunner->Run.StartIndex))
	{
		Body.GetUpView.Starts[Body.GetUpRunner->Run.StartIndex].EndedS = Body.ElapsedS;
		Body.GetUpView.Starts[Body.GetUpRunner->Run.StartIndex].Ended = Reason;
	}
	// A roll given up is the roll's end too; the next roll goes the other way (FSandboxGetUp::StartRoll).
	if (Body.GetUpRunner->Run.bRolling && Body.GetUpView.Rolls.Num() > 0)
	{
		Body.GetUpView.Rolls.Last().DurationS = Body.ElapsedS - Body.States.EnteredS;
		Body.GetUpView.Rolls.Last().Ended = Reason;
	}
	// R10: an attempt given up afraid or to cover a struck place is no failure of its clip or its roll: the next attempt is not pushed off
	// them (found by the independent reading of 28 November: the matcher charged the clip that fit, and the next roll went the other way).
	const bool bClipFailed = !bTurnedBack && Kind != ESandboxGiveUp::Protect;
	if (bClipFailed)
	{
		Body.GivenUpRollWay = Body.GetUpRunner->Run.bRolling || Body.GetUpRunner->Run.bRolled ? (Body.GetUpRunner->Run.bRollToFront ? 1 : 0) : INDEX_NONE;
	}
	Body.GetUpRunner->Run.bRolling = false;
	// An attempt given up in its roll had no clip: the clip given up before it keeps its penalty.
	if (!Body.GetUpRunner->Run.Path.IsEmpty() && bClipFailed)
	{
		Body.GivenUpClip = Body.GetUpRunner->Run.Path;
	}
	Body.ReleaseClipPose();
	// getup.give_up_lie_cm: a body still on the floor has nothing to fall from; the fall's pose would only fold it (its crouch drew
	// the knees of a body face down under it, and the cover tipped it over).
	if (Body.Tuning.GetUp.GiveUpLieCm > 0.0)
	{
		const double PelvisCm = Body.PelvisOverFloorCm();
		if (PelvisCm < Body.Tuning.GetUp.GiveUpLieCm)
		{
			EnterState(ESandboxBodyState::Lying, FString::Printf(TEXT("the get-up is given up: %s; the pelvis %.0f cm over the floor"), *Reason, PelvisCm));
			return;
		}
	}
	EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("the get-up is given up: %s"), *Reason));
}


bool FSandboxBodyStateFlow::IsHitOverInState() const
{
	return Body.FlinchStartedS < Body.States.EnteredS || Body.ElapsedS - Body.FlinchStartedS >= Body.Tuning.Reactions.FlinchRecoveryS;
}


void FSandboxBodyStateFlow::BeginAttemptHolds()
{
	Body.HoldPace = 1.0;
	Body.HitFree = 1.0;
	Body.CarryAim->LiftFree = 1.0;
	for (double& Kept : Body.CarryAim->CarryBodyFree)
	{
		Kept = 1.0;
	}
	// (L4: and what a hit freed of each part, getup.hit_frees_part.)
	for (double& Kept : Body.CarryAim->CarryHitFree)
	{
		Kept = 1.0;
	}
	ClearGiveUpMarks();
}


void FSandboxBodyStateFlow::ClearGiveUpMarks()
{
	// getup.strict_release: the marks of an attempt given up afraid or to cover a place belong to the fall from it. Cleared otherwise only
	// by UpdateStayDown, before a get-up begins in the tick: an attempt begun and given up in one tick for another reason was then taken
	// for one given up afraid (its release over lower_release_s, the protective pose, the covers of a body going down; the audit's reader).
	if (Body.Tuning.GetUp.StrictRelease > 0.5)
	{
		Body.bAfraidGivenUp = false;
		Body.bOfferedGivenUp = false;
		Body.bProtectGivenUp = false;
	}
}


void FSandboxBodyStateFlow::MeasureGetUpHolds(double DeltaTime)
{
	if (Body.Sense.Holds.Num() > 0)
	{
		Body.GetUpView.HeldS += DeltaTime;
		for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
		{
			Body.GetUpView.HoldMaxN = FMath::Max(Body.GetUpView.HoldMaxN, Hold.ForceN);
		}
	}
}


bool FSandboxBodyStateFlow::ReadStateTuning(FSandboxBodyTuning& OutTuning, FString& OutError) const
{
	SANDBOX_SCOPE(ReadStateTuning);
	return ReadTuningOf(Body.States.Now, OutTuning, OutError);
}


bool FSandboxBodyStateFlow::ReadTuningOf(ESandboxBodyState Of, FSandboxBodyTuning& OutTuning, FString& OutError) const
{
	// AQ-3: what FromParams gives for the state, kept until the store's revision moves (the store's values are all it reads). The
	// values without a state read once a revision; a state's are them with its own laid over (FromParamsOver). A state whose tuning
	// cannot be made is read again at every ask, as before.
	USandboxBodyController::FKeptTunings& Kept = *KeptTunings;
	if (Body.Params->GetRevision() != Kept.Revision)
	{
		Kept.Revision = Body.Params->GetRevision();
		for (TOptional<FSandboxBodyTuning>& KeptState : Kept.States)
		{
			KeptState.Reset();
		}
		FString BaseError;
		Kept.bBase = FSandboxBodyTuning::FromParams(*Body.Params, FString(), Kept.Base, BaseError);
	}
	const int32 Index = static_cast<int32>(Of);
	if (Index >= 0 && Index < Body.KeptStateCount && Kept.States[Index].IsSet())
	{
		OutTuning = Kept.States[Index].GetValue();
		return true;
	}
	const FString StateName = FSandboxBodyTuning::StateName(Of);
	const bool bRead = Kept.bBase ? FSandboxBodyTuning::FromParamsOver(*Body.Params, StateName, Kept.Base, OutTuning, OutError) :
		FSandboxBodyTuning::FromParams(*Body.Params, StateName, OutTuning, OutError);
	if (bRead && Index >= 0 && Index < Body.KeptStateCount)
	{
		Kept.States[Index] = OutTuning;
	}
	return bRead;
}


void FSandboxBodyStateFlow::WarmStateTunings()
{
	SANDBOX_SCOPE(WarmStateTunings);
	for (int32 Index = 0; Index < Body.KeptStateCount; ++Index)
	{
		FSandboxBodyTuning Read;
		FString Error;
		ReadTuningOf(static_cast<ESandboxBodyState>(Index), Read, Error);
	}
}


double FSandboxBodyStateFlow::GetUpEase() const
{
	if (Body.States.Now != ESandboxBodyState::GetUp || Body.Tuning.GetUp.EaseS <= 0.0)
	{
		return 1.0;
	}
	return FMath::SmoothStep(0.0, 1.0, (Body.ElapsedS - Body.States.EnteredS) / Body.Tuning.GetUp.EaseS);
}


bool FSandboxBodyStateFlow::IsAtRest() const
{
	// As a falling body is judged (UpdateState): the root mean square over the bodies, weighted by mass.
	double MassKg = 0.0;
	double LinearSquared = 0.0;
	double AngularSquared = 0.0;
	for (const FSandboxSensedBody& Each : Body.SensedBodies())
	{
		if (const FSandboxSensedBody* SensedBody = &Each; SensedBody->IsValidBodyInstance())
		{
			const double BodyMassKg = SensedBody->GetBodyMass();
			MassKg += BodyMassKg;
			LinearSquared += BodyMassKg * (SensedBody->GetUnrealWorldVelocity() * 0.01).SizeSquared();
			AngularSquared += BodyMassKg * SensedBody->GetUnrealWorldAngularVelocityInRadians().SizeSquared();
		}
	}
	return MassKg > 0.0 && FMath::Sqrt(LinearSquared / MassKg) <= Body.Tuning.Thresholds.RestSpeedMps &&
		FMath::Sqrt(AngularSquared / MassKg) <= Body.Tuning.Thresholds.RestAngularSpeedRadS;
}


void FSandboxBodyStateFlow::BeginAttemptView()
{
	if (Body.GetUpView.FirstStartedS < 0.0)
	{
		Body.GetUpView.FirstStartedS = Body.ElapsedS;
	}
	++Body.GetUpView.Attempts;
	Body.GetUpView.StartedS = Body.ElapsedS;
	Body.GetUpView.DurationS = -1.0;
	Body.GetUpView.StallS = 0.0;
	Body.GetUpView.PausedS = 0.0;
	Body.GetUpView.PausedEaseS = 0.0;
	Body.GetUpView.PausedBehindS = 0.0;
	Body.GetUpView.PausedEndS = 0.0;
	Body.GetUpView.BehindHeldS = 0.0;
	Body.GetUpView.PlankS = 0.0;
	Body.GetUpView.PlankMaxCm = 0.0;
	Body.GetUpView.PlankAfterS = 0.0;
	Body.GetUpView.RiseFeetCm = -1.0;
	Body.GetUpView.RiseTrunkDeg = -1.0;
	Body.GetUpView.RiseClipTrunkDeg = -1.0;
	Body.GetUpView.RiseClipFeetCm = -1.0;
	Body.GetUpView.LayS = Body.States.Now == ESandboxBodyState::Lying ? Body.ElapsedS - Body.States.EnteredS : 0.0;
}


double FSandboxBodyStateFlow::CarryEase() const
{
	// (Decision 202: after the palms on the tabletop, as after a roll, from when the clip began.)
	if (!Body.GetUpRunner->Run.bRolled && !Body.TablePalms->Run.bTabled)
	{
		return GetUpEase();
	}
	if (Body.States.Now != ESandboxBodyState::GetUp || Body.Tuning.GetUp.EaseS <= 0.0)
	{
		return 1.0;
	}
	return FMath::SmoothStep(0.0, 1.0, (Body.ElapsedS - Body.GetUpRunner->Run.ClipStartedS) / Body.Tuning.GetUp.EaseS);
}


double FSandboxBodyStateFlow::AssistStateEase() const
{
	if (Body.States.Now != ESandboxBodyState::GetUp)
	{
		return 1.0;
	}
	return Body.IsLed() || Body.GetUpRunner->Run.bRolling ? 0.0 : CarryEase();
}


bool FSandboxBodyStateFlow::CanBeginGetUp(FString& OutWhy) const
{
	// AQ-14: what holds a get-up back, measured here, judged by FSandboxGetUp::CanBegin.
	FSandboxGetUp::FGate Gate;
	Gate.bDragOn = Body.Tuning.GetUp.Drag > 0.5;
	Gate.SinceDraggedS = Body.DraggedLastS >= 0.0 ? Body.ElapsedS - Body.DraggedLastS : -1.0;
	Gate.DragFreeS = Body.Tuning.GetUp.DragFreeS;
	Gate.bFaceHeld = Body.KnockdownFace->bOn;
	Gate.FaceHeldForS = Body.KnockdownFace->UntilS - Body.ElapsedS;
	Gate.bTrunkHeld = Body.HurtTrunk->bStruckLying && (Body.HurtTrunk->HandSide >= 0 || (!Body.HurtTrunk->bTried && Body.ElapsedS - Body.HurtTrunk->AtS <= Body.Tuning.Life.HurtTrunkWithinS));
	Gate.bProtectOn = Body.Tuning.Behaviour.Protect > 0.5;
	Gate.CoverForS = Body.Cover->UntilS - Body.ElapsedS;
	Gate.bLegPending = Body.Cover->bLegPending;
	Gate.bOffering = Body.Offer->Run.bActive && !Body.Offer->Run.bTaken;
	Gate.CoverShare = Body.Cover->PoseShare;
	Gate.bStayDownOn = Body.Tuning.Behaviour.StayDown > 0.5;
	Gate.bStayDownWants = Body.StayDown->bWants;
	Gate.SinceStayDownS = Body.StayDown->ReleasedS >= 0.0 ? Body.ElapsedS - Body.StayDown->ReleasedS : -1.0;
	Gate.RestS = Body.Tuning.GetUp.RestS;
	Gate.bCommanded = Body.bGetUpCommanded;
	Gate.Fear = Body.Fear->Level();
	Gate.ViewerCm = Body.Sense.ViewerCm;
	return FSandboxGetUp::CanBegin(Gate, OutWhy);
}


double FSandboxBodyStateFlow::GetUpRestS() const
{
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	if (Limits.RestPerNsS <= 0.0)
	{
		return Limits.RestS;
	}
	// N7: a slip is got up from soon, a knockdown later.
	const double Rest = Limits.RestS + Limits.RestPerNsS * Body.FellByNs;
	return Limits.RestMaxS > 0.0 ? FMath::Max(Limits.RestS, FMath::Min(Rest, Limits.RestMaxS)) : Rest;
}


void FSandboxBodyStateFlow::MeasureGetUpShape(const FTransform& PelvisNow, double Ease, double DeltaTime)
{
	// The plank, measured (read only): the feet carry the body while its centre of mass is outside them (the world holds it up); and
	// the body's shape as the pelvis comes up through 70 cm. The body rose like a plank over feet left behind it (the owner's look of
	// 26 November). For a subscriber only (AQ-13).
	if (!Body.Telemetry.IsRead())
	{
		return;
	}
	if (Ease >= 1.0 && IsPlank(Body.Sense.Balance, Body.WeightN))
	{
		Body.GetUpView.PlankS += DeltaTime;
		Body.GetUpView.PlankMaxCm = FMath::Max(Body.GetUpView.PlankMaxCm, -Body.Sense.Balance.CenterOfMassMarginCm);
	}
	if (Body.GetUpView.RiseFeetCm < 0.0 && PelvisNow.GetLocation().Z - Body.GetUpFloorZ() >= 70.0)
	{
		const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
		const FSandboxSensedBody* Feet[2] = { Body.SenseBody(Body.Tuning.Rig.FootLeft), Body.SenseBody(Body.Tuning.Rig.FootRight) };
		if (Chest && Chest->IsValidBodyInstance() && Feet[0] && Feet[0]->IsValidBodyInstance() && Feet[1] && Feet[1]->IsValidBodyInstance())
		{
			const FVector Trunk = Chest->GetUnrealWorldTransform().GetLocation() - PelvisNow.GetLocation();
			Body.GetUpView.RiseTrunkDeg = FMath::RadiansToDegrees(FMath::Atan2(Trunk.Size2D(), Trunk.Z));
			Body.GetUpView.RiseFeetCm = FMath::Max(FVector::Dist2D(Feet[0]->GetUnrealWorldTransform().GetLocation(), PelvisNow.GetLocation()),
				FVector::Dist2D(Feet[1]->GetUnrealWorldTransform().GetLocation(), PelvisNow.GetLocation()));
		}
	}
}

