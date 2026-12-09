#include "SandboxTiming.h"

#include <atomic>

namespace
{
	struct FTimingSlot
	{
		std::atomic<uint64> Cycles{0};
		std::atomic<uint32> Calls{0};
	};

	FTimingSlot TimingSlots[FSandboxTiming::NumSlots];

	FTimingSlot* TimingSlotOf(ESandboxTimed Slot)
	{
		const int32 Index = static_cast<int32>(Slot);
		return Index >= 0 && Index < FSandboxTiming::NumSlots ? &TimingSlots[Index] : nullptr;
	}
}

void FSandboxTiming::Add(ESandboxTimed Slot, uint64 Cycles)
{
	if (FTimingSlot* Entry = TimingSlotOf(Slot))
	{
		Entry->Cycles.fetch_add(Cycles, std::memory_order_relaxed);
		Entry->Calls.fetch_add(1, std::memory_order_relaxed);
	}
}

FSandboxTiming::FTaken FSandboxTiming::Take(ESandboxTimed Slot)
{
	FTaken Taken;
	if (FTimingSlot* Entry = TimingSlotOf(Slot))
	{
		Taken.Cycles = Entry->Cycles.exchange(0, std::memory_order_relaxed);
		Taken.Calls = Entry->Calls.exchange(0, std::memory_order_relaxed);
	}
	return Taken;
}

void FSandboxTiming::Reset()
{
	for (int32 Index = 0; Index < NumSlots; ++Index)
	{
		Take(static_cast<ESandboxTimed>(Index));
	}
}

const TCHAR* FSandboxTiming::Name(ESandboxTimed Slot)
{
	switch (Slot)
	{
	case ESandboxTimed::BodyTick: return TEXT("body_tick");
	case ESandboxTimed::BodyHit: return TEXT("body_hit");
	case ESandboxTimed::BodyEnterState: return TEXT("body_enter_state");
	case ESandboxTimed::BodyPushTuning: return TEXT("body_push_tuning");
	case ESandboxTimed::BodyControls: return TEXT("body_controls");
	case ESandboxTimed::Face: return TEXT("face");
	case ESandboxTimed::Hands: return TEXT("hands");
	case ESandboxTimed::HandWrap: return TEXT("hand_wrap");
	case ESandboxTimed::RunnerSample: return TEXT("runner_sample");
	case ESandboxTimed::NaturalPressure: return TEXT("natural_pressure");
	default: return TEXT("");
	}
}
