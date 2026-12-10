#pragma once

// The controller's views and events (AQ-6): what it tells and shows whoever reads it (the runner, the session, the overlays, the
// face), apart from the controller's class, so that a header that only reads these need not include the class.
#include "CoreMinimal.h"
#include "SandboxBodyTuning.h"

class USandboxBodyController;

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
 * AQ-13: what the body counts and the largest figures it has met, for its readers (a run's metrics, through the controller's getters):
 * written as the body meets them, read by nothing that decides.
 */
struct FSandboxBodyTelemetry
{
	/** Every event so far, in order (in a session the latest of them, LogLimit). */
	TArray<FSandboxBodyEvent> Events;
	/** The most entries a log keeps (the events, the steps, the fear's and the viewer's series); 0 keeps every entry. */
	int32 LogLimit = 0;
	/** What the body has taken from contacts with other simulated bodies: the sum of the impulses' sizes, N*s, and the reports. */
	double ContactImpulseNs = 0.0;
	int32 ContactReports = 0;
	/** Times the body doubled over, and the largest hit a contact brought into the belly, N*s. */
	int32 DoubleOvers = 0;
	double MaxBellyHitNs = 0.0;
	/** Times a hit on the head took the legs from under the body, those by the speed it came at, and the largest hit on the head, N*s. */
	int32 Knockdowns = 0;
	int32 KnockdownsBySpeed = 0;
	double MaxHeadHitNs = 0.0;
	/** L2: knees that gave to a blow from behind, such blows that felled the body; FR-46: kicks that swept a loaded lower leg. */
	int32 KneeGives = 0;
	int32 KneeFells = 0;
	int32 SweepFells = 0;
	/** The fastest a thing came at each lower leg, and at the head of an upright body, m/s. */
	double LegComesMaxMps[2] = { 0.0, 0.0 };
	double HeadComesMaxMps = 0.0;
	/** The largest weight torque a joint has had, and the largest change of one from one frame to the next, with its joint and time. */
	double WeightMaxNm = 0.0;
	double WeightStepMaxNm = 0.0;
	FName WeightStepBone;
	double WeightStepAtS = 0.0;
	/** Feet planted again under a standing body. */
	int32 ReplantCount = 0;
	/**
	 * Who subscribed to the telemetry (a run's runner; identities only, never followed). With nobody (a session), what only measures
	 * is not worked out: the covers' gaps, the lowerings' speeds, the elbow's gap, the get-up's shape, the series of fear and of the
	 * viewer, and the viewer beyond what the body decides on (Sense.ViewerCm). The records themselves (the covers', the lowerings',
	 * the offers', the drags') are kept in a session too: the cover and the offer write into their last record, and nothing that
	 * decides reads one (the offer's time told is its run's, Run.TellS).
	 * Kept whoever reads: the counters above, the events, the steps and the states (rings in a session, LogLimit), the commands'
	 * register (the session answers the player from it), the get-up's view (its attempts' starts are read by its own decisions) and
	 * the perception's (the face reads it).
	 */
	TArray<const void*, TInlineAllocator<2>> Readers;
	bool IsRead() const { return Readers.Num() > 0; }
};
