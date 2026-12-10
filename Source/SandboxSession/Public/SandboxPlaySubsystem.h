#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonValue.h"
#include "ScenarioSpec.h"
#include "Subsystems/WorldSubsystem.h"
#include "SandboxPlaySubsystem.generated.h"

class ASandboxPawn;
class ASandboxRagdollActor;
class FSandboxStandInHeadset;
class USandboxBodyController;
struct FSandboxTargetRecording;

/**
 * An interactive session: the scene of a scenario file, handed to a person. Exists only when the process
 * was started with -Play=.
 *
 *   -Play=<file or name>   Scenarios/<name>.json, or a path. Its map, body and camera are used; its events
 *                          and expectations are not
 *   -PlaySmoke             no person: the session drives the pawn's tools itself for a few seconds, checks
 *                          what they did, writes <Out>/play.json and exits (0 pass, 1 a check failed)
 *   -PlayDemo              no person either: the session uses the hands alone (the right one reaches into the
 *                          chest, then the left), records them, writes the recording, <Out>/play.json and exits.
 *                          What the recording's own check is made of (Tools\record-replay.ps1)
 *   -PlayDemoTakes         as -PlayDemo, in three takes (ASandboxPawn::RequestNewTake): the character is put
 *                          back before each, and each is written as a recording of its own (<name>, <name>_2,
 *                          <name>_3)
 *   -PlayDemoWalk          as -PlayDemo, in a headset that a made-up one stands in for (FSandboxStandInHeadset):
 *                          the head is put at arm's length, the right stick walks the player into the character
 *                          and along it, the left stick turns twice, the stick walks back; what each did is checked
 *                          (the player's movement, FR-42) and the hands and the body are recorded
 *   -Record=<name>         the hands are recorded from the first frame until the session ends, or until the K
 *                          key ends it; K starts and ends further recordings. Each is written to
 *                          Saved/Recordings/<name>/ as <name>.recording.json, with a scenario that replays it
 *                          (<name>.json) and what the session saw of its outcome (<name>.session.json)
 *   -vr                    the engine's own switch: the world is shown in the headset, the pawn's hands follow
 *                          its controllers, and the headset paces the frames. Without a headset the session
 *                          ends with an error. The player stands at arm's length from the character
 *                          (tools.headset.stand_distance_cm)
 *   -PlaySeconds=<s>       the session ends by itself after this many simulated seconds, as Escape would end
 *                          it: a recording that runs is written first
 *   -Out=<dir>             output directory of the self-test (default Saved/Play/<name>)
 *   -Shot=<file.png>       screenshot at the end of the self-test (rendered runs only)
 *   -Tune=, -TuningDir=    as for scenarios
 *   -Overlay=<layers>      debug overlays from the start (USandboxOverlaySubsystem); the V key and the
 *                          console command Sandbox.Overlay switch them in a running session
 *
 * This is where the player's side and the character meet in code, which neither of their modules may do.
 * The session puts the character into the world, and carries out the two requests of the pawn that need
 * the character itself: the calibrated impulse goes through the same USandboxBodyController::ApplyImpulse
 * as a scenario's "impulse" event, and a reset replaces the character with a fresh one.
 *
 * The session runs on the same fixed timestep as scenarios and holds the frame rate to it, so that one
 * second of the session is one second on the clock. Holding the rate reads the clock; nothing in the
 * simulation does.
 */
