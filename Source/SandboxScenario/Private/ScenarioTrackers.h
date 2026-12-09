#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyProbe.h"

class AActor;
class ASandboxEffectorRig;
class FJsonObject;
class UPrimitiveComponent;
class UWorld;
struct FBodyInstance;
struct FSandboxBalanceView;
class USandboxBodyController;
class USandboxEffectorComponent;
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
	/** Every body of the character as sampled this frame (FSandboxBodyProbe::SampleBodies). */
	const TArray<FSandboxBodySample>* Bodies = nullptr;
	/** For a tracker's scene queries (which change nothing). */
	UWorld* World = nullptr;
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

/** What a scenario's thing did: where it started, how far it went, how fast, its throw, what it struck and how it came down. */
struct FPropTrack
{
	FVector Start = FVector::ZeroVector;
	double TravelCm = 0.0;
	double MaxSpeedCmS = 0.0;
	/** Read only: how many hands held it last frame, and at the last letting go its speed and the speed of the hand that let go, cm/s (-1 never). */
	int32 HeldBy = 0;
	FVector HandVelocityCmS = FVector::ZeroVector;
	double ReleaseSpeedCmS = -1.0;
	double ReleaseHandSpeedCmS = -1.0;
	double ReleaseS = -1.0;
	/**
	 * Read only (decision 474, a held thing's blow judged by what the body does): of the times a held thing comes within reach of a
	 * body of the character, the one it came fastest: when, the body, the speed of the thing's nearest point against that body's the
	 * frame before (cm/s), and the largest change of that body's speed over PropStruckWindowS after it (cm/s); -1 never.
	 */
	double MetS = -1.0;
	FName MetBone;
	double MetSpeedCmS = -1.0;
	double StruckChangeCmS = -1.0;
	FVector StruckBefore = FVector::ZeroVector;
	/** The bodies within reach last frame (a meeting with a body begins when it was not one of them). */
	TSet<FName> Within;
	/** The thing's state the frame before: its velocity, turn and centre of mass. */
	FVector LastVelocity = FVector::ZeroVector;
	FVector LastAngular = FVector::ZeroVector;
	FVector LastCom = FVector::ZeroVector;
	/** Read only (item 4 of the owner's list of 8 December: throws): its turning speed at the last letting go, rad/s (-1 never). */
	double ReleaseSpinRadS = -1.0;
	/** Its velocity (cm/s) and centre of mass at the last letting go: where a throw went from, and how. */
	FVector ReleaseVelocityCmS = FVector::ZeroVector;
	FVector ReleaseComCm = FVector::ZeroVector;
	/**
	 * Read only: a thrown thing (no hand holds it, one has let it go) that meets the body. Its first contact with the character after
	 * the last letting go: when, the body, the speed of the thing's point of contact against that body's as the step began (cm/s),
	 * the impulse the body took from the thing over PropStruckWindowS from then (N*s), and the largest change of that body's speed
	 * over the same time (cm/s); -1 and none never.
	 */
	double ThrownMetS = -1.0;
	FName ThrownMetBone;
	double ThrownMetSpeedCmS = -1.0;
	double ThrownImpulseNs = -1.0;
	double ThrownStruckChangeCmS = -1.0;
	FVector ThrownStruckBefore = FVector::ZeroVector;
	/**
	 * Read only: what else a thrown thing strikes, the floor, the room's furniture, another thing (not a hand, not the character),
	 * from the first letting go on: when it first did, what it was, its speed the frame before (cm/s); and how many touches there were, a touch being contact after at least
	 * PropTouchGapS without any (a bounce is a touch).
	 */
	double WorldFirstS = -1.0;
	FString WorldFirstWhat;
	double WorldFirstSpeedCmS = -1.0;
	int32 WorldTouches = 0;
	// After its first touch of the world (item 5, the bounce and the roll): the COM's height at the latest touch, the most it rose
	// over a touch (-1 before any), the way its COM went over the floor, how far it turned, when it last moved and when it was last
	// seen (the run's last frame, for whether it moved to the end).
	double TouchComZ = 0.0;
	double BounceCm = -1.0;
	double FloorPathCm = 0.0;
	double TurnedAfterTouchRad = 0.0;
	double LastMovingS = -1.0;
	double LastSeenS = 0.0;
	double WorldLastContactS = -1.0;
	/**
	 * Read only (the audit of 8 December 2026, decision 501): the thing's middle at its first touch of the world after the last
	 * letting go, and its level way coming in (unit; zero when it came straight down); how fast it came back against that way in
	 * the first PropReboundWindowS after the touch (cm/s, -1 before a touch), and the most its middle went back against it from
	 * the touch's place over the rest of the run (cm); how many frames its middle went through the static world from one frame
	 * to the next (a passage: a line between the two places that meets a static shape without starting inside it).
	 */
	FVector WorldFirstComCm = FVector::ZeroVector;
	FVector WorldFirstInLevel = FVector::ZeroVector;
	double ReboundCmS = -1.0;
	double ReboundCm = -1.0;
	int32 WorldTunnelFrames = 0;
	/** The contacts of the step just ended, from the thing's own contact events (OnPropHit), taken in by SampleFrame. */
	struct FPendingHit
	{
		bool bCharacter = false;
		FName Bone;
		FVector PointCm = FVector::ZeroVector;
		double ImpulseNs = 0.0;
		FString What;
	};
	TArray<FPendingHit> PendingHits;
};

