#pragma once

#include "CoreMinimal.h"
#include "AuthorityTally.h"
#include "Dom/JsonValue.h"
#include "NaturalMeasures.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "SandboxBodyProbe.h"
#include "SandboxBodyViews.h"
#include "SandboxWorldSpring.h"
#include "ScenarioSpec.h"
#include "Subsystems/WorldSubsystem.h"
#include <atomic>
#include "ScenarioRunnerSubsystem.generated.h"

class ASandboxEffectorRig;
class USandboxEffectorComponent;
class ASandboxRagdollActor;
class ACameraActor;
class AGameModeBase;
class FSandboxRecordedTargetSource;
class FSandboxScriptedTargetSource;

/**
 * Runs one scenario and exits. Exists only when the process was started with -Scenario=, or with -ScenarioQueue=
 * (UScenarioBatchSubsystem: many scenarios in one process, each in a world of its own; the options below then come
 * from each job, -Shot and -ShotAt among them).
 *
 *   -Scenario=<file or name>   Scenarios/<name>.json, or a path (relative paths resolve against the project dir)
 *   -Out=<dir>                 output directory (default Saved/Scenarios/<name>)
 *   -Shot=<file.png>           optional screenshot of the final frame (rendered runs only)
 *   -ShotAt=<s>[,<s>...]       with -Shot: also a screenshot at each of these simulated times, saved next to
 *                              the final one as shot_<time>.png (a strike is over long before the last frame)
 *   -Overlay=<layers>          debug overlays for the run (read by USandboxOverlaySubsystem; rendered runs only)
 *   -Tune="name=value,..."     tuning overrides for this run (read by FSandboxParamStore, active control only)
 *   -TuningDir=<dir>           tuning files to use instead of Config/Tuning (also read by the store)
 *   -ScenarioTrace             also write <Out>/trace.json (a job's "trace": true in a batch)
 *   -vr                        engine flag: run in the headset. The camera becomes the tracking origin on
 *                              the floor, and metrics.json gains the headset's render size
 *
 * Writes <Out>/metrics.json (summary, checks, pass), when asked <Out>/trace.json (body and bone transforms at
 * checkpoints: up to 46 MB a run, so only for the tools that read it) and, for a simulated body, <Out>/series.csv
 * (energy, balance and penetration of every frame).
 * Exit code: 0 pass, 1 a check failed, 2 the scenario could not run.
 *
 * The run forces a fixed engine timestep, so it is independent of wall-clock time and runs as fast as
 * the machine allows.
 */
