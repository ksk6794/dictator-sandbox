#pragma once

#include "CoreMinimal.h"

class FSandboxParamStore;

/** Joints are tuned in groups, not one by one. */
enum class ESandboxMuscleGroup : uint8
{
	Spine,
	Neck,
	Arms,
	Legs,
	/** The toes of a body that has them (a body on the ball of the foot). */
	Toes
};

/**
 * Drive of one muscle group: a rotational spring-damper on every joint of the group that turns the child
 * body toward its target pose, relative to the parent body. Values are physical, so they can be held
 * against measured human joints (an ankle in quiet standing is a few hundred N*m/rad).
 */
struct FSandboxMuscleTuning
{
	/** Spring stiffness in N*m per radian of error. 0 switches the muscle off. */
	double StiffnessNmPerRad = 0.0;
	/** Damping as a time: damping torque = stiffness x this x angular velocity. Seconds. */
	double DampingS = 0.0;
	/** Largest torque the muscle can produce, N*m. 0 = no cap. */
	double MaxTorqueNm = 0.0;
	/**
	 * How much of the target pose's own turning speed the damping works against, 0..1. At 1 (Physics Control's
	 * default) the damping holds the joint to the pose's speed as well as to its angle, so the muscle keeps up with a
	 * moving pose; but a pose that jumps in one frame asks for the jump divided by the frame's time, and the damping
	 * turns that into a blow (a leg's target that jumped as the body fell gave it 600 J in one frame). At 0 the damping
	 * only resists the joint's own turning.
	 */
	double PoseVelocityShare = 0.0;
	/**
	 * How much of the torque that carries the weight of what hangs beyond the joint the muscle gives on top of its spring
	 * (FSandboxWeightTorques): 0 none, the spring carries it by its error; 1 all of it, the spring is there for the pose.
	 */
	double WeightShare = 0.0;
};

/**
 * Balance assist on one body: springs between the body and a fixed target in the world. With the led get-up's
 * carry (FSandboxCarry) one of the two non-physical forces acting on the character, so every value here should be as low as standing allows.
 */
struct FSandboxAssistTuning
{
	/** Pull toward the target position in the horizontal plane, N/m. 0 leaves the body free to move sideways. */
	double HorizontalNPerM = 0.0;
	/** Pull toward the target height, N/m. 0 leaves the weight to the legs. */
	double VerticalNPerM = 0.0;
	/** Turn toward the target orientation, N*m/rad. */
	double AngularNmPerRad = 0.0;
	/** Damping of all three springs as a time: damping = stiffness x this x velocity. Seconds. */
	double DampingS = 0.0;
	/**
	 * Largest torque of the turn, N*m. 0 = no cap. (In a stagger the pelvis's upright hold is capped: uncapped, it held
	 * a body whose centre of mass was far outside its feet, and a 200 N*s shove did not fell it.)
	 */
	double MaxTorqueNm = 0.0;
	/**
	 * Largest pull along each axis, N. 0 = no cap. (The pull that helps a body up from the floor is capped, so that
	 * it helps and does not carry: what holds the body down, or throws it off, wins.)
	 */
	double MaxForceN = 0.0;
};

/**
 * Solver effort spent on the character's bodies. The engine runs every simulation island with the highest
 * counts any of its bodies asks for, so these apply to the character and whatever it touches, not to the
 * rest of the world.
 */
struct FSandboxSolverTuning
{
	/**
	 * Position iterations per substep. The engine default of 8 does not converge for a heavy body standing
	 * on light feet through stiff joints: the feet rock and creep across the floor.
	 */
	double PositionIterations = 0.0;
	double VelocityIterations = 0.0;
	double ProjectionIterations = 0.0;
	/**
	 * AQ-20 (decision 563): 1 splits the controller's tick around the mesh's animation, the decisions before it and the targets' cache
	 * and the push to the solver after it, so that a pose asked in a tick reaches the solver in that frame's step; 0 (as before): one
	 * tick after the mesh's animation, which takes the pose the tick before asked for, a frame late. Read when the controller starts.
	 */
	double DecideBeforePose = 0.0;
};

/**
 * What the body's surface is like in a contact: the physical material of its bodies. The engine works a contact's
 * friction and restitution out of the two surfaces that meet, by the combine mode with the higher number of the
 * two (0 the average, 1 the smaller, 2 the product, 3 the larger). Everything else in the world has the engine's
 * default material (friction 0.7, restitution 0.3, average) unless something gives it another.
 */
struct FSandboxSurfaceTuning
{
	/** Friction of every body but the feet: skin and cloth. */
	double Friction = 0.0;
	/** Friction of the feet: the soles. */
	double FeetFriction = 0.0;
	/** Restitution of every body: how much of the speed it meets a surface with it leaves with. */
	double Restitution = 0.0;
	/** Combine modes the body's surface asks for, 0 to 3 as above. */
	double FrictionCombine = 0.0;
	double RestitutionCombine = 0.0;

	bool operator==(const FSandboxSurfaceTuning& Other) const
	{
		return Friction == Other.Friction && FeetFriction == Other.FeetFriction && Restitution == Other.Restitution &&
			FrictionCombine == Other.FrictionCombine && RestitutionCombine == Other.RestitutionCombine;
	}
};

/**
 * The face at rest, as the controls of its own rig (a MetaHuman face's RigLogic, 0 to 1) that every face is posed with before a
 * scenario's own: the body does not use them; the scenario's stage poses the attached face by them (USandboxFaceRigComponent).
 * The copy's face had its lids fitted to the freelancer's, which cover the top of the iris: its eyes read as looking down
 * (decision 278).
 */
struct FSandboxFaceTuning
{
	/** Both eyes turned up (CTRL_expressions_eyeLookUpL and R). */
	double EyeLookUp = 0.0;
	/** Both upper lids raised (CTRL_expressions_eyeWidenL and R). */
	double EyeWiden = 0.0;
	/**
	 * F1 (docs/face.md): the share of the rig's animated maps (its wrinkle maps: 41 weights the skin's material adds a difference of
	 * colour and of relief by, each within its own mask) that reaches the skin's material; 0: none is worked out and no material is
	 * touched, the skin as its textures have it. Read when the face is made.
	 */
	double WrinkleMaps = 0.0;
	/**
	 * A share for each region's maps, multiplied into WrinkleMaps: the upper lids (blink), the brows (raised, down, together), the
	 * cheeks and round the eyes (the squint, the cheeks raised, the nose wrinkled), the mouth and the chin, the neck.
	 */
	double WrinkleLids = 0.0;
	double WrinkleBrows = 0.0;
	double WrinkleCheeks = 0.0;
	double WrinkleMouth = 0.0;
	double WrinkleNeck = 0.0;
	/**
	 * F4 (docs/face.md): the share of the correctives of Specs/face/lid_close.json laid on the face rig's joints by the blink's
	 * controls, so that the shut lids meet along a smooth line. 0: the spec is not read and the rig's joints are the rig's.
	 */
	double LidClose = 0.0;
	/**
	 * F6 (docs/face.md): how long the face takes from one named expression to the next when whoever asks gives no time of
	 * their own (Sandbox.Face without seconds), s. Read when the face is made.
	 */
	double BlendS = 0.0;
	/**
	 * F11 (docs/face.md): the face blinks by itself. Blink is the share of a blink that reaches the lids (0: it never blinks and
	 * nothing is drawn); the pause between two blinks is drawn between BlinkMinS and BlinkMaxS by the run's seed (seed 0: the
	 * middle); a blink brings the lids down over BlinkCloseS, holds them BlinkHoldS and lets them up over BlinkOpenS. Share, s.
	 * Read when the face is made.
	 */
	double Blink = 0.0;
	double BlinkMinS = 0.0;
	double BlinkMaxS = 0.0;
	double BlinkCloseS = 0.0;
	double BlinkHoldS = 0.0;
	double BlinkOpenS = 0.0;
	/**
	 * F11 (docs/face.md), step 2: the eyes look. Gaze is the share by which the eyes turn to what the body's attention is on (the
	 * point its neck is turned to, else a viewer within GazeViewerCm of its head); they turn at GazeSpeedDps and no further from
	 * straight ahead than GazeMaxYawDeg to a side and GazeMaxPitchDeg up or down. Darts is the share of the eyes' small moves:
	 * every DartMinS to DartMaxS, drawn by the run's seed, they shift by up to DartDeg to a side and half of it up or down.
	 * Shares, deg/s, deg, cm, s.
	 */
	double Gaze = 0.0;
	double GazeSpeedDps = 0.0;
	double GazeMaxYawDeg = 0.0;
	double GazeMaxPitchDeg = 0.0;
	double GazeViewerCm = 0.0;
	/**
	 * The share by which each eye is turned up by what its pupil points below its joint's look (decision 418): a MetaHuman's
	 * eyeball is set on its joint with the pupil a few degrees under the way the joint looks, each eye by its own, so eyes
	 * aimed by their joints look under the thing. Measured on the face mesh; it holds at rest too. 0: the joints are aimed.
	 */
	double PupilAim = 0.0;
	/**
	 * The lids follow an eye that is turned up over its rest (decision 428): the share; the turn, deg, at which the values
	 * after it are reached (more turn, more of them, each within the control's 0 to 1); and at that turn the rig's raw
	 * controls: the upper lid up (both eyes), the eye widened and the lower lid up, each for the left eye and the right.
	 * As built the rig's lids went about 45% of the way with the eye, and an eye on a viewer's face had half its pupil covered.
	 * Nothing while the eye is at its rest or under it, nothing of it on a lid a blink has shut, and less by as much as the
	 * eye's brow is raised.
	 */
	double LidFollow = 0.0;
	double LidFollowDeg = 0.0;
	double LidFollowUpper = 0.0;
	double LidFollowWidenL = 0.0;
	double LidFollowWidenR = 0.0;
	double LidFollowLowerL = 0.0;
	double LidFollowLowerR = 0.0;
	double Darts = 0.0;
	double DartMinS = 0.0;
	double DartMaxS = 0.0;
	double DartDeg = 0.0;
	/**
	 * F12 (docs/face.md; FR-23): the face answers what happens to the body. React is the share of every answer (0: the face
	 * listens to nothing). Pain at a hit from PainFromNs, with the share PainLeast, to all of it at PainFullNs, held PainHoldS at
	 * all of it (half that at the least) and let go over PainFadeS; the eyes shut BlowShutS at such a hit; a blow seen coming
	 * (the body's anticipation) is a wince with shut eyes for WinceS or until it lands; fright while the body falls; Effort is
	 * the share of effort while it gets up. Shares, N*s, s.
	 */
	double React = 0.0;
	double PainFromNs = 0.0;
	double PainFullNs = 0.0;
	double PainLeast = 0.0;
	double PainHoldS = 0.0;
	double PainFadeS = 0.0;
	double BlowShutS = 0.0;
	double WinceS = 0.0;
	double Effort = 0.0;
	/**
	 * F14 (docs/face.md): a flush of the skin. Flush is the share of it that reaches the skin's material; 0: no material is touched.
	 * What a named expression asks for (its "flush" in Specs/face/expressions.json, through the layers) is gone toward by a first-order
	 * lag, FlushRiseS while it grows and FlushFallS while it goes (the time to 63% of the way); at a full flush the skin's colour is
	 * multiplied by FlushRed, FlushGreen and FlushBlue. Share, s, factors.
	 */
	double Flush = 0.0;
	double FlushRed = 0.0;
	double FlushGreen = 0.0;
	double FlushBlue = 0.0;
	double FlushRiseS = 0.0;
	double FlushFallS = 0.0;
};

/** What the body is doing. The names double as the state names of the tuning files ("states.falling..."). */
enum class ESandboxBodyState : uint8
{
	/** Upright, muscles and balance assist at full strength. */
	Standing,
	/** Just hit: still upright, the muscles of the hit region are weak for a moment. */
	Flinch,
	/** The capture point has left what the ankles and hips can bring back: the body has to step. */
	Stagger,
	/** The posture has given way: the assist is off, the body goes down and takes the pose of its fall (poses.fall_*). */
	Falling,
	/** Down and nearly still: the muscles let go. */
	Lying,
	/**
	 * Getting up from the floor: the muscles are asked for the pose of a recorded get-up, the clip's time waits for
	 * the body, and the carry pulls every body toward where the clip has it, with capped forces (getup.carry_*). Still a
	 * simulated body like any other: a push moves it, and one that throws it off the clip's path fells it again.
	 */
	GetUp
};

/** When the body changes state. */
struct FSandboxThresholdTuning
{
	/** A hit of at least this impulse makes a standing body flinch. N*s. */
	double FlinchImpulseNs = 0.0;
	/** Impulses that arrive within this time of each other count as one hit. Seconds. */
	double FlinchWindowS = 0.0;
	/**
	 * The posture is lost, whatever the capture point says, once the pelvis is this far below its standing
	 * height (the legs gave way)... cm.
	 */
	double FallPelvisDropCm = 0.0;
	/** ...or tilted this far from its standing orientation. Degrees. */
	double FallTiltDeg = 0.0;
	/**
	 * R4, the fall decided by a pose (docs/active-ragdoll.md, decision 11): the tilt is judged against the pose asked of the muscles.
	 * While the body is asked to double over, FallTiltDeg is raised by this share of the trunk's forward bend that pose asks for now
	 * (poses.double_over's spine joints, by its weight): a body asked to bend over is not falling for bending over. 0: the stance's
	 * tilt alone, as before, bit for bit. A share.
	 */
	double FallTiltByPose = 0.0;
	/**
	 * A fallen body lies, and lets its muscles go, once it moves and turns no faster than this as a whole (root
	 * mean square over its bodies, weighted by mass)... m/s, rad/s. Not motionless: held until it was, the fall's
	 * pose kept the body curled up on the floor, and it took 3.5 s to come to rest instead of 1.7.
	 */
	double RestSpeedMps = 0.0;
	double RestAngularSpeedRadS = 0.0;
	/** ...for this long. Seconds. */
	double RestTimeS = 0.0;
	/**
	 * A falling body that has touched nothing of the world and has not come down for this long is held up (by a
	 * hand, a hook): it lets go of its fall's pose and hangs. Seconds.
	 */
	double HeldTimeS = 0.0;
	/** ...where coming down is the centre of mass this far below the lowest it has been. cm. */
	double HeldDescentCm = 0.0;
	/**
	 * A falling body lets its muscles go (the lying state's) this long after its trunk or head first met the floor,
	 * whether it has come to rest or not: the fall's pose is for meeting the floor, and held after that it keeps the
	 * body a stiff shape that rolls and balances (a body knocked over by the head stood on it, legs up, for a second).
	 * 0: only once it is at rest. Seconds.
	 */
	double ImpactLetGoS = 0.0;
};

/** How the body senses its own balance: what counts as a foot that stands, and what part of it is its sole. */
struct FSandboxBalanceTuning
{
	/**
	 * A foot stands when the floor pushes up on it with at least this force, averaged over a frame. N. In
	 * quiet standing each foot carries half the body's weight, about 390 N.
	 */
	double FootContactMinN = 0.0;
	/** The sole of a standing foot is the part of its shapes within this of its lowest point. cm. */
	double SoleToleranceCm = 0.0;
	/**
	 * How far outside the support polygon the capture point may be and still be brought back without a step,
	 * by the ankles and the hips. Beyond it a step is needed. cm.
	 */
	double RecoverableCm = 0.0;
	/**
	 * R4 (decisions 127 and 150's bound): in a stagger whose last needed step came down with the capture point inside the support
	 * it gave, and while nothing holds or keeps pushing the body, how far outside the support the capture point may be and still be
	 * brought back without another step, cm; the larger of this and recoverable_cm. A step's lunge
	 * leaves a long, narrow support between the feet, and a capture point a few centimetres off its side asked for a second
	 * needed step, then a third. 0: recoverable_cm throughout (as before, bit for bit).
	 */
	double RecoverableAfterStepCm = 0.0;
	/** AQ-20's part: 1 gives RecoverableAfterStepCm only while both feet carry the body (with one in the air there is no long support); 0: as before. */
	double RecoverableAfterStepBothFeet = 0.0;
	/**
	 * How far beyond the edge of the support a step can put a foot... cm. The capture point runs away from the
	 * support while the step is under way (by e^(omega t), omega = sqrt(g / centre-of-mass height)), so a step
	 * can catch it only if it is now no further out than this divided by that growth over StepTimeS. A body further
	 * out than that steps at once, as far as this, and goes on stepping; it falls when its posture gives way
	 * (thresholds.fall_*). Only a body whose legs are placed from outside is counted as fallen there.
	 */
	double StepReachCm = 0.0;
	/** ...and how long a step takes, from the decision to the foot on the floor. Seconds. */
	double StepTimeS = 0.0;
	/** A step is needed only once the capture point has been past balance.recoverable_cm this long (a capture point beyond one step's reach needs no wait). Seconds. */
	double DecisionS = 0.0;
	/** Time over which the assist's anchors of pelvis, chest and head follow a new support, eased in and out. Seconds. */
	double AnchorFollowS = 0.0;
	/** A foot that has been off the floor at least this long is planted anew where it lands: its assist anchor moves there. Seconds. */
	double ReplantAirS = 0.0;
	/**
	 * A foot knocked off the floor (a blow to the leg) still counts as support, where it is, for this long:
	 * it comes back down by itself, which is not a step. Only after that is a capture point outside the other
	 * foot a step needed. Seconds.
	 */
	double LiftGraceS = 0.0;

