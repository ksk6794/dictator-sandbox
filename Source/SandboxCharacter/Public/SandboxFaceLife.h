#pragma once

#include "CoreMinimal.h"
#include "SandboxChance.h"

/** What the face does by itself (F11 of docs/face.md), the tuning's face.blink*: read when the face is made. */
struct FSandboxFaceLifeTuning
{
	/** The share of a blink that reaches the lids; 0: the face never blinks and nothing is drawn. */
	double Blink = 0.0;
	/** The pause between the end of one blink and the start of the next, s: drawn between these two. */
	double BlinkMinS = 0.0;
	double BlinkMaxS = 0.0;
	/** A blink: the lids come down over this long, stay shut this long, and go up over this long, s. */
	double BlinkCloseS = 0.0;
	double BlinkHoldS = 0.0;
	double BlinkOpenS = 0.0;
	/**
	 * Step 2, the eyes look: the share by which they turn to a thing, how fast they turn (deg/s), and how far from straight ahead
	 * to a side and up or down (deg); a viewer is looked at within GazeViewerCm of the head (the component asks the body).
	 */
	double Gaze = 0.0;
	double GazeSpeedDps = 0.0;
	double GazeMaxYawDeg = 0.0;
	double GazeMaxPitchDeg = 0.0;
	double GazeViewerCm = 0.0;
	/** The share by which each eye is turned up by what its pupil points below its joint's look (the component measures it). */
	double PupilAim = 0.0;
	/**
	 * Decision 428, the lids follow an eye turned up over its rest: the share, the turn (deg) at which the values after it are
	 * reached, and at that turn the upper lid's raise (both eyes), the widening and the lower lid's raise (the left eye, the right).
	 */
	double LidFollow = 0.0;
	double LidFollowDeg = 0.0;
	double LidFollowUpper = 0.0;
	double LidFollowWiden[2] = {0.0, 0.0};
	double LidFollowLower[2] = {0.0, 0.0};
	/** The eyes' small moves: their share, the pause between two (drawn between these, s) and how far to a side one goes (deg). */
	double Darts = 0.0;
	double DartMinS = 0.0;
	double DartMaxS = 0.0;
	double DartDeg = 0.0;
};

/**
 * Where the eyes are turned from straight ahead of the face, degrees: to the person's left, up, and how far each eye is turned
 * toward the nose for a thing that is near.
 */
struct FSandboxEyeLook
{
	double YawDeg = 0.0;
	double PitchDeg = 0.0;
	double VergeDeg = 0.0;
};

/** What an eye's lids add to the rig's raw controls as they follow the eye (decision 428), each 0 to 1. */
struct FSandboxLidFollow
{
	double Upper = 0.0;
	double Widen = 0.0;
	double Lower = 0.0;
};

/**
 * The face's own life as arithmetic (F11 of docs/face.md): when it blinks and how far the lids are down at a time. The pauses
 * are drawn from a stream of its own by the run's seed (FSandboxChance, the purpose Blink): the same seed blinks at the same
 * times, and no draw of the body's moves, since the body's chance is another object. Seed 0 draws nothing and every pause is
 * the middle of its range. It reads no clock and knows no rig: the component adds what it gives to the blink's two controls.
 */
class SANDBOXCHARACTER_API FSandboxFaceLife
{
public:
	/** Starts again from time 0 with this seed and tuning: the first blink comes one pause after the start. */
	void Reset(int32 InSeed, const FSandboxFaceLifeTuning& InTuning);

	/**
	 * How far a blink has the lids down at a time, 0 to the tuning's share: up slow, fast, slow over the close, held, and down
	 * again over the open. Times are asked in order; a time before the last one asked gives what that one gave.
	 */
	double BlinkAt(double TimeS);

	/**
	 * How far an eyeball's pupil points below the way its joint looks, deg: the eyeball's points and those round its pupil, all in
	 * the joint's frame (z the look, x the person's left, y down). The eyeball is a sphere with the cornea on it: the sphere's
	 * centre is fitted to all the points, and the pupil's way is from it to the middle of the points round the pupil. False
	 * when there are too few points or they lie on no sphere.
	 */
	static bool PupilDownDeg(TConstArrayView<FVector> Eyeball, TConstArrayView<FVector> RoundPupil, double& OutDownDeg);

	/**
	 * Decision 428: what the lids of an eye (0 the left, 1 the right) add as the eye is turned up over its rest by UpDeg: in
	 * proportion to the turn, the tuning's values at its LidFollowDeg and more of them past it, each within 0 to 1; nothing at
	 * the rest or under it; and only the share Open of it (1 an open eye under a brow at rest, 0 one a blink has shut or
	 * whose brow is raised all the way), so that a lid that comes down is not held up and one a brow has lifted is not
	 * lifted twice.
	 */
	static FSandboxLidFollow LidFollow(const FSandboxFaceLifeTuning& Tuning, int32 Eye, double UpDeg, double Open);

	/** Whether the eyes do anything by themselves: without, LookAt is not to be asked and no look control is touched. */
	bool HasEyes() const { return Tuning.Gaze > 0.0 || Tuning.Darts > 0.0; }

	/**
	 * Where the eyes are turned at a time (step 2). Base is where the pose has them without this (the rest, a key); with a target
	 * they go to it by the gaze's share, no further than the gaze's bounds; a small move drawn by the seed is added (none with
	 * seed 0); and they get there at the gaze's speed, in a straight line. The first time asked they are at Base. Times are asked
	 * in order; a time before the last one asked gives what that one gave.
	 */
	FSandboxEyeLook LookAt(double TimeS, const FSandboxEyeLook& Base, bool bTarget, const FSandboxEyeLook& Target);

	/** How many small moves the eyes have made. */
	int32 GetDarts() const { return DartCount; }

	/** When each blink so far began, s. */
	const TArray<double>& GetBlinkStarts() const { return BlinkStarts; }
	const FSandboxFaceLifeTuning& GetTuning() const { return Tuning; }
	int32 GetSeed() const { return Chance.GetSeed(); }

private:
	/** The start of the blink that follows one ended at EndS (the start of time, for the first): a pause later. */
	double NextStart(double EndS);
	double BlinkLength() const { return Tuning.BlinkCloseS + Tuning.BlinkHoldS + Tuning.BlinkOpenS; }

	FSandboxFaceLifeTuning Tuning;
	FSandboxChance Chance;
	TArray<double> BlinkStarts;
	/** The blink that is under way or to come. */
	double StartS = 0.0;
	double LastTimeS = 0.0;
	double LastValue = 0.0;

	/** The pause before the next small move. */
	double DartPause();
	bool bLooked = false;
	FSandboxEyeLook Look;
	double LookTimeS = 0.0;
	/** The small move in force, and when the next one comes. */
	double DartYawDeg = 0.0;
	double DartPitchDeg = 0.0;
	double NextDartS = 0.0;
	int32 DartCount = 0;
};
