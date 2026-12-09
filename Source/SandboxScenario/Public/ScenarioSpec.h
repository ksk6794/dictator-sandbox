#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "SandboxFaceRigComponent.h"
#include "SandboxScriptedTargetSource.h"

/** R10, step 1: the name a scenario's "viewer" (the player's head, told to the body) goes by, in its own scripted source. */
namespace ScenarioViewer
{
	inline const FName Name(TEXT("viewer"));
}

/**
 * A scripted stimulus applied at a fixed simulation time.
 *   "impulse"           an instantaneous impulse on one body
 *   "prop_move"         a thing with mass is driven at a velocity for a time (a plate that carries the body)
 *   "pin"               fixes one body where it is with a ball joint to the world; the rest hangs from it
 *                       ("lock_rotation": a weld; "follow_clip": the weld goes where a clip has the pelvis)
 *   "console"           runs a console command, as typed in a running session
 *   "edit_tuning_file"  writes new values into the run's own copy of the tuning files, as an editor would
 *   "effector"          starts a trajectory of one of the player's hands: its target moves along the keys
 *   "foot_target"       asks the body's target pose to put a foot at a point: offset_cm from where the foot
 *                       is when the event fires, with weight 0 to 1 (0 lets the foot go back to the pose);
 *                       "hand_target" is the same for a hand
 *   "tone"              sets the body's tone to a level (limp, relaxed, ready, braced) for duration_s
 *   "step"              asks the body for a step with one foot, to offset_cm from where the foot is
 *   "clip_pose"         asks the body's muscles for the pose a recorded clip has at time_s, and holds it; with a
 *                       rate the clip's time runs on from there; "release": true lets the pose go again
 *   "viewer"            the player's head as the body is told of it (R10): a path as an effector's, or one key for a place;
 *                       "at_bone" as an effector's. Before its first event it waits at that event's first key
 */
/** What an event does (AQ-5): read from its "type" once by the parser; the runner has one handler a kind. */
enum class EScenarioEventKind : uint8
{
	None,
	Impulse,
	PropMove,
	Pin,
	Tone,
	Step,
	/** A foot's or a hand's end placed ("foot_target", "hand_target"). */
	LimbTarget,
	ClipPose,
	Console,
	EditTuningFile,
	Effector,
	Viewer,
};

struct FScenarioEvent
{
	double TimeS = 0.0;
	/** The file's "type" ("hand_target" is read as "foot_target"), and the kind it names. */
	FString Type;
	EScenarioEventKind Kind = EScenarioEventKind::None;
	FName Body;
	/** Impulse magnitude in newton-seconds. */
	double ImpulseNs = 0.0;
	/** "prop_move": the thing's name, its horizontal velocity, m/s, and the time over which it comes up to it (from 0). DurationS is how long it is driven. */
	FName Prop;
	FVector VelocityMps = FVector::ZeroVector;
	double RampS = 0.0;
	/** "impulse": time over which it is delivered, as a steady force. 0 is a single blow. */
	double DurationS = 0.0;
	/** Unit direction in world space. */
	FVector Direction = FVector::ForwardVector;
	/** "console": the command line. */
	FString Command;
	/** "edit_tuning_file": tuning names and their new values. */
	TArray<TPair<FString, double>> Values;
	/** "effector": which hand ("hand_left", "hand_right"), and where its target is at times after the event. */
	FName Effector;
	TArray<FSandboxPathKey> Path;
	/**
	 * "effector" with "at_bone": the keys after the first are measured from where that body of the character
	 * is (its centre of mass) at the moment the event begins, along the world's axes.
	 */
	FName AtBone;
	/**
	 * "effector" with "at_bone" and "follow_bone_s": for this long after the event begins the keys are measured again every frame from
	 * where that body is then, so that a hand sent to a limb that moves reaches it; after it the trajectory stays where it was last put.
	 * 0: measured once, as the event begins.
	 */
	double FollowBoneS = 0.0;
	/**
	 * "effector" with "at_prop" (item 6 of the owner's list of 8 December 2026, a thing taken again): the keys after the first are
	 * measured from where that prop's own origin is as the event begins (the point its location_cm puts), along the world's axes; with "turn_with_prop" they
	 * and the hand's turns are first turned about the vertical by as far as the thing's x has turned, level, since it was put
	 * (a path written for the thing as the scenario puts it takes it up wherever it came to lie).
	 */
	FName AtProp;
	bool bTurnWithProp = false;
	/** "pin": also hold the body's orientation, not only its position (a weld instead of a ball joint). */
	bool bLockRotation = false;
	/**
	 * "pin": the pin carries the body to where the clip whose pose is asked for ("clip_pose") has the pelvis, raised by
	 * RaiseCm: the body is seen lying, kneeling and standing as the clip has it, above the floor or on it.
	 */
	bool bFollowClip = false;
	double RaiseCm = 0.0;
	/** "tone": the level asked of the whole body ("limp", "relaxed", "ready", "braced"), for DurationS. */
	FString ToneLevel;
	/** "foot_target": where to, from the foot's position when the event fires, cm; and how strongly. */
	FVector OffsetCm = FVector::ZeroVector;
	double Weight = 0.0;
	/** "clip_pose": the animation sequence's path, the time in it, how fast that time runs on (0 holds), or letting go. */
	FString Clip;
	double ClipTimeS = 0.0;
	double ClipRate = 0.0;
	/** clip_pose: with a share above 0 the clip is laid at the standing body's feet and leads it, the world's carry pulling every body toward where the clip has it (decision 243's trial). */
	double ClipLead = 0.0;
	/** clip_pose with a lead: "then", the clip that leads on once this one's time reaches ThenLeaveS, from ThenFromS; "release_at_end", the chain's last let go at its end (decision 244's trial). */
	FString ThenClip;
	double ThenLeaveS = -1.0;
	double ThenFromS = 0.0;
	bool bReleaseAtEnd = false;
	bool bRelease = false;
};