	/**
	 * Ankle strategy. The body brings its capture point back over the place it stands on (where its centre of
	 * mass was at Start, in the frame of the feet) by shifting its centre of pressure: the ankles' targets
	 * turn, so the muscles press the toes or the heels down, or, sideways, the legs lean like a parallelogram.
	 * AnkleGain is the extra shift of the centre of pressure per cm of capture-point error (dimensionless);
	 * the turn that gives it follows from the body's weight and the legs' stiffness. 0 switches it off. Forward and back only:
	 * measured on this body, a sideways turn of the ankles after a blow took the load off the far foot and made the capture
	 * point leave the support, whichever way it turned (balance.ankle_side_gain, at 0 since M3, taken out in the audit of
	 * 28 November 2026).
	 */
	double AnkleGain = 0.0;
	/**
	 * Time over which the strategy's slow part takes up a steady offset of the pelvis from its assist anchor
	 * (what the assist would otherwise hold): the centre of pressure moves by the offset once per this time. 0 = none. Seconds.
	 */
	double AnkleIntegralS = 0.0;
	/** The slow part's largest shift of the centre of pressure. cm. */
	double AnkleIntegralMaxCm = 0.0;
	/** Largest turn of the ankles' targets, in each direction. Degrees. */
	double AnkleMaxDeg = 0.0;
	/**
	 * Hip strategy, for a capture point the ankles cannot bring back: the trunk bends toward the fall at the
	 * hips, which drives the hips the other way. Degrees of bend per cm of capture point beyond
	 * balance.recoverable_cm... 0 switches it off.
	 */
	double HipDegPerCm = 0.0;
	/** ...up to this. Degrees. */
	double HipMaxDeg = 0.0;
	/**
	 * R4, the righting of the pelvis (window 8): in a body that flinches or staggers, the hips of the feet that stand turn the
	 * pelvis back toward upright by this share of its tilt from upright (a person's righting reflex: the trunk is kept over
	 * the legs whatever the legs do). 0 switches it off; 1 asks for the whole tilt back.
	 */
	double UprightShare = 0.0;
	/** ...by this much at most. Degrees. */
	double UprightMaxDeg = 0.0;
	/**
	 * ...and against the pelvis's turn in the world (pitch and roll): the hips of the feet that stand turn it back by its angular
	 * velocity times this, so that the trunk's swing over the legs is damped by the stance leg alone (the stepping leg is not slowed).
	 * Seconds; 0 off. Counts with or without balance.upright_share.
	 */
	double UprightDampingS = 0.0;
	/**
	 * R4 (window 8): the other foot's follow step waits while the pelvis turns faster than this in pitch and roll (the trunk still
	 * swinging over the stance leg), for as long as a follow may wait. Degrees a second; 0 never waits.
	 */
	double FollowWaitTiltDegPerS = 0.0;
	/**
	 * R4 (window 8): the sideways lean of the ankle strategy (a weight shift before a step, the idle's sway) is a parallelogram by the
	 * muscles: the hips turn back by the legs' lean, so that the pelvis stays level without the assist's hold. 1 on, 0 off (the
	 * pelvis kept level by the hold alone, as before).
	 */
	double LeanHipsLevel = 0.0;
	/**
	 * R4 (window 8), the capture point of a turning body: the capture point is moved by the place the floor's push would have to
	 * be at to take the body's angular momentum about its centre of mass away in 1 / this seconds (the momentum's horizontal part,
	 * (Ly, -Lx) / (m g) times this). 1/s; 0 off (the capture point of a point mass, as before).
	 */
	double CaptureSpinPerS = 0.0;
	/** ...the other way round (1), for the trial of the sign. */
	double CaptureSpinFlip = 0.0;
	/**
	 * R4 (window 8): the other foot's quick follow (catching as it comes beside the first) after a step that was needed as well as
	 * after a chosen one; without the stagger's hold the slow follow's weight shift lost 0.6 s after a step that caught 80 N*s and the
	 * same foot stepped again. 1 on, 0 off (after a chosen step only, as before).
	 */
	double QuickFollowAfterNeeded = 0.0;
	/**
	 * R4 (window 8), the trunk as a counterweight in a long step: while a foot swings, the trunk bends at the hips away from where the
	 * swinging foot is, by this many degrees per cm of the foot's distance from the stance foot over the floor (a person reaching far
	 * back with a foot leans forward, so that the weight stays over the stance foot). 0 off.
	 */
	double SwingCounterDegPerCm = 0.0;
	/** ...up to this. Degrees. */
	double SwingCounterMaxDeg = 0.0;
	/**
	 * R4 (window 8): a weight shift before a step is over when the centre of mass itself, not only the capture point, is within
	 * balance.step_shift_ready_cm of the stance sole (the capture point leads a body on its way, and the foot lifted with the centre
	 * of mass 4.5 cm outside the stance sole, 64% of the weight on it). 1 on, 0 off (the capture point alone, as before).
	 */
	double LiftByCom = 0.0;
	/** ...and with it, how far inside the stance sole the centre of mass has to be, cm (in place of balance.step_shift_ready_cm's tolerance outside it). */
	double LiftComInsideCm = 0.0;
	/**
	 * R4 (window 8): the weight shift before an asked or a chosen step led by the centre of mass: the pelvis's goal is moved on by this
	 * share of what the centre of mass still lacks of the stance sole's middle (the pelvis reached its goal with the centre of mass 4.5 cm
	 * short, outside the sole). 0 off.
	 */
	double ShiftComGain = 0.0;
	/** ...by this much at most, cm. */
	double ShiftComMaxCm = 0.0;
	/**
	 * R4 (window 8): an asked step (not a chosen, regrouping or recovery one) carries the body with it, as L2's chosen step can
	 * (balance.chosen_step_carry): the pelvis's goal goes the way of the step by this share of its length as the foot travels, so that a
	 * long step is a fall onto the new foot and not a reach from over the old one. 0 off.
	 */
	double AskedStepCarry = 0.0;
	/**
	 * R4, the step that lands where it was aimed (decision 237's first piece): with asked_step_carry, while an asked step swings the standing
	 * leg is solved for a pelvis this far from its goal toward where the body is, in place of balance.stance_follow (0 drives the body to the
	 * goal, 1 lets it be). At stance_follow's 0.6 the carried goal moved the pelvis 6 cm in a 58 cm step's swing and the leg, straight at
	 * 78.5 cm, came down short of its target or never reached the floor. 0..1.
	 */
	double AskedStepStanceFollow = 0.0;
	/**
	 * Decision 244's trial, a body led by a clip (a scenario's clip_pose with "lead"): 1 scales the clip's places by the body's pelvis height
	 * over the clip's as it is laid (decision 243's first trial), 0 leaves them as the clip pose has them (already on this body's proportions:
	 * scaled by 1.06 the walk's pelvis was 5 cm above what the legs reach and the carry held the body up). 0 or 1.
	 */
	double ClipLeadScale = 0.0;
	/** Decision 244's trial: the share of the carry's vertical springs while a clip leads (1 as the get-up; at 0 the legs bear the weight). 0..1. */
	double ClipLeadVertical = 0.0;
	/**
	 * Decision 244's trial: as the clip sets a foot down, its frame is moved along the floor over this time by how far the body's foot is from
	 * the clip's, so that the pelvis is led over the foot that stands and not away from it. 0 off. Seconds.
	 */
	double ClipLeadAnchorS = 0.0;
	/** Decision 244's trial: a clip's foot that moves along the floor slower than this is set down (for clip_lead_anchor_s). m/s. */
	double ClipLeadPlantMps = 0.0;
	/**
	 * Decision 244's trial: 1, while a clip leads, the assist holds only the feet the clip has set down, each anchored where the body's foot is
	 * as the clip sets it down, and lets the feet it swings, the pelvis, the chest and the head go (0: the assist as in any standing body,
	 * which a scenario let go by console). 0 or 1.
	 */
	double ClipLeadFeetHeld = 0.0;
	/**
	 * Decision 244's trial: 1 lays a leading clip by its standing foot (the one of its feet that moves least over its first 0.3 s) onto the
	 * body's same foot, 0 by the middle of its feet onto the middle of the body's. (The walk's start stands with its feet 60 cm apart on a
	 * diagonal, the body with its own side by side: laid by the middle, the foot the clip swings first bore the body's weight.) 0 or 1.
	 */
	double ClipLeadLayByStance = 0.0;
	/**
	 * Decision 244's trial: a leading clip that is about to lift a foot (set down now, 2 cm along the floor or 1.5 cm up within the next 0.1 s
	 * of the clip) while the floor still pushes that foot with more than this share of the body's weight waits, its clock held, and the
	 * carry's targets above the legs go toward the other foot (clip_lead_shift_cm_per_s, up to clip_lead_shift_max_cm) until the foot is
	 * unloaded or the clip has waited clip_lead_wait_max_s. (Led as laid, the foot the clip lifts kept the weight, the clip pulled it ahead
	 * along the floor and the leg, straightened, held the body up.) 0 off. 0..1.
	 */
	double ClipLeadUnloadShare = 0.0;
	/** Decision 244's trial: how fast the carry's targets go toward the foot that stands while a clip waits for the other to unload; they come back as fast. cm/s. */
	double ClipLeadShiftCmPerS = 0.0;
	/** Decision 244's trial: the farthest they go. cm. */
	double ClipLeadShiftMaxCm = 0.0;
	/** Decision 244's trial: the longest a clip waits for a foot to unload before it goes on. Seconds. */
	double ClipLeadWaitMaxS = 0.0;
	/**
	 * Decision 245: 1, a clip waits for a foot to unload only before it first lifts a foot in a lead that does not go on from another (the
	 * first step from standing); 0 before every foot it lifts. (Firmly led, the walk's later steps came with the weight already off the foot,
	 * and a wait there put the next foot down late and slid it.) 0 or 1.
	 */
	double ClipLeadUnloadFirst = 0.0;
	/**
	 * Decision 244's trial: 1 places the feet of a body a clip leads by the legs' own placement (as a step's foot is placed): a foot the clip
	 * has in the air where the clip has it in the world, clip_lead_swing_lift_cm higher at its full speed (less as it slows to be set down),
	 * and a foot it sets down where the body's foot came down, flat on the floor. (By the clip's joints alone the swinging foot, 3 cm over the
	 * floor in the relaxed walk, met the floor, was dragged along it and took the weight back.) 0 or 1.
	 */
	double ClipLeadFootIk = 0.0;
	/** Decision 244's trial: how much higher than the clip has it a swinging foot is placed at its full speed (0.5 m/s over clip_lead_plant_mps). cm. */
	double ClipLeadSwingLiftCm = 0.0;
	/** Decision 244's trial: over how long a foot's placement comes in from the pose. Seconds. */
	double ClipLeadFootIkBlendS = 0.0;
	/**
	 * Decision 245: 1, a foot the leading clip has set down (by clip_lead_plant_mps) is carried toward where the body's foot is along the floor
	 * as the clip sets it down, at the clip's height and turn: a recorded foot that stands stays where this body's foot stands. 0 or 1.
	 */
	double ClipLeadFeetOwn = 0.0;
	/**
	 * Decision 245: over this time from a lead's first tick (not one that goes on from another) the carry's targets go from where each body
	 * is to where the clip has it, eased: at once, the relaxed walk's start pulled both feet 20 cm over the floor in its first 0.3 s toward its
	 * own stance. 0 at once. Seconds.
	 */
	double ClipLeadStartBlendS = 0.0;
	/**
	 * Audit 10: over this time from the first tick of a lead that goes on from another clip the carry's targets cross from where
	 * the clip before had each body, moved on as it went, to where the new clip has it. 0 at once. Seconds.
	 */
	double ClipLeadCrossS = 0.0;
	/**
	 * Audit 10 (0 or 1): 1: as a lead ends and the legs go over to the feet's own placement, each knee starts where the clip's pose
	 * has it and goes over to the placement's side with the placement's weight (FSandboxLimbTarget::bBendFromPose). 0: at once.
	 */
	double ClipLeadEndBend = 0.0;
	/**
	 * Decision 245: with clip_lead_feet_own, a foot the floor pushes with a fifth of the body's weight or more while the clip's foot moves
	 * slower than this is held where it is too, before the clip sets its own down (by clip_lead_plant_mps): a foot that touched first was
	 * pulled on along the floor under load toward the clip's, 10 to 25 cm. 0 off. m/s.
	 */
	double ClipLeadTouchMps = 0.0;
	/**
	 * Decision 247: the share of a leading clip's forward lean of the trunk (the pelvis to the chest, along the clip's way) that is taken
	 * away: the trunk above the pelvis turned back about the level axis across the way, in the muscles' pose (a turn on the first spine bone)
	 * and in the carry's targets above the pelvis. (The sample's walk starts lean 19 degrees as they set off, 8 to 10 in the walk: "as if he
	 * were running".) 0 the clip's own lean. 0..1.
	 */
	double ClipLeadTrunkUpright = 0.0;
	/**
	 * R4 after decision 248: 1, while a clip leads, the assist's springs are let go by the controller (until now a scenario's console events
	 * set them to 0 and back), and come back as the lead ends, anchored where the body stands. (Let go by console, a lead that a hit ended
	 * left a standing body with no assist to stand by.) 0 or 1.
	 */
	double ClipLeadAssistOff = 0.0;
	/**
	 * R4 after decision 248 (decision 245's "a hit takes the lead at once"): 1, a contact whose hit, summed as one contact is told
	 * (FeelFrame), reaches clip_lead_drop_ns ends a lead at once: the clip's pose let go, the carry's share 0 in that tick, and the body judges
	 * its balance again in the same tick and answers with its own muscles and states (a flinch, a stagger, a fall); a fall or a stagger while
	 * led ends it too. A lighter hit is answered within the lead: the struck part and its neighbours are let go of the carry whole and come back
	 * (getup.hit_frees_*), and the rest's share goes by decision 20. 0: every hit takes the share by decision 20 alone and it comes back over
	 * getup.hit_back_s, the lead going on. A press or a hold takes the carry in proportion either way (getup.hold_*). 0 or 1.
	 */
	double ClipLeadYield = 0.0;
	/** The hit of one contact that ends a lead with clip_lead_yield: a slap is answered within the walk, a blow or a shove is not. N*s. */
	double ClipLeadDropNs = 0.0;
	/**
	 * Decision 522: a led body (a clip's lead, the pull's walk) whose leg or toe runs into a thing with weight, not a light one and not one
	 * the player holds, summing this much contact over the flinch's window from the first (N*s), is tripped: the lead is dropped at once,
	 * its step not finished, and no pull leads it again until every hand has let go of it or it has gone down (a crate of 10 kg on the
	 * floor was shoved 1.6 m by the walking legs, the walk as if nothing were there). Read with reactions.hit_by_speed on. 0: off.
	 */
	double LeadTripNs = 0.0;
	/**
	 * R4's steps every way (decision 245): 1, a clip that begins a lead from standing is turned about the vertical so that its own facing (+y
	 * of the sample's root) is the body's (the start's facing, +y of the mesh, turned by the feet's mean turn since Start); 0 so that its
	 * pelvis faces as the body's (the sample's stances turn the pelvis from the facing: the relaxed walk's 7.7 degrees, the neutral set's
	 * 15.6, which turned a step to the left 15.6 degrees off its way). 0 or 1.
	 */
	double ClipLeadLayFacing = 0.0;
	/**
	 * R4's steps every way: 1, a clip that begins a lead from standing is laid along the floor so that its pelvis is over the body's (the
	 * feet the clip has down stay where the body's stand, clip_lead_feet_own); 0 by its feet (clip_lead_lay_by_stance). The neutral set's
	 * starts stand with the feet 43 cm apart on a diagonal: laid by a foot, the pelvis was pulled 20 cm in the start's blend and dragged the
	 * loaded feet. 0 or 1.
	 */
	double ClipLeadLayPelvis = 0.0;
	/**
	 * R4's steps every way: with clip_lead_feet_own, the share of how far a held foot stands from where the clip has it (along the floor)
	 * by which its calf's carry target is moved too, the thigh's by half of it; 0 the leg led to the clip's place over a foot held elsewhere
	 * (it dragged the foot: the neutral starts' stance is 43 cm on a diagonal, the body's side by side). 0..1.
	 */
	double ClipLeadLegsOwn = 0.0;
	/**
	 * R4 after decision 267: for this long after a lead's drop the capture point outside the support is no sign of a fall (fall.ready's
	 * early catch is not begun by it); a fall is still called as ever. A body let go in the middle of a led step carries the step's speed,
	 * and its capture point is outside its one foot as any walker's: the struck step to the left caught at the floor with a raised arm for
	 * 1.7 s while it stepped on and stood. 0 takes the sign as before. Seconds.
	 */
	double ClipLeadDropReadyS = 0.0;
	/**
	 * R4 after the owner's look at the struck step made again: for this long after a lead's drop the arms take no part in the fight for
	 * balance (arm_dead_cm, arm_full_cm) and the neck keeps its steady damping (reactions.head_steady_damping) as if it were not struck.
	 * The body let go in the middle of a led step carries the step's speed: its capture point far from where it stands threw an arm out
	 * 57 cm, and the neck, its damping given back by the hit, swung the head at 336 degrees a second. 0 leaves both as before. Seconds.
	 */
	double ClipLeadDropCalmS = 0.0;
	/**
	 * R4, decision 270 (steps for a moving body): for this long after a lead's drop the body takes only the steps its balance needs. No
	 * blow asks for a chosen step (chosen_step) and no foot follows the one that stepped (follow_step). A body let go in the middle of a led
	 * step still carries its speed. A chosen step sent a foot the way of the blow against it, and a follow stood the body on one foot for
	 * half a second while it went on, tipping it into the next step at full reach: over ten struck steps, 4.8 steps a run and one fall,
	 * against 2.4 and none. 0 leaves both as before. Seconds.
	 */
	double ClipLeadDropNeededS = 0.0;
	/**
	 * R4, decision 274: a hit that would drop a lead while the clip has a foot in the air lets the lead finish that step first: the lead's
	 * share falls at once by the hit over clip_lead_finish_full_ns, and the lead is dropped as the clip sets that foot down (or after
	 * clip_lead_finish_max_s, or at a second such hit). Dropped mid-step, the body stopped short from the walk's speed and its trunk leant
	 * back 13 degrees (decision 272); finished on its muscles alone, it could not hold the step (decision 273). 0 drops the lead at once.
	 */
	double ClipLeadFinish = 0.0;
	/** R4, decision 274: the hit that takes the whole of the lead's share while it finishes its step, N*s (a lighter one leaves the rest). */
	double ClipLeadFinishFullNs = 0.0;
	/** R4, decision 274: the longest a lead finishes its step after a hit, s. */
	double ClipLeadFinishMaxS = 0.0;
	/**
	 * R4, decision 274: 1: the lead that finishes its step after a hit goes on, by the share the hit left it, through the recorded stop it is
	 * chained to, and is dropped at the stop's end (or as the body staggers or falls, or at a second hit); 0: dropped as the step is down.
	 */
	double ClipLeadFinishToStop = 0.0;
	/**
	 * R4 after decision 271: within clip_lead_drop_needed_s of a lead's drop, how long a body stands quietly before it brings its feet
	 * together, in place of regroup_wait_s, and only for feet no more than clip_lead_drop_regroup_max_cm from their stance. Struck in the
	 * middle of a led step the body stood in a low straddle, its trunk leant 13 degrees, and closed its stance only 0.6 s later: a step
	 * of its own after it had found its balance, the loss of balance the owner saw. 0 waits regroup_wait_s.
	 */
	double ClipLeadDropRegroupWaitS = 0.0;
	/** R4 after decision 271: the widest stance error clip_lead_drop_regroup_wait_s closes sooner (a wider one waits regroup_wait_s). */
	double ClipLeadDropRegroupMaxCm = 0.0;
	/**
	 * R4, the legs that follow a pull (C29, FR-45; decision 233's body led by a pull, by recorded motion as decision 243 has steps): with
	 * pull_walk 1 a standing body that a hold pulls level with pull_walk_from_n or more, the hold's point going away at pull_walk_min_mps or
	 * faster, for pull_walk_wait_s, and no steeper than pull_walk_level_deg from level (an arm lifted, or the body's own arm moving in a
	 * hand that stays, is no pull along), is led through the recorded walk of the pull's way (pull_walk_ways, a list as Specs/README.md says: the
	 * way nearest to the pull, its start laid along the pull). The clip's pace follows the hand: the held point's speed along the way
	 * over the way's own speed, plus pull_walk_catch_up as the pull along the way goes from pull_walk_taut_n to pull_walk_full_n (an arm
	 * pulled taut: the body lags; under pull_walk_taut_n the body walks a little behind the hand, its arm out toward it), kept within
	 * pull_walk_rate_min..pull_walk_rate_max. What ends the walk, each for pull_walk_stop_s. The held point slower than
	 * pull_walk_stop_mps along the way and pulled along it with less than pull_walk_stop_n (the hand has stopped and holds on), or a
	 * pull of pull_walk_from_n or more against the way (the body has passed the hand): the lead is dropped at once and the body is its
	 * own, on its own legs (a recorded stop walked on from there went half a metre and more past the hand). The held point going at
	 * pull_walk_min_mps or more, more than pull_walk_cone_deg off the way (the hand has turned; for 0.15 s more, until the smoothed
	 * velocity has come round): a new walk begins the hand's new way, from the walk itself, once the pull is that way too.
	 * A hold that is gone: the stop at the next join, at once, walked at the pace the walk had of late, its lead let go once the stop
	 * only stands (stands_s of the list). The arm the body is held by goes out to the hand as a held arm's of a get-up does
	 * (getup.arm_yield_scale, arm_reach_cm).
	 * The lead is any lead's to a hit (clip_lead_yield, clip_lead_finish) and to the hold itself (getup.hold_chain_*, hold_rest_full_n).
	 */
	double PullWalk = 0.0;
	double PullWalkFromN = 0.0;
	double PullWalkWaitS = 0.0;
	double PullWalkMinMps = 0.0;
	double PullWalkLevelDeg = 0.0;
	/** Decision 450 (the owner's answer to question 5): a hit of clip_lead_drop_ns or more ends a pull's walk as every lead (266, 275): the step
	 * under way finished, the lead dropped as it is down, and no new walk until the body stands again. */
	double PullWalkHitEnds = 0.0;
	/** Decision 480 (a fresh reader of the throws' films): a hand that lets go of a pull's walk within this many seconds of its start
	 * (a throw, a yank) drops the lead at once and the body answers on its own legs, instead of walking the start and its stop out;
	 * 0: walked out, as before. */
	double PullWalkEarlyReleaseS = 0.0;
	/** Decision 481 (the held stop's reel back): while a turned walk's stop past a hand that holds on sets its foot in the air down
	 * (decision 434), the lead leads no body but that foot, its calf and its toes further along the walk's way than it is: the hand stops
	 * the body, and the lead no longer pushes it past the hand; 0: led on along the clip, as before. */
	double PullWalkHeldYield = 0.0;
	double PullWalkStopMps = 0.0;
	double PullWalkStopN = 0.0;
	double PullWalkStopS = 0.0;
	double PullWalkRateMin = 0.0;
	double PullWalkRateMax = 0.0;
	double PullWalkTautN = 0.0;
	double PullWalkFullN = 0.0;
	double PullWalkCatchUp = 0.0;
	double PullWalkConeDeg = 0.0;
	FString PullWalkWays;
	/**
	 * R4, the walk after a pull turned to the hand (decision 434): with pull_walk_turn 1 a pull to a side, whose way in the list has a
	 * turned walk (a way with "turn" true and the same angle_deg), is walked as a person pulled by the wrist walks, facing where the hand
	 * goes: the turned walk's clip (a walk straight ahead) is laid with pull_walk_turn_first_share of the angle from the body's facing to
	 * the pull's way, and its lay turns the rest of the angle about the clip's pelvis over pull_walk_turn_s of the clip's own time. At 0
	 * the side's own walk, sideways with crossing steps.
	 */
	double PullWalkTurn = 0.0;
	double PullWalkTurnFirstShare = 0.0;
	double PullWalkTurnS = 0.0;
	/** A turned walk's body has passed the hand (a pull back drops its lead) only with its pelvis within this of the held point along the way, cm. */
	double PullWalkTurnPassedCm = 0.0;
	/** A turned walk's stop behind a hand that stopped and holds on is ended once its pelvis is this far past the held point along the way, cm: its foot in the air set down, led, and its lead dropped (0: walked to its end). */
	double PullWalkTurnStopPastCm = 0.0;
	/**
	 * 1: a turned walk whose hand has stopped and holds on walks its recorded stop from the next join once its start is past its first
	 * join, and in its first step sets the foot it has in the air down, led, before its lead is dropped; no pull leads either anew.
	 * 0: its lead is dropped there, as a walk that is not turned.
	 */
	double PullWalkTurnStop = 0.0;
	/**
	 * Decision 436: over how long a turned walk's clip fades once let go, s (never shorter than poses.blend_s); 0: poses.blend_s, as before.
	 * Over 0.4 s the leg's placement bent a knee the other way for three frames and a leg's command jumped up to 616 N*m.
	 */
	double PullWalkTurnFadeS = 0.0;
	/**
	 * The lead a body begins by itself (a pull's walk): the carry's springs and caps and the lead's ways in place of getup.carry_* and
	 * balance.clip_lead_*, which stay a get-up's and a scenario's lead's: the values the owner took for the led walk and the steps
	 * (decisions 248 and 267), and the legs' muscles following the clip's velocity by own_lead_legs_velocity_share.
	 */
	double OwnLeadCarryNPerMPerKg = 0.0;
	double OwnLeadCarryNmPerRadPerKg = 0.0;
	double OwnLeadCarryDampingS = 0.0;
	double OwnLeadCarryMaxWeights = 0.0;
	double OwnLeadCarryMaxUpWeights = 0.0;
	double OwnLeadCarryMaxNmPerKg = 0.0;
	double OwnLeadScale = 0.0;
	double OwnLeadLayByStance = 0.0;
	double OwnLeadFeetOwn = 0.0;
	double OwnLeadStartBlendS = 0.0;
	double OwnLeadUnloadShare = 0.0;
	double OwnLeadUnloadFirst = 0.0;
	double OwnLeadLayPelvis = 0.0;
	double OwnLeadLegsOwn = 0.0;
	double OwnLeadTrunkUpright = 0.0;
	double OwnLeadLegsVelocityShare = 0.0;
	/** Time constant with which the strategies' turns follow what they are asked for: no target jumps. Seconds. */
	double ResponseS = 0.0;
	/**
	 * Leaning into a held push: under a steady force F at height h the body stands with its centre of mass
	 * F h / (m g) toward the force, so that its centre of pressure stays in the middle of its feet. At most
	 * this far. cm.
	 */
	double LeanMaxCm = 0.0;
	/**
	 * Stagger ends, back to standing, once the centre of mass has been over the support and the capture point
	 * within balance.recoverable_cm of it for this long (and no step is under way). Seconds.
	 */
	double RecoverS = 0.0;
	/**
	 * ...and only once the centre of mass moves no faster than this over the floor. A body that came out of its
	 * stagger at 0.7 m/s over a wide stance was caught by the assist's springs at full strength, and they threw it
	 * into the next stagger. m/s.
	 */
	double RecoverSpeedMps = 0.0;
	/**
	 * A staggering body that has come to rest (both feet down, no faster than balance.recover_speed_mps) with its
	 * centre of mass and its capture point outside the part of its soles that touches the floor, for this long,
	 * needs a step: at rest nothing brings the body back over its feet, and what keeps it up is the assist's torque
	 * on the pelvis. Without this rule such a body neither stepped (its capture point was within
	 * balance.recoverable_cm of its whole soles) nor stood (its centre of mass was not over its support), for good.
	 * 0 switches the rule off. Seconds.
	 */
	double RestStepS = 0.0;

