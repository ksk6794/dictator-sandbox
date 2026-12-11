#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

struct FSandboxPoseTurn;

/**
 * R3 (docs/recon/r3_plan.md, items a to f): what one fall keeps, from its first sensed tick to its end. The way the catch is aimed
 * by (following the sensed way until it is held), the time to impact sensed at the start, each hand's first touch of the world and
 * its target in the chest's frame, whether the body curls and which side it turns to; and the shares of the head's turn, the sit and
 * the turn, which go out over the fall pose's blend after the fall.
 */
struct FSandboxFallRun
{
	bool bActive = false;
	double StartS = -1.0;
	double StartTimeToImpactS = -1.0;
	FVector2D Way = FVector2D::ZeroVector;
	bool bAimHeld = false;
	double TouchS[2] = { -1.0, -1.0 };
	bool bTouchFrame[2] = { false, false };
	bool bCatching[2] = { false, false };
	/** An arm whose catch was let go because the fall turned its way round: it does not catch again in this fall. */
	bool bCatchDropped[2] = { false, false };
	/** The way each arm's catch began with, and the way its elbow was sent (the mesh's space). */
	FVector2D CatchWay[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
	FVector CatchPole[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** Where each catching hand's target was last put (world), and whether its catch began blended by the joints. */
	FVector CatchPoint[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bCatchJoint[2] = { false, false };
	/** fall.catch_in_chest as each arm's catch began: its target is solved in the frame of the pose's chest until it is let go. */
	bool bCatchInChest[2] = { false, false };
	/** An arm being let go: its target still carried in the chest's frame until its weight is gone (a point left in the world while the
	 *  body went on moving turned the elbow's target over as it was let go). */
	bool bReleasing[2] = { false, false };
	double ReleaseWeight[2] = { 0.0, 0.0 };
	/** The arm the guard held as the fall began: not caught with in this fall (-1 none). */
	int32 SkipSide = -1;
	/** Whether the turn's fall goes forward (the twist the other way round from a fall backward). */
	bool bTurnForward = false;
	/** fall.catch_thing: the thing the trunk is about to meet, latched the first time the sweep sees it in this run. */
	bool bThing = false;
	/** fall.plain_falls: the plain fall was decided in the Falling state (a run begun at the sign decides it again there, once). */
	bool bPlainDecidedFalling = false;
	FVector ThingPointCm = FVector::ZeroVector;
	FVector ThingNormal = FVector::ZeroVector;
	/** fall.catch_thing: the arm reaches for the surface of the thing the trunk will meet (read only, for the log). */
	bool bCatchSurface[2] = { false, false };
	/** fall.plain_falls: this run is of a fall the owner left as it is (mostly backward as it began, or a knockdown by the head). */
	bool bPlainFall = false;
	/** C26, measured: hits felt and whether a hand held the body while an arm caught (read only); the last hit's time seen. */
	int32 HitsWhileCatching = 0;
	bool bHeldWhileCatching = false;
	double LastHitSeenS = -1.0;
	/** How many arms began a catch in this Falling state (read only). */
	int32 ArmsCaught = 0;
	FVector CatchLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** 1 toward the body's left, -1 its right, 0 no turn. */
	int32 TurnSide = 0;
	double Weights[4] = { 0.0, 0.0, 0.0, 0.0 };
	double HeadShare = 0.0;
	double SitShare = 0.0;
	/** fall.kneel: how much of the knees' bend under a body falling forward is on. */
	double KneelShare = 0.0;
	double TurnShare = 0.0;
	/**
	 * fall.crouch (the fourth window of 28 November 2026): a fall that follows an attempt given up to cover a struck place, as its run
	 * began; then the head, the sit and one arm's catch are on whatever R3's own switches say, the other arm stays in the cover, and
	 * poses.fall_crouch comes in over fall.crouch_blend_s (CrouchShare). The arm that props (-1 none).
	 */
	bool bCrouch = false;
	double CrouchShare = 0.0;
	int32 CrouchPropSide = -1;
	/** How much of the palm's turn each catching hand has (item f), eased in with the catch and out after it. */
	double PalmIn[2] = { 0.0, 0.0 };
	/** At each hand's first touch of the world in the fall: the angle between its palm and the floor's (0: flat on it); -1 none. */
	double PalmToFloorDeg[2] = { -1.0, -1.0 };
	double ElbowAtTouchDeg[2] = { -1.0, -1.0 };
	/**
	 * The arm's reach, measured (read only; 7 December 2026, C48's misses): each catching arm's wrist from its target, cm, as its
	 * catch began, the least while it reached, and as its reach ended (its own hand or the trunk met the world, or the catch was let
	 * go); and when it began and ended. -1 none. A catch begun again in the same fall keeps its first start.
	 */
	double ReachGapStartCm[2] = { -1.0, -1.0 };
	double ReachGapMinCm[2] = { -1.0, -1.0 };
	double ReachGapEndCm[2] = { -1.0, -1.0 };
	double ReachStartS[2] = { -1.0, -1.0 };
	double ReachEndS[2] = { -1.0, -1.0 };
	/** The catch's target's and the wrist's height (world z, cm) as the reach ended (read only). */
	double ReachTargetEndZ[2] = { 0.0, 0.0 };
	double ReachWristEndZ[2] = { 0.0, 0.0 };
	int32 Count = 0;
};

/**
 * R3 (fall.*): a fall's run, from its first sensed tick to its end: the catching arms placed (item b), the palms' turn (item f), the
 * head's turn, the sit and the turn (items c and e), fall.crouch's fall from a cover, and the arms' torque caps while catching. Made
 * always: the pose, the tone and the other users of the arms read it, and its switches decide inside, as before.
 */
class FSandboxFall final : public FSandboxBodyBehaviour
{
	SANDBOX_BODY_FRIENDS

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("fall"); }
	virtual bool IsActive() const override { return Run.bActive; }
	/** Begins, follows and ends a fall's run; places the catching arms. Before the tone (item a) and the turns (c, e). */
	virtual void Tick(double DeltaTime) override;
	void End();
	/** The turns R3 lays on the fall's pose (the head, the sit, the turn), added to Turns. */
	void AddTurns(TArray<FSandboxPoseTurn>& Turns) const;

	const FSandboxFallRun& State() const { return Run; }

	/**
	 * AQ-14 (life.fall_step): the step that fails begins at a fall's first tick: a fall from its feet, not one the run laid down or spawned
	 * in the air (entered at 0), nor a body held up, posed from outside or covered.
	 */
	static bool FallStepBegins(bool bOn, double EnteredS, bool bFromFeet, bool bHeldUp, bool bPosedFromOutside, bool bCovered)
	{
		return bOn && EnteredS > 0.0 && bFromFeet && !bHeldUp && !bPosedFromOutside && !bCovered;
	}
	/** It ends as the body lies, or once it is covered, held up or posed from outside. */
	static bool FallStepEnds(bool bFalling, bool bCovered, bool bHeldUp, bool bPosedFromOutside) { return !bFalling || bCovered || bHeldUp || bPosedFromOutside; }

private:
	/** Lets one catching arm go to the fall's pose over the fall pose's blend, by its joints' turns. */
	void ReleaseCatch(int32 Side, const FVector& Point);
	/**
	 * fall.crouch: the arm that props a fall from a crouch (0 left, 1 right), the other covering; -1 none, for a head's cover (both forearms
	 * on the head, C34) or without a cover in force. A leg's cover keeps the struck side's arm; otherwise the side the fall leans to
	 * props, and for a fall straight back or ahead the hand farther from the chest. Read only.
	 */
	int32 ChooseCrouchPropSide() const;

	FSandboxFallRun Run;
	/** The arms' torque caps while catching, a factor (1 otherwise: exact). */
	double ArmCapScale = 1.0;
};
