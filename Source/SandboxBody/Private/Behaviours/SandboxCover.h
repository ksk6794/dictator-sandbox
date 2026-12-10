#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxBodyController.h"

/**
 * R10, step 6 (behaviour.protect): the place covered after a hit on it, until when, and the leg's cover that waits for a hand on the
 * leg (behaviour.protect_held_leg); and the protective pose the body holds, with its muscles' share, its tiring (life.cover_tire) and
 * its peeks (decision 435), which the staying down asks for each tick (TickPose). A hit begins a cover where the controller feels
 * it. Made always: every user of the limbs reads it.
 */
class FSandboxCover final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("behaviour.protect"); }
	virtual bool IsActive() const override { return bPosed || PoseShare > 0.0 || bLegPending; }
	/** R10, step 5: a body that covers itself holds the pose with the protect_* muscles, in by its share; less tired, and less while it peeks. */
	virtual void ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const override;
	virtual void Tick(double DeltaTime) override {}

	/** The protective pose is asked for, its muscles' share (0 to 1), and until when a hit's cover lasts (below 0: none). */
	bool IsPosed() const { return bPosed; }
	double Share() const { return PoseShare; }
	double Until() const { return UntilS; }
	/** C34, read only: the gap from each side's forearm and hand to the place a hit's cover holds (the staying down calls it each tick). */
	void Measure();
	/**
	 * The protective pose, its tire and its peeks, each tick of the staying down, which says what it wants: the pose wished for
	 * (a command set aside only once heard), afraid with the player near, a command or an offer set aside and heard, and whether a
	 * command is heard later (behaviour.command_cover_react).
	 */
	void TickPose(double DeltaTime, bool bPoseWanted, bool bAfraidNear, bool bCommandAside, bool bOfferAside, bool bHeardLater);
	/**
	 * AQ-14: whether the protective pose is held: wanted to stay down, or covering a struck place after a hit, while the body is down (lying,
	 * or falling from an attempt given up afraid or to cover) and not held up.
	 */
	static bool HoldsPose(bool bPoseWanted, bool bCovering, bool bDownNow, bool bHeldUp) { return (bPoseWanted || bCovering) && bDownNow && !bHeldUp; }
	/** Audit 10 (life.cover_tire): whether a pose held with no hit has tired, held for at least cover_tire_after_s (HeldForS below 0: not held). */
	static bool IsTired(bool bTireOn, bool bPose, bool bCovering, double HeldForS, double AfterS) { return bTireOn && bPose && !bCovering && HeldForS >= AfterS; }
	/** The place covered after the last hit. */
	USandboxBodyController::ECoverPlace Struck() const { return StruckPlace; }
	FName StruckBoneName() const { return StruckBone; }
	/** A leg's cover waits for a hand on the leg. */
	bool IsLegPending() const { return bLegPending; }

private:
	/** UnjudgedNs: what of the hit no flinch of the get-up has judged yet (getup.strict_release takes the pull by it when this gives an attempt up). */
	void Start(USandboxBodyController::ECoverPlace Place, double HitNs, FName Bone, double UnjudgedNs = 0.0);
	/** The holds on a leg's bones (thigh, calf, foot) now. */
	TArray<FSandboxBodyHold> LegHoldsNow() const;
	/** Whether a hold on a leg's bones now was not among Before (by its hand and its bone). */
	bool HasNewLegHold(const TArray<FSandboxBodyHold>& Before) const;
	/** behaviour.protect_held_leg: a leg's cover waits, begins or is let go by whether a hand takes hold of a leg. */
	void UpdateHeldLeg();

	/** The protective pose's muscles' share and whether it is asked for; the place whose pose the body holds now. */
	double PoseShare = 0.0;
	bool bPosed = false;
	USandboxBodyController::ECoverPlace PosePlace = USandboxBodyController::ECoverPlace::Head;
	/** The place covered after a hit on it, its struck bone, until when (below 0: never). */
	USandboxBodyController::ECoverPlace StruckPlace = USandboxBodyController::ECoverPlace::Head;
	FName StruckBone;
	double UntilS = -1.0;
	/**
	 * AQ-13: whether any cover has begun, when the last one's hit was (a leg's: when the leg was struck, its wait included), and
	 * whether it was let go for a hand that took hold of the leg; its record in BehaviourView.Covers is for whoever measures.
	 */
	bool bCovered = false;
	double CoverHitS = -1.0;
	bool bLetGoForHold = false;
	/** The head's contact counted; the trunk's, the groin's and the legs' sums of one contact, when each was last felt, and whether each contact has been counted. */
	bool bHeadCounted = false;
	double PlaceHitNs[3] = { 0.0, 0.0, 0.0 };
	double PlaceFeltS[3] = { -1.0e9, -1.0e9, -1.0e9 };
	bool bPlaceCounted[3] = { false, false, false };
	/** behaviour.protect_held_leg: a leg's cover waiting for protect_leg_wait_s (its hit's time, sum and bone), until when. */
	bool bLegPending = false;
	double LegDueS = 0.0;
	double LegHitS = 0.0;
	double LegHitNs = 0.0;
	FName LegBone;
	/** The holds on a leg's bones as the leg was struck, and as its cover began: only a hold taken since (another hand or bone) answers. */
	TArray<FSandboxBodyHold> LegHoldsAtHit;
	TArray<FSandboxBodyHold> LegHoldsAtCover;
	/** Audit 10 (life.cover_tire): since when the body has covered itself without a break (-1: it does not), and how tired the cover is, 0 to 1. */
	double SinceS = -1.0;
	double TireNow = 0.0;
	/** Decision 435 (life.cover_peek): when the next peek is due and when the one under way ends (-1: none), its share now, the draws made. */
	double PeekDueS = -1.0;
	double PeekUntilS = -1.0;
	double PeekShare = 0.0;
	int32 PeekDraws = 0;
};