	/**
	 * The recovery step. The foot is put where the capture point will be when it lands (it runs away from the
	 * other foot's sole by e^(omega t) over balance.step_time_s, which is also how long the swing takes), this
	 * much further along the way it runs, so that the body comes to rest over the new support. cm.
	 */
	double StepMarginCm = 0.0;
	/**
	 * Where that point would leave the capture point less than this far inside the new support (the hull of both
	 * soles), the foot goes to a point nearby that does (up to 15 cm along the capture point's way and across it),
	 * the nearest of them; 0 aims at the point alone. A capture point on the edge of the support cannot be brought
	 * back without another step. cm.
	 */
	double StepMarginGoalCm = 0.0;
	/** How high the swinging foot is lifted at the top of its arc. cm. */
	double StepLiftCm = 0.0;
	/**
	 * Share of the swing (0 to 1) by which the foot's point is over its target. The leg lags behind its point, and a
	 * point that came down along the whole way set the foot on the floor short of the target (40% short at 0.25 s for
	 * 30 to 50 cm).
	 */
	double StepOverShare = 0.0;
	/**
	 * Share of the swing (0 to 1) from which the foot's point comes down; it may be less than step_over_share, so that
	 * the foot comes down on a slant while it still travels. Coming down in the last fifth of a 0.25 s swing only, the
	 * foot met the floor at 1.7 m/s. A touch of the floor ends the swing from the earlier of the two.
	 */
	double StepDescentShare = 0.0;
	/**
	 * The swinging leg's muscles (hip, knee, ankle of that side) are this many times as stiff as the legs' group
	 * while the foot is in the air: at the group's stiffness the leg lagged its point by 10 to 20 cm. The swing
	 * starts from where the leg is, so the stronger muscles start with nothing to pull. Factor, at least 1.
	 */
	double SwingStiffnessScale = 0.0;
	/**
	 * The swinging leg's muscles' damping, as a factor on the legs' group (the damping follows the muscle's
	 * target, so it helps the leg keep up with its point rather than holding it back): at the group's 0.06 s the
	 * foot overshot its point by 4 to 5 cm. Factor.
	 */
	double SwingDampingScale = 0.0;
	/**
	 * The swinging leg's muscles' pose_velocity_share (see FSandboxMuscleTuning), eased in with the stiffness: its
	 * target is the swing's own smooth path, which the leg has to keep up with. 0..1.
	 */
	double SwingPoseVelocityShare = 0.0;
	/**
	 * The swing ends this far below the height the foot was planted at, so that the leg puts the foot down on the
	 * floor rather than next to it in the air; it goes on until the foot touches (twice its time at most). cm.
	 */
	double StepPressCm = 0.0;
	/**
	 * A foot that touches the floor once it is over its target (in the swing's way down) has landed. It may touch
	 * with its toe or an edge (the ankle cannot keep it level when the leg reaches back or out): its point is then
	 * let down from where the bone was at the touch to the planted height over this long, so that the sole comes
	 * down onto the floor and the leg does not push the body up. Seconds.
	 */
	double StepSettleS = 0.0;
	/** A step that keeps to its own side puts the foot's bone at least this far to that side of the other foot's. cm. */
	double StepWidthMinCm = 0.0;
	/**
	 * A step whose target lies past the other foot's line (owner's decision in part 4: the legs may cross) lands at
	 * least this far ahead of the other foot's bone, or behind it for a step that goes back, and its swing passes the
	 * other foot that far in front or behind: calves and feet collide. cm.
	 */
	double CrossOffsetCm = 0.0;
	/** Time over which a step's placement of the legs eases in, and a swinging leg's frame changes. Seconds. */
	double StepEaseS = 0.0;
	/**
	 * The jumps of a step put right, each by itself; 0 leaves it as it was, 1 (above 0.5) puts it right.
	 * LiftSmooth: at a lift the leg's frame goes over from the one the leg was last solved in (and not from the whole of
	 * the one it was on its way to), and the foot's level and its ankle's limit come in over StepEaseS.
	 * SettleSmooth: a foot that has landed settles from the height its leg was solved for, not from where its bone is.
	 * ReleaseSmooth: a leg let go as a fall begins goes back to the pose from the target it was solved for.
	 */
	double LiftSmooth = 0.0;
	double SettleSmooth = 0.0;
	/**
	 * AQ-20's part (C25's limit): 1 settles a landed foot from the higher of the height its bone touched at and the height its leg
	 * was solved for, so that a foot that touches the floor halfway through its swing does not have its leg's target dropped from the
	 * swing's height to the floor in a tick (a thigh kick at 1: the knee's target 29 degrees in a frame, 483 N*m); 0: from the bone's.
	 */
	double SettleFromHigher = 0.0;
	/** With settle_from_higher: the most a landed foot's target drops at its landing, cm; the rest it settles over step_settle_s. */
	double SettleDropMostCm = 0.0;
	double ReleaseSmooth = 0.0;
	/**
	 * A step of a tilted body eases in over its pelvis's tilt divided by this, when that is longer than StepEaseS: the
	 * swing leg's placement goes from the stance's frame to the body's own, which turns its targets by about the tilt.
	 * 0: every step over StepEaseS. Degrees a second.
	 */
	double StepEaseTiltDegPerS = 0.0;
	/**
	 * AQ-20's part (C25's limit): a step eases in over the swing knee's change between the two frames divided by this, when that
	 * is longer: a body going down over its feet has its swing foot's point out of the leg's reach in its own frame, within it in
	 * the stance's, and the knee's target straightened 40 degrees in a frame as the ease ended. 0: off. Degrees a second.
	 */
	double StepEaseKneeDegPerS = 0.0;
	/**
	 * How fast a recovery step aimed anew in the air may move its target: the foot's point follows the target, and an aim
	 * that moved by 21 cm in a tick (a push that had been held let go, and the capture point lost its share at once) took
	 * the foot and the leg's targets with it in one frame. 0: no bound. Centimetres a second.
	 */
	double ReaimMaxCmPerS = 0.0;
	/** Time over which the swinging leg's own strength goes once it has landed; 0: at once. Seconds. */
	double LandEaseS = 0.0;
	/** Time over which the muscles go from the strengths of the state before to those of a fall as it begins; 0: at once. Seconds. */
	double FallEaseS = 0.0;
	/**
	 * While a foot swings, the leg that carries the body is solved with the pelvis upright and at its standing
	 * height, and this far (0 to 1) from its anchor toward where it is over the floor: 0 holds the body back
	 * toward the old support, 1 lets it travel over the stance foot toward the step.
	 */
	double StanceFollow = 0.0;
	/**
	 * The legs of planted feet are solved with the pelvis no higher than lets each reach its foot with the leg
	 * at most this share of its full length (hip to ankle): in a wide stance the pelvis is held lower than
	 * standing, so that no leg is asked for more than it has and lifts its foot off the floor. 0 to 1.
	 */
	double LegExtensionMax = 0.0;
	/**
	 * A step asked for while the body stands (not a recovery step) first moves the weight onto the other foot:
	 * the pelvis's goal in the legs' upright frames goes this share (0 to 1) of the way sideways from the middle
	 * of the feet to the stance foot (sideways and, from a stance with one foot ahead, forward or back too), and
	 * stays there until the swinging foot is down; then it goes over to the new support with the anchors.
	 */
	double StepShiftShare = 0.0;
	/** The foot lifts once the capture point is within this distance of the stance sole (or inside it). cm. */
	double StepShiftReadyCm = 0.0;
	/** Lag of that shift, in and out (out after the step has landed). Seconds. */
	double StepShiftS = 0.0;
	/** The foot lifts after this long of shifting even if the capture point is not where it should be yet. Seconds. */
	double StepShiftMaxS = 0.0;
	/**
	 * The anchors glide to a new support no faster than keeps the capture point of a body pulled along (its speed
	 * over omega ahead of it) within this share (0 to 1) of the way from the glide's end to the edge of the
	 * support, along the glide; such a glide takes longer than balance.anchor_follow_s. After a step of 25 cm
	 * back, a half-second glide put the capture point outside the new support. 0: no limit.
	 */
	double AnchorRoomShare = 0.0;
	/**
	 * Decision 201 (1 or 0): for the glide that ends a get-up, that room is taken from the soles of the feet that carry weight (when
	 * one does); every other glide as before. 0: from both soles,
	 * where they lie: a body that had got up on one foot, the other in the air, glided over the middle of both in 0.6 s, out of its
	 * one foot's support, and stepped.
	 */
	double GlideLoadedSoles = 0.0;
	/** How long the swing of a step asked for takes (a recovery step's takes balance.step_time_s). Seconds. */
	double StepAskedTimeS = 0.0;
	/**
	 * Lag of the pelvis's height in the legs' upright frames as it follows what the planted legs (and the swinging
	 * one, as it travels over) need to reach their feet; down and up alike. Seconds.
	 */
	double LowerS = 0.0;
	/**
	 * The legs' frames are lowered no further than this, and only this much of a pelvis below its standing height is
	 * the posture's own and not a fall. A leg of 81 cm reaches 46 cm to the side of its hip with the pelvis 15 cm
	 * down; a stance that needs more is no stance. (Unbounded, a body that had sprawled with its feet 80 cm apart was
	 * lowered by 42 cm, never counted as fallen, and its legs went on swinging until the solver blew up.) cm.
	 */
	double LowerMaxCm = 0.0;
	/**
	 * A step across the other foot lands no further past it (bone to bone, sideways) than this: the first of two
	 * steps, after which the other foot steps out. cm.
	 */
	double CrossPastCm = 0.0;
	/**
	 * In a stagger the planted legs are solved for a pelvis behind where it would be (balance.stance_follow of the way
	 * from its anchor to where it is) by the body's speed times this: they brake it in proportion to its speed. s.
	 */
	double StaggerDampingS = 0.0;
	/**
	 * After recovery steps, once the body has stood still this long, a foot steps back to its place beside the other
	 * (0: the feet stay where the steps put them). Seconds.
	 */
	double RegroupWaitS = 0.0;
	/** Feet within this of their stance are left alone. cm. */
	double RegroupToleranceCm = 0.0;
	/**
	 * L2 (decision 96): a blow into the upper trunk asks for one step the way of the push while the capture point is still
	 * inside the support (above 0.5; 0: a body steps only when a step is needed). A blow is the level part of one contact's
	 * sum, of ChosenStepFromNs or more, on the trunk above ChosenStepAbove of the line from the pelvis to the neck; or of
	 * ChosenStepHeadFromNs or more on the head from the front (0: the head asks for none). N*s, a share.
	 */
	double ChosenStep = 0.0;
	double ChosenStepFromNs = 0.0;
	double ChosenStepHeadFromNs = 0.0;
	double ChosenStepAbove = 0.0;
	/** The chosen step is at least this long along the push for every N*s of the blow, and at least ChosenStepMinCm. cm per N*s, cm. */
	double ChosenStepCmPerNs = 0.0;
	double ChosenStepMinCm = 0.0;
	/** A chosen step's foot lifts once the weight is over the other foot (step_shift_ready_cm), or after this long. s. */
	double ChosenStepShiftMaxS = 0.0;
	/** While a chosen step's foot travels, the pelvis's goal goes the way of the step by this share of its length (0: the body stays where the blow left it). */
	double ChosenStepCarry = 0.0;
	/**
	 * From the stagger of a chosen step until its foot lands, the planted legs brake the body by this share of
	 * stagger_damping_s, and pull it back toward the stance it stood in by this share of what stance_follow leaves
	 * (1, 1: as every stagger; 0, 0: the body goes with the push and the step's landing is what stops it). Shares.
	 */
	double ChosenStepBrake = 0.0;
	double ChosenStepHold = 0.0;
	/** After a chosen step or a quick follow lands, the pull back toward the stance returns from chosen_step_hold to whole over this long (0: at once). s. */
	double ChosenStepHoldBackS = 0.0;
	/**
	 * The quick follow's place along the body's travel: 0, beside the foot that stepped; 1, as far as a recovery step to where
	 * the capture point will be when it lands, when that is further on (a share of the way between the two). Share.
	 */
	double FollowQuickCatch = 0.0;
	/** The quick follow only for a body the push still carries: going the way the first foot stepped at this speed or more as that foot lands. m/s. */
	double FollowQuickCarriedMps = 0.0;
	/** The quick follow that catches is set down across the stance within this of the stance's width from the first foot. cm. */
	double FollowQuickWidthCm = 0.0;
	/** ...and along the stance no further ahead of the first foot or behind it than this: the catch ends with the feet even. cm. */
	double FollowQuickForeAftCm = 0.0;
	/** A slow follow after a chosen step shifts the weight for this long at least before its foot lifts. s. */
	double FollowShiftMinS = 0.0;
	/** 1: a blow that chooses a step while the body staggers from a chosen step, no foot in the air, is answered by a step of its own (decision 124). */
	double ChosenStepAgain = 0.0;
	/**
	 * R4, the legs (C29, FR-45; window 8): a body led by a pull. A standing body that the holds pull level with this much force or
	 * more for LedWaitS is led: it asks for a chosen step the pull's way, at least LedStepCm long, whenever no step is under way,
	 * waiting or needed, and keeps LedLeanShare of its lean against the pull. 0: never, bit for bit. N, s, cm, share.
	 */
	double LedFromN = 0.0;
	double LedWaitS = 0.0;
	double LedStepCm = 0.0;
	double LedLeanShare = 0.0;
	/**
	 * R4, the legs (window 8): 1 places every leg's knee about its anatomical axis (the reference pose's hinge carried by the thigh), so
	 * that a stance leg whose pose bends the knee to the side does not turn its thigh's target over from frame to frame. 0: as before.
	 */
	double LegAnatomicHinge = 0.0;
	/**
	 * Audit 10's T16: 1 holds a placed arm's shoulder or elbow whose twist is asked beyond its range at the end of the range it was held
	 * at in the frame before, where the nearer end changes over as the asked twist passes the turn opposite the range's middle (an upper
	 * arm's target turned 160 degrees in one frame under a palm on the head). 2: the arc beyond the range laid over the range, end to
	 * end and backward, so that the held twist follows the asked one with no step (decision 446). 3: 2 for a body that lies or gets up,
	 * 0 otherwise (a falling body's catch keeps the nearer end). 0: the nearer end, as before.
	 */
	double ArmTwistHold = 0.0;
	/**
	 * AQ-20's part (decision 579): a placed arm's shoulder, asked to turn from the pose to a solution nearly half a turn away, turned
	 * by the way whose middle is nearer the joint's reference, chosen once as the blend begins. 0: by the shorter way, whose side the
	 * sign of a product near nothing chose (a palm laid on the face of a body on its back: the arm caught 40 cm off in one of two runs).
	 */
	double ArmBlendByReference = 0.0;
	/** After a stagger the anchors of pelvis, chest and head glide over the new support in this long, whatever room it leaves (0: as every glide). s. */
	double SettleFollowS = 0.0;
	/**
	 * 1: the chosen step's sum counts the whole of what a new contact brings in its first window (thresholds.flinch_window_s),
	 * its pressure too: a shove of 30 N*s spread over a tenth of a second is stepped off as a blow of 30 is. 0: the hit alone,
	 * what each frame brings beyond the pressure felt so far (a shove of 30 N*s over 0.1 s is then a hit of 6).
	 */
	double ChosenStepPush = 0.0;
	/** How long after the blow the chosen step is begun: the time in which a step that is needed is decided (decision_s and a tick or two), so that the needed one comes first. s. */
	double ChosenStepWaitS = 0.0;
	/**
	 * Which foot makes the first step of a stagger when the two would do alike and the capture point runs straight ahead
	 * or back: 0 the one that carries less, 1 the left, 2 the right.
	 */
	double StraightStepFoot = 0.0;
	/**
	 * L2 (decision 97): after the last step of a stagger the other foot follows the one that stepped and stands beside it
	 * at the stance's width, so that the body stays where it went (above 0.5; 0: the feet are brought together by
	 * regroup_wait_s's step, by the foot whose move leaves the stance nearer the body). FollowWaitS after the landing, once
	 * no step is needed. s.
	 */
	double FollowStep = 0.0;
	double FollowWaitS = 0.0;
	/**
	 * The quick follow: for FollowQuickS after a follow is due, the other foot lifts at once, with no weight shift, and
	 * swings in step_time_s to beside the foot that stepped, if the capture point will be FollowQuickMarginCm inside the
	 * support that gives when it lands; after that time the follow is made the slow way, with its weight shift
	 * (0: always the slow way). s, cm.
	 */
	double FollowQuickS = 0.0;
	double FollowQuickMarginCm = 0.0;
	/** How long the swing of a follow made the slow way takes (a regrouping step's is step_asked_time_s). s. */
	double FollowTimeS = 0.0;
	/** A follow's regroup_shift_gain_per_s: how fast the pelvis's goal goes on moving while the capture point is not over the foot that stepped. 1/s. */
	double FollowShiftGainPerS = 0.0;
	/**
	 * L2 (decision 97): a regrouping step is allowed whenever an upright body's feet rest off their stance, whatever it
	 * came from (above 0.5; 0: only after a stagger's steps or a get-up); a regrouping step that waits for its weight shift
	 * is given up when a step is needed; and none is asked for while the world other than the floor under the feet, or a
	 * thing, presses on the body with RegroupHeldN or more (0: not looked at). N.
	 */
	double RegroupAlways = 0.0;
	double RegroupHeldN = 0.0;
	/**
	 * L2 (decision 97): a leg struck from the front or from behind with LegStepFromNs or more (the level part of one
	 * contact's sum) makes the first step of the stagger that follows within half a second, if it can (above 0.5; 0: the
	 * foot is chosen as for any step). N*s.
	 */
	double LegStep = 0.0;
	double LegStepFromNs = 0.0;
	/** At most this many regrouping steps after one loss of balance. */
	double RegroupMaxSteps = 0.0;
	/**
	 * Before a regrouping step the body goes to the stance foot: to the middle of its sole, less this share of the way
	 * from there to the middle of the sole the other foot will stand on (0 the middle of the stance sole, 0.5 the
	 * middle of the stance to come).
	 */
	double RegroupInsideShare = 0.0;
	/**
	 * R4 (decisions 127 and 150's bound): regroup_inside_share for a regrouping step within life.regroup_soon_within_s of a needed
	 * step's landing (0: regroup_inside_share, as before, bit for bit). Held over the stance foot's middle, a body that the needed step had left
	 * moving out over that foot's edge was carried on past it, the following foot hung a centimetre over the floor for a
	 * second, and a third and a fourth step came. (For every regrouping step, a body held or kicked while it stood stood on
	 * askew to the end, five scenarios of the suite.)
	 */
	double RegroupInsideAfterStep = 0.0;
	/**
	 * R4: regroup_inside_after_step only after a needed step whose capture point came down within this many cm inside the support's
	 * edge, or outside it, a narrow catch (a step that caught the body with 7 cm to spare and a following foot 0.5 s later, regrouped further in,
	 * left the feet askew by 2.4 cm, legs_kick_ankle_back_gathers). 0: after any needed step.
	 */
	double RegroupInsideMarginCm = 0.0;
	/**
	 * R4, a switch: a regrouping step's foot that has come to the end of its swing without touching the floor is set down where it
	 * is once the body needs a step, so that the step can be made (kick_47_inside_70: the following foot hung a centimetre over the
	 * floor for a second while the capture point went 25 cm outside). 0: it waits for twice its swing's time, as before.
	 */
	double RegroupLandWhenNeeded = 0.0;
	/**
	 * The pelvis's goal is moved beyond that point by the distance the capture point still has to go times this...
	 */
	double RegroupLeadGain = 0.0;
	/** ...plus that distance times this for every second it stays, per second... */
	double RegroupShiftGainPerS = 0.0;
	/** ...by no more than this. cm. */
	double RegroupLeadMaxCm = 0.0;
	/**
	 * The foot of a regrouping step lifts when the capture point, where it will be as the foot lands, is this far
	 * inside the support the step gives. cm.
	 */
	double RegroupMarginCm = 0.0;
	/** A regrouping step whose weight shift has not got that far by then is given up. Seconds. */
	double RegroupShiftMaxS = 0.0;
	/**
	 * The arms join the fight for balance (poses.balance_*) once the capture point is further than ArmDeadCm from where
	 * the body stands, in full at ArmFullCm; what is asked of them follows with a lag of ArmResponseS. Quiet standing
	 * and the idle's sway stay inside the dead zone. ArmFullCm at or below ArmDeadCm: the arms take no part.
	 */
	double ArmDeadCm = 0.0;
	double ArmFullCm = 0.0;
	double ArmResponseS = 0.0;
};

/** How the body reacts to a hit. */
struct FSandboxReactionTuning
{
	/** Stiffness of the hit region's muscles at the moment of a hit, as a fraction of normal. 0..1. */
	double FlinchWeakening = 0.0;
	/** Time over which those muscles come back to full strength, which is also how long a flinch lasts. Seconds. */
	double FlinchRecoveryS = 0.0;
	/**
	 * A hit of this impulse puts the flinch's pose offset on at full weight (poses.flinch, and the struck
	 * body giving way); a smaller one in proportion. The offset fades out over the flinch. N*s.
	 */
	double FlinchPoseFullNs = 0.0;
	/** How far the struck body's joint gives way along the hit at full weight. Degrees. */
	double FlinchGiveDeg = 0.0;
	/**
	 * Doubling over. A hit from the front into the belly or the solar plexus that brings this much, N*s, beyond
	 * what was pressing already, makes an upright body double over: poses.double_over comes in over
	 * DoubleOverInS, is held until DoubleOverS after the hit and goes out over DoubleOverOutS, by its own clock
	 * whatever the body's state. 0: the body does not double over.
	 */
	double DoubleOverNs = 0.0;
	double DoubleOverS = 0.0;
	double DoubleOverInS = 0.0;
	double DoubleOverOutS = 0.0;
	/**
	 * The belly, as a stretch of the line from the pelvis's joint to the neck's: a hit whose point lies between
	 * these two shares of it (0 the pelvis, 1 the base of the neck) is one into the belly or the solar plexus.
	 */
	double DoubleOverFrom = 0.0;
	double DoubleOverTo = 0.0;
	/**
	 * A knockdown. A hit on the head that brings this much, N*s, beyond what was pressing already, summed over
	 * one contact, takes the legs from under an upright body: it falls, as it falls when its posture gives
	 * way, and gets up again as after any fall. A kick does it, a punch below reactions.knockdown_head_from_mps does not. 0: never.
	 */
	double KnockdownHeadNs = 0.0;
	/**
	 * After a hit felt while standing, the body moves by mechanics alone for this long (N4): the flinch and its weakening,
	 * a doubling over, the balance strategies' new goals and a decision to step wait for it; a fall by the posture does not.
	 * 0: all at once, as before. Seconds.
	 */
	double ReflexDelayS = 0.0;
	/**
	 * L2 (FR-64): a blow from behind at a knee, within KneeGiveReachCm of the knee's height on the thigh or the shin, of
	 * KneeGiveFromNs or more in one contact, makes that leg give (above 0.5; 0: a leg is struck as any other part). The
	 * hip's and the knee's muscles of that leg drop to KneeGiveWeakening of their strength and come back in a straight
	 * line over KneeGiveS times the blow over KneeGiveFullNs (at most 1): a light blow for a moment, a hard one for long.
	 * What the body does then is its weight's: a dip, a step, or a fall when the pelvis sinks. N*s, cm, s, a share.
	 */
	double KneeGive = 0.0;
	/**
	 * L4, on the floor (decision 101; the owner, of a body struck lying and covered: "the head seems not to move", "the body
	 * should react to the blow somehow"): above 0.5 a body that lies feels a hit as a standing one does in a flinch: the struck
	 * group's muscles drop to FlinchWeakening of their strength, a cover's among them, and come back over FlinchRecoveryS, and the
	 * struck part's joint gives along the hit by FlinchGiveDeg. 0: a lying body has no flinch at all.
	 */
	double LyingFlinch = 0.0;
	/**
	 * L4's half while getting up (decision 101: the head struck while it rises "seems not to move"): 1: a body that goes down from an
	 * attempt it gave up (to cover itself, afraid, or offering a hand) feels a hit as a lying one does with LyingFlinch: the struck
	 * group weakens and the struck part gives along the hit (a body that gets up has a flinch of its own already). 0: only a lying body.
	 */
	double RisingFlinch = 0.0;
	double KneeGiveFromNs = 0.0;
	double KneeGiveFullNs = 0.0;
	double KneeGiveReachCm = 0.0;
	double KneeGiveS = 0.0;
	double KneeGiveWeakening = 0.0;
	/**
	 * Decision 441 (the owner's word on decision 116: "a kick under the knee bends the knee"): the share of knee_give's weakening that
	 * the hip of the struck leg takes as well. 1: the hip as weak as the knee, as before (a thigh that holds nothing lets the struck
	 * foot swing forward); below it the hip keeps that much of its strength and the knee folds with the foot on the floor.
	 */
	double KneeGiveHip = 0.0;
	/**
	 * Decision 441: the struck leg's knee asked to bend this far while it gives, the hip half as far, both fading as its strength
	 * comes back (knee_give_s): the knee folds with the foot on the floor. Degrees; 0: no bend asked for, as before.
	 */
	double KneeGiveBendDeg = 0.0;
	/**
	 * L2, with balance.chosen_step (the owner, 29 November 2026): a second blow that would ask for a chosen step (the upper
	 * trunk, or the face from the front), landing while the body staggers and within this long of the first, fells it
	 * (0: never by this rule). s.
	 */
	double SecondBlowWithinS = 0.0;
	/** With KneeGive: such a blow of this much or more in one contact fells the body, as knockdown_head_ns does for the head (0: never by this rule). N*s. */
	double KneeFellFromNs = 0.0;
	/**
	 * FR-46 (window 8): a lower leg (the calf or the foot) struck from a side, within 30 degrees of across the trunk, by one blow's sum of
	 * at least SweepFellFromNs while its foot carries SweepLoadShare of the body's weight or more, is swept from under the body: it falls,
	 * as FR-64's knee from behind does. 0: never, bit for bit. N*s, share.
	 */
	double SweepFellFromNs = 0.0;
	double SweepLoadShare = 0.0;
	/**
	 * FR-46 by the kick's speed (window 8): the same sweep when the thing that strikes the lower leg comes at it at this speed or faster
	 * (along the push it gives, as decision 199 judges a hit), whatever its sum: the player's foot pushes through the leg and its sum does
	 * not tell a weak kick from a strong one. Needs reactions.hit_by_speed (it is what sees the thing come). 0: never. m/s.
	 */
	double SweepFellFromMps = 0.0;
	/**
	 * A knockdown by the fist's speed (the owner's yes of 2 December 2026, after decision 238: a punch at the head knocked the body down
	 * only where it landed exactly, 9 m/s at one spot and not 10 m/s, since the sum a fist brings onto the head does not grow with its
	 * speed, as the foot's did not on the leg before decision 231): a hit on the head of an upright body knocks it down, as
	 * knockdown_head_ns does, when the thing came at the head this fast or faster (along the push it gives, as reactions.hit_by_speed
	 * judges a hit, which it needs) and brought at least a flinch's sum. 0: never by this rule. m/s.
	 */
	double KnockdownHeadFromMps = 0.0;
	/**
	 * A sharp blow on the trunk (decision 474's sheet, 7 December 2026: a stick of 0.8 kg at 10 to 12 m/s brings 5 to 9 N*s into the
	 * belly or the shoulder, a hit told and hardly answered; a person bends from the pain of it, not from its push): a contact on the
	 * pelvis, spine_02 or spine_04 that came this fast or faster (along the push it gives, as reactions.hit_by_speed judges a hit, which it
	 * needs) is felt by every reaction as a hit of at least sharp_ns graded to sharp_full_mps. Nothing of the physics changes: only the
	 * sum the reactions read. 0: off (5 since decision 475). m/s.
	 */
	double SharpFromMps = 0.0;
	/** The speed from which a sharp blow is felt as a whole sharp_ns, m/s (above sharp_from_mps). */
	double SharpFullMps = 0.0;
	/** The least sum a sharp blow on the trunk is felt as at sharp_full_mps and faster, N*s. */
	double SharpNs = 0.0;
	/**
	 * Decision 501 (the owner's words of 8 December 2026: things thrown with force hurt): a thing with weight (a thrown or
	 * swung prop; not a hand, whose gravity is off) that comes at the head faster than sharp_head_from_mps is felt by every reaction as a
	 * hit of at least this many N*s, graded from sharp_head_from_mps to sharp_head_full_mps as the trunk's sharp_ns: a light thing at
	 * speed gives the head little impulse (a box of 0.5 kg at 6.8 m/s gave it 3 N*s, under a flinch). The speed is the thing's along the
	 * push it gives (a bat thrown at 8 m/s, turning, meets the head at 4 to 6.5). Only the sum the reactions read. 0: off, as before.
	 */
	double SharpHeadThingNs = 0.0;
	/** The speed (m/s) from which, and to which, a thing's blow on the head is graded (decision 501). */
	double SharpHeadFromMps = 0.0;
	double SharpHeadFullMps = 0.0;
	/**
	 * Decision 507: a thing with weight that comes at a leg (a thigh, a lower leg, a foot) fast is felt by the reactions as a hit of at
	 * least this (N*s), graded by its speed from SharpLegFromMps to SharpLegFullMps, as the head's of decision 501; what the body is
	 * pushed by stays what the contact gave (a bat thrown at the shins met them at 6 to 8 m/s with 0.6 to 2.9 N*s: under a flinch's 5,
	 * so the body did not notice it). 0: off.
	 */
	double SharpLegThingNs = 0.0;
	double SharpLegFromMps = 0.0;
	double SharpLegFullMps = 0.0;
	/**
	 * Decision 515: a thing with weight that no hand holds (a thrown one; a hand that holds a thing tags it "SandboxHeld", and a held
	 * thing keeps the fist's rule, as decision 506 keeps it for the head) and that comes at the trunk fast is felt by the reactions as a hit of at least this (N*s), graded by its
	 * speed over SharpFromMps to SharpFullMps, instead of the fist's SharpNs (decision 475); what the body is pushed by stays what the
	 * contact gave. A bat thrown at 8 m/s brought 1.9 N*s to a body getting up and was felt as 45, which gave the attempt up; the same bat
	 * at the head is felt as SharpHeadThingNs. 0: off, a thing on the trunk felt as a fist.
	 */
	double SharpTrunkThingNs = 0.0;
	/**
	 * Decision 519: a thing with weight that no hand holds (no SandboxHeld tag) and comes at an arm fast is felt by the reactions as a
	 * hit of at least this (N*s), graded by its speed from SharpArmFromMps to SharpArmFullMps, as a leg's of decision 507; what the body
	 * is pushed by stays what the contact gave (a bat thrown at the chest met a raised hand at 6.5 m/s with 2.0 N*s and was not
	 * noticed). 0: off.
	 */
	double SharpArmThingNs = 0.0;
	/**
	 * Decision 520: a light thing (under FellBySpeedMinKg) that no hand drives (decision 506's share) and comes at the trunk fast is felt
	 * by the reactions as a hit of at least this (N*s), graded over SharpFromMps to SharpFullMps, instead of the fist's SharpNs (the light
	 * box at the belly at 9 m/s gave 5 N*s and was felt as 44: the body doubled over). Before SharpTrunkThingNs. 0: off.
	 */
	double SharpTrunkLightNs = 0.0;
	double SharpArmFromMps = 0.0;
	double SharpArmFullMps = 0.0;
	/**
	 * Decision 504: a thing with weight lighter than this (kg) fells neither the head (knockdown_head_from_mps) nor a loaded lower leg
	 * (sweep_fell_from_mps) by how fast it came, only by its sum: those rules were made for a fist and a foot, with an arm or a leg
	 * behind them, whose sum does not grow with their speed; a light free thing brings only its own momentum (a cardboard box of 0.5 kg
	 * thrown at 9 m/s felled the body by the head's 8 m/s with 4.5 N*s, and at 14 m/s swept a leg with 5). 0: any thing, as before.
	 */
	double FellBySpeedMinKg = 0.0;
	/**
	 * Decision 506: a light thing (FellBySpeedMinKg) whose blow, summed over the flinch's window, is more than this share of its own
	 * momentum (its mass by the speed it came at) has something behind it, a hand that holds it, and keeps the rules of speed: a free
	 * thing can give at most its momentum and its bounce (a box of 0.5 kg thrown at the face at 10.4 m/s gave 3.3 N*s; the same box
	 * held and driven at 12.7 m/s gave 15.4). 0: every light thing, held or free, as decision 504 had it.
	 */
	double FellBySpeedDrivenShare = 0.0;
	/**
	 * Decision 501: 1: the knockdown by speed (knockdown_head_from_mps) is by a hand's speed only, and a thing with weight fells the
	 * body by what it is felt as (knockdown_head_ns): the rule by speed was made because a fist's sum does not grow with its speed, and
	 * a free thing's impulse does. 0: by any thing's speed, as before.
	 */
	double KnockdownHeadSpeedHandsOnly = 0.0;
	/**
	 * The head held steady while upright (the owner on decision 229's film 7, 2 December 2026: "the head wobbles a lot" in a calm step
	 * to the side): the head swung on its two joints as on a loose spring, the chest itself turning little (decision 234). While the body
	 * is upright, not getting up, not braced and not struck within head_steady_after_hit_s, the neck's damping is this many times its
	 * level's, as a person's neck holds the head in a step; on a hit it is the level's at once (the head is thrown by a blow, and the
	 * blow's sum on the head, which decides a knockdown, is as before). 1 off.
	 */
	double HeadSteadyDamping = 0.0;
	double HeadSteadyAfterHitS = 0.0;
	/**
	 * What the body feels is split in two: pressure, the felt force smoothed over this time, and the hit, the
	 * impulse beyond that pressure. Only a hit makes the body flinch, so a hand held against it is felt once,
	 * as it lands, and not again for as long as it presses. Seconds.
	 */
	double PressureS = 0.0;
	/**
	 * A force felt in every frame for this long is a held push, which the body leans into. A shove over in a
	 * tenth of a second is not one: its momentum is in the capture point already. Seconds.
	 */
	double HeldPushS = 0.0;
	/**
	 * A thing with mass as support (M4 part 4; 1 or 0). With it, a simulated body that pushes up on a part of
	 * the character is what the character stands or lies on, as the floor is: it goes to the sense of balance
	 * and is not felt as a hit or a press: one that has a weight of its own (a hand has none) and does not itself come
	 * up faster than ThingSupportMaxUpMps where it touches. Anything from the side or from above is felt as before.
	 */
	double ThingSupport = 0.0;
	/** Above 0.5 a hold is felt as a held push is: the body leans into it, steps for it and, while getting up, is pressed by it. */
	double HoldFelt = 0.0;
	double ThingSupportMaxUpMps = 0.0;
	/**
	 * Decision 199 (1 or 0): a hit is judged by the speed of what comes at the body. Of a contact with a simulated thing, the share
	 * of its impulse that the thing brought coming at the body slower than HitNoneMps (its velocity as the step began, along the
	 * push it gives) is a press and no hit; from HitFullMps it is all hit, graded between. A body that runs into a still hand, or a
	 * thing that rests on it, is pressed and not struck. What the thing's speed is not known of (a scripted impulse, a thing that
	 * was not within HitSeenMarginCm of the body's bounds as the step began) is all hit, as before.
	 */
	double HitBySpeed = 0.0;
	double HitNoneMps = 0.0;
	double HitFullMps = 0.0;
	double HitSeenMarginCm = 0.0;
};