/** One box of a thing made of several. */
struct FScenarioPropBox
{
	/** Its middle, from the thing's own point of origin, and its edges. cm. */
	FVector CenterCm = FVector::ZeroVector;
	FVector SizeCm = FVector::ZeroVector;
};

/** A thing with mass that a scenario puts into its world: a box that can be pushed, taken hold of and fallen on. */
struct FScenarioProp
{
	FName Name;
	/** Its edges, cm, along its own axes. Not for a thing made of boxes. */
	FVector SizeCm = FVector::ZeroVector;
	/** "boxes": the thing is these boxes as one body (a table: its top and four legs), and LocationCm is the place of its own origin. Empty: a single box of SizeCm with its middle there. */
	TArray<FScenarioPropBox> Boxes;
	double MassKg = 0.0;
	/** Where its middle is put, and how it is turned. */
	FVector LocationCm = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	/** "handle_cm": a point of the thing, in its own frame from its middle, that a hand takes it by when it closes near it. */
	TOptional<FVector> HandleCm;
	/**
	 * "shape": the thing is turned, round its x, by Specs/props/<shape>.json (decision 495, the bat): each point a distance along its x from
	 * its middle and the radius there, cm. Its collision is a chain of capsules, one between each two points; its look the surface of
	 * revolution of the same points. Empty: a box or boxes.
	 */
	FString Shape;
	TArray<FVector2D> ProfileCm;
	/** The look's colour and roughness (the engine's basic shape material); unset: that material as it is. */
	TOptional<FLinearColor> Color;
	double Roughness = 0.5;
	/**
	 * "surface": { "friction", "restitution", "roll_resistance" } of the thing (item 5 of the owner's list of 8 December 2026), each
	 * from the scenario's prop or else its Specs/props shape; used only with tools.props.surface 1. A contact combines the two
	 * surfaces (the floor's and the furniture's the engine's 0.7 and 0.3) by their average, but the body's restitution asks for
	 * the smaller (surface.restitution_combine). Roll resistance, of a turned thing only, is what slows it as it rolls, in g
	 * (USandboxPropComponent::SetRollResistance): the solver has no rolling friction. Unset: the engine's, and no resistance.
	 */
	TOptional<double> Friction;
	TOptional<double> Restitution;
	TOptional<double> RollResistance;
};