/** The scenario's things with mass, in its order (`props` of the metrics and the checks on them read Get()). */
class FPropTracker
{
public:
	void Add(const FVector& Start) { Tracks.AddDefaulted_GetRef().Start = Start; }
	/** A contact of the step under way, from the thing's own contact events, taken in by the next OnProp. */
	FPropTrack::FPendingHit& NewHit(int32 Index) { return Tracks[Index].PendingHits.AddDefaulted_GetRef(); }
	/** One thing, after the runner hashed it this frame. */
	void OnProp(int32 Index, const AActor* Prop, const UPrimitiveComponent* Box, const FBodyInstance& Body, const FTransform& Transform,
		const FScenarioFrame& Frame, const ASandboxEffectorRig* EffectorRig);
	/** After every thing: each body's velocity, for the next frame's blows. */
	void EndFrame(const TArray<FSandboxBodySample>& Bodies);
	const TArray<FPropTrack>& Get() const { return Tracks; }

private:
	TArray<FPropTrack> Tracks;
	/** Each body's velocity the frame before, for the held thing's blow (read only). */
	TMap<FName, FVector> PropLastBoneVelocity;
};

/**
 * C28 (R4; docs/natural-body.md): per effector, its first grab of the character, and when the held body first went 10 cm and the
 * chest 5 cm along the way the hand's target has gone since the grab began. The arm that gives leads the trunk. Measuring only.
 */
struct FGrabLead
{
	bool bActive = false;
	bool bDone = false;
	FName Bone;
	FVector BoneStart = FVector::ZeroVector;
	FVector ChestStart = FVector::ZeroVector;
	FVector TargetStart = FVector::ZeroVector;
	double StartS = 0.0;
	double BoneMovedS = -1.0;
	double ChestMovedS = -1.0;
};

/**
 * What the runner measures about one effector from outside, by asking the scene where things are after
 * every frame. None of it comes from the solver's contacts, so it also sees what the solver missed.
 */
struct FEffectorTrack
{
	/** Where the effector's centre was after the frame before, and how often it had been snapped by then. */
	FVector LastCenter = FVector::ZeroVector;
	bool bHaveLast = false;
	int32 LastSnaps = 0;
	int32 LastShapeChanges = 0;
	/** Deepest the sphere was found inside a body of the character or the static world, cm, and what that was. */
	double MaxPenetrationCm = 0.0;
	FName DeepestInto;
	/** Frames in which the centre itself crossed a surface or lay inside a shape. */
	int32 TunnelFrames = 0;
	/** The body of the character it touched first, where that body was just before, and how far it has moved since. */
	bool bFirstContactSeen = false;
	FName StruckBone;
	FVector StruckStart = FVector::ZeroVector;
	double StruckDisplacementCm = 0.0;
};

