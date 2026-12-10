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
