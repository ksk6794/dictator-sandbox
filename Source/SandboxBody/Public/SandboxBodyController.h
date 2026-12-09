#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "SandboxBodyTuning.h"
#include "SandboxBoneFacts.h"
#include "SandboxCarry.h"
#include "SandboxChance.h"
#include "SandboxClipPose.h"
#include "SandboxFingerRig.h"
#include "SandboxIdleMotion.h"
#include "SandboxLimbClaims.h"
#include "SandboxMotionLibrary.h"
#include "SandboxWalkSpec.h"
#include "SandboxPoseRig.h"
#include "SandboxWeightTorques.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyController.generated.h"

class FSandboxParamStore;
class UPhysicalMaterial;
class UPhysicsControlComponent;
class USkeletalMeshComponent;

/**
 * How hard the balance assist is working at one instant, estimated from the assist springs' settings and
 * the bodies' distance from their targets. Both values are sums over all assist bodies.
 */
struct SANDBOXBODY_API FSandboxAssistLoad
{
	/** Commanded linear force as a fraction of the character's weight. */
	double ForceShare = 0.0;
	/** Commanded torque as a fraction of weight times standing centre-of-mass height. */
	double TorqueShare = 0.0;

	/**
	 * The force share by the body the assist holds (pelvis, chest, head, and both feet together), split into
	 * its horizontal and vertical parts. Each part is the size of that component of the commanded force over
	 * the character's weight, so a slot's two parts need not add up to its share of ForceShare.
	 */
	static constexpr int32 SlotCount = 4;
	double HorizontalShare[SlotCount] = { 0.0, 0.0, 0.0, 0.0 };
	double VerticalShare[SlotCount] = { 0.0, 0.0, 0.0, 0.0 };
	/** "pelvis", "chest", "head", "feet": the slots in the order above, named as in the tuning ("assist.feet..."). */
	static const TCHAR* SlotName(int32 Slot);
};

/** One change of the body's state, for result files and overlays. */
struct FSandboxStateChange
{
	/** Simulated time since the controller started, at the beginning of the first step in the new state. */
	double TimeS = 0.0;
	ESandboxBodyState State = ESandboxBodyState::Standing;
	/** What caused it, in a few words. */
	FString Reason;
};

/** The kinds of thing that happen to the body and that others may want to know of. */
enum class ESandboxBodyEventType : uint8
{
	/** The body was hit: an impulse beyond what was pressing on it already, as large as makes a standing body flinch. */
	Hit,
	/** The body's state changed. */
	StateChanged,
	/** Something took hold of a part of the body, or let go of it (USandboxBodyController::TellHolds). */
	Grabbed,
	Released,
	/** The body doubled over: a hit into the belly or the solar plexus (reactions.double_over_*). */
	DoubledOver
};

/**
 * A hold on the body from outside, as whoever knows of both sides tells it: who holds (a hand's name), which
 * part, and with what force in the last step, N.
 */
struct FSandboxBodyHold
{
	FName Holder;
	FName Bone;
	double ForceN = 0.0;
	/** The pull on the body, world, N (its size is ForceN), and where it is held, cm. */
	FVector PullN = FVector::ZeroVector;
	FVector PointCm = FVector::ZeroVector;
};

/** What moves near the body (N5), told once a frame by whoever knows both sides: a hand, a foot, a thing, the player's head. */
enum class ESandboxSeenKind : uint8
{
	Hand,
	Foot,
	Thing,
	Viewer
};
struct FSandboxSeen
{
	FName Name;
	ESandboxSeenKind Kind = ESandboxSeenKind::Thing;
	/** World, cm and cm/s; its size, cm (0: perception.thing_radius_cm). */
	FVector LocationCm = FVector::ZeroVector;
	FVector VelocityCmS = FVector::ZeroVector;
	double RadiusCm = 0.0;
	/**
	 * R10, step 1: a hand's grip as its target has it, 0 an open hand to 1 a fist, so that an open hand held out is not taken for a fist;
	 * 1 for what is not a hand. The offered hand reads it (UpdateOffer: the player's hand held open).
	 */
	double Grip = 1.0;
};
/**
 * R10 (docs/recon/r10_plan.md): what the body's behaviours made of the player and of themselves, for result files. Read only; seconds
 * since Start. Step 1: the viewer (the player's head and body, ESandboxSeenKind::Viewer), measured and read by nothing else.
 */
struct FSandboxBehaviourView
{
	/** Frames in which a viewer was told; the nearest viewer's distance over the floor to the nearest body of the character, least and last. cm. */
	int32 ViewerFrames = 0;
	double ViewerMinCm = -1.0;
	double ViewerLastCm = -1.0;
	/** That distance every quarter of a second while a viewer was told: (time, cm). */
	TArray<FVector2D> ViewerSeries;
	/**
	 * Step 4 (behaviour.fear): the fear now, the most it reached, every quarter of a second while it was above 0 (time, fear), and what
	 * raised it: hits (their N*s in all) and threats.
	 */
	double Fear = 0.0;
	double FearMax = 0.0;
	TArray<FVector2D> FearSeries;
	int32 FearHits = 0;
	double FearHitNs = 0.0;
	int32 FearThreats = 0;
	/**
	 * R5 and R6 (the fifth window): faces held (behaviour.face_hold), bellies held with both hands once placed (belly_hold), curls
	 * after a strong blow into the belly begun (belly_curl), looks at who struck (look_at_blow) and watches of the player begun lying
	 * (watch_lying).
	 */
	int32 FaceHolds = 0;
	int32 BellyHolds = 0;
	int32 BellyCurls = 0;
	int32 LookBlows = 0;
	/** Decision 530 (behaviour.look_down_struck): looks down at a leg or a foot struck from above. */
	int32 LookDowns = 0;
	/** Decision 533 (behaviour.look_lying_struck): of those, made by a body that lies. */
	int32 LookDownsLying = 0;
	/** Decision 532 (life.pull_foot_out_cm): feet pulled out from under a thing that struck them from above, and the asks dropped. */
	int32 FootPulls = 0;
	int32 FootPullsDropped = 0;
	int32 WatchLyingStarts = 0;
	/** The most the gaze's turn (yaw and pitch together) reached while the body looked at who struck, and while it watched lying. Degrees. */
	double LookTurnMaxDeg = 0.0;
	double WatchTurnMaxDeg = 0.0;
	/** L1 (behaviour.breath_front): the largest share of a breath that was the pose of a body on its chest, 0 to 1 (0: it never breathed so). */
	double BreathFrontMax = 0.0;
	/** Decision 204: the largest share of poses.breath_sit a breath had. */
	double BreathSitMax = 0.0;
	/** R6 (behaviour.breath): how much of a breath is laid on the pose now, 0 to 1 (0: the body does not breathe). */
	double BreathWeightNow = 0.0;
	/** Audit 10 (life.stir): the largest stir of the run, 0 to 1; the largest of it shown on an upright body; the glances back at the last blow. */
	double StirMax = 0.0;
	double StirShowMax = 0.0;
	int32 StirGlances = 0;
	/** Audit 10 (life.head_level): the largest turn the levelling asked of the neck, degrees. */
	double HeadLevelMaxDeg = 0.0;
	/** Audit 10 (life.idle_look, life.idle_shift): the looks about and the shifts of the weight begun, and the largest shift laid on, cm. */
	int32 IdleLooks = 0;
	int32 IdleShifts = 0;
	double IdleShiftMaxCm = 0.0;
	/** Audit 10 (life.hold_look, life.command_look): the looks at a hand that holds the body begun, and the looks at who told it a command. */
	int32 HoldLooks = 0;
	/** Audit 10 (life.press_look): how many of those looks were at a press, no hand holding. */
	int32 PressLooks = 0;
	/** Audit 10 (life.hold_hand): how many times a hand came to what holds or presses the body, and for how long it was there. */
	int32 HoldHands = 0;
	double HoldHandS = 0.0;
	/**
	 * Audit 10 (life.hurt_leg): hits that hurt a leg, for how long the standing body kept its weight off it, how many times a
	 * hand went to the struck thigh and for how long it was there.
	 */
	int32 HurtLegs = 0;
	double HurtLegShiftS = 0.0;
	int32 HurtLegPalms = 0;
	/** Audit 10 (life.hurt_trunk): how many times a hand was laid on a struck chest or shoulder, and for how long. */
	int32 HurtTrunkPalms = 0;
	double HurtTrunkPalmS = 0.0;
	/** Audit 10 (life.arm_pull): how many times a held arm was pulled in, and for how long its pose was on at all. */
	int32 ArmPulls = 0;
	double ArmPullS = 0.0;
	double HurtLegPalmS = 0.0;
	int32 CommandLooks = 0;
	/**
	 * Audit 10 (life.vary): the draws made from the run's chance (0 without a seed: one as the seed is told, for the first hit's
	 * times, and one a flinch), and the last one's factors.
	 */
	int32 Variations = 0;
	double VaryFlinch = 1.0;
	double VaryArmLeft = 1.0;
	double VaryArmRight = 1.0;
	double VaryDelay = 1.0;
	double VaryHold = 1.0;
	/** Audit 10 (life.cover_tire): the most a cover has tired, 0 to 1, and for how long it was tired by half or more. */
	double CoverTireMax = 0.0;
	double CoverTiredS = 0.0;
	/** Decision 435 (life.cover_peek): the peeks begun, and their largest share. */
	int32 CoverPeeks = 0;
	double CoverPeekMax = 0.0;
	/** Audit 10 (life.lie_rest): the rest poses taken, and the last one's way of lying ("back": the only one built) and whether mirrored. */
	int32 LieRests = 0;
	/** Decision 448 (life.prone_turn): how many times a body on its front turned its face to a side. */
	int32 ProneTurns = 0;
	FString LieRestWay;
	bool bLieRestMirrored = false;
	/** Whether the lying body is settling now (its rest pose's muscles are up): its own motion, not its fall's. */
	bool bLieSettlingNow = false;
	/** Decision 486: whether the arms of a body on its back are being let down by their own muscles now (life.supine_arms_*). */
	bool bArmsSettlingNow = false;
	/** Audit 10 (life.neck_reflex): the largest share of the neck's reflex, 0 to 1, and for how long it was on at all. */
	double NeckReflexMax = 0.0;
	double NeckReflexS = 0.0;
	/** Audit 10 (life.regroup_soon): how many regrouping steps were asked for sooner than balance.regroup_wait_s. */
	int32 RegroupsSoon = 0;
	/** Follows and regrouping steps begun because their foot had left the floor (life.follow_lifted_s). */
	int32 LiftedFollows = 0;
	/** Audit 10 (life.rise_hit): how many hits stopped a rising body, and for how long its clip was held or slowed by them. */
	int32 RiseHits = 0;
	double RiseHitHeldS = 0.0;
	/** Audit 10 (life.rise_pace): for how long a get-up's clip was slowed to a man's pace, and the least share of its pace it ran at. */
	double RisePaceS = 0.0;
	double RisePaceLeast = 1.0;
	/** Audit 10 (life.arm_swing): the largest difference between the two arms' factors, and for how long they differed by 0.1 or more. */
	double ArmSwingMax = 0.0;
	double ArmSwingS = 0.0;
	/** Audit 10 (life.fall_step): how many falls threw a leg out. */
	int32 FallSteps = 0;
	/** Audit 10 (getup.carry_step_mps): how many times a carry's target stepped and its velocity was kept for a tick. */
	int32 CarrySteps = 0;
	/**
	 * L3 (decision 137): whether palms hold a place of a body that lies now (the face after a knockdown or a fall, the palms over a cover),
	 * as they are laid or let go: the rest after a fall is then judged by the trunk and the legs.
	 */
	bool bPalmsHoldLyingNow = false;
	/**
	 * How close the holding hands came to their points: the face hold's hand, and the farther of the belly hold's two at each moment,
	 * at least over the holds (-1: no hold placed). cm, from the hand's body to its point.
	 */
	double FaceHoldGapMinCm = -1.0;
	double BellyHoldGapMinCm = -1.0;
	/**
	 * L3 (behaviour.palm_hold; C41 to C44): palms laid on a struck place (a count); the hand of the last face hold (0 the left, 1 the
	 * right, -1 none); and for each hand, the left first: the least gap between its palm and the struck body's surface while it held
	 * (cm, the hand's own thickness taken off, so 0 is a palm that touches; -1 none), how long the palm was within 1 cm of the surface,
	 * and how long it held in all (s).
	 */
	int32 PalmHolds = 0;
	int32 FaceHoldHand = -1;
	double PalmGapMinCm[2] = { -1.0, -1.0 };
	double PalmTouchS[2] = { 0.0, 0.0 };
	double PalmHeldS[2] = { 0.0, 0.0 };
	/** And how long the holding hand's body was in contact with the struck body (s), and the hardest it pressed on it, smoothed over a tenth of a second (N). */
	double PalmContactS[2] = { 0.0, 0.0 };
	double PalmPressMaxN[2] = { 0.0, 0.0 };
	/** L3, C43 (behaviour.cover_palms): covers on the floor over which palms were laid on the struck place (a count), and how many palms in the last. */
	int32 CoverPalmHolds = 0;
	int32 CoverPalmHands = 0;
	/** FR-62 (behaviour.fall_hurt_side): holds of the side of the head that could be reached after a fall, not of the face (a count). */
	int32 FallHurtSideHolds = 0;
	/** Decision 139 (behaviour.cover_head_palms): while both palms hold the back of a covered head, the elbows' distance, the mean and the least (cm; -1: never). */
	double CoverHeadElbowGapMeanCm = -1.0;
	double CoverHeadElbowGapMinCm = -1.0;
	double CoverHeadBothS = 0.0;
	/** L3, FR-62 (behaviour.fall_hurt): heads that met the world hard enough in a fall to be held after it (a count), and the fastest of them (m/s). */
	int32 FallHurts = 0;
	double FallHurtMaxMps = 0.0;
	/** L3, C44 (behaviour.knockdown_face): faces held on the floor after a knockdown (a count), and from when to when the last was (s; -1: none). */
	int32 KnockdownFaceHolds = 0;
	/** Of them, given up because no palm came to the face (behaviour.knockdown_face_give_up_s, knockdown_face_reach_s). */
	int32 KnockdownFaceGivenUp = 0;
	double KnockdownFaceFromS = -1.0;
	double KnockdownFaceToS = -1.0;
	/**
	 * Step 5 (behaviour.stay_down; C33): get-ups begun while the body was afraid and a viewer within behaviour.near_cm (measured whenever
	 * fear is on: 0 is C33's limit), how long a get-up was held back by them, how long the body held the protective pose.
	 */
	int32 BegunNearAfraid = 0;
	double HeldBackS = 0.0;
	double ProtectS = 0.0;
	/** Each attempt turned back: when the viewer came near and when it was decided, lowered and ended; the clip's time from and to. */
	struct FLowering
	{
		double NearS = -1.0;
		double DecidedS = -1.0;
		double EndedS = -1.0;
		double FromClipS = 0.0;
		double ToClipS = 0.0;
		/** How high the pelvis was over the floor as it was decided, cm (the phase it was turned back in). */
		double FromPelvisCm = 0.0;
		/** The pelvis's and the head's fastest way down while it was lowered and for a second after (C16's limit on the head), m/s. */
		double PelvisDownMps = 0.0;
		double HeadDownMps = 0.0;
		/** When each was fastest. */
		double PelvisDownAtS = -1.0;
		double HeadDownAtS = -1.0;
		/** How it ended: "lowered", "at_once", "commanded up", or the other reason the attempt was given up. */
		FString Ended;
		/** What turned it back: "afraid" (behaviour.stay_down) or "offer" (give_hand told while it rose; NearS is then when it was told). */
		FString For;
	};
	TArray<FLowering> Lowerings;
	/**
	 * Step 6 in part (behaviour.protect; C34): each cover of the head after a hit on it while lying or getting up: when, the hit's sum,
	 * whether it gave an attempt up, and how soon the nearer forearm or hand came within 10 cm of the head and both within 15 cm (the gap
	 * between the head's sphere, perception.head_radius_cm, and the limb's, 4 cm), the least gaps, s and cm; below 0 not reached.
	 */
	struct FCover
	{
		/** "head", "trunk", "groin" or "leg". */
		FString Place;
		double HitS = 0.0;
		double HitNs = 0.0;
		bool bGaveUp = false;
		double OneWithinS = -1.0;
		double BothWithinS = -1.0;
		/** The least gaps, left and right; a limb over the face reads below 0; the largest double until measured. */
		double GapCm[2] = { TNumericLimits<double>::Max(), TNumericLimits<double>::Max() };
		/** The head's fastest way down from 0.1 s after the hit while covered, m/s. */
		double HeadDownMps = 0.0;
		/** behaviour.protect_held_leg: when a leg's cover was let go because a hand took hold of a leg; below 0 never. */
		double LetGoForHoldS = -1.0;
	};
	TArray<FCover> Covers;
	/** behaviour.protect_held_leg: a leg struck and not covered because a hand took hold of a leg within protect_leg_wait_s. */
	int32 LegCoversWithheld = 0;
	/**
	 * Step 8 in part (behaviour.commands; C39): every command told, when, its answer ("accepted", "done", "stopped", "refused: <why>",
	 * "given up: <why>") and when it was given, when the body first moved for it (a get-up begun), and how often a hit interrupted it.
	 */
	struct FCommand
	{
		FString Name;
		double TellS = 0.0;
		FString Answer;
		double AnsweredS = -1.0;
		double FirstMotionS = -1.0;
		/** behaviour.command_cover_react: when the protective pose was let go for the command (a change of target, C39); below 0 not. */
		double CoverLetGoS = -1.0;
		int32 Interrupted = 0;
	};
	TArray<FCommand> Commands;
	/**
	 * Step 8's rest (behaviour.give_hand; C39): every hand offered: when it was told, the arm ("left", "right", "" before one was chosen),
	 * when it began to reach, the least gap from the body's hand to the player's open hand it reached for, when a hand took it, how it
	 * ended ("taken", "not taken", "stopped", "interrupted: <why>") and when, and the slowest pace of the get-up it began.
	 */
	struct FOffer
	{
		double TellS = 0.0;
		FString Side;
		double ReachS = -1.0;
		double GapMinCm = -1.0;
		double TakenS = -1.0;
		FString Ended;
		double EndedS = -1.0;
		double PaceMin = 1.0;
		/** What it waited for before the arm could reach (behaviour.offer_turn_back_cm): "", "cover" (a struck place covered), "lying". */
		FString Waited;
	};
	TArray<FOffer> Offers;
	/**
	 * Step 7 (behaviour.struggle; C35): every drag of a body that lies: when it began, how many hands held it then, whether the body
	 * struggled in it (drawn once a drag), its attempts with their vigours, when every grip was off (below 0: never), and when the drag
	 * was over (nothing had held it for a second).
	 */
	struct FStruggle
	{
		double StartS = 0.0;
		int32 HoldsAtStart = 0;
		bool bStruggles = false;
		int32 Attempts = 0;
		TArray<double> Vigours;
		double FreedS = -1.0;
		double EndedS = -1.0;
	};
	TArray<FStruggle> Struggles;
};

/** R10, step 8: what a session or a run may ask of the body (FR-51, FR-52). The M4b actions (jump, sit) are not built. */
enum class ESandboxCommand : uint8
{
	GetUp,
	Stop,
	/** Step 8's rest (behaviour.give_hand): the lying body offers a hand to the player's open hand, and gets up on it once it is taken. */
	GiveHand
};
/** A thing the body took for a threat, at the moment it did. */
struct FSandboxThreatEvent
{
	FName Name;
	/** What it was closing on: the head or the trunk. */
	FName Part;
	double TimeS = 0.0;
	/** How long it would take to touch, at the speed it closed with then; its gap; that speed. */
	double TimeToContactS = 0.0;
	double GapCm = 0.0;
	double ClosingMps = 0.0;
	bool bNear = false;
};
/** What the body's perception made of what it was told (USandboxBodyController::GetPerceptionView). */
struct FSandboxPerceptionView
{
	bool bOn = false;
	int32 TellFrames = 0;
	int32 SeenFrames = 0;
	int32 Noticed = 0;
	TArray<FSandboxThreatEvent> Threats;
	/** Gaze: frames it looked at something, the mean angle between where the head faced and that thing, frames at the neck's bound, and changes of what it looked at. */
	int32 GazeFrames = 0;
	double GazeErrorSumDeg = 0.0;
	int32 GazeAtLimitFrames = 0;
	int32 GazeShifts = 0;
	/** Of those, the frames it looked at where it is held, and the mean angle then. */
	int32 GazeHoldFrames = 0;
	double GazeHoldErrorSumDeg = 0.0;
	/** Anticipation: how often it began, how long before the contact that followed (sum, count), and how often no contact followed within a second. */
	int32 Anticipations = 0;
	/** Guards raised. */
	int32 Guards = 0;
	/** L7 (perception.guard_both): guards that raised the second forearm too; guarding arms let go because a hand took hold of them. */
	int32 GuardsBoth = 0;
	int32 GuardArmsHeld = 0;
	/** Decision 203 (perception.guard_graded): seconds an arm was half or more ready, and half or more before the face; the nearest fist's least gap to the face, cm (-1: none). */
	double GradedReadyS = 0.0;
	double GradedFaceS = 0.0;
	double GradedFistMinCm = -1.0;
	double AnticipationLeadSumS = 0.0;
	int32 AnticipationLeads = 0;
	int32 FalseAlarms = 0;
	double GazeErrorMeanDeg() const { return GazeFrames > 0 ? GazeErrorSumDeg / GazeFrames : 0.0; }
};

/**
 * One thing that happened to the body, for whoever listens (USandboxBodyController::OnBodyEvent): sound, a
 * face, a health system, a result file. The body tells; it does not know who hears, and a listener changes
 * nothing of the body. A grab is the one thing the body is told of itself (TellHolds): it feels contacts, and
 * a hold is a joint.
 */
struct FSandboxBodyEvent
{
	ESandboxBodyEventType Type = ESandboxBodyEventType::Hit;
	/** Simulated time since the controller started. */
	double TimeS = 0.0;
	/** A hit: the bone that was struck and the hit's impulse, N*s, in the world. A grab and a release: the bone that is held. */
	FName Bone;
	FVector ImpulseNs = FVector::ZeroVector;
	/** A grab and a release: who holds, as it was told. */
	FName Holder;
	/** The state the body is in after the event; for a change of state, also the one it left and why. */
	ESandboxBodyState State = ESandboxBodyState::Standing;
	ESandboxBodyState PreviousState = ESandboxBodyState::Standing;
	FString Reason;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnSandboxBodyEvent, const FSandboxBodyEvent& /*Event*/);

/** One muscle as an overlay shows it: what it turns its body toward, and how strong it is right now. */
struct FSandboxMuscleView
{
	FName ParentBone;
	FName ChildBone;
	ESandboxMuscleGroup Group = ESandboxMuscleGroup::Spine;
	/** Strength as a fraction of the tuning (MuscleScale): below 1 for the hit region while its weakening runs, and while the get-up's muscles come up. */
	double Strength = 1.0;
	/** Whether the group's stiffness is above zero at all. */
	bool bDriven = false;
	/** World orientation the muscle turns the child bone toward, given where the parent body is now. */
	FQuat TargetRotation = FQuat::Identity;
	/** Angle between that and where the child bone is, radians. */
	double ErrorRad = 0.0;
	/** How far the target is turned from the reference pose, radians: what the pose asks of this joint. */
	double TargetOffsetRad = 0.0;
	/** The child's orientation relative to the parent that the muscle holds. */
	FQuat TargetRelative = FQuat::Identity;
	/** The drive as it was last handed to the solver: N*m/rad, N*m*s/rad, N*m, and the share of the target's own turning speed it is damped against. */
	double StiffnessNmPerRad = 0.0;
	double DampingNmsPerRad = 0.0;
	double MaxTorqueNm = 0.0;
	double PoseVelocityShare = 0.0;
};

/** One balance-assist control as an overlay shows it. */
struct FSandboxAssistView
{
	FName Bone;
	/** Where the assist holds the bone, world space. */
	FTransform Target = FTransform::Identity;
	/** False when every stiffness of the control is zero in the current state: it pulls on nothing. */
	bool bActive = false;
};

/**
 * What the body senses of its own balance at one instant: which feet stand, the support they give, where
 * the centre of mass is against it and where the capture point is. Lengths in cm, world space.
 */
struct FSandboxBalanceView
{
	/** False before the body has made a physics step under the controller: nothing has been sensed yet. */
	bool bValid = false;
	/** Force of the floor on the left and on the right foot, upward, averaged over the last frame. N. */
	double FootForceN[2] = { 0.0, 0.0 };
	/** The feet that stand: those the floor pushes on with at least balance.foot_contact_min_n. */
	TArray<FName, TInlineAllocator<2>> StandingFeet;
	/** Hull of the soles of the standing feet, seen from above, counter-clockwise. Empty when no foot stands. */
	TArray<FVector2D> SupportPolygon;
	/** Height of the support: the lowest sole point, or where the support last was while no foot stands. */
	double SupportHeightCm = 0.0;
	FVector CenterOfMass = FVector::ZeroVector;
	/** Velocity of the centre of mass, cm/s. */
	FVector Velocity = FVector::ZeroVector;
	/** Where the body would have to be supported to come to rest: ahead of the centre of mass by its velocity. */
	FVector2D CapturePoint = FVector2D::ZeroVector;
	/**
	 * How far the centre of mass and the capture point are inside the support polygon, positive inside.
	 * Meaningless while no foot stands (IsSupported).
	 */
	double CenterOfMassMarginCm = 0.0;
	double CaptureMarginCm = 0.0;

	bool IsSupported() const { return SupportPolygon.Num() > 0; }
};