/** The hands, in the rig's order: what the runner measures of each from outside (`effectors` of the metrics). */
class FHandTracker
{
public:
	void Add()
	{
		FirstContactFrames.Add(-1);
		GrabLeads.AddDefaulted();
		Tracks.AddDefaulted();
	}
	/** One hand, after the runner hashed it this frame: its first contact, penetration, tunnelling, the struck body and C28's lead. */
	void OnHand(int32 Index, const USandboxEffectorComponent& Effector, const FScenarioFrame& Frame, const AActor* Rig, const AActor* Character);
	/** After every hand: the bodies of this frame are the next frame's "before". */
	void EndFrame(const TArray<FSandboxBodySample>& Bodies);
	const FEffectorTrack& Track(int32 Index) const { return Tracks[Index]; }
	const FGrabLead* Lead(int32 Index) const { return GrabLeads.IsValidIndex(Index) ? &GrabLeads[Index] : nullptr; }
	/** The frame of a hand's first contact, -1 while it has touched nothing. */
	int32 FirstContactFrame(int32 Index) const { return FirstContactFrames[Index]; }
	int32 FirstTunnelFrame() const { return FirstTunnelFrameSeen; }
	FName FirstTunnelled() const { return FirstTunnelledSeen; }

private:
	void TrackEffector(int32 Index, const USandboxEffectorComponent& Effector, const FScenarioFrame& Frame, const AActor* Rig, const AActor* Character);
	void TrackGrabLead(int32 Index, const USandboxEffectorComponent& Effector, const FScenarioFrame& Frame);

	TArray<int32> FirstContactFrames;
	TArray<FGrabLead> GrabLeads;
	TArray<FEffectorTrack> Tracks;
	int32 FirstTunnelFrameSeen = -1;
	FName FirstTunnelledSeen;
	/** The body samples of the frame before: where a struck body was before it was struck. */
	TArray<FSandboxBodySample> PreviousBodies;
};

/**
 * The feet of an upright body (read only): its steps as the body's own sense of its feet shows them, the stance (L2, C46; decision
 * 370), `control.steps` and `control.stance` of the metrics.
 */
class FFeetTracker
{
public:
	/** A frame of an upright body whose balance was measured. */
	void OnFeet(const USandboxBodyController& Controller, const FSandboxBalanceView& Balance, const USkeletalMeshComponent& Mesh, double TimeS);
	/** L2 (C46), read only: how far the middle of the feet is now from where it stood at first, over the floor (world x, y, cm). False before the feet were seen. */
	bool TravelCm(const USandboxBodyController* Controller, const USkeletalMeshComponent* Mesh, FVector2D& OutTravel) const;
	int32 StepCount() const { return Steps.Num(); }
	bool StanceSeen() const { return bStanceStartSeen; }
	double SupportKneeMaxDeg() const { return SupportKneeMaxDegSeen; }
	void WriteSteps(FJsonObject& ControlJson) const;
	void WriteStance(FJsonObject& StanceJson) const;

private:
	// A foot that lands at least this far, horizontally, from where it left the floor has made a step. A foot
	// lifted by a blow and pulled back to its place lands within a centimetre or two of it.
	static constexpr double StepMinLengthCm = 5.0;
	// ...after at least this long off the floor. A foot knocked sideways by a blow to the leg slides 5 cm in
	// two frames; that is not a step.
	static constexpr double StepMinAirS = 0.1;

	/**
	 * Steps, as the body's own sense of its feet shows them: a foot that stops standing and stands again at
	 * least StepMinLengthCm from where it left the floor, after StepMinAirS or more in the air. Counted while the body is upright, from the first
	 * frame. A foot that is lifted and put back where it was is a lift, not a step.
	 */
	struct FFootTrack
	{
		bool bSeen = false;
		bool bStanding = false;
		FVector LiftLocation = FVector::ZeroVector;
		double LiftTimeS = 0.0;
	};
	FFootTrack FootTracks[2];
	struct FStep
	{
		FName Foot;
		double LiftTimeS = 0.0;
		double LandTimeS = 0.0;
		double LengthCm = 0.0;
		double DirectionDeg = 0.0;
		/**
		 * The rest of L3 (decision 135, read only): how far the landed foot stands beyond the other foot, across the line of the hips
		 * (from the right hip to the left): positive is a step across the other foot, the feet crossed; a stance of feet apart is negative.
		 */
		double CrossCm = 0.0;
	};
	TArray<FStep> Steps;
	int32 FootLifts = 0;
	/**
	 * L2 (C46), read only: where each foot was when the feet were first seen under an upright body (the pelvis: PelvisStartCm), and the
	 * largest bend of a knee whose foot carried a fifth of the body's weight or more while it was upright (the angle between
	 * the thigh's line and the calf's), with when and which.
	 */
	bool bStanceStartSeen = false;
	FVector FeetStartCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
	double SupportKneeMaxDegSeen = 0.0;
	double SupportKneeMaxS = 0.0;
	FName SupportKneeFoot;
	/**
	 * Read only (decision 370): the most the two feet stood apart under an upright body, bone to bone and level, with when, and
	 * for how long they stood further apart than WideFeetCm (a straddle a person does not stand in).
	 */
	double FeetApartMostCm = 0.0;
	double FeetApartMostS = 0.0;
	double FeetWideS = 0.0;
	double FeetTrackedS = -1.0;
};