UCLASS()
class SANDBOXSESSION_API USandboxPlaySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return bActive; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	bool AdoptPawn(UWorld& World);
	/** The pawn's tick before the body's, as a scenario run updates the hands before the world steps (AQ-7). */
	void OrderTicks();
	void ApplyImpulse(const FHitResult& Hit, const FVector& ImpulseNs);
	void RequestReset();
	void ResetCharacter();
	void AddHudLines(TArray<FString>& OutLines) const;
	/**
	 * Decision 17: a get-up of the character that could not be led (it stays down) is said in the log, once
	 * an attempt, and on the desktop's HUD while that character lives (the headset's HUD draws nothing).
	 */
	void TellNotLed();
	TWeakObjectPtr<const USandboxBodyController> NotLedOf;
	int32 NotLedTold = 0;
	void HoldFrameRate(bool bWait);
	void Fail(const FString& Message);

	// The self-test.
	void TickSmoke();
	void Check(const TCHAR* Name, bool bPass, const FString& Detail);
	void FinishSmoke();

	// Recordings of the hands. The pawn keeps the targets; the session, which knows the scene and the character,
	// writes them down with a scenario that replays them against a body of the same age.
	void SaveRecording(const TSharedRef<FSandboxTargetRecording>& Recording, int64 FirstFrame);
	void TickDemo();
	void FinishDemo();
	/** -PlayDemoWalk: one frame of the walk in a stand-in headset, and its checks. */
	void TickWalkDemo(ASandboxPawn& Player);
	/** The checks of the walk, as a JSON object, and whether all of them passed. */
	TSharedRef<FJsonObject> DescribeWalk(bool& bOutPass) const;
	/**
	 * -PlayDemoWalk with -PlayWalkRoom (Tools\play.ps1 -Demo -Walk -Room, on Tools\walk_room.json's room with the table): one frame of
	 * the cases the walk to the character does not take (SandboxPlayWalkRoom.cpp): the stick inside its dead zone and just past it,
	 * into a wall and along it, two snap turns at the wall, into the table and along it, to the character, a hand that takes hold of
	 * its chest and the stick walking back with it held, and a new take asked for with both fists raised while the stick walks the
	 * player to where the character stood.
	 */
	void TickWalkRoom(ASandboxPawn& Player);
	TSharedRef<FJsonObject> DescribeWalkRoom(bool& bOutPass) const;

	FString ScenarioFile;
	FString RecordName;
	bool bRecordFromStart = false;
	bool bRecordStarted = false;
	int32 RecordStartTries = 0;
	/** Simulated seconds after which the session ends by itself; 0 for a session that a person ends. */
	double PlaySeconds = 0.0;
	int32 RecordingsSaved = 0;
	FString LastRecordingScenario;
	FString LastRecordingError;
	/** The pawn's count of stepped frames when the character now in the world was put there. */
	int64 BodySpawnFrame = 0;
	bool bDemo = false;
	bool bDemoTakes = false;
	/** -PlayDemoGrab: the hands take hold of the character, it is put back while it is held, and held again. */
	bool bDemoGrab = false;
	/**
	 * The body judges what moves near it (N5: the hands, the foot, the things), as a scenario's with "perception": true;
	 * -PlayPerception (Tools\play.ps1 -Perception). What it does with it is the tuning's (perception.gaze, anticipate, guard).
	 */
	bool bPerception = false;
	/** Every frame: tells the character the head, the player's body and the hands, and with perception also the feet and the things. */
	void TellPerception();
	bool bGrabHeld = false;
	bool bGrabLostOnReset = false;
	bool bGrabHeldAgain = false;
	bool bGrabLetGo = false;
	/** And the desktop's kick at the end of that demo: the foot reached the character. */
	bool bKickLanded = false;
	double KickImpulseBeforeNs = 0.0;
	int32 KickHitsBefore = 0;
	double KickImpulseNs = 0.0;
	/** And the desktop's slap before it (window 8): the open right hand reached the character's head and it told of a hit. */
	bool bSlapLanded = false;
	double SlapImpulseBeforeNs = 0.0;
	int32 SlapHitsBefore = 0;
	double SlapImpulseNs = 0.0;
	int32 DemoFrame = 0;

	/** -PlayDemoWalk: the headset that stands in for a real one, where the session put the player, and what the walk did. */
	bool bDemoWalk = false;
	TSharedPtr<FSandboxStandInHeadset> StandIn;
	FVector WalkStandPoint = FVector::ZeroVector;
	double WalkStandYawDeg = 0.0;
	struct FWalkSeen
	{
		bool bChecked = false;
		double PlacedOffCm = -1.0;
		double PlacedOffDeg = -1.0;
		double BodyForceSumN = 0.0;
		int32 BodyForceFrames = 0;
		int32 BodyTouchingFrames = 0;
		double BodyMaxForceN = 0.0;
		double MaxFadeWalking = 0.0;
		double SlideCm = 0.0;
		FVector SlideStart = FVector::ZeroVector;
		FVector SlideRight = FVector::ZeroVector;
		FVector HeadBeforeSnap = FVector::ZeroVector;
		double YawBeforeSnapDeg = 0.0;
		double SnapHeadOffCm = 0.0;
		double SnapTurnsDeg[2] = { 0.0, 0.0 };
		double HandsMaxSpeedAfterSnapMps = 0.0;
		double HandsMaxGapWalkingCm = 0.0;
		FString CharacterStateAtEnd;
		/** R10: the commands the body was told by the end, by name ("get_up,stop"), and each with its answer, for the face buttons' check. */
		FString CommandNames;
		FString CommandAnswers;
		/** How many of them the body refused, and how many refusals the pawn buzzed twice by then (29 November: a refusal felt). */
		int32 CommandsRefused = 0;
		int32 RefusalsBuzzed = 0;
		/** FR-46 (tools.headset.kick): whether the kicking foot was made, and its fastest speed and largest contact force after Y. */
		bool bFootMade = false;
		double FootMaxSpeedMps = 0.0;
		double FootMaxForceN = 0.0;
	};
	FWalkSeen Walk;
	/** -PlayWalkRoom: the room's route instead of the walk to the character, and what it saw (TickWalkRoom). */
	bool bDemoWalkRoom = false;
	struct FRoomWalkSeen
	{
		bool bChecked = false;
		FString Error;
		/** Where the route found the wall it walks into (its face, x) and the table's near long side (y), by line traces of the room. */
		double WallX = 0.0;
		double TableEdgeY = 0.0;
		/** The stick inside its dead zone, and just past it: how far it moved the player, and the fastest. */
		double WalkedMark = 0.0;
		double DeadZoneWalkedCm = -1.0;
		double EdgeWalkedCm = -1.0;
		double EdgeMaxSpeedCmS = -1.0;
		/** Pressing into the wall and the table: frames held back, the most, the body's least gap to the wall's face, the view's darkening. */
		int32 WallHeldFrames = 0;
		double WallMostHeld = 0.0;
		double WallLeastGapCm = TNumericLimits<double>::Max();
		double WallMaxFade = 0.0;
		int32 TableHeldFrames = 0;
		double TableMaxFade = 0.0;
		/** Sliding along the wall and the table: how far along in the second of the slide. */
		FVector SlideStart = FVector::ZeroVector;
		double WallSlideCm = 0.0;
		double TableSlideCm = 0.0;
		/** The snap turns at the wall. */
		FVector HeadBeforeSnap = FVector::ZeroVector;
		double YawBeforeSnapDeg = 0.0;
		double SnapHeadOffCm = 0.0;
		double SnapTurnsDeg[2] = { 0.0, 0.0 };
		double HandsMaxSpeedAfterSnapMps = 0.0;
		/** The way into the wall, and the hands' fastest speed that way after the turns. */
		FVector WallNormal = FVector::ZeroVector;
		double HandsMaxIntoWallMps = 0.0;
		/** The grab and the walk back with the chest held: frames held, how far the chest came toward the player, the hand's largest gap. */
		bool bTookHold = false;
		int32 HeldWalkingFrames = 0;
		int32 WalkingFrames = 0;
		FVector ChestAtBack = FVector::ZeroVector;
		double ChestDrawnCm = 0.0;
		double HandMaxGapHeldCm = 0.0;
		int32 SlipsBefore = 0;
		int32 OverloadsBefore = 0;
		int32 GripSlips = 0;
		int32 GripOverloads = 0;
		/** The new take asked for while walking: the frame it began, the character and the player's body after it. */
		int32 TakesBefore = -1;
		int32 TakeFrame = -1;
		FVector SpawnPelvis = FVector::ZeroVector;
		double PelvisOffSpawnCm = -1.0;
		double BodyFromPelvisCm = -1.0;
		double LeastBodyFromPelvisCm = TNumericLimits<double>::Max();
		FString StateAfterTake;
		double HeadFromStandCm = -1.0;
	};
	FRoomWalkSeen Room;

	FScenarioSpec Spec;
	FString OutDir;
	FString ShotPath;
	bool bActive = false;
	bool bPawnAdopted = false;
	/** A reset the pawn has asked for, carried out in the next tick of this subsystem. */
	bool bResetPending = false;
	/** A session that cannot start ends the process instead of leaving a window that does nothing. */
	bool bExitOnFail = false;
	/**
	 * AQ-17 (tools.headset.real_time_step): each frame's fixed step chosen at the end of the frame before (ChooseFrameSteps), 1 or 2 of the
	 * scenario's steps, by the clock in a headset and by a made-up clock of its own with the made-up one. What has been stepped and timed
	 * so far, for the log (ReportRealTime).
	 */
	void ChooseFrameSteps();
	void ReportRealTime() const;
	bool bRealTimeStep = false;
	bool bRealTimeMadeUp = false;
	/** AQ-18 (tools.headset.xr_actions): the made-up headset's grip, stick and buttons put into the player's actions at the end of each frame. */
	bool bFeedActions = false;
	/** AQ-17: each frame's length since the body was put into the world, for the steps of the frames before a recording. */
	TArray<float> LifeFrameSeconds;
	int32 ComingSteps = 1;
	int32 RealTimeFrames = 0;
	int32 RealTimeLongFrames = 0;
	double RealTimeStartS = 0.0;
	double RealTimeLastS = 0.0;
	double RealTimeWorldS = 0.0;
	double RealTimeForgivenS = 0.0;
	/** The headset's frames timed before the step follows the clock: the session goes on only at 90 a second. */
	TArray<double> HeadsetIntervals;
	bool bHeadsetRateKnown = false;
	int32 Resets = 0;
	/** Clock time at which the next frame is due, and the count and start of the frames being timed for the log. */
	double NextFrameS = 0.0;
	int32 PacedFrames = 0;
	double PacedSinceS = 0.0;

	/**
	 * AQ-19: a recording has begun, so the solver is kept in step from this frame to the session's end (OnRecordingStarted, in the pawn's
	 * tick before the frame's physics).
	 */
	void KeepSolverForRecording();
	/** What the solver's wait cost, measured only: since the log's last report, and over the session (cycles and frames), and the clock at
	 * the session's first frame; written into a self-test's or a demo's play.json and said in the log every ten seconds of frames. */
	uint64 PacedWaitCycles = 0;
	uint64 SessionWaitCycles = 0;
	int64 SessionFrames = 0;
	double SessionFirstFrameS = 0.0;
	void AddSolverWait();
	TSharedRef<FJsonObject> DescribeSolverWait() const;

	UPROPERTY()
	TObjectPtr<ASandboxRagdollActor> Character;

	TWeakObjectPtr<ASandboxPawn> Pawn;
	/** The scene's things with mass, put back where the scenario has them whenever the character is. */
	TArray<TWeakObjectPtr<AActor>> Props;
	void RespawnProps();
public:
	/**
	 * R10, step 8 in part: a command given in this session (the console's Sandbox.Command), kept in the recording while one runs, and
	 * the body's answer told to the player (the pawn: the line of the last action, and a refusal's two pulses in a headset).
	 */
	void NoteCommand(const FString& Name, const FString& Answer);
private:
	/** R10, step 2: the seed of the body's choices in this session, from a counter of the sessions' own (NextSessionSeed). */
	int32 SessionSeed = 0;
	static int32 NextSessionSeed();
	/** R10, step 1: where the player's head was told as the viewer last frame, for its velocity. */
	FVector LastViewerCm = FVector::ZeroVector;
	bool bViewerToldLastFrame = false;

	bool bSmoke = false;
	bool bSmokePass = true;
	int32 SmokeFrame = 0;
	int32 ExitCountdown = -1;
	TArray<TSharedPtr<FJsonValue>> SmokeChecks;
	uint32 SmokeOverlayBefore = 0;
	int64 SmokeFramesAtPause = 0;
	int64 SmokeFramesAtSlow = 0;
	FTransform SmokePelvisAtPause = FTransform::Identity;
	FVector SmokeGripStart = FVector::ZeroVector;
	FVector SmokeSpawnPelvis = FVector::ZeroVector;
};