/**
 * Joints a pose can turn, by the name of their child bone (MetaHuman and UE5 mannequin naming). The order is
 * the order of FSandboxPose::Joints.
 */
constexpr int32 SandboxPoseJointCount = 17;
extern SANDBOXBODY_API const TCHAR* const SandboxPoseJoints[SandboxPoseJointCount];

/**
 * How far one joint is turned from the reference pose, in the joint's own anatomical axes as the physics
 * asset's spec defines them (Specs/README.md, "Joints"): swing1 about swing1_axis, swing2 about the third
 * axis, twist about the limb. A positive angle turns the child body the way the spec's limits count it, and
 * the same angles on a mirrored joint give the mirror-image motion. Degrees. All three 0 is the reference pose.
 */
struct FSandboxPoseAngles
{
	double Swing1Deg = 0.0;
	double Swing2Deg = 0.0;
	double TwistDeg = 0.0;

	bool IsZero() const { return Swing1Deg == 0.0 && Swing2Deg == 0.0 && TwistDeg == 0.0; }
};

/** A whole-body target pose, joint by joint ("poses.stance.thigh_l.swing1_deg"). */
struct FSandboxPose
{
	FSandboxPoseAngles Joints[SandboxPoseJointCount];
};

/** A pose of one hand's fingers, counted from the reference pose, in which the hand is open ("poses.fingers.<pose>.*"). Both hands alike. */
struct FSandboxFingerPose
{
	/** How far each finger is bent toward the palm, over its three joints together: thumb, index, middle, ring, pinky. Degrees. */
	double CurlDeg[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
	/** How far the fingers part from the middle one (the index by this, the others in proportion); negative closes them. Degrees. */
	double SpreadDeg = 0.0;

	bool IsZero() const { return CurlDeg[0] == 0.0 && CurlDeg[1] == 0.0 && CurlDeg[2] == 0.0 && CurlDeg[3] == 0.0 && CurlDeg[4] == 0.0 && SpreadDeg == 0.0; }
};

/**
 * Poses of the fingers ("poses.fingers.*"): which is asked for follows what the body does. The fingers have no bodies:
 * a pose of them moves nothing and is for the eye.
 */
struct FSandboxFingerTuning
{
	/** How much of the poses the fingers take, 0 (they stay as modelled) to 1. */
	double Weight = 0.0;
	/** Time in which the fingers go from one pose to another, eased. Seconds. */
	double BlendS = 0.0;
	/** Relaxed: standing, lying. */
	FSandboxFingerPose Rest;
	/** A closed hand; half of it while the body flinches or staggers. */
	FSandboxFingerPose Fist;
	/** Falling: spread, for the floor. */
	FSandboxFingerPose Splayed;
	/** A hand that the world pushes on (the floor under it, as the body gets up): flat. */
	FSandboxFingerPose Flat;
};

/** The poses the body is asked to hold, and how it goes from one to the next. */
struct FSandboxPoseTuning
{
	/** Time over which the target goes from one pose to the next, eased in and out. Seconds. */
	double BlendS = 0.0;
	/** The fingers. */
	FSandboxFingerTuning Fingers;
	/** Standing. All zero is the reference pose the body held before it had poses. */
	FSandboxPose Stance;
	/**
	 * Added on top of the pose while the body flinches, at full weight for a hit of
	 * reactions.flinch_pose_full_ns: the shoulders rise and the head draws in.
	 */
	FSandboxPose Flinch;
	/**
	 * Added on top of the pose while the body is doubled over (reactions.double_over_*): the trunk bends
	 * forward, the head goes down, the forearms come in front of the belly.
	 */
	FSandboxPose DoubleOver;
	/**
	 * What a body that falls does with itself, by the way it goes down: backward it sits down and curls up with the
	 * chin on the chest and the hands behind it; forward the hands go out in front and the knees bend; sideways
	 * (written for a fall to the left; a fall to the right uses the mirror image) the arm of that side reaches for
	 * the floor. Held with the falling state's muscles, and kept, with the lying state's, once the body lies.
	 * (Without them the falling body kept the standing pose and went over like a plank.)
	 */
	FSandboxPose FallBack;
	/** Decision 540 (fall.knockout_back): the fall of a knockdown by a blow at the face from ahead, in place of FallBack while it falls. */
	FSandboxPose FallKnockout;
	FSandboxPose FallForward;
	FSandboxPose FallSide;
	/** Time over which the target goes from the pose held to the pose of the fall. Seconds. */
	double FallBlendS = 0.0;
	/**
	 * What the arms do while the body fights for its balance, added on top of the pose in proportion to how far the
	 * capture point is from where the body stands (balance.arm_*): going over backward the arms come forward and up,
	 * going over forward they go back and out, going over to the left (written for the left; to the right uses the
	 * mirror image) the far arm goes up and out. An arm thrown the way the body tips turns the trunk back the other
	 * way, and its weight ends up on the side the body has to come back to.
	 */
	FSandboxPose BalanceBack;
	FSandboxPose BalanceForward;
	FSandboxPose BalanceSide;
	/**
	 * R2, step 9 (getup.roll): what a body lying on its left side does to roll onto its back or its front, the upper arm and leg
	 * thrown the way it rolls and the trunk turned after them; mirrored for a body on its right side. The pose itself, not added on top.
	 */
	FSandboxPose RollToBack;
	FSandboxPose RollToFront;
	/**
	 * L6 again (decision 193, getup.roll_staged): the roll a person makes, for a body on its left side: onto the front the upper
	 * hand's palm before the chest and the upper knee forward on the floor, the trunk turned over them; onto the back the same
	 * backward. Used instead of RollToFront and RollToBack while getup.roll_staged is 1.
	 */
	FSandboxPose RollFrontSupport;
	FSandboxPose RollBackSupport;
	/**
	 * Decision 384 (getup.turn_front): the turn of a body on its back over its left side onto its front, in stages, each the pose
	 * itself (mirrored for a turn over the right side): gathered on the back (the far knee up with its foot on the floor, the far
	 * arm across the chest), the push of that foot that lifts the far hip (the body comes onto its side), over (the far knee
	 * and hand to the floor in front, the trunk turned after them), and settled on the front (the legs straight, the hands by the
	 * shoulders: what the clip from the front begins with).
	 */
	FSandboxPose TurnGather;
	FSandboxPose TurnPush;
	FSandboxPose TurnOver;
	FSandboxPose TurnSettle;
	/**
	 * R3 (docs/recon/r3_plan.md): the curl of a body that has no time to catch its fall (item d: the pose itself, the knees and the
	 * arms in, the back rounded, the chin in); and, laid on top of the fall's pose, sitting down going backward and turning toward a
	 * side (item e; the turn written for the left, mirrored for the right).
	 */
	FSandboxPose FallCurl;
	FSandboxPose FallSit;
	FSandboxPose FallTurn;
	/** fall.crouch: laid on top of the cover's pose in a fall from a crouch after an attempt given up (the back rounded, the chin in, the hips and knees folded). */
	FSandboxPose FallCrouch;
	/**
	 * R10, step 5 (behaviour.stay_down): a body that lies and stays down while the player stands over it covers its head: both forearms
	 * over the face and the head, the knees drawn up, the chin in. The pose itself, not added on top.
	 */
	FSandboxPose ProtectHead;
	/**
	 * R10, step 6 (behaviour.protect): the covers after a hit on the trunk (the forearms across the chest and the belly, the knees up),
	 * the groin (the hands at the groin, the hips and knees flexed) and a leg (the knees drawn in, the hands to the knees). Poses themselves.
	 */
	FSandboxPose ProtectTrunk;
	FSandboxPose ProtectGroin;
	FSandboxPose ProtectLeg;
	/**
	 * R6, breath (behaviour.breath): the turns of a full breath in, laid on top of whatever the body holds while it lies, in and out at
	 * the breath's rate (the back arched a little, the chest up).
	 */
	FSandboxPose Breath;
	/**
	 * L1, the breath of a body on its chest (behaviour.breath_front): the turns of a full breath in for a body whose front looks at the
	 * floor, in place of Breath by the share of it that does: the chest bent forward, which raises the middle of the back between the
	 * pelvis and the chest that the floor holds (the back's arch and the shoulders' rise of Breath move nothing of a body that lies on both).
	 */
	FSandboxPose BreathFront;
	/** Decision 204: the turns of a full breath in for a body that sits slumped against something (behaviour.breath_sit). */
	FSandboxPose BreathSit;
	/** Audit 10 (life.stir): the turns of a full breath in for a body that stands stirred: the chest up, the shoulders raised. */
	FSandboxPose BreathStand;
	/** Audit 10 (life.stir): how a body that was just struck, fell or got up stands at the full stir: the trunk and the head a little bent. */
	FSandboxPose Stoop;
	/** Decision 371 (life.hurt_leg_bend): the trunk bent to a hurt thigh, at the bend's whole share. */
	FSandboxPose HurtThigh;
	/**
	 * Audit 10 (life.lie_rest): how a body that has lain a while on its back settles: one leg nearly straight, the other knee up, the
	 * arms let down. Also used as its mirror image, by the run's chance.
	 */
	FSandboxPose LieBack;
	/**
	 * Audit 10 (life.fall_step): turns added to the fall's pose for the step that fails, written for the left leg thrown out
	 * (backward and forward; the mirror image by the leg) and for a fall to the left (mirrored for the right).
	 */
	FSandboxPose FallStepBack;
	/** Audit 10 (life.arm_pull): the left arm drawn in against a hand that holds it; mirrored for the right. Added to the pose. */
	FSandboxPose ArmPull;
	FSandboxPose FallStepForward;
	FSandboxPose FallStepSide;
	/**
	 * The clip whose motion a standing body carries on top of its stance: breathing, the shoulders, a slow sway
	 * (FSandboxIdleMotion; "poses.idle.animation", an asset path, empty for none). Read when the body starts; a
	 * change while it runs is not followed.
	 */
	FString IdleAnimation;
	/** How much of the clip's turns of trunk, neck and arms the body carries: 1 as recorded, 0 none ("poses.idle.weight"). */
	double IdleWeight = 0.0;
	/** How much of the clip's sway of the pelvis the whole body leans by, about its ankles ("poses.idle.sway_weight"). */
	double IdleSwayWeight = 0.0;
	/**
	 * C22 (the fifth window): how far the idle clip's pace wanders from 1, as a share ("poses.idle.rate_wander"): the clip is read at a
	 * clock that runs at 1 + rate_wander times the mean of two sines of periods wander_a_s and wander_b_s, so the stance's sway does not
	 * repeat with the clip's loop. 0: the clip at the run's own time, as before.
	 */
	double IdleRateWander = 0.0;
	double IdleWanderAS = 0.0;
	double IdleWanderBS = 0.0;

	/** The mirror image of a pose: left and right joints change places, the trunk's sideways bend and twist change sign. */
	static FSandboxPose Mirrored(const FSandboxPose& Pose);
};

/** One kind of joint's own muscle, as factors on its group's ("muscles.joints.<kind>.*"); 1, 1, 1 is the group's muscle. */
struct FSandboxJointScale
{
	double StiffnessScale = 0.0;
	double DampingScale = 0.0;
	/** On the group's cap: a person's joints are not as strong as each other within a group (an ankle against a hip). */
	double MaxTorqueScale = 0.0;
};

/** The kinds of joint that have values of their own; both sides alike. */
constexpr int32 SandboxJointKindCount = 12;
extern SANDBOXBODY_API const TCHAR* const SandboxJointKinds[SandboxJointKindCount];

/** The levels of the body's tone. */
enum class ESandboxTone : uint8
{
	Limp,
	Relaxed,
	Ready,
	Braced
};
constexpr int32 SandboxToneCount = 4;

/**
 * The body's tone ("tone.*"): how tense each muscle group is now, as factors on its stiffness and damping, for four named
 * levels; it follows the level asked for, faster up than down, so that no strength jumps. Ready is 1 everywhere.
 */
struct FSandboxToneTuning
{
	/** Factors on stiffness and on damping, by level and by muscle group (spine, neck, arms, legs, toes). */
	double Stiffness[SandboxToneCount][5] = {};
	double Damping[SandboxToneCount][5] = {};
	/** Time constants of the way up (bracing) and down (letting go). Seconds. */
	double RiseS = 0.0;
	double FallS = 0.0;
	/** The level each group stands at with nothing happening: 0 limp, 1 relaxed, 2 ready, 3 braced. */
	double Standing[5] = {};
	/**
	 * A hit of at least BraceFromNs braces the whole body, BraceDelayS after it (a reflex, not the frame of the hit), for
	 * BraceHoldS; 0 never. N*s, s.
	 */
	double BraceFromNs = 0.0;
	double BraceDelayS = 0.0;
	double BraceHoldS = 0.0;
	/**
	 * R4, step 2: 1 holds the standing levels (Standing) only while the body is upright (standing, flinching, staggering); falling,
	 * lying and getting up every group is at ready. 0: the standing levels in every state, as before.
	 */
	double UprightOnly = 0.0;
	/**
	 * Decision 440: the relaxed neck and arms (decision 232) are a calm body's only. 1: while the body flinches, staggers, steps or
	 * is led through a recorded walk, the neck's and the arms' groups stand at ready, their relaxed joints too, and while a hand is
	 * placed by the body (a palm on a wall, on itself or on the floor, a hand offered or holding) the arms' group does. (Relaxed through a blow's recovery, the head swung over the steps, decision 234, a punch into the belly took
	 * 9 steps for 6, and a palm braced on a wall gave way.) 0: the groups at their standing levels whatever the body does, as before.
	 */
	double RelaxedCalmOnly = 0.0;
	/**
	 * R4, the arms and the neck (window 8): a person's relaxed joint. While the body is upright and the joint's group stands at
	 * the relaxed or the limp level, factors on the joint's stiffness, damping and cap, by joint kind (SandboxJointKinds), eased
	 * in and out with the tone's own times; braced, asked for another level, falling, lying or getting up the joint is as its
	 * group has it. 1: none, bit for bit.
	 */
	double RelaxedJointStiffness[SandboxJointKindCount] = {};
	double RelaxedJointDamping[SandboxJointKindCount] = {};
	double RelaxedJointMaxTorque[SandboxJointKindCount] = {};
};

/**
 * The fall ("fall.*"): its catch, its blend of recorded reaches, its curl, sit, turn and crouch. (Its N6 reach for the floor along the way
 * the body goes down, fall.aim, went with AQ-27 by decision 451.)
 */
struct FSandboxFallAimTuning
{
	/**
	 * R3, step 2 (docs/recon/r3_step2_plan.md): 1 lays a blend of the sample's reaching poses over the fall's written pose while the
	 * body falls, weighted every tick by the sensed way in the body's frame (forward, back, left, right); 0 does not (today's fall, bit
	 * for bit).
	 */
	double Blend = 0.0;
	/** How much of the blend lies over the written fall pose: 1 all of it. */
	double BlendShare = 0.0;
	/** How fast the weights follow the way, and the time in each reaching clip its pose is read at. Seconds. */
	double BlendFollowS = 0.0;
	double BlendClipS = 0.0;
	/** The reaching clips, for a fall forward, back, to the left and to the right of the body. */
	FString ClipReachForward;
	FString ClipReachBack;
	FString ClipReachLeft;
	FString ClipReachRight;

