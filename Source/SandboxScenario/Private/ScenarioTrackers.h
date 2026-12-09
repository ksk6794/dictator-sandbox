#pragma once

#include "CoreMinimal.h"

class FJsonObject;
class USandboxBodyController;
class USkeletalMeshComponent;

/**
 * What a tracker is shown of a frame the runner samples (AQ-5): the state after FrameIndex + 1 steps. Read only, as everything the
 * runner measures is (CLAUDE.md, "Measuring changes nothing").
 */
struct FScenarioFrame
{
	int32 FrameIndex = 0;
	double FixedDt = 0.0;
	const USkeletalMeshComponent* Mesh = nullptr;
	const USandboxBodyController* Controller = nullptr;
};

/**
 * One measure of a run (AQ-5): what it keeps over the run, what it reads each frame and what it writes into the metrics. The runner
 * calls each where it measured before, in today's order: a new measure touches its tracker and the line that calls it.
 */
class IScenarioTracker
{
public:
	virtual ~IScenarioTracker() = default;
	virtual void OnFrame(const FScenarioFrame& Frame) {}
};

/** C49: the first second of each get-up, written as `control.get_up.first_seconds`. */
class FGetUpStartTracker : public IScenarioTracker
{
public:
	virtual void OnFrame(const FScenarioFrame& Frame) override;
	void Write(FJsonObject& GetUpJson, double FixedDt) const;

private:
	/**
	 * The first second of each get-up (C49: a get-up begins without a jerk): the fastest a hand and a foot went in it, how far
	 * the hand that went furthest had gone in its first 0.3 s, and how long of that second the attempt lasted (one given up
	 * sooner is shorter; a roll goes into its clip without leaving the state, and its second holds both). Seen from the frame
	 * after the controller began it: the first step under the get-up's drive is not in the travel. Read only.
	 */
	struct FGetUpStart
	{
		double TimeS = 0.0;
		int32 Frame = 0;
		double HandMps = 0.0;
		FName Hand;
		double FootMps = 0.0;
		FName Foot;
		FVector HandFromCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
		double HandTravelCm = 0.0;
		int32 Frames = 0;
		/**
		 * The start itself, a fixed first 0.6 s (getup.ease_s was 0.6 when it was chosen; 1.2 since L6):
		 * the fastest a hand and a foot went in it, and the largest change of a hand's and a foot's velocity from one frame to
		 * the next over the frame's time: the jerk as a figure.
		 */
		double HandMps06 = 0.0;
		double FootMps06 = 0.0;
		double HandAccelMps2 = 0.0;
		/** When the largest of those came, s since the start, which hand, and that hand's height over the floor then, cm (read only). */
		double HandAccelAtS = 0.0;
		FName HandAccelHand;
		double HandAccelHeightCm = 0.0;
		double FootAccelMps2 = 0.0;
		/**
		 * The same over the first 1.2 s: a start made longer than 0.6 s (getup.ease_s) moved its jerk out of the shorter window
		 * and read as softer than it was (a reader's find). And how long of those 1.2 s the attempt lasted.
		 */
		double HandMps12 = 0.0;
		double FootMps12 = 0.0;
		double HandAccel12Mps2 = 0.0;
		double FootAccel12Mps2 = 0.0;
		int32 Frames12 = 0;
		/**
		 * The fastest hand and foot over the first 3 s: a roll made slower can move its jerk past 1.2 s, and this tells whether it
		 * went or only moved (C49, decision 457).
		 */
		double HandMps30 = 0.0;
		double HandMps30AtS = 0.0;
		FName HandMps30Hand;
		/** Begun as a roll ended, by the clip that follows it (decision 459). */
		bool bAfterRoll = false;
		double FootMps30 = 0.0;
		FVector HandVelocityCmS[2] = { FVector::ZeroVector, FVector::ZeroVector };
		FVector FootVelocityCmS[2] = { FVector::ZeroVector, FVector::ZeroVector };
		bool bVelocitySeen = false;
	};
	TArray<FGetUpStart> GetUpStarts;
	bool bWasGettingUp = false;
	/** C49 (decision 459): the rolls seen ended within a get-up; a clip begun after a roll is a start of its own. */
	int32 GetUpRollsEnded = 0;
};

/** C47: every blow and push of the scenario and how far the struck body went in the 0.2 s after it began, `control.blows`. */
class FBlowTracker : public IScenarioTracker
{
public:
	/** A blow or a push begins: where the struck body is before it, and the body's state. */
	void Begin(double TimeS, FName Body, double ImpulseNs, int32 FrameIndex, const FVector& FromCm, const USandboxBodyController* Controller);
	virtual void OnFrame(const FScenarioFrame& Frame) override;
	void Write(FJsonObject& ControlJson) const;

private:
	/**
	 * A blow or a push of a scenario and how far the struck body went in the 0.2 s after it began (C47: a struck part moves with
	 * the blow in every state). Read only.
	 */
	struct FBlowTrack
	{
		double TimeS = 0.0;
		FName Body;
		double ImpulseNs = 0.0;
		int32 Frame = 0;
		FVector FromCm = FVector::ZeroVector;
		double TravelCm = -1.0;
		FString State;
	};
	TArray<FBlowTrack> Blows;
};

/** Every tracker of a run, held by the runner. */
struct FScenarioTrackers
{
	FGetUpStartTracker GetUpStarts;
	FBlowTracker Blows;
};