/** What the balance assist does (read only): its load after the settle time, while the body staggers and while it gets up. */
class FAssistTracker
{
public:
	void OnFrame(const USandboxBodyController& Controller, bool bSettled);
	bool Sampled() const { return AssistSamples > 0; }
	double ForceShareMean() const { return AssistSamples > 0 ? AssistForceShareSum / AssistSamples : 0.0; }
	/** `control.assist_load`. */
	void WriteLoad(FJsonObject& ControlJson) const;
	/** Into `control.get_up`: how long it lasted and the assist's share. */
	void WriteGetUp(FJsonObject& GetUpJson, double FixedDt) const;
	/** Into `control.stagger`: its frames and the assist's share. */
	void WriteStagger(FJsonObject& StaggerJson, double FixedDt) const;

private:
	// Balance-assist load after the settle time (active control only).
	double AssistForceShareSum = 0.0;
	double AssistForceShareMax = 0.0;
	double AssistTorqueShareSum = 0.0;
	double AssistTorqueShareMax = 0.0;
	int32 AssistSamples = 0;
	/** The same by assist body (pelvis, chest, head, feet): horizontal and vertical parts, summed over the samples. */
	double AssistHorizontalShareSum[FSandboxAssistLoad::SlotCount] = { 0.0, 0.0, 0.0, 0.0 };
	double AssistVerticalShareSum[FSandboxAssistLoad::SlotCount] = { 0.0, 0.0, 0.0, 0.0 };
	/** Frames the body spent staggering, and the assist's force share over them (mean is the sum over the frames). */
	int32 StaggerFrames = 0;
	double StaggerAssistShareSum = 0.0;
	double StaggerAssistShareMax = 0.0;
	/** The same for the assist's torque (over weight times centre-of-mass height): in Stagger it holds the pelvis upright. */
	double StaggerTorqueShareSum = 0.0;
	double StaggerTorqueShareMax = 0.0;
	// What the assist does while the body gets up: its commanded force over body weight and its torque share.
	int32 GetUpFrames = 0;
	double GetUpAssistShareSum = 0.0;
	double GetUpAssistShareMax = 0.0;
	double GetUpTorqueShareMax = 0.0;
};

/** R3, step 1 (read only): the first fall's sense against what happened, `control.fall.sense`. */
class FFallSenseTracker
{
public:
	void OnFrame(const USandboxBodyController& Controller, double FixedDt);
	void Write(FJsonObject& FallJson) const;

private:
	/**
	 * R3, step 1: the first fall's sense (USandboxBodyController::GetFallSense) against what happened: when its first tick foresaw the
	 * trunk's impact, each tick's foreseen moment until the trunk met the floor, the real moment, whether something other than the floor
	 * was foreseen first, and the way foreseen. Controller time, s.
	 */
	TArray<double> FallSenseForeseenS;
	double FallSenseStartS = -1.0;
	double FallSenseImpactS = -1.0;
	bool bFallSenseOther = false;
	bool bFallSenseDone = false;
	FVector2D FallSenseWay = FVector2D::ZeroVector;
	/** The centre of mass as the first fall's sense began and as its trunk touched: the way it really went until then. */
	FVector FallSenseStartComCm = FVector::ZeroVector;
	FVector FallSenseImpactComCm = FVector::ZeroVector;
};

/** Every tracker of a run, held by the runner. */
struct FScenarioTrackers
{
	FGetUpStartTracker GetUpStarts;
	FBlowTracker Blows;
	FPropTracker Props;
	FHandTracker Hands;
	FFeetTracker Feet;
	FAssistTracker Assist;
	FFallSenseTracker FallSense;
};