	/**
	 * R3, item a (docs/recon/r3_plan.md): 1 makes the arms' tone while the body falls a curve of the sensed time to impact (as the
	 * sample's strengths from curves): loose far from the floor, braced as the floor comes, giving way once a hand or a forearm touches
	 * the world; 0 does not (today's fall, bit for bit). Every change goes through the tone's follow (tone.rise_s, tone.fall_s).
	 */
	double ArmCurve = 0.0;
	/** The sensed time to impact under which the arms brace. Seconds. */
	double ArmBraceFromS = 0.0;
	/** The arms' tone far from the floor, braced, and once a hand or a forearm has touched: factors of the falling arms' stiffness and damping. */
	double ArmFarStiffness = 0.0;
	double ArmFarDamping = 0.0;
	double ArmBraceStiffness = 0.0;
	double ArmBraceDamping = 0.0;
	double ArmTouchStiffness = 0.0;
	double ArmTouchDamping = 0.0;
	/**
	 * R3, item b: 1 places the arms in the trunk's frame toward where the floor will be (the catch fall); 0 does not. The trunk's
	 * orientation at impact is foreseen as the chest's now tipped along the sensed way until it leans CatchTiltDeg from upright; the
	 * floor's direction from each shoulder then (down, and CatchAhead along the way) is held in that foreseen chest's frame, so the
	 * hand's target moves with the trunk, never with the world.
	 */
	double Catch = 0.0;
	/** How far the trunk is foreseen to lean from upright as it meets the floor. Degrees. */
	double CatchTiltDeg = 0.0;
	/** How far along the way the floor's direction from the shoulder goes, for each unit down: 0 straight down. */
	double CatchAhead = 0.0;
	/** The hand's distance from its shoulder, a share of the arm's length (1: straight). */
	double CatchReach = 0.0;
	/** L5, C48: the reach of a fall whose way is all forward; between, by the way's forward weight (equal to CatchReach: one reach). */
	double CatchReachForward = 0.0;
	/** How fast the way the catch is aimed by follows the sensed way; and the time to impact under which it is held. Seconds. */
	double CatchFollowS = 0.0;
	double CatchHoldS = 0.0;
	/** How fast the placement comes in. Seconds. */
	double CatchBlendS = 0.0;
	/**
	 * AQ-20's part (the owner on film 4, 11 December 2026: «лучше чтобы при таком ударе рука около стены пыталась смягчить удар об
	 * стену»): the least time to impact a catch begins with, seconds; its placement comes in over catch_blend_s all the same, after the
	 * impact if it must. catch_blend_s's figure: as before (a body thrown at a wall had 0.069 s for 0.08, and no arm went to the wall).
	 */
	double CatchLeastS = 0.0;
	/** The arms' torque caps while they catch: a factor of the arms' max_torque_nm. */
	double CatchMaxTorqueScale = 0.0;
	/** A catching arm is let go, for the rest of that fall, once the way turns more than this from the way it was aimed by. Degrees. */
	double CatchTurnDeg = 0.0;
	/**
	 * 1: a catching arm is blended in and out by its joints' turns (as the guard's arm, FSandboxLimbTarget::bJointBlend); 0: by where its
	 * hand is (the hand target's way), which turned the elbow's target over in some falls (docs/testing.md, "R3"; decision 56).
	 */
	double CatchJointBlend = 0.0;
	/** 1: the catch is let go once the trunk has met the world (the arms' work is done); 0: when the body lies (impact_let_go_s later). */
	double CatchLetGoAtTrunk = 0.0;
	/** 1: the catch's target is held by a sensed impact (catch_hold_s) only with the floor or a thing that does not move: the fist that
	 *  felled the body, still on the chest's way, read as an impact at once and held the target 0.35 s early; 0: with anything (C48's misses, built at 0). */
	double CatchHoldFixed = 0.0;
	/** The chest's lean foreseen at impact for a fall straight forward (deg), blended from catch_tilt_deg by the fall's forward share,
	 *  as catch_reach_forward is; at catch_tilt_deg nothing changes (C48's misses; 55 since decision 467). */
	double CatchTiltForwardDeg = 0.0;
	/** 1: each catching arm is solved in the frame of the chest the pose has (its target in the chest's own space), so that its turns put
	 *  the hand on the target from the chest the body has; 0: through the component, as every placement (the arm's reach, 7 December 2026). */
	double CatchInChest = 0.0;
	/** 1: a falling body that a hold drags along the floor (getup.drag_*, as long as getup.drag_s) once a hand or the trunk has met the
	 *  floor lies down: its fall is over and the arms that caught it let go (with the arm solved from the chest the catch propped the
	 *  chest on its hands, the trunk never met the floor and the fall went on under the drag, decision 467); 0: the fall ends only at
	 *  rest or by the trunk's impact. */
	double DraggedLies = 0.0;
	/**
	 * R3, item c: 1 keeps the head off the floor (the neck's tone braced while falling, and the head's own joint turned away from the
	 * floor by the sensed way: the chin in going backward, the head back going forward, the ear to the upper shoulder going sideways);
	 * 0 does not.
	 */
	double Head = 0.0;
	/** The neck's tone while falling: factors of the falling neck's stiffness and damping. */
	double HeadStiffness = 0.0;
	double HeadDamping = 0.0;
	/** How fast the head's turn follows the way. Seconds. */
	double HeadFollowS = 0.0;
	/** The head's turn, going backward (the chin in), forward (the head back) and sideways (away from the floor). Degrees. */
	double HeadBackDeg = 0.0;
	double HeadForwardDeg = 0.0;
	double HeadSideDeg = 0.0;
	/**
	 * R3, item d: 1 curls the body up when there is no time to catch (the sensed time to impact at the fall's first tick under
	 * CurlBelowS): the fall's pose is poses.fall_curl for that whole fall and the arms do not catch; 0 does not.
	 */
	double Curl = 0.0;
	double CurlBelowS = 0.0;
	/** Or by the hit that felled it: a fall begun within a second of a hit of at least this (the struck part's sum) curls; 0 not by a hit. N*s. */
	double CurlFromNs = 0.0;
	/**
	 * R3, item e: 1 sits a fall backward down (poses.fall_sit laid on top of the fall's pose, over SitBlendS, once the backward share of
	 * the way is over SitFrom); 0 does not.
	 */
	double Sit = 0.0;
	double SitFrom = 0.0;
	double SitBlendS = 0.0;
	/** While it sits down, the legs' tone: a factor of the falling legs' stiffness (below 1 the knees give under the weight). */
	double SitLegStiffness = 0.0;
	/**
	 * R3, item e: 1 turns a fall backward or forward toward a side when there is time (the sensed time to impact at its first tick at
	 * least TurnMinS): poses.fall_turn, written for a turn to the left, mirrored for the right, laid on top over TurnBlendS; 0 does not.
	 */
	double Turn = 0.0;
	double TurnMinS = 0.0;
	double TurnBlendS = 0.0;
	/** The least difference of the way's left and right weights that picks a side to turn to (a way straight back picks none). */
	double TurnSideMin = 0.0;
	/**
	 * L5, item 4 (the owner, of a fall to a side: "the body should turn a little toward the fall and soften it with both hands"):
	 * 1: a fall to a side turns too, the chest toward the floor (the twist of a fall forward that leans to that side), so that the
	 * body comes down on its front and the far arm can come across; it needs Turn 1. 0: only a fall backward or forward turns (R3's).
	 */
	double TurnSideFall = 0.0;
	/**
	 * How far across the trunk an arm may still begin its catch: the floor's direction from its shoulder against the arm's own
	 * outward, no less than minus this. 0.3 is R3's (the far arm of a fall to a side keeps the fall pose's arm); 1 lets the far
	 * arm come across the chest to the floor (L5, item 4: "soften it with both hands").
	 */
	double CatchAcross = 0.0;
	/**
	 * L5, item 4 (the second hand): above 0, an arm whose way to the floor crosses the trunk (the far arm of a fall to a side) reaches
	 * forward and down before the chest instead: the floor's direction without its part across the shoulders, plus the chest's forward
	 * times this. 0: both arms by the floor's direction (R3's), and CatchAcross keeps the far arm out.
	 */
	double FarArmForward = 0.0;
	/**
	 * L5, FR-63 (decisions 146 and 153): 1: a catching arm's reach stops at the first thing on its way from the shoulder (a tabletop, a
	 * wall) more than CatchSurfaceOverFloorCm over the floor, the wrist CatchSurfaceHandCm short of it so that the palm is on it; 0: the
	 * reach is CatchReach of the arm whatever is in the way. cm.
	 */
	double CatchSurface = 0.0;
	/**
	 * L5, FR-63: 1: when the fall's sweep says the trunk is about to meet a thing other than the floor (a tabletop, a wall), each
	 * catching hand is aimed at that thing's surface where the trunk will meet it, CatchThingSpreadCm to its own side, its wrist
	 * CatchSurfaceHandCm off it, as far as CatchReach of the arm toward it; 0: by the floor's direction whatever the trunk meets. cm.
	 */
	double CatchThing = 0.0;
	double CatchThingSpreadCm = 0.0;
	double CatchSurfaceOverFloorCm = 0.0;
	double CatchSurfaceHandCm = 0.0;
	/**
	 * L5: 1: in a fall that turns (Turn), the head is raised as in a fall forward (HeadForwardDeg) by the turn's share of the way's
	 * side weight, so that a chest turned to the floor does not bring the face down with it; it needs Head 1. 0: the head by the
	 * way alone (R3's).
	 */
	double TurnHead = 0.0;
	/**
	 * R3, item f: 1 turns each catching hand so that its palm faces the floor's direction at impact (PalmShare of the turn, within
	 * the wrist's range); 0 leaves the hand as the arm's placement has it.
	 */
	double Palms = 0.0;
	double PalmShare = 0.0;
	/**
	 * The fall from a crouch (the fourth window of 28 November 2026; docs/recon/window4_plan.md): 1 gives a fall that follows an attempt
	 * given up to cover a struck place (a body knocked from its knees or a crouch as it rose) a person's way down, by its muscles alone: the
	 * head's turn and the braced neck (item c), the sit going backward (item e), poses.fall_crouch laid on top (the back rounded, the hips
	 * and knees folded) over CrouchBlendS, and, when the cover is of the trunk, the groin or a leg, one arm to the floor (item b's catch
	 * with item f's palm) while the other stays in the cover (a head's cover keeps both forearms on the head), whatever Head, Sit, Catch
	 * and Palms say; 0 does not (today's fall, bit for bit).
	 */
	double Crouch = 0.0;
	double CrouchBlendS = 0.0;
	/**
	 * L5, step 1: the sign of a fall before it is called one, as a measure (nothing acts on it): the capture point SignOutsideCm or
	 * more outside the support for SignHoldS, while the body flinches or staggers. 0: not measured. cm, s.
	 */
	double SignOutsideCm = 0.0;
	double SignHoldS = 0.0;
	/**
	 * 8 December 2026: within this many seconds of a step's landing the sign is read against the support the step gives as well, the
	 * stance foot's sole and the stepping foot's sole where it will land (and so is decision 200's catch); 0: against the stance foot
	 * alone, which every step in flight leaves the capture point far outside of (a body caught by its third step 22 ms later threw its
	 * head back and an arm out for a forward fall it never had). For the whole swing it was too much: 61 runs moved, the wall's brace lost. s.
	 */
	double SignStepSupportS = 0.0;
	/**
	 * L5, item 1 ("from the loss of balance, not from the tilt"): 1: the fall's run (the arms' catch, the head, the turn: R3's items
	 * that are switched on) begins at the sign, while the body still flinches or staggers and its legs still try, and goes on into
	 * the fall or is let go when the body stands; it needs SignOutsideCm above 0. 0: the run begins when the fall is called.
	 */
	double Ready = 0.0;
	/**
	 * Decision 200 (1 or 0): while the body still stands on its legs (the ready phase), a catch begins only while the sign still holds
	 * (the capture point SignOutsideCm or more outside the support); one under way goes on as before. 0: a catch may begin whenever the
	 * run's way gives an arm its floor (a body that its step had already caught threw an arm up as the fall's way turned).
	 */
	double ReadyCatchSign = 0.0;
	/**
	 * L5 (the owner, 29 November: the falls backward "stay as they are"; L5's plan leaves the knockdown as it is too): 1: a fall whose
	 * way is mostly backward as its run begins (the way's backward weight 0.5 or more), or the fall of a knockdown by a hit on the head,
	 * keeps today's arms, neck and head and no turn: the arms' curve of tone (ArmCurve), the head's turn and braced neck (Head) and the
	 * turn (Turn) are not done for it, whatever their switches (a fall from a crouch keeps its own). 0: every fall alike (R3's).
	 */
	double PlainFalls = 0.0;
	/** The way's backward weight from which a fall counts as one backward for PlainFalls (0.5: half or more of the way backward). */
	double PlainBackShare = 0.0;
	/**
	 * Decision 540 (the owner's session of 9 December: "при битой по лицу или по подбородку голова должна опрокидываться назад и ragdoll
	 * должен падать на спину"). 1: a knockdown by a hit on the head that pushes the head back (its level way against the trunk's facing at
	 * KnockoutFrontShare or more) throws the head with the blow, the neck let go to KnockoutNeckShare of its tone for KnockoutNeckS at once,
	 * and falls with the pose FallKnockout while it falls, the knees a little bent, the trunk and the head back, instead of FallBack's sit
	 * with the chin in. 0: as before, bit for bit.
	 */
	double KnockoutBack = 0.0;
	/** How much of the blow's level way must point back against the trunk's facing (0.3: from ahead or a little to the side). Share. */
	double KnockoutFrontShare = 0.0;
	/** How long the neck is let go after such a knockdown, s; then it comes back by the tone's own rise. */
	double KnockoutNeckS = 0.0;
	/** The share of the neck's stiffness and damping left while it is let go. */
	double KnockoutNeckShare = 0.0;
	/** Above 0: a fall mostly forward felled by a blow of this many N*s or more (FellByNs) is left as it is too (decision 100: "the fall
	 * forward from a blow" stays); 0: only by its way and the knockdown. N*s. */
	double PlainBlowNs = 0.0;
	/** The way's forward weight from which such a fall counts as one forward (the falls between forward and a side keep L5's arms). */
	double PlainForwardShare = 0.0;
};

/** What the body makes of what moves near it (N5, "perception.*"). Step 1 judges and does nothing with it. */
struct FSandboxPerceptionTuning
{
	/** 1 judges what it is told (a scenario's body only with "perception": true); 0 not at all. */
	double Enabled = 0.0;
	/** In view: within this angle of where the head faces. Degrees. */
	double ViewHalfAngleDeg = 0.0;
	/** Noticed: this long in view. Seconds. */
	double NoticeS = 0.0;
	/** A threat: closing on the head or the trunk at least this fast with at most this long to the contact; or this near the face. */
	double ThreatSpeedMps = 0.0;
	double ThreatTimeS = 0.0;
	double ThreatNearCm = 0.0;
	/** The sizes contact is reckoned with: the head's and the trunk's, and a thing's that is told with none. Centimetres. */
	double HeadRadiusCm = 0.0;
	double TrunkRadiusCm = 0.0;
	double ThingRadiusCm = 0.0;
	/** Gaze (N5 step 2): 1 turns the head toward what the body attends to; 0 not. */
	double Gaze = 0.0;
	/** How much of the angle the head takes (the eyes the rest, in M5), how fast it turns, how far. Share, deg/s, deg. */
	double GazeHeadShare = 0.0;
	double GazeSpeedDps = 0.0;
	double GazeMaxYawDeg = 0.0;
	double GazeMaxPitchDeg = 0.0;
	/** How long it stays on a thing before another may take its place (a threat always may), and how fast a thing must move to be looked at. */
	double GazeDwellS = 0.0;
	double GazeMoveMps = 0.0;
	/** How long the head takes to come up to its turning speed: the neck's target never starts or stops turning in one frame. Seconds. */
	double GazeRiseS = 0.0;
	/**
	 * Anticipation (N5 step 4): 1 braces the body and draws the head in before the contact of a threat it noticed; 0 not. It begins react_s
	 * after the threat (a person's reaction to what is seen), holds anticipate_hold_s, and its pose comes in over anticipate_pose_s.
	 */
	double Anticipate = 0.0;
	double ReactS = 0.0;
	double AnticipateHoldS = 0.0;
	double AnticipatePoseS = 0.0;
	/**
	 * C12 (window 8): 1, a hand that is only near the face (within threat_near_cm, not coming at it) is anticipated as a blow, as before;
	 * 0, only one that comes at a part is (a near hand is the graded guard's, which goes by distance). On the owner's recordings 42 of 53
	 * anticipations were followed by no contact within a second.
	 */
	double AnticipateNear = 0.0;
	/**
	 * The guarding arm (N5 step 5): 1 raises the near arm against a threat to the head that has at least guard_time_s to the contact, or is near the
	 * face; its hand goes guard_reach_cm from the face toward the threat, for guard_hold_s, eased over guard_blend_s. 0 not.
	 */
	double Guard = 0.0;
	double GuardTimeS = 0.0;
	double GuardReachCm = 0.0;
	double GuardHoldS = 0.0;
	double GuardBlendS = 0.0;
	/**
	 * L7 (decision 99: one raised forearm "does not look like guarding; rather as if it reaches out its hand to greet"): 1: both forearms
	 * stand before the face, each hand GuardNearCm from it toward the threat, GuardSpreadCm to its own side of that line and GuardUpCm
	 * above the face's middle, the elbows down, the palms turned to the threat by GuardPalmShare (the second arm only if it is free); 0:
	 * one arm, its hand GuardReachCm toward the threat (N5's). cm.
	 */
	double GuardBoth = 0.0;
	double GuardNearCm = 0.0;
	double GuardSpreadCm = 0.0;
	double GuardUpCm = 0.0;
	double GuardPalmShare = 0.0;
	/**
	 * Decision 203 (decision 187: "better by the distance"): GuardGraded 1: both arms follow the nearest fist the body sees (a hand whose
	 * grip is GuardFistGrip or more), by its gap to the face: from GuardReadyFarCm to GuardReadyNearCm the hands rise to ready before the
	 * chest (GuardReadyForeCm ahead of it, GuardReadyUpCm up, GuardReadySpreadCm to each side), and from GuardFaceFarCm to GuardFaceNearCm
	 * they go before the face (GuardFaceForeCm ahead of it, GuardFaceDownCm down, GuardFaceSpreadCm to each side), along the trunk's own
	 * front, never toward the fist; up over GuardRiseS, down over GuardFallS; the palms turned toward the face by GuardGradedPalmShare and
	 * the fingers loosely half closed by GuardGradedFistShare as the hands come before the face. The event guard (Guard, GuardBoth) does not
	 * rise meanwhile. 0: none. cm, s.
	 */
	double GuardGraded = 0.0;
	/**
	 * The night of 8 to 9 December 2026 (decision 518): GuardThings 1: a thing (not a hand) the body sees coming at its head with
	 * GuardTimeS or more to the contact raises the event guard (Guard, GuardBoth) with the anticipation, as it did before GuardGraded,
	 * which answers fists only; a hand still raises none while GuardGraded is 1. 0: a thing seen coming is only braced for. Only with
	 * Guard and Anticipate (a session with -Perception has both).
	 */
	double GuardThings = 0.0;
	double GuardReadyFarCm = 0.0;
	double GuardReadyNearCm = 0.0;
	double GuardFaceFarCm = 0.0;
	double GuardFaceNearCm = 0.0;
	double GuardReadyForeCm = 0.0;
	double GuardReadyUpCm = 0.0;
	double GuardReadySpreadCm = 0.0;
	double GuardFaceForeCm = 0.0;
	double GuardFaceDownCm = 0.0;
	double GuardFaceSpreadCm = 0.0;
	double GuardRiseS = 0.0;
	double GuardFallS = 0.0;
	double GuardFistGrip = 0.0;
	double GuardGradedPalmShare = 0.0;
	double GuardGradedFistShare = 0.0;
	/** The level below which an arm is not taken (and is let go). */
	double GuardGradedStart = 0.0;
	/** Where a hand hangs as the guard takes or lets go its arm: this share of the arm's length below the shoulder, so far ahead and out. cm. */
	double GuardRestArmShare = 0.0;
	double GuardRestForeCm = 0.0;
	double GuardRestOutCm = 0.0;
	/** 1: the hang kept where the hand was as the guard took the arm (pelvis frame); 0: from the shoulder down. */
	double GuardRestKept = 0.0;
	/** The way the elbow of a graded guard's arm goes, in the body's own frame: out, back and down. */
	double GuardElbowOut = 0.0;
	double GuardElbowBack = 0.0;
	double GuardElbowDown = 0.0;
};

/** R10's behaviours ("behaviour.*", docs/recon/r10_plan.md): fear (step 4), staying down and lowering (step 5). Every switch 0: none. */
struct FSandboxBehaviourTuning
{
	/**
	 * Fear (step 4; decision 41): 1 keeps one number from 0 to 1 that rises by fear_per_ns for each N*s of a hit from something that moves
	 * (a contact's whole hit, as the body counts it; the static world is no such hit) and by fear_per_threat for each threat N5 sees, and
	 * falls to 0 over fear_fade_s from the last of them, whether or not the player is near. Read only by the behaviours below. 0 none.
	 */
	double Fear = 0.0;
	double FearPerNs = 0.0;
	double FearPerThreat = 0.0;
	double FearFadeS = 0.0;
	/**
	 * Staying down (step 5; FR-48, FR-49, FR-51; C33): 1 holds back a get-up while the body's fear is at least fear_stay_down and a viewer
	 * (the player, ESandboxSeenKind::Viewer) is within near_cm of it over the floor; it may begin again once the viewer is beyond near_cm
	 * and near_margin_cm, or its fear is below the line, and getup.rest_s has gone since. A get-up under way when that becomes true is
	 * turned back after perception.react_s: its clip runs back to where the attempt began at lower_rate of its pace, led as it rose
	 * (lowered, not dropped), and the attempt is then given up (ESandboxGiveUp::Afraid); lower_rate 0 gives it up at once, the world's
	 * pull let go over getup.carry_release_s. Lying so, the body holds poses.protect_head, its muscles at the protect_* stiffnesses (the
	 * lying state's are too weak to hold a pose), eased in and out over protect_blend_s. 0 none.
	 */
	double StayDown = 0.0;
	double FearStayDown = 0.0;
	double NearCm = 0.0;
	double NearMarginCm = 0.0;
	double LowerRate = 0.0;
	/** The clip's pace turns from forward to back over this long (s): turned in one frame, the reference's speed reverses at once. */
	double LowerTurnS = 0.0;
	/**
	 * The fastest the clip's pelvis may come down as it is run back, m/s: its pace back is lowered where the clip rose faster (0: no bound).
	 * At 0.7 of the pace alone a body that began sitting against a wall came down at 1.02 m/s (C33's limit 1.0).
	 */
	double LowerMaxMps = 0.0;
	/** After an attempt given up afraid, the world's pull goes over this long (s) instead of getup.carry_release_s; 0: that. */
	double LowerReleaseS = 0.0;
	/**
	 * Commands (step 8 in part; FR-51, FR-52; C39): 1 answers get_up (up at once, the disposition set aside: the player may be near; a
	 * cover after a hit or an attempt given up interrupts it and it goes on, at most command_tries times) and stop (ends the command in
	 * force); 0 refuses every command ("off"). Told by a session or a run (USandboxBodyController::TellCommand, the console's Sandbox.Command).
	 */
	double Commands = 0.0;
	double CommandTries = 0.0;
	/** From a get_up to the first attempt for it, at least, s (C39: a person answers a spoken word in 0.2 to 1.0 s; a light in 0.15). */
	double CommandReactS = 0.0;
	/**
	 * R10's gate (C39): 1 lets the protective pose go command_react_s after a get_up or a give_hand is told, not in its tick, and counts
	 * that as the command's first change of a target. 0: let go in the command's tick, the first motion the get-up begun or the arm reaching.
	 */
	double CommandCoverReact = 0.0;
	/**
	 * The cover after a hit (step 6, in part: the head; C34; decision 45): 1 makes a hit on the head that sums protect_from_head_ns or more
	 * in one contact, while the body lies or gets up, give an attempt up (ESandboxGiveUp::Protect) and cover the head (poses.protect_head)
	 * for protect_hold_s; no get-up begins meanwhile. The body's own landing is no such hit (the static world is not felt as one). 0 none.
	 */
	double Protect = 0.0;
	double ProtectFromHeadNs = 0.0;
	/**
	 * AQ-12: the claims as the one writer of the hands' and the feet's targets. Every write is made by its user through the claims
	 * (USandboxBodyController::WriteLimbTarget, MoveLimb) and one against them is counted (control.behaviour.limbs.writes_against);
	 * 1 refuses it: a user does not place or move a limb that a user of a higher priority asks for, nor let go a target such a user
	 * placed and still asks for. 0: every write goes ahead, as before the claims wrote. Read every write.
	 */
	double LimbsByClaims = 0.0;
	/** The same for the trunk, the groin and the legs (decision 45: 40 N*s, the doubling over's line); each covered by its pose. */
	double ProtectFromNs = 0.0;
	double ProtectHoldS = 0.0;
	double ProtectBlendS = 0.0;
	/**
	 * A leg taken hold of is not covered (R10's gate, C35): 1 begins a leg's cover protect_leg_wait_s after the hit, and not at all if a
	 * hand takes hold of a leg meanwhile; a leg's cover is let go when a hand takes hold of a leg. Two hands that close on the ankles press
	 * 40 N*s into the feet before their grips close (28 November). 0 covers a struck leg at once, as before.
	 */
	double ProtectHeldLeg = 0.0;
	double ProtectLegWaitS = 0.0;
	/** N*m/rad of the spine's, the neck's, the arms' and the legs' muscles while the body protects itself lying; their damping, s. */
	double ProtectSpineNmPerRad = 0.0;
	double ProtectNeckNmPerRad = 0.0;
	double ProtectArmsNmPerRad = 0.0;
	double ProtectLegsNmPerRad = 0.0;
	double ProtectDampingS = 0.0;
	/**
	 * The offered hand (step 8's rest; FR-52, decision 47; C39): 1 answers give_hand: a body that lies reaches the arm of its nearer
	 * shoulder toward the player's nearest open hand (grip under offer_open_grip) within offer_reach_cm of that shoulder, for offer_s;
	 * once a hand takes hold of that arm, it gets up on it as for get_up, and while that get-up runs a hand that pulls within
	 * offer_along_deg of straight up is a help, not a hold: it does not slow the clip (decision 47; the world's pull still goes in
	 * proportion to the contact, as for any hold). 0 refuses give_hand ("off").
	 */
	double GiveHand = 0.0;
	double OfferS = 0.0;
	double OfferReachCm = 0.0;
	double OfferOpenGrip = 0.0;
	/** The arm comes and goes over this long, s, its muscles (the lying arm's are too weak to lift it) with it: N*m/rad, damping s. */
	double OfferBlendS = 0.0;
	double OfferArmsNmPerRad = 0.0;
	double OfferDampingS = 0.0;
	double OfferAlongDeg = 0.0;
	/**
	 * give_hand from the floor at any moment (the owner's word of 29 November 2026, after a session in the headset where the lying body's
	 * window for it was half a second): told while the body covers a struck place, the hand is offered once the cover is over; told while
	 * it gets up with its pelvis under this height over the floor, cm (or in its roll), the get-up is turned back as for fear (lowered by its
	 * clip run back) and the hand is offered once it lies; higher, the command is refused (getting up).
	 */
	double OfferTurnBackCm = 0.0;
	/**
	 * The struggle (step 7; FR-50, decision 44; C35): 1: a body that lies and is dragged (the drag of decision 18) struggles in a share
	 * struggle_chance of drags (drawn once a drag, FSandboxChance), in attempts every struggle_every_s that last struggle_attempt_s, each
	 * with a vigour drawn from struggle_vigour_min to 1: every held arm is pulled in (its hand toward its shoulder, struggle_pull_in_cm
	 * from it, along the line to where it is held) and every held leg drawn up (its foot toward its hip, struggle_leg_in_cm from it), by
	 * muscles of struggle_arms_nm_per_rad and struggle_legs_nm_per_rad times the vigour. Whether a grip lets go is the grip's own rule;
	 * the body never opens one. 0 none.
	 */
	double Struggle = 0.0;
	/**
	 * R6, breath (C18; docs/active-ragdoll.md, R6): a body that lies breathes: poses.breath laid on top of its pose by this share of a
	 * breath's depth, in and out at breath_rest_per_min, faster after a fall (breath_effort_per_min, settling to the rest's rate with
	 * breath_settle_s as its time constant), coming in over breath_in_s once the body lies and going with it. 0: no breath, as before.
	 */
	double Breath = 0.0;
	double BreathRestPerMin = 0.0;
	double BreathEffortPerMin = 0.0;
	double BreathSettleS = 0.0;
	/**
	 * Audit 10 (the reader of a knocked-down body: "the breath is the quiet one of a standing body, not the heavy one after a blow"): the
	 * share the breath is deeper by just after the fall, settling with the rate (breath_settle_s). 0: as deep as ever.
	 */
	double BreathEffortDepth = 0.0;
	double BreathInS = 0.0;
	/** How long the body has lain before its breath comes in, s (0: at once). */
	double BreathAfterS = 0.0;
	/**
	 * L1, the breath of a body on its chest (the owner, 29 November 2026: "better that the breath be more visible"): the share of
	 * poses.breath_front a body breathes by when its front looks at the floor, in place of poses.breath: none while the trunk's front
	 * looks less than breath_front_from_deg below level, all of this share from breath_front_full_deg, and the share follows how the
	 * body lies over breath_front_turn_s (a body that is rolled over changes its breath, it does not jump; at 0 s the share is taken
	 * at once, in the middle of a breath too, as breath_in_s 0 brings the breath in at once: the files keep it above 0). 0: poses.breath however
	 * it lies, as before.
	 */
	double BreathFront = 0.0;
	double BreathFrontFromDeg = 0.0;
	double BreathFrontFullDeg = 0.0;
	double BreathFrontTurnS = 0.0;
	/**
	 * Decision 204: poses.breath_sit a body breathes by when it sits slumped (its trunk, from the pelvis to the neck, nearer upright than
	 * BreathSitFromDeg from vertical: none from there, all of this share from BreathSitFullDeg), in place of poses.breath: its back rests
	 * on what it leans on, so the back's arch moved nothing (still 6.9 s); the shoulders, the chest and the head carry the breath. Followed
	 * over breath_front_turn_s as the front's share is. 0: none. deg.
	 */
	double BreathSit = 0.0;
	double BreathSitFromDeg = 0.0;
	double BreathSitFullDeg = 0.0;
	/**
	 * R5, C37 (FR-55: "at a moderate blow to the face, when there is no fall, it briefly takes hold of its face"): 1: a hit on the head of
	 * face_hold_from_ns or more in one contact (below reactions.knockdown_head_ns, which fells it) on a body that stays upright is held, after
	 * face_hold_delay_s, by the hand of the side the blow came from, face_hold_reach_cm from the head's middle on that side, for face_hold_s,
	 * in and out over face_hold_blend_s. 0: none, as before.
	 */
	double FaceHold = 0.0;
	double FaceHoldFromNs = 0.0;
	double FaceHoldDelayS = 0.0;
	double FaceHoldS = 0.0;
	double FaceHoldReachCm = 0.0;
	double FaceHoldBlendS = 0.0;
	/**
	 * Decision 501 (the owner's words: he takes his face and bends a little): while the face hold's hand is on the face the
	 * trunk is bent forward by this share of the stoop pose (poses.stoop), coming in over face_hold_stoop_in_s and going over
	 * face_hold_stoop_out_s. 0: none, as before.
	 */
	double FaceHoldStoop = 0.0;
	double FaceHoldStoopInS = 0.0;
	double FaceHoldStoopOutS = 0.0;
	/**
	 * Decision 505: how much of the stoop pose's neck the face hold's stoop takes, 0 to 1. With the whole neck (1, decision 501's) the
	 * head bowed away from a palm laid on the brow with the elbow up and the palm stood 1.8 cm off it (C41's 1 cm); the trunk's bend
	 * carries the head and the arm together.
	 */
	double FaceHoldStoopNeck = 0.0;
	/**
	 * R5 ("a look at who struck"): 1: a hit of look_from_ns or more in one contact on an upright body turns its head, after
	 * look_delay_s, toward who struck: the player's head if one is told within look_viewer_cm, else the point look_reach_cm back along
	 * the blow from where it landed, at the head's height; for look_hold_s (a new hit starts it again), at the gaze's pace
	 * (perception.gaze_*). Not while the body perceives with its gaze on (that gaze looks at threats itself). 0: none, as before.
	 */
	double LookAtBlow = 0.0;
	double LookFromNs = 0.0;
	/**
	 * Decision 525: a thing with weight that no hand holds, thrown at the body at look_thing_from_mps or faster, makes an upright body
	 * look toward who threw it once its contact's sum reaches this (N*s), below the look's look_from_ns (a box of 0.5 kg thrown at the
	 * chest at 4.8 m/s brought 2.6 N*s and was not answered at all). 0: off.
	 */
	double LookThingNs = 0.0;
	double LookThingFromMps = 0.0;
	/**
	 * Decision 530: 1: a blow that comes down on a leg or a foot from above (more down than across: a thing let fall on it) is looked at
	 * where it struck, down at the place, not back along the blow at the head's height (a way across that such a blow hardly has) nor at
	 * the player; 0: as any other blow.
	 */
	double LookDownStruck = 0.0;
	/**
	 * Decision 533 (9 December 2026, under the owner's delegation of 8 December, night): 1, a body that lies looks at a leg or a foot that a
	 * thing with weight struck from above (decision 530's blow), as an upright one does. 0: a lying body looks at no blow.
	 */
	double LookLyingStruck = 0.0;
	double LookDelayS = 0.0;
	double LookHoldS = 0.0;
	double LookReachCm = 0.0;
	double LookViewerCm = 0.0;
	/** Viewers that stand within this of the nearest one over the floor are one player (the capsule under the head): the highest is looked at. cm. */
	double LookViewerTogetherCm = 0.0;
	/**
	 * R6 and R10 (FR-48: it lies while the player stands over it): 1: a body that lies watches the player's head while one is told within
	 * watch_lying_cm over the floor, after it has lain watch_lying_after_s, at the gaze's pace and within its bounds; not while it perceives
	 * with its gaze on. 0: none, as before.
	 */
	double WatchLying = 0.0;
	double WatchLyingCm = 0.0;
	double WatchLyingAfterS = 0.0;
	/**
	 * R5, C38 (FR-54: "at a moderate blow to the groin or the solar plexus it bends over and covers the groin or the solar plexus with its
	 * hands"): 1: while a body doubled over by a blow into the belly or the groin stays up, both hands go, face_hold_delay_s after it
	 * doubles, to the struck place, belly_hold_out_cm out from the surface and belly_hold_spread_cm either side of it across the trunk,
	 * and stay on it until the doubling ends, in and out over belly_hold_blend_s. 0: none, as before.
	 */
	double BellyHold = 0.0;
	double BellyHoldOutCm = 0.0;
	double BellyHoldSpreadCm = 0.0;
	double BellyHoldBlendS = 0.0;
	/**
	 * L3 (decision 98; C41 to C44): a hold lays the palm on the struck place instead of placing the wrist near it (palm_hold 1): the
	 * hand of the side the blow came from (the level share of the blow's way across the trunk from palm_side_share; either hand
	 * below it), the palm's middle (palm_along_cm from the wrist) aimed palm_press_cm inside the struck body's surface and facing it,
	 * the elbow down and back by the trunk (the pole's shares out and back, in the mesh's space, to one down), the target moved by
	 * what the palm still misses at palm_servo_per_s (a share of the miss a second) within palm_servo_max_cm; in over palm_blend_s,
	 * held palm_hold_s, let go over palm_release_s. palm_hold_behind 1 also holds the back of a head struck from behind, the elbow
	 * up and out. For a place above the shoulder the elbow hangs before the chest (the pole's share forward palm_elbow_fore in place
	 * of the share back). The wrist is never asked nearer its own shoulder than palm_reach_min_share of the arm's length (a fold the
	 * elbow cannot make turns the arm's target over).
	 */
	double PalmHold = 0.0;
	double PalmHoldBehind = 0.0;
	double PalmHoldS = 0.0;
	double PalmBlendS = 0.0;
	double PalmReleaseS = 0.0;
	double PalmPressCm = 0.0;
	double PalmAlongCm = 0.0;
	double PalmServoPerS = 0.0;
	double PalmServoMaxCm = 0.0;
	double PalmSideShare = 0.0;
	double PalmElbowOut = 0.0;
	double PalmElbowBack = 0.0;
	double PalmElbowFore = 0.0;
	/** The pole's share out for a place below the shoulder (the elbow by the side, the forearm across the trunk's front), in place of palm_elbow_out. */
	double PalmElbowLowOut = 0.0;
	/** And that pole's share down (1 for the others; 1 in the files too): an arm that reaches down the trunk to a thigh lies along "down" and its target then turns over. */
	double PalmElbowLowDown = 0.0;
	/** Two palms on one place of the trunk lie one above the other: each palm_stack_cm above and below the place, and palm_stack_side_cm to its own side. */
	double PalmStackCm = 0.0;
	double PalmStackSideCm = 0.0;
	/**
	 * Decision 477 (7 December 2026, under 476; a fresh reader of the films: "both hands at his crotch rather than his stomach"): the
	 * belly hold's palms are sought this much higher up the trunk (along the line from the pelvis to the chest as the body is when they
	 * are laid), so that the surface they take is the belly's and not the pelvis's, which a doubled-over body pushes forward and on
	 * which the palms stayed as the body straightened. 0: as before, bit for bit. cm.
	 */
	double BellyHoldUpCm = 0.0;
	double PalmReachMinShare = 0.0;
	/** 1: a laid palm's arm is solved in the frame of the chest the pose has (its wrist given in the chest's own space,
	 *  USandboxAnimInstance::SetLimbBoneFrame), as fall.catch_in_chest does for the catch, and let go so; 0: through the component,
	 *  which takes the pose's chest for the body's (C43's leg, 7 December 2026). */
	double PalmInChest = 0.0;
	/**
	 * The arm that lays its palm is palm_arm_strength times as strong while it does, by the hold's weight (the body's own arm, 40
	 * N*m/rad, leaves a hand raised to the head 9 cm short of its place); the servo begins palm_servo_after_s after the placement
	 * has its whole weight (begun at once it added up the way the arm still had to go).
	 */
	double PalmArmStrength = 0.0;
	double PalmServoAfterS = 0.0;
	/**
	 * A hand in contact with the struck body is moved in no further, and one that presses harder than palm_press_max_n (N, smoothed
	 * over a tenth of a second) is taken back out at palm_ease_cm_per_s: a palm that presses pushes the head it holds.
	 */
	double PalmPressMaxN = 0.0;
	double PalmEaseCmPerS = 0.0;
	/**
	 * The rest of L3 (decision 140): a palm held on its place by contact. With palm_seek_cm_per_s above 0 the servo's way into the
	 * surface is the hand's own press, not the palm's miss: a hand that presses with less than palm_press_min_n (N, smoothed) is moved in
	 * at palm_seek_cm_per_s, one that presses harder than palm_press_max_n back out at palm_ease_cm_per_s, and between the two it is
	 * held; along the surface the miss is taken as before. 0: the servo of 29 November.
	 */
	double PalmSeekCmPerS = 0.0;
	double PalmPressMinN = 0.0;
	/** The servo adds up only while the hand moves slower than this against the struck body (cm/s; 0: always). */
	double PalmSeekStillCmPerS = 0.0;
	/** The damping time of the arm that lays its palm, by the hold's share (s; 0: the arm's own, scaled with its strength). */
	double PalmArmDampingS = 0.0;
	/** palm_arm_strength for a body that lies (0: the same as standing); FR-62, decision 171. */
	double PalmArmStrengthLying = 0.0;
	/**
	 * A palm comes to its place from palm_approach_cm out of the surface (0: straight to it): first to that point, and once its palm is
	 * within palm_approach_near_cm of it (or palm_approach_max_s after the placement has its whole weight) in over palm_approach_in_s;
	 * the servo waits for the end of that. Decision 133: the hand that came for the back of the head struck the head on its way.
	 */
	double PalmApproachCm = 0.0;
	double PalmApproachNearCm = 0.0;
	double PalmApproachMaxS = 0.0;
	double PalmApproachInS = 0.0;
	/** The elbow of a palm on the back of the head: out, up and forward (a way in the trunk's frame, normalized; also the bend's pole). */
	double PalmBehindElbowOut = 0.0;
	double PalmBehindElbowUp = 0.0;
	double PalmBehindElbowFore = 0.0;
	/**
	 * Decision 139: both palms side by side on the back of a covered head (cover_head_palms, 1 on; with cover_palms and palm_hold), each
	 * cover_head_spread_cm to its own side; not when the back of the head faces the floor by more than cover_head_floor_share (its way out
	 * against the world's down). The elbows forward and in, before the face: palm_head_elbow_* as palm_behind_elbow_*.
	 */
	double CoverHeadPalms = 0.0;
	/** FR-62 (decision 141): after a fall, the palm on the side of the head that can be reached, not the face only; and a fall's hold once a lie (0 or 1). */
	double FallHurtSide = 0.0;
	double CoverHeadSpreadCm = 0.0;
	double CoverHeadFloorShare = 0.0;
	/** C43's leg (7 December 2026): 1 takes a struck limb's place, when the blow left no point on it, on its surface toward the trunk's
	 *  front across the limb's length, at its middle; 0: along the trunk's front from its middle, which for a thigh drawn up before the
	 *  trunk is its knee end, where the palm was sent. */
	double CoverLegAcross = 0.0;
	double PalmHeadElbowOut = 0.0;
	double PalmHeadElbowUp = 0.0;
	double PalmHeadElbowFore = 0.0;
	/**
	 * A palm is let go in two parts: its hand's turn is taken out over palm_turn_out_s with the palm still in place, then the arm goes
	 * to its pose over palm_release_s. A turn further than palm_aim_fade_from_deg from where the forearm has the hand fades, and from
	 * palm_aim_fade_to_deg is none (the wrist cannot make it). On the floor the arm whose shoulder is the lower by palm_under_arm_cm
	 * or more is the one the body lies on, and is not taken.
	 */
	double PalmTurnOutS = 0.0;
	/**
	 * A palm let go from above the chest by a body that lies (palm_lower_lying, 0 or 1): the hand first goes down onto the trunk's front,
	 * palm_lower_out_cm out of the middle between pelvis and chest and palm_lower_side_cm to its own side, over palm_lower_s, and is let
	 * go from there. Let go from the face at once, the arm went to its pose by its joints' angles and lifted the hand into the air.
	 */
	double PalmLowerLying = 0.0;
	/**
	 * C33 (8 December 2026, decision 476's night): how much of the cover's leg bend a body face down gives up, 0 to 1. The cover's
	 * curl (thighs 80 and knees 110 degrees) put a body on its front onto its knees, its hips up, and tipped it onto its side, the
	 * pelvis down at 1.3 m/s (the stand with a viewer near, seed 1, trial 3). 1: its legs go to the reference pose's, straight (0 degrees), not to where they lie. 0: as before, bit for bit.
	 */
	double CoverProneLegs = 0.0;
	double PalmLowerS = 0.0;
	double PalmLowerOutCm = 0.0;
	double PalmLowerSideCm = 0.0;
	double PalmAimFadeFromDeg = 0.0;
	double PalmAimFadeToDeg = 0.0;
	double PalmUnderArmCm = 0.0;
	/**
	 * C41 (decision 457): a struck place of the head higher than this over the head's middle (the ear's height) is held as the back of
	 * the head is, with palm_behind_elbow_*: the elbow up and out. With the cheek's elbow, forward and down, the arm of that side does
	 * not reach the side of its own head at the ear's height, and a fist there had the hand stand over the head with its fingers
	 * spread. 20 is over the head's top: every place of the face's side is held with the cheek's elbow, as before.
	 */
	double PalmHeadHighCm = 0.0;
	/**
	 * L3, C44 (decision 99: "on the floor the body takes its face in both palms and keeps them there"): 1: a body knocked down by a
	 * blow to its head lays both palms on its face once it has lain knockdown_face_after_s, each knockdown_face_spread_cm to its own
	 * side of the face's middle, and keeps them there for knockdown_face_s, during which it does not begin to get up; a body that
	 * does not lie within knockdown_face_wait_s of the blow forgets it. Not a body whose face is to the floor.
	 */
	/**
	 * L3, C43 (decision 98: "on the floor the same for the trunk, the groin and a leg"): 1: while a body that lies covers a struck
	 * trunk, groin or leg (behaviour.protect's cover), the palms are laid on the struck place over the cover's pose, once the pose
	 * is half in: both palms on the trunk or the groin, one above the other; on a leg the hands that reach it. A hand that carries
	 * weight is not taken, nor a place on the trunk's back. It needs palm_hold 1.
	 */
	double CoverPalms = 0.0;
	/**
	 * L3, FR-62 (the owner, of falls at a wall: "it should show that it hurts, or get up without that pause"): 1: a head that meets
	 * the world at fall_hurt_from_mps or more while the body falls or lies is held as a knockdown's face is, once the body lies (it
	 * needs knockdown_face 1 and palm_hold 1).
	 */
	double FallHurt = 0.0;
	double FallHurtFromMps = 0.0;
	/**
	 * A hold of the face on the floor is given up when no palm has come within knockdown_face_give_up_cm of the face in it and
	 * none has come any nearer for knockdown_face_give_up_s (a body that lies against a wall or over furniture cannot bring its
	 * hands to its face: it reached for 2.5 s with its palms 19 to 36 cm away; a fixed time gave up hands that were on their way
	 * from 73 cm). A palm that creeps nearer for ever is ended by knockdown_face_reach_s, which holds by itself: either at 0 is
	 * that rule off.
	 */
	double KnockdownFaceGiveUpS = 0.0;
	double KnockdownFaceGiveUpCm = 0.0;
	/** And given up as well when no palm is that near knockdown_face_reach_s after it began (palms that creep nearer and never arrive). */
	double KnockdownFaceReachS = 0.0;
	/** An arm carries the body when the world pushes on its hand or forearm with palm_carry_n or more (a hand that only lies on the floor is pushed on with its own weight, and may be taken). */
	double PalmCarryN = 0.0;
	/** And it still carries for palm_carry_hold_s after the last tick it was pushed on so (one tick's force dips while a body that has just landed bounces). */
	double PalmCarryHoldS = 0.0;
	double KnockdownFace = 0.0;
	double KnockdownFaceAfterS = 0.0;
	double KnockdownFaceS = 0.0;
	double KnockdownFaceWaitS = 0.0;
	double KnockdownFaceSpreadCm = 0.0;
	/**
	 * C38's strong half (FR-54: "at a strong blow it falls and curls into the foetal position, covering the groin or the solar plexus with
	 * its hands"): 1: a blow of belly_curl_from_ns or more into the belly or the groin (the body's own sum of one contact; decision 43's
	 * 100 N*s) on an upright body: if it comes to lie within belly_curl_wait_s, it covers the struck place there (R10's cover of the trunk,
	 * or of the groin for the pelvis struck from the front; behaviour.protect on). 0: none, as before.
	 */
	double BellyCurl = 0.0;
	double BellyCurlFromNs = 0.0;
	double BellyCurlWaitS = 0.0;
	double StruggleChance = 0.0;
	double StruggleEveryS = 0.0;
	double StruggleAttemptS = 0.0;
	double StruggleVigourMin = 0.0;
	double StrugglePullInCm = 0.0;
	double StruggleLegInCm = 0.0;
	double StruggleArmsNmPerRad = 0.0;
	double StruggleLegsNmPerRad = 0.0;
	double StruggleBlendS = 0.0;
	/** Above 0: no target of a struggling limb moves faster than this (m/s) while an attempt goes on. 0: it goes where the attempt asks
	 *  at once (7 December 2026: a free leg digs in against the way the hands pull; one grip of two let go, that way turned to the
	 *  other hand's and the heel's target went 39 cm in a tick, the thigh's command 457 N*m, over C25's 439; 4 since decision 473). */
	double StruggleTargetMps = 0.0;
	/** 1: that target goes round the limb's root (the shoulder or the hip) at struggle_target_mps, its distance from the root changed
	 *  no faster, over the top when it turns by more than StruggleArcOverDeg; 0: along the straight line (decision 492, 8 December
	 *  2026: a leg let go by one grip of two drew its heel's target across past the hip, 6 cm from it, and the thigh's target turned
	 *  70.8 degrees in a tick, its command 448 N*m, over C25's 439). */
	double StruggleTargetArc = 0.0;
	/** A drag, for the struggle: hands that pull the lying body with this much in all (N) for perception.react_s. */
	double StruggleFromN = 0.0;
	/** The pulled-in limbs' muscles' cap on torque during an attempt, N*m, times the vigour (a yank: what can bring a grip to its 450 N). */
	double StruggleMaxTorqueNm = 0.0;
};

/**
 * The life of the body beside its reactions ("life.*"; audit 10 of 4 to 5 December 2026, docs/recon/audit10): what a living person
 * shows that no single reaction asks for. Every part has a switch of its own and nothing of it runs at 0.
 */
struct FSandboxLifeTuning
{
	/**
	 * The body remembers what happened to it (theme T1 of the audit: "the body forgets"). 1 keeps one number from 0 to 1, the stir, that
	 * rises by stir_per_ns for each N*s of a hit (counted as fear counts it), by stir_stagger when a stagger begins, to stir_fall when
	 * a fall begins and to stir_getup when a get-up ends standing, and falls to 0 in a straight line over stir_fade_s from its last
	 * rise. While the body is upright and its pose is its own, the stir shows: it breathes with the chest and the shoulders
	 * (poses.breath_stand by stir_breath times the stir, at behaviour.breath_rest_per_min to breath_effort_per_min by the stir), stands
	 * a little bent (poses.stoop by stir_stoop times the stir) and, from stir_glance_from on, looks again toward where the last
	 * blow came from every stir_glance_every_s for stir_glance_s. 0: none, as before.
	 */
	double Stir = 0.0;
	double StirPerNs = 0.0;
	double StirStagger = 0.0;
	double StirFall = 0.0;
	double StirGetUp = 0.0;
	double StirFadeS = 0.0;
	double StirBreath = 0.0;
	double StirStoop = 0.0;
	/** How long the stir's breath and stoop take to come in on a body that is upright again, and to go as it leaves its feet, s. */
	double StirInS = 0.0;
	double StirGlanceFrom = 0.0;
	double StirGlanceEveryS = 0.0;
	double StirGlanceS = 0.0;
	/**
	 * The head kept level (theme T2 of the audit: "the neck folds to its end stop"; the owner before it: "the head wobbles a lot").
	 * Above 0, while the body is upright and its pose is its own, the neck's target is turned against the chest's tilt from the
	 * vertical by this share of it (1 keeps the head's top up whatever the trunk does), at most head_level_max_deg, following the
	 * chest with head_level_follow_s (a reflex's lag), coming in over head_level_in_s and going over head_level_out_s once the body
	 * is no longer on its feet (short: eased out over 0.3 s through a fall, it changed how the body came down over the table, and
	 * two get-ups there lost their first attempt five times of five). A person's head stays level
	 * and late while the trunk is thrown about; without this the neck's target leans with the chest and the head's own weight
	 * takes it further. 0: none, as before.
	 */
	double HeadLevel = 0.0;
	double HeadLevelMaxDeg = 0.0;
	double HeadLevelFollowS = 0.0;
	double HeadLevelInS = 0.0;
	double HeadLevelOutS = 0.0;
	/**
	 * What a body does while nothing happens (theme T5 of the audit: "a statue on a loop"). A body counts as calm while it stands
	 * with its own pose, nothing pushes or holds it and no hit was felt for idle_after_s. The pauses and the sizes are drawn from the
	 * run's chance (a purpose each); a run without a seed takes a fixed sequence that does not repeat.
	 *
	 * idle_look 1: a calm body whose gaze nothing else asks for (no viewer seen, no look at a blow) looks about: after a pause of
	 * idle_look_every_s to that plus idle_look_every_more_s, to a point up to idle_look_yaw_deg to either side (never under a
	 * third of it) and from idle_look_pitch_deg down to a third of it up, for idle_look_s (0.6 to 1.4 of it), then ahead again.
	 * The turn is the gaze's (perception.gaze_*), and the body's look point goes there, so the face's eyes lead it.
	 *
	 * idle_shift 1: a calm body shifts its weight: after a pause of idle_shift_every_s to that plus idle_shift_every_more_s the
	 * whole stance leans idle_shift_cm (0.6 to 1 of it) toward one foot, the other way each time, eased over idle_shift_in_s; a
	 * body no longer calm comes back to the middle the same way. The lean is the idle sway's: anchors, reference and ankles.
	 */
	double IdleLook = 0.0;
	double IdleAfterS = 0.0;
	double IdleLookEveryS = 0.0;
	double IdleLookEveryMoreS = 0.0;
	double IdleLookYawDeg = 0.0;
	double IdleLookPitchDeg = 0.0;
	double IdleLookS = 0.0;
	double IdleShift = 0.0;
	double IdleShiftCm = 0.0;
	double IdleShiftEveryS = 0.0;
	double IdleShiftEveryMoreS = 0.0;
	double IdleShiftInS = 0.0;
	/**
	 * A hold and a word answered by a look (theme T6 of the audit: "deaf to a hold, a word"). The body does not feel a grab (it is
	 * told of it, TellHolds), and until now nothing in it answered one while it stood.
	 *
	 * hold_look 1: an upright body that a hand holds looks at that hand hold_look_delay_s after it took hold, for hold_look_s,
	 * then at whose hand it is (the nearest viewer within behaviour.look_viewer_cm; ahead without one) for hold_look_away_s, and
	 * so in turns while it is held. A look at a blow comes first; a gaze steered by what the body sees has it already.
	 *
	 * command_look 1: a body on its feet that is told a command looks at the nearest viewer for command_look_s after the look's
	 * delay (behaviour.look_delay_s), whatever its answer to the command is. Without a viewer told to it, nothing.
	 */
	double HoldLook = 0.0;
	double HoldLookDelayS = 0.0;
	double HoldLookS = 0.0;
	double HoldLookAwayS = 0.0;
	/**
	 * A press answered by a look (theme T6: a fist pressed into the chest for a second and the head faces ahead). press_look 1: a
	 * standing body that something has pressed with press_look_from_n or more without a break looks at where it is pressed and at
	 * whose press it is, in turns, as it looks at a hand that holds it (the hold look's delay and times).
	 */
	double PressLook = 0.0;
	double PressLookFromN = 0.0;
	/**
	 * Decision 448 (audit 10's reader of the falls: "prone after a fall he turns the head to one side"; the body lay with its face
	 * straight down into the floor). prone_turn 1: a body that has lain on its front (the trunk's front within about 37 degrees of
	 * straight down) for prone_turn_after_s, with nothing else asking for its gaze, turns its face to a side by prone_turn_yaw_deg
	 * of the gaze's yaw (about the chest's long axis), at prone_turn_dps: to the side the head is already turned to, or by the run's
	 * chance.
	 */
	double ProneTurn = 0.0;
	double ProneTurnAfterS = 0.0;
	double ProneTurnYawDeg = 0.0;
	double ProneTurnDps = 0.0;
	/**
	 * Decision 449 (audit 10's reader of the falls, finding 16: "lying prone with both shins lifted 30 degrees off the floor, feet in
	 * the air, for 0.5 to 0.6 s"; the knees held bent against gravity after the landing). prone_legs 1: a body that lies on its front
	 * (the trunk's front within about 37 degrees of straight down) as it comes to lie holds its fall's pose with the hips' and the
	 * knees' bend times prone_legs_share, so that the shins come down onto the floor.
	 * 1 from the landing (in the fall's last moments as well), 2 only once the body lies.
	 */
	double ProneLegs = 0.0;
	double ProneLegsShare = 0.0;
	/**
	 * A hand that comes to what holds the body (theme T6: held by the forearm for 3 s, a fist in the chest for 3 s, and no hand
	 * ever comes up to the grip). hold_hand 1: a standing body that a hand has held, or something has pressed with
	 * press_look_from_n or more, for hold_hand_delay_s lays the palm of a free hand on the held or pressed place (the palm's own
	 * machinery, behaviour.palm_*), for hold_hand_s at most and once a hold; let go when the hold ends or the body leaves its stand.
	 */
	double HoldHand = 0.0;
	double HoldHandDelayS = 0.0;
	double HoldHandS = 0.0;
	/**
	 * A kicked leg is a hurt one (theme "a kicked leg is a pushed limb": thrown a stride away and stood on at once, no hand, no
	 * favouring). hurt_leg 1: after a hit of hurt_leg_from_ns or more on a leg of a body on its feet, for hurt_leg_s: standing, the
	 * weight goes hurt_leg_cm toward the other foot (the idle shift's lean, life.idle_shift_in_s), and after hurt_leg_palm_delay_s
	 * the hand of that side is laid on a struck thigh within its reach for hurt_leg_palm_s (0: no hand), by the palm's machinery.
	 */
	double HurtLeg = 0.0;
	double HurtLegFromNs = 0.0;
	double HurtLegS = 0.0;
	double HurtLegCm = 0.0;
	double HurtLegPalmDelayS = 0.0;
	double HurtLegPalmS = 0.0;
	/**
	 * An arm that is held pulls (theme T6 of the audit: a hand holds the standing body's arm for three seconds and the arm hangs in
	 * it). arm_pull 1: on its feet, an arm a hand holds (its hand, forearm or upper arm) is drawn in toward the body, the turns of
	 * poses.arm_pull (written for the left arm) added to the pose over arm_pull_in_s: first after arm_pull_delay_s, for arm_pull_s,
	 * then let hang for arm_pull_rest_s, and again while the hold lasts; each time by the run's chance about its value.
	 */
	double ArmPull = 0.0;
	double ArmPullDelayS = 0.0;
	double ArmPullS = 0.0;
	double ArmPullRestS = 0.0;
	double ArmPullInS = 0.0;
	/** A pull begins only while the hand holds the arm with this force or less (a hand that pulls is not pulled against). N. */
	double ArmPullMaxN = 0.0;
	/**
	 * The hands of a body that catches its balance (theme T3 of the audit: the arms out with half fists). Above 0: in a stagger
	 * the fingers take this share of poses.fingers.splayed and the rest of poses.fingers.rest, in place of half the fist. The
	 * fingers have no bodies: for the eye only.
	 */
	double StaggerHands = 0.0;
	/**
	 * A hand to the struck chest or shoulder (theme T6 of the audit: "no hand to the chest", "the fist beside the shoulder is
	 * ignored"). hurt_trunk 1: after a hit of hurt_trunk_from_ns or more from the front on the chest or a shoulder of a body on its
	 * feet, once it stands (not while it staggers), hurt_trunk_delay_s after the hit and no later than hurt_trunk_within_s, a hand
	 * is laid on the struck place for hurt_trunk_s, by the palm's machinery: across from a struck shoulder or side of the chest,
	 * either hand for the chest's middle, by the run's chance.
	 */
	double HurtTrunk = 0.0;
	double HurtTrunkFromNs = 0.0;
	double HurtTrunkDelayS = 0.0;
	double HurtTrunkWithinS = 0.0;
	double HurtTrunkS = 0.0;
	/**
	 * The night of 8 to 9 December 2026 (life.hurt_trunk_lying; decision 517): a body that lies, struck on the belly or the chest
	 * from the side away from the floor with hurt_trunk_lying_from_ns or more (a thing dropped on it, a fist under the cover's line),
	 * lays a hand on the place as hurt_trunk has a standing body do, with hurt_trunk's delay, window and time, and begins no get-up
	 * while the hand is there. A cover that the hit begins (behaviour.protect) takes the place instead. 0: a lying body struck under
	 * the cover's line shows nothing but its fear.
	 */
	double HurtTrunkLying = 0.0;
	double HurtTrunkLyingFromNs = 0.0;
	double CommandLook = 0.0;
	double CommandLookS = 0.0;
	/**
	 * No two answers alike (theme T4 of the audit: the same blow twice was one motion played twice, both arms a mirror pair, the
	 * hand to the head on a timer). vary 1: at every hit that makes a standing body flinch the run's chance draws how this answer
	 * differs: the flinch's pose by up to vary_flinch of its size either way; each arm by itself by up to vary_arms of its share of
	 * the flinch's and the balancing poses (so the two arms are no mirror pair), eased over vary_in_s; the delays before the look
	 * at the blow and the palm on the struck place, and how long each is held, by up to vary_times either way. What the body does
	 * is the same; how much and how soon is this time's. A run without a seed draws nothing and every factor is 1: its hashes are
	 * those of vary 0. A session has a seed.
	 */
	double Vary = 0.0;
	double VaryFlinch = 0.0;
	double VaryArms = 0.0;
	double VaryTimes = 0.0;
	double VaryInS = 0.0;
	/**
	 * A cover that tires (theme T10 of the audit: a body that stays down afraid held one crunch for eight seconds, the head and
	 * both feet in the air). cover_tire 1: once the body has covered itself for cover_tire_after_s without a hit, the cover's
	 * muscles of the legs, the trunk and the neck go down to 1 - cover_tire_share of their strength over cover_tire_in_s, so the
	 * feet, the shoulders and the head come to rest on the floor; the arms keep the cover. A hit that starts a cover brings the
	 * whole strength back (over cover_tire_in_s again).
	 */
	double CoverTire = 0.0;
	double CoverTireAfterS = 0.0;
	double CoverTireInS = 0.0;
	double CoverTireShare = 0.0;
	/**
	 * Decision 435: a cover that peeks (theme T10 of the audit: the covered body never glanced at the one it fears). cover_peek 1:
	 * a body that stays down afraid under the head's cover, with the player near and no hit's cover on, now and then turns its head
	 * toward the player (behaviour.watch_lying's look let up to cover_peek_yaw_deg and cover_peek_pitch_deg past the gaze's own
	 * bounds), for cover_peek_s, in and out over cover_peek_in_s; the first peek
	 * cover_peek_after_s after the cover began and up to cover_peek_every_min_s later by the run's chance, the next ones
	 * cover_peek_every_min_s to cover_peek_every_max_s after the last by it. While it peeks its neck and trunk are not tired
	 * (life.cover_tire). 0: none, as before.
	 */
	double CoverPeek = 0.0;
	double CoverPeekAfterS = 0.0;
	double CoverPeekEveryMinS = 0.0;
	double CoverPeekEveryMaxS = 0.0;
	double CoverPeekS = 0.0;
	double CoverPeekInS = 0.0;
	double CoverPeekYawDeg = 0.0;
	double CoverPeekPitchDeg = 0.0;
	/**
	 * A lying body settles (themes T1 and T4 of the audit: every fall onto the back ended in one pose, both knees up side by side,
	 * and stayed in it). lie_rest 1: a body that lies on its back (told from where the trunk's front points, not from the way it
	 * fell) and has had no cover, no hold and no hand offered for lie_rest_after_s takes the rest pose poses.lie_back over
	 * lie_rest_blend_s; the legs' and the arms' muscles go to lie_rest_legs_nm_per_rad and lie_rest_arms_nm_per_rad (damping
	 * lie_rest_damping_s) to bring the limbs there and back to the lying body's own after lie_rest_hold_s. It settles as the pose is
	 * written or as its mirror image, by the run's chance. A get-up begun later rises from that pose. With lie_rest_after_s longer
	 * than getup.rest_s a body that gets up at its first chance never settles. On its front or a side it lies as it fell (tried:
	 * the prone pose raised the hips or the legs, and the palms' placing after it turned an arm's target 165 degrees in a frame).
	 */
	double LieRest = 0.0;
	double LieRestAfterS = 0.0;
	double LieRestBlendS = 0.0;
	double LieRestHoldS = 0.0;
	double LieRestLegsNmPerRad = 0.0;
	double LieRestArmsNmPerRad = 0.0;
	double LieRestDampingS = 0.0;
	/**
	 * Decision 476's night (7 December 2026; a fresh reader of the films: "forearms raised toward the sky while lying on his back"):
	 * 1: a body that lies on its back (as life.lie_rest reads it) holds poses.lie_back's arms at once, over lie_rest_blend_s, and
	 * not the arms of the pose it fell in (bent at the elbow and raised for a fall to the side or forward: lying on the back they held
	 * the hands 20 to 30 cm over the floor until the rest pose came, 1.8 s later, or never for a body that got up at its first chance).
	 * Its legs keep the fall's pose until the rest. Kept through a get-up begun from it; let go as the body turns off its back. 0: as
	 * before, bit for bit.
	 */
	double SupineArms = 0.0;
	/**
	 * Decision 486 (8 December 2026, the night's question 1): the arms let down at once on the back are brought there by muscles of
	 * their own, as life.lie_rest's limbs are, in over lie_rest_blend_s and held supine_arms_hold_s more, then the lying body's own
	 * again. The lying arms alone (6 N*m/rad, damping 0.8 s) let the forearm down by its weight over about 2 s; with their damping lower
	 * for every lying body (0.2 s) the hand came down by its weight and struck the floor at 0.3 m/s as a get-up began. Only while the
	 * body lies; a cover's muscles take over by its share.
	 */
	double SupineArmsNmPerRad = 0.0;
	double SupineArmsDampingS = 0.0;
	double SupineArmsHoldS = 0.0;
	/** Decision 493 (8 December 2026), 1: a cover, a palm on the body or an offered hand that takes the arms of a body letting them down
	 *  on its back ends those arms' own muscles at once, and its pose comes in on the lying body's muscles, as before decision 486; 0:
	 *  they go over life.lie_rest_blend_s (their damping, 0.2 s, slowed a head's cover begun 0.5 s after lying, and its elbows stood
	 *  45.26 cm apart for 44.85, over C43's 45). */
	double SupineArmsYield = 0.0;
	/**
	 * The neck's reflex (theme T2 of the audit: the head lolls to the neck's end stop while the trunk is thrown about). neck_reflex
	 * 1: on its feet, as the head is turned from where the pose asks it to be, seen from the chest, by more than neck_reflex_from_deg
	 * (a head hung or turned on purpose is where it is asked, and no reflex), the neck's tone goes up:
	 * its stiffness to neck_reflex_stiffness times and its damping to neck_reflex_damping times at neck_reflex_full_deg and beyond
	 * (with the tone's own rise and fall, tone.rise_s and tone.fall_s). Under the first angle the neck is as it was: a blow throws
	 * the head as before, and the reflex catches it on the way. Not falling (fall.head has the neck), lying or getting up. Nor for
	 * neck_reflex_after_head_hit_s after a hit on the head or the neck itself: a neck that stiffened under a blow on the head passed
	 * the blow to the trunk, and a slap that had cost three steps cost seven.
	 */
	double NeckReflex = 0.0;
	double NeckReflexAfterHeadHitS = 0.0;
	double NeckReflexFromDeg = 0.0;
	double NeckReflexFullDeg = 0.0;
	double NeckReflexStiffness = 0.0;
	double NeckReflexDamping = 0.0;
	/**
	 * The stance closed as the end of the recovery (theme T8 of the audit: the body stood in a wide stance for 1.2 to 2 s after
	 * its last step, rocked over it, and then stepped again, which read as a new loss of balance). regroup_soon 1: within
	 * regroup_soon_within_s of the landing of a step for balance of this stand, a stance no more than regroup_soon_max_cm from
	 * its own is closed after regroup_soon_wait_s of standing quietly instead of balance.regroup_wait_s. Not a body that rose
	 * from a get-up (its feet are the get-up's), nor one led by a clip, nor after a step asked from outside.
	 */
	double RegroupSoon = 0.0;
	double RegroupSoonWaitS = 0.0;
	double RegroupSoonWithinS = 0.0;
	double RegroupSoonMaxCm = 0.0;
	/**
	 * Decision 532 (9 December 2026, under the owner's delegation of 8 December, night): a foot that a thing with weight struck from above
	 * (decision 530's look down at it) is pulled out from under it, a step of this many cm away from where it was struck, this long after
	 * the blow; the stance is closed afterwards by the regrouping step. 0: the foot stays where it is.
	 */
	double PullFootOutCm = 0.0;
	double PullFootOutAfterS = 0.0;
	/**
	 * The least time a regrouping step shifts the weight before its foot lifts (the audit's closing: after a hand let go of an arm
	 * the body's regrouping step of 13 to 16 cm lifted its foot 0.011 s after it was asked, the foot still carrying 55% of the
	 * weight, and the body went over the other foot and out: a step of 40 to 48 cm to the side, in two runs of five; decision
	 * 123's finding for a follow, on a regrouping step). 0: as before.
	 */
	double RegroupShiftMinS = 0.0;
	/** No neck reflex while the chest goes the way it faces faster than this, m/s (the closing: a head tied to a trunk shoved down forward meets the floor first). 0: no such bound. */
	double NeckReflexForwardMps = 0.0;
	/** The hands laid on a struck thigh or chest are aimed this far into the surface, fingers first, degrees (the closing: a hand that hovers). 0: flat, as before. */
	double HurtPalmTiltDeg = 0.0;
	/**
	 * After audit 10 (decision 371): the place of the hand on a hurt thigh is taken no further from the shoulder than this share of the
	 * arm's length to the wrist, with the palm's middle beyond it: up the thigh from the bruise until it is so, and again as the body
	 * straightens. 0: within a straight arm, as it was (the hand hung beside the thigh, its palm turned back).
	 */
	double HurtLegReachShare = 0.0;
	/**
	 * After audit 10 (decision 372): where the elbow of the hand on a struck chest or shoulder goes, as parts of a direction in the
	 * body's frame: out to its side, forward and down. All 0: the palm's own (behaviour.palm_elbow_low_*: down and back by the side).
	 */
	double HurtTrunkElbowOut = 0.0;
	double HurtTrunkElbowFore = 0.0;
	double HurtTrunkElbowDown = 0.0;
	/**
	 * Decision 371: while the hand lies on a hurt thigh the trunk is bent to it, poses.hurt_thigh by this share, in over
	 * hurt_leg_bend_in_s and out over hurt_leg_bend_out_s; the hand then begins on a body that stands. 0: no bend, as it was.
	 */
	double HurtLegBend = 0.0;
	/** Decision 371: how far round the thigh the hand's place is turned, from the side of the bruise (0) toward the side of the body, where the arm hangs (1). */
	double HurtLegTurn = 0.0;
	/** Decision 371: the thigh's hand is aimed this far into the surface, fingers first, degrees (the chest's: hurt_palm_tilt_deg). */
	double HurtLegTiltDeg = 0.0;
	double HurtLegBendInS = 0.0;
	double HurtLegBendOutS = 0.0;
	/** 1: a standing body led by a clip whose pelvis is more than thresholds.fall_pelvis_drop_cm under where the clip has it has its lead dropped and judges itself (the closing's third reading). */
	double LeadFall = 0.0;
	/**
	 * The foot of a follow or a regrouping step that has left the floor steps (the owner on audit 10's films of a second blow,
	 * 5 December 2026: "the legs spread apart; they must not"). The step's foot lifts only when the capture point is foreseen
	 * inside the support the step gives, and from a straddle of 83 cm that never came: the body rose over the other foot, the
	 * stepping foot hung clear of the floor for 0.6 s and the body tipped back onto it, 1.3 s in all, and stepped wide again.
	 * follow_lifted_s: once that foot has carried nothing for this long while the other stands, the step begins, and swings in
	 * follow_lifted_time_s. 0: as before.
	 */
	double FollowLiftedS = 0.0;
	double FollowLiftedTimeS = 0.0;
	/** How high that follow's foot is lifted at the swing's middle, cm, if more than balance.step_lift_cm (0: as any step). */
	double FollowLiftedLiftCm = 0.0;
	/** The most that follow's foot may carry and count as lifted, N (0: only a foot that carries nothing). */
	double FollowLiftedBelowN = 0.0;
	/** How far that follow's foot has to go, cm, for follow_lifted_lift_cm and follow_lifted_below_n to count: a follow from a wide stance (0: none does). */
	double FollowLiftedWideCm = 0.0;
	/**
	 * AQ-20's part (the owner's words on film 8, 11 December 2026): how far inside the support to come the capture point has to be, cm,
	 * for a follow's foot that has left the floor to step (balance.regroup_margin_cm's figure: as before). At 1 a body kicked at the
	 * knee stood two seconds on one foot with the other hanging, its capture point 4.7 cm inside for 5, gave the follow up and fell.
	 */
	double FollowLiftedMarginCm = 0.0;
	/**
	 * How far apart a step for balance may leave the two feet, bone to bone, cm (the same films: a step back of 45 cm and then
	 * a step of 56 cm with the other foot, to a side and forward, each within the reach of its own foot, left the feet 83 cm
	 * apart on a diagonal, a split no leg stands in). An ellipse about the other foot: straddle_side_cm across the body,
	 * straddle_fore_cm along it (a step to the side opens wider than a lunge; held to one circle, the side steps of a body
	 * struck into a wall came short and it fell twice as often). A step's target outside it is brought in along the line to
	 * that foot. Either at 0: no such bound, as before.
	 */
	double StraddleSideCm = 0.0;
	double StraddleForeCm = 0.0;
	double StraddleBelowNs = 0.0;
	/**
	 * The arms against the stepping leg (theme T3 of the audit: in a stagger both arms go out as one mirror pair and hold it for
	 * half a second to a second, through the steps). Above 0, while a foot of a step is in the air the balance pose of the arm on
	 * that foot's side is 1 - arm_swing of itself and the other arm's 1 + arm_swing, as a walking person's arm goes against the
	 * leg; each comes in and goes over arm_swing_in_s. 0: both arms alike, as before.
	 */
	double ArmSwing = 0.0;
	double ArmSwingInS = 0.0;
	/**
	 * A rising body that is struck stops and looks (theme T6 of the audit: a punch of 30 N*s at a body on its knees gave the same
	 * film as no punch). rise_hit 1: a hit of rise_hit_from_ns or more felt while getting up holds the clip where it is for
	 * rise_hit_pause_s and lets it run again over rise_hit_back_s, and the head turns toward where the blow came from as a standing
	 * body's does (behaviour.look_*). The carry's yield to the hit is the get-up's own (getup.carry_yield_ns), as before.
	 */
	double RiseHit = 0.0;
	double RiseHitFromNs = 0.0;
	double RiseHitPauseS = 0.0;
	double RiseHitBackS = 0.0;
	/**
	 * The step that fails (theme T7 of the audit: every fall tips over two feet that stay side by side, the legs one mirror pair
	 * from the blow to the floor). fall_step 1: as a fall begins, one leg is thrown out the way the body goes, the turns of
	 * poses.fall_step_back, fall_step_forward or fall_step_side added to the fall's pose over fall_step_in_s; backward and forward
	 * the leg is the one in the air if a step was under way, or else chosen by the run's chance. Let go over fall_step_out_s as
	 * the body lies, or for a cover or a body that hangs. Only a fall from the feet: not a get-up given up.
	 */
	double FallStep = 0.0;
	double FallStepInS = 0.0;
	double FallStepOutS = 0.0;
	/**
	 * The rise at a man's pace (theme T9 of the audit: from an upright kneel both feet are under the body a quarter second later
	 * and it stands in a second). rise_pace 1: the get-up's clip runs no faster than lets its pelvis rise at rise_pace_rise_mps and
	 * its feet move at rise_pace_foot_mps (0: no limit of that kind), and never slower than rise_pace_min of its pace.
	 */
	double RisePace = 0.0;
	double RisePaceRiseMps = 0.0;
	double RisePaceFootMps = 0.0;
	double RisePaceMin = 0.0;
	/**
	 * The rise onto the feet at the get-up's end (the owner, 5 December 2026: after a slow rise the body shifts its feet quickly, and
	 * the contrast shows): over the clip's last rise_end_s, in the clip's time, the clip runs rise_end_rate times its pace (1 or
	 * less, or rise_end_s 0: as before); the pelvis's rise is still held by rise_pace_rise_mps.
	 */
	double RiseEndS = 0.0;
	double RiseEndRate = 0.0;
};

/** How the weight torques are worked out ("muscles.weight_*"). */
struct FSandboxWeightTuning
{
	/** Smoothing of what the world pushes the bodies with, and of how much of the weight the world holds up. Seconds. */
	double FollowS = 0.0;
	/**
	 * Where the push under a standing foot comes from: 0 what the floor pushed it with; 1 a share of the weight by where the
	 * centre of mass lies between the soles, only while the body is upright. (Measured, the torque follows the push it makes:
	 * an integrator of the spring's error.)
	 */
	double LegsBy = 0.0;
	/**
	 * The ankle strategy as torques (0 or 1): the shift of the centre of pressure it asks for is a shift of where the floor
	 * pushes the feet that the leg torques are worked out from, bounded by the soles, and not a turn of the ankles' targets.
	 * With LegsBy 1.
	 */
	double AnkleAsTorque = 0.0;
	/**
	 * How much of what the assist wants of the pelvis, the chest and the head of an upright body is given by the legs and the
	 * trunk (0 to 1) and not by the world: a horizontal force and an upright torque are a push of the floor at a shifted
	 * place, bounded by the soles and by friction. What is cut off is not given back to the world. With LegsBy 1.
	 */
	double InternalShare = 0.0;
	/**
	 * R4, the legs (window 8): 1 gives the upright torque that InternalShare takes from the world (the pelvis's, the chest's and the head's
	 * added up) down the standing legs as torques of the hip, the knee and the ankle, each leg by its share of the load (a hip strategy:
	 * the floor answers by a shift of the centre of pressure, as far as the sole goes), instead of as a shifted push of the floor through
	 * the weight's torques; 2: by the hip alone (the knee and the ankle answer with their springs). 0: as N2 built it.
	 */
	double InternalHips = 0.0;
	/**
	 * R4's staircase (window 8): the stagger's hold on the pelvis is given only for this long after a hit (or while the body is
	 * pushed or held), then taken away over assist.stagger_hold_fade_s: a body's own steps (after a get-up, a regrouping, a step led
	 * by a pull) have none of the world's hold. Seconds; 0 off (the hold in every stagger, as before).
	 */
	double StaggerHoldAfterHitS = 0.0;
	/** ...taken away over this. Seconds. */
	double StaggerHoldFadeS = 0.0;
};

/** How a body that lies gets up ("getup.*"). */
struct FSandboxGetUpTuning
{
	/** A body that has lain still this long gets up. 0: it stays down. Seconds. */
	double RestS = 0.0;
	/** Time over which the muscles and the assist's pull come up from nothing as the get-up begins. Seconds. */
	double EaseS = 0.0;
	/** How fast the clip's time runs while the body keeps up: 1 as recorded. */
	double Rate = 0.0;
	/** The time in a clip by which its body stands; the rest of the clip is standing still. Seconds. */
	double EndS = 0.0;
	/**
	 * A body pressed down with this much or more does not push on: its clip waits, and the attempt is given up after
	 * stall_s. N; 0: it always pushes on. What presses is the force other simulated bodies (hands) put on the body in
	 * every frame of reactions.held_push_s. Between what one hand and two hands can press with, so that one hand
	 * slows a body that is getting up and two keep it down (owner's rule).
	 */
	double HoldForceN = 0.0;
	/** A get-up whose clip has waited this long without moving on is given up: the body lets go and lies, and tries again. Seconds. */
	double StallS = 0.0;
	/**
	 * ...and so is one whose clip has waited this long in all, counting only the time in which nothing pressed on the body. Seconds;
	 * 0: no such bound. A clip that moves on by a frame now and then never stands still for stall_s (under holds that slow it to a
	 * crawl and let go, the clip stands and goes in turns), and the body held one pose for up to 13 s once.
	 */
	double WaitS = 0.0;
	/** A pelvis this far from where the clip has it has been thrown off: the get-up is given up at once. cm. */
	double LostCm = 0.0;
	/** The body stands again once the clip is through and its pelvis is within this of upright, with both feet on the floor. Degrees. */
	double UprightDeg = 0.0;
	/**
	 * N7: how long the body lies depends on how it fell. The rest is RestS plus this per newton-second of the hardest hit felt
	 * from a second before the fall to the get-up, and at most RestMaxS (0: no bound). 0: RestS for every fall. s per N*s, s.
	 */
	double RestPerNsS = 0.0;
	double RestMaxS = 0.0;
	/**
	 * The led get-up (docs/active-ragdoll.md, part R1; the only get-up since R2's rest, the clip-following path and its switch
	 * getup.carry gone): every body of the character is pulled by the world toward where the clip has it (FSandboxCarry; the clip's
	 * pose chained on the body's own proportions), the clip runs at its rate without waiting for the pelvis or a foot and is not laid
	 * over the feet, and the old assist on pelvis and feet is off while getting up. The springs per kg of each body (CarryNPerMPerKg,
	 * CarryNmPerRadPerKg), their damping as a time (CarryDampingS), their caps in weights of the body and in N*m per kg
	 * (CarryMaxWeights over the floor, CarryMaxUpWeights upward: what the world may carry of each body's weight; it never pushes a body
	 * down; CarryMaxNmPerKg). They come up with the get-up's ease and go over CarryReleaseS, by their own clock, once the get-up has
	 * ended. A hit felt of CarryYieldNs or more takes all of the pull (below, HitBackS).
	 */
	double CarryNPerMPerKg = 0.0;
	double CarryNmPerRadPerKg = 0.0;
	double CarryDampingS = 0.0;
	/**
	 * Audit 10: a carry's target whose velocity changes by more than this in one tick has stepped, and for that tick its velocity
	 * before is kept (the damping toward a velocity made across a step is a blow). m/s; 0: none.
	 */
	double CarryStepMps = 0.0;
	double CarryMaxWeights = 0.0;
	double CarryMaxUpWeights = 0.0;
	double CarryMaxNmPerKg = 0.0;
	double CarryReleaseS = 0.0;
	double CarryYieldNs = 0.0;
	/**
	 * R2, decision 14 of docs/active-ragdoll.md: the hold of a led get-up taken body by body, and the clip slowed by the force
	 * (getup.hold_by_body, which chose R1's hold of the whole body instead, went in the audit of 28 November 2026).
	 * Each hold (a hand's grip, told by TellHolds) takes the carry's springs off its chain: the held body and, by
	 * HoldChain (0 the held body alone, 1 its chain to the pelvis without the pelvis, 2 with it, 3 with it and everything that hangs
	 * from the held body), the bodies toward the pelvis, alike. A chain's hold
	 * is the pull over HoldChainFullN (at most 1); a body keeps 1 - (1 - HoldChainShare) * hold of its springs. Every body, in a
	 * chain or not, also keeps no more than 1 - (the holds' pulls added) / HoldRestFullN (0: the rest is led whole). A press from
	 * contacts takes the springs off the whole body as before, up to
	 * HoldForceN. The clip runs at Rate times a pace that is 1 below HoldSlowFromN of force and 0 at HoldForceN, in proportion
	 * between; the force is the press, counted at HoldPressPace of itself (1: as a hold), and the holds together, as vectors added.
	 * Shares and the pace go down at once and back by CarryReleaseS. N, shares, modes. (getup.hold_chain_falloff and getup.hold_sum,
	 * decision 31's alternatives never chosen, went on 29 November 2026, decision 87.)
	 */
	double HoldChain = 0.0;
	double HoldChainFullN = 0.0;
	double HoldChainShare = 0.0;
	double HoldRestFullN = 0.0;
	double HoldSlowFromN = 0.0;
	double HoldPressPace = 0.0;
	/**
	 * R2, decision 20 of docs/active-ragdoll.md: while led every hit the body feels takes impulse / CarryYieldNs of the carry's share
	 * away (all of it at CarryYieldNs; hits that follow each other add up) and it comes back over HitBackS (a whole share in that
	 * time); no attempt is given up for the size of a hit: the blow moves the body and the get-up's own rules decide (lost_cm,
	 * stall_s). (getup.hit_by_impulse, which chose giving the attempt up at CarryYieldNs instead, went in the audit of 28 November
	 * 2026.) What a hit takes beyond the whole share is owed, so the share stays at 0 until HitBackS has given that much back
	 * (decision 34; getup.hit_overflow, whose 0 stopped the share at 0, was folded on 29 November 2026, decision 87). s.
	 */
	double HitBackS = 0.0;
	/**
	 * L4's half while getting up (decision 101: a head struck while it rises "seems not to move"): 1: a hit while led frees the struck
	 * body and the bodies next to it (its parent and its children in the carry's tree) of the world's pull at once and whole, and gives
	 * it back over HitBackS; the rest of the body keeps decision 20's share by the impulse. 0: only that share.
	 */
	double HitFreesPart = 0.0;
	/** How many steps of the carry's tree from the struck body are freed with it (1: its parent and its children). */
	double HitFreesLinks = 0.0;
	/** The impulse that frees them whole; less frees them in proportion. N*s. */
	double HitFreesFullNs = 0.0;
	/**
	 * R2, decision 22: above 0, a get-up starts from where the body is: the muscles' targets cross from the body's own pose to the
	 * clip's first pose over this time, and the carry's targets from where each body lay to where the clip has it, by the same share.
	 * 0: the clip's first pose taken whole, as before, bit for bit. s.
	 */
	double StartBlendS = 0.0;
	/**
	 * L6, step 2 (decision 101): 1, the start's cross goes part by part and in a person's order instead of the whole pose by one
	 * share: the trunk and the head from the beginning, the arms from StartArmsAt of the cross, the legs from StartLegsAt, each
	 * over StartPartShare of it, and the whole over StartOrderS (not shorter than StartBlendS). The carry's targets go with
	 * their own part. 0: one share for the whole pose, as before, bit for bit.
	 */
	double StartOrder = 0.0;
	double StartOrderS = 0.0;
	/**
	 * L6, step 3 (the roll's start; decisions 137 and 145): 1: a clip begun after a roll is crossed part by part too (StartOrder), over
	 * what is left of StartOrderS since the attempt began (the roll's time taken off; never less than StartBlendS): the clip's clock
	 * waits for the muscles, which come up from the roll's start, so nothing lags a clip that plays. 0: after a roll the whole pose
	 * crosses to the clip's by one share over StartBlendS (most rolls are over in a third of a second, and the clip's pose came in whole
	 * inside the gathering, from 0.77 s of the clip). 2 (C49, 7 December 2026): after a roll the gathering's whole StartOrderS, part by
	 * part, not cut by the roll's time (a roll of the staged turn takes about 3 s, which left the cut gathering nothing but StartBlendS).
	 */
	double StartOrderRoll = 0.0;
	/**
	 * C25 (7 December 2026, decision 476's night): 1: a clip begun after a roll crosses from the pose the muscles were asked for at the
	 * roll's end (Physics Control's cached target), not from the body's own pose. The roll's pose leads the body by up to 30 degrees
	 * in the trunk, its muscles at their cap; crossed from the body's pose, their targets stepped back by that in one tick and the
	 * trunk's torque fell from 300 N*m to nothing (the suite's largest jump in 117 scenarios, at every roll's end). 0: from the body's
	 * own pose, as before, bit for bit.
	 */
	double StartFromTarget = 0.0;
	/**
	 * C33 (8 December 2026, decision 476's night): an attempt given up while the pelvis is less than this over the floor (cm) goes
	 * straight to lying, not through a fall. Given up afraid at its clip's first tick, a body face down was put into the fall's pose,
	 * whose crouch drew its knees under it; the hips rose and the cover tipped it onto its side, the pelvis down at 1.3 m/s (the stand
	 * with a viewer near, seed 1, trial 3). 0: every attempt given up falls, as before, bit for bit.
	 */
	double GiveUpLieCm = 0.0;
	/** C49 (7 December 2026): 1: a led clip slows while the pelvis lags its tilt, from lag_pace_from_deg off the clip's pelvis (no
	 *  slower) to lag_pace_to_deg (lag_pace_min of its pace), smoothly between. After a roll the muscles are up and the clip ran at its
	 *  pace from its first tick, its pelvis rising 70 to 100 degrees ahead of the body's, which the carry then pulled after it. 0: off. */
	double LagPace = 0.0;
	double LagPaceFromDeg = 0.0;
	double LagPaceToDeg = 0.0;
	double LagPaceMin = 0.0;
	/** Over this long from when the attempt's clip was laid (its last LagPaceFadeS fading out); after it the clip keeps its pace
	 *  whatever the lag, so that a body that cannot follow still reaches the waits that give an attempt up. */
	double LagPaceS = 0.0;
	double StartArmsAt = 0.0;
	double StartLegsAt = 0.0;
	double StartPartShare = 0.0;
	/**
	 * L8 (decision 193, the twitch in the first second of a get-up by a clip): 1, within the legs' part of an ordered start
	 * (StartOrder) the knees, feet and toes cross from StartKneesAt of the cross and the thighs from StartLegsAt, so that a knee is
	 * straight before its thigh turns: a thigh twisted by up to 94 degrees from the clip's first pose with its knee bent swung the
	 * shin up in an arc and both legs rose off the floor and fell back. 0: the whole leg by one share, as before, bit for bit.
	 */
	double StartKneesFirst = 0.0;
	double StartKneesAt = 0.0;
	/**
	 * L8 (decision 193): above 0, while the muscles of a get-up by a clip that did not begin with a roll come up from nothing, each
	 * keeps at least this share of the get-up's full damping (a damper with no spring; its own damping passes it as the strength
	 * comes up). 0: as before, bit for bit.
	 */
	double EaseDampingFloor = 0.0;
	/**
	 * The authority rule after an attempt (the audit of 28 November 2026; docs/recon/window3_plan.md, stage 1). 1: (a) a hit that gives
	 * an attempt up to cover the struck place takes the world's pull by its impulse first, as a hit does while led (decision 20); (b) a
	 * hit takes the pull in the same way while it fades after an attempt, whatever the state; and the marks of an attempt given up afraid
	 * or to cover a place are cleared as the next attempt begins. 2: also (c), a body that lies lets what is left go by the get-up's own
	 * release (CarryReleaseS), not by behaviour.lower_release_s. 0: as before, bit for bit (a covering hit gave the attempt up before it
	 * was judged, and the pull after an afraid attempt faded over lower_release_s into Lying, where no hit took it). 0, 1 or 2.
	 */
	double StrictRelease = 0.0;
	/**
	 * R2, step 8 (docs/recon/r2_step8_plan.md; the only choice since R2's rest, the rule by the pelvis's lean, getup.clip_* and the
	 * switch getup.match gone): a get-up's clip, the time it starts at and where it is laid come from the motion library and its
	 * matcher (FSandboxMotionMatcher): the lying body against the first MatchWindowS of every get-up the library lets the matcher
	 * choose, and their mirror images, by the places of its pelvis, trunk, hands, elbows, feet and knees (weights MatchPelvis to
	 * MatchKnees), turned about the vertical and moved over the floor to lie on the body's, and by how the pelvis and the chest lean
	 * (MatchUpCmPerDeg: a degree counted as that many cm); the variant whose attempt was just given up, and its mirror image, cost
	 * MatchGivenUpCm more. The weights also weigh the start's measure (FSandboxGetUpStart::OffCm). s, weights, cm per degree, cm.
	 */
	double MatchWindowS = 0.0;
	double MatchPelvis = 0.0;
	double MatchTrunk = 0.0;
	double MatchHands = 0.0;
	double MatchElbows = 0.0;
	double MatchFeet = 0.0;
	double MatchKnees = 0.0;
	double MatchUpCmPerDeg = 0.0;
	double MatchGivenUpCm = 0.0;
	/**
	 * Decision 51: a second of a get-up that a start in the clip leaves out costs this many cm in the matcher's choice, so that a clip
	 * begun late (and so shorter than C21's 2.6 s) has to lie that much nearer the body. 0: no such price, bit for bit as before. cm/s.
	 */
	double MatchLateCmPerS = 0.0;
	/**
	 * R2, step 9 (the owner's decision 50; docs/recon/r2_rest_plan.md): Roll 1, a body that begins an attempt lying on its side (its
	 * hips' line RollSideDeg or more from level) first rolls onto its back or its front by its own muscles, asked for poses.roll_to_back
	 * or poses.roll_to_front (written for a body on its left side, mirrored for the right), with no pull from the world; the roll is
	 * done once the hips' line is within RollDoneDeg of level, or after RollS whatever it reached, and the matcher then starts the clip
	 * from the body as it lies. RollWay: 0 by where the front looks (down: onto the front), 1 always onto the front, 2 always onto the
	 * back. With Roll 1 the matcher leaves out the get-ups that begin on a side (decision 38: C27 from the back and the front). 0: no
	 * roll, bit for bit as before. Degrees, s.
	 */
	double Roll = 0.0;
	double RollSideDeg = 0.0;
	double RollDoneDeg = 0.0;
	double RollS = 0.0;
	double RollWay = 0.0;
	/**
	 * The time over which the roll's pose comes in (eased); from then to RollS it goes on to RollPush times its angles, so that the
	 * target keeps moving through the roll (C19: no pose held still while getting up) and the roll is pressed home. s, a factor.
	 */
	double RollBlendS = 0.0;
	double RollPush = 0.0;
	/**
	 * L6 again (decision 193): 1: the roll in two stages, as a person rolls: first the limbs go to their supports (the support pose's
	 * arms and legs, the trunk and the head kept as they lay) over RollLimbsS, then the trunk and the head turn over them over
	 * RollTrunkS; the push (RollPush) only after both. 0: the roll as R2 made it. 0 or 1, s, s.
	 */
	double RollStaged = 0.0;
	double RollLimbsS = 0.0;
	double RollTrunkS = 0.0;
	/**
	 * Decision 384 (the owner's yes of 5 December 2026): 1: a body that would get up from its back turns over a side onto its front
	 * first, by its own muscles and with no pull from the world, as it rolls from a side, and a body on its side rolls onto its
	 * front: the stages' poses (poses.turn_gather, turn_push, turn_over, turn_settle) come in over TurnGatherS, TurnPushS, TurnOverS
	 * and TurnSettleS; the push ends once the hips' line is TurnSideDeg from level and the going over once the front looks down
	 * within getup.roll_done_deg, each at the latest TurnWaitS after its pose has come in; the settling lasts its time (0: none).
	 * Needs getup.roll. 0: no turn. 0 or 1, s, s, s, s, s, degrees.
	 */
	double TurnFront = 0.0;
	/**
	 * Decision 524: a body on its back that turns onto its front (turn_front) turns over the side that is clear, when the side it would
	 * turn over has something beside it (a crate, a table's leg, a wall) and the other has nothing: a person rolls away from what lies
	 * beside them. Looked for in a box beside the trunk, a body's width out, from just over the floor to the height of a lying shoulder.
	 * 0 or 1; 0: the side as the body lies.
	 */
	double TurnAway = 0.0;
	/**
	 * Decision 387 (the owner's word on the turn's film: the far hand is to be a support at once): 1: as the body goes over, the hand
	 * of the side that comes over is laid on the floor where its shoulder will come down, TurnPalmOutCm out from it and TurnPalmBackCm
	 * toward the feet, the palm down and the elbow up, over TurnPalmBlendS, and stays there; propped on it, the body does not settle:
	 * its clip, one from the front, begins TurnPalmPropS later, and the hand is let go over TurnPalmReleaseS, TurnPalmHoldS into the
	 * clip. 0: the arms as the poses have them. 0 or 1, cm, cm, s, s.
	 */
	double TurnPalm = 0.0;
	/** The hand is laid once the front looks down and the hips are this far from level or less. deg. */
	double TurnPalmFromDeg = 0.0;
	double TurnPalmOutCm = 0.0;
	double TurnPalmBackCm = 0.0;
	double TurnPalmBlendS = 0.0;
	double TurnPalmReleaseS = 0.0;
	/** How long the body stays propped on the hand that came over, its front down, before its clip begins (after TurnPalmBlendS). s. */
	double TurnPalmPropS = 0.0;
	/** How long into the clip that follows the hands stay where the turn laid them: the push off the floor is made from them. s. */
	double TurnPalmHoldS = 0.0;
	double TurnGatherS = 0.0;
	double TurnPushS = 0.0;
	double TurnOverS = 0.0;
	double TurnSettleS = 0.0;
	double TurnWaitS = 0.0;
	/**
	 * C49 (decision 459): a body propped on the hand that came over, which does not settle, first frees the arm it lay on for this
	 * long: that arm alone goes to the settled pose's (raised, turned out, the elbow bent) while the other stays on its prop, and the
	 * clip begins after it. Without it the arm stayed under the chest and was flung out ahead at 5 to 8 m/s as the clip began. 0: no
	 * such stage, as before. s.
	 */
	double TurnFreeS = 0.0;
	/**
	 * Decision 491 (8 December 2026): a turn onto the front that ends propped on the hand that came over is matched against its clips
	 * from this time of each on, as a body over a surface is (decision 202): from a clip's first frame, flat on the front, the body up
	 * on its arm was drawn down flat, lay there about a second and rose again. 0: every key of the window, as before. s.
	 */
	double TurnPropFromS = 0.0;
	/**
	 * C49 (decision 459): a roll that is over waits, up to roll_still_s, for the trunk (the pelvis and the chest) to turn slower than
	 * roll_still_dps before its clip is chosen and laid. Begun while the body still turned, the clip was laid where the body was and the
	 * body went on turning, up to 50 degrees past it, and was brought back, the hands at 3 to 7 m/s. 0: no wait, as before. s, deg/s.
	 */
	double RollStillS = 0.0;
	double RollStillDps = 0.0;
	/** 1: a turn that ends propped on its hand waits too; 0: it rises from the prop at once (it rolled back onto its back as it waited). */
	double RollStillPropped = 0.0;
	double TurnSideDeg = 0.0;
	/**
	 * R2, step 10 (docs/recon/r2_rest_plan.md), each with the matcher and each 0 bit for bit as before:
	 * FitSurface 1: the clip's floor is what the pelvis lies on as the clip begins (a sweep down, read only), not the floor last stood on;
	 * FitFloor, 0 to 1: that share of the motion library's fit of each key (FSandboxMotionVariant::FitCm: the bones the recording has on
	 * its floor laid on it with this body's shapes) raises or lowers the reference, followed over FitEaseS so that it never jumps;
	 * FitFreeZ 1: a body the recording has on its floor that touched the world in the last step gets no vertical spring or damping from
	 * the carry (the floor carries it; decision 30's damping downward goes where it pressed). s.
	 */
	double FitSurface = 0.0;
	/**
	 * FR-63 (decision 146; the seventh window): 1: a body whose pelvis is OverSurfaceCm or more over the floor last stood on while both
	 * feet are within OverFeetCm of it (bent over a tabletop with its feet on the floor, or slumped on a seat) gets up by the part of a
	 * clip that fits it wherever it lies in the clip (the matcher's window the whole clip, no cost for a late start), laid on the floor
	 * under its feet, not on what the pelvis lies on: a body over the table straightens up from it as the clips' last second does. 0:
	 * every get-up begins within the clips' first MatchWindowS on what the pelvis lies on (a body over the table was given up at its
	 * first tick until it slid off). cm.
	 */
	double OverSurface = 0.0;
	double OverSurfaceCm = 0.0;
	double OverFeetCm = 0.0;
	/** Such a body is matched by its feet and knees alone against the clips' keys from OverFromS on (the part that straightens up), and
	 * its attempt is given up as lost at OverLostCm (its pelvis starts over the table, ahead of the feet). s, cm. */
	double OverFromS = 0.0;
	/** ... and no later than OverToS (short of EndS, where the clip stands and stops: started there it would never play). s. */
	double OverToS = 0.0;
	/** Above 0: upright at the clip's end this long without a break, one foot carrying StoodOneFootShare of the weight, the body has stood. s. */
	double StoodOneFootS = 0.0;
	/** 1: a body getting up that the carry holds is not taken for one held up by the world (the attempt is not given up for it). */
	double HeldUpCarry = 0.0;
	/** Above 0: the carry eases off while both feet carry nothing and it gives more than this share of the weight upward (R7). */
	double LiftCapShare = 0.0;
	/** ... over this long, and comes back over LiftBackS. s. */
	double LiftDropS = 0.0;
	double LiftBackS = 0.0;
	/** Once easing, it goes on until the lift is under this share of the cap. */
	double LiftReleaseShare = 0.0;
	/** The share of the body's weight that one foot carries for StoodOneFootS. */
	double StoodOneFootShare = 0.0;
	/**
	 * Decision 201: a body that has got up keeps the stance it rose in while its feet are within this of the stance's (cm): no step
	 * to gather the stance after the get-up (the clips end in a stance some 28 cm from the body's, and the gathering step with its
	 * weight shift was a body that "moves its knees and lifts a foot" when it is only to stand). A later stumble gathers it as before.
	 * 0: gathered after every get-up.
	 */
	double KeepRisenStanceCm = 0.0;
	/** Both shins' middles at least this far over that floor (kneeling or on all fours they lie on it). cm. */
	double OverShinsCm = 0.0;
	double OverLostCm = 0.0;
	/**
	 * Decision 202 (FR-63; decisions 146, 185): a body that lies bent over a tabletop gets up leaning on it with its palms. TablePalms 1:
	 * such a body (OverSurface's test: its pelvis OverSurfaceCm over the floor under it, both feet within OverFeetCm of that floor and both
	 * shins OverShinsCm over it) with a fixed surface under a shoulder begins its get-up by laying each palm that finds the surface on it:
	 * TablePalmOutCm out from under its shoulder and TablePalmBackCm toward its hips, the fingers along the trunk, the body held in the pose
	 * it lay in while the muscles come up; the palm comes over TablePalmBlendS to TablePalmApproachCm above the surface, goes down over
	 * TablePalmInS and is pressed TablePalmPressCm into it; the arm's muscles TablePalmStrength times as strong by the palm's weight. After
	 * TablePalmS the clip begins. 0: no palms, bit for bit as before. cm, s.
	 */
	double TablePalms = 0.0;
	double TablePalmOutCm = 0.0;
	double TablePalmBackCm = 0.0;
	double TablePalmApproachCm = 0.0;
	double TablePalmPressCm = 0.0;
	double TablePalmBlendS = 0.0;
	double TablePalmInS = 0.0;
	double TablePalmS = 0.0;
	double TablePalmStrength = 0.0;
	/** A surface is a tabletop for the palms TablePalmMinCm or more over the floor under the body; a wrist is kept TablePalmReachMinShare of
	 * the arm's length or more from its shoulder (out along the surface): placed nearer, the elbow turns over. cm. */
	double TablePalmMinCm = 0.0;
	double TablePalmReachMinShare = 0.0;
	/**
	 * The arm's strength while its palm is on its way (a hand held back by the edge or by the tabletop's friction would push the body off
	 * it), and the time over which it comes to TablePalmStrength once the palm lies on the surface; a palm that does not lie on it by the
	 * palms' end is let go. s.
	 */
	double TablePalmTravelStrength = 0.0;
	double TablePalmOnS = 0.0;
	/** A palm whose middle is within this of the surface lies on it (the hand's shape at its heel and fingers holds the middle off). cm. */
	double TablePalmOnCm = 0.0;
	/**
	 * Decision 209: each hand first rises clear of the tabletop where it is, TablePalmLiftBackCm back along the trunk, over TablePalmLiftS
	 * (then to its place over TablePalmBlendS and down over TablePalmInS); its palm turned down beyond what the forearm gives faded from
	 * TablePalmAimFadeFromDeg to TablePalmAimFadeToDeg away (To not above From: never faded, held to the wrist's range). s, cm, deg.
	 */
	double TablePalmLiftS = 0.0;
	double TablePalmLiftBackCm = 0.0;
	/** A hand below the tabletop goes this far out to its own side as it rises (decision 210). cm. */
	double TablePalmLiftOutCm = 0.0;
	double TablePalmAimFadeFromDeg = 0.0;
	double TablePalmAimFadeToDeg = 0.0;
	/** Decision 209: the clip's pace after the push from a tabletop (getup.rate's for every other get-up). */
	double TableRate = 0.0;
	/** A hand that lies by the surface's edge is laid this much further in (a palm on the very edge slid off it as the trunk rose). cm. */
	double TablePalmEdgeCm = 0.0;
	/** The way the elbow of a palm on the tabletop goes, in the body's own frame: out to its side, back (away from the front) and down (toward the feet). */
	double TablePalmElbowOut = 0.0;
	double TablePalmElbowBack = 0.0;
	double TablePalmElbowDown = 0.0;
	/** Decision 209: the palm this far ahead of the shoulder along the trunk (its forearm then lies low over the tabletop and the palm flat on it,
	 * where beside the chest the forearm stood up and the wrist could not lay the palm down), and the elbow toward the front (the tabletop). cm. */
	double TablePalmAheadCm = 0.0;
	double TablePalmElbowFore = 0.0;
	/**
	 * Decision 202, the push (with TablePalms; decision 209: palms are never laid without the get-up they lead to): the clip that follows is
	 * the over-surface one (as OverSurface), its start crossed from the pose the body lay in over TablePushS (the trunk over the whole of it,
	 * the legs from TablePushLegsAt of it on), the clip's clock waiting for the cross; the palms stay where they lie and the carry leaves
	 * their arms; each palm is let go over TableReleaseS once its wrist is TableReleaseShare of the arm's length from its shoulder, or at the
	 * cross's end. s.
	 */
	double TablePushS = 0.0;
	double TablePushLegsAt = 0.0;
	/**
	 * Decision 211: in the push the pelvis begins at once, the legs at TablePushLegsAt, the lower back at TablePushSpineAt, the chest at
	 * TablePushChestAt, the neck and head at TablePushHeadAt of it, each over TablePushPartShare of the push (one share: the body rose as one
	 * piece about its feet, "like a missile raised on its launcher"). Shares of the push.
	 */
	double TablePushSpineAt = 0.0;
	double TablePushChestAt = 0.0;
	double TablePushHeadAt = 0.0;
	double TablePushPartShare = 0.0;
	/**
	 * Decision 212: TableStep 1: once the push is TableStepAt on, the foot farther behind the pelvis steps TableStepCm forward under the
	 * body over TableStepS, lifted TableStepLiftCm at the middle, set down flat along the trunk's way, its placement coming in over
	 * TableStepBlendS; the world leaves that leg, and the foot stays where it was set down until the get-up ends. 0: none. Share, cm, cm, s, s.
	 */
	double TableStep = 0.0;
	double TableStepAt = 0.0;
	double TableStepCm = 0.0;
	double TableStepLiftCm = 0.0;
	double TableStepS = 0.0;
	double TableStepBlendS = 0.0;
	double TableReleaseShare = 0.0;
	double TableReleaseS = 0.0;
	/**
	 * Decision 202, its third step: TableLegs 1 (with TablePalms): the clip after the push is matched against the keys from TableFromS to
	 * TableToS instead of OverFromS to OverToS: its legs nearly straight, they come under the body as the arms push, where from the
	 * over-surface part's own start the body sank into the clip's crouch after the push and rose again. 0: OverFromS to OverToS. s.
	 */
	double TableLegs = 0.0;
	double TableFromS = 0.0;
	double TableToS = 0.0;
	double FitFloor = 0.0;
	double FitEaseS = 0.0;
	double FitFreeZ = 0.0;
	/**
	 * R2, step 11 (the owner's decision 18): Drag 1, holds that together pull with DragForceN or more, or that move the pelvis along
	 * their pull at DragMps or faster, for DragS, give a get-up up at once, the world letting go of every body at once, and keep the
	 * next from beginning until the body has not been dragged for DragFreeS. 0: none of it, bit for bit as before. N, s, m/s, s.
	 */
	double Drag = 0.0;
	double DragForceN = 0.0;
	double DragS = 0.0;
	double DragMps = 0.0;
	double DragFreeS = 0.0;
	/**
	 * R2, step 12 (FR-43; the owner's decisions 19 and 48): what an arm held by a hand does while the body gets up by its clip.
	 * ArmAnswer: 0 nothing (bit for bit as before); 1 by the body's state (braced: pulls the arm in; otherwise yields); 2 always yields;
	 * 3 always pulls in. Yielding, the held arm's muscles go to ArmYieldScale of their strength and its hand is placed ArmReachCm beyond
	 * the holding point along the pull (it reaches after the hand instead of being drawn straight); pulling in, they go to ArmPullScale
	 * and the hand is placed ArmPullInCm from its shoulder toward the holding point (the elbow bends, the body draws the arm). cm.
	 */
	double ArmAnswer = 0.0;
	double ArmYieldScale = 0.0;
	double ArmReachCm = 0.0;
	double ArmPullScale = 0.0;
	double ArmPullInCm = 0.0;
	/** The time over which a held arm's placed hand follows its answer's point (no step at the answer's start or change). s. */
	double ArmFollowS = 0.0;
};

/**
 * The motion library (R2, step 8; FSandboxMotionLibrary): the list of recorded clips it reads ("motion.library", a path from the
 * project's folder) and when a body of a clip counts as touching the clip's floor: its lowest point within ContactCm of it, moving
 * slower than ContactMps.
 */
struct FSandboxMotionTuning
{
	FString Library;
	double ContactCm = 0.0;
	double ContactMps = 0.0;
};

/** Which bones the balance assist holds ("rig.pelvis" and so on). Each must have a body in the physics asset. */
struct FSandboxBodyRig
{
	FName Pelvis;
	FName Chest;
	/** The body that carries the head; in the NPC's physics asset head and neck are one body on neck_01. */
	FName Head;
	/**
	 * The bone whose body carries the head in an asset that has a head of its own on top of the one Head names (the neck);
	 * none: Head is the head, whatever the asset has.
	 */
	FName HeadIfOwn;
	FName FootLeft;
	FName FootRight;

