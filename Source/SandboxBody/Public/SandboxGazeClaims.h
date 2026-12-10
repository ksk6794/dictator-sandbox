#pragma once

#include "CoreMinimal.h"

/**
 * The arbiter of the gaze (AQ-12): several users turn the head toward something (N5's perceiving gaze, the look at a blow, the watch
 * of a lying body, the look about, the look at a hand that holds or a place pressed, the prone body's face turned to a side). Each
 * asks, in a tick, for the turn it wants as the gaze's goal (yaw and pitch in degrees, bounded by the asker); the asker of the highest
 * priority (the lowest number of ESandboxGazeUser) has the gaze, and the gaze is stepped once a tick toward its goal, or back to rest
 * when nobody asks. A user may also hold the gaze without a goal (the perceiving gaze that saw nothing to look at this tick, as
 * before: the head then is not stepped at all).
 *
 * Pure arithmetic; it never reads a clock and touches no body.
 */
enum class ESandboxGazeUser : uint8
{
	/** N5's gaze (perception.gaze): threats, things that move, a hold felt. Over every other, as each of them gave way to it. */
	Perception,
	/** R5's look at who struck (behaviour.look_at_blow), and the stir's glance at where a blow came from (life.stir). */
	Blow,
	/** R6's watch of the player by a body that lies (behaviour.watch_lying). */
	Watch,
	/** Audit 10's look about of a calm body (life.idle_look). */
	IdleLook,
	/** Audit 10's look at the hand that holds the body and at whose it is, or at what presses it (life.hold_look, life.press_look). */
	HoldLook,
	/** Decision 448's face of a prone body turned to a side (life.prone_turn). */
	ProneTurn,
	Count,
	None = 255
};

class FSandboxGazeClaims
{
public:
	/** This tick's asks begin: the last tick's are forgotten (a user asks again every tick it wants the gaze). */
	void BeginTick()
	{
		Holding = ESandboxGazeUser::None;
		bHasGoal = false;
		GoalYawDeg = 0.0;
		GoalPitchDeg = 0.0;
	}

	/** A user asks for the gaze with a goal; it takes the gaze if nobody of a higher priority holds it. */
	void Ask(ESandboxGazeUser User, double YawDeg, double PitchDeg)
	{
		if (WouldHold(User))
		{
			Holding = User;
			bHasGoal = true;
			GoalYawDeg = YawDeg;
			GoalPitchDeg = PitchDeg;
		}
	}

	/** A user holds the gaze with no goal of its own this tick (the head is then left as it is); an earlier goal of its own is kept. */
	void Hold(ESandboxGazeUser User)
	{
		if (Holding == User)
		{
			return;
		}
		if (WouldHold(User))
		{
			Holding = User;
			bHasGoal = false;
		}
	}

	/** Whether the user would have the gaze if it asked: nobody of a higher priority has asked for it in this tick. */
	bool WouldHold(ESandboxGazeUser User) const
	{
		return Holding == ESandboxGazeUser::None || static_cast<uint8>(User) < static_cast<uint8>(Holding);
	}

	/** Who has the gaze this tick (None: nobody asked, the head goes back to rest). */
	ESandboxGazeUser Holder() const { return Holding; }

	/** Whether the holder gave a goal, and the goal. */
	bool HasGoal() const { return bHasGoal; }
	double YawDeg() const { return GoalYawDeg; }
	double PitchDeg() const { return GoalPitchDeg; }

private:
	ESandboxGazeUser Holding = ESandboxGazeUser::None;
	bool bHasGoal = false;
	double GoalYawDeg = 0.0;
	double GoalPitchDeg = 0.0;
};

/** AQ-14: the looks' own decisions, as arithmetic on what the controller measured (each asks the arbiter above for the gaze). */
struct FSandboxLooks
{
	/** R6 and R10 (behaviour.watch_lying): a body that has lain for watch_lying_after_s, not posed from outside, watches the player. */
	static bool WatchesLying(bool bOn, bool bLying, double LainS, double AfterS, bool bPosedFromOutside)
	{
		return bOn && bLying && LainS >= AfterS && !bPosedFromOutside;
	}
	/** Audit 10 (life.hold_look): held for HeldS past its delay, at the hand for hold_look_s, then at whose it is for hold_look_away_s, by turns. */
	static bool HoldLookAtHand(double HeldS, double AtHandS, double AwayS) { return FMath::Fmod(HeldS, AtHandS + AwayS) < AtHandS; }
	/**
	 * Decision 448 (life.prone_turn): on its front, the trunk's front (its z) within about 37 degrees of straight down, and once turned kept to
	 * about 27 degrees further, so that a body on the edge does not turn and return by turns.
	 */
	static bool IsProne(double FrontZ, bool bTurned)
	{
		constexpr double ProneZ = -0.6;
		constexpr double ProneKeepZ = -0.45;
		return FrontZ <= (bTurned ? ProneKeepZ : ProneZ);
	}
	/** The side a head already turned past 2 degrees keeps (+1 left, -1 right), or 0: the side is drawn. */
	static int32 ProneSideKept(double YawDeg)
	{
		constexpr double TurnedDeg = 2.0;
		return YawDeg > TurnedDeg ? 1 : YawDeg < -TurnedDeg ? -1 : 0;
	}
	/** The turn toward the side's goal, at most StepDeg this tick. */
	static double ProneTurnStep(double YawDeg, double GoalDeg, double StepDeg) { return YawDeg + FMath::Clamp(GoalDeg - YawDeg, -StepDeg, StepDeg); }
};
