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
};

/**
 * The face's own life as arithmetic (F11 of docs/face.md): when it blinks and how far the lids are down at a time. The pauses
 * are drawn from a stream of its own by the run's seed (FSandboxChance, the purpose Blink): the same seed blinks at the same
 * times, and no draw of the body's moves, since the body's chance is another object. Seed 0 draws nothing and every pause is
 * the middle of its range. It reads no clock and knows no rig: the component adds what it gives to the blink's two controls.
 */
class SANDBOXSCENARIO_API FSandboxFaceLife
{
public:
	/** Starts again from time 0 with this seed and tuning: the first blink comes one pause after the start. */
	void Reset(int32 InSeed, const FSandboxFaceLifeTuning& InTuning);

	/**
	 * How far a blink has the lids down at a time, 0 to the tuning's share: up slow, fast, slow over the close, held, and down
	 * again over the open. Times are asked in order; a time before the last one asked gives what that one gave.
	 */
	double BlinkAt(double TimeS);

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
};
