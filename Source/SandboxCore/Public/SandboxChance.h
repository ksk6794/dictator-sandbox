#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

/**
 * Chance with a seed (R10, step 2; N9's items 1 and 2 brought forward, docs/active-ragdoll.md, R10, "Chance with a seed"). One stream
 * per purpose, made from the run's seed and the purpose's index, drawn only when a choice is made: the same seed draws the same, and
 * a purpose's draws do not move when another purpose draws. Seed 0 draws nothing: every choice takes the fixed answer its caller
 * gives (N9's meaning of 0, no variation). No noise is added anywhere by this: a draw chooses between answers the owner named, and
 * what each does is the physics'. Pure arithmetic; it never reads a clock.
 */
class SANDBOXCORE_API FSandboxChance
{
public:
	/** What a draw is for. Each has a stream of its own; a new purpose is added at the end, so that older ones keep their streams. */
	enum class EPurpose : uint8
	{
		/** R10, step 7: whether the body struggles in a drag (behaviour.struggle_chance). */
		Struggle,
		/** R10, step 7: an attempt's vigour (behaviour.struggle_vigour_min to 1). */
		Vigour,
		/**
		 * F11 of docs/face.md: the pause before the face's next blink (face.blink_min_s to face.blink_max_s). Drawn by the face's
		 * own object (FSandboxFaceLife), never by the body's: a face draws nothing of the body's.
		 */
		Blink,
		/**
		 * F11 of docs/face.md, step 2: the eyes' small moves, the pause before each and where it goes (face.dart_*). The face's own
		 * object's, as the blink's.
		 */
		Dart,
		/**
		 * Audit 10 (life.idle_look): a calm standing body's looks about the room, the pause before each, where it goes and how long
		 * it stays. With seed 0 the body's controller gives a fixed sequence that does not repeat, so a run without a seed shows it too.
		 */
		IdleLook,
		/** Audit 10 (life.idle_shift): a calm standing body's shifts of its weight, the pause before each and how far. As IdleLook. */
		IdleShift,
		/**
		 * Audit 10 (life.vary): how large and how quick a standing body's answer to a hit is, drawn anew at every hit that makes it
		 * flinch: the flinch's size, each arm's share of the flinch's and the balancing poses, the look's and the palm's delay and
		 * hold. With seed 0 nothing varies (every factor is 1).
		 */
		Vary,
		/**
		 * Audit 10 (life.lie_rest): which way round a lying body settles (the pose as written or its mirror image). With seed 0 the
		 * body's controller gives a fixed sequence, as for IdleLook.
		 */
		LieRest,
		/**
		 * Audit 10 (life.fall_step): which leg a body that falls backward or forward throws out as the step that fails. With seed 0
		 * the body's controller gives a fixed sequence, as for IdleLook.
		 */
		FallStep,
		/**
		 * Audit 10 (life.arm_pull): when a standing body pulls at an arm a hand holds, for how long, and the rest between. With seed 0
		 * the body's controller gives a fixed sequence, as for IdleLook.
		 */
		ArmPull,
		/**
		 * Audit 10 (life.hurt_trunk): which hand goes to a struck chest's middle. A stream of its own: drawn from Vary's, a hit on
		 * the chest moved the variation of every later hit (the second reading of the night's diff).
		 */
		HurtTrunk,
		/**
		 * Decision 435 (life.cover_peek): when a covered body that stays down afraid peeks at the player. With seed 0 the body's
		 * controller gives a fixed sequence, as for IdleLook.
		 */
		CoverPeek,
		/** Decision 448 (life.prone_turn): the side a body on its front turns its face to, when its head is turned to neither. */
		ProneTurn,
		Count
	};

	/** One draw, for result files: its purpose, the stream's draw number, the value drawn (in [0, 1)). */
	struct FDraw
	{
		EPurpose Purpose = EPurpose::Struggle;
		int32 Index = 0;
		double Value = 0.0;
	};

	/** Starts every stream again from this seed; 0 draws nothing. */
	void Reset(int32 InSeed);
	int32 GetSeed() const { return Seed; }

	/** A value in [0, 1) from the purpose's stream; with seed 0, FixedAnswer, and nothing is drawn or kept. */
	double Draw(EPurpose Purpose, double FixedAnswer);
	/** Whether a choice of the given chance comes out yes: a draw below Chance; with seed 0, bFixedAnswer. */
	bool Choose(EPurpose Purpose, double Chance, bool bFixedAnswer);

	const TArray<FDraw>& GetDraws() const { return Draws; }
	static const TCHAR* PurposeName(EPurpose Purpose);
	/** The seed a purpose's stream starts from, for a run's seed: the same pair always gives the same. */
	static int32 StreamSeed(int32 RunSeed, EPurpose Purpose);

private:
	int32 Seed = 0;
	FRandomStream Streams[static_cast<int32>(EPurpose::Count)];
	int32 DrawCount[static_cast<int32>(EPurpose::Count)] = {};
	TArray<FDraw> Draws;
};
