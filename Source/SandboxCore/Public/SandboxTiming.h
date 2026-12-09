#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Stats/Stats.h"

/**
 * AQ-1 of docs/architecture-audit.md: the game thread measured. Every part of the project's tick that is worth telling apart
 * has a scope (SANDBOX_SCOPE): an event of Unreal Insights' CPU trace (a run with -trace=cpu, Tools\profile.ps1) and a cycle
 * counter of the stat group "Sandbox" (`stat Sandbox` in a session). A few of them also add their time to a slot of
 * FSandboxTiming (SANDBOX_TIMED_SCOPE), which the scenario runner takes once a frame and writes into a run's metrics
 * ("game_ms").
 *
 * Measurement only. The body and the hands write their time here and never read it: what the clock says decides nothing
 * (CLAUDE.md, "Do not read wall-clock time in simulation code"). Only the scenario module reads the slots.
 */
DECLARE_STATS_GROUP(TEXT("Sandbox"), STATGROUP_Sandbox, STATCAT_Advanced);

/** An event of the CPU trace and a cycle counter of STATGROUP_Sandbox, both named Sandbox_<Name>, for the enclosing scope. */
#define SANDBOX_SCOPE(Name) \
	TRACE_CPUPROFILER_EVENT_SCOPE(Sandbox_##Name); \
	DECLARE_SCOPE_CYCLE_COUNTER(TEXT("Sandbox_" #Name), STAT_Sandbox_##Name, STATGROUP_Sandbox)

/** SANDBOX_SCOPE, and the scope's time added to FSandboxTiming's slot ESandboxTimed::Slot. */
#define SANDBOX_TIMED_SCOPE(Name, Slot) \
	SANDBOX_SCOPE(Name); \
	const FSandboxTimedScope SandboxTimed_##Name(ESandboxTimed::Slot)

/** The parts of a frame whose time a run writes. A new slot is added before Count, with its name in FSandboxTiming::Name. */
enum class ESandboxTimed : uint8
{
	/** USandboxBodyController::TickComponent, whole. */
	BodyTick,
	/** USandboxBodyController::OnBodyHit, every contact of the frame's substeps (outside the body's tick). */
	BodyHit,
	/** USandboxBodyController::EnterState, with the state's tuning read again (part of the body's tick; AQ-3). */
	BodyEnterState,
	/** USandboxBodyController::PushTuningToControls (part of the body's tick; AQ-4). */
	BodyPushTuning,
	/** Physics Control's update of its targets and controls, from the body's tick. */
	BodyControls,
	/** USandboxFaceRigComponent's tick: the face's controls and RigLogic. */
	Face,
	/** ASandboxEffectorRig::UpdateTargets: every hand and foot. */
	Hands,
	/** USandboxEffectorComponent::UpdateHandMesh: the fingers posed and wrapped (part of the hands). */
	HandWrap,
	/** UScenarioRunnerSubsystem::SampleFrame: the run's measurements of a frame. */
	RunnerSample,
	/** FNaturalMeasures::AddPressure, after every substep (on the physics thread where the solver runs it). */
	NaturalPressure,
	Count
};

/**
 * The time of each slot since it was last taken, in CPU cycles, and how many scopes added to it. One table for the process,
 * kept by this module so that every module adds to the same one; atomic, as a slot may be added to from the physics thread.
 */
class SANDBOXCORE_API FSandboxTiming
{
public:
	static constexpr int32 NumSlots = static_cast<int32>(ESandboxTimed::Count);

	/** What a slot held when it was taken. */
	struct FTaken
	{
		uint64 Cycles = 0;
		uint32 Calls = 0;
	};

	/** Adds one scope's cycles to a slot. */
	static void Add(ESandboxTimed Slot, uint64 Cycles);

	/** What a slot holds, and the slot back to nothing. */
	static FTaken Take(ESandboxTimed Slot);

	/** Every slot back to nothing (a run's start). */
	static void Reset();

	/** The slot's name in a run's metrics ("body_tick", ...). */
	static const TCHAR* Name(ESandboxTimed Slot);
};

/** Adds the time from its making to its end to a slot of FSandboxTiming. */
class FSandboxTimedScope
{
public:
	explicit FSandboxTimedScope(ESandboxTimed InSlot)
		: Slot(InSlot)
		, StartCycles(FPlatformTime::Cycles64())
	{
	}

	~FSandboxTimedScope()
	{
		FSandboxTiming::Add(Slot, FPlatformTime::Cycles64() - StartCycles);
	}

	FSandboxTimedScope(const FSandboxTimedScope&) = delete;
	FSandboxTimedScope& operator=(const FSandboxTimedScope&) = delete;

private:
	ESandboxTimed Slot;
	uint64 StartCycles;
};
