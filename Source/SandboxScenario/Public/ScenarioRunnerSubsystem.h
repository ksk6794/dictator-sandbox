#pragma once

#include "CoreMinimal.h"
#include "AuthorityTally.h"
#include "Dom/JsonValue.h"
#include "NaturalMeasures.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "SandboxBodyController.h"
#include "SandboxBodyProbe.h"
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
class SANDBOXSCENARIO_API UScenarioRunnerSubsystem : public UTickableWorldSubsystem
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

	bool SpawnBody(UWorld& World, FString& OutError);
	bool SpawnEffectors(UWorld& World, FString& OutError);
	void SampleFrame(float DeltaTime);
	void ApplyDueEvents(double SimTimeS);
	void ApplyImpulse(FName Bone, const FVector& ImpulseNs);
	void ContinuePushes();
	bool CopyTuningFiles(FString& OutError);
	bool EditTuningFiles(const FScenarioEvent& Event, FString& OutError);
	void Finish();
	/** AQ-1: the game thread's parts a frame, "game_ms" of the metrics. */
	void WriteGameTimes(FJsonObject& Root) const;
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
	TArray<FPropTrack> PropTracks;
	/** Each body's velocity the frame before, for the held thing's blow (read only). */
	TMap<FName, FVector> PropLastBoneVelocity;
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
	 * R10, step 1: the viewer (the player's head) told to the body every frame: a scenario's "viewer" events (a recording's heads come
	 * from RecordedSource); null and none without them. Where it was told last, for its velocity, and what the result file says of it.
	 */
	TSharedPtr<FSandboxScriptedTargetSource> ViewerSource;
	bool TellViewer(double SimTimeS, FSandboxSeen& OutViewer);
	FString ViewerFrom;
	/** Per effector, in the rig's order: the frame of its first contact, -1 while it has touched nothing. */
	TArray<int32> EffectorFirstContactFrame;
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
	TArray<FGrabLead> EffectorGrabLeads;
	void TrackGrabLead(int32 Index, const USandboxEffectorComponent& Effector);
	FDelegateHandle GameModeInitializedHandle;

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
	TArray<FEffectorTrack> EffectorTracks;
	void TrackEffector(int32 Index, const USandboxEffectorComponent& Effector, const FVector& Center, const TArray<FSandboxBodySample>& Bodies);
	int32 FirstTunnelFrame = -1;
	FName FirstTunnelled;
	/** The body samples of the frame before: where a struck body was before it was struck. */
	TArray<FSandboxBodySample> PreviousBodies;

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

	// Balance-assist load after the settle time (active control only).
	double AssistForceShareSum = 0.0;
	double AssistForceShareMax = 0.0;
	double AssistTorqueShareSum = 0.0;
	double AssistTorqueShareMax = 0.0;
	int32 AssistSamples = 0;
	/** The same by assist body (pelvis, chest, head, feet): horizontal and vertical parts, summed over the samples. */
	double AssistHorizontalShareSum[FSandboxAssistLoad::SlotCount] = { 0.0, 0.0, 0.0, 0.0 };
	double AssistVerticalShareSum[FSandboxAssistLoad::SlotCount] = { 0.0, 0.0, 0.0, 0.0 };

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
	double SupportKneeMaxDeg = 0.0;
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
	/** L2 (C46), read only: how far the middle of the feet is now from where it stood at first, over the floor (world x, y, cm). False before the feet were seen. */
	bool FeetTravelCm(FVector2D& OutTravel) const;
	/** Frames in which the controller found that a step was needed (while upright), and the first of them. */
	int32 StepNeededFrames = 0;
	int32 FirstStepNeededFrame = -1;
	/** Frames the body spent staggering, and the assist's force share over them (mean is the sum over the frames). */
	int32 StaggerFrames = 0;
	// What the assist does while the body gets up: its commanded force over body weight and its torque share.
	int32 GetUpFrames = 0;
	double GetUpAssistShareSum = 0.0;
	double GetUpAssistShareMax = 0.0;
	double GetUpTorqueShareMax = 0.0;
	/** What the world gave the body, by state, by body while getting up, by direction (control.authority). */
	FSandboxAuthorityTally AuthorityTally;
	double StaggerAssistShareSum = 0.0;
	double StaggerAssistShareMax = 0.0;
	/** The same for the assist's torque (over weight times centre-of-mass height): in Stagger it holds the pelvis upright. */
	double StaggerTorqueShareSum = 0.0;
	double StaggerTorqueShareMax = 0.0;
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
	void TrackFeet(const USandboxBodyController& Controller, const FSandboxBalanceView& Balance, const USkeletalMeshComponent& Mesh, double TimeS);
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
