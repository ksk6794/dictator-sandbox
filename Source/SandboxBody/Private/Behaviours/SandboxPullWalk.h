#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxWalkSpec.h"

/**
 * R4, the legs that follow a pull (balance.pull_walk): a standing body that a hold pulls along the floor is led through the recorded
 * walk of the pull's way, its pace by the held point's speed, through a recorded stop once the hand lets go or turns, and given to
 * its own legs at once when the hand stops and holds on. Since when the pull has been enough and by which hold (tracked whatever
 * the body does, a walk's stop included), the held point's smoothed velocity (before the walk: the way the hand goes), the hold's
 * smoothed pull along the floor, and for a walk under way its way, the way's direction on the floor, whether it has been left for
 * its stop, and for how long each of the three things that end it has lasted. The lead itself is a clip's lead as a scenario's
 * (SetClipPose), with the own lead's values (balance.own_lead_*).
 */
struct FSandboxPullWalkRun
{
	bool bActive = false;
	bool bStopping = false;
	int32 Way = INDEX_NONE;
	FVector2D Dir = FVector2D::ZeroVector;
	double SinceS = -1.0;
	FName Holder;
	FName Bone;
	FVector2D HoldLast = FVector2D::ZeroVector;
	FVector2D HoldVel = FVector2D::ZeroVector;
	/** The held point's height last and its speed up, smoothed as HoldVel. */
	double HoldUpLast = 0.0;
	double HoldVelUp = 0.0;
	FVector2D FeltN = FVector2D::ZeroVector;
	/** The start's key as the lead has it; the time in the stop the walk was left for from which it only stands: the lead is let go then. */
	FString StartPath;
	double StopStandsS = 0.0;
	/** The clip's rate of late, smoothed over half a second (0: not yet known): the pace its stop is walked at. */
	double Pace = 0.0;
	double BackS = 0.0;
	double SlowS = 0.0;
	double AsideS = 0.0;
	/** Decision 434 (balance.pull_walk_turn): what is left of the turned walk's turn, degrees (positive to the left), and its rate per second of the clip's own time. */
	double TurnLeftDeg = 0.0;
	double TurnDegPerS = 0.0;
	/** Decision 434: the walk is a turned walk (the body faces the hand it walks after). */
	bool bTurned = false;
	/** Decision 434: the stop is a turned walk's behind a hand that stopped and holds on: no pull leads it anew. */
	bool bHeldStop = false;
	/** Decision 480: when this walk began from a body that stood (not led on from another walk or its stop), s; -1: it did not. */
	double BegunFromStandS = -1.0;
	/** Decision 481: the turned walk's stop is past the hand that holds on and sets its foot in the air down. */
	bool bPastHeld = false;
	/** balance.push_walk_first_step: a blow's walk let go on its start at StopStandsS. */
	bool bPushFirst = false;
	/** balance.push_walk: this walk walks a blow off (StartPushWalk); the contact that brought it is spared while it leads. */
	bool bPushWalk = false;
};

/**
 * R4's pull walk (balance.pull_walk, decisions 432, 434, 436, 442, 450, 480 and 481): a standing body that a hold pulls along the
 * floor is led through the recorded walk of the pull's way, turned after the hand where decision 434 has it, through its recorded stop.
 * The lead itself is the controller's clip lead (SetClipPose), with the own lead's values. Made always: the lead, the carry and the
 * held arms read its run, and its switch decides inside, as before.
 */
class FSandboxPullWalk final : public FSandboxBodyBehaviour
{
	SANDBOX_BODY_FRIENDS

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("balance.pull_walk"); }
	virtual bool IsActive() const override { return Run.bActive; }
	virtual void Tick(double DeltaTime) override {}

	const FSandboxPullWalkRun& State() const { return Run; }

	/**
	 * AQ-14: how taut the pull along the walk is, 0 at balance.pull_walk_taut_n to 1 at pull_walk_full_n (with no span between them, all or
	 * nothing at taut_n).
	 */
	static double TautShare(double AlongN, double TautN, double FullN)
	{
		const double Span = FullN - TautN;
		return Span > 0.0 ? FMath::Clamp((AlongN - TautN) / Span, 0.0, 1.0) : (AlongN >= TautN ? 1.0 : 0.0);
	}
	/** The walk's pace: the hand's speed along it against the clip's own, and a catch-up by how taut the pull is, within the rates' bounds. */
	static double WalkRate(double AlongCmPerS, double WaySpeedMps, double CatchUp, double Taut, double RateMin, double RateMax)
	{
		return FMath::Clamp(AlongCmPerS / FMath::Max(WaySpeedMps * 100.0, 1.0) + CatchUp * Taut, RateMin, RateMax);
	}

private:
	/** Decision 434: the lead's frame turned about the clip's pelvis by what is due of a turned walk's turn this tick. */
	void TurnLead(double DeltaTime);
	void Update(double DeltaTime);
	/** Leaves a pull's walk for its recorded stop at the next join. */
	void Stop(const TCHAR* Why);
	/** R4 (balance.push_walk): a blow that asks for a step walked off through the recorded walk of its way; whether it began. */
	bool StartPushWalk();
	bool ReadSpec();

	FSandboxPullWalkRun Run;
	FSandboxWalkSpec WalkSpec;
	bool bWalkSpecTried = false;
	bool bWalkSpecRead = false;
};