/** Optional pass criteria. Unset values are not checked. Field names are listed in Scenarios/README.md. */
struct FScenarioExpect
{
	TOptional<double> RestWithinS;
	TOptional<double> MaxJointStretchCm;
	/** Furthest the pelvis may get from where it was spawned, over the whole run. */
	TOptional<double> MaxPelvisDriftCm;
	TOptional<double> MinPelvisDriftCm;
	/** Least the pelvis must be taken, level, from where it was as a hand first held the body, while a hand held it (decision 18's drag). */
	TOptional<double> MinHeldPelvisTravelCm;
	/** Lowest the head body's centre of mass may get above the spawn height: the character stayed upright. */
	TOptional<double> MinHeadHeightCm;
	/** Fastest any body may move or turn once the settle time has passed: no jitter at rest. */
	TOptional<double> MaxSettledSpeedMps;
	TOptional<double> MaxSettledAngularSpeedRadS;
	/** The box the head's centre of mass stayed in once the settle time has passed must have at least this diagonal: a body that stands is not a statue. */
	TOptional<double> MinSettledHeadTravelCm;
	/**
	 * Some body must turn at least this fast once the settle time has passed. For scenarios that make the
	 * body less steady on purpose and have to show that the change took effect.
	 */
	TOptional<double> MinSettledAngularSpeedRadS;
	/** Fastest relative rotation allowed in any joint, over the whole run. */
	TOptional<double> MaxJointSpeedRadS;
	/** Largest allowed mean time of one frame's physics (all substeps), in milliseconds of wall-clock time. */
	TOptional<double> MaxPhysicsStepMeanMs;
	/**
	 * Bounds on any figure of metrics.json, by its path ("control.fall.head_impact_speed_mps"; a number is an index
	 * into a list: "control.reactions.0.first_target_change_s"). A path that is not there fails the run.
	 */
	struct FMeasure
	{
		FString Path;
		TOptional<double> Min;
		TOptional<double> Max;
		TOptional<bool> Equals;
		TOptional<FString> EqualsText;
		/** The figure has to be null: nothing of the kind happened. */
		bool bNull = false;
	};
	TArray<FMeasure> Measures;
	/** Whether the body must have fallen (the pelvis below half its starting height) during the run. */
	TOptional<bool> Fell;
	/** The body must not have fallen before this time. */
	TOptional<double> MinFallTimeS;
	/** Exact number of times the running body took new tuning values. */
	TOptional<double> TuningChanges;
	/** Furthest any joint may be found outside its limits, in degrees. */
	TOptional<double> MaxJointLimitViolationDeg;
	/** State the body must be in at the end: "standing", "flinch", "stagger", "falling", "lying" or "get_up". Active control only. */
	TOptional<FString> EndState;
	/** Every state the body must go through, in order: "standing>flinch>standing". Active control only. */
	TOptional<FString> StateSequence;
	/** The effectors together must have delivered at least this much contact impulse, N*s: they touched. */
	TOptional<double> MinEffectorImpulseNs;
	/** ...and at most this much: for a hand that must miss. */
	TOptional<double> MaxEffectorImpulseNs;
	/** Largest contact force any effector may have applied over one frame, N. Impacts count, not only pushing. */
	TOptional<double> MaxEffectorForceN;
	/** Bounds on the contact force of the hardest-pressing effector in the run's last frame, N: the force cap. */
	TOptional<double> MinEffectorFinalForceN;
	TOptional<double> MaxEffectorFinalForceN;
	/** Deepest any effector's sphere may be found inside a body of the character or the static world, cm. */
	TOptional<double> MaxEffectorPenetrationCm;
	/** Every effector that touched something must have arrived at least this fast, m/s: a strike was a strike. */
	TOptional<double> MinEffectorImpactSpeedMps;
	/** The body of the character each effector touched first must have moved at least this far from where it was, cm. */
	TOptional<double> MinStruckDisplacementCm;
	/** The body felt at least this much from the simulated bodies that touched it, hands and things alike (control.contact_impulse_ns). N*s. Active control only. */
	TOptional<double> MinFeltImpulseNs;
	/** The prop that went least far went at least this far from where it was put, at some moment; cm (props[].travel_cm). */
	TOptional<double> MinPropTravelCm;
	/** The prop that went furthest went at most this far; cm. */
	TOptional<double> MaxPropTravelCm;
	/** No prop was ever faster than this: nothing was launched; m/s (props[].max_speed_mps). */
	TOptional<double> MaxPropSpeedMps;
	/** Lowest the centre of mass and the capture point may get inside the support polygon while upright, cm. Active control only. */
	TOptional<double> MinComMarginCm;
	TOptional<double> MinCaptureMarginCm;
	/** Largest rise of the body's energy (kinetic plus gravitational) that no input explains, joules. */
	TOptional<double> MaxEnergyGainJ;
	/** The body must have gone into Falling and be at rest again within this time of it, seconds. Active control only. */
	TOptional<double> MaxRestAfterFallS;
	/** Deepest any shape of the body may be found inside the world, and two of its bodies inside each other, cm. */
	TOptional<double> MaxBodyPenetrationCm;
	TOptional<double> MaxSelfPenetrationCm;
	/** Mean angle between the driven muscles' targets and the bodies while the body stands, settled. Degrees. */
	TOptional<double> MaxPoseErrorMeanDeg;
	/** At the end of the run, a muscle's target is turned at least this far from the reference pose. Degrees. */
	TOptional<double> MinPoseOffsetDeg;
	/** At the end of the run, every foot placed by a "foot_target" event is at most this far from its point. cm. */
	TOptional<double> MaxFootTargetErrorCm;
	/** The balance assist's commanded force over body weight, averaged over the settled frames, at most this. Active control only. */
	TOptional<double> MaxAssistForceShareMean;
	/** At most this many steps while upright (control.steps). Active control only. */
	TOptional<double> MaxSteps;
	/** At least this many steps while upright (control.steps): the body was made to step. Active control only. */
	TOptional<double> MinSteps;
	/** Every step the controller made (control.recovery_steps) landed at most this far from its target; there was at least one. cm. */
	TOptional<double> MaxLandingErrorCm;
	/** The controller made at most this many steps for its balance or asked for (control.recovery_steps without the regrouping ones). */
	TOptional<double> MaxRecoverySteps;
	/** At the end the feet stand at most this far from their stance (control.stance_error_cm). cm. Active control only. */
	TOptional<double> MaxStanceErrorCm;
	/** L2 (C45): the controller made at least this many steps for its balance, chosen or asked for (control.recovery_steps without the regrouping ones). */
	TOptional<double> MinRecoverySteps;
	/** L2 (C46): at least this many steps by which the other foot followed a step (control.follow_step_count). */
	TOptional<double> MinFollowSteps;
	/** L2 (C46): at the end the middle of the feet is at least, at most this far over the floor from where it stood at first (control.stance.feet_travel_cm). cm. */
	TOptional<double> MinFeetTravelCm;
	TOptional<double> MaxFeetTravelCm;
	/** L2 (C46): at the end the feet's distance apart is at most this far from the stance's, and one foot at most this far ahead of the other (control.stance). cm. */
	TOptional<double> MaxFeetApartErrorCm;
	TOptional<double> MaxFeetForeAftCm;
	/** L2 (C46): no knee of a leg that carried the body bent further than this while upright (control.stance.support_knee_max_deg). */
	TOptional<double> MaxSupportKneeDeg;
	/** The body went into Flinch at most this many times. Active control only. */
	TOptional<double> MaxFlinches;
	/** The body doubled over exactly this many times (control.double_overs; reactions.double_over_*). Active control only. */
	TOptional<double> DoubleOvers;
	/** A hit on the head knocked the body down exactly this many times (control.knockdowns; reactions.knockdown_head_ns). Active control only. */
	TOptional<double> Knockdowns;
	/** The body got up at least this many times (control.get_up.successes). Active control only. */
	TOptional<double> MinGetUps;
	/** The body got up at most this many times: 0 for a body that is to be kept down. Active control only. */
	TOptional<double> MaxGetUps;
	/** The body began to get up at most this many times (control.get_up.attempts). Active control only. */
	TOptional<double> MaxGetUpAttempts;
	/** The body began to get up at least this many times: 2 for an attempt that has to be given up and tried again. Active control only. */
	TOptional<double> MinGetUpAttempts;
	/** The body told of exactly this many hits (control.hit_events; USandboxBodyController::OnBodyEvent). Active control only. */
	TOptional<double> HitEvents;
	/** The body told of exactly this many grabs (control.grab_events), and what it was last told is held is what the hands hold of it at the end. Active control only. */
	TOptional<double> GrabEvents;
	/** The hands changed between the ball and the open hand's plate exactly this many times in all (effectors.list.<hand>.shape_changes). */
	TOptional<double> EffectorShapeChanges;
	/** The hands' grips closed on something exactly this many times in all (effectors.list.<hand>.grips_on_body). */
	TOptional<double> EffectorGripsOnBody;
	/** The hands took hold of a body exactly this many times in all (effectors.list.<hand>.grabs). */
	TOptional<double> EffectorGrabs;
	/** The hands landed exactly this many blows in all: touches at a speed that gives the hand its blow's strength (effectors.list.<hand>.strikes). */
	TOptional<double> EffectorStrikes;
	/** The hands' grips slipped exactly this many times in all (effectors.list.<hand>.grab_slips). */
	TOptional<double> EffectorGrabSlips;
	/** The two points a grab holds together came at most this far apart (effectors.list.<hand>.max_grab_stretch_cm). cm. */
	TOptional<double> MaxGrabStretchCm;
	/** A hand held something for at least this many frames in all (effectors.list.<hand>.grab_frames). */
	TOptional<double> MinGrabFrames;
	/** The hands' grips were torn open by their load exactly this many times in all (effectors.list.<hand>.grab_overloads). */
	TOptional<double> EffectorGrabOverloads;
	/** The hands took a thing by its handle exactly this many times in all (effectors.list.<hand>.handle_grabs). */
	TOptional<double> EffectorHandleGrabs;
	/** The face took exactly this many asks for a named expression, and refused exactly this many (face.asks; Sandbox.Face). */
	TOptional<double> FaceAsksTaken;
	TOptional<double> FaceAsksRefused;
	/** The joint of a grab carried at most this force at the end of any frame it held (effectors.list.<hand>.max_grab_force_n; the last substep's). N. */
	TOptional<double> MaxGrabForceN;
	/** The pelvis's assist anchor ended at least this far, horizontally, from where it started: it followed the support. cm. */
	TOptional<double> MinPelvisAnchorShiftCm;
	/** The body leaned into a held push at least this far at some point (control.balance.lean_max_cm). cm. */
	TOptional<double> MinLeanCm;
};

