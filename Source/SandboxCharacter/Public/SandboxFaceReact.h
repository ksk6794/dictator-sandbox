#pragma once

#include "CoreMinimal.h"

/** How the face answers what happens to the body (F12 of docs/face.md), the tuning's face.react and what follows it. */
struct FSandboxFaceReactTuning
{
	/** The share of every answer that reaches the face; 0: the face listens to nothing. */
	double React = 0.0;
	/**
	 * Pain at a hit: from an impulse of PainFromNs, with the share PainLeast, to all of it at PainFullNs; held PainHoldS at all
	 * of it (half that long at the least) and let go over PainFadeS. N*s, share, s.
	 */
	double PainFromNs = 0.0;
	double PainFullNs = 0.0;
	double PainLeast = 0.0;
	double PainHoldS = 0.0;
	double PainFadeS = 0.0;
	/** The eyes are shut this long at such a hit, s. */
	double BlowShutS = 0.0;
	/** A blow seen coming: the face winces with its eyes shut for this long, or until the blow lands, s. */
	double WinceS = 0.0;
	/** The share of effort on the face while the body gets up. */
	double Effort = 0.0;
};

/** What the body is doing, as far as its face cares. */
enum class ESandboxFaceBodyState : uint8
{
	Upright,
	Falling,
	Lying,
	GettingUp
};

/**
 * The face by the body's state, as arithmetic (F12 of docs/face.md, FR-23): told of a hit, of a change of the body's state and
 * of a blow seen coming, it says which named expression each of two layers is to show now. The emotion: pain while a hit's
 * pain lasts, by the hit's impulse; else fright while the body falls; else a wince before a blow seen coming; else effort
 * while it gets up; else nothing, calm. The blink: shut for a moment at a hit and through a wince. It knows no rig and no
 * body: the component tells it and carries its asks to the face's layers. Times are told and asked in order.
 */
class SANDBOXCHARACTER_API FSandboxFaceReact
{
public:
	/** One ask of the face's layers: an expression's name ("none" empties the layer), its layer, the share of it, how long the change takes, and why. */
	struct FAsk
	{
		FString Name;
		FString Layer;
		double Share = 1.0;
		double BlendS = 0.0;
		FString Why;
	};

	/** Starts again: an upright body that nothing has happened to. */
	void Reset(const FSandboxFaceReactTuning& InTuning);
	bool IsOn() const { return Tuning.React > 0.0; }
	const FSandboxFaceReactTuning& GetTuning() const { return Tuning; }

	/** A hit of this impulse, N*s; one under the tuning's least is nothing to the face, but ends a wince: the blow has landed. */
	void TellHit(double TimeS, double ImpulseNs);
	void TellState(double TimeS, ESandboxFaceBodyState InState);
	/** A blow is seen coming. */
	void TellThreat(double TimeS);

	/** The asks that what was told makes due by this time, in order: only what differs from what a layer was last asked. */
	void Advance(double TimeS, TArray<FAsk>& OutAsks);

private:
	FSandboxFaceReactTuning Tuning;
	ESandboxFaceBodyState State = ESandboxFaceBodyState::Upright;
	double PainUntilS = -1.0;
	double PainShare = 0.0;
	double WinceUntilS = -1.0;
	/** The eyes are shut until this at a hit; a wince shuts them for as long as it lasts. */
	double ShutUntilS = -1.0;
	/** What each layer was last asked for. */
	FString Emotion = TEXT("none");
	double EmotionShare = 0.0;
	bool bShut = false;
};
