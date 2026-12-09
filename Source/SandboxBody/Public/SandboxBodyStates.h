#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyViews.h"

/** A change of the body's state as the machine made it (AQ-10): what every step that answers an entry hears. */
struct FSandboxStateTransition
{
	ESandboxBodyState From = ESandboxBodyState::Standing;
	ESandboxBodyState To = ESandboxBodyState::Standing;
	double TimeS = 0.0;
	/** Whether the table has it (FSandboxBodyStateMachine::IsAllowed). One it lacks is made all the same, and told. */
	bool bAllowed = true;

	bool Enters(ESandboxBodyState State) const { return To == State; }
	bool Leaves(ESandboxBodyState State) const { return From == State && To != State; }
};

/**
 * The body's six states as a table (AQ-10): the state now, when it was entered, the log of every change, the transitions the body
 * makes and the conditions it makes them on, each a pure function of what it is given, so that a unit test decides them on made-up
 * values. The controller asks; what each state change does to the body is the controller's steps that hear the transition.
 *
 * The table, read off the controller's 24 changes of state and the 444 runs of the suite (9 December 2026):
 *   Standing  -> Standing (a clip's lead ends), Flinch, Stagger, Falling
 *   Flinch    -> Standing, Stagger, Falling
 *   Stagger   -> Standing, Falling
 *   Falling   -> Lying
 *   Lying     -> GetUp
 *   GetUp     -> Standing, Lying, Falling
 */
class SANDBOXBODY_API FSandboxBodyStateMachine
{
public:
	/** The state now. */
	ESandboxBodyState Now = ESandboxBodyState::Standing;
	/** Simulated time it was entered at. */
	double EnteredS = 0.0;

	static bool IsAllowed(ESandboxBodyState From, ESandboxBodyState To);

	/** Standing at TimeS, the log begun anew. */
	void Start(double TimeS);
	/**
	 * Into To at TimeS for Reason: the state, its time and the log (cut to its latest LogLimit entries once twice as long, 0 keeps
	 * all, as the controller's other logs; AQ-7). Returns the transition.
	 */
	FSandboxStateTransition Enter(ESandboxBodyState To, double TimeS, const FString& Reason, int32 LogLimit = 0);
	const TArray<FSandboxStateChange>& GetLog() const { return Log; }

	// The conditions (each the arithmetic the controller had in place, unchanged).

	/** A flinch is over once its recovery has run from the later of the state's entry and the flinch's own start. */
	static bool FlinchRecovered(double NowS, double EnteredS, double FlinchStartedS, double RecoveryS);

	/** What a staggering body's recovery is judged on. */
	struct FStaggerRecovery
	{
		bool bBalanceValid = false;
		bool bSupported = false;
		double CenterOfMassMarginCm = 0.0;
		/** The capture point's margin the body decides on, against how far outside the ankles and hips bring back. */
		double DecisionMarginCm = 0.0;
		double RecoverableCm = 0.0;
		bool bStepNeeded = false;
		bool bStepUnderWay = false;
		double FootForceN[2] = { 0.0, 0.0 };
		/** The centre of mass's speed over the floor, and the most a body may have to be at rest over its feet. */
		double SpeedCmS = 0.0;
		double RecoverSpeedCmS = 0.0;
		bool bFollowDue = false;
		bool bChosenStepPending = false;
	};
	/** Balance is back in this tick: over the support, the capture point within reach, both feet down, slow, no step owed. */
	static bool StaggerRecoveredNow(const FStaggerRecovery& In);

	/** How an upright body's posture gives way, if it does. */
	enum class EPosture : uint8
	{
		Holds,
		/** The pelvis has sunk below the height the legs hold it at by more than the limit. */
		Sinks,
		/** The pelvis has tilted from upright by more than is allowed. */
		Tilts,
	};
	static EPosture JudgePosture(double DropCm, double MaxDropCm, double TiltDeg, double AllowedTiltDeg);

	/** What the capture point decides for an upright body this tick. */
	enum class ECapture : uint8
	{
		/** Nothing changes. */
		Stands,
		/** Beyond a step's reach while the feet are held from outside: the body falls. */
		Falls,
		/** A step is needed: the body staggers. */
		Staggers,
	};
	/**
	 * bLost: the capture point will be beyond a step's reach when a step lands; bCanStep: no foot is placed from outside;
	 * bStepNeeded: a step is needed by the margin or the rest off the support; bStaggering, bInMechanics: as named.
	 */
	static ECapture JudgeCapture(bool bLost, bool bCanStep, bool bStepNeeded, bool bStaggering, bool bInMechanics);

	/** Why a falling body is lying now, if it is. */
	enum class ELies : uint8
	{
		NotYet,
		/** At rest for the rest time. */
		AtRest,
		/** The trunk met the floor and the muscles have let go after it. */
		LetGo,
		/** Dragged along the floor by holds, a hand or the trunk on it. */
		Dragged,
	};
	static ELies JudgeLying(bool bAtRest, double RestS, double RestTimeS, bool bLetGo, bool bDragged);

private:
	TArray<FSandboxStateChange> Log;
};