	bool operator==(const FSandboxBodyRig& Other) const
	{
		return Pelvis == Other.Pelvis && Chest == Other.Chest && Head == Other.Head && HeadIfOwn == Other.HeadIfOwn && FootLeft == Other.FootLeft && FootRight == Other.FootRight;
	}
};

/**
 * Everything that shapes how the active ragdoll behaves. The values live in Config/Tuning/body.json and
 * reach the code through FromParams; a default-constructed tuning is empty and does not validate.
 */
struct SANDBOXBODY_API FSandboxBodyTuning
{
	FSandboxBodyRig Rig;

	FSandboxMuscleTuning Spine;
	FSandboxMuscleTuning Neck;
	FSandboxMuscleTuning Arms;
	FSandboxMuscleTuning Legs;
	FSandboxMuscleTuning Toes;
	FSandboxWeightTuning Weight;
	FSandboxJointScale Joints[SandboxJointKindCount];
	FSandboxToneTuning Tone;
	FSandboxFallAimTuning FallAim;
	FSandboxPerceptionTuning Perception;
	FSandboxBehaviourTuning Behaviour;
	FSandboxLifeTuning Life;
	/** The values of the joint whose child is this bone (its kind with the side taken off); null for a bone of no kind. */
	const FSandboxJointScale* JointScale(FName ChildBone) const;
	/** The same by the kind's index (JointKindOf, kept by the controller's table of bones); null for -1. */
	const FSandboxJointScale* JointScaleOfKind(int32 Kind) const { return Kind >= 0 && Kind < SandboxJointKindCount ? &Joints[Kind] : nullptr; }
	/** The index into SandboxJointKinds of the joint whose child is this bone (its name with the side taken off), -1 for none. */
	static int32 JointKindOf(FName ChildBone);