/** How the body is driven. */
enum class EScenarioBodyControl : uint8
{
	/** No drives: a plain ragdoll. */
	Passive,
	/** Muscles and balance assist (USandboxBodyController): the character holds its spawn pose. */
	Active
};

/**
 * One scenario file from Scenarios/*.json. See Scenarios/README.md for the format.
 * Parsing is strict about what it reads: unknown event types, unknown expectations and malformed fields are errors. Other
 * keys it does not know (a "description", the suite's "known_failure") are not read.
 */
struct SANDBOXSCENARIO_API FScenarioSpec
{
	FString Name;
	double DurationS = 0.0;
	int32 FixedFps = 90;
	double CheckpointIntervalS = 0.5;
	/**
	 * Above 0: the run ends before DurationS once the body, with every event behind it, has been in the Standing
	 * state for this long without a break. For runs that only ask whether a body ends on its feet (the stand of
	 * get-ups): most of them stand long before the time allowed for the slowest is over.
	 */
	double EndWhenStandingS = 0.0;
	/** A pose database (Tools\\pose-prior.ps1) the body's poses are held against; relative to the repository. Empty: none. Active control only. */
	FString PosePrior;
	/** With these clips the run first makes that database of them and writes it, instead of reading it. */
	TArray<FString> PosePriorClips;

