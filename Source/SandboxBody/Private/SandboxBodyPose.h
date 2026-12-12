#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * The pose the muscles are asked for (the controller's audit, point 9): the poses and the clip laid over each other by their shares, every
 * bone's turn written to the animation each tick (the breath, the flinch, the knees' fold, the held arm, the sides scaled), the idle
 * motion and its draws, the palms' axes and the fingers.
 */
class FSandboxBodyPose final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.pose"); }
	virtual bool IsActive() const override { return true; }

	/**
	 * Hands the pose of the tuning to the animation instance, which blends to it if it is new: over BlendS when its asker gives one (the
	 * protective pose, the lying body's settle; AQ-12), else over the state's blend.
	 */
	void ApplyPose(double BlendS = -1.0);
	/** Works out the turns added on top of the pose this tick (the flinch's offset) and hands them over. */
	void UpdatePoseTurns();
	/** Chooses each hand's pose of the fingers by what the body does and hands it to the animation (poses.fingers.*). */
	void UpdateFingers(double DeltaTime);
	/** Turns of the arms' bones made larger or smaller by their side's factor; a factor of 1 leaves a turn as it is, to the bit. */
	void ScaleSideTurns(TArray<FSandboxPoseTurn>& Turns) const;
	/** Works out PalmLocal and HandAlongLocal from the reference skeleton, once. */
	void SetPalmAxes();
	/**
	 * A fall that does not happen: the body is not upright, touches nothing of the world and does not come down
	 * (thresholds.held_*). It is held up, by a hand or a hook, and hangs in its stance's pose instead of the pose of
	 * a fall, until it touches something or comes down again. bWorldTouched is set by contact events with anything
	 * that does not move under physics, since the last tick.
	 */
	void UpdateHeld(double DeltaTime);
	void UpdateIdle(double DeltaTime);
	/** A draw of the run's chance for Purpose, or without a seed the golden ratio's sequence by Count, which it moves on. */
	double IdleDraw(FSandboxChance::EPurpose Purpose, int32& Count);

private:
	/** R6, breath (behaviour.breath): how much of the breath is on (0 to 1), where in a breath the body is (radians), when it last moved on. */
	double BreathWeight = 0.0;
	double BreathLastS = -1.0;
	/** C18 (behaviour.breath_still_s): how long no part of the lying body has moved more than breath_still_cm from where it was when it last did (BreathStillAt), and whether it has been for long enough since it lay down. */
	double BreathStillForS = 0.0;
	double BreathStillLastS = -1.0;
	TArray<FVector> BreathStillAt;
	bool bBreathStillMet = false;
	double BreathDepth = 0.0;
	/** What behaviour.breath_effort_depth adds to the breath's depth now: its share of the fall's effort, kept as the breath goes. */
	double BreathEffortDepthNow = 0.0;
	/** L1 (behaviour.breath_front): the share of the breath that is the front's pose now (0 to 1), following how the body lies. */
	double BreathFrontShare = 0.0;
	/** Decision 204: the share of the breath that is poses.breath_sit (0 to 1). */
	double BreathSitShare = 0.0;
	/** Whether the animation instance holds turns from an earlier tick. */
	bool bPoseTurnsSet = false;
	/** balance.arm_blend_by_lift: the lying body's front taken as up, held through a band about its side (UpdatePoseTurns). */
	bool bArmLiftFrontUp = true;
	double FingerShare[2][4] = { { 0.0, 0.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0, 0.0 } };
	bool bFingersSet = false;
	double HeldWatchS = 0.0;
	double HeldLowestCm = 0.0;
	double FlinchPoseWeightNow = 0.0;
	/** Decision 441 (reactions.knee_give_bend_deg): the knee's fold as shown, its rise held to the fold's pace, and when it was last shown. */
	double KneeFoldShown[2] = { 0.0, 0.0 };
	double KneeFoldAtS = -1.0;
	bool bPalmAxesSet = false;
};
