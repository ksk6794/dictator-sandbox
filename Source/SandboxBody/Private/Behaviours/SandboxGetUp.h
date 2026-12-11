#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxBodyController.h"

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
struct FSandboxGetUpRun
{
	FString Path;
	/** FR-63 (decision 146): this attempt began over a surface, its feet on the floor (after its palms on a tabletop, decision 202). */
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
	/** When it was turned back (AQ-13: its record in BehaviourView.Lowerings is for whoever measures). */
	double LowerDecidedS = -1.0;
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

/**
 * The get-up (getup.*): an attempt begun (by a roll, a clip, or the table's palms), the roll onto the side or the front with the hand
 * laid for a turn (R2's step 9, decisions 384, 387, 389, 491 and 524), the clip begun and led to its end, and an attempt turned back
 * (R10's step 5). Its run is read by the carry, the tone and the other behaviours, so it is made always; whether the body may get up
 * at all, and the giving up, stay the controller's for now.
 */
class FSandboxGetUp final : public FSandboxBodyBehaviour
{
	SANDBOX_BODY_FRIENDS

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("getup"); }
	virtual bool IsActive() const override { return !Run.Path.IsEmpty() || Run.bRolling; }
	virtual void Tick(double DeltaTime) override {}

	const FSandboxGetUpRun& State() const { return Run; }
	/** A new attempt begins from nothing, as a roll's does (the table's palms begin one). */
	void BeginRun() { Run = FSandboxGetUpRun(); }
	/** The muscles have come up and the hit is over: the attempt is eased (the table's palms judge it while they hold). */
	void SetEased(bool bNow) { Run.bEased = bNow; }
	/** Decision 17: the attempt has been counted as led or not (the carry's aim counts it once). */
	void MarkLedCounted() { Run.bLedCounted = true; }
	/**
	 * The clip of a get-up chosen and begun (the matcher's or the rule's), as an attempt of its own (bNewAttempt: counted, the state
	 * entered) or after a roll within the attempt (the state as it is, the muscles as they have come up). False with a reason.
	 */
	bool StartClip(bool bNewAttempt, FString& OutError, bool bAfterTable = false);
	/**
	 * R10: turns a get-up under way back (behaviour.stay_down's afraid body, or give_hand told while it rose): the clip runs back to where
	 * the attempt began, led, and the attempt is then given up with Kind; in a roll, or with no way to lower, it is given up at once with
	 * AtOnceWhy. NearS is when what turned it back began (the player came near, the command was told). Kept in BehaviourView.Lowerings.
	 */
	void TurnBack(ESandboxGiveUp Kind, double NearS, const FString& AtOnceWhy);

	/** AQ-14: what holds a get-up back, as the controller measures it each tick (CanBeginGetUp). */
	struct FGate
	{
		/** getup.drag on, and how long ago the body was last dragged (below 0: never), against getup.drag_free_s. */
		bool bDragOn = false;
		double SinceDraggedS = -1.0;
		double DragFreeS = 0.0;
		/** It holds its face after a knockdown (behaviour.knockdown_face), for so much longer. */
		bool bFaceHeld = false;
		double FaceHeldForS = 0.0;
		/** A hand lies on a struck belly or chest, or is about to go to it (life.hurt_trunk_lying). */
		bool bTrunkHeld = false;
		/** behaviour.protect on, and how long the cover of a struck place lasts yet (0 or less: over). */
		bool bProtectOn = false;
		double CoverForS = 0.0;
		/** A leg struck waits to be covered. */
		bool bLegPending = false;
		/** A hand offered and not taken. */
		bool bOffering = false;
		/** The protective pose's muscles' share, still being let go. */
		double CoverShare = 0.0;
		/** behaviour.stay_down on, it wants to stay down, how long ago it stopped wanting to (below 0: never) against getup.rest_s, told to get up. */
		bool bStayDownOn = false;
		bool bStayDownWants = false;
		double SinceStayDownS = -1.0;
		double RestS = 0.0;
		bool bCommanded = false;
		/** For the reason only: the fear, and the player's distance. */
		double Fear = 0.0;
		double ViewerCm = 0.0;
	};
	/**
	 * AQ-14, decision 18 (getup.drag): dragged while held and pulled level with at least drag_force_n, or by two holds or more whose
	 * pull the pelvis follows at drag_mps or faster (one yielding arm's pull moves the pelvis too, and is no drag).
	 */
	static bool IsDragged(int32 Holds, double PullN, double AlongMps, double DragForceN, double DragMps)
	{
		return Holds > 0 && (PullN >= DragForceN || (Holds >= 2 && DragMps > 0.0 && AlongMps >= DragMps));
	}
	/** How a led get-up whose clip has stood or waited ends: on, given up held down, or given up for waiting. */
	enum class EStallEnd : uint8 { GoesOn, HeldDown, Waited };
	/** The clip stood longer than getup.stall_s (held down or crawling, or waiting), or waited longer than getup.wait_s in all (0: no bound). */
	static EStallEnd JudgeStall(double StallS, double StallLimitS, bool bHeldDown, double FreeWaitS, double WaitLimitS)
	{
		if (StallS > StallLimitS)
		{
			return bHeldDown ? EStallEnd::HeldDown : EStallEnd::Waited;
		}
		return WaitLimitS > 0.0 && FreeWaitS > WaitLimitS ? EStallEnd::Waited : EStallEnd::GoesOn;
	}
	/** Whether a get-up may begin, and if not why, first of the reasons that hold. */
	static bool CanBegin(const FGate& Gate, FString& OutWhy);

private:
	bool Begin(FString& OutError);
	/**
	 * R2, step 9 (getup.roll): how the body lies (FSandboxBodyProbe::LyingSide from its hip joints and trunk, read only); a roll begun
	 * as an attempt; and the roll followed every tick until it is done or its time is out, when the clip begins.
	 */
	bool ReadLyingSide(double& OutSideDeg, bool& bOutOnLeft, bool& bOutFacingDown) const;
	bool StartRoll(double SideDeg, bool bOnLeft, bool bFacingDown, FString& OutError);
	/** Decision 524 (getup.turn_away): whether something is beside the lying trunk on its left (or right) side. Reads only. */
	bool IsSideBlocked(bool bLeft) const;
	void TickRoll(double DeltaTime);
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
	void Update(double DeltaTime);

	FSandboxGetUpRun Run;
	/** Decision 387 (getup.turn_palm): the hands a turn onto the front has laid on the floor as supports, and where their wrists are held. */
	bool bTurnPalm[2] = { false, false };
	FVector TurnPalmCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** When the clip that follows the turn lets those hands go (getup.turn_palm_hold_s after it began). */
	double TurnPalmReleaseAtS = 0.0;
};