	/** Optional map package (e.g. /Game/Generated/Maps/TestRoom). Empty: the runner builds a bare floor. */
	FString MapPath;

	/** "props": things with mass put into the world before the first step. */
	TArray<FScenarioProp> Props;
	/** Adds the pieces with mass of the room spec whose map this scenario uses (Specs/rooms), but for those whose names the scenario already has. False with a reason if a spec cannot be read. */
	bool AddRoomProps(FString& OutError);

	FString MeshPath;
	FString PhysicsAssetPath;
	FVector SpawnLocationCm = FVector(0.0, 0.0, 150.0);
	/** Pitch, yaw, roll in degrees. */
	FRotator SpawnRotation = FRotator::ZeroRotator;
	/**
	 * A body laid down before the first step (`body.laid_deg`): spawned standing as above and its control started, then every body
	 * turned about the spawn location, a quarter turn backward about the body's left-right axis (on its back, the head where its back
	 * faced) and then this far about its own length (0 on its back, 90 on its right side, 180 on its front, -90 on its left side),
	 * and raised so that its lowest point is LaidHeightCm over the floor. A rig, as a pin is: the controller then finds its body lying.
	 */
	bool bLaid = false;
	double LaidTurnDeg = 0.0;
	double LaidHeightCm = 2.0;
	/** The turn, in the world, that takes the body spawned standing to lying as `body.laid_deg` asks (about the spawn point). */
	FQuat LaidRotation() const;
	/** Extra skeletal meshes that follow the body's pose (a MetaHuman face, for example). No collision. */
	TArray<FString> AttachedMeshPaths;
	/**
	 * "body.attached_grooms": grooms (hair: a MetaHuman's brows and haircut), each named by its binding asset, which names the groom and the
	 * attached mesh it was made for; the groom follows that mesh (the posed face with "body.face_controls"). An entry is the
	 * binding's path, or {"binding": path, "materials": [paths]}: the groom's material slots in order, as the MetaHuman's build
	 * gives them (its blueprint's overrides; without them the groom draws in its asset's own materials). Drawn only: no
	 * collision and no simulation.
	 */
	struct FGroom
	{
		FString Binding;
		TArray<FString> Materials;
	};
	TArray<FGroom> AttachedGrooms;
	/**
	 * "body.face_controls": the face (the attached mesh with a rig, DNA) posed by its own rig for these raw controls, for looking
	 * at it (USandboxFaceRigComponent): an object of controls held throughout ({"CTRL_expressions_jawOpen": 1}), or keys
	 * [{"time_s": 0, "controls": {...}}, ...], linear between them. Empty: the face follows the body as any attached mesh.
	 */
	TArray<FSandboxFaceKey> FaceKeys;
	/**
	 * "body.face_probe": moments at which the posed face is read as numbers, [{"t": 1.2, "label": "open"}, ...] (F1 of
	 * docs/face.md): where every vertex of the drawn face is, the rig's controls and its animated maps, written beside the metrics
	 * as face_probe.bin and face_probe.json (FSandboxFaceProbe; Tools\face-probe.ps1 reads the lids from them). It needs
	 * "body.face_controls", reads only, and its labels are also what Tools\face-film.ps1 writes on the pictures of those moments.
	 */
	struct FFaceProbeMoment
	{
		double TimeS = 0.0;
		FString Label;
	};
	TArray<FFaceProbeMoment> FaceProbe;
	/** False keeps the body kinematic in its reference pose: for portraits and rendering-cost scenes. */
	bool bSimulate = true;
	EScenarioBodyControl Control = EScenarioBodyControl::Passive;
	/**
	 * Whether a body that lies gets up by itself ("body.get_up"). Off unless a scenario asks for it: a scenario about
	 * a fall is about the fall, and its body stays where it came to rest. (In a session the body gets up.)
	 */
	bool bGetUp = false;
	/** Whether the body judges what moves near it (N5, perception.*): only when the scenario says so, so that the suite stays as it was. */
	bool bPerception = false;
	/** R10, step 2 ("seed"): what the body's choices draw from (FSandboxChance); 0, the default, draws nothing. */
	int32 Seed = 0;