	FSandboxAssistTuning Pelvis;
	FSandboxAssistTuning Chest;
	FSandboxAssistTuning Head;
	FSandboxAssistTuning Feet;

	FSandboxSolverTuning Solver;
	FSandboxSurfaceTuning Surface;
	FSandboxFaceTuning Face;
	FSandboxThresholdTuning Thresholds;
	FSandboxBalanceTuning Balance;
	FSandboxReactionTuning Reactions;
	FSandboxPoseTuning Poses;
	FSandboxGetUpTuning GetUp;
	FSandboxMotionTuning Motion;

	/**
	 * Tells a parameter store which names the body understands and which states may carry values of their
	 * own, and adds the range checks of Validate to it, so the store refuses a file or an override the body
	 * could not use.
	 */
	static void DeclareParams(FSandboxParamStore& Params);

	/**
	 * Reads the tuning for one state of the body ("falling"). An empty state reads the base values, which
	 * are also what a state uses for everything it does not set itself. False with a reason if a value is
	 * missing or does not validate.
	 */
	static bool FromParams(const FSandboxParamStore& Params, const FString& State, FSandboxBodyTuning& OutTuning, FString& OutError);
	/**
	 * The same as FromParams for that state, from the values without a state (Base: FromParams with an empty state, at the store's
	 * present revision) with the state's own numbers laid over them by each field's place in the struct (AQ-3): what FromParams
	 * reads, without its thousand names. Falls back to FromParams when the places cannot be told.
	 */
	static bool FromParamsOver(const FSandboxParamStore& Params, const FString& State, const FSandboxBodyTuning& Base, FSandboxBodyTuning& OutTuning, FString& OutError);
	/** Whether every value VisitValues visits lies in the struct itself, so that FromParamsOver can set it by its place. */
	static bool ValuesHavePlaces();

