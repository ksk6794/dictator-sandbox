#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * The hand offered under way: whether there is one, whether a hand has taken it and when, the arm (-1 before one is chosen) and
 * whether it is placed, until when it is offered, its record in BehaviourView.Offers and its command's in BehaviourView.Commands.
 */
struct FSandboxOfferRun
{
	bool bActive = false;
	bool bTaken = false;
	bool bPlaced = false;
	/** Taken, the get-up it began has begun (the offer is over when that get-up is). */
	bool bGetUpBegun = false;
	/** Its arm's pole has been chosen (a later placement keeps it). */
	bool bPoleSet = false;
	int32 Side = -1;
	/** The player's hand it reaches for, once chosen (another open hand that passes nearer is not followed). */
	FName Hand;
	double UntilS = -1.0;
	double TakenS = -1.0;
	/** When it was told (AQ-13: its record in BehaviourView.Offers is for whoever measures). */
	double TellS = -1.0;
	int32 Record = INDEX_NONE;
	int32 CommandIndex = INDEX_NONE;
	/**
	 * Told while a struck place was covered: until when that cover ran (the offer waits it out; a later hit, which covers anew, ends
	 * it). Told while the body got up or fell: it waits until the body lies (a get-up turned back for it, TurnBackGetUp).
	 */
	double WaitCoverUntilS = -1.0;
	bool bWaitLying = false;
	/** Told while it got up: when the get-up is turned back, a spoken word's reaction after the command (C39); below 0 none due. */
	double TurnBackAtS = -1.0;
};

/**
 * R10, step 8's rest (behaviour.give_hand): a body that lies offers a hand when told, reaches for the player's open hand, and gets up
 * by it when it is taken. The command begins it where the controller hears it. Made always: the other arms' users read it.
 */
class FSandboxOffer final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("behaviour.give_hand"); }
	virtual bool IsActive() const override;
	/** The offered arm (its shoulder, elbow and wrist) lifted by muscles of its own, in by its share. */
	virtual void ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const override;
	/** A hand offered, reaching, taken, let go. */
	virtual void Tick(double DeltaTime) override;

	/** AQ-14: how a hand offered and not taken ends this tick, first of the reasons that hold, or goes on. */
	enum class EEnd : uint8 { GoesOn, SwitchedOff, Hit, NotLying, NotTaken };
	/**
	 * Switched off (give_hand or the commands), a hit's new cover, the body no longer lying nor on its way down to it, or its time up
	 * (counted once it lies).
	 */
	static EEnd JudgeEnd(bool bOn, bool bNewCover, bool bLying, bool bWaitingToLie, bool bWaitLying, bool bTimeUp)
	{
		return !bOn ? EEnd::SwitchedOff : bNewCover ? EEnd::Hit : !bLying && !bWaitingToLie ? EEnd::NotLying : !bWaitLying && bTimeUp ? EEnd::NotTaken : EEnd::GoesOn;
	}
	/** The arm moves a spoken word's reaction after the command, once the body lies and no cover it was told in, nor a leg's, holds it. */
	static bool HasReacted(double SinceToldS, double ReactS, bool bWaitLying, bool bCovering, bool bLegPending)
	{
		return SinceToldS >= ReactS - KINDA_SMALL_NUMBER && !bWaitLying && !bCovering && !bLegPending;
	}
	/** Ends the hand offered, how (taken, not taken, stopped, interrupted), and lets its arm go over offer_blend_s. */
	void End(const FString& How);

	const FSandboxOfferRun& State() const { return Run; }

private:
	/**
	 * The offering arm placed at a point (weight 1) or let go from where its hand is (weight 0), as R3's catch places an arm: the elbow's
	 * pole across the line from the shoulder to the point, its anatomical hinge, blended by the joints' turns (a reach's pole lay along
	 * that line for a lying body's arm and its upper arm's target turned over by 172 degrees in a frame, offer_phase_hold).
	 */
	void PlaceArm(int32 Side, const FVector& Point, double Weight);
	void ReleaseArm(int32 Side);

	FSandboxOfferRun Run;
	/** Each arm's share of the offering muscles. */
	double Share[2] = { 0.0, 0.0 };
	/** An offering arm let go: where its hand was, in the chest's frame, which the fading target follows until its weight has gone. */
	bool bReleasing[2] = { false, false };
	FVector ReleaseInChest[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** The elbow's pole the offering arm was placed with, kept for its release (as R3's catch keeps its own); its last target, world. */
	FVector Pole[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector Target[2] = { FVector::ZeroVector, FVector::ZeroVector };
};