/** One recovery step the controller made, for result files and overlays. World space, cm, seconds since Start. */
struct FSandboxStepRecord
{
	/** The foot that stepped: 0 left, 1 right; and its bone. */
	int32 Side = 0;
	FName Foot;
	/** Which step of its stagger this was, from 1. */
	int32 Number = 1;
	double StartS = 0.0;
	/** When the foot touched the floor again; below 0 while it is in the air. */
	double LandS = -1.0;
	/** Where the foot's bone was when it lifted, where the step was aimed, and where it came down. */
	FVector From = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	FVector Landed = FVector::ZeroVector;
	/** The capture point the step was planned on (with a held push's shift), and where it was then expected at landing. */
	FVector2D CapturePoint = FVector2D::ZeroVector;
	FVector2D CaptureAtLanding = FVector2D::ZeroVector;
	/** How far inside the support the step would make (the other sole and this one at its target) the capture point at landing is, cm. */
	double PlannedMarginCm = 0.0;
	/** Where the capture point really was when the foot came down, and its margin to the support the decision was made on then, cm. */
	FVector2D CaptureAtTouch = FVector2D::ZeroVector;
	double MarginAtTouchCm = 0.0;
	/** Whether the plan had to be cut short: by the reach, or by keeping to its own side of the other foot. */
	bool bReachLimited = false;
	bool bWidthLimited = false;
	/**
	 * A step across the other foot (its target past the other foot's line, toward the other side): +1 passing in
	 * front of the other foot and landing ahead of it, -1 behind; 0 a step that keeps to its own side.
	 */
	int32 Cross = 0;
	/** Whether the swing goes round the other foot (it starts on one side of it and ends on the other): +1 in front, -1 behind, 0 not. */
	int32 Pass = 0;
	/** How far the target was put from the aimed point (the capture point at landing and the margin beyond it): along its way and across it, cm. */
	FVector2D AimOffsetCm = FVector2D::ZeroVector;
	/** False when the swing ran out of time without the foot finding the floor. */
	bool bTouched = false;
	/** A step that brings the feet back to their stance once balance is back, not one that catches the body. */
	bool bRegroup = false;
	/** L2: a regrouping step by which the other foot follows the one that stepped, to stand beside it where the body went (balance.follow_step). */
	bool bFollow = false;
	/** L2: a step that was chosen, not needed: asked for by a blow while the capture point was inside the support (balance.chosen_step). */
	bool bChosen = false;
	/** R4 (balance.led_*): a chosen step asked for by a pull that leads the body. */
	bool bLed = false;
	/** L2, decision 123: a follow lifted at once after a chosen step (balance.follow_quick_s), with no weight shift. */
	bool bQuickFollow = false;
	/** A step asked for through RequestStep (a scenario's step event, a regrouping step, a follow): not one the body's balance called for. Read by the follow and by balance.asked_step_carry. */
	bool bAsked = false;
};

/**
 * How one get-up attempt began (R2, step 8): the clip it took, from which time, and how far the clip as it was laid stood from the
 * body. Read only; seconds since Start.
 */
struct FSandboxGetUpStart
{
	double AtS = 0.0;
	/** The clip's key (FSandboxMotionLibrary::MirrorMark at its end for a mirror image) and the time in it the attempt began from. */
	FString Clip;
	bool bMirrored = false;
	double TimeS = 0.0;
	/**
	 * In both modes: the clip's pelvis as it was laid (the carry's target) from the body's; the weighted root mean square of the
	 * distances of the bones the matcher compares, by its weights (the matcher's own measure, worked out for whatever clip and frame
	 * the attempt took); the mean angle over the joints between the body's own pose and the clip's. Below 0: not measured. cm, deg.
	 */
	double PelvisOffCm = -1.0;
	double OffCm = -1.0;
	double PoseDeg = -1.0;
	/** The clip's floor (R2, step 10) over the floor last stood on: 0 unless getup.fit_surface laid it on what the pelvis lay on. cm. */
	double FloorOverCm = 0.0;
	/** The fit to the floor (getup.fit_floor) this attempt followed, least and most. cm. */
	double FitMinCm = 0.0;
	double FitMaxCm = 0.0;
	/** The matcher's choice: its cost and the cost's parts, its turn about the vertical, the next best that might have been chosen. */
	bool bMatched = false;
	double CostCm = -1.0;
	double PlacesCm = -1.0;
	double UpDeg = -1.0;
	double YawDeg = 0.0;
	FString Next;
	double NextCostCm = -1.0;
	/** The nearest of every get-up of the library, chosen or not, and of the rolls: what they would have given. */
	FString BestAny;
	double BestAnyCostCm = -1.0;
	FString BestRoll;
	double BestRollCostCm = -1.0;
	/** How the attempt ended: when (below 0: not yet), and "stood" or the reason it was given up. */
	double EndedS = -1.0;
	FString Ended;
};

/**
 * A roll before a get-up (R2, step 9, getup.roll): a body that began an attempt on its side rolling onto its back or front by its own
 * muscles. Read only; seconds since Start.
 */
struct FSandboxGetUpRoll
{
	double AtS = 0.0;
	/** Which side lay down (true: the left), and which way it rolled (true: onto its front). */
	bool bOnLeft = false;
	bool bToFront = false;
	/** The hips' line from level as the roll began and as it ended (90: on a side, 0: on the back or the front). Degrees; below 0: not ended. */
	double FromDeg = 0.0;
	double ToDeg = -1.0;
	/** How long it took (below 0: not ended), and whether it came within getup.roll_done_deg (false: roll_s ran out, or the attempt was given up). */
	double DurationS = -1.0;
	bool bDone = false;
	/** How the roll ended: "rolled", "roll_s", or the reason the attempt was given up. */
	FString Ended;
	/** Whether the front looked down as the roll began and as it ended (FSandboxBodyProbe::LyingSide): whether it went the way it was asked. */
	bool bFacingDownFrom = false;
	bool bFacingDownTo = false;
};

/**
 * Why an attempt to get up was given up, by kind (R2's rest: one place gives an attempt up and says why, for R10 to add its own
 * reasons to). The text of each reason stays in the log and in FSandboxGetUpView::GivenUp.
 */
enum class ESandboxGiveUp : uint8
{
	Other,
	/** A pose was asked for from outside (a scenario's clip, a film's rig). */
	PosedFromOutside,
	/** Nothing under the body and no way down: something holds it up. */
	HeldUp,
	/** No clip could be had (after a roll), or the clip went. */
	NoClip,
	/** A hit took the attempt (the old rule of carry_yield_ns; given no more since decision 20's rule is the only one, 28 November 2026). */
	Hit,
	/** The pelvis was thrown off its clip (getup.lost_cm). */
	Lost,
	/** Held down by a press or slowed to a crawl by holds for getup.stall_s. */
	HeldDown,
	/** The clip stood waiting for the body for getup.stall_s, or waited getup.wait_s in all. */
	Waited,
	/** Dragged by the holds (getup.drag, decision 18). */
	Dragged,
	/** The carry's springs could not be made: the get-up cannot be led and the body stays down (decision 17). */
	NotLed,
	/** R10, step 5 (behaviour.stay_down): afraid, with the player near; lowered by its clip run back, or at once. */
	Afraid,
	/** R10, step 6 in part (behaviour.protect): hit on the head at or above protect_from_head_ns; it covers its head. */
	Protect,
	/** R10, give_hand told to a body that had begun to get up (behaviour.offer_turn_back_cm): lowered by its clip run back, or at once in a roll. */
	Offered,
	Count
};
SANDBOXBODY_API const TCHAR* GiveUpName(ESandboxGiveUp Kind);

/** The body's get-ups so far, for result files. Seconds since Start. */
struct FSandboxGetUpView
{
	/** How many attempts were given up, by kind (ESandboxGiveUp). */
	int32 GivenUpBy[static_cast<int32>(ESandboxGiveUp::Count)] = {};
	/**
	 * Decision 18 (getup.drag): while holds pulled with getup.drag_force_n or more, how much force the carry gave against their pull,
	 * the most in one frame and over time (N, N*s), and how long it was dragged in all. Read only.
	 */
	double CarryAgainstHoldsMaxN = 0.0;
	double CarryAgainstHoldsNs = 0.0;
	double DraggedS = 0.0;
	/** R2, step 12 (getup.arm_answer): how long an arm held while getting up yielded, and how long one pulled in. s. */
	double ArmYieldS = 0.0;
	double ArmPullS = 0.0;
	/** How every attempt began, in order (R2, step 8). */
	TArray<FSandboxGetUpStart> Starts;
	/** Every roll before a clip (R2, step 9), in order. */
	TArray<FSandboxGetUpRoll> Rolls;
	/** How many times the body began to get up, and how many of those ended standing. */
	int32 Attempts = 0;
	int32 Successes = 0;
	/** The last attempt: its clip, when it began, how long it took to stand (below 0: it did not, or not yet), and how long its clip waited for the body. */
	FString Clip;
	double StartedS = -1.0;
	double DurationS = -1.0;
	double StallS = 0.0;
	/**
	 * The last attempt: how long its clip ran at under a tenth of its rate, all of it (what reads as a pause, whether the clip
	 * stood or crept; its end held for the body to stand up included), and how long the body had lain before it began.
	 */
	double PausedS = 0.0;
	double LayS = 0.0;
	/** Of PausedS: while the body eased in, with the clip short of its end (the body behind it), and at its end. */
	double PausedEaseS = 0.0;
	double PausedBehindS = 0.0;
	double PausedEndS = 0.0;
	/** Of the time the clip waited for the body: a press or holds that slow it to a crawl (the waits for the pelvis and a foot went with the clip-following path). */
	double BehindHeldS = 0.0;
	/**
	 * The plank: how long, after easing in, the feet carried 0.8 of the body's weight or more while its centre of mass was more than
	 * 5 cm outside them (the world held it), and the furthest outside it was then. Seconds, cm.
	 */
	double PlankS = 0.0;
	double PlankMaxCm = 0.0;
	/** The same for 3 s after the last attempt ended standing: a plank that the balance holds once the get-up is over. Seconds. */
	double PlankAfterS = 0.0;
	/**
	 * When the pelvis first came 70 cm above the floor: the farther foot from it over the floor, and the trunk (pelvis to chest) from
	 * vertical. cm, degrees; below 0 until then.
	 */
	double RiseFeetCm = -1.0;
	double RiseTrunkDeg = -1.0;
	/** Why the last attempt that was given up was given up. */
	FString GivenUp;
	/** Hits felt while getting up (at least thresholds.flinch_impulse_ns each). */
	int32 Hits = 0;
	/** The most the body was pressed with while getting up: the force felt in every frame of the last moments from other simulated bodies. N. */
	double PressedMaxN = 0.0;
	/**
	 * Decision 17 (docs/active-ragdoll.md): of the attempts that asked for the led get-up (every one since R2's rest), those that were led and
	 * those that were not (the carry's springs could not be made: the attempt is given up and the body stays down), and why the last of
	 * those was not. A run must not pass on a get-up it did not ask for.
	 */
	int32 LedAttempts = 0;
	int32 NotLedAttempts = 0;
	FString NotLed;
	/**
	 * The hold (decision 14): how long a hand held the body while it got up, the largest pull of a hold then (N), the slowest pace
	 * of the clip (decision 14), and when the first attempt began (s since Start; below 0 before it).
	 */
	double HeldS = 0.0;
	double HoldMaxN = 0.0;
	double PaceMin = 1.0;
	double FirstStartedS = -1.0;
	/**
	 * A hit while led (decision 20): the least of the carry's share the hits left, and the
	 * farthest a struck body's centre of mass got from where the carry has it within a second of a hit, cm (read only, in every mode).
	 */
	double HitFreeMin = 1.0;
	double HitOffCm = 0.0;
	/**
	 * C27 of the reference itself (led only, read only): when the clip's pelvis, as the carry aims it, first comes 70 cm above the
	 * floor, the trunk (pelvis to chest) from vertical and the farther foot from the pelvis over the floor, as the clip has them. Below
	 * 0 until then. Beside RiseTrunkDeg and RiseFeetCm (the body's own), it says whether a lean is the clip's or the body's.
	 */
	double RiseClipTrunkDeg = -1.0;
	double RiseClipFeetCm = -1.0;
	/**
	 * Decision 202 (getup.table_palms; read only): attempts begun with the palms on a tabletop, palms laid; for each hand the least
	 * height of its palm's middle over the tabletop while placed and the seconds within 2 cm of it; the largest share of the arm's length
	 * between wrist and shoulder while placed, and when the last palm was let go (-1: none).
	 */
	int32 TableAttempts = 0;
	int32 TablePalms = 0;
	double TablePalmGapMinCm[2] = { -1.0, -1.0 };
	double TablePalmOnS[2] = { 0.0, 0.0 };
	/** Decision 210: and the seconds each palm lay flat on it (facing down within 37 degrees, within getup.table_palm_on_cm). */
	double TablePalmFlatS[2] = { 0.0, 0.0 };
	/** Decision 212: steps of a foot under the body in a push from a tabletop. */
	int32 TableSteps = 0;
	double TableArmReachMax = 0.0;
	double TableReleasedS = -1.0;
};

/**
 * R3, step 1: what a falling body would know of its fall, worked out every tick while Falling (read only: the bodies and one scene
 * sweep). The way it goes over the floor, and how long until its trunk meets the floor or something in its way.
 */
struct FSandboxFallSense
{
	bool bValid = false;
	/** The way over the floor, a unit vector (world): the centre of mass's velocity and the pelvis's lean, as the fall's pose is chosen. */
	FVector2D Way = FVector2D::ZeroVector;
	/** How long until the trunk (the chest's centre of mass, less the trunk's radius) meets the floor, or what is swept in its way. s. */
	double TimeToImpactS = -1.0;
	/** Whether that is something other than the floor (a wall, a piece of furniture). */
	bool bOther = false;
	/** Where the trunk's sweep met it, and its surface's way out there (world, cm); zero when bOther is false. */
	FVector OtherPointCm = FVector::ZeroVector;
	FVector OtherNormal = FVector::ZeroVector;
	/** Whether that thing stays where it is (it does not simulate: a wall, a fixed table; not a hand nor a prop with mass). */
	bool bOtherFixed = false;
};

/** What the world gives one body in the coming step, from the spring law (an estimate, as the assist's load is). */
struct FSandboxAuthorityEntry
{
	enum class ESource : uint8 { Assist, Carry };
	FName Bone;
	ESource Source = ESource::Assist;
	/** World, N and N*m. */
	FVector ForceN = FVector::ZeroVector;
	FVector TorqueNm = FVector::ZeroVector;
};

/**
 * The authority over the body at one instant (docs/active-ragdoll.md, section 5): every force and torque the world puts on its
 * bodies, the old balance assist and the led get-up's carry, one entry a body and a source. Only entries that give something.
 * Read only; nothing in the simulation reads it.
 */
struct FSandboxAuthority
{
	TArray<FSandboxAuthorityEntry> Entries;
};

/** One body of the led get-up as an overlay shows it: where the carry pulls its centre of mass to, and with what. */
struct FSandboxCarryView
{
	FName Bone;
	FVector TargetComCm = FVector::ZeroVector;
	FVector ComCm = FVector::ZeroVector;
	FVector ForceN = FVector::ZeroVector;
};

/** What the controller is asking of the body at this instant. Read by debug overlays, used by nothing else. */
struct FSandboxBodyControlView
{
	TArray<FSandboxMuscleView> Muscles;
	TArray<FSandboxAssistView> Assists;
	/** The led get-up's carry, the bodies it pulls now (empty while it pulls nothing). */
	TArray<FSandboxCarryView> Carry;
};

/**
 * Turns a fully simulated skeletal mesh into an active ragdoll.
 *
 *   Muscles         one parent-space control per joint of the physics asset: an angular spring that turns
 *                   the child body toward the animation pose (the reference pose while no animation plays).
 *   Balance assist  world-space controls on pelvis, chest, head and both feet. A foot's anchor is where it
 *                   was planted (at Start, or where it landed); the anchors of pelvis, chest and head are
 *                   kept in the frame of the feet's and follow them (FollowSupport), and lean with a held push.
 *   States          Standing, Flinch, Stagger, Falling, Lying, GetUp. Each state reads its own tuning ("states.falling...");
 *                   the thresholds that move the body between them are tuning values too.
 *   Balance sense   Which feet stand (the floor's push on them, from the body's own contact events), the
 *                   support polygon under them, the centre of mass and the capture point (GetBalance,
 *                   MeasureBalance).
 *   Balance         The capture point decides (M3 part 3): inside the support, or outside by no more than the
 *                   ankles and hips bring back, the body stands; further out it needs a step (held by the
 *                   assist until the step exists); beyond a step's reach it falls. The ankle and hip
 *                   strategies are turns of the leg targets (UpdateStrategies); a held push is leant into.
 *   Feeling         Impulses on the body (contacts, scripted blows) are gathered over a frame (FeelFrame):
 *                   what exceeds the pressure felt so far is a hit and may start a flinch; a force felt in
 *                   every frame for a while is a held push.
 *
 *                     Standing --hit--> Flinch --recovered--> Standing
 *                     Standing or Flinch --a step is needed--> Stagger --centre of mass over the support for a while--> Standing
 *                     Standing, Flinch or Stagger --capture point beyond a step, or pelvis too low or too tilted--> Falling
 *                     Falling --at rest for a while--> Lying
 *
 * All bodies stay dynamic, and awake: a body under control never sleeps (see Start). The controller owns a
 * UPhysicsControlComponent and drives it by hand each tick,
 * after the mesh has evaluated its pose and before physics, so the order of work is the same in every run.
 */
UCLASS()
class SANDBOXBODY_API USandboxBodyController : public UActorComponent
{
	GENERATED_BODY()

public:
	USandboxBodyController();

	/**
	 * Creates the controls on a mesh whose bodies are already simulating. The mesh's current pose becomes
	 * the standing target. The tuning is read from the store, and the controller keeps following it: when a
	 * value changes there (an edited file, an override), the controls get the new values on the next tick.
	 * The store must outlive the controller. Returns false with a reason if the tuning cannot be read or a
	 * rig bone has no body.
	 */
	bool Start(USkeletalMeshComponent* InMesh, const FSandboxParamStore& InParams, FString& OutError);

	/** Replaces strengths and damping of the existing controls. The rig cannot change after Start. */
	bool ApplyTuning(const FSandboxBodyTuning& InTuning, FString& OutError);

	/**
	 * A blow to one body: applies the impulse (world space, N*s) and lets the character feel it. A standing
	 * character flinches if the impulse reaches thresholds.flinch_impulse_ns. This is how a scripted hit
	 * enters. A hit by another body is not applied here, the solver has done that already; the character
	 * feels it through its own contact events (OnBodyHit), by the same rules.
	 */
	void ApplyImpulse(FName Bone, const FVector& ImpulseNs);

	/**
	 * Asks the target pose to put a foot's bone origin at a world point: the thigh and the calf turn (two-bone
	 * placement), the foot keeps the orientation the pose gives it. Weight 0 to 1; 0 lets the foot go back to
	 * the pose. The muscles then do the work; nothing moves the foot directly. False with a reason if the bone
	 * is not the end of two segments that have bodies.
	 */
	bool SetFootTarget(FName Foot, const FVector& WorldLocation, double Weight, FString& OutError, double BlendS = -1.0);

	/**
	 * Makes a step with one foot to a point of the floor (x and y; the foot comes down at the height it stands
	 * at), as a recovery step is made: swing, landing, the foot planted there. For testing the swing on its own.
	 * False with a reason if the body is not upright, a step is under way or the bone is not a foot of the rig.
	 */
	bool RequestStep(FName Foot, const FVector& WorldTarget, FString& OutError);

	/**
	 * Asks the muscles for the pose a recorded clip has at a time, in place of the pose of the body's state: the
	 * target goes over to it within poses.blend_s, from the state's pose or from the clip pose asked for before,
	 * and stays there. With a rate the time then runs on (1: as recorded) up to the clip's end. The clip is an
	 * animation sequence's path; it may be made for another skeleton with the same bone names (FSandboxClipPose),
	 * and is read the first time it is asked for. The body stays what it is, simulated, with the muscles of its
	 * state; nothing is played on it. While a pose is asked for this way the body leaves its balance alone: it
	 * neither steps nor adds its idle's motion or its balance strategies to the pose. False with a reason if the
	 * clip cannot be read.
	 */
	bool SetClipPose(const FString& ClipPath, double TimeS, double Rate, FString& OutError, double LeadShare = 0.0);
	/**
	 * Decision 244's trial: after a leading clip (SetClipPose with a lead), the next: once the clip's own time reaches LeaveS, the clip at
	 * ThenPath leads on from FromS (as SetClipPose would, from where this one had the pelvis); with bReleaseAtEnd the last clip of the chain
	 * is let go at its end. A clip that waits (balance.clip_lead_unload_share) moves the join with it. An empty path chains nothing.
	 */
	void ChainClipPose(const FString& ThenPath, double LeaveS, double FromS, bool bReleaseAtEnd);
	/**
	 * Whether a body that lies gets up by itself (getup.*). It does unless told otherwise; a scenario about a fall
	 * tells it otherwise.
	 */
	void SetGetUpAllowed(bool bAllowed) { bGetUpAllowed = bAllowed; }

	/**
	 * What moves near the body this frame (N5). Perception (in view, noticed, a threat; the gaze and the guard) judges it only
	 * with SetPerceptionAllowed and perception.enabled; the viewer of fear and staying down and the offered hand read it always.
	 */
	void TellSeen(TConstArrayView<FSandboxSeen> InSeen) { Seen = InSeen; }
	void SetPerceptionAllowed(bool bAllowed) { bPerceptionAllowed = bAllowed; }
	const FSandboxPerceptionView& GetPerceptionView() const { return PerceptionView; }
	const FSandboxGetUpView& GetGetUpView() const { return GetUpView; }
	/** R10: the viewer, and later fear and the behaviours (FSandboxBehaviourView). */
	const FSandboxBehaviourView& GetBehaviourView() const { return BehaviourView; }
	/** R10, step 3: who held which limb, when that changed, and how long two users asked for one limb at once (control.behaviour.limbs). */
	const FSandboxLimbClaims& GetLimbClaims() const { return LimbClaims; }
	/**
	 * R10, step 2: the seed the body's choices draw from (FSandboxChance), told by the run (a scenario's "seed") or the session (a counter
	 * of its own) as the body starts; 0, the default, draws nothing. The struggle of step 7 draws from it (behaviour.struggle).
	 */
	void SetChanceSeed(int32 Seed) { Chance.Reset(Seed); bVaryDrawn = false; }
	const FSandboxChance& GetChance() const { return Chance; }
	/**
	 * R10, step 8 in part (behaviour.commands): a command from whoever knows the player (a session, a run). get_up: up at once, the player
	 * near or not; refused while the body stands, falls, is held by two hands or pressed down, or is held up; done when it stands. stop:
	 * ends the command in force. Every command and its answer is kept (FSandboxBehaviourView::Commands). With the switch at 0: refused, off.
	 */
	void TellCommand(ESandboxCommand Command);
	/**
	 * R10, step 1: the nearest viewer told this frame (ESandboxSeenKind::Viewer), its distance over the floor to the nearest body of the
	 * character, cm; below 0 when none is told. Read only: it reads the bodies and what it was told.
	 */
	double NearestViewerCm() const;
	/**
	 * F11 of docs/face.md, for the eyes of the body's face: the point the body's attention is on. Where its neck was last turned to
	 * a point, if that was within the last frames (a threat, a hold, a thing that moves, who struck, the viewer a lying body
	 * watches: OutWhat "gaze"); else the viewer told whose head is nearest the body's head, within MaxViewerCm of it ("viewer").
	 * False with neither. Read only: it reads the head's body and what the body was told.
	 */
	bool GetLookPoint(double MaxViewerCm, FVector& OutCm, FName& OutWhat) const;

	/** Lets the clip's pose go: the target goes back to the state's pose within poses.blend_s. */
	void ReleaseClipPose();
	/** Whether a clip's pose is asked for (also while it is being let go), which clip, and its time now. */
	bool GetClipPose(FString& OutClipPath, double& OutTimeS, double& OutWeight) const;
	/**
	 * Where the clip whose pose is asked for has the pelvis, in the space of the clip's root (FSandboxClipPose::PelvisAt;
	 * gone over from the clip pose before as the pose is), and how much of the clip's pose the target has, 0 to 1. For
	 * whoever carries the body's pelvis through the clip. False without a clip.
	 */
	bool GetClipPelvis(FTransform& OutPelvis, double& OutWeight) const;
	/** Reads a clip for this body's joints without asking any pose of it: for whoever measures. Null with a reason if it cannot be read. */
	const FSandboxClipPose* ReadClip(const FString& ClipPath, FString& OutError);
	/** Every joint that has a muscle: its body and the body it hangs on, in the muscles' order. */
	void GetMuscleJoints(TArray<TPair<FName, FName>>& OutJoints) const;
	/** Every clip read so far, by path: for result files (how each joint of a clip fits the body). */
	const TMap<FString, TSharedRef<const FSandboxClipPose>>& GetClips() const { return Clips; }
	/** AQ-4: PushTuningToControls's passes, those that handed the controls nothing new, and the controls it handed new values. */
	int32 GetPushPasses() const { return PushPasses; }
	int32 GetPushPassesEmpty() const { return PushPassesEmpty; }
	int64 GetPushedControls() const { return PushedControls; }
	/** The motion library (R2, step 8), built at the first get-up; empty before. For result files. */
	const FSandboxMotionLibrary& GetMotionLibrary() const { return MotionLibrary; }

	/**
	 * What the body has taken from contacts with other simulated bodies since it was started: the sum of
	 * the contact impulses' sizes in N*s and the number of contact reports. Contacts with the static world
	 * (the floor under the feet) and between the character's own bodies are not hits and are not counted.
	 */
	double GetContactImpulseNs() const { return ContactImpulseNs; }
	int32 GetContactReportCount() const { return ContactReports; }
	/** Times the body doubled over (reactions.double_over_*), and the largest hit a contact brought into the belly, N*s. */
	int32 GetDoubleOverCount() const { return DoubleOvers; }
	double GetMaxBellyHitNs() const { return MaxBellyHitNs; }
	/** Times a hit on the head took the legs from under the body (reactions.knockdown_head_ns), and the largest hit a contact brought onto the head, N*s. */
	int32 GetKnockdownCount() const { return Knockdowns; }
	/** L2 (reactions.knee_give), counts for whoever measures: how many times a knee gave to a blow from behind, and how many such blows felled the body. */
	int32 GetKneeGiveCount() const { return KneeGives; }
	int32 GetKneeFellCount() const { return KneeFells; }
	/** FR-46 (reactions.sweep_fell_from_ns): how many kicks from a side swept a loaded lower leg from under the body. */
	int32 GetSweepFellCount() const { return SweepFells; }
	/** The fastest a thing came at each lower leg in the run (read only; with reactions.hit_by_speed, which sees things come), m/s. */
	double GetLegComesMaxMps(int32 Side) const { return Side == 0 || Side == 1 ? LegComesMaxMps[Side] : 0.0; }
	/** The fastest a thing came at the head of an upright body in the run, m/s, and the knockdowns by that speed (reactions.knockdown_head_from_mps). */
	double GetHeadComesMaxMps() const { return HeadComesMaxMps; }
	int32 GetKnockdownBySpeedCount() const { return KnockdownsBySpeed; }
	/** L4, on the floor (reactions.lying_flinch): hits that a lying body felt as a flinch. */
	int32 GetLyingFlinchCount() const { return LyingFlinches; }
	double GetMaxHeadHitNs() const { return MaxHeadHitNs; }

	/**
	 * Asks the whole body for a tone (limp, relaxed, ready, braced) for so long; it goes there and back by the tone's own
	 * time constants. Seconds 0 lets go of a level asked for.
	 */
	void RequestTone(ESandboxTone Level, double Seconds);

	/** Whether the muscles give weight torques now; the largest one so far and the largest change of one in a frame, N*m, with its joint and time. */
	bool IsCarryingWeight() const { return bWeightOn; }
	double GetWeightMaxNm() const { return WeightMaxNm; }
	double GetWeightStepMaxNm(FName& OutBone, double& OutTimeS) const { OutBone = WeightStepBone; OutTimeS = WeightStepAtS; return WeightStepMaxNm; }
	/** The share of the weight that the world holds up, as the weight torques take it. */
	double GetWeightHeld() const { return WeightHeld; }