UCLASS()
class SANDBOXHARNESS_API UScenarioRunnerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return Phase != EPhase::Idle; }
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	enum class EPhase : uint8 { Idle, Running, Finishing };

	/** A scenario's thing's own contact events (read only: what a thrown thing strikes, FPropTrack). */
	UFUNCTION()
	void OnPropHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	/** A foot the body's target pose is asked to put at a point ("foot_target"), and where. */
	struct FFootTarget
	{
		FName Body;
		FVector WorldLocation = FVector::ZeroVector;
		FVector OffsetCm = FVector::ZeroVector;
		double Weight = 0.0;
	};
	TArray<FFootTarget> FootTargets;
	/** How far the foot's bone origin is from its point now, cm; -1 if the foot has no body. */
	double FootTargetErrorCm(const FFootTarget& Placed) const;

	/** A body held at a fixed world position by a "pin" event. */
	struct FPin
	{
		FName Body;
		FVector WorldLocation = FVector::ZeroVector;
		TUniquePtr<FConstraintInstance> Constraint;
		/** "follow_clip": where the body was pinned, and the mesh's own space then, which the clip's root is taken to be. */
		bool bFollowClip = false;
		double RaiseCm = 0.0;
		FTransform Start = FTransform::Identity;
		FTransform Space = FTransform::Identity;
	};
	TArray<FPin> Pins;
	/** Moves the pins that follow a clip to where the clip has the pelvis now. */
	void MovePins();

	/** An impulse event with a duration: one equal share of it is applied on each of the frames left. */
	struct FPush
	{
		FName Body;
		FVector ImpulsePerFrameNs = FVector::ZeroVector;
		int32 FramesLeft = 0;
	};
	TArray<FPush> Pushes;


	/** What the run measures, one tracker a measure (AQ-5; ScenarioTrackers.h): fresh with every run's world. */
	TSharedPtr<struct FScenarioTrackers> Trackers;

	bool SpawnBody(UWorld& World, FString& OutError);
	bool SpawnEffectors(UWorld& World, FString& OutError);
	void SampleFrame(float DeltaTime);
	void ApplyDueEvents(double SimTimeS);
	/** One event of the scenario (AQ-5): a handler a kind; true when it was applied. */
	bool ApplyEvent(const FScenarioEvent& Event, USkeletalMeshComponent* Mesh);
	bool ApplyConsoleEvent(const FScenarioEvent& Event);
	bool ApplyPropMoveEvent(const FScenarioEvent& Event);
	bool ApplyViewerEvent(const FScenarioEvent& Event);
	bool ApplyEffectorEvent(const FScenarioEvent& Event);
	bool ApplyTuningFileEvent(const FScenarioEvent& Event);
	bool ApplyToneEvent(const FScenarioEvent& Event);
	bool ApplyClipPoseEvent(const FScenarioEvent& Event);
	bool ApplyPinEvent(const FScenarioEvent& Event, FBodyInstance* Body, USkeletalMeshComponent* Mesh);
	bool ApplyLimbTargetEvent(const FScenarioEvent& Event, FBodyInstance* Body, USkeletalMeshComponent* Mesh);
	bool ApplyStepEvent(const FScenarioEvent& Event, FBodyInstance* Body, USkeletalMeshComponent* Mesh);
	bool ApplyBlowEvent(const FScenarioEvent& Event, FBodyInstance* Body, USkeletalMeshComponent* Mesh);
	void ApplyImpulse(FName Bone, const FVector& ImpulseNs);
	void ContinuePushes();
	bool CopyTuningFiles(FString& OutError);
	bool EditTuningFiles(const FScenarioEvent& Event, FString& OutError);
	void Finish();
	/** AQ-1: the game thread's parts a frame, "game_ms" of the metrics. */
	void WriteGameTimes(FJsonObject& Root) const;
	/** Finish's parts (AQ-5): what the checks and the result share, worked out once, the checks, and each part of the result. */
	struct FFinishState;
	void AddChecks(FFinishState& S);
	void WriteRunJson(const FFinishState& S, const TSharedRef<FJsonObject>& Root);
	void WriteMetricsJson(const FFinishState& S, const TSharedRef<FJsonObject>& Root);
	void WriteControlJson(const FFinishState& S, const TSharedRef<FJsonObject>& Root);
	// The sections of "control", in the order WriteControlJson writes them (ScenarioRunnerControl.cpp).
	/** The assist's load, the steps measured from outside, the controller's recovery steps and the stance. */
	void WriteStepsJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	/** The target pose and how well the muscles hold it; the feet the pose was asked to place. */
	void WritePoseJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	/** What the body made of what moved near it (N5). */
	void WritePerceptionJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	/** The player as the body was told of it, the behaviours' records, the commands and the draws of chance. */
	void WriteBehaviourJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	/** The get-ups and what the assist did meanwhile. */
	void WriteGetUpJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	/** The motion library and the clips read. */
	void WriteLibraryJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	/** The tuning at the end, where it came from, the state timeline and the tuning's changes. */
	void WriteTuningJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	/** Balance as the body sensed it, the stagger and where the assist held each body. */
	void WriteBalanceJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	/** The fall: when, how long until rest, which way, and what was foreseen. */
	void WriteFallJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	/** The hits the body felt and every event it told of. */
	void WriteContactsJson(const FFinishState& S, const TSharedRef<FJsonObject>& ControlJson);
	void WriteEffectorsJson(const FFinishState& S, const TSharedRef<FJsonObject>& Root);
	void WritePropsJson(const TSharedRef<FJsonObject>& Root);
	void WriteFaceJson(const TSharedRef<FJsonObject>& Root);
	void WriteXrJson(const TSharedRef<FJsonObject>& Root);
	void FailAndExit(const FString& Message);
	/** Ends the run: the process exits, or in a batch (UScenarioBatchSubsystem) the next job begins. */
	void RequestExit(uint8 Code);
	/** The batch this run is a job of; null for a process started with -Scenario=. */
	class UScenarioBatchSubsystem* GetBatch() const;

	FScenarioSpec Spec;
	FString ScenarioFile;
	FString OutDir;
	FString ShotPath;
	/** In a batch, the job's shot_at (-ShotAt= otherwise). */
	FString JobShotAt;
	/** Whether this run keeps checkpoints and writes trace.json (the job's trace, -ScenarioTrace otherwise). */
	bool bWriteTrace = false;

	EPhase Phase = EPhase::Idle;
	int32 FrameIndex = 0;
	int32 TotalFrames = 0;
	/** For end_when_standing_s: when the last event is over, how long the body has stood without a break, and whether the run was cut short. */
	double InputsEndS = 0.0;
	int32 StandingRunFrames = 0;
	bool bEndedWhenStanding = false;
	double FixedDt = 0.0;
	int32 NextEventIndex = 0;
	double NextCheckpointTimeS = 0.0;
	double WallStartS = 0.0;
	int32 FinishCountdown = 0;
	uint8 ExitCode = 0;

	UPROPERTY()
	TObjectPtr<ASandboxRagdollActor> Ragdoll;

	UPROPERTY()
	TObjectPtr<ACameraActor> Camera;

	// The player's hands, when the scenario has "effector" events: the same bodies and springs a pawn has,
	// with their targets read from the scenario's trajectories.
	UPROPERTY()
	TObjectPtr<ASandboxEffectorRig> EffectorRig;
	/** The scenario's things with mass, in its order, and what each did: where it started, how far it went, how fast. */
	UPROPERTY()
	TArray<TObjectPtr<AActor>> Props;
	/** "prop_move": a thing driven at a velocity, until it ends. */
	struct FPropMove
	{
		int32 Prop = INDEX_NONE;
		FVector VelocityCmS = FVector::ZeroVector;
		double StartS = 0.0;
		double EndS = 0.0;
		double RampS = 0.0;
		/** The spring that drives it, made on the first frame, and where its target is. */
		TSharedPtr<FSandboxWorldSpring> Spring;
		FVector TargetCm = FVector::ZeroVector;
	};
	TArray<FPropMove> PropMoves;
	void MoveProps(double SimTimeS);
	TSharedPtr<FSandboxScriptedTargetSource> EffectorSource;
	/** Effector trajectories that follow a body of the character for a while ("follow_bone_s"): where the body was when they were last put there. */
	struct FBoneFollow
	{
		FName Effector;
		double StartS = 0.0;
		FName Bone;
		double UntilS = 0.0;
		FVector LastCm = FVector::ZeroVector;
	};
	TArray<FBoneFollow> BoneFollows;
	void FollowBones(double SimTimeS);
	/** Or, with a "recording": the hands of a session, frame for frame, from RecordingStartFrame on. */
	TSharedPtr<FSandboxRecordedTargetSource> RecordedSource;
	int32 RecordingStartFrame = 0;
	/**
	 * AQ-17: how many fixed steps long the coming frame is (a recording's steps, 2 where a headset's frame was caught up; else 1), and the
	 * steps beyond one each of the frames stepped so far, so that the run's time is counted in whole steps.
	 */
	int32 ComingSteps = 1;
	int32 ExtraSteps = 0;
	/** The engine's step back to the run's one where a frame of two steps was set for (a run that ends or fails), for the process's next run. */
	void RestoreFrameStep();
	/**
	 * R10, step 1: the viewer (the player's head) told to the body every frame: a scenario's "viewer" events (a recording's heads come
	 * from RecordedSource); null and none without them. Where it was told last, for its velocity, and what the result file says of it.
	 */
	TSharedPtr<FSandboxScriptedTargetSource> ViewerSource;
	bool TellViewer(double SimTimeS, FSandboxSeen& OutViewer);
	FString ViewerFrom;
	FDelegateHandle GameModeInitializedHandle;


	/** Extra screenshots at moments of the run (-ShotAt=): the frame after which each is taken, and its file. */
	TArray<TPair<int32, FString>> MomentShots;

	/** "body.face_probe": the posed face read at the scenario's moments (the frame of each, as a picture's), written with the results. */
	TSharedPtr<class FSandboxFaceProbe> FaceProbe;
	TArray<int32> FaceProbeFrames;

	// Accumulated over the run.
	double MaxJointStretchCm = 0.0;
	double InitialJointOffsetCm = 0.0;
	double MaxPinErrorCm = 0.0;
	FName WorstJoint;
	double MaxBodySpeedCmS = 0.0;
	double MaxAngularSpeedRadS = 0.0;
	double MinBodyZCm = TNumericLimits<double>::Max();
	double FinalKineticEnergyJ = 0.0;
	double TotalMassKg = 0.0;
	int32 LastActiveFrame = -1;
	int32 DtViolations = 0;
	int32 EventsApplied = 0;
	bool bSawNaN = false;
	bool bLeftBounds = false;

	// Standing metrics. Drift is measured from the pose the body was spawned in.
	FName PelvisBone;
	FName HeadBone;
	FVector PelvisStartCm = FVector::ZeroVector;
	FVector ComStartCm = FVector::ZeroVector;
	double MaxPelvisDriftCm = 0.0;
	double FinalPelvisDriftCm = 0.0;
	/** Decision 18's drag (the owner's answer to question 16, decision 451): the pelvis's level place as a hand first held the body, and how far
	 * from it the pelvis got, level, while a hand held it. */
	bool bHeldPelvisStarted = false;
	FVector HeldPelvisStartCm = FVector::ZeroVector;
	double MaxHeldPelvisTravelCm = 0.0;
	double MaxComDriftCm = 0.0;
	double MinHeadHeightCm = TNumericLimits<double>::Max();
	double MaxSettledSpeedCmS = 0.0;
	double MaxSettledAngularSpeedRadS = 0.0;
	/** Per body, by bone: fastest linear (X, cm/s) and angular (Y, rad/s) speed after the settle time. */
	TMap<FName, FVector2D> SettledBodySpeeds;
	/** Per body, by bone: the box its centre of mass has stayed in after the settle time. How far a body that stands moves. */
	TMap<FName, FBox> SettledBodyBoxes;
	double MaxJointSpeedRadS = 0.0;
	FName FastestJoint;
	double MaxJointLimitViolationDeg = 0.0;
	FName WorstLimitJoint;
	FVector WorstLimitAnglesDeg = FVector::ZeroVector;
	FVector WorstLimitLimitsDeg = FVector::ZeroVector;
	double WorstLimitTimeS = 0.0;
	/** How many entries of the controller's state log have been seen, and the timeline built from them. */
	int32 SeenStateChanges = 0;
	TArray<TSharedPtr<FJsonValue>> StateTimeline;

	// Falling, judged by the pelvis alone: fallen once it is below half the height above the spawn point
	// that it started at. A body that sits down with a straight back has fallen; its head has not dropped far.
	double PelvisStartHeightCm = 0.0;
	/** "camera.follow": the eased point over the floor the camera looks at, once the first frame has set it. */
	FVector2D CameraFollowXY = FVector2D::ZeroVector;
	bool bCameraFollowing = false;
	double FinalPelvisHeightCm = 0.0;
	int32 FallFrame = -1;

	// Tuning. A scenario with an "edit_tuning_file" event runs on its own copy of the tuning files, so the
	// event never writes to Config/Tuning. Every change of the running body's values is recorded.
	bool bOwnTuningFiles = false;
	int32 SeenTuningChanges = 0;
	TArray<TPair<FString, double>> LastTuningValues;
	TArray<TSharedPtr<FJsonValue>> TuningChanges;

	// Joint angles in the spawn pose (twist, swing1, swing2 in degrees), by joint name, and how far the
	// worst one lies outside its limits. A pose outside the limits is snapped inside by the first steps.
	TMap<FName, FVector> SpawnJointAnglesDeg;
	/** Distance between each joint's two anchors in the spawn pose, cm. */
	TMap<FName, double> SpawnJointOffsetCm;
	double SpawnLimitViolationDeg = 0.0;
	FName SpawnWorstLimitJoint;

	/** Frames in which the controller found that a step was needed (while upright), and the first of them. */
	int32 StepNeededFrames = 0;
	int32 FirstStepNeededFrame = -1;
	/** What the world gave the body, by state, by body while getting up, by direction (control.authority). */
	FSandboxAuthorityTally AuthorityTally;
	/** Largest turn the balance strategies put on the ankles and the hips, degrees. */
	double AnkleLeanMaxDeg = 0.0;
	double HipBendMaxDeg = 0.0;
	/** Largest lean into a held push, cm, and the largest sustained force the body felt, N. */
	double LeanMaxCm = 0.0;
	double SustainedMaxN = 0.0;
	/** Where each assist anchor was in the first frame, by bone: anchors follow the support. */
	TMap<FName, FVector> StartAnchorsCm;
	/** How far the pelvis's anchor ended up from where it started, horizontally, cm. */
	double PelvisAnchorShiftCm() const;
	/** Lowest capture margin the controller's own decisions were made on, cm. */
	double MinDecisionMarginCm = TNumericLimits<double>::Max();
	/**
	 * How well the muscles hold the target pose while the body stands, after the settle time: the mean over
	 * the driven muscles of the angle between where each child body points and where its muscle turns it,
	 * per frame; then the mean and the largest of those, and the single worst muscle seen. Degrees.
	 */
	double PoseErrorSumDeg = 0.0;
	double PoseErrorMeanMaxDeg = 0.0;
	double PoseErrorWorstDeg = 0.0;
	FName PoseErrorWorstJoint;
	int32 PoseErrorFrames = 0;
	/** While the body staggers: each driven joint's largest error from its target and its mean, degrees, and the frames (read only; R4). */
	TMap<FName, double> StaggerErrorWorstDeg;
	TMap<FName, double> StaggerErrorSumDeg;
	int32 StaggerErrorFrames = 0;
	/** How far the muscles' targets are turned from the reference pose in the last frame, the largest. Degrees. */
	double PoseOffsetMaxDeg = 0.0;
	FName PoseOffsetJoint;

	// Balance as the body itself senses it (active control only), over the frames after the settle time in
	// which the body is upright (standing, flinching or staggering).
	int32 BalanceFrames = 0;
	int32 UnsupportedFrames = 0;
	int32 FeetFrames[3] = { 0, 0, 0 };
	double MinComMarginCm = TNumericLimits<double>::Max();
	double ComMarginSum = 0.0;
	double MinCaptureMarginCm = TNumericLimits<double>::Max();
	double CaptureMarginSum = 0.0;
	int32 CaptureOutsideFrames = 0;
	int32 SupportedFrames = 0;
	double SupportShareSum = 0.0;

	// Energy. The total (kinetic plus gravitational) may only fall while nothing feeds the body: a rise
	// above its lowest value since the last input is a gain. For a body under control the frames counted
	// are those in which it is falling or lying; for a passive body all of them.
	double GravityCmS2 = 980.0;
	double PeakKineticJ = 0.0;
	double FinalKineticJ = 0.0;
	double FinalPotentialJ = 0.0;
	double EnergyFloorJ = TNumericLimits<double>::Max();
	double MaxEnergyGainJ = 0.0;
	int32 MaxEnergyGainFrame = -1;
	/** Something acted on the body since the last sample: a scripted impulse, a pin, a command. */
	bool bInputPending = false;
	int32 SeenEffectorContactFrames = 0;

	// The fall, as the controller called it and as the runner measures its end: the body is at rest when
	// its mass-weighted speeds are below the rest thresholds.
	int32 FallingStartFrame = -1;
	int32 LastUnrestFrame = -1;
	/** The last frame something from outside acted on the scene (bInputPending: an event, a hand's contact or pull); -1: none yet. */
	int32 LastOutsideFrame = -1;
	FVector ComAtFallStartCm = FVector::ZeroVector;
	FVector ComFinalCm = FVector::ZeroVector;

	// Penetration of the body into the world and into itself, by scene queries after every frame.
	double MaxWorldPenetrationCm = 0.0;
	FName WorldPenetrationBone;
	FName WorldPenetrationInto;
	int32 WorldPenetrationFrame = -1;
	double MaxSelfPenetrationCm = 0.0;
	FName SelfPenetrationBoneA;
	FName SelfPenetrationBoneB;
	int32 SelfPenetrationFrame = -1;
	double SpawnWorldPenetrationCm = 0.0;
	double SpawnSelfPenetrationCm = 0.0;
	int32 UnmeasuredShapes = 0;
	int32 SelfCollisionPairs = 0;

	/** How natural the body moves (docs/natural-body.md, N1): looks on, changes nothing. */
	FNaturalMeasures Natural;

	/** series.csv: one line per frame. */
	FString Series;
	/** hands.csv: one line per frame of a run with hands: each hand's gap to its target, speeds and forces. */
	FString HandSeries;
	/** lag_probe.csv (AQ-20): the scenario's lag_probe joints frame by frame, their muscles' targets and their turns. Read only. */
	FString LagProbe;
	/** The frame before's target and turn of each lag_probe joint, relative to its parent. */
	TMap<FName, TPair<FQuat, FQuat>> LagProbeBefore;
	/** What each hand holds and how it lay in the hand the first frame it was held, for hands.csv's <hand>_held_turn_deg. Read only. */
	struct FHeldTurn
	{
		const UPrimitiveComponent* Component = nullptr;
		FQuat InHand = FQuat::Identity;
		int32 Frames = 0;
	};
	/** A fixed design constant of the measure: 0.4 s at 90 frames a second, past a handle's draw into the fist. */
	static constexpr int32 HeldTurnFromFrames = 36;
	TMap<FName, FHeldTurn> HeldTurns;

	// Wall-clock time the solver spent on each frame, summed over its substeps. The two callbacks run on
	// the physics task while the game thread waits for it, hence the atomics.
	void StartPhysicsTimer(UWorld& World);
	void StopPhysicsTimer();
	FDelegateHandle PreSolveHandle;
	FDelegateHandle PostSolveHandle;
	std::atomic<uint64> SolveStartCycles{ 0 };
	std::atomic<uint64> FrameSolveCycles{ 0 };
	std::atomic<int32> FrameSolveSteps{ 0 };
	TArray<float> PhysicsStepMs;
	int64 SolverStepsTotal = 0;
	// AQ-1: the game thread's time of each slot of FSandboxTiming a frame (ms), the scopes counted, and each timed frame's time
	// (the state after that many steps), from the same frame on as the physics step's. Measurement only.
	TArray<TArray<float>> GameSlotMs;
	TArray<uint64> GameSlotCalls;
	TArray<double> GameFrameT;
	// The run's region of the CPU trace, "Scenario_<name>".
	FString TraceRegion;
	uint32 BodyHash = 0;
	uint32 BoneHash = 0;
	TArray<TSharedPtr<FJsonValue>> Checkpoints;

	// Rendered runs only: per-frame timings in milliseconds, collected after a warm-up.
	double LastFrameWallS = 0.0;
	TArray<float> FrameWallMs;
	TArray<float> FrameGpuMs;
	TArray<float> FrameGameMs;
	TArray<float> FrameRenderMs;
	// The share of the full size each timed frame was rendered at (FSandboxDynamicResolution); 1 without it.
	TArray<float> FrameSizeFraction;
};
