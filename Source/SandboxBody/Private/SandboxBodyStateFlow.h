#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * The body's states (the controller's audit, point 9): the tick's decision to change state, what entering and leaving one does (the
 * command, the counts, the tale, the fall, the tuning, the marks, the assist), each state's tuning, and the get-up's gates: when it may
 * begin, the holds and the view of an attempt, its eases and giving up.
 */
class FSandboxBodyStateFlow final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.state_flow"); }
	virtual bool IsActive() const override { return true; }

	void UpdateState(float DeltaTime);
	void EnterState(ESandboxBodyState NewState, const FString& Reason);
	// EnterState's parts (AQ-10): what the state that ends leaves, then the steps that hear the transition, in their order.
	void LeaveState(ESandboxBodyState NewState, const FString& Reason);
	void EnteredCommand(const FSandboxStateTransition& Transition);
	void EnteredCounts(const FSandboxStateTransition& Transition);
	void EnteredTell(const FSandboxStateTransition& Transition, const FString& Reason);
	void EnteredFalling(const FSandboxStateTransition& Transition);
	void EnteredTuning(const FSandboxStateTransition& Transition);
	void EnteredFallingFeet(const FSandboxStateTransition& Transition);
	void EnteredMarks(const FSandboxStateTransition& Transition);
	void EnteredAssist(const FSandboxStateTransition& Transition);
	void GiveUpGetUp(ESandboxGiveUp Kind, const FString& Reason);
	/** No hit felt since the state began, or the last one's flinch is over: the get-up's muscles may count as eased up. */
	bool IsHitOverInState() const;
	/** An attempt (a roll's, a clip's, the table's) begins with nothing held back: the pace, what hits and lifts freed, each body's share, and the marks. */
	void BeginAttemptHolds();
	/** getup.strict_release: clears the marks of an attempt given up afraid or to cover a place, as the next attempt begins. */
	void ClearGiveUpMarks();
	/** Read only: how long a hand held the body while it got up, and the hardest hold (GetUpView). */
	void MeasureGetUpHolds(double DeltaTime);
	bool ReadStateTuning(FSandboxBodyTuning& OutTuning, FString& OutError) const;
	/** The tuning of a state, as ReadStateTuning reads its own. */
	bool ReadTuningOf(ESandboxBodyState Of, FSandboxBodyTuning& OutTuning, FString& OutError) const;
	/** Every state's tuning read into what ReadStateTuning keeps, at Start (AQ-3). */
	void WarmStateTunings();
	/** How far the muscles and the assist have come up since the get-up began, 0 to 1 (1 in any other state). */
	double GetUpEase() const;
	/** Whether the body as a whole moves and turns no faster than thresholds.rest_*. */
	bool IsAtRest() const;
	/** The view's figures of one attempt set back as it begins (StartClip, StartRoll). */
	void BeginAttemptView();
	/** The carry's ease: GetUpEase(), or after a roll the same ease counted from when the clip began. 0 to 1. */
	double CarryEase() const;
	/**
	 * The share of the old balance assist a state gives: 1 but while getting up, where the pull that helps the body up comes up from
	 * nothing as its muscles do (CarryEase); led, the carry pulls instead (FSandboxCarry), and a body that rolls (getup.roll) is
	 * pulled by nothing.
	 */
	double AssistStateEase() const;
	/**
	 * Whether a body that has lain long enough may begin to get up now, and why not (decision 18: not while it is dragged). The one
	 * place a get-up is held back from beginning; R10 adds its reasons here.
	 */
	bool CanBeginGetUp(FString& OutWhy) const;
	/** How long a body that lies waits before it gets up (getup.rest_s, and getup.rest_per_ns_s of FellByNs). Seconds. */
	double GetUpRestS() const;
	/** The plank and the shape at 70 cm, measured while getting up (read only). */
	void MeasureGetUpShape(const FTransform& PelvisNow, double Ease, double DeltaTime);

private:
	/** Stagger: how long the body has been at rest on both feet with its centre of mass and capture point off the support that touches. */
	double RestOffSupportS = 0.0;
	/** On the heap: seven tunings in the object put the generated offsets of the properties after them out of range. */
	TUniquePtr<USandboxBodyController::FKeptTunings> KeptTunings = MakeUnique<USandboxBodyController::FKeptTunings>();
	/** Why the last get-up was held back from beginning (CanBeginGetUp), said once in the log. */
	FString HeldBackWhy;
};