	/** The values of the current state, as the tuning files and overrides give them. */
	const FSandboxBodyTuning& GetTuning() const { return Tuning; }
	/** How many times an edited file or an override changed the values of the state the body was in. */
	int32 GetTuningChangeCount() const { return TuningChangeCount; }

	ESandboxBodyState GetState() const { return State; }
	/** Standing, flinching or staggering: on its feet, with its balance in the controller's hands. */
	bool IsUpright() const { return IsUprightState(State); }
	static bool IsUprightState(ESandboxBodyState InState)
	{
		return InState == ESandboxBodyState::Standing || InState == ESandboxBodyState::Flinch || InState == ESandboxBodyState::Stagger;
	}
	/** Every state the body has been in, the first entry being Standing at time 0. */
	const TArray<FSandboxStateChange>& GetStateLog() const { return StateLog; }

	/**
	 * Told of every hit and every change of state as it happens, in the body's own tick. A hit is told in
	 * every state, when it has brought what makes a standing body flinch (thresholds.flinch_impulse_ns beyond
	 * the pressure already felt), and once a contact: a hand that lands and keeps pressing is one hit. The
	 * next is a contact after nothing was felt for thresholds.flinch_window_s, or a blow that lands while
	 * something is pressing already.
	 */
	FOnSandboxBodyEvent OnBodyEvent;
	/** Every event so far, in order. */
	const TArray<FSandboxBodyEvent>& GetEvents() const { return Events; }
	/**
	 * Which parts of the body are held from outside now. Called once a frame by whoever knows both the body
	 * and what holds it (a session, a scenario run); the body itself feels a hold only as the motion it
	 * causes. It tells its listeners when a hold begins and when it ends, and keeps the list. What the hands pull
	 * with counts as a push kept up (reactions.hold_felt), and the holds feed the drag, the carry's hold, the struggle,
	 * the held arms and the refusal of a command ("held").
	 */
	void TellHolds(TConstArrayView<FSandboxBodyHold> InHolds);
	const TArray<FSandboxBodyHold>& GetHolds() const { return Holds; }
	int32 GetMuscleCount() const { return Muscles.Num(); }
	int32 GetAssistCount() const { return Assists.Num(); }

	/** Assist load at the start of the current frame's physics step. */
	const FSandboxAssistLoad& GetAssistLoad() const { return AssistLoad; }
	/** Every force the world gives the body at the start of the current frame's physics step, body by body (decision 15). */
	const FSandboxAuthority& GetAuthority() const { return Authority; }
	/** Whether a clip asked for from outside leads the body now (SetClipPose with a lead): the world's help is then the lead's budget. */
	bool IsLedByClip() const { return IsClipLed(); }
	/** R4 after decision 248 (balance.clip_lead_yield): how many leads a hit or a fall ended, and when the first was (below 0: none). */
	int32 GetClipLeadDrops() const { return ClipLeadDrops; }
	double GetClipLeadDroppedS() const { return ClipLeadDroppedS; }
	/** Decision 522 (balance.lead_trip_ns): how many leads a thing on the way tripped. */
	int32 GetLeadTrips() const { return LeadTrips; }
	/** R4's stumbles (balance.clip_stumble): how many stumbles the body led itself through after a hit dropped its lead. */
	int32 GetClipStumbles() const { return ClipStumbles; }
	/** R4, the legs that follow a pull (balance.pull_walk): how many walks a pull began. */
	int32 GetPullWalks() const { return PullWalks; }
	/** Decision 434 (read only): how many of them were turned walks (balance.pull_walk_turn), and how many stops behind a hand that stopped and holds on a turned walk walked or set its step down for. */
	int32 GetPullWalkTurns() const { return PullWalkTurns; }
	int32 GetPullWalkHeldStops() const { return PullWalkHeldStops; }
	/** R4, decision 274 (balance.clip_lead_finish): how many hits a lead finished its step after, and when the first was (below 0: none). */
	int32 GetClipLeadFinishes() const { return ClipLeadFinishes; }
	double GetClipLeadFinishedS() const { return ClipLeadFinishedS; }
	/** R3: the way and the time of the fall under way (invalid when not Falling), and when the trunk first met the floor in it (below 0: not yet). */
	const FSandboxFallSense& GetFallSense() const { return FallSense; }
	/**
	 * L5, step 1 (fall.sign_outside_cm): the sign of a fall before it is called one, as measured: how many times it came, for each
	 * fall it came before by how long (s), how many falls from upright came without it, and how many times the body stood after it.
	 */
	struct FFallSignView
	{
		int32 Signs = 0;
		TArray<double> LeadS;
		int32 FallsWithout = 0;
		int32 Stood = 0;
	};
	const FFallSignView& GetFallSignView() const { return FallSignView; }
	double GetTrunkTouchedS() const { return TrunkTouchedS; }
	/** R3 (items a to f): how many falls R3 has run, whether the last one curled, which side it turned to (1 left, -1 right, 0 none). */
	int32 GetFallRunCount() const { return FallRun.Count; }
	bool GetFallRunCurled() const { return FallRun.bCurl; }
	int32 GetFallRunTurnSide() const { return FallRun.TurnSide; }
	double GetFallRunStartTimeToImpactS() const { return FallRun.StartTimeToImpactS; }
	/** The angle between a hand's palm and the floor at its first touch in the last fall R3 ran (0 flat; -1 it did not touch). Side 0 left. */
	double GetFallRunPalmToFloorDeg(int32 Side) const { return Side == 0 || Side == 1 ? FallRun.PalmToFloorDeg[Side] : -1.0; }
	/** L5, C48 (read only): each elbow's bend as its hand or forearm first met the world in the last run, degrees (0 straight); -1 none. */
	double GetFallRunElbowAtTouchDeg(int32 Side) const { return Side == 0 || Side == 1 ? FallRun.ElbowAtTouchDeg[Side] : -1.0; }
	double GetFallRunTouchS(int32 Side) const { return Side == 0 || Side == 1 ? FallRun.TouchS[Side] : -1.0; }
	double GetFallRunStartS() const { return FallRun.StartS; }
	/** The arm's reach in the last fall run, read only: the wrist's gap to its catch target at the start, its least and at the end, cm, and
	 *  the start's and the end's times, s (-1 none). Whether the arm reaches now: catching, and neither its hand nor the trunk has touched. */
	void GetFallRunReach(int32 Side, double& OutStartCm, double& OutMinCm, double& OutEndCm, double& OutStartS, double& OutEndS) const
	{
		const bool bSide = Side == 0 || Side == 1;
		OutStartCm = bSide ? FallRun.ReachGapStartCm[Side] : -1.0;
		OutMinCm = bSide ? FallRun.ReachGapMinCm[Side] : -1.0;
		OutEndCm = bSide ? FallRun.ReachGapEndCm[Side] : -1.0;
		OutStartS = bSide ? FallRun.ReachStartS[Side] : -1.0;
		OutEndS = bSide ? FallRun.ReachEndS[Side] : -1.0;
	}
	void GetFallRunReachHeights(int32 Side, double& OutTargetZ, double& OutWristZ) const
	{
		const bool bSide = Side == 0 || Side == 1;
		OutTargetZ = bSide ? FallRun.ReachTargetEndZ[Side] : 0.0;
		OutWristZ = bSide ? FallRun.ReachWristEndZ[Side] : 0.0;
	}
	/** Where the catching hand's target was last put, world, cm (read only). */
	FVector GetFallCatchPoint(int32 Side) const { return Side == 0 || Side == 1 ? FallRun.CatchPoint[Side] : FVector::ZeroVector; }
	bool IsFallArmReaching(int32 Side) const
	{
		return (Side == 0 || Side == 1) && FallRun.bActive && FallRun.bCatching[Side] && FallRun.ReachStartS[Side] >= 0.0 && FallRun.ReachEndS[Side] < 0.0;
	}
	/** C26 in R3's catch: hits felt while an arm caught, and whether a hand held the body then (the last run). */
	int32 GetFallRunHitsWhileCatching() const { return FallRun.HitsWhileCatching; }
	int32 GetFallRunArmsCaught() const { return FallRun.ArmsCaught; }
	bool GetFallRunHeldWhileCatching() const { return FallRun.bHeldWhileCatching; }
	/** The body's weight as the controller counts it, N. */
	double GetWeightN() const { return WeightN; }

	/** The body's balance as the controller saw it at the start of the current frame's physics step. */
	const FSandboxBalanceView& GetBalance() const { return Balance; }

	/**
	 * The body's balance as it is now: the bodies where they are, and the floor's push on the feet in the
	 * physics step made since the controller last ticked. Result files and overlays call this after a step
	 * and get that step's state. Reads only; the controller's own view (GetBalance) is not touched.
	 */
	void MeasureBalance(FSandboxBalanceView& OutView) const;

	/**
	 * What the world that does not move has pushed on each body with in the last step, N*s, by the body's index in the
	 * mesh. For measuring after a step; cleared by the next tick. (Where it pushed is not in the contact events: an
	 * event has the one nearest point of a contact, not where its force goes through.)
	 */
	TConstArrayView<FVector> GetSupportImpulsesNs() const { return SupportImpulseNs; }
	/** Whether a bone is one of the feet, toes included. */
	bool IsFootBone(FName Bone) const { return Bone == FootBoneName[0] || Bone == FootBoneName[1] || (!Bone.IsNone() && (Bone == ToeBoneName[0] || Bone == ToeBoneName[1])); }

	/**
	 * The targets of every muscle and assist control, as last handed to the solver. The muscles' targets
	 * are the pose Physics Control has cached, which is the one the drives really use. Read-only and never
	 * called by the simulation: this is for debug overlays. Empty before the first tick.
	 */
	void GetControlView(FSandboxBodyControlView& OutView) const;

	/** Simulated time since Start, at the beginning of the coming physics step. */
	double GetElapsedS() const { return ElapsedS; }

	/**
	 * Whether the capture point is further outside the support than the ankles and hips can bring back
	 * (balance.recoverable_cm) and has been for balance.decision_s, or is beyond a step's reach (at once), or a
	 * staggering body has rested off its support for balance.rest_step_s: the body needs a step. A standing or flinching body that needs one staggers; result files report the frames.
	 */
	bool IsStepNeeded() const { return bStepNeeded; }
	/** The capture point's margin to the support that the last decision was made on, cm; positive inside. */
	double GetDecisionMarginCm() const { return LastDecisionMarginCm; }
	/**
	 * What the fall is decided on, as last read while the body was upright and judged: how far the pelvis has tilted from upright
	 * (degrees; -1 while it is not judged: falling, lying, getting up) and how far it is below the height its stance holds it at
	 * (cm). Read only: a run writes them frame by frame (L5, step 1: a sign of a fall before it is called one).
	 */
	double GetPelvisTiltDeg() const { return LastTiltDeg; }
	double GetPelvisDropCm() const { return LastDropCm; }
	/** How many times a foot was planted anew, its assist anchor moved to where it landed. */
	int32 GetReplantCount() const { return ReplantCount; }

