#include "SandboxFaceReact.h"

namespace
{
	// Fixed: how fast a face changes. A hit is on the face within a frame or two of pain's own rise, fright at the start of a
	// fall a little slower, effort comes with the get-up's first move, and a face goes calm over about half a second. Named
	// here and not in the tuning files until someone needs to change one (decision 261).
	constexpr double PainRiseS = 0.08;
	constexpr double FrightRiseS = 0.15;
	constexpr double WinceRiseS = 0.1;
	constexpr double EffortRiseS = 0.4;
	constexpr double CalmS = 0.6;
	constexpr double ShutS = 0.06;
	constexpr double OpenS = 0.2;
	// Fixed: a wince before a blow is half of pain; the blow itself brings the rest.
	constexpr double WinceShare = 0.5;
}

void FSandboxFaceReact::Reset(const FSandboxFaceReactTuning& InTuning)
{
	Tuning = InTuning;
	State = ESandboxFaceBodyState::Upright;
	PainUntilS = -1.0;
	PainShare = 0.0;
	WinceUntilS = -1.0;
	ShutUntilS = -1.0;
	Emotion = TEXT("none");
	EmotionShare = 0.0;
	bShut = false;
}

void FSandboxFaceReact::TellHit(double TimeS, double ImpulseNs)
{
	if (!IsOn())
	{
		return;
	}
	// The blow that was seen coming has landed, hard or not: the wince is over, and the eyes stay shut for a blow's moment.
	const bool bWinced = TimeS < WinceUntilS;
	WinceUntilS = -1.0;
	if (ImpulseNs < Tuning.PainFromNs)
	{
		if (bWinced)
		{
			ShutUntilS = FMath::Max(ShutUntilS, TimeS + Tuning.BlowShutS);
		}
		return;
	}
	const double Span = Tuning.PainFullNs - Tuning.PainFromNs;
	const double Hard = Span > 0.0 ? FMath::Clamp((ImpulseNs - Tuning.PainFromNs) / Span, 0.0, 1.0) : 1.0;
	const double Share = FMath::Lerp(Tuning.PainLeast, 1.0, Hard);
	// A second hit while the first still hurts: the stronger of the two, and whichever lasts longer.
	PainShare = TimeS < PainUntilS ? FMath::Max(PainShare, Share) : Share;
	PainUntilS = FMath::Max(PainUntilS, TimeS + Tuning.PainHoldS * FMath::Lerp(0.5, 1.0, Hard));
	ShutUntilS = FMath::Max(ShutUntilS, TimeS + Tuning.BlowShutS);
}

void FSandboxFaceReact::TellState(double TimeS, ESandboxFaceBodyState InState)
{
	State = InState;
}

void FSandboxFaceReact::TellThreat(double TimeS)
{
	if (!IsOn())
	{
		return;
	}
	WinceUntilS = TimeS + Tuning.WinceS;
}

void FSandboxFaceReact::Advance(double TimeS, TArray<FAsk>& OutAsks)
{
	if (!IsOn())
	{
		return;
	}
	const double All = FMath::Min(Tuning.React, 1.0);
	FAsk Wanted;
	Wanted.Layer = TEXT("emotion");
	Wanted.Name = TEXT("none");
	Wanted.Share = 0.0;
	// Pain lets go slowly; anything else goes calm at the usual pace.
	Wanted.BlendS = Emotion == TEXT("pain") ? Tuning.PainFadeS : CalmS;
	Wanted.Why = TEXT("calm");
	if (TimeS < PainUntilS)
	{
		Wanted.Name = TEXT("pain");
		Wanted.Share = PainShare * All;
		Wanted.BlendS = PainRiseS;
		Wanted.Why = TEXT("hit");
	}
	else if (State == ESandboxFaceBodyState::Falling)
	{
		Wanted.Name = TEXT("fright");
		Wanted.Share = All;
		Wanted.BlendS = FrightRiseS;
		Wanted.Why = TEXT("falling");
	}
	else if (TimeS < WinceUntilS)
	{
		Wanted.Name = TEXT("pain");
		Wanted.Share = WinceShare * All;
		Wanted.BlendS = WinceRiseS;
		Wanted.Why = TEXT("blow seen");
	}
	else if (State == ESandboxFaceBodyState::GettingUp && Tuning.Effort > 0.0)
	{
		Wanted.Name = TEXT("effort");
		Wanted.Share = FMath::Min(Tuning.Effort, 1.0) * All;
		Wanted.BlendS = EffortRiseS;
		Wanted.Why = TEXT("get-up");
	}
	if (Wanted.Name != Emotion || !FMath::IsNearlyEqual(Wanted.Share, EmotionShare, 1.0e-6))
	{
		Emotion = Wanted.Name;
		EmotionShare = Wanted.Share;
		OutAsks.Add(Wanted);
	}
	const bool bWantShut = TimeS < ShutUntilS || TimeS < WinceUntilS;
	if (bWantShut != bShut)
	{
		bShut = bWantShut;
		FAsk Lids;
		Lids.Layer = TEXT("blink");
		Lids.Name = bWantShut ? TEXT("shut") : TEXT("none");
		Lids.Share = bWantShut ? All : 0.0;
		Lids.BlendS = bWantShut ? ShutS : OpenS;
		Lids.Why = bWantShut ? (TimeS < WinceUntilS ? TEXT("blow seen") : TEXT("hit")) : TEXT("open");
		OutAsks.Add(Lids);
	}
}