	/** True if every number is the same. The rig is not compared. */
	bool HasSameValues(const FSandboxBodyTuning& Other) const;

	/** True if every text value is the same: the idle's clip, the motion library and the fall's clips. */
	bool HasSameTexts(const FSandboxBodyTuning& Other) const;

	const FSandboxMuscleTuning& Muscle(ESandboxMuscleGroup Group) const;

	/** False with a reason if a value is negative, not finite or absurdly large. */
	bool Validate(FString& OutError) const;

	/**
	 * Every tunable number by name, "muscles.legs.stiffness_nm_per_rad", "assist.pelvis.horizontal_n_per_m"
	 * or "solver.position_iterations", in a fixed order. The names are the ones used in parameter files, overrides and result files.
	 */
	void ListValues(TArray<TPair<FString, double>>& OutValues) const;

	/** Sets one number by name. False with a reason if the name is unknown. Does not validate the range. */
	bool SetValue(const FString& Key, double Value, FString& OutError);

	/** Group a joint belongs to, from the name of its child bone (UE5 mannequin and MetaHuman naming). */
	static ESandboxMuscleGroup GroupOfBone(FName ChildBone);
	static const TCHAR* GroupName(ESandboxMuscleGroup Group);
	/** "standing", "flinch", "stagger", "falling", "lying" or "get_up": the state's name in tuning files and result files. */
	static const TCHAR* StateName(ESandboxBodyState State);
};