	/** Start-up transient: "settled" metrics and expectations only look at the run after this time. */
	double SettleS = 2.0;

	/** Optional fixed camera for rendered runs. When unset the runner frames the body itself. */
	bool bHasCamera = false;
	FVector CameraLocationCm = FVector::ZeroVector;
	FVector CameraLookAtCm = FVector::ZeroVector;
	/** "camera.fov_deg": the camera's horizontal field of view (a close look at a face); the camera actor's own 90 if not given. */
	double CameraFovDeg = 0.0;
	/** "camera.follow": the camera keeps its offset from the point it looks at, and that point follows the pelvis over the floor
	 * (its height stays the file's): a body that travels or falls far stays in the picture. Rendered runs only. */
	bool bCameraFollow = false;

	TArray<FScenarioEvent> Events;
	FScenarioExpect Expect;

	/**
	 * Optional recording of the hands ("recording": a file of FSandboxTargetRecording, relative to the project
	 * directory unless absolute), replayed frame for frame in place of "effector" events; a scenario has one or
	 * the other. Its first frame is for the physics step that begins RecordingStartS after the start of the run:
	 * as old as the body of the session was when the recording began.
	 */
	FString Recording;
	double RecordingStartS = 0.0;

	bool HasEvent(const TCHAR* Type) const
	{
		return Events.ContainsByPredicate([Type](const FScenarioEvent& Event) { return Event.Type == Type; });
	}

	double FixedDt() const { return 1.0 / FixedFps; }
	int32 TotalFrames() const { return FMath::RoundToInt32(DurationS * FixedFps); }

	static bool FromJson(const TSharedPtr<FJsonObject>& Json, FScenarioSpec& OutSpec, FString& OutError);
	static bool FromString(const FString& Text, FScenarioSpec& OutSpec, FString& OutError);
	static bool LoadFile(const FString& FilePath, FScenarioSpec& OutSpec, FString& OutError);
	/** A scenario named on the command line as a full path: a bare name ("drop_passive") is Scenarios/<name>.json, a relative path is
	 * the project's. */
	static FString ResolveFile(const FString& Argument);
};