	/** Every recovery step so far, the one under way last (LandS below 0 while its foot is in the air). */
	const TArray<FSandboxStepRecord>& GetStepLog() const { return StepLog; }
	/**
	 * How far the feet stand from their stance: the right foot from where it would be beside the left one, as the
	 * two stood at Start (the places the feet are planted at, in the support's frame). cm.
	 */
	double GetStanceErrorCm() const;
	/**
	 * L2 (C46), read only: where the right foot's body is from the left one's now, and where the stance has it, both in the
	 * support's frame (x to the body's left, y ahead). cm. False before Start or without both feet.
	 */
	bool GetFeetOffsetsCm(FVector2D& OutNow, FVector2D& OutStance) const;
	/** Whether a step is under way, and where its foot is meant to be now (the point the swing has reached). */
	bool IsStepping() const { return Swing.bActive; }
	FVector GetSwingPoint() const { return Swing.Point; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

private:
	struct FMuscle
	{
		FName Control;
		FName ParentBone;
		FName ChildBone;
		ESandboxMuscleGroup Group = ESandboxMuscleGroup::Spine;
		/** The child's joint kind (FSandboxBodyTuning::JointKindOf), -1 for none: Tuning.JointScaleOfKind. */
		int32 JointKind = INDEX_NONE;
		/** The child's orientation relative to the parent in the reference pose. */
		FQuat ReferenceRelative = FQuat::Identity;
		/** The drive as PushTuningToControls last handed it over, for GetControlView. */
		double StiffnessNmPerRad = 0.0;
		double DampingNmsPerRad = 0.0;
		double MaxTorqueNm = 0.0;
		double PoseVelocityShare = 0.0;
		/** What it had as a fall began, which balance.fall_ease_s goes over from: N*m/rad, N*m*s/rad, share. */
		double FallFromStiffness = 0.0;
		double FallFromDamping = 0.0;
		double FallFromVelocityShare = 0.0;
		/** The weight torque the muscle gives on top of its spring in this step, world space, N*m (muscles.<group>.weight_share). */
		FVector WeightNm = FVector::ZeroVector;
	};

	enum class EAssistSlot : uint8 { Pelvis, Chest, Head, Feet };

	struct FAssist
	{
		FName Control;
		FName Bone;
		EAssistSlot Slot = EAssistSlot::Pelvis;
		/** Where the body's bone should be, in world space: what the solver is given now. */
		FTransform Target = FTransform::Identity;

		/** Pelvis, chest and head: the anchor in the support's frame (see SupportFrame), as it was at Start. */
		FVector SupportLocation = FVector::ZeroVector;
		FQuat SupportRotation = FQuat::Identity;
		/** Going over to a new support: from where, to where, for how long so far (below 0 when not), and in how long (GlideSeconds). */
		FTransform FollowFrom = FTransform::Identity;
		FTransform FollowTo = FTransform::Identity;
		double FollowElapsedS = -1.0;
		double FollowS = 0.0;

		/** Feet: 0 left, 1 right; -1 for the other bodies. */
		int32 Side = -1;
		/** Feet: the orientation the foot was planted with at Start, which the support's turn is counted from. */
		FQuat StartRotation = FQuat::Identity;
		/** Feet: whether it stood in the last tick, and how long it has been off the floor. */
		bool bStanding = true;
		double AirS = 0.0;
		/** Pelvis, chest and head: how far the anchor moves with the lean, per cm the centre of mass leans (its height over the centre of mass's). */
		double LeanFactor = 0.0;
		/** The lean last handed to the solver with this anchor, cm. */
		FVector2D AppliedLeanCm = FVector2D::ZeroVector;
	};

	/**
	 * Moves the assist's anchors with the support. A foot that lands after ReplantAirS in the air is planted
	 * where it landed: its anchor goes there. The anchors of pelvis, chest and head are fixed in the frame of
	 * the feet's anchors, and when that frame moves they follow it over AnchorFollowS, eased, so that no
	 * target jumps. While the feet stay where they are, nothing here touches a target.
	 */
	void FollowSupport(double DeltaTime);
	/** The support's frame from the feet's anchors: the point between them, and their mean turn about the vertical since Start. */
	void SupportFrame(FVector& OutLocation, FQuat& OutRotation) const;
	void SetAssistTarget(const FAssist& Assist);

	/** How far the capture point is inside the support it is judged against: the feet that stand, or the last ones that did. cm. */
	double DecisionMarginCm() const;
	/** Hull of the soles the last time a foot stood. */
	TArray<FVector2D> LastSupportPolygon;
	/** How long the capture point has been past the limit of a step being needed, and of balance being lost. */
	double StepNeededS = 0.0;
	double LostS = 0.0;
	bool bStepNeeded = false;
	double LastDecisionMarginCm = 0.0;
	double LastTiltDeg = -1.0;
	double LastDropCm = 0.0;
	/** L5, step 1: the sign's measure, how long the capture point has been that far out, when the sign that waits for its end came, and whether the body flinched or staggered in the tick before. */
	FFallSignView FallSignView;
	double FallSignHeldS = 0.0;
	double FallSignS = -1.0;
	bool bFallSignWasUp = false;
	void MeasureFallSign(float DeltaTime);
	/** L5, item 1 (fall.ready): the sign of a fall has come and the body still flinches or staggers: the fall's run goes already. */
	bool IsFallReady() const;
	/** The capture point's margin the fall's sign is read by: the support's (Balance.CaptureMarginCm), or within fall.sign_step_support_s of a step's landing the greater of it and the margin within the stance and the step's landing. cm. */
	double FallSignMarginCm() const;
	/** Stagger: how long the centre of mass has been over the support with the capture point within reach of the ankles. */
	double RecoveredS = 0.0;
	/** Stagger: how long the body has been at rest on both feet with its centre of mass and capture point off the support that touches. */
	double RestOffSupportS = 0.0;
	/** Whether the weakening of the last flinch has run its course (the muscles are back to full strength). */
	bool bFlinchWeakeningOver = true;

	/** A contact of one of the character's bodies, reported by the physics scene after the step. */
	UFUNCTION()
	void OnBodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

	/**
	 * The character notices an impulse on one of its bodies, however it got there, at a point (world space).
	 * Gathered over the frame and worked through in the next tick (FeelFrame).
	 */
	void FeelImpulse(FName Bone, const FVector& ImpulseNs, const FVector& PointCm);
	/**
	 * What was felt since the last tick: the pressure (the felt force, smoothed over reactions.pressure_s) and
	 * its moment about the support follow it; the impulse beyond the pressure is a hit, and a hit large enough
	 * makes a standing body flinch.
	 */
	void FeelFrame(double DeltaTime);
	/**
	 * Decision 199 (reactions.hit_by_speed): the simulated things near the body as the coming step begins, with their velocities then
	 * (a contact's own report comes after the solve, when a fist that struck moves with what it struck); and of what was felt since
	 * the last tick, the impulses' sizes summed and the part of them brought by something coming at the body too slowly to strike it.
	 */
	struct FComingThing
	{
		TWeakObjectPtr<const UPrimitiveComponent> Component;
		FVector VelocityCmS = FVector::ZeroVector;
		FVector AngularRadS = FVector::ZeroVector;
		FVector ComCm = FVector::ZeroVector;
	};
	TArray<FComingThing> ComingThings;
	/** Decision 201 (getup.keep_risen_stance_cm): the body stands as it rose from its last get-up, and nothing has made it leave Standing since. */
	bool bRisenStance = false;
	/**
	 * One contact with a thing, judged by how fast it came as it began: a fist that lands is a hit for the flinch's window after it
	 * landed, though it moves with what it struck from its second frame on; after that window what it brings is judged frame by frame.
	 */
	struct FComingContact
	{
		TWeakObjectPtr<const UPrimitiveComponent> Component;
		double StartS = 0.0;
		double LastS = 0.0;
		double StartShare = 1.0;
		/**
		 * Decision 506: a light thing's blow since BlowStartS, for no longer than the flinch's window (N*s), the most it was seen coming
		 * at (m/s), and the most it was seen coming at the head and at each lower leg (carried to a later report of the same blow once
		 * the thing is found driven: from the second frame of a contact on, the speed seen is the one after the impact).
		 */
		double BlowNs = 0.0;
		double BlowStartS = -1.0e9;
		double ComesMps = 0.0;
		double HeadMps = 0.0;
		double LegMps[2] = { 0.0, 0.0 };
	};
	TArray<FComingContact> ComingContacts;
	double FrameSizeNs = 0.0;
	double FrameSlowNs = 0.0;
	/** Notes the things near the body and their velocities (a scene query: read only). */
	void SeeComingThings();
	/** How fast a thing seen coming (ComingThings) came at a point along a way, m/s; 0 if it was not seen (FR-46 by speed). */
	double ComesMpsOf(const UPrimitiveComponent* Other, const FVector& PointCm, const FVector& Dir) const;
	/** The share of a contact with Other at PointCm, pushing the body along Dir, that is a hit by the speed Other came at it: 1 if not noted. */
	double HitShareBySpeed(const UPrimitiveComponent* Other, const FVector& PointCm, const FVector& Dir) const;
	/** Felt since the last tick: the impulses' sum, N*s; their moment about the support's height, horizontal part times height, N*s*cm; the body felt most. */
	FVector FrameImpulseNs = FVector::ZeroVector;
	FVector2D FrameMomentNsCm = FVector2D::ZeroVector;
	FName FrameBone;
	/** Where that largest contact of the frame touched the body, cm. */
	FVector FramePointCm = FVector::ZeroVector;
	/** The body FramePointCm is on, kept with it after the frame's own FrameBone is cleared (audit 10, life.hold_hand). */
	FName FramePointBone;
	/** When FrameBone and FramePointCm were taken (L3: a cover that begins later than its blow has no point of its own). */
	double FramePointS = -1.0;
	/**
	 * Doubling over: what the contact that is going on has brought into the belly from the front, N*s, when
	 * the belly last felt it, whether that contact has doubled the body over already; until when the pose is
	 * held and how much of it is on now; counts for whoever measures.
	 */
	double BellyHitNs = 0.0;
	double BellyFeltS = 0.0;
	bool bBellyDoubled = false;
	double DoubledUntilS = -1.0;
	double DoubledWeight = 0.0;
	/** R6, breath (behaviour.breath): how much of the breath is on (0 to 1), where in a breath the body is (radians), when it last moved on. */
	double BreathWeight = 0.0;
	double BreathPhase = 0.0;
	double BreathLastS = -1.0;
	double BreathDepth = 0.0;
	/** What behaviour.breath_effort_depth adds to the breath's depth now: its share of the fall's effort, kept as the breath goes. */
	double BreathEffortDepthNow = 0.0;
	/**
	 * Audit 10 (life.stir): the stir at its last rise and when that was; what of the contact felt now it has counted; how much of the
	 * stir an upright body shows now (0 to 1, eased), where in its breath that body is (radians); when the next glance back at the
	 * last blow is due, and where that blow came from.
	 */
	double StirAtLast = 0.0;
	double StirLastS = -1.0;
	double StirContactNs = 0.0;
	double StirShow = 0.0;
	double StirBreathPhase = 0.0;
	double StirGlanceDueS = -1.0;
	FVector StirLookCm = FVector::ZeroVector;
	bool bStirLookAtViewer = false;
	bool bStirLook = false;
	double StirNow() const;
	void AddStir(double Amount, bool bAtLeast);
	void UpdateStir(double DeltaTime);
	/**
	 * Audit 10 (life.head_level): how much of the levelling is on (0 to 1, eased), and where the world's up is as the chest sees it,
	 * in the component's frame of the reference pose (followed with the reflex's lag; valid once read).
	 */
	double HeadLevelShare = 0.0;
	FVector HeadLevelUp = FVector::UpVector;
	bool bHeadLevelRead = false;
	void UpdateHeadLevel(double DeltaTime);
	/**
	 * Audit 10 (life.idle_look, life.idle_shift): how long the body has been calm; the look about (when the next is due, until when
	 * this one lasts, -1 none, and where it goes in the support's frame); the shift of the weight (when the next is due, its goal
	 * and what is laid on now, toward the support's side, the eased middle value, and the same in the world); the draws made.
	 */
	double IdleCalmS = 0.0;
	double IdleLookDueS = -1.0;
	double IdleLookUntilS = -1.0;
	double IdleLookYawDeg = 0.0;
	double IdleLookPitchDeg = 0.0;
	double IdleShiftDueS = -1.0;
	double IdleShiftGoalCm = 0.0;
	double IdleShiftMidCm = 0.0;
	double IdleShiftNowCm = 0.0;
	double IdleShiftSide = 1.0;
	FVector2D IdleShiftWorldCm = FVector2D::ZeroVector;
	int32 IdleLookDraws = 0;
	int32 IdleShiftDraws = 0;
	/** Audit 10 (life.hold_look): since when the body has been held while upright (-1: it is not), and whether it looks at the hand now. */
	double HoldLookSinceS = -1.0;
	/** Audit 10 (life.press_look): where the body was last pressed, world space. */
	FVector PressLookCm = FVector::ZeroVector;
	bool bHoldLookAtHand = false;
	/**
	 * Audit 10 (life.lie_rest): whether the body lies in the rest pose and whether as its mirror image; since when; its muscles'
	 * share, 0 to 1; the draws made.
	 */
	bool bLieRestPose = false;
	bool bLieRestMirror = false;
	double LieRestSinceS = -1.0;
	double LieRestShare = 0.0;
	int32 LieRestDraws = 0;
	/** Since when nothing has held the body from settling (no cover, no hold, no hand offered, no palm); -1 while something does. */
	double LieFreeSinceS = -1.0;
	void UpdateLieRest(double DeltaTime);
	/**
	 * Audit 10 (life.fall_step): the step that fails. On from the first tick of a fall (once a fall: bFallStepTried) until the body
	 * lies, or a cover or a body that hangs lets it go; its share of the added pose, whether the right leg is the one thrown out,
	 * and the draws made. What the fall began from (EnterState): the foot that was in the air (-1 none), and whether the body
	 * was on its feet.
	 */
	bool bFallStep = false;
	bool bFallStepTried = false;
	bool bFallStepMirror = false;
	double FallStepShare = 0.0;
	int32 FallStepDraws = 0;
	int32 FallSwingSide = -1;
	bool bFallFromFeet = false;
	/** Audit 10 (life.cover_tire): since when the body has covered itself without a break (-1: it does not), and how tired the cover is, 0 to 1. */
	double CoverSinceS = -1.0;
	double CoverTireNow = 0.0;
	/** Decision 435 (life.cover_peek): when the next peek is due and when the one under way ends (-1: none), its share now, its side (0 the body's left, 1 its right), the draws made. */
	double CoverPeekDueS = -1.0;
	double CoverPeekUntilS = -1.0;
	double CoverPeekShare = 0.0;
	int32 CoverPeekDraws = 0;
	/** Decision 448 (life.prone_turn): the side a body on its front turns its face to (-1 or 1; 0 none chosen), and its draws. */
	int32 ProneTurnSide = 0;
	/** Decision 449 (life.prone_legs): the body is down on its front and holds its fall's legs let down. */
	bool bProneLegsDown = false;
	/** life.supine_arms: the body lies on its back and holds the rest pose's arms. */
	bool bSupineArms = false;
	/** Decision 486: since when the arms are let down, and the share of their own muscles. */
	double SupineArmsSinceS = -1.0;
	double SupineArmsShare = 0.0;
	/** Decision 493: another use (a cover, a palm, an offered hand) has the arms of a body that lies. */
	bool bSupineArmsTaken = false;
	int32 ProneTurnDraws = 0;
	/**
	 * Audit 10 (life.vary): this answer's factors, each 1 without a seed or with the switch off. The flinch's size; each arm's share
	 * (left, right) of the flinch's and the balancing poses, as drawn and as eased; the delays' and the holds'; whether the first
	 * draw has been made.
	 */
	double VaryFlinchNow = 1.0;
	double VaryArmGoal[2] = { 1.0, 1.0 };
	double VaryArmNow[2] = { 1.0, 1.0 };
	double VaryDelayNow = 1.0;
	double VaryHoldNow = 1.0;
	bool bVaryDrawn = false;
	/** Draws the next answer's factors. */
	void DrawVariation();
	/** Draws the first factors once the seed is known, and eases the arms' toward what was drawn. */
	void UpdateVariation(double DeltaTime);
	/** Turns of the arms' bones made larger or smaller by their side's factor; a factor of 1 leaves a turn as it is, to the bit. */
	void ScaleSideTurns(TArray<FSandboxPoseTurn>& Turns, bool bWithSwing = false) const;
	/** Audit 10 (life.arm_swing): each arm's balance pose against the stepping leg, a factor about 1 (left, right). */
	double ArmSwingNow[2] = { 1.0, 1.0 };
	bool IsCalm() const;
	double IdleDraw(FSandboxChance::EPurpose Purpose, int32& Count);
	void UpdateIdleLife(double DeltaTime);
	FVector IdleLookPointCm() const;
	/** L1 (behaviour.breath_front): the share of the breath that is the front's pose now (0 to 1), following how the body lies. */
	double BreathFrontShare = 0.0;
	/** Decision 204: the share of the breath that is poses.breath_sit (0 to 1). */
	double BreathSitShare = 0.0;
	int32 DoubleOvers = 0;
	double MaxBellyHitNs = 0.0;
	bool IsIntoBelly(FName Bone, const FVector& PointCm, const FVector& HitNs) const;
	/** A knockdown: what the contact that is going on has brought onto the head, N*s, when the head last felt it, whether it has felled the body already; counts for whoever measures. */
	double HeadHitNs = 0.0;
	double HeadFeltS = 0.0;
	bool bHeadFelled = false;
	/** When the last knockdown by a hit on the head began its fall (fall.plain_falls leaves that fall as it is), -1 before any. */
	double KnockdownFallS = -1.0;
	/** Decision 540 (fall.knockout_back): when the last knockdown by a blow that pushed the head back began, -1 before any or for one that did not. */
	double KnockoutBackS = -1.0;
	/** Whether the knockout's fall is the body's fall now: a knockdown from ahead, its fall not yet lying (ApplyPose, the neck's tone). */
	bool IsKnockoutBackFall() const;
	int32 Knockdowns = 0;
	double MaxHeadHitNs = 0.0;
	double FrameBoneImpulseNs = 0.0;
	/** The felt force smoothed over reactions.pressure_s, N: what an impulse has to exceed to be a hit. */
	FVector PressureN = FVector::ZeroVector;
	/**
	 * The force felt in every frame of the last reactions.held_push_s (the frame with the least of it), N, and
	 * its horizontal part times its height above the support, N*cm: a push that is held. A blow, over in a
	 * frame or two, leaves nothing here; its momentum is in the capture point already.
	 */
	FVector SustainedN = FVector::ZeroVector;
	FVector2D SustainedMomentNCm = FVector2D::ZeroVector;
	/** The same from contacts alone, the holds left out (decision 14: a press, apart from a hold), N, and its frames. */
	FVector SustainedContactN = FVector::ZeroVector;
	TArray<FVector> RecentContactN;
	/** The force and moment of each of the last frames, for SustainedN, oldest overwritten first. */
	TArray<FVector> RecentForceN;
	TArray<FVector2D> RecentMomentNCm;
	int32 RecentNext = 0;
	/** How far the body leans into a held push, after the lag: its centre of mass's offset from where it stands, cm (world x, y). */
	FVector2D LeanCm = FVector2D::ZeroVector;
	/** The assist's target of a body: its anchor, moved with the lean in proportion to the body's height. */
	FTransform AssistGoal(const FAssist& Assist) const;

	const FSandboxAssistTuning& AssistTuning(EAssistSlot Slot) const;
	bool ReadStateTuning(FSandboxBodyTuning& OutTuning, FString& OutError) const;
	/** The tuning of a state, as ReadStateTuning reads its own. */
	bool ReadTuningOf(ESandboxBodyState Of, FSandboxBodyTuning& OutTuning, FString& OutError) const;
	/** AQ-3: the values without a state and each state's, kept until the store's revision moves (ReadStateTuning). */
	static constexpr int32 KeptStateCount = static_cast<int32>(ESandboxBodyState::GetUp) + 1;
	struct FKeptTunings
	{
		uint32 Revision = MAX_uint32;
		bool bBase = false;
		FSandboxBodyTuning Base;
		TOptional<FSandboxBodyTuning> States[KeptStateCount];
	};
	/** On the heap: seven tunings in the object put the generated offsets of the properties after them out of range. */
	TUniquePtr<FKeptTunings> KeptTunings = MakeUnique<FKeptTunings>();
	/** Every state's tuning read into what ReadStateTuning keeps, at Start (AQ-3). */
	void WarmStateTunings();
	void EnterState(ESandboxBodyState NewState, const FString& Reason);
	void UpdateState(float DeltaTime);
	/** Strength of a muscle group right now, as a fraction of its tuning: below 1 while a hit's weakening runs (a flinch, the stagger after it, a lying flinch, a hit while getting up) and while the get-up's muscles come up. */
	double MuscleScale(ESandboxMuscleGroup Group) const;
	void FollowParams();
	void PushTuningToControls();
	void RefreshSolverIsland();
	void ReleaseIslandRefresh();
	void UpdateAssistLoad();
	/** Hands the pose of the tuning to the animation instance, which blends to it if it is new. */
	void ApplyPose();
	/** Works out the turns added on top of the pose this tick (the flinch's offset) and hands them over. */
	void UpdatePoseTurns();
	/** The head held steady (reactions.head_steady_damping): whether the neck's damping was raised last tick, so that a hit drops it at once. */
	bool bHeadSteadied = false;
	/** Whether the animation instance holds turns from an earlier tick. */
	bool bPoseTurnsSet = false;
	/**
	 * What a standing body does while nothing happens: the motion of the idle clip (poses.idle.*), added to the pose
	 * as turns of trunk, neck and arms, and a lean of the whole body about its ankles by the clip's sway. Carried in
	 * full only while Standing; eased out over poses.blend_s in any other state and in again after it, by its own
	 * clock like every other offset of the pose. The legs are left to the balance.
	 */
	FSandboxIdleMotion IdleMotion;
	/** The fingers: their axes, how much of each pose each hand has now (rest, fist, splayed, flat), and whether any has been handed over. */
	FSandboxFingerRig FingerRig;
	double FingerShare[2][4] = { { 0.0, 0.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0, 0.0 } };
	bool bFingersSet = false;
	/** Chooses each hand's pose of the fingers by what the body does and hands it to the animation (poses.fingers.*). */
	void UpdateFingers(double DeltaTime);
	void UpdateIdle(double DeltaTime);
	/** How much of the idle the body carries now, 0 to 1, before easing. */
	double IdleShare = 0.0;
	/** The idle clip's own clock (poses.idle.rate_wander), s; the time the clip is read at: that clock, or the run's time at 0. */
	double IdleClockS = 0.0;
	bool bIdleClockOn = false;
	double IdleTimeS() const { return bIdleClockOn ? IdleClockS : ElapsedS; }
	/** The idle's sway now: the lean it asks of the whole body, cm (world x, y). */
	FVector2D IdleSwayCm = FVector2D::ZeroVector;
	/**
	 * A clip's pose asked for in place of the state's (SetClipPose). The clips read so far are kept by path. Share
	 * is how much of the clip's pose the target has, before easing: it rises while the pose is held and falls once
	 * it is let go. A new clip or time starts from the pose handed over last (From) and goes over by CrossShare, so
	 * that the target never jumps.
	 */
	struct FClipHold
	{
		FString Path;
		double TimeS = 0.0;
		double Rate = 0.0;
		double Share = 0.0;
		bool bReleased = false;
		/** Decision 436: how long the layer, let go, takes to fade, s; 0: poses.blend_s. */
		double FadeS = 0.0;
		/** Asked for from outside (SetClipPose), not by the body's own get-up: the body then leaves its balance alone. */
		bool bOutside = false;
		TArray<FSandboxPoseBone> From;
		/**
		 * L6 (getup.start_order): which part each bone of From belongs to (0 the trunk and the head, 1 an arm, 2 a leg), for a
		 * get-up's start that crosses part by part. Empty: one share for the whole pose.
		 */
		TArray<uint8> FromPart;
		double CrossShare = 1.0;
		/** How long the cross from From takes, s; 0: poses.blend_s (a get-up's start sets getup.start_blend_s). */
		double CrossS = 0.0;
		/** What was handed to the animation instance last. */
		TArray<FSandboxPoseBone> Last;
		/** The clip's pelvis, as the pose: where it goes over from, and where it is now. */
		FTransform FromPelvis = FTransform::Identity;
		FTransform LastPelvis = FTransform::Identity;
	};
	FClipHold ClipHold;
	/** L6 (getup.start_order): the part a bone belongs to, by its ancestors (0 the trunk and the head, 1 an arm, 2 a leg). */
	uint8 StartPartOf(int32 MeshBoneIndex) const;
	/** How far a part's own cross has come at the clip layer's share of the whole (getup.start_arms_at, _legs_at, _part_share). */
	double StartPartOver(uint8 Part) const;
	TMap<FString, TSharedRef<const FSandboxClipPose>> Clips;
	/** A clip this body has taken, by its key; null for none. */
	const FSandboxClipPose* FindClip(const FString& Key) const { const TSharedRef<const FSandboxClipPose>* Found = Clips.Find(Key); return Found ? &Found->Get() : nullptr; }
	/** A clip read for this body's joints, from the process's clips or read now and kept there (AQ-2). */
	TSharedPtr<const FSandboxClipPose> ProcessClip(const FString& Path, const FString& Key, bool bMirror, FString& OutError) const;
	/** A clip's path as an object's, its key and whether it is read as its mirror image. */
	static void ClipPathOf(const FString& ClipPath, FString& OutPath, FString& OutKey, bool& bOutMirror);
	/** The get-up library's clips read into the process's at Start (AQ-2). */
	void WarmClips();
	void UpdateClipPose(double DeltaTime);
	/** The clip at a path, read if it has not been yet; OutPath is the path it is kept by. Null with a reason if it cannot be read. */
	const FSandboxClipPose* FindOrReadClip(const FString& ClipPath, FString& OutPath, FString& OutError);
	/** Makes a clip's pose the target (SetClipPose without the rule that the body then leaves its balance alone). */
	bool HoldClip(const FString& ClipPath, double TimeS, double Rate, FString& OutError);
	bool IsPosedFromOutside() const { return !ClipHold.Path.IsEmpty() && ClipHold.bOutside; }

	/**
	 * The get-up (ESandboxBodyState::GetUp). A body that has lain still for getup.rest_s takes the clip whose pelvis
	 * lies most like its own, turned about the vertical to how the body lies and put where its pelvis is (Frame: the
	 * clip's root in the world). The muscles are asked for the clip's pose and the carry pulls every body toward
	 * it (the assist gives nothing while led); both come up from nothing over getup.ease_s. Led (FSandboxCarry), the clip's time runs at its
	 * own rate and stops only while the muscles come up, for a press that holds the body down, for the push from a tabletop and
	 * at its end until the body is upright on both feet (or slows with the holds, decision 14); a pelvis that
	 * falls too far behind gives the attempt up as lost. Through the clip, upright and on both feet, the body stands;
	 * thrown off, held up or kept waiting too long, it lets go and lies again.
	 */
	struct FGetUpRun
	{
		FString Path;
		/** FR-63 (getup.over_surface): this attempt began over a surface, its feet on the floor. */
		bool bOverSurface = false;
		/** Decision 202 (the push from a tabletop): its start is the push from the tabletop (StartPartOver's parts; the clip waits for it). */
		bool bTablePush = false;
		FTransform Frame = FTransform::Identity;
		/** How long the clip's time has stood still now, and how long it has waited in all. */
		double StallS = 0.0;
		double WaitedS = 0.0;
		/** How long it has waited in all while nothing pressed on the body (getup.wait_s). */
		double FreeWaitS = 0.0;
		/** At the clip's end, how long it has been upright with one foot carrying the weight, without a break (getup.stood_one_foot_s). */
		double OneFootS = 0.0;
		bool bEased = false;
		/** Whether the attempt has a clip to be led by, and whether it has been counted as led or not (FSandboxGetUpView, decision 17). */
		bool bCarryAsked = false;
		bool bLedCounted = false;
		/** Decision 22 (getup.start_blend_s): whether the start is blended, and where each body was as the attempt began (world). */
		bool bStartBlend = false;
		TMap<FName, FTransform> StartBodies;
		/**
		 * R2, step 9 (getup.roll): the attempt began with a roll and is in it (no clip yet), or has rolled and goes on by a clip; which
		 * side lay down and which way it rolls; when the clip began (the carry's ease is counted from it after a roll). Which of
		 * FSandboxGetUpView::Starts is this attempt's clip (INDEX_NONE before it has one).
		 */
		bool bRolling = false;
		bool bRolled = false;
		/** The roll's pose has come in and goes on toward getup.roll_push times its angles. */
		bool bRollPushed = false;
		/** L6 again (getup.roll_staged): the limbs are at their supports and the trunk turns over them. */
		bool bRollTrunk = false;
		/** L6 again: every posed bone's local rotation as the body lay when the roll began (read only of the body); the trunk's are held. */
		TArray<FSandboxPoseBone> RollLay;
		bool bRollOnLeft = false;
		bool bRollToFront = false;
		/**
		 * Decision 384 (getup.turn_front): the stage of a turn onto the front (0 gathers on the back, 1 pushes onto the side, 2 goes
		 * over onto the front, 3 settles there), INDEX_NONE for a roll that is no such turn; when the stage began.
		 */
		int32 TurnStage = INDEX_NONE;
		double TurnStageAtS = 0.0;
		/** Decision 387: when the hand that comes over was laid on the floor (-1: not yet); the turn ended with the front looking down. */
		double TurnPalmAtS = -1.0;
		/** Decision 389: the hand laid in this turn was let go because its place was one no longer; none is laid again. */
		bool bTurnPalmLost = false;
		bool bTurnedOver = false;
		/** Decision 491: the turn ended propped on the hand that came over (getup.turn_prop_from_s). */
		bool bTurnPropped = false;
		/** C49 (getup.roll_still_s): when the roll was over and began to wait for the trunk to be still (-1: not yet). */
		double RollStillFromS = -1.0;
		/** The last tick the wait was reached. */
		double RollStillSeenS = -1.0;
		/** R10, step 5: turned back (behaviour.stay_down): the clip runs back to LowerToS, then the attempt is given up. */
		bool bLowering = false;
		double LowerToS = 0.0;
		/** What turned it back, the kind its attempt is given up with: Afraid, or Offered (give_hand told while it rose). */
		ESandboxGiveUp LowerKind = ESandboxGiveUp::Afraid;
		/** The clip's pace as it was turned back, which goes over to the pace back over behaviour.lower_turn_s. */
		double LowerFromRate = 0.0;
		/** R10, step 8 in part: a lowering ended by get_up; the clip's pace goes from RaiseFromRate back to its own over lower_turn_s. */
		double RaiseFromS = -1.0;
		double RaiseFromRate = 0.0;
		double ClipStartedS = 0.0;
		int32 StartIndex = INDEX_NONE;
		/**
		 * R2, step 10: the clip's floor as it began (getup.fit_surface: what the pelvis lay on; set only then), the motion library's
		 * variant of the clip (INDEX_NONE without one), and the fit to the floor as followed now (getup.fit_floor), cm.
		 */
		bool bFloorSet = false;
		double FloorZ = 0.0;
		int32 Variant = INDEX_NONE;
		double FitCm = 0.0;
	};
	/** The clip's floor for C27's 70 cm and the like: the attempt's own (getup.fit_surface) or the floor last stood on. cm. */
	double GetUpFloorZ() const { return GetUpRun.bFloorSet ? GetUpRun.FloorZ : LastSupportHeightCm; }
	/** What the pelvis lies on now: the height of the first thing a sweep down from it meets, the character left out; false if none. Read only. */
	bool SurfaceUnderPelvis(double& OutZ) const;
	/** While a clip is being chosen (getup.fit_surface): the floor the matcher lays it on. */
	bool bChoosingFloorSet = false;
	double ChoosingFloorZ = 0.0;
	/** FR-63 (getup.over_surface): the attempt being chosen is of a body over a surface with its feet on the floor. */
	bool bChoosingOverSurface = false;
	/** The fit to the floor at the clip's time (getup.fit_floor; the library's FitCm between keys), cm; 0 without a variant. */
	double FitAtCm(double TimeS) const;
	/** getup.fit_free_z: for each body of the carry, what is left of its vertical spring (0 for a body the clip has on its floor that touched the world). */
	void FreeVerticals(TArray<double>& OutShares) const;
	/** Which of the mesh's bodies touched the world in the last step (getup.fit_free_z only), by body index. */
	TArray<bool> TouchedWorld;
	FGetUpRun GetUpRun;
	FSandboxGetUpView GetUpView;
	bool bGetUpAllowed = true;
	/** Set when a get-up could not begin (a clip is missing): it is not tried again. */
	bool bGetUpBroken = false;
	/** The clip of the attempt that was given up last: the next attempt goes another way if there is one. Empty after a get-up. */
	FString GivenUpClip;
	/** How long the body has lain still. */
	double LyingS = 0.0;
	/**
	 * N7: the hardest hit felt in the last second and when (any state), and the hardest that felled the body: from a second
	 * before its fall to its get-up. N*s, s.
	 */
	double RecentHitNs = 0.0;
	double RecentHitS = -1.0;
	/** When the largest hit of the chain RecentHitNs holds came (L5, fall.plain_blow_ns). */
	double RecentHitPeakS = -1.0;
	double FellByNs = 0.0;
	/** How long a body that lies waits before it gets up (getup.rest_s, and getup.rest_per_ns_s of FellByNs). Seconds. */
	double GetUpRestS() const;
	/** The mesh's own space when the body was started: the space a clip's root is in for a body that stands as this one stood. */
	FTransform StartSpace = FTransform::Identity;
	bool StartGetUp(FString& OutError);
	/**
	 * The clip of a get-up chosen and begun (the matcher's or the rule's), as an attempt of its own (bNewAttempt: counted, the state
	 * entered) or after a roll within the attempt (the state as it is, the muscles as they have come up). False with a reason.
	 */
	bool StartClip(bool bNewAttempt, FString& OutError, bool bAfterTable = false);
	/**
	 * Decision 202 (getup.table_palms, table_push): whether the body lies over a surface with its feet on the floor (getup.over_surface's
	 * test), and the floor under it. Read only.
	 */
	bool IsOverSurface(double& OutFloorZ, bool bLog) const;
	/**
	 * Decision 202: where each palm would lie on a fixed surface under its shoulder (false for a side without one), the fingers' way along
	 * it, and the surface's height. Read only.
	 */
	bool FindTablePalms(double FloorZ, FVector OutPalm[2], FVector OutAlong[2], bool bOutSide[2], double& OutTopZ) const;
	/** Decision 202: the attempt begun with its palms on the tabletop (the state entered, counted as an attempt). */
	bool StartTablePalms(const FVector Palms[2], const FVector Alongs[2], const bool bSides[2], double TopZ, FString& OutError);
	/** Decision 202: the palms followed every tick (placed, lowered, pressed, let go), and the phase before the clip ended in time. */
	void UpdateTablePalms(double DeltaTime);
	/** Decision 202: a palm on the tabletop let go over getup.table_release_s, its turn with it. */
	void ReleaseTablePalm(int32 Side);
	/** Decision 202: the get-up has ended (stood, given up): every palm still on the tabletop let go, the pose it lay in let go. */
	void EndTablePalms();
	/** Decision 212 (getup.table_step): the step of the back foot under the body in the push, followed every tick; and its release. */
	void UpdateTableStep(double DeltaTime);
	void ReleaseTableStep();
	/** Decision 202: how much stronger the muscle of an arm whose palm lies on the tabletop is (1 for every other muscle: exact). */
	double TableArmScale(FName ChildBone) const;
	/** Decision 202: the carry's share left to a body of an arm whose palm lies on the tabletop (1 for every other body: exact). */
	double TableCarryShare(FName Bone) const;
	struct FTablePalms
	{
		/** In the phase before the clip, its palms coming onto the tabletop; the attempt began so (kept while its clip runs). */
		bool bPalming = false;
		bool bTabled = false;
		double StartedS = -1.0;
		/** Each palm: on the tabletop (placed), being let go, the point of the palm's middle on it, the fingers' way, when it was placed. */
		bool bPlaced[2] = { false, false };
		bool bReleasing[2] = { false, false };
		FVector PalmCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
		FVector AlongWorld[2] = { FVector::ZeroVector, FVector::ZeroVector };
		FVector WristCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
		/** How far above the surface each palm comes first. cm. */
		double ApproachCm[2] = { 0.0, 0.0 };
		/** Where each wrist goes first, up clear of the tabletop (decision 209). */
		FVector LiftCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
		/** When each palm first lay on the surface (-1: not yet). */
		double OnS[2] = { -1.0, -1.0 };
		double TopZ = 0.0;
		/** The pose the body lay in (each posed bone's local rotation), held under the palms while they come. */
		TArray<FSandboxPoseBone> Lay;
		bool bLayHeld = false;
		/** Where each body lay as the palms began (world): the carry holds it there while they come. */
		TMap<FName, FTransform> LayBodies;
		/**
		 * Decision 212 (getup.table_step): the foot that steps under the body in the push (-1: none yet), its way from where it stood to
		 * where it is set down flat, when it began, its last target, the trunk's way over the floor, and whether it is placed or let go.
		 */
		int32 StepSide = INDEX_NONE;
		bool bStepPlaced = false;
		bool bStepReleasing = false;
		double StepStartS = -1.0;
		FVector StepFrom = FVector::ZeroVector;
		FVector StepTo = FVector::ZeroVector;
		FVector StepTarget = FVector::ZeroVector;
		FVector StepAlong = FVector::ZeroVector;
		bool Any() const { return bPalming || bPlaced[0] || bPlaced[1] || bReleasing[0] || bReleasing[1] || bLayHeld || bStepPlaced || bStepReleasing; }
	};
	FTablePalms TableRun;
	bool bTableArmWasStrong = false;
	/** Decision 212: each foot's ways in its own frame where the reference pose stands it flat (along toward the ball, the sole down), and the ankle's range; read once. */
	bool FootAxesSet[2] = { false, false };
	FVector FootAlongLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector FootDownLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FSandboxJointLimits FootLimits[2];
	/** Decision 202 (getup.table_legs): the clip being chosen follows a push from a tabletop (the matcher's window is table_from_s to table_to_s). */
	bool bChoosingTableLegs = false;
	/** The view's figures of one attempt set back as it begins (StartClip, StartRoll). */
	void BeginAttemptView();
	/**
	 * R2, step 9 (getup.roll): how the body lies (FSandboxBodyProbe::LyingSide from its hip joints and trunk, read only); a roll begun
	 * as an attempt; and the roll followed every tick until it is done or its time is out, when the clip begins.
	 */
	bool ReadLyingSide(double& OutSideDeg, bool& bOutOnLeft, bool& bOutFacingDown) const;
	bool StartRoll(double SideDeg, bool bOnLeft, bool bFacingDown, FString& OutError);
	/** Decision 524 (getup.turn_away): whether something is beside the lying trunk on its left (or right) side. Reads only. */
	bool IsSideBlocked(bool bLeft) const;
	/** Decision 524: how many turns went over the other side, away from what lay beside the body. */
	int32 TurnsAway = 0;
public:
	int32 GetTurnsAway() const { return TurnsAway; }
private:
	void UpdateRoll(double DeltaTime);
	/** Which way the last roll of an attempt that was given up went (0 back, 1 front; INDEX_NONE: none): the next roll goes the other way. */
	int32 GivenUpRollWay = INDEX_NONE;
	/** The carry's ease: GetUpEase(), or after a roll the same ease counted from when the clip began. 0 to 1. */
	double CarryEase() const;
	/**
	 * The share of the old balance assist a state gives: 1 but while getting up, where the pull that helps the body up comes up from
	 * nothing as its muscles do (CarryEase); led, the carry pulls instead (FSandboxCarry), and a body that rolls (getup.roll) is
	 * pulled by nothing.
	 */
	double AssistStateEase() const;
	/**
	 * R2, step 8: the motion library's list (text), the library itself (at the first get-up), the matcher's weights, the body as the matcher sees it, and its choice: a clip's key, the time to start
	 * at and the clip's root in the world. False with a reason.
	 */
	FSandboxMotionSpec MotionSpec;
	bool bMotionSpecTried = false;
	bool bMotionSpecRead = false;
	FSandboxMotionLibrary MotionLibrary;
	bool bMotionLibraryFailed = false;
	FString MotionLibraryError;
	bool ReadMotionSpec(FString& OutError);
	bool BuildMotionLibrary(FString& OutError);
	FSandboxMatchSettings MatchSettings() const;
	void MatchBody(FSandboxMatchBody& OutBody) const;
	bool ChooseByMatch(FString& OutKey, double& OutTimeS, FTransform& OutFrame, FSandboxGetUpStart& InOutStart, FString& OutError);
	/** How far the clip, laid at Frame from TimeS, stands from the body as it lies (FSandboxGetUpStart's measures). Read only. */
	void MeasureStart(const FSandboxClipPose& Clip, double TimeS, const FTransform& Frame, FSandboxGetUpStart& InOutStart);
	void UpdateGetUp(double DeltaTime);
	/** The plank and the shape at 70 cm, measured while getting up (read only). */
	void MeasureGetUpShape(const FTransform& PelvisNow, double Ease, double DeltaTime);
	void GiveUpGetUp(ESandboxGiveUp Kind, const FString& Reason);
	/**
	 * R10: turns a get-up under way back (behaviour.stay_down's afraid body, or give_hand told while it rose): the clip runs back to where
	 * the attempt began, led, and the attempt is then given up with Kind; in a roll, or with no way to lower, it is given up at once with
	 * AtOnceWhy. NearS is when what turned it back began (the player came near, the command was told). Kept in BehaviourView.Lowerings.
	 */
	void TurnBackGetUp(ESandboxGiveUp Kind, double NearS, const FString& AtOnceWhy);
	/** The pelvis's height over the floor the get-up reads, cm (0 without a pelvis). */
	double PelvisOverFloorCm() const;
	/**
	 * Whether a body that has lain long enough may begin to get up now, and why not (decision 18: not while it is dragged). The one
	 * place a get-up is held back from beginning; R10 adds its reasons here.
	 */
	bool CanBeginGetUp(FString& OutWhy) const;
	/** Why the last get-up was held back from beginning (CanBeginGetUp), said once in the log. */
	FString HeldBackWhy;
	/**
	 * Decision 18 (getup.drag): the drag, followed every tick before the state is (read only of the holds and the pelvis): how long
	 * holds have pulled the body hard enough or moved its pelvis along their pull, and when that last held. A get-up dragged for
	 * getup.drag_s is given up and the world lets go at once.
	 */
	void UpdateDrag(double DeltaTime);
	double DragS = 0.0;
	double DraggedLastS = -1.0;
	/**
	 * R2, step 12 (getup.arm_answer, FR-43): each arm's answer to a hand that holds it while the body gets up by its clip (0 none, 1 it
	 * yields, 2 it pulls in), the factor on that arm's muscles, and whether its hand is placed. Every tick with arm_answer above 0.
	 */
	void UpdateHeldArms(double DeltaTime);
	int32 HeldArmAnswer[2] = { 0, 0 };
	double HeldArmScale[2] = { 1.0, 1.0 };
	/** Where a pulled-in hand is held, in the chest's space, as worked out when the pull-in began (fixed: a direction worked out anew each tick flipped as the holding point passed the shoulder). */
	FVector HeldArmInChest[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** Where each held arm's hand is placed now: it follows its answer's point over getup.arm_follow_s, from where the hand was, never in a step. */
	FVector HeldArmPlaced[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** A held arm let go: its placed point in the chest's frame, which the fading target follows until its weight has gone. */
	bool bHeldArmReleasing[2] = { false, false };
	FVector HeldArmReleaseInChest[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** The held arm's elbow pole, chosen across the reach as the answer begins and kept to its release (ArmPoleAcross). */
	FVector HeldArmPole[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** A held arm placed as R3's catch places an arm: the pole kept (chosen once, HeldArmPole), the anatomical hinge, blended by the joints' turns. */
	void PlaceHeldArm(int32 Side, const FVector& Point, double Weight);
	/** Whether the body braces now (an asked tone, a brace, anticipation): what decides an arm's answer by state. */
	bool IsBraced() const;
	/** The holds' pull together, as vectors (N), and whether they pull or move the pelvis as a drag does now. */
	FVector HoldsPullN() const;
	/**
	 * The led get-up (getup.carry; docs/active-ragdoll.md, part R1): every body pulled by the world toward where the clip has it.
	 * The springs are made when a led get-up first begins. Their share follows the get-up's ease up, and goes down by its own clock
	 * (getup.carry_release_s) when the get-up has ended, with the last targets kept; a hit takes a share of it in proportion to its
	 * impulse, all of it at getup.carry_yield_ns, which comes back over getup.hit_back_s (decision 20).
	 */
	FSandboxCarry Carry;
	double CarryShare = 0.0;
	/**
	 * Decision 243's trial (a scenario's clip_pose with "lead"): a clip asked for from outside laid at the standing body's feet (Frame: the
	 * clip's feet at its first time onto the body's, turned about the vertical) and leading it, the carry's springs pulling every body toward
	 * where the clip has it, up to Share; ends when the clip's pose is let go.
	 */
	struct FClipLead
	{
		bool bActive = false;
		FString Path;
		FTransform Frame = FTransform::Identity;
		double Share = 0.0;
		/** The clip's places scaled by the body's pelvis height over the clip's (the sample's actor is taller), before Frame. */
		double Scale = 1.0;
		/** Decision 244's trial (balance.clip_lead_anchor_s): which of the clip's feet are set down, whether that has been read once, whether this lead goes on from another, and what of the frame's move along the floor is still to come. */
		bool bPlanted[2] = { false, false };
		bool bPlantsSeen = false;
		bool bContinued = false;
		/**
		 * Audit 10 (balance.clip_lead_cross_s): for a lead that goes on from another, how far the clip before had each of the carry's
		 * bodies from where this one has it at the handover (place and turn, by the carry's index), and when that was (-1: not read).
		 */
		TMap<int32, FTransform> CrossOff;
		double CrossFromS = -1.0;
		/** Decision 274 (balance.clip_lead_finish): the foot whose step the lead finishes after a hit, and until when at most; INDEX_NONE: none. */
		int32 FinishSide = INDEX_NONE;
		double FinishUntilS = -1.0;
		/** Decision 274 (balance.clip_lead_finish_to_stop): whether that finish goes on through the recorded stop the clip is chained to. */
		bool bFinishToStop = false;
		/** Whether this lead is a stumble's (UpdateStumble): a hit ends it at once, whatever balance.clip_lead_finish says. */
		bool bStumble = false;
		FVector PendingCm = FVector::ZeroVector;
		/** Decision 244's trial (balance.clip_lead_unload_share): where the carry's targets above the legs are moved toward the foot that stands, how long the clip has waited for the other foot, and for which (-1 none). */
		FVector ShiftCm = FVector::ZeroVector;
		double WaitS = 0.0;
		int32 WaitSide = -1;
		/** Decision 245 (balance.clip_lead_feet_own): where each foot the clip has down is held, as the body's foot was when the clip set it down. */
		FTransform FootHold[2] = { FTransform::Identity, FTransform::Identity };
		/** Decision 245 (balance.clip_lead_start_blend_s): when the lead's carry began (-1 before), and where each body was then. */
		double StartS = -1.0;
		TMap<FName, FTransform> StartBodies;
		/** Decision 245 (balance.clip_lead_unload_first): the clip has lifted a foot in this lead. */
		bool bLifted = false;
		/** Decision 245 (balance.clip_lead_feet_own): which feet are held where the body's came down (the clip's set down, or the body's touched, clip_lead_touch_mps). */
		bool bOwnHeld[2] = { false, false };
	};
	/**
	 * Decision 247 (balance.clip_lead_trunk_upright): the turn, in the world, that takes the share of the leading clip's forward lean of the
	 * trunk away at its time now; identity without a lead or at 0.
	 */
	FQuat ClipLeadUpright() const;
	/**
	 * R4's steps every way (balance.clip_lead_lay_facing): the way the body faces, level and of length 1, in the world: the start's facing (+y of
	 * the mesh, as the character stands at Start) turned about the vertical by the feet's mean turn since Start.
	 */
	FVector BodyFacing() const;
	/** Decision 244's trial: 0 while a leading clip waits for the foot it lifts next to unload (balance.clip_lead_unload_share), else 1; moves the shift. */
	double ClipLeadPace(double DeltaTime);
	FClipLead ClipLead;
	/** Decision 244's trial: the clip that leads on after this one (ChainClipPose), and whether the chain's last is let go at its end. */
	struct FClipChain { FString Path; double LeaveS = -1.0; double FromS = 0.0; bool bReleaseAtEnd = false; };
	FClipChain ClipChain;
	/** (Read only) the 0.05 s of the leading clip last logged. */
	int32 ClipLeadLogged = -1;
	/** While a clip's lead ends: the body is stood anew where it is (EnterState's anchors, as after a stagger). */
	bool bClipLeadEnding = false;
	bool IsClipLed() const { return ClipLead.bActive && !ClipHold.bReleased && ClipHold.bOutside && ClipHold.Path == ClipLead.Path && !bCarryBroken; }
	/** balance.clip_lead_assist_off: the assist's springs are let go while a clip leads (PushTuningToControls). */
	bool IsClipLedAssistOff() const { return Tuning.Balance.ClipLeadAssistOff > 0.5 && IsClipLed(); }
	/** Whether the last push of the controls had the assist let go for a lead: a change pushes them again (UpdateCarry). */
	bool bAssistLetForLead = false;
	/**
	 * R4 after decision 248 (balance.clip_lead_yield): the lead ends at once and the body is its own: the carry's share goes to 0 in this tick,
	 * the clip's pose is let go as at a lead's end (ReleaseClipPose: the feet planted where they stand, the assist anchored there), and the
	 * body judges its balance again in this tick.
	 */
	void DropClipLead(const FString& Why);
	/** (Read only) how many leads a hit or a fall ended, and when the first was (-1 none). */
	int32 ClipLeadDrops = 0;
	double ClipLeadDroppedS = -1.0;
	/** Decision 522 (balance.lead_trip_ns): what a led leg has run into over the window, when last, the trips, and a trip not yet stood up from. */
	double LeadTripSumNs = 0.0;
	double LeadTripLastS = -1.0e9;
	double LeadTripStartS = -1.0e9;
	int32 LeadTrips = 0;
	bool bLeadTripped = false;
	/** Decision 522: a trip felt in a contact, its lead dropped in the next FeelFrame (not inside the contact's dispatch), and why. */
	bool bLeadTripDue = false;
	FString LeadTripWhy;
	/** (Read only) how many hits a lead finished its step after, and when the first was (-1 none). */
	int32 ClipLeadFinishes = 0;
	double ClipLeadFinishedS = -1.0;
	/** When a lead was last dropped (below 0: never): balance.clip_lead_drop_ready_s. */
	double ClipLeadLastDropS = -1.0;
	/** Decision 480: the time of a drop that a hand letting go as its pull walk began made (below 0: none); the calm and the needed
	 * steps after a drop do not follow it, the drop's ready time without a fall's sign does. */
	double ClipLeadEarlyDropS = -1.0;
	/** The time of the last drop before that early one (below 0: none), whose calm and needed steps still hold. */
	double ClipLeadBeforeEarlyS = -1.0;
	/** The drop the calm and the needed steps follow: the last one, or the one before it when the last was an early one. */
	double ClipLeadDropForStepsS() const { return ClipLeadLastDropS == ClipLeadEarlyDropS ? ClipLeadBeforeEarlyS : ClipLeadLastDropS; }
	/** Decision 274: the foot the led clip has in the air now (moving along the floor at balance.clip_lead_plant_mps or more), or INDEX_NONE. */
	int32 ClipSwingingFoot() const;
	/** Within balance.clip_lead_drop_calm_s of a lead's drop: no balancing arms, the neck steady. */
	bool IsCalmAfterLeadDrop() const
	{
		return Tuning.Balance.ClipLeadDropCalmS > 0.0 && ClipLeadDropForStepsS() >= 0.0 &&
			ElapsedS - ClipLeadDropForStepsS() < Tuning.Balance.ClipLeadDropCalmS;
	}
	/** Within balance.clip_lead_drop_needed_s of a lead's drop: only the steps balance needs, no chosen step and no follow. */
	bool IsNeededStepsOnly() const
	{
		return Tuning.Balance.ClipLeadDropNeededS > 0.0 && ClipLeadDropForStepsS() >= 0.0 &&
			ElapsedS - ClipLeadDropForStepsS() < Tuning.Balance.ClipLeadDropNeededS;
	}
	/**
	 * R4's stumbles (balance.clip_stumble): before a hit drops a lead, whether it is one to stumble from (from behind along the led way, the
	 * pelvis fast enough), and if so a stumble to lead when its time comes.
	 */
	void ArmStumble(const FVector& HitNs);
	/** Whether a hit while led is one to stumble from: within balance.clip_stumble_cone_deg of the led clip's way, the pelvis going along it at clip_stumble_min_mps or faster. */
	bool IsStumbleHit(const FVector& HitNs, double& OutFromWayDeg, double& OutAlongMps) const;
	/** The armed stumble's lead begun when its time comes: the clip of the body's lower foot, chained to its stop. */
	void UpdateStumble();
	struct FPendingStumble { double AtS = -1.0; FVector Way = FVector::ZeroVector; };
	FPendingStumble PendingStumble;
	/**
	 * R4's stumble within the lead (balance.clip_stumble_led): a hit to stumble from has left the lead on, and its contact takes the carry by
	 * the stumble's own figures; until the share is whole again or the lead ends.
	 */
	bool bLedStumble = false;
	/** While UpdateStumble lays the stumble (SetClipPose): the led way it is laid along, in place of the body's facing; zero otherwise. */
	FVector StumbleLayWay = FVector::ZeroVector;
	/** (Read only) how many stumbles were led. */
	int32 ClipStumbles = 0;
	/** How much of the carry a press or a hold from outside leaves, 0 to 1: down at once, back by the release's clock. */
	double CarryFree = 1.0;
	bool bCarryBroken = false;
	/** Why the carry could not be made, when it could not. */
	FString CarryBrokenReason;
	/** Decision 14: what the holds leave of each body's springs, 0 to 1, by the carry's body index; down at once, back by carry_release_s. */
	TArray<double> CarryBodyFree;
	/** L4 (getup.hit_frees_part): what a hit left of each carried body's pull, coming back over getup.hit_back_s; 1 untouched. */
	TArray<double> CarryHitFree;
	/** Decision 14: the clip's pace under a press and the holds, 0 to 1; down at once, back by carry_release_s. */
	double HoldPace = 1.0;
	/** Decision 20: what the hits left of the carry's share, 0 to 1; back by getup.hit_back_s. */
	double HitFree = 1.0;
	/** R7's question (getup.lift_cap_share): what is left of the carry while it holds the whole body in the air. */
	double LiftFree = 1.0;
	/** Decision 20's arithmetic: a hit of ImpulseNs takes ImpulseNs / carry_yield_ns of the share (HitFree), owed beyond it (decision 34). */
	void TakeCarryByHit(double ImpulseNs, const TCHAR* When, FName StruckBone = NAME_None);
	/** getup.strict_release: clears the marks of an attempt given up afraid or to cover a place, as the next attempt begins. */
	void ClearGiveUpMarks();
	/** An attempt (a roll's, a clip's, the table's) begins with nothing held back: the pace, what hits and lifts freed, each body's share, and the marks. */
	void BeginAttemptHolds();
	/** No hit felt since the state began, or the last one's flinch is over: the get-up's muscles may count as eased up. */
	bool IsHitOverInState() const;
	/** Read only: how long a hand held the body while it got up, and the hardest hold (GetUpView). */
	void MeasureGetUpHolds(double DeltaTime);
	/** getup.strict_release: the hit felt while the pull fades after an attempt, not yet judged (summed as a get-up's flinch is), N*s. */
	FVector FadeHitNs = FVector::ZeroVector;
	double FadeHitStartedS = -1.0;
	/** The body struck last while led and until when its distance from the carry's target is watched (GetUpView.HitOffCm). */
	FName HitWatchBone;
	double HitWatchUntilS = -1.0;
	/** The force of the press and the holds together, added as vectors, that slows the clip, N. */
	double HoldPaceForceN() const;
	/** Whether the last tick aimed the carry at a clip: a get-up that begins makes no velocity from the targets of the one before. */
	bool bCarryAimed = false;
	/** When the last hit judged for carry_yield_ns was felt: each hit is judged once. */
	double CarryYieldSeenS = -1.0;
	bool IsLed() const { return State == ESandboxBodyState::GetUp && !bCarryBroken; }
	FSandboxCarrySettings CarrySettings() const;
	/** Aims the carry at the clip (while getting up, led) and steps its share. After UpdateGetUp, before the controls are updated. */
	void UpdateCarry(double DeltaTime);
	/** Decision 17: counts the attempt now going as led or not, once, if it asked for the led get-up. Read only. */
	void CountLed(bool bLed);
	/** How far the muscles and the assist have come up since the get-up began, 0 to 1 (1 in any other state). */
	double GetUpEase() const;
	/** Whether the body as a whole moves and turns no faster than thresholds.rest_*. */
	bool IsAtRest() const;
	/** How much of a clip's pose the target has now, eased: 0 without one. */
	double ClipWeight() const { return ClipHold.Path.IsEmpty() ? 0.0 : FMath::SmoothStep(0.0, 1.0, ClipHold.Share); }
	/** The way the body goes down, chosen as it starts to fall: which of the fall's poses it takes (ApplyPose). */
	enum class EFallWay : uint8 { Back, Forward, Left, Right };
	EFallWay FallWay = EFallWay::Back;
	/** Chooses FallWay from where the pelvis leans and where the body moves. */
	void ChooseFallWay();
	/**
	 * A fall that does not happen: the body is not upright, touches nothing of the world and does not come down
	 * (thresholds.held_*). It is held up, by a hand or a hook, and hangs in its stance's pose instead of the pose of
	 * a fall, until it touches something or comes down again. bWorldTouched is set by contact events with anything
	 * that does not move under physics, since the last tick.
	 */
	void UpdateHeld(double DeltaTime);
	bool bHeldUp = false;
	bool bWorldTouched = false;
	double HeldWatchS = 0.0;
	double HeldLowestCm = 0.0;
	/**
	 * The end of a fall: the trunk or the head on the floor (a contact with the world of a body of the spine's or the
	 * neck's group, since the last tick), and when that first happened in this fall; below 0 before it has. The
	 * muscles let go thresholds.impact_let_go_s after it (UpdateState).
	 */
	bool bTrunkTouched = false;
	double TrunkTouchedS = -1.0;
	/** Flinch: the body that was hit and the hit's impulse, N*s. */
	FName FlinchBone;
	FVector FlinchImpulseNs = FVector::ZeroVector;
	/** When the last flinch began; below 0 before the first. */
	double FlinchStartedS = -1.0;

	/** Turns the tuning's joint angles into bone rotations for this mesh. */
	FSandboxPoseRig PoseRig;

	/**
	 * A constraint that restricts nothing, alive for one frame after the solver iteration counts change.
	 * See RefreshSolverIsland.
	 */
	TUniquePtr<FConstraintInstance> IslandRefresh;

	/**
	 * The surface of the body's bodies (surface.*): one physical material for the feet and one for the rest, made
	 * here and given to every body as its override. Held here because nothing else keeps them alive.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> SurfaceMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> FeetSurfaceMaterial;
	/** The surface values the bodies have now; nothing is touched while the tuning's are the same. */
	FSandboxSurfaceTuning AppliedSurface;
	bool bSurfaceApplied = false;
	void ApplySurface();

	/** Where the tuning comes from, and the revision of it the controls were last brought up to. */
	const FSandboxParamStore* Params = nullptr;
	uint32 ParamsRevision = 0;
	int32 TuningChangeCount = 0;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY()
	TObjectPtr<UPhysicsControlComponent> Control;

	FSandboxBodyTuning Tuning;

	ESandboxBodyState State = ESandboxBodyState::Standing;
	TArray<FSandboxStateChange> StateLog;
	/** Simulated time since Start: the sum of the tick intervals, never the clock. */
	double ElapsedS = 0.0;
	double StateEnteredS = 0.0;
	/** Flinch: the muscle group that was hit. */
	ESandboxMuscleGroup FlinchGroup = ESandboxMuscleGroup::Spine;
	/** Hits (impulse beyond the pressure) received since HitStartedS, added up: a blow delivered over several frames is one hit. */
	FVector HitImpulseNs = FVector::ZeroVector;
	double HitStartedS = 0.0;
	/** The same sum kept for the stream of events, which counts hits in every state; fear, the brace and the look at a blow read it too. */
	FVector EventHitNs = FVector::ZeroVector;
	/** When something was last felt, whether the hit of that contact has been told, and whether its force has stopped rising since. */
	double EventFeltS = 0.0;
	bool bEventHitTold = false;
	bool bEventRiseOver = false;
	TArray<FSandboxBodyEvent> Events;
	TArray<FSandboxBodyHold> Holds;
	void TellEvent(const FSandboxBodyEvent& Event);
	double ContactImpulseNs = 0.0;
	int32 ContactReports = 0;
	/**
	 * What the world that does not move (the floor, a wall) has pushed on each body with since the last tick,
	 * N*s, by the body's index in the mesh. This is what the body stands on, not a hit.
	 */
	TArray<FVector> SupportImpulseNs;
	/** Length of the physics step those impulses were delivered in; 0 before the first tick. */
	double SupportStepS = 0.0;
	/** Where the support was when a foot last stood, for the time no foot does. */
	double LastSupportHeightCm = 0.0;
	double GravityCmS2 = 980.0;
	FSandboxBalanceView Balance;
	/** Falling: how long every body has been below the rest speeds. */
	double RestS = 0.0;

	TArray<FMuscle> Muscles;
	/** AQ-4: the solver's iteration counts PushTuningToControls last set on every body (position, velocity, projection); -1 none. */
	int32 PushedIterations[3] = { -1, -1, -1 };
	/** AQ-4: how many controls PushTuningToControls handed new values in its last pass, and over the run: its passes, those that
	 *  handed nothing and the controls handed. */
	int32 LastPushedControls = 0;
	/** What PushTuningToControls last handed each muscle's and assist's control (Physics Control's types are the source's alone). */
	TSharedPtr<struct FSandboxPushedControls> PushedData;
	int32 PushPasses = 0;
	int32 PushPassesEmpty = 0;
	int64 PushedControls = 0;
	/** What the tick asks of a bone's name, worked out once at Start from the mesh's skeleton (AQ-2). */
	FSandboxBoneTable BoneTable;
	ESandboxMuscleGroup GroupOf(FName Bone) const { return BoneTable.GroupOf(Bone); }
	/** The mesh's animation instance as the sandbox's, cast again only when the mesh has another (AQ-2). */
	USandboxAnimInstance* AnimInstance() const;
	mutable TWeakObjectPtr<UAnimInstance> AnimSeen;
	mutable TWeakObjectPtr<USandboxAnimInstance> AnimCast;
	TArray<FAssist> Assists;
	/** The pelvis's assist, if the body has one. */
	const FAssist* FindPelvisAssist() const { return Assists.FindByPredicate([](const FAssist& Assist) { return Assist.Slot == EAssistSlot::Pelvis; }); }
	FAssist* FindPelvisAssist() { return Assists.FindByPredicate([](const FAssist& Assist) { return Assist.Slot == EAssistSlot::Pelvis; }); }
	int32 ReplantCount = 0;
	/**
	 * The balance strategies (ankle and hip), worked out every tick from the capture point's error and handed
	 * to the pose as turns (UpdatePoseTurns). The turns follow what is asked through a first-order lag
	 * (balance.response_s) and fade the same way once the body is no longer upright.
	 */
	void UpdateStrategies(double DeltaTime);
	/** Adds the strategies' turns to a set of pose turns, merged per bone. */
	void AddStrategyTurns(TArray<FSandboxPoseTurn>& Turns) const;
	/** Where the body's centre of mass stood at Start, in the support's frame: what the strategies bring the capture point back to. */
	FVector ComSupportLocation = FVector::ZeroVector;
	/** Height of the centre of mass above the feet's anchors at Start, cm: the radius of a lean about the ankles. */
	double ComHeightCm = 100.0;
	/** The strategies' current lean of the legs about the ankles (forward, sideways) and bend of the trunk at the hips, radians, after the lag. */
	FVector2D AnkleLeanRad = FVector2D::ZeroVector;
	FVector2D HipBendRad = FVector2D::ZeroVector;
	/** The righting of the pelvis (balance.upright_share): the turn the standing feet's hips give the pelvis, as a rotation vector in the world, radians, after the lag. */
	FVector UprightRad = FVector::ZeroVector;
	/** How much of UprightRad each leg gives (left, right), following whether its foot stands with the strategies' lag: no jump as a foot lands or lifts. */
	double UprightLeg[2] = { 0.0, 0.0 };
	/** The ankle strategy's slow part: the shift of the centre of pressure it has built up, cm (forward, sideways). */
	FVector2D AnkleIntegralCm = FVector2D::ZeroVector;
	/** The support's forward and sideways directions this tick (the character faces +y at Start). */
	FVector SupportForward = FVector(0.0, 1.0, 0.0);
	FVector SupportSide = FVector(1.0, 0.0, 0.0);
	/** Capture-point error the strategies worked on this tick, cm, world x and y. */
	FVector2D StrategyErrorCm = FVector2D::ZeroVector;
	/** Whether the strategies hold turns that the pose must carry. */
	bool bStrategyActive = false;
	/**
	 * How much of each balance pose of the arms the body carries (poses.balance_*): going over backward, forward, to
	 * its left and to its right, 0 to 1 each, after the lag (balance.arm_response_s). Worked out by UpdateStrategies
	 * from the same capture-point error as the ankles.
	 */
	enum { ArmBack, ArmForward, ArmLeft, ArmRight, ArmWayCount };
	double ArmShare[ArmWayCount] = { 0.0, 0.0, 0.0, 0.0 };
	/** Adds the arms' balance poses to a set of pose turns, merged per bone. */
	void AddArmTurns(TArray<FSandboxPoseTurn>& Turns) const;
	/** The legs the strategies turn: foot and thigh bones, left and right (mesh bone indices and names). */
	int32 FootBoneIndex[2] = { INDEX_NONE, INDEX_NONE };
	int32 ThighBoneIndex[2] = { INDEX_NONE, INDEX_NONE };
	FName FootBoneName[2];
	/** The toes of each foot, if the body has any: the body that hangs on the foot's. */
	FName ToeBoneName[2];
	/**
	 * The thing that carries the feet, over the floor: how fast it goes, cm/s, smoothed, from what pushed up on them (the floor is still). A body on a
	 * plate that slides is in motion with the plate, and a speed that is the plate's is no loss of balance: the capture point is worked out from the
	 * velocity relative to it, and the places the body stands at go with it (CarrySupport).
	 */
	FVector2D SupportVelocityCmS = FVector2D::ZeroVector;
	FVector2D SupportVelocitySum = FVector2D::ZeroVector;
	double SupportVelocityWeight = 0.0;
	void CarrySupport(double DeltaTime);
	FName ThighBoneName[2];
	FName CalfBoneName[2];

public:
	/** The strategies' state for result files and overlays: ankle lean and hip bend (forward, sideways), degrees, and the slow part, cm. */
	FVector2D GetAnkleLeanDeg() const { return FVector2D(FMath::RadiansToDegrees(AnkleLeanRad.X), FMath::RadiansToDegrees(AnkleLeanRad.Y)); }
	FVector2D GetHipBendDeg() const { return FVector2D(FMath::RadiansToDegrees(HipBendRad.X), FMath::RadiansToDegrees(HipBendRad.Y)); }
	FVector2D GetAnkleIntegralCm() const { return AnkleIntegralCm; }
	/** The steady force the body feels (a held push), N, and how far it leans into it, cm (world x, y). */
	const FVector& GetPressureN() const { return SustainedN; }
	FVector2D GetLeanCm() const { return LeanCm; }

private:
	/** Feet the pose has been asked to place (SetFootTarget), by mesh bone index, with their points. */
	TMap<int32, FVector> PlacedFeet;
	/** Lets every placed foot go back to the pose, eased out. */
	void ReleaseFootTargets();

	/**
	 * The frames a leg's placement can be solved in (see FSandboxLimbTarget::Frame):
	 *   Actual   the component as it is: the foot goes to its point whatever the pelvis does (a swinging leg).
	 *   Here     the pelvis upright and at its anchor's height, where it is over the floor: the leg holds the
	 *            body up and level and lets it go where it goes.
	 *   Stance   the same, but only balance.stance_follow of the way from the anchor to where the pelvis is: the
	 *            leg that carries the body while the other swings, holding it back that much.
	 *   Anchor   the pelvis where the assist anchors it: the posture of a body standing on its planted feet,
	 *            which the muscles then pull the body toward.
	 * Upright frames are lowered for the given leg (Side) as far as it needs to reach its planted foot.
	 */
	enum class EFrame : uint8 { Actual, Here, Stance, Anchor };
	FTransform FrameTransform(EFrame Frame, int32 Side, bool bLowered = true) const;
	/** How far an upright frame's pelvis has to come down for a leg to reach Foot with balance.leg_extension_max of its length, cm. */
	double LoweringFor(const FTransform& Frame, int32 Leg, const FVector& Foot) const;
	/**
	 * How long an anchor takes to glide from one point to another over the floor: balance.anchor_follow_s, or
	 * longer, so that a body pulled along keeps its capture point (v / omega ahead of it) within
	 * balance.anchor_room_share of the way from the glide's end to the edge of the support, along the glide. bLoadedSoles: the
	 * support is the soles that carry weight (decision 201, the glide that ends a get-up).
	 */
	double GlideSeconds(const FVector& From, const FVector& To, bool bLoadedSoles = false) const;
	/** How far the upright frames are lowered now, cm, following what the planted (and the swinging) legs need. */
	double LowerCm = 0.0;
	void UpdateLowering(double DeltaTime);

	/** What the pose does with one foot of the controller's own (feet placed from outside are in PlacedFeet). */
	enum class EPlacement : uint8 { None, Swing, Planted };
	struct FFootPlacement
	{
		EPlacement Mode = EPlacement::None;
		/** Where the foot's bone is to be, world space. */
		FVector Point = FVector::ZeroVector;
		/** The frame the placement goes over to, the one it comes from, and how far that change has come. */
		EFrame Frame = EFrame::Anchor;
		EFrame FromFrame = EFrame::Anchor;
		double FrameElapsedS = 0.0;
		double FrameBlendS = 0.0;
		/** The frame the leg was last solved in (world), and whether a change of frame starts from it rather than from FromFrame. */
		FTransform LastFrame = FTransform::Identity;
		bool bHasLastFrame = false;
		/** The point the leg was last solved for, and how much of its ankle's range it was held to. */
		FVector LastPoint = FVector::ZeroVector;
		double LastEndLimitWeight = 0.0;
		/** The orientation the foot was last held to (a swing's level), if any. */
		FQuat LastEndFrame = FQuat::Identity;
		bool bHasLastEndFrame = false;
		bool bFromLastFrame = false;
		FTransform FromTransform = FTransform::Identity;
		/**
		 * A foot that has just landed: its point starts this far above Point (where the bone was as the sole
		 * touched) and comes down to it over SettleS, so that a foot that touched with its toe or edge is let down
		 * onto its sole rather than driven into the floor. cm, s.
		 */
		double SettleCm = 0.0;
		double SettleElapsedS = 0.0;
		double SettleS = 0.0;
		/** What is left of the settling, 1 at the landing to 0, eased. */
		double SettleLeft() const
		{
			return SettleS > 0.0 && SettleElapsedS < SettleS ? 1.0 - FMath::SmoothStep(0.0, 1.0, SettleElapsedS / SettleS) : 0.0;
		}
		/**
		 * A point moved to where its foot has got to (GlidePoint): it goes over from the old one over GlideS, so that
		 * the leg's target does not jump. cm, s.
		 */
		FVector GlideFrom = FVector::ZeroVector;
		double GlideElapsedS = 0.0;
		double GlideS = 0.0;
		/** Point, or where the glide to it has got to. */
		FVector GlidedPoint() const
		{
			return GlideS > 0.0 && GlideElapsedS < GlideS ? FMath::Lerp(GlideFrom, Point, FMath::SmoothStep(0.0, 1.0, GlideElapsedS / GlideS)) : Point;
		}
		/** The point the leg is solved for now: Point (or on its way there), raised by what is left of the settling. */
		FVector SettledPoint() const
		{
			return GlidedPoint() + FVector(0.0, 0.0, SettleCm * SettleLeft());
		}
	};
	FFootPlacement Placement[2];
	/** Each leg's hip (the thigh bone) in the reference pose, component space, and its length from hip to ankle, cm. */
	FVector HipReferenceCs[2] = { FVector::ZeroVector, FVector::ZeroVector };
	double LegLengthCm[2] = { 0.0, 0.0 };
	/**
	 * Puts a foot under the controller's placement (or changes its frame), easing in what changes over BlendS.
	 * From names the frame the change starts from when it is not the one the foot is in now; bFromLast starts it
	 * from the frame the leg was last solved in, held where it was (for a change that moves the frames themselves,
	 * as the anchors' jump to the body when it stands again).
	 */
	void PlaceFoot(int32 Side, EPlacement Mode, const FVector& Point, EFrame Frame, double BlendS, const EFrame* From = nullptr, bool bFromLast = false);
	/**
	 * Where the assist plants a foot that stands where it is now: over the floor where its bone is, turned only
	 * about the vertical, flat, at the height its bone had over the floor at Start. A foot on its toe or edge is
	 * not to be held so (the pelvis's anchor and the next step's height are taken from the feet's anchors).
	 */
	FTransform FlatFootTransform(const FAssist& Assist) const;
	/** Anchors a foot's assist (or both, INDEX_NONE) where the foot stands now, flat on the floor (FlatFootTransform). */
	void AnchorFeet(int32 Side);
	/** The capture point moved by the push held on the body (SustainedMomentNCm over the weight): where a step is aimed and judged. */
	FVector2D CaptureWithHeldPush(const FSandboxBalanceView& View) const;
	/**
	 * The point a leg holds a foot at that stands where it is: over the floor where its bone is, at the height its
	 * bone has standing flat on the floor. (Taken from the bone as it was, with the heels up after a push forward the
	 * stance leg held its foot 1.5 cm above the floor for most of a second.)
	 */
	FVector FlatFootPoint(int32 Side) const;
	/** Height of each foot's bone over the lowest point of its sole at Start, standing flat, cm. */
	double FootStandHeightCm[2] = { 0.0, 0.0 };
	/**
	 * The weight torques (FSandboxWeightTorques): what the world pushes each body with is collected from the solver's own
	 * contacts after every substep, and each tick every muscle whose group has a share is asked for its torque on top of
	 * its spring. A muscle's drive acts between two bodies of the character: nothing is added to the body as a whole.
	 */
	void UpdateWeight(double DeltaTime);
	/**
	 * The tone each group has now (stiffness and damping factors), what it goes to, and a level asked for from outside
	 * until a time (RequestTone). It follows with tone.rise_s up and tone.fall_s down: no strength jumps.
	 */
	double ToneStiffness[5] = { 1.0, 1.0, 1.0, 1.0, 1.0 };
	double ToneDamping[5] = { 1.0, 1.0, 1.0, 1.0, 1.0 };
	int32 AskedTone = -1;
	double AskedToneUntilS = 0.0;
	/** A brace after a hit (tone.brace_*): from when to when. */
	double BraceFromS = -1.0;
	double BraceUntilS = -1.0;
	bool bToneMoving = false;
	/**
	 * R4, the arms and the neck (tone.relaxed_joints.*): how far each group's joints are a person's relaxed ones now, 0 to 1,
	 * following the tone's times; stays 0 while every factor is 1.
	 */
	double RelaxShare[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
	/** Follows the level asked for, and hands the controls the strengths while they change. */
	void UpdateTone(double DeltaTime);

	/** The fall with an aim (fall.*): the way the body goes down, followed every tick, and the hands sent to the floor along it. */
	void UpdateFallAim(double DeltaTime);
	void StopFallAim();
	/**
	 * N4, the order of reactions (reactions.reflex_delay_s): until when the body moves by mechanics alone after a hit, and
	 * when a doubling over may begin. The flinch's state begins at the hit (the assist lets go of the body, as it does in a
	 * flinch), its pose and weakening at FlinchStartedS, the end of the delay.
	 */
	double MechanicsUntilS = -1.0;
	double DoubledFromS = -1.0;
	bool InMechanics() const { return MechanicsUntilS >= 0.0 && ElapsedS < MechanicsUntilS - KINDA_SMALL_NUMBER; }
	/** N5: what the body was told moves near it, what it makes of each thing, and its count. */
	struct FSeenTrack
	{
		FName Name;
		double InViewS = 0.0;
		bool bNoticed = false;
		bool bThreat = false;
		/** C12 (perception.anticipate_near): a threat that has so far been a hand only near the face, not coming at it. */
		bool bNearOnly = false;
		/** The time to the contact it reckoned last, for choosing which threat to look at. */
		double TimeToContactS = 0.0;
	};
	TArray<FSandboxSeen> Seen;
	TArray<FSeenTrack> SeenTracks;
	bool bPerceptionAllowed = false;
	FSandboxPerceptionView PerceptionView;
	/** R10: what the behaviours keep for result files, and the step that measures the viewer every tick (read only). */
	FSandboxBehaviourView BehaviourView;
	FSandboxChance Chance;
	/**
	 * R10, step 3: the arbiter of limbs. Every tick, before the held arm is answered, each user's ask is made from its own state (the
	 * catch, the fall's reach, the steps' feet, the cover and the lowering, the guard, the held arm, a command, staying down, a scenario's
	 * targets); a user asks the arbiter whether it holds its limb where two meet (today: the held arm, the lowering, the struggle and the
	 * offered hand; decision 63's rule), and the rest is a record.
	 */
	FSandboxLimbClaims LimbClaims;
	void UpdateLimbClaims(double DeltaTime);
	double ViewerSeriesNextS = 0.0;
	void MeasureViewer();
	/**
	 * R10, step 4 (behaviour.fear): fear as it was at its last rise and when that was (it falls to 0 over fear_fade_s from then); the
	 * largest hit of the contact under way already counted, so that a contact is counted once by its whole hit.
	 */
	double FearAtLast = 0.0;
	double FearLastS = -1.0;
	double FearContactNs = 0.0;
	double FearSeriesNextS = 0.0;
	void AddFear(double Amount, bool bHit);
	void UpdateFear();
	/**
	 * R10, step 5 (behaviour.stay_down): whether a viewer is near (with near_margin_cm going out), whether the body wants to stay down,
	 * when that last stopped, since when a get-up under way has had it, and the protective pose's share and whether it is asked for.
	 */
	bool bViewerNear = false;
	bool bStayDownWanted = false;
	double StayDownReleasedS = -1.0;
	double StayDownNearSinceS = -1.0;
	double ProtectShare = 0.0;
	bool bProtectPose = false;
	/** The last attempt was given up because the body was afraid: its fall and its lying are protected. Reset when it stands. */
	bool bAfraidGivenUp = false;
	/**
	 * The last attempt was turned back for a hand offered (ESandboxGiveUp::Offered): the world's pull is let go over lower_release_s and a
	 * hit in its fall is covered, as for the afraid body's (the independent reading of decision 94), but no protective pose is taken: the
	 * arm is to reach. Reset with bAfraidGivenUp.
	 */
	bool bOfferedGivenUp = false;
	/**
	 * R10, step 6 (behaviour.protect): the place covered after a hit on it, its struck bone, until when (below 0: never); the attempt given
	 * up for it; the head's contact counted; the trunk's, the groin's and the legs' sums of one contact, when each was last felt, and
	 * whether each contact has been counted; the place whose pose the body holds now.
	 */
	enum class ECoverPlace : uint8 { Head, Trunk, Groin, Leg };
	ECoverPlace CoverPlace = ECoverPlace::Head;
	FName CoverBone;
	double ProtectUntilS = -1.0;
	bool bProtectGivenUp = false;
	/**
	 * fall.crouch: the last attempt given up was given up to cover a struck place (set by every give-up, GiveUpGetUp, and cleared with the
	 * marks as the body gets up or stands). bProtectGivenUp alone can outlive its attempt: one begun and given up in the same tick for
	 * another reason keeps it at getup.strict_release 0 (the independent reading of the fourth window). Read only by the fall's run.
	 */
	bool bGaveUpToCover = false;
	bool bHeadCoverCounted = false;
	double PlaceHitNs[3] = { 0.0, 0.0, 0.0 };
	double PlaceFeltS[3] = { -1.0e9, -1.0e9, -1.0e9 };
	bool bPlaceCounted[3] = { false, false, false };
	ECoverPlace ProtectPosePlace = ECoverPlace::Head;
	/** behaviour.protect_held_leg: a leg's cover waiting for protect_leg_wait_s (its hit's time, sum and bone), until when. */
	bool bLegCoverPending = false;
	double LegCoverDueS = 0.0;
	double LegCoverHitS = 0.0;
	double LegCoverHitNs = 0.0;
	FName LegCoverBone;
	/** The holds on a leg's bones as the leg was struck, and as its cover began: only a hold taken since (another hand or bone) answers. */
	TArray<FSandboxBodyHold> LegHoldsAtHit;
	TArray<FSandboxBodyHold> LegHoldsAtCover;
	/** The holds on a leg's bones (thigh, calf, foot) now. */
	TArray<FSandboxBodyHold> LegHoldsNow() const;
	/** Whether a hold on a leg's bones now was not among Before (by its hand and its bone). */
	bool HasNewLegHold(const TArray<FSandboxBodyHold>& Before) const;
	/** behaviour.protect_held_leg: a leg's cover waits, begins or is let go by whether a hand takes hold of a leg. */
	void UpdateHeldLegCover();
	/** R10, step 8 in part: the get_up command in force, and its record in BehaviourView.Commands (INDEX_NONE: none). */
	bool bGetUpCommanded = false;
	int32 CommandRecord = INDEX_NONE;
	/** When the command in force was last interrupted (one blow interrupts once). */
	double CommandInterruptedS = -1.0e9;
	void EndCommand(const FString& Answer);
	/** A get_up in force interrupted (a cover after a hit, an attempt given up): ended after behaviour.command_tries times. */
	void InterruptCommand(const TCHAR* What);
	/**
	 * Step 8's rest (behaviour.give_hand): the hand offered under way: whether there is one, whether a hand has taken it and when, the arm
	 * (-1 before one is chosen) and whether it is placed, until when it is offered, its record in BehaviourView.Offers and its command's in
	 * BehaviourView.Commands; and each arm's share of the offering muscles.
	 */
	struct FOfferRun
	{
		bool bActive = false;
		bool bTaken = false;
		bool bPlaced = false;
		/** Taken, the get-up it began has begun (the offer is over when that get-up is). */
		bool bGetUpBegun = false;
		/** Its arm's pole has been chosen (a later placement keeps it). */
		bool bPoleSet = false;
		int32 Side = -1;
		/** The player's hand it reaches for, once chosen (another open hand that passes nearer is not followed). */
		FName Hand;
		double UntilS = -1.0;
		double TakenS = -1.0;
		int32 Record = INDEX_NONE;
		int32 CommandIndex = INDEX_NONE;
		/**
		 * Told while a struck place was covered: until when that cover ran (the offer waits it out; a later hit, which covers anew, ends
		 * it). Told while the body got up or fell: it waits until the body lies (a get-up turned back for it, TurnBackGetUp).
		 */
		double WaitCoverUntilS = -1.0;
		bool bWaitLying = false;
		/** Told while it got up: when the get-up is turned back, a spoken word's reaction after the command (C39); below 0 none due. */
		double TurnBackAtS = -1.0;
	};
	FOfferRun Offer;
	double OfferShare[2] = { 0.0, 0.0 };
	/** An offering arm let go: where its hand was, in the chest's frame, which the fading target follows until its weight has gone. */
	bool bOfferReleasing[2] = { false, false };
	FVector OfferReleaseInChest[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** The elbow's pole the offering arm was placed with, kept for its release (as R3's catch keeps its own); its last target, world. */
	FVector OfferPole[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector OfferTarget[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/**
	 * The offering arm placed at a point (weight 1) or let go from where its hand is (weight 0), as R3's catch places an arm: the elbow's
	 * pole across the line from the shoulder to the point, its anatomical hinge, blended by the joints' turns (a reach's pole lay along
	 * that line for a lying body's arm and its upper arm's target turned over by 172 degrees in a frame, offer_phase_hold).
	 */
	void PlaceOfferArm(int32 Side, const FVector& Point, double Weight);
	void ReleaseOfferArm(int32 Side);
	/** The elbow's pole for an arm placed at a point, as R3's catch chooses it (the mesh's space): across the line from the shoulder. */
	FVector ArmPoleAcross(int32 Side, const FVector& Point) const;
	/**
	 * Step 7 (behaviour.struggle): the drag under way and the struggle in it: whether there is one, whether the body struggles, its record
	 * in BehaviourView.Struggles, when the next attempt begins, until when this one lasts, its vigour, how long nothing has held it.
	 * The four limbs a struggle pulls in (left and right arm, left and right leg): placed, their pole and last target, let go and carried
	 * with the chest or the pelvis until their weight has gone, and each one's share of the struggle's muscles.
	 */
	struct FStruggleRun
	{
		bool bActive = false;
		bool bStruggles = false;
		bool bAttempting = false;
		int32 Record = INDEX_NONE;
		double NextAttemptS = -1.0;
		double AttemptUntilS = -1.0;
		double Vigour = 0.0;
		double NoHoldS = 0.0;
		/** The way the hands pull it over the floor, a unit vector (zero until they pull with struggle_from_n). */
		FVector DragWay = FVector::ZeroVector;
	};
	FStruggleRun StruggleRun;
	/** How long, without a break, two hands or more have pulled the lying body with struggle_from_n or more in all (a drag begins after perception.react_s of it). */
	double StrugglePulledS = 0.0;
	bool bStrugglePlaced[4] = { false, false, false, false };
	bool bStruggleReleasing[4] = { false, false, false, false };
	FVector StrugglePole[4] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	FVector StruggleTarget[4] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	FVector StruggleReleaseInFrame[4] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	double StruggleShare[4] = { 0.0, 0.0, 0.0, 0.0 };
	void UpdateStruggle(double DeltaTime);
	void PlaceStruggleLimb(int32 Limb, const FVector& Point, double Weight, bool bNewPole);
	void UpdateOffer(double DeltaTime);
	/** Ends the hand offered, how (taken, not taken, stopped, interrupted), and lets its arm go over offer_blend_s. */
	void EndOffer(const FString& How);
	/** UnjudgedNs: what of the hit no flinch of the get-up has judged yet (getup.strict_release takes the pull by it when this gives an attempt up). */
	void StartCover(ECoverPlace Place, double HitNs, FName Bone, double UnjudgedNs = 0.0);
	void MeasureCover();
	/** Whether a hit with this impulse comes at the trunk from its front (the belly's rule, IsIntoBelly, without its band). */
	bool IsFromFront(const FVector& HitNs) const;
	/** The trunk's forward, a unit vector (zero when its bodies are missing). */
	FVector TrunkForward() const;
	/** Blend for the next ApplyPose instead of the state's, below 0 none (the protective pose comes and goes over its own). */
	double PoseBlendOverrideS = -1.0;
	/** Seconds after a lowering's end during which the pelvis's and the head's fall is still counted to it. */
	double LoweringWatchUntilS = -1.0;
	bool IsAfraid() const;
	void UpdateStayDown(double DeltaTime);
	/** Where the head body faces, in its own frame (the mesh faces +y in the reference pose). */
	FVector HeadForwardLocal = FVector::YAxisVector;
	/** Gaze (N5): the neck's and the chest's reference rotations in the component, the neck's bone, what it looks at and since when, and the turn now. */
	FQuat NeckRefRotation = FQuat::Identity;
	FQuat ChestRefRotation = FQuat::Identity;
	/** Audit 10 (life.neck_reflex): how far the head is turned from where the target pose has it, both seen from the chest, degrees. */
	double HeadOffTargetDeg() const;
	int32 NeckMeshIndex = INDEX_NONE;
	FName GazeOn;
	double GazeOnSinceS = 0.0;
	double GazeYawDeg = 0.0;
	double GazePitchDeg = 0.0;
	double GazeYawRateDps = 0.0;
	double GazePitchRateDps = 0.0;
	/** The point the neck was last turned toward and when (below 0: never): kept for GetLookPoint, read by nothing of the body. */
	FVector GazePointCm = FVector::ZeroVector;
	double GazePointAtS = -1.0;
	/** Moves the gaze's turn toward a goal at its limited speed and acceleration. */
	void StepGaze(double DeltaTime, double GoalYawDeg, double GoalPitchDeg);
	void UpdateGaze(double DeltaTime, const FVector& Facing);
	/** Anticipation (N5 step 4): when it is due, from when to when it holds, how much of its pose is on, and the hit that followed. */
	double AnticipateDueS = -1.0;
	double AnticipateFromS = -1.0;
	double AnticipateUntilS = -1.0;
	/** Until when its pose holds; and the flinch's own pose weight this tick, which the anticipation's is not laid on top of. */
	double AnticipatePoseUntilS = -1.0;
	double FlinchPoseWeightNow = 0.0;
	double AnticipateWeight = 0.0;
	double LastHitS = -1.0;
	/** Audit 10 (life.neck_reflex): when a hit was last felt on the head or the neck itself; -1 before the first. */
	double LastHeadHitS = -1.0;
	/** Audit 10 (life.rise_hit): when a rising body last felt a hit that makes it stop and look; -1: none that still holds the clip. */
	double RiseHitS = -1.0;
	/** Whether a look toward a blow may be made now: upright, or (life.rise_hit) getting up. */
	bool CanLookAtBlow() const;
	bool bAnticipationJudged = true;
	void UpdateAnticipation(double DeltaTime);
	/** The guarding arm (N5 step 5): which hand (-1 none), until when, toward what, and where its point was last. */
	int32 GuardSide = -1;
	int32 GuardWantedSide = -1;
	FName GuardWantedOn;
	FName GuardOn;
	double GuardUntilS = -1.0;
	FVector GuardPointCm = FVector::ZeroVector;
	/** Whether the guard's hand has been placed yet; and the hand a fall's reach leaves to the guard's release for that whole fall. */
	bool bGuardPlaced = false;
	/** L7 (perception.guard_both): the second guarding arm, -1 none, whether it has been placed, its last point, the threat's way. */
	int32 GuardSecond = -1;
	bool bGuardSecondPlaced = false;
	FVector GuardSecondPointCm = FVector::ZeroVector;
	FVector GuardTowardCm = FVector::ZeroVector;
	/** The second arm was let go to a hand that took hold of it: not raised again in this guard. */
	bool bGuardSecondBlocked = false;
	int32 FallSkipSide = -1;
	void UpdateGuard();
	void StopGuard();
	/**
	 * Decision 203 (perception.guard_graded): both arms by the nearest fist's gap to the face, ready before the chest and then before the
	 * face; every tick while it is on or an arm is still raised. Whether an arm is free for it (nothing else holds or places it).
	 */
	void UpdateGradedGuard(double DeltaTime);
	bool IsGradedArmFree(int32 Side) const;
	/** The nearest noticed fist's gap to the face this tick (-1: none), each arm's ready and face levels (0 to 1, eased), placed or not, its point. */
	double GradedFistGapCm = -1.0;
	double GradedReady[2] = { 0.0, 0.0 };
	double GradedFace[2] = { 0.0, 0.0 };
	bool bGradedPlaced[2] = { false, false };
	FVector GradedPointCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** Where each hand hung as the guard took its arm, in the pelvis's frame; an arm being let go by it. */
	FVector GradedRestLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bGradedReleasing[2] = { false, false };
	/**
	 * R5, C37 (behaviour.face_hold): a hand held to the face after a moderate blow to it: when it is due (-1 none), the way the blow came
	 * from (level and unit in the world as it landed; zero for none), its size, which hand (-1 none), until when, whether placed and where its
	 * point was last (the counts are BehaviourView's).
	 */
	double FaceHoldDueS = -1.0;
	FVector FaceHoldFrom = FVector::ZeroVector;
	double FaceHoldNs = 0.0;
	int32 FaceHoldSide = -1;
	double FaceHoldUntilS = -1.0;
	bool bFaceHoldPlaced = false;
	FVector FaceHoldPointCm = FVector::ZeroVector;
	void UpdateFaceHold(double DeltaTime);
	/**
	 * L3 (behaviour.palm_hold; decision 98): a palm laid on a place of the body's own surface, one for each hand. The place and the way
	 * out of the surface there are kept on the struck body; every tick UpdatePalm works the wrist's target out from them, moves it by
	 * what the palm still misses (ServoLocal, in the struck body's frame) and turns the hand to lie on the surface
	 * (USandboxAnimInstance::SetLimbEndAim). bBehind: the elbow up and out (the back of the head) instead of down and back.
	 */
	struct FPalmHold
	{
		bool bOn = false;
		bool bPlaced = false;
		bool bBehind = false;
		/** Decision 139: a palm on the back of a covered head, its elbow forward and in before the face (behaviour.palm_head_elbow_*). */
		bool bHeadCover = false;
		/** Whether the place is above the shoulder (taken as the hand is placed): the elbow then hangs before the chest, not by the side. */
		bool bHigh = false;
		/** Audit 10 (life.hurt_palm_tilt_deg): the hand is aimed this far into the surface, fingers first, degrees. 0: flat on it. */
		double TiltDeg = 0.0;
		/** Decision 372: where the elbow goes for this hold, for the left arm in the mesh's frame (out, forward, up); zero: the palm's own way. */
		FVector PoleOwn = FVector::ZeroVector;
		FName Bone;
		FVector PointLocal = FVector::ZeroVector;
		FVector OutLocal = FVector::ZeroVector;
		FVector ServoLocal = FVector::ZeroVector;
		FVector WristCm = FVector::ZeroVector;
		FVector AlongWorld = FVector::ZeroVector;
		FVector PalmWorld = FVector::ZeroVector;
		/** Since when the placement has had its whole weight (-1: not yet): the servo waits palm_servo_after_s from then. */
		double FullS = -1.0;
		/** What the hand's body pressed on the struck body with: this frame's contacts (N*s, summed by OnBodyHit) and the force smoothed over a tenth of a second (N). */
		double FrameNs = 0.0;
		double PressN = 0.0;
		/** The same frame's contacts with the other hand of a hold of two palms on one place: a touch for the servo, not a press on the body. */
		double FrameHandNs = 0.0;
		/** The palm's gap to the struck surface in the last tick (-1: not measured). cm. */
		double GapCm = -1.0;
		/**
		 * Being let go: the hand's turn is taken out first, over 0.15 s with the palm still where it lay (AimShare from 1 to 0), and only
		 * then is the arm let go to its pose. Let go with its turn, the wrist's target went from one end of its range to the other in a
		 * frame as the forearm swung back (140 to 154 degrees after a kick at the thigh of a body that lay).
		 */
		bool bLetting = false;
		double AimShare = 1.0;
		/** behaviour.palm_lower_lying: the hand on its way down onto the trunk before it is let go (-1: not), s into it, and where it began, in the chest's frame. */
		double LowerS = -1.0;
		FVector LowerFromCm = FVector::ZeroVector;
		/** How much of behaviour.palm_approach_cm is still out of the surface (1 while the hand comes to the point out there, 0 once it is in); and when the approach began to go in (-1: not yet). */
		double ApproachShare = 1.0;
		double ApproachInFromS = -1.0;
	};
	void UpdatePalmLetting(double DeltaTime);
	/**
	 * How much stronger the muscles of an arm that lays its palm are (behaviour.palm_arm_strength at the hold's whole weight, 1 with
	 * none: exact), for the muscle whose child bone this is; and whether any arm is so, for the tick's push to the muscles.
	 */
	double PalmArmScale(FName ChildBone) const;
	/** The hold's share in that arm's muscle, 0 to 1 (0 for every other muscle), as PalmArmScale takes it. */
	double PalmArmShare(FName ChildBone) const;
	bool IsPalmArmStrong() const;
	bool bPalmArmWasStrong = false;
	FPalmHold PalmRun[2];
	/** How far the palm's surface is from the hand's own line, measured once on the hand's shape (-1: not yet). cm. */
	double HandThickCm[2] = { -1.0, -1.0 };
	/** The wrist's range, read once a hand; and a released palm's two ways in the chest's frame, turned with it while its weight goes. */
	FSandboxJointLimits PalmWristLimits[2];
	bool bPalmAimCarried[2] = { false, false };
	/** Decision 387 (getup.turn_palm): the hands a turn onto the front has laid on the floor as supports, and where their wrists are held. */
	bool bTurnPalm[2] = { false, false };
	FVector TurnPalmCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** When the clip that follows the turn lets those hands go (getup.turn_palm_hold_s after it began). */
	double TurnPalmReleaseAtS = 0.0;
	FVector PalmAimAlongChest[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector PalmAimPalmChest[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** What a face hold by the palm took at the hit: which hand (-1 none), the place on the head and the way out of it, in the head's frame, and whether from behind. */
	int32 FaceHoldPalmSide = -1;
	bool bFaceHoldBehind = false;
	FVector FaceHoldPointLocal = FVector::ZeroVector;
	FVector FaceHoldOutLocal = FVector::ZeroVector;
	/** The point of a body's surface that faces FromWay near a point (read only), and the way out of the surface there. */
	bool FindSurface(const FBodyInstance& Body, const FVector& NearCm, const FVector& FromWay, FVector& OutPointCm, FVector& OutWay) const;
	void StartPalm(int32 Side, FName Bone, const FVector& PointLocal, const FVector& OutLocal, bool bBehind, bool bHeadCover = false);
	/** Places or moves a palm that was started; false when it cannot be (the hold is then let go by its user). */
	bool UpdatePalm(int32 Side, double DeltaTime);
	void ReleasePalm(int32 Side);
	/** Whether a hand from outside holds this arm (its hand, forearm or upper arm). */
	bool IsArmHeld(int32 Side) const;
	/**
	 * L3, C44 (behaviour.knockdown_face): the face held by both palms on the floor after a knockdown by the head: waiting for the body
	 * to lie (since when), holding (until when), and the head's own ways (its face's, its left's and its top's, in the head's bone
	 * space, worked out once from the reference pose).
	 */
	bool bKnockFacePending = false;
	double KnockFaceS = -1.0;
	/**
	 * FR-62 (decision 141): the hold was armed by the head meeting the world in a fall, not by a blow; the way the world pushed on the
	 * head then, in the head's own frame; and a fall's hold spent (laid or given up) until the body stands again, so that a bounce of the
	 * head does not arm it anew.
	 */
	bool bKnockByFall = false;
	FVector KnockPushLocal = FVector::ZeroVector;
	bool bFallHurtSpent = false;
	/** L3, FR-62 (behaviour.fall_hurt): whether the world pushed on the head in the last tick, and the head's velocity then (cm/s). */
	bool bHeadOnWorld = false;
	FVector HeadVelocityWasCmS = FVector::ZeroVector;
	/** The face's hold on the floor that runs: when it began, the nearest a palm has come to the face in it (cm) and when it last came nearer. */
	double KnockFaceBeganS = -1.0;
	double KnockNearestCm = -1.0;
	double KnockNearerS = -1.0;
	/** When the world last pushed on each arm's hand or forearm with behaviour.palm_carry_n or more (ArmCarries); kept only while a hold on the floor may ask. */
	double ArmCarriedS[2] = { -1.0e9, -1.0e9 };
	bool bKnockFaceOn = false;
	bool bKnockPalm[2] = { false, false };
	double KnockFaceUntilS = -1.0;
	bool bHeadWaysSet = false;
	FVector HeadFaceLocal = FVector::ZeroVector;
	FVector HeadLeftLocal = FVector::ZeroVector;
	FVector HeadTopLocal = FVector::ZeroVector;
	void UpdateKnockdownFace(double DeltaTime);
	/**
	 * L3, C43 (behaviour.cover_palms): the palms on the struck place over a cover's pose on the floor: wanted since a cover began
	 * (the place on the struck body and the way out of it, in its frame), on, and which hands it laid.
	 */
	bool bCoverPalmsWanted = false;
	bool bCoverPalmsOn = false;
	bool bCoverPalm[2] = { false, false };
	FName CoverPalmBone;
	FVector CoverPalmPointLocal = FVector::ZeroVector;
	FVector CoverPalmOutLocal = FVector::ZeroVector;
	void UpdateCoverPalms(double DeltaTime);
	/** The trunk's own up and front, from its shoulders and its pelvis (for a body that lies); false if they cannot be told. */
	bool TrunkOwnWays(FVector& OutUp, FVector& OutFront) const;
	/** The trunk's outermost surface near a point, seen from a way: which of its three bodies has it, the point and the way out. */
	bool FindTrunkSurface(const FVector& NearCm, const FVector& FromWay, FName& OutBone, FVector& OutPointCm, FVector& OutWay) const;
	/**
	 * Whether an arm carries the body: the world has pushed on its hand or its forearm with behaviour.palm_carry_n or more within
	 * the last palm_carry_hold_s, or the body lies on its side with this arm under it. Such a hand is not taken for a hold on the
	 * floor; one that only lies there is.
	 */
	bool ArmCarries(int32 Side) const;
	/**
	 * A hold's hand being let go (the face's or the belly's), carried with the chest until its weight has gone, as R3's released catch
	 * is, unless another placement takes the hand: whether, where in the chest's frame, and the weight last seen.
	 */
	bool bHoldReleasing[2] = { false, false };
	FVector HoldReleaseLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** behaviour.palm_in_chest: whether the palm's arm was last solved in the chest's frame, and so whether its release is too. */
	bool bPalmFramed[2] = { false, false };
	bool bHoldReleaseFramed[2] = { false, false };
	double HoldReleaseWeight[2] = { 0.0, 0.0 };
	void ReleaseHoldHand(int32 Side, const FVector& PointCm, double BlendS);
	void FramePalm(int32 Side, int32 End, const FVector& WristCm);
	void CarryHoldReleases();
	/** Whether a hand is free for a new placement: no weight now and none asked for, and not a hold's hand being let go. */
	bool IsHandFree(int32 Side) const;
	/**
	 * R5 (behaviour.look_at_blow): the head turned toward who struck: from when and until when (-1 none), the point the blow came from
	 * (the world, at the head's height), and whether it looks at the player's head this time.
	 */
	double LookBlowDueS = -1.0;
	double LookBlowUntilS = -1.0;
	FVector LookBlowPointCm = FVector::ZeroVector;
	bool bLookBlowAtViewer = false;
	/** A later hit's look while one is under way: its point, whether at the player's head, when it is due (-1 none); and whether the look has turned the head yet (it counts then). */
	FVector LookBlowNextCm = FVector::ZeroVector;
	bool bLookBlowNextAtViewer = false;
	double LookBlowNextDueS = -1.0;
	bool bLookBlowMade = false;
	/** Whether the contact felt now has started a look already (its sum reached look_from_ns): one look a contact, as one hit a contact. */
	bool bLookContactTold = false;
	/** R6 and R10 (behaviour.watch_lying): whether the lying body watches the player now. */
	bool bWatchingLying = false;
	/** The way to a point as the gaze's goal: yaw and pitch of the neck seen from the chest's reference pose, not bounded (the caller clamps). */
	void GazeGoalToward(const FVector& PointCm, double& OutYawDeg, double& OutPitchDeg) const;
	/** StepGaze toward a point, its goal clamped to the gaze's bounds (the look at a blow, the watch of the lying body). */
	void StepGazeToward(double DeltaTime, const FVector& PointCm);
	/** The same within other bounds than perception.gaze_max_*, degrees (decision 435's peek). */
	void StepGazeToward(double DeltaTime, const FVector& PointCm, double MaxYawDeg, double MaxPitchDeg);
	/** The viewer's head nearest the body within MaxCm over the floor, if any. */
	bool NearestViewer(double MaxCm, FVector& OutCm) const;
	/**
	 * R5, C38 (behaviour.belly_hold): both hands on the struck belly or groin while doubled over: whether on, placed, the struck body and
	 * the place on it and the way the blow came from (both in its frame, so that they turn with it), when the hands go, whether the left hand
	 * takes the second point (chosen once, as the hands are placed), and where each was last.
	 */
	bool bBellyHoldOn = false;
	bool bBellyHoldPlaced = false;
	FName BellyHoldBone;
	FVector BellyHoldLocal = FVector::ZeroVector;
	FVector BellyHoldAwayLocal = FVector::ZeroVector;
	double BellyHoldFromS = -1.0;
	bool bBellyHoldSwap = false;
	FVector BellyHoldPointCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
	void UpdateBellyHold(double DeltaTime);
	/**
	 * Audit 10 (life.hold_hand): the palm of a free hand laid on the place a hand holds or something presses. Since when the body
	 * has been held or pressed without a break (-1: it is not), whether this hold has had its hand, the hand that is there (-1 none)
	 * and until when.
	 */
	double HoldHandSinceS = -1.0;
	bool bHoldHandDone = false;
	int32 HoldHandSide = -1;
	double HoldHandUntilS = -1.0;
	/** The pressed place as last felt (a frame without a contact report has none of its own): its body and its point in that body. */
	FName HoldHandPressBone;
	FVector HoldHandPressLocal = FVector::ZeroVector;
	void UpdateHoldHand(double DeltaTime);
	/**
	 * Audit 10 (life.hurt_leg): the leg a hit hurt (-1 none) and when; the struck body, the place in its frame and the way out of
	 * it (against the blow); the hand out to it (-1 none), until when, and whether this hit has had its try.
	 */
	int32 HurtLegSide = -1;
	double HurtLegAtS = -1.0e9;
	FName HurtLegBone;
	FVector HurtLegLocal = FVector::ZeroVector;
	FVector HurtLegOutLocal = FVector::ZeroVector;
	int32 HurtLegPalmSide = -1;
	double HurtLegPalmUntilS = -1.0;
	bool bHurtLegPalmTried = false;
	/** Fixed: the palm's middle beyond the wrist, cm, and how far up the thigh, toward the hip, the hand's place may be taken (a share of the way from the bruise). */
	static constexpr double HurtLegPalmMiddleCm = 6.0;
	static constexpr double HurtLegUpMost = 0.7;
	/** Fixed: a hand whose place has been out of a straight arm's reach for this long is taken off (it would hover). s. */
	static constexpr double HurtLegFarMostS = 0.3;
	/** How far up the thigh from the bruise, toward the hip, the hand's place has been taken (a share of that way), and for how long it has been out of the arm's reach. */
	double HurtLegUp = 0.0;
	double HurtLegFarS = 0.0;
	/** How much of the trunk's bend to a hurt thigh is on, 0 to 1 (life.hurt_leg_bend_in_s, _out_s). */
	double HurtLegBendShare = 0.0;
	/** The side the trunk is bent to (the hand's; kept while the bend goes out). */
	int32 HurtLegBendSide = 0;
	/** Whether this contact's sum has crossed life.hurt_leg_from_ns already (as bLookContactTold for the look). */
	bool bHurtLegTold = false;
	/** The same for life.rise_hit_from_ns. */
	bool bRiseHitTold = false;
	/** Fixed: over how long a hit stops a rising body's clip (not in a tick: every target's speed would jump). */
	static constexpr double RiseHitStopInS = 0.1;
	/** The share of its pace the stop leaves the clip now (1: no stop under way); a later hit goes on down from it. */
	double RiseHitPace = 1.0;
	/** Fixed: a contact point this old is not this frame's press (the look at a press, the hand that comes to it). */
	static constexpr double PressFreshS = 0.05;
	/** When the trunk was last held or pressed (life.hold_hand): the same hold goes on until it has been gone a moment. */
	double HoldHandFeltS = -1.0e9;
	void UpdateHurtLeg(double DeltaTime);
	/**
	 * Audit 10 (life.hurt_trunk): the struck place of the chest or a shoulder a hand is to go to (none while the bone is None) and
	 * when it was struck; the place in the struck body's frame and the way out of it; the hand out to it (-1 none), until when,
	 * whether this hit has had its try, whether this contact's sum has crossed the threshold, and the draws made.
	 */
	FName HurtTrunkBone;
	double HurtTrunkAtS = -1.0e9;
	FVector HurtTrunkLocal = FVector::ZeroVector;
	FVector HurtTrunkOutLocal = FVector::ZeroVector;
	int32 HurtTrunkPalmSide = -1;
	double HurtTrunkPalmUntilS = -1.0;
	bool bHurtTrunkTried = true;
	bool bHurtTrunkTold = false;
	/** Decision 517 (life.hurt_trunk_lying): whether the struck place above is a lying body's, and whether this contact's sum has crossed its line. */
	bool bHurtTrunkLying = false;
	bool bHurtTrunkLyingTold = false;
	int32 HurtTrunkDraws = 0;
	void UpdateHurtTrunk(double DeltaTime);
	/**
	 * Audit 10 (life.arm_pull): for each arm (left, right), since when a hand has held it (-1: none does), when the next pull begins,
	 * until when the pull under way lasts (-1: none), the share of the pose now, 0 to 1; and the draws made.
	 */
	double ArmPullSinceS[2] = { -1.0, -1.0 };
	double ArmPullNextS[2] = { 0.0, 0.0 };
	double ArmPullUntilS[2] = { -1.0, -1.0 };
	double ArmPullShare[2] = { 0.0, 0.0 };
	int32 ArmPullDraws = 0;
	void UpdateArmPull(double DeltaTime);
	/** The turns of the arms that pull, over the pose's. */
	void AddArmPullTurns(TArray<FSandboxPoseTurn>& Turns) const;
	/** Audit 10 (balance.clip_lead_end_bend): whether the feet being placed are those of a lead that ends (ReleaseClipPose). */
	bool bPlacingAfterLead = false;
	/** Decision 480: a lead dropped as it began; its knees do not start where the clip's pose has them (that pose, laid turned to the
	 * hand, had hardly come in, and the knee went over from it by 148 degrees). */
	bool bLeadDroppedEarly = false;
	/** C38's strong half (behaviour.belly_curl): a strong blow into the belly waiting for the body to lie: when, how hard and where. */
	bool bBellyCurlPending = false;
	double BellyCurlS = -1.0;
	double BellyCurlNs = 0.0;
	FName BellyCurlBone;
	ECoverPlace BellyCurlPlace = ECoverPlace::Trunk;
	/** An arm's hand placed at a point, as SetFootTarget does, but not one of the placed feet (which keep the body from stepping). */
	bool PlaceArm(FName Hand, const FVector& WorldLocation, double Weight, double BlendS, bool bElbowDown = false, bool bAnatomicHinge = false);
	/**
	 * Decision 387 (getup.turn_palm): a turn onto the front lays the hand of the side that comes over on the floor as a support, the palm
	 * down and the elbow up, where its shoulder will come down as the body goes over. ReleaseTurnPalms lets it go, getup.turn_palm_hold_s
	 * into the clip that follows or as the get-up ends. Decision 389: it is let go at once (bAtOnce: over a tenth of a second) when the
	 * get-up ends otherwise, when its place has left the arm's reach (TurnPalmsInReach: a body pressed, dragged or thrown) and when
	 * the body rolls back from it, front up; a turn that has lost its hand does not lay one again.
	 */
	void PlaceTurnPalm(int32 Side);
	void ReleaseTurnPalms(bool bAtOnce = false);
	bool TurnPalmsInReach() const;
	void UpdatePerception(double DeltaTime);
	bool bFallAiming = false;
	FVector2D FallWayNow = FVector2D::ZeroVector;
	double FallFloorZ = 0.0;
	bool bHandTouchedFrame[2] = { false, false };
	double HandTouchedS[2] = { -1.0, -1.0 };
	double FallHandTouchS = -1.0;

	/** Hands a muscle's weight torque to its drive. */
	void GiveWeightTorque(const FMuscle& Muscle);
	/** Collects the world's pushes of one substep; called by the solver after it. */
	void AddPushes(double SubstepS);
	void StartCollectingPushes();
	void StopCollectingPushes();
	/** A body of the weight's chain, after the one it hangs on. */
	struct FWeightBody
	{
		FName Bone;
		int32 Parent = INDEX_NONE;
		/** Index into Muscles, none for the root. */
		int32 Muscle = INDEX_NONE;
		/** The push, smoothed (N), and its place from the body's centre of mass times its size (N*cm). */
		FVector PushN = FVector::ZeroVector;
		FVector PushOffsetNcm = FVector::ZeroVector;
		double PushSizeN = 0.0;
	};
	TArray<FWeightBody> WeightBodies;
	/** Collected since the last tick, by body instance: the impulse (N*s), and its place times its size (N*s*cm). */
	TArray<FVector> PushImpulseNs;
	TArray<FVector> PushMomentNsCm;
	TArray<double> PushSizeNs;
	FDelegateHandle PushHandle;
	/** Each group's share as it is now: it follows the tuning's with the smoothing, and never jumps with a state. */
	double WeightShareNow[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
	/** The share of the weight the world holds up, smoothed: none in a free fall. */
	double WeightHeld = 0.0;
	/** The shift of the centre of pressure that the ankle strategy asks for as torques (balance.ankle_as_torque), cm, with the strategies' lag. */
	FVector2D StrategyShiftCm = FVector2D::ZeroVector;
	/** Whether the legs' torques are worked out from a push at a place, so that the strategies and the assist can move that place. */
	bool IsPushByPlace() const { return Tuning.Weight.LegsBy > 0.5 && IsUpright(); }
	/** The share of an assist's force and torque that still comes from the world (assist.internal_share). */
	double WorldShareOf(EAssistSlot Slot) const
	{
		const double Share = Slot != EAssistSlot::Feet && IsPushByPlace() ? 1.0 - Tuning.Weight.InternalShare : 1.0;
		// R4's staircase (assist.stagger_hold_after_hit_s): the stagger's hold on the pelvis only after a hit.
		return Slot == EAssistSlot::Pelvis && State == ESandboxBodyState::Stagger ? Share * StaggerHoldShare : Share;
	}
	/** How much of the stagger's hold on the pelvis is given (assist.stagger_hold_after_hit_s; 1 with it off), and its update. */
	double StaggerHoldShare = 1.0;
	double StaggerHoldAtS = 0.0;
	/** bAtOnce: as a state is entered, the share as it is now (a stagger a hit began has its hold from its first frame); else it comes back over assist.stagger_hold_fade_s. */
	void UpdateStaggerHold(bool bAtOnce);
	/**
	 * What the assist wants of an upright body, as the legs and the trunk can give it: the horizontal force on the pelvis
	 * (N), the torque on the pelvis, the chest and the head together (N*m), and each trunk joint's part of it by muscle.
	 */
	void InternalAssist(FVector& OutForceN, FVector& OutTorqueNm, TMap<int32, FVector>& OutJointNm) const;
	/** The weight's share on each foot and its place under it (weight_legs_by 1), smoothed. */
	double FootPushN[2] = { 0.0, 0.0 };
	FVector2D FootPushAt[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
	bool bWeightOn = false;
	/** The largest weight torque a joint has had, and the largest change of one from one frame to the next. */
	double WeightMaxNm = 0.0;
	double WeightStepMaxNm = 0.0;
	FName WeightStepBone;
	double WeightStepAtS = 0.0;

	/** How much of the swinging leg's own strength is left in a leg that has landed (balance.land_ease_s): 1 at the landing to 0. */
	double LandShare(FName ChildBone) const;
	/** How far the muscles have gone over from the strengths they had to those of the fall (balance.fall_ease_s). */
	double FallEaseShare() const;
	/** Hands the controls the strengths that go over in time, while they do. */
	void UpdateStrengthEases();
	/** The strength each muscle had as the fall began (balance.fall_ease_s): FMuscle's FallFrom*. */
	bool bFallEaseFromSet = false;
	/** The rig as the tuning files give it (Tuning.Rig may carry the head of an asset that has one of its own). */
	FSandboxBodyRig TunedRig;

	/** Lets a foot of the controller's go back to the pose, eased out. */
	void ReleaseFoot(int32 Side, double BlendS);
	/** Hands every placement its point and frame for this tick. */
	void UpdatePlacements(double DeltaTime);

	/** The step under way. */
	struct FSwing
	{
		bool bActive = false;
		int32 Side = 0;
		double ElapsedS = 0.0;
		/**
		 * The time this swing's placement and strength ease in over: balance.step_ease_s, or longer for a step of a tilted
		 * body (balance.step_ease_tilt_deg_per_s). Set as the swing begins.
		 */
		double EaseS = 0.0;
		FVector From = FVector::ZeroVector;
		FVector Target = FVector::ZeroVector;
		/** Where the swing has brought the foot's point now. */
		FVector Point = FVector::ZeroVector;
		/** The sole as it will stand at the target, seen from above. */
		TArray<FVector2D> TargetSole;
		/** How fast the point moves, cm/s: the guiding assist's target velocity. */
		FVector VelocityCmS = FVector::ZeroVector;
		/** How far across (0 to 1) the point has come toward the target, seen from above, and how far down after that. */
		double Across = 0.0;
		double Descent = 0.0;
		/** How high the point is carried at the swing's middle, cm: balance.step_lift_cm, set as the swing begins; more for a follow from a wide stance (life.follow_lifted_lift_cm). */
		double LiftCm = 0.0;
		/** How long the swing takes: balance.step_time_s for a recovery step, balance.step_asked_time_s for one asked for. */
		double DurationS = 0.0;
		/**
		 * A recovery step is aimed anew every tick until the foot starts down (a step asked for keeps its target): the
		 * capture point is predicted over the time left, so the prediction's error shrinks as the foot travels. The
		 * sole as it was when the foot lifted, which the aim moves.
		 */
		bool bReaim = false;
		TArray<FVector2D> LiftSole;
		/**
		 * A step across the other foot (FSandboxStepRecord::Cross): its point goes over the floor along a curve that
		 * passes PassPoint, in front of or behind the other foot, instead of the straight way through it.
		 */
		int32 Cross = 0;
		int32 Pass = 0;
		FVector2D PassPoint = FVector2D::ZeroVector;
		/** L2: a chosen step's least move (PlanStep's LeastMove), kept for the step's new aims; zero for any other step. cm. */
		FVector2D LeastMove = FVector2D::ZeroVector;
		/**
		 * The leg's point at the lift less where the foot is (From): the swing starts from the point the leg was solved for
		 * and lets the difference go as the foot travels across, so that the leg's target does not jump. cm.
		 */
		FVector StartOffset = FVector::ZeroVector;
	};
	/** Whether an assist control is the one on the foot of a step under way. */
	bool IsSwingFoot(const FAssist& Assist) const { return Swing.bActive && Assist.Slot == EAssistSlot::Feet && Assist.Side == Swing.Side; }
	/** Decision 244's trial (balance.clip_lead_feet_held): a clip leads and the assist holds only the feet it has set down. */
	bool IsClipLedFeetHeld() const { return Tuning.Balance.ClipLeadFeetHeld > 0.5 && IsClipLed(); }
	/** Whether a step is under way or waiting for its weight shift. */
	bool IsStepUnderWay() const { return Swing.bActive || Pending.bActive; }
	FSwing Swing;
	/**
	 * The sole of the foot a step has just set down, flat where it landed (the planned sole moved by the landing's
	 * error): the decisions' support for that foot until LandedSoleUntilS (balance.step_settle_s after the landing).
	 */
	TArray<FVector2D> LandedSole;
	int32 LandedSoleSide = -1;
	double LandedSoleUntilS = -1.0;
	/** When the last step set its foot down, and whether it touched the floor (a swing that ran out of time did not): the fall's sign
	 * reads the landed sole for fall.sign_step_support_s after a touch (decision 479). */
	double LandedSoleAtS = -1.0;
	bool bLandedSoleTouched = false;
	TArray<FSandboxStepRecord> StepLog;
	/** Steps made in the current stagger. */
	int32 StaggerSteps = 0;
	/**
	 * Regrouping: after recovery steps the feet stand wherever those put them (a lunge, crossed legs). Once the body
	 * has stood still for balance.regroup_wait_s, a foot steps back to its place beside the other, as a person does:
	 * the one whose move leaves the stance nearer under the body. The weight goes onto the other foot first
	 * (UpdateShift, RegroupLead), the body rises on that leg as the foot to lift unloads (UpdateLowering), and the
	 * foot lifts when the step will hold (UpdateStep). RegroupLeft is how many such steps the last loss of balance
	 * still allows.
	 */
	void UpdateRegroup(double DeltaTime);
	/** The right foot's place from where the stance would have it beside the left one; the feet's places and the stance's vector with it (world, cm). */
	FVector StanceError(FVector OutFootAt[2], FVector& OutStance) const;
	int32 RegroupLeft = 0;
	double RegroupQuietS = 0.0;
	/**
	 * L2 (balance.chosen_step; decision 96): a step that is chosen, not needed. One contact's sum on the upper trunk or on
	 * the face (ChosenHitNs, since ChosenFeltS; asked for once a contact, bChosenAsked) asks for one step the way of the
	 * push; UpdateState makes the body stagger for it and UpdateStep starts it as a recovery step that is at least
	 * LeastCm long along Way. Dropped when a needed step is made instead, when the body is no longer upright, or when it
	 * could not begin within a while of being asked for.
	 */
	struct FChosenStep
	{
		bool bPending = false;
		/** Whether the body has been made to stagger for this request (it then waits in that stagger until the step can start). */
		bool bBegun = false;
		/** Decision 124: a step chosen while the body staggers from a chosen step (balance.chosen_step_again). */
		bool bAgain = false;
		/** R4 (balance.led_*): asked by a pull that leads the body, not by a blow. */
		bool bLed = false;
		FVector2D Way = FVector2D::ZeroVector;
		double LeastCm = 0.0;
		double Ns = 0.0;
		double AskedS = 0.0;
	};
	FChosenStep StepChosen;
	/**
	 * R4, the legs (balance.led_*; C29): a body led by a pull. Since when the holds have pulled the upright body level with
	 * balance.led_from_n or more (-1: they do not), whether it is led now (after balance.led_wait_s), and how many steps it asked
	 * for (a request a staggering body cannot take is asked again in the next tick, and counted again). UpdateLed asks; UpdateState and UpdateStep make the steps as chosen ones.
	 */
	double LedSinceS = -1.0;
	bool bLedByPull = false;
	int32 LedAsks = 0;
	void UpdateLed();
	/**
	 * R4, the legs that follow a pull (balance.pull_walk): a standing body that a hold pulls along the floor is led through the recorded
	 * walk of the pull's way, its pace by the held point's speed, through a recorded stop once the hand lets go or turns, and given to
	 * its own legs at once when the hand stops and holds on. Since when the pull has been enough and by which hold (tracked whatever
	 * the body does, a walk's stop included), the held point's smoothed velocity (before the walk: the way the hand goes), the hold's
	 * smoothed pull along the floor, and for a walk under way its way, the way's direction on the floor, whether it has been left for
	 * its stop, and for how long each of the three things that end it has lasted. The lead itself is a clip's lead as a scenario's
	 * (SetClipPose), with the own lead's values (balance.own_lead_*).
	 */
	struct FPullWalk
	{
		bool bActive = false;
		bool bStopping = false;
		int32 Way = INDEX_NONE;
		FVector2D Dir = FVector2D::ZeroVector;
		double SinceS = -1.0;
		FName Holder;
		FName Bone;
		FVector2D HoldLast = FVector2D::ZeroVector;
		FVector2D HoldVel = FVector2D::ZeroVector;
		/** The held point's height last and its speed up, smoothed as HoldVel. */
		double HoldUpLast = 0.0;
		double HoldVelUp = 0.0;
		FVector2D FeltN = FVector2D::ZeroVector;
		/** The start's key as the lead has it; the time in the stop the walk was left for from which it only stands: the lead is let go then. */
		FString StartPath;
		double StopStandsS = 0.0;
		/** The clip's rate of late, smoothed over half a second (0: not yet known): the pace its stop is walked at. */
		double Pace = 0.0;
		double BackS = 0.0;
		double SlowS = 0.0;
		double AsideS = 0.0;
		/** Decision 434 (balance.pull_walk_turn): what is left of the turned walk's turn, degrees (positive to the left), and its rate per second of the clip's own time. */
		double TurnLeftDeg = 0.0;
		double TurnDegPerS = 0.0;
		/** Decision 434: the walk is a turned walk (the body faces the hand it walks after). */
		bool bTurned = false;
		/** Decision 434: the stop is a turned walk's behind a hand that stopped and holds on: no pull leads it anew. */
		bool bHeldStop = false;
		/** Decision 480: when this walk began from a body that stood (not led on from another walk or its stop), s; -1: it did not. */
		double BegunFromStandS = -1.0;
		/** Decision 481: the turned walk's stop is past the hand that holds on and sets its foot in the air down. */
		bool bPastHeld = false;
	};
	FPullWalk PullWalk;
	/** Decision 436: the lead dropped now is a turned walk's whose state is already cleared (ReleaseClipPose's fade). */
	bool bTurnedRelease = false;
	/** Decision 434: the lead's frame turned about the clip's pelvis by what is due of a turned walk's turn this tick. */
	void TurnPullWalk(double DeltaTime);
	void UpdatePullWalk(double DeltaTime);
	/** Leaves a pull's walk for its recorded stop at the next join. */
	void StopPullWalk(const TCHAR* Why);
	FSandboxWalkSpec WalkSpec;
	bool bWalkSpecTried = false;
	bool bWalkSpecRead = false;
	bool ReadWalkSpec();
	/** (Read only) how many walks a pull began. */
	int32 PullWalks = 0;
	int32 PullWalkTurns = 0;
	int32 PullWalkHeldStops = 0;
	/** Decision 450 (balance.pull_walk_hit_ends): a hit ended a pull's walk; no walk begins until the body stands again. */
	bool bPullWalkHitEnded = false;
	/**
	 * A lead the body began by itself (a pull's walk) and the carry it leaves behind: the own lead's values (balance.own_lead_*) stand in
	 * for getup.carry_* and balance.clip_lead_* until the lead has ended and its carry has gone.
	 */
	bool bOwnLead = false;
	/** While the controller itself asks for a clip's pose (a pull's walk, a chain's next clip): SetClipPose called otherwise is an ask from outside, which ends a pull's walk. */
	bool bLaysOwnClip = false;
	/** While UpdatePullWalk lays its clip (SetClipPose): the facing the clip is laid by, in place of the body's; zero otherwise. */
	FVector OwnLayFacing = FVector::ZeroVector;
	/** A lead's ways as the files have them (balance.clip_lead_*), or the own lead's (balance.own_lead_*). */
	struct FLeadValues
	{
		double Scale = 0.0;
		double LayByStance = 0.0;
		double FeetOwn = 0.0;
		double StartBlendS = 0.0;
		double UnloadShare = 0.0;
		double UnloadFirst = 0.0;
		double LayPelvis = 0.0;
		double LegsOwn = 0.0;
		double TrunkUpright = 0.0;
	};
	FLeadValues LeadValues() const;
	FVector ChosenHitNs = FVector::ZeroVector;
	double ChosenFeltS = -1.0e9;
	double ChosenStartS = -1.0e9;
	/** When anything was last felt, and when the contact felt now began: after a window with nothing felt (balance.chosen_step_push). */
	double ChosenTouchS = -1.0e9;
	double ChosenContactS = -1.0e9;
	/** When the last blow that asks for a chosen step landed: a second one within reactions.second_blow_within_s, on a body that staggers, fells it. */
	double LastUpperBlowS = -1.0e9;
	bool bChosenAsked = false;
	/** Where a blow asks for a chosen step: 1 the trunk above balance.chosen_step_above of the line from the pelvis to the neck, 2 the head from the front, 0 elsewhere. */
	int32 ChosenStepPlace(FName Bone, const FVector& PointCm, const FVector& HitNs) const;
	/**
	 * L2 (balance.follow_step; decision 97): after a step for balance the other foot follows it. FollowDueS is when it
	 * may be asked for (below 0: none is due), FollowSide the foot that follows. UpdateFollow asks for it as a regrouping
	 * step (FSandboxStepRecord::bFollow) once no step is needed, and gives it up when it could not be asked for in a while.
	 */
	double FollowDueS = -1.0;
	int32 FollowSide = 0;
	/** Whether the step the follow is due after was a chosen one: only then may it be made at once, with no weight shift (balance.follow_quick_s). */
	bool bFollowAfterChosen = false;
	/** Whether the quick follow may be tried for the follow that is due: after a chosen step, or after a needed one with balance.quick_follow_after_needed (that gate alone). */
	bool bQuickFollowAllowed = false;
	/** The weight shift's part led by the centre of mass (balance.shift_com_gain), cm, world x and y; built up while a step is pending (its effect goes into the swing with ShiftAtLiftCm), cleared once no step is pending or swinging. */
	FVector2D ShiftComCm = FVector2D::ZeroVector;
	/** Whether the regrouping step asked for last is a follow (RegroupLead's rate). */
	bool bRegroupIsFollow = false;
	/**
	 * The foot of the last step for balance that came down while the body has been upright, and when (-1: none since the
	 * stance was last seen to, or since a fall): with balance.follow_step a regrouping step brings the other foot to it.
	 */
	int32 LastBalanceStepSide = -1;
	double LastBalanceStepS = -1.0e9;
	/** Audit 10 (life.regroup_soon): when a step for balance of this stand last came down (not a regrouping step, not one asked from outside); -1: none since the body was last off its feet or led. */
	double LastStaggerLandS = -1.0;
	void UpdateFollow(double DeltaTime);
	/** Whether the body leans into a push, is held by the world besides the floor under its feet, or is pushed or pulled by something that keeps at it (balance.regroup_held_n): no follow is asked for or gone on with. */
	bool IsPushedOrHeld() const;
	/** Follows asked for in the current stagger: at most two, so that a body pushed off a follow again and again does not walk on for good. */
	int32 StaggerFollows = 0;
	/** Asks for a regrouping step of Side to Target (StanceError's places), as UpdateRegroup and UpdateFollow do. False if it could not be asked for. */
	bool RequestRegroupStep(int32 Side, const FVector& Target, bool bFollow);
	/**
	 * L2 (balance.regroup_always): how hard the world other than the floor under the feet and the shins, and things that
	 * support, press on the body: this frame's impulses (OnBodyHit) and the force smoothed over a tenth of a second. A body
	 * that leans on a wall or a table is held by it, and is asked for no regrouping step. N*s, N.
	 */
	double HeldFrameNs = 0.0;
	double HeldByWorldN = 0.0;
	/**
	 * L2 (balance.leg_step; decision 97): the leg that a blow from the front or from behind struck last, and when (one
	 * contact's sum a leg, LegHitNs since LegFeltS). The first step of a stagger that follows soon is that leg's.
	 */
	int32 StruckLeg = -1;
	double StruckLegS = -1.0e9;
	FVector LegHitNs[2] = { FVector::ZeroVector, FVector::ZeroVector };
	double LegFeltS[2] = { -1.0e9, -1.0e9 };
	double LegStartS[2] = { -1.0e9, -1.0e9 };
	/**
	 * L2 (reactions.knee_give; FR-64): a blow from behind at a knee makes that leg give: its hip's and knee's muscles are
	 * weak for a while (KneeGiveScale), by how hard the blow was (KneeGiveAmount, 0 to 1, since KneeGiveS), and the body's
	 * weight does the rest: a dip and a step after a light blow, a fall after a hard one. One contact's sum a leg
	 * (KneeHitNs since KneeFeltS).
	 */
	double KneeHitNs[2] = { 0.0, 0.0 };
	double KneeFeltS[2] = { -1.0e9, -1.0e9 };
	double KneeStartS[2] = { -1.0e9, -1.0e9 };
	double KneeGiveAmount[2] = { 0.0, 0.0 };
	double KneeGiveS[2] = { -1.0e9, -1.0e9 };
	/** Decision 441 (reactions.knee_give_bend_deg): the knee's fold as shown, its rise held to the fold's pace, and when it was last shown. */
	double KneeFoldShown[2] = { 0.0, 0.0 };
	double KneeFoldAtS = -1.0;
	int32 KneeGives = 0;
	int32 KneeFells = 0;
	int32 SweepFells = 0;
	/** R4 (assist.internal_hips): each standing leg's share of the upright torque given by the legs, following the floor's push on its foot. */
	double HipShare[2] = { 0.0, 0.0 };
	/** FR-46 by speed (reactions.sweep_fell_from_mps): the fastest a thing came at each lower leg within one blow, m/s, and when. */
	double LegComesMps[2] = { 0.0, 0.0 };
	double LegComesS[2] = { -1.0e9, -1.0e9 };
	double LegComesStartS[2] = { -1.0e9, -1.0e9 };
	double LegComesMaxMps[2] = { 0.0, 0.0 };
	/** A knockdown by speed (reactions.knockdown_head_from_mps): the fastest a thing came at the head within one blow, m/s, and when; the run's largest while upright. */
	double HeadComesMps = 0.0;
	double HeadComesS = -1.0e9;
	double HeadComesStartS = -1.0e9;
	double HeadComesMaxMps = 0.0;
	/** A sharp blow on the trunk (reactions.sharp_from_mps): the fastest a thing came at the trunk within one blow, m/s, and when. */
	double TrunkComesMps = 0.0;
	double TrunkComesS = -1.0e9;
	double TrunkComesStartS = -1.0e9;
	/** Decision 501: the fastest a thing with weight, and a hand (no weight), came at the head within one blow, m/s, and when. */
	double HeadThingComesMps = 0.0;
	double HeadThingComesS = -1.0e9;
	double HeadThingComesStartS = -1.0e9;
	/** Decision 507: how fast a thing with weight came at a leg, m/s, within the flinch's window, and when. */
	double LegThingComesMps = 0.0;
	double LegThingComesS = -1.0e9;
	double LegThingComesStartS = -1.0e9;
	/** Decision 525 (behaviour.look_thing_ns): how fast a thing with weight that no hand holds came at any part, m/s, within the flinch's window, and when. */
	double LookThingComesMps = 0.0;
	double LookThingComesS = -1.0e9;
	double LookThingComesStartS = -1.0e9;
	/** Decision 530 (behaviour.look_down_struck): when a thing with weight that no hand holds last touched a leg or a foot. */
	double DownThingS = -1.0e9;
	/** Decision 532 (life.pull_foot_out_cm): the foot to pull out (-1 none), when, and the point it was struck at. */
	int32 PullFootSide = -1;
	double PullFootDueS = -1.0;
	FVector PullFootFromCm = FVector::ZeroVector;
	/** Decision 532: the foot pulled out stays out; the other closes the stance, at the next regrouping within a while of the pull. */
	int32 PullFootPulledSide = -1;
	double PullFootPulledS = -1.0;
	void UpdatePullFoot();
	/** Decision 530: whether the look due, and the next one, is down at a struck leg (counted once the head turns, as the looks are). */
	bool bLookBlowDown = false;
	bool bLookBlowNextDown = false;
	/** Decision 533: whether the look due is a lying body's at its struck leg (it may go on while the body lies). */
	bool bLookBlowLying = false;
	/** Decision 515: how fast a thing with weight that no hand holds came at the trunk, m/s, within the flinch's window, and when. */
	double TrunkThingComesMps = 0.0;
	double TrunkThingComesS = -1.0e9;
	double TrunkThingComesStartS = -1.0e9;
	/** Decision 519 (reactions.sharp_arm_thing_ns): how fast a free thing came at an arm, when, and when that blow began. */
	double ArmThingComesMps = 0.0;
	double ArmThingComesS = -1.0e9;
	double ArmThingComesStartS = -1.0e9;
	/** Decision 520 (reactions.sharp_trunk_light_ns): how fast a light free thing came at the trunk, when, and when that blow began. */
	double TrunkLightComesMps = 0.0;
	double TrunkLightComesS = -1.0e9;
	double TrunkLightComesStartS = -1.0e9;
	double HeadHandComesMps = 0.0;
	double HeadHandComesS = -1.0e9;
	double HeadHandComesStartS = -1.0e9;
	/** Decision 501 (behaviour.face_hold_stoop): how far in the face hold's stoop is, 0 to 1. */
	double FaceHoldStoopShare = 0.0;
	int32 KnockdownsBySpeed = 0;
	/** The share of its strength a muscle has left for a knee that gives: 1 (exactly) for every muscle but the hip's and the knee's of a leg that gives now. */
	double KneeGiveScale(FName ChildBone) const;
	/** Whether a knee gives now. */
	bool IsKneeGiving() const;
	/**
	 * L4, on the floor (reactions.lying_flinch): the hit a lying body gives to now: when, which group and body, how hard and which
	 * way; how many there were; and whether its weakening is on (0.05 s past its end, so that the muscles are handed their strength
	 * once more).
	 */
	double LyingFlinchS = -1.0e9;
	/** When the contact began that the lying flinch was told of (HitStartedS then): one contact is one flinch, however many frames it lasts. */
	double LyingFlinchContactS = -1.0e9;
	ESandboxMuscleGroup LyingFlinchGroup = ESandboxMuscleGroup::Spine;
	FName LyingFlinchBone;
	FVector LyingFlinchNs = FVector::ZeroVector;
	int32 LyingFlinches = 0;
	bool IsLyingFlinching() const;
	/** L4: whether the state is one a down body's flinch (reactions.lying_flinch, reactions.rising_flinch) is felt in now. */
	bool InDownFlinchState() const;
	/** L4: whether a down body's flinch may begin now (a lying one with reactions.lying_flinch; one going down with rising_flinch). */
	bool MayBeginDownFlinch() const;
	/** Where the right foot stood from the left one at the start, in the support's frame, cm. */
	FVector2D StanceRightFromLeft = FVector2D::ZeroVector;
	/** A regrouping step: the point the capture point is brought to before the foot lifts and held at while it swings (world x, y, cm). */
	FVector2D RegroupPoint = FVector2D::ZeroVector;
	/** ...the weight shift that puts the pelvis's goal there, and what is added to it while the capture point is not there yet. */
	FVector2D RegroupBaseCm = FVector2D::ZeroVector;
	FVector2D RegroupIntegralCm = FVector2D::ZeroVector;
	/** The addition to a regrouping step's weight shift for this tick (advances RegroupIntegralCm). */
	FVector2D RegroupLead(double DeltaTime);
	/** Starts, carries on and ends recovery steps while the body staggers (M3 part 4). */
	void UpdateStep(double DeltaTime);
	/** Sets a planned step going: the log entry, the swing, the legs' placements, the swing leg's muscles. */
	void StartSwing(const FSandboxStepRecord& Plan, const TArray<FVector2D>& TargetSole, double DurationS, bool bReaim);
	/**
	 * Where a step of this foot should go now: the capture point as it will be when the foot lands, TimeS from now
	 * (it runs away from the other foot's sole), a margin beyond it, kept on this foot's own side of the other foot
	 * and within reach. The bone's point, at the height a flat foot has on the floor. False if a foot has no sole.
	 * For a foot in the air (a step aimed anew), LiftSole and LiftFrom give its sole and bone as they were when it
	 * lifted, which the reach is counted from. KeepCross (-1, 0, 1) keeps a decision to cross made earlier; any
	 * other value lets the plan decide. The foot is put where the capture point is left at least
	 * balance.step_margin_goal_cm inside the new support, near the aimed point (FSandboxStepRecord::AimOffsetCm);
	 * KeepAim keeps an offset chosen earlier. LeastMove (L2, a chosen step): the foot goes along that vector, by its
	 * length or by what the capture point asks along it if that is more, instead of to the capture point's line.
	 */
	bool PlanStep(int32 Side, double TimeS, FSandboxStepRecord& OutPlan, TArray<FVector2D>& OutTargetSole,
		const TArray<FVector2D>* LiftSole = nullptr, const FVector* LiftFrom = nullptr, int32 KeepCross = 2,
		const FVector2D* KeepAim = nullptr, const FVector2D* LeastMove = nullptr) const;
	/** Forward of a foot standing on the floor (its turn about the vertical since Start), seen from above: a crossing step passes it ahead or behind along this. */
	FVector2D CrossForward(int32 StanceSide) const;
	/** The support a step under way will give: the hull of the stance sole and of the swinging sole put at its target. Empty without a step. */
	void PlannedSupport(TArray<FVector2D>& OutPolygon) const;
	/**
	 * The capture point (moved by a held push) as it will be when a step of the other foot lands, if it starts
	 * now: it runs away from the nearest point of StanceSide's sole by e^(omega TimeS).
	 */
	FVector2D CaptureAtLanding(int32 StanceSide, double TimeS) const;
	/** How far inside the support a step of Side to TargetSole would give that capture point lies, cm (negative: outside). */
	double LandingMarginCm(int32 Side, const TArray<FVector2D>& TargetSole, double TimeS, FVector2D& OutLanding) const;

	/**
	 * A step asked for (RequestStep) waits while the weight goes over onto the other foot: the legs move the
	 * pelvis toward the stance foot (ShiftCm), and the foot lifts once the step, started then, would catch the
	 * capture point, or after balance.step_shift_max_s.
	 */
	struct FPendingStep
	{
		bool bActive = false;
		FSandboxStepRecord Plan;
		TArray<FVector2D> TargetSole;
		double ElapsedS = 0.0;
		/** For how long the step's foot has carried nothing while the other stands (life.follow_lifted_s). s. */
		double LiftedS = 0.0;
		/** This step begins because its foot had left the floor (life.follow_lifted_s): its swing takes life.follow_lifted_lift_cm. */
		bool bLiftedFollow = false;
	};
	FPendingStep Pending;
	/** L2: the least move of a chosen step that waits for its weight shift (PlanStep's LeastMove). cm. */
	FVector2D PendingLeastMove = FVector2D::ZeroVector;
	/** How far the pelvis's goal in the legs' upright frames is moved for a weight shift (world x, y, cm), and toward what. */
	FVector2D ShiftCm = FVector2D::ZeroVector;
	FVector2D ShiftGoalCm = FVector2D::ZeroVector;
	/** The swing of a step that began with a weight shift: the shift is held until the foot is down. */
	bool bShiftHeld = false;
	/** The shift as it was when the foot lifted. */
	FVector2D ShiftAtLiftCm = FVector2D::ZeroVector;
	/** Moves the shift toward its goal, with balance.step_shift_s's lag. */
	void UpdateShift(double DeltaTime);
	FSandboxAssistLoad AssistLoad;
	FSandboxAuthority Authority;
	FSandboxFallSense FallSense;
	/** R3, step 1: works out FallSense (read only). */
	void SenseFall();
	/**
	 * R3, step 2 (`fall.blend`): the reaching poses (forward, back, left, right), read once; their weights, following the sensed way;
	 * the layer's share, coming in over the fall pose's blend time; whether the blend holds the layer now.
	 */
	TArray<FSandboxPoseBone> FallBlendPoses[4];
	/** The blend laid last, which a lying body lets go of. */
	TArray<FSandboxPoseBone> FallBlendLast;
	bool bFallBlendRead = false;
	bool bFallBlendFailed = false;
	double FallBlendWeights[4] = { 0.0, 0.0, 0.0, 0.0 };
	double FallBlendIn = 0.0;
	bool bFallBlending = false;
	/** Lays the blend over the fall's arms while Falling, lets it go while Lying, lets the get-up's clip take the layer over. */
	void UpdateFallBlend(double DeltaTime);
	/** The sensed way's weights in the body's frame (forward, back, left, right; summing to 1); false without a sense or a frame. */
	bool FallBlendTargets(double OutWeights[4]) const;
	/** The same for any way over the floor (world, a unit vector). */
	bool FallWayWeights(const FVector2D& WayOverFloor, double OutWeights[4]) const;
	/**
	 * R3 (docs/recon/r3_plan.md, items a to f): what one fall keeps, from its first sensed tick to its end. The way the catch is aimed
	 * by (following the sensed way until it is held), the time to impact sensed at the start, each hand's first touch of the world and
	 * its target in the chest's frame, whether the body curls and which side it turns to; and the shares of the head's turn, the sit and
	 * the turn, which go out over the fall pose's blend after the fall.
	 */
	struct FFallRun
	{
		bool bActive = false;
		double StartS = -1.0;
		double StartTimeToImpactS = -1.0;
		FVector2D Way = FVector2D::ZeroVector;
		bool bAimHeld = false;
		double TouchS[2] = { -1.0, -1.0 };
		bool bTouchFrame[2] = { false, false };
		bool bCatching[2] = { false, false };
		/** An arm whose catch was let go because the fall turned its way round: it does not catch again in this fall. */
		bool bCatchDropped[2] = { false, false };
		/** The way each arm's catch began with, and the way its elbow was sent (the mesh's space). */
		FVector2D CatchWay[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
		FVector CatchPole[2] = { FVector::ZeroVector, FVector::ZeroVector };
		/** Where each catching hand's target was last put (world), and whether its catch began blended by the joints. */
		FVector CatchPoint[2] = { FVector::ZeroVector, FVector::ZeroVector };
		bool bCatchJoint[2] = { false, false };
		/** fall.catch_in_chest as each arm's catch began: its target is solved in the frame of the pose's chest until it is let go. */
		bool bCatchInChest[2] = { false, false };
		/** An arm being let go: its target still carried in the chest's frame until its weight is gone (a point left in the world while the
		 *  body went on moving turned the elbow's target over as it was let go). */
		bool bReleasing[2] = { false, false };
		double ReleaseWeight[2] = { 0.0, 0.0 };
		/** The arm the guard held as the fall began: not caught with in this fall (-1 none). */
		int32 SkipSide = -1;
		/** Whether the turn's fall goes forward (the twist the other way round from a fall backward). */
		bool bTurnForward = false;
		/** fall.catch_thing: the thing the trunk is about to meet, latched the first time the sweep sees it in this run. */
		bool bThing = false;
		/** fall.plain_falls: the plain fall was decided in the Falling state (a run begun at the sign decides it again there, once). */
		bool bPlainDecidedFalling = false;
		FVector ThingPointCm = FVector::ZeroVector;
		FVector ThingNormal = FVector::ZeroVector;
		/** fall.catch_surface: the arm's reach was stopped by a surface on its way (read only, for the log). */
		bool bCatchSurface[2] = { false, false };
		/** fall.plain_falls: this run is of a fall the owner left as it is (mostly backward as it began, or a knockdown by the head). */
		bool bPlainFall = false;
		/** C26, measured: hits felt and whether a hand held the body while an arm caught (read only); the last hit's time seen. */
		int32 HitsWhileCatching = 0;
		bool bHeldWhileCatching = false;
		double LastHitSeenS = -1.0;
		/** How many arms began a catch in this Falling state (read only). */
		int32 ArmsCaught = 0;
		FVector CatchLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
		bool bCurl = false;
		/** 1 toward the body's left, -1 its right, 0 no turn. */
		int32 TurnSide = 0;
		double Weights[4] = { 0.0, 0.0, 0.0, 0.0 };
		double HeadShare = 0.0;
		double SitShare = 0.0;
		double TurnShare = 0.0;
		/**
		 * fall.crouch (the fourth window of 28 November 2026): a fall that follows an attempt given up to cover a struck place, as its run
		 * began; then the head, the sit and one arm's catch are on whatever R3's own switches say, the other arm stays in the cover, and
		 * poses.fall_crouch comes in over fall.crouch_blend_s (CrouchShare). The arm that props (-1 none).
		 */
		bool bCrouch = false;
		double CrouchShare = 0.0;
		int32 CrouchPropSide = -1;
		/** How much of the palm's turn each catching hand has (item f), eased in with the catch and out after it. */
		double PalmIn[2] = { 0.0, 0.0 };
		/** At each hand's first touch of the world in the fall: the angle between its palm and the floor's (0: flat on it); -1 none. */
		double PalmToFloorDeg[2] = { -1.0, -1.0 };
		double ElbowAtTouchDeg[2] = { -1.0, -1.0 };
		/**
		 * The arm's reach, measured (read only; 7 December 2026, C48's misses): each catching arm's wrist from its target, cm, as its
		 * catch began, the least while it reached, and as its reach ended (its own hand or the trunk met the world, or the catch was let
		 * go); and when it began and ended. -1 none. A catch begun again in the same fall keeps its first start.
		 */
		double ReachGapStartCm[2] = { -1.0, -1.0 };
		double ReachGapMinCm[2] = { -1.0, -1.0 };
		double ReachGapEndCm[2] = { -1.0, -1.0 };
		double ReachStartS[2] = { -1.0, -1.0 };
		double ReachEndS[2] = { -1.0, -1.0 };
		/** The catch's target's and the wrist's height (world z, cm) as the reach ended (read only). */
		double ReachTargetEndZ[2] = { 0.0, 0.0 };
		double ReachWristEndZ[2] = { 0.0, 0.0 };
		int32 Count = 0;
	};
	FFallRun FallRun;
	/** Each hand's palm (away from the back of the hand) and its length toward the middle finger, in the hand bone's own frame. */
	FVector PalmLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector HandAlongLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	int32 HandMeshIndex[2] = { INDEX_NONE, INDEX_NONE };
	bool bPalmAxesSet = false;
	/** Works out PalmLocal and HandAlongLocal from the reference skeleton, once. */
	void SetPalmAxes();
	/** The arms' torque caps while catching, a factor (1 otherwise: exact). */
	double FallArmCapScale = 1.0;
	/** Each arm's length from the shoulder to the wrist in the reference pose, cm (worked out at the first catch). */
	double ArmLengthCm[2] = { 0.0, 0.0 };
	/** R3: begins, follows and ends a fall's run; places the catching arms (item b). Before the tone (item a) and the turns (c, e). */
	void UpdateFallRun(double DeltaTime);
	void EndFallRun();
	/** Lets one catching arm go to the fall's pose over the fall pose's blend, by its joints' turns. */
	void ReleaseCatch(int32 Side, const FVector& Point);
	/** The turns R3 lays on the fall's pose (the head, the sit, the turn), added to Turns. */
	void AddFallTurns(TArray<FSandboxPoseTurn>& Turns) const;
	/**
	 * fall.crouch: the arm that props a fall from a crouch (0 left, 1 right), the other covering; -1 none, for a head's cover (both forearms
	 * on the head, C34) or without a cover in force. A leg's cover keeps the struck side's arm; otherwise the side the fall leans to
	 * props, and for a fall straight back or ahead the hand farther from the chest. Read only.
	 */
	int32 ChooseCrouchPropSide() const;
	double WeightN = 0.0;
	double StandingComHeightM = 0.0;
	bool bStarted = false;
};
