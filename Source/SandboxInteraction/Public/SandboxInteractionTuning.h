#pragma once

#include "CoreMinimal.h"

class FSandboxParamStore;

/**
 * One kind of effector ("effectors.hand..."): a rigid body with real mass that a spring pulls toward its
 * target pose. The force cap is the player's strength; spring and damper set how quickly the body follows.
 */
struct FSandboxEffectorTuning
{
	/** Mass of the body, kg: the hand and the part of the arm that moves with it. */
	double MassKg = 0.0;
	/** Radius of the collision sphere, cm. Read when the effector is created. */
	double RadiusCm = 0.0;
	/** Pull toward the target position, N/m. */
	double StiffnessNPerM = 0.0;
	/** Damping as a time: damping force = stiffness x this x (velocity error). Seconds. */
	double DampingS = 0.0;
	/** Largest force the spring can apply, N, in any direction. */
	double MaxForceN = 0.0;
	/** Turn toward the target orientation, N*m/rad. */
	double AngularStiffnessNmPerRad = 0.0;
	double AngularDampingS = 0.0;
	/** Largest torque about each axis, N*m. */
	double MaxTorqueNm = 0.0;
	/**
	 * A body further than this from its target is put on the target at rest, cm: the way back for a hand
	 * left behind a wall. It is not physics, so every use is counted and reported.
	 */
	double SnapDistanceCm = 0.0;
	/**
	 * Where the body is when a tracked controller moves it, off the controller's grip pose, cm: toward the
	 * thumb along the handle, the way the palm faces, and toward the knuckles. The same numbers serve both
	 * hands (FSandboxTrackedTargetSource::BodyOffset mirrors them). Desktop and scripted hands do not read them.
	 */
	double OffsetThumbCm = 0.0;
	double OffsetPalmCm = 0.0;
	double OffsetKnucklesCm = 0.0;
	/**
	 * The turn from a tracked controller's grip pose to the hand's own frame, degrees. The hand's own frame is
	 * the same whatever moves it: x along the forearm toward the knuckles and the fingers, z toward the thumb,
	 * y through the palm. A fist strikes along x; an open hand's palm lies in the plane of x and z.
	 */
	double GripPitchDeg = 0.0;
	double GripYawDeg = 0.0;
	double GripRollDeg = 0.0;
	/**
	 * The grip above which the hand is a fist and below which it is open, and how far the grip has to pass it
	 * to either side before the hand changes: a grip that hovers does not flicker.
	 */
	double FistGrip = 0.0;
	double FistGripSlack = 0.0;
	/**
	 * The open hand as a flat plate in the hand's own frame, cm: its length along the fingers, its width
	 * across the palm, its thickness, and how far ahead of the body's centre its middle is. Always shown
	 * while the hand is open. With PalmCollides (1 or 0) it is also the body that collides then, in place of
	 * the ball, with a mass of its own.
	 */
	double PalmLengthCm = 0.0;
	double PalmWidthCm = 0.0;
	double PalmThicknessCm = 0.0;
	double PalmForwardCm = 0.0;
	double PalmCollides = 0.0;
	/**
	 * AQ-22 (decision 564): 1 makes the ball and the plate two shapes of the hand's one body, the shape that is not the hand switched
	 * out of collision and out of the mass, the mass by MassKg or PalmMassKg, one spring that is never let go; 0 (as before): two
	 * bodies, each with its spring, handed over as the grip changes. Read when the hand is made.
	 */
	double OneBody = 0.0;
	/**
	 * A grab. With Grab (1 or 0), a grip that closes while a simulated body is within GrabReachCm of the hand's
	 * shape takes hold of the nearest such body. The grip slips when the hand has been further than
	 * GrabSlipCm from its target for GrabSlipS (0 cm: it never slips), and is torn open when the joint has
	 * carried more than GrabMaxForceN for GrabOverloadS (0 N: never). A hand that holds something collides
	 * with no simulated body; having let go, it collides again once it lies no deeper than GrabClearCm in one
	 * (at most 1.5 cm, half the thickness of the open hand: deeper, its middle could be inside the body).
	 */
	double Grab = 0.0;
	double GrabReachCm = 0.0;
	double GrabSlipCm = 0.0;
	double GrabSlipS = 0.0;
	double GrabMaxForceN = 0.0;
	double GrabOverloadS = 0.0;
	double GrabClearCm = 0.0;
	/**
	 * A thing that is held (not a limb of a character) keeps the direction it was taken in: a spring of
	 * GrabHoldNmPerRad with damping GrabHoldDampingS and a torque cap of GrabHoldMaxTorqueNm between the hand
	 * and the thing. 0 N*m/rad: it only hangs from the hand's point.
	 */
	double GrabHoldNmPerRad = 0.0;
	double GrabHoldDampingS = 0.0;
	double GrabHoldMaxTorqueNm = 0.0;
	/** A thing that names a handle is taken by it when the hand closes within this distance of the handle, cm (0: never). */
	double GrabHandleCm = 0.0;
	/** For how long after that the two held points may be apart without it counting as the joint's stretch, s: the handle is being drawn in. */
	double GrabDrawS = 0.0;
	/**
	 * Above 0.5 a handle is taken in the fist (decision 483): its line, the handle's x, laid across the palm from the little finger's side
	 * to the index's, through the middle of the four knuckles moved GrabGripBackCm toward the wrist and GrabGripPalmCm out of the palm,
	 * turned GrabGripTiltDeg toward the fingertips, the thing's longer part out of the thumb's side. 0: held as it lay when taken.
	 * Needs the visible hand's bones (effectors.hand.mesh).
	 */
	double GrabHandleGrip = 0.0;
	double GrabGripBackCm = 0.0;
	double GrabGripPalmCm = 0.0;
	double GrabGripTiltDeg = 0.0;
	/**
	 * Above 0.5 (decision 495) the handle's line lies out of the knuckles' row by GrabGripSkinCm, where the palm's skin is, and by the
	 * handle's own half thickness toward the palm, measured on the held body's shapes as the hand closes, so that its surface lies on the
	 * skin and not in it, whatever the thing; GrabGripPalmCm is then not read. 0: GrabGripPalmCm out of the row for every handle.
	 */
	double GrabGripFit = 0.0;
	/**
	 * Above 0.5 (item 7 of the owner's list of 8 December 2026, a thing passed from hand to hand): the line grab_grip_fit 2 or 3 lays a
	 * handle on is taken the way of the hand's own grip axis, which the thing's way along it was chosen against, before the thing is
	 * turned onto it. The left hand's searched line points the other way: a second hand on a stick the first holds turned it end for
	 * end, about 165 degrees, against the other fist. 0: the line as the search gives it.
	 */
	double GrabLineSense = 0.0;
	double GrabGripSkinCm = 0.0;
	/**
	 * A blow. A hand that meets something while it moves faster than StrikeSpeedMps has, for StrikeS, a higher
	 * force cap and a stiffer spring: the arm's push behind the fist. How much higher grows with the speed, up
	 * to StrikeForceN and StrikeStiffnessNPerM at StrikeFullSpeedMps. Pushing, holding and dragging keep the cap
	 * and the spring above. StrikeForceN at or below that cap: no blows.
	 */
	double StrikeForceN = 0.0;
	double StrikeStiffnessNPerM = 0.0;
	/** A blow is carried through: while it lasts the fist is asked to be at least this far beyond where it landed, the way it came (as much of it as the blow has of its strength), though its target stops short or goes back. cm. */
	double StrikeThroughCm = 0.0;
	/**
	 * After a blow the fist springs back to the hand, which is often on its way back: it is out of it (cm) and what it
	 * meets on that way is no new blow. A blow may begin again once the fist is within this of its target. 0: at once.
	 */
	double StrikeReturnCm = 0.0;
	/**
	 * Above 0.5 a thing in the hand strikes as a fist does: the hand's cap and spring of a blow, graded by the speed of the point
	 * of the thing that met a simulated body, and for the blow the thing is held and turned StrikeHoldScale times as firmly.
	 */
	double StrikeHeld = 0.0;
	double StrikeHoldScale = 0.0;
	/** The speed of the point that met something at which a blow of a thing has all of its strength, m/s (a fist's is StrikeFullSpeedMps). */
	double StrikeHeldFullSpeedMps = 0.0;
	/**
	 * Decision 521: above 0.5 the hand's angular drive is damped toward the spin of its target (its turn from the frame before over the
	 * frame's time), as the linear drive is toward the target's velocity, and not toward no spin: a bat swung in 0.28 s trailed its
	 * target by 90 degrees and missed the body. The stiffness and the cap (the wrist's) are unchanged. 0: damped toward no spin.
	 */
	double SpinTarget = 0.0;
	/**
	 * Decision 536: a thing held in the hand is turned with the hand as a person's arm turns it. Above 0 the wrist's angular drive and
	 * the hold on the thing are made firm enough for the thing's own inertia about the hand to follow at this angular frequency, rad/s
	 * (a stiffness of the inertia times its square), never less than their own values, and their torque raised to as much as
	 * HeldTurnMaxTorqueNm. A thing light or short enough that the wrist's own values already turn it so (the box of 0.5 kg) is held as
	 * before, and a body held is not a thing. With the wrist's own 20 N*m a bat trailed its target by 60 to 100 degrees. 0: the wrist's own.
	 */
	double HeldTurnRadS = 0.0;
	/** The most torque the wrist and the hold are raised to for a held thing, N*m (the arm behind the wrist). */
	double HeldTurnMaxTorqueNm = 0.0;
	/** The heaviest thing so turned, kg: a heavier one (a chair, a crate) is not swung from the wrist and keeps the wrist's own values. */
	double HeldTurnMaxKg = 0.0;
	double StrikeS = 0.0;
	double StrikeSpeedMps = 0.0;
	double StrikeFullSpeedMps = 0.0;
	double PalmMassKg = 0.0;
	/** Above the radius: the effector is an upright capsule of this half height, cm (the player's body). 0: a ball. */
	double HalfHeightCm = 0.0;
	/**
	 * The visible hand (docs/active-ragdoll.md, section 8, item 4; decision 76). Above 0.5 a hand is shown as the engine's XR mannequin's
	 * hand of its side (Content/XRMannequins, copied by Tools/fetch-stock-content.ps1) instead of the ball and the plate: a mesh with no
	 * collision, laid on the hand's own frame by its bones (FSandboxHandRig), its wrist MeshWristBackCm behind the body's centre along the
	 * fingers and moved MeshPalmCm toward where the palm faces, its fingers posed by our own arithmetic from the grip: at grip 0 every
	 * finger joint bent from the mesh's reference pose by MeshOpen*Deg (base, middle, tip; negative is straighter), at grip 1 by
	 * MeshFist*Deg; the thumb's two outer joints by MeshThumbOpenDeg and MeshThumbFistDeg, its base across the palm by MeshThumbAcrossDeg
	 * at grip 1. The fingers go from one to the other in MeshCloseS. Nothing of the physics changes. Mesh and where it lies are read when
	 * the hand is made; the angles at any time. 0: the ball and the plate.
	 */
	double Mesh = 0.0;
	double MeshWristBackCm = 0.0;
	double MeshPalmCm = 0.0;
	double MeshOpenBaseDeg = 0.0;
	double MeshOpenMiddleDeg = 0.0;
	double MeshOpenTipDeg = 0.0;
	double MeshFistBaseDeg = 0.0;
	double MeshFistMiddleDeg = 0.0;
	double MeshFistTipDeg = 0.0;
	double MeshThumbOpenDeg = 0.0;
	double MeshThumbFistDeg = 0.0;
	double MeshThumbAcrossDeg = 0.0;
	double MeshCloseS = 0.0;
	/**
	 * Fingers that close around what a grab holds (with Mesh; stage 2b of docs/recon/window3_plan.md). Above 0.5, while the hand holds
	 * a body, each finger closes only as far as it can without its joints and tip, as balls of MeshWrapFingerCm, lying in the held body:
	 * a query of that body's shape that reads only. 0: every finger closes as the grip says.
	 */
	double MeshWrap = 0.0;
	double MeshWrapFingerCm = 0.0;
	/**
	 * Above 0.5 (with MeshWrap; decision 495) a finger closes on what it holds joint by joint, as a hand's does: all its joints together
	 * until its first segment lies on the thing, then the two outer ones until the middle segment does, then the last until its tip does;
	 * a segment that would start in the thing is opened until it is not. The finger then wraps round a handle and does not stop at the
	 * first touch of its tip. 0: the whole finger at one share, the furthest at which none of it touches.
	 */
	double MeshWrapJoints = 0.0;
	/** How far the fingers come together as they close (decision 495): at a finger's full curl its knuckle turned in the palm's plane by
	 * this share of the turn that lays it parallel to the middle finger; in proportion on the way. 0 the mesh's own spread. */
	double MeshTogether = 0.0;
	/** grab_grip_fit 2: the angles, degrees, of the four fingers' base and middle joints in a tight grip (decision 495); the handle is laid
	 * where those two segments of each finger touch it, the line through the four places. */
	double GrabGripBaseDeg = 0.0;
	/** grab_grip_fit 2: the gap, cm, the handle keeps from the palm's skin (the mesh's points that no finger joint of the four moves, the
	 * thumb's base), below 0 the flesh pressed in by as much; the fingers' bend is scaled down from grab_grip_base_deg and
	 * grab_grip_middle_deg until the handle they hold keeps it. */
	double GrabGripPalmClearCm = 0.0;
	/** grab_grip_fit 3: how far, cm, a finger's skin may press into the held handle as it closes on it (the pads of a hand that grips
	 * flatten on it); 0 the fingers stop where their skin meets it. */
	double GrabGripPressCm = 0.0;
	/** grab_grip_fit 3: the thumb's base turned this many degrees out from the palm before it closes round a handle (the thumb's
	 * open angle of its base, 0 as an empty hand opens it): the handle can lie against the palm and the thumb wrap it from outside. */
	double GrabGripThumbOutDeg = 0.0;
	/** Above 0 (with mesh_wrap_joints): a finger's segment touches the held body when a point of its own skin (the mesh's points whose
	 * largest weight is that segment's bone) comes within this many cm of it, instead of the balls of mesh_wrap_finger_cm. */
	double MeshWrapSkinCm = 0.0;
	double GrabGripMiddleDeg = 0.0;
	/**
	 * The hand's bodies fitted to the visible hand (with Mesh; stage 2c of docs/recon/window3_plan.md). Above 0.5 the sizes are taken
	 * from the mesh's bones as the hand is made: the fist's box (its wrist, every finger joint and tip at grip 1, grown by MeshFitSkinCm
	 * all round) is laid with its middle on the ball's centre and the ball given the volume of the ellipsoid in that box; the open hand's
	 * box (the wrist, the four fingers' joints and tips at grip 0, grown the same way) becomes the plate (its length, width, thickness and
	 * how far ahead its middle is along the fingers; the plate stays on the hand's axis). The mesh then lies where its fist is the ball, not
	 * by MeshWristBackCm and MeshPalmCm. Read when the hand is made, as Mesh is. 0: the files' radius_cm and palm_*.
	 */
	double MeshFit = 0.0;
	double MeshFitSkinCm = 0.0;
};

/** A spring with a force cap, as the drag handle uses it ("tools.drag..."). */
struct FSandboxSpringTuning
{
	double StiffnessNPerM = 0.0;
	double DampingS = 0.0;
	double MaxForceN = 0.0;
};

/** The desktop pawn's hands and tools ("tools..."). */
struct FSandboxToolTuning
{
	/** Where a resting hand is held, relative to the camera: forward, to its own side and down. cm. */
	double HandRestForwardCm = 0.0;
	double HandRestSideCm = 0.0;
	double HandRestDownCm = 0.0;
	/** How far in front of the camera a reaching hand goes, cm, and how fast its target travels, m/s. */
	double HandReachCm = 0.0;
	double HandReachSpeedMps = 0.0;
	/** How fast an open desktop hand travels, m/s: a reach, not a punch. */
	double HandOpenReachSpeedMps = 0.0;
	/** A desktop fist that is sent at something the camera aims at goes this far through it, cm (an open hand reaches as far as the wheel has set). */
	double HandThroughCm = 0.0;
	/**
	 * The desktop's slap (M4's verb table; the Z key): the right hand, open, is drawn out to the side of the point aimed at, SlapSideCm
	 * from it at its height, at SlapWindupSpeedMps, swung across through it and SlapThroughCm beyond at SlapSpeedMps, and goes back to
	 * its rest at the hands' reach speed. The open hand's flat faces look sideways, the way it swings.
	 */
	double SlapSideCm = 0.0;
	double SlapThroughCm = 0.0;
	double SlapSpeedMps = 0.0;
	double SlapWindupSpeedMps = 0.0;
	/** The slap's line goes this far into what is aimed at, along the line of sight, cm: across the surface itself it only brushes it. */
	double SlapDepthCm = 0.0;
	/**
	 * The desktop's kick. The foot rests below the camera (forward, to the right and down from it, the camera
	 * taken as level), and a kick draws it up to its chamber (KickChamberCm), then drives it through to KickThroughCm
	 * beyond the point that is aimed at, at KickSpeedMps, and back. KickReachCm is as far as a kick goes from where the foot rests: a point
	 * further away is kicked toward, that far, and with nothing aimed at the kick goes that far ahead.
	 */
	double KickRestForwardCm = 0.0;
	double KickRestRightCm = 0.0;
	double KickRestDownCm = 0.0;
	double KickSpeedMps = 0.0;
	double KickThroughCm = 0.0;
	/** A kick's thrust begins this far before the point that is aimed at, at that point's height: the foot comes up to there first. cm. */
	double KickChamberCm = 0.0;
	double KickReachCm = 0.0;
	/** The force the foot is held with while it rests, N: it follows the player and pushes nothing. */
	double KickRestForceN = 0.0;
	/** For how long after a kick the foot keeps its whole strength, s: it comes home at speed and has to be stopped there. */
	double KickSettleS = 0.0;

	/** Impulse tool: the impulse a click applies, N*s, and the factor one notch of the wheel changes it by. */
	double ImpulseNs = 0.0;
	double ImpulseWheelFactor = 0.0;

	/** Drag tool: the spring that pulls the grabbed body's point toward the handle, N/m, its damping time, s, and its force's cap, N. */
	FSandboxSpringTuning Drag;

	/** The factor one notch of the wheel changes a distance by: a hand's reach, the length of the drag handle. */
	double WheelDistanceFactor = 0.0;

	/** Free camera: speed in m/s, the factor of the "fast" key and degrees turned per count of the mouse. */
	double CameraSpeedMps = 0.0;
	double CameraFastFactor = 0.0;
	double CameraLookDegPerCount = 0.0;

	/** Slow motion: the world makes one step in this many frames. A whole number. */
	double SlowMotionDivisor = 0.0;

	/**
	 * In a headset: how far from what the session looks at the middle of the play space is put, cm, and how
	 * high above the floor the hands wait until their controllers are tracked, cm.
	 */
	double HeadsetStandDistanceCm = 0.0;
	double HeadsetHandsHeightCm = 0.0;
	/**
	 * In a headset: a tracked pose that moves faster than this in one frame, m/s, is a jump of the tracking
	 * and not a motion of the hand; and the speed, m/s, on top of the controller's own, at which a hand's
	 * target catches up with a controller that jumped or was found again.
	 */
	double HeadsetMaxHandSpeedMps = 0.0;
	double HeadsetCatchUpSpeedMps = 0.0;
	/**
	 * In a headset: for how long, s, a pose that the runtime gives without tracking the controller is still
	 * followed. A controller that leaves the cameras' sight for a moment in a swing is carried on by its
	 * gyroscope well enough; one that stays out of sight wanders, and its hand is then left where it was.
	 */
	double HeadsetEstimatedFollowS = 0.0;
	/**
	 * In a headset: how much of the target's linear velocity is the runtime's (1) and how much the difference
	 * of the last two poses (0). The runtime's trails its own poses; see docs/testing.md, M4 part 1, step 3.
	 */
	double HeadsetRuntimeVelocityShare = 0.0;
	/**
	 * In a headset: both grips held closed for this long, s, with both hands this far above the eyes, cm, begin
	 * a new take (ASandboxPawn::RequestNewTake). A hold of 0: never.
	 */
	double HeadsetNewTakeHoldS = 0.0;
	double HeadsetNewTakeRaiseCm = 0.0;
	/** In a headset: the contact force of a hand, N, at which its controller vibrates at full strength. */
	double HeadsetHapticFullN = 0.0;
	/** In a headset: how long, s, and how strongly, 0 to 1, both controllers vibrate when a take begins. */
	double HeadsetTakeBuzzS = 0.0;
	double HeadsetTakeBuzzStrength = 0.0;
	/**
	 * In a headset: a new take puts the player back where the session first put them, the head at arm's length before the character
	 * (the fifth window of 28 November 2026: a character put back where the player had walked to was put into the player's body and
	 * thrown); the view is black as it is put there and clears over this long, s. 0: it clears at once.
	 */
	double HeadsetTakeFadeS = 0.0;
	/** In a headset: how long, s, and how strongly, 0 to 1, a controller vibrates when one of its face buttons gives the body a command (R10). */
	double HeadsetCommandBuzzS = 0.0;
	double HeadsetCommandBuzzStrength = 0.0;
	/**
	 * In a headset: a command the body refuses buzzes twice, each pulse as long and as strong as an accepted one's, with this pause
	 * between them, s (the owner's session of 29 November 2026: X pressed by a standing body was refused, and the refusal was felt as an
	 * acceptance: "nothing happened").
	 */
	double HeadsetRefusedBuzzGapS = 0.0;
	/**
	 * FR-46, the kick in a headset (the fourth window of 28 November 2026, decision 84): 1 makes the desktop's kicking foot under the head
	 * (tools.kick.*, effectors.foot), sent by the left controller's second face button (Y, the Touch profile's; Index's B) at what the head
	 * looks at, and back; 0 makes no foot and the button does nothing (as before, bit for bit).
	 */
	double HeadsetKick = 0.0;
	/** How far ahead of the head the headset's foot rests (tools.kick.rest_right_cm and rest_down_cm as on the desktop), cm. */
	double HeadsetKickRestForwardCm = 0.0;
	/**
	 * AQ-19, the solver's wait for its rebuild in a session (FScenarioStage::KeepSolverInStep): 1 waits before every substep, as every
	 * scenario's run does; 0 waits only once a recording begins (and from the first frame with -Record), so a session that records nothing
	 * does not pay for a repeatability nobody replays. Read when the session's scene is made; read by the session, not the pawn.
	 */
	double HeadsetSolverInStep = 0.0;
	/**
	 * AQ-17 (decision 565): 1 keeps the world's time with the clock in a headset: each frame is k fixed steps long, k the frames of the
	 * scenario's step the clock says have passed (1 or 2), so a missed frame is caught up and the solver's substep never changes; k is
	 * written into the recording. The session refuses to go on if the headset shows frames sooner than every 1/90 s. With the made-up headset
	 * (play.ps1 -Demo -Walk) the frames it misses are made up too. 0, as before: every frame one step. Read when the session starts.
	 */
	double HeadsetRealTimeStep = 0.0;
	/**
	 * AQ-18 (decision 566): 1 reads the controllers as actions handed to the headset's runtime (OpenXR) when play begins (FSandboxXRActions:
	 * grip, trigger, stick and two face buttons a hand), and the made-up headset puts its values into the same actions; 0, as before: the
	 * engine's keys of every controller profile are asked. Read when the pawn begins to play.
	 */
	double HeadsetXrActions = 0.0;

	/**
	 * In a headset, the player's movement (FR-42, FSandboxLocomotion). The right stick moves the player in every
	 * direction, relative to where the head looks, at a speed in proportion to how far it is tilted past a dead zone
	 * (a share of the full tilt), up to HeadsetMoveSpeedMps at full tilt; the speed goes from rest to full and back in
	 * HeadsetMoveEaseS (0: at once).
	 */
	double HeadsetMoveSpeedMps = 0.0;
	double HeadsetMoveDeadZone = 0.0;
	double HeadsetMoveEaseS = 0.0;
	/**
	 * The left stick tilted to a side past HeadsetSnapPress (a share of the full tilt) turns the player about the head by
	 * HeadsetSnapTurnDeg that way, once; the next turn waits until the stick has come back under HeadsetSnapRelease.
	 * 0 degrees: no turning.
	 */
	double HeadsetSnapTurnDeg = 0.0;
	double HeadsetSnapPress = 0.0;
	double HeadsetSnapRelease = 0.0;
	/** The edges of the view darken while the player moves by the stick: this much at full speed, 0 to 1, in proportion below it. 0: never. */
	double HeadsetVignette = 0.0;
	/**
	 * The view darkens as the eyes come within this distance of the surface of the NPC or of the furniture, cm, and is
	 * black at the surface and inside (the owner's decision 25: the head may go in, the view goes dark). 0: never.
	 */
	double HeadsetHeadFadeCm = 0.0;
	/**
	 * The player's own body (the effector "body", effectors.body). It stays where it is while the head is within
	 * HeadsetBodyLeanCm of it, so that the player leans over a table or a body without pushing it, and follows the head
	 * beyond that at HeadsetBodyFollowSpeedMps at most (a target never jumps). Its bottom is HeadsetBodyFloorGapCm above
	 * the floor. The stick's motion toward whatever presses the body back fades from HeadsetBodyBlockedN of that push to
	 * none at HeadsetBodyStoppedN: the player cannot walk through the NPC or the furniture, and slides along them.
	 */
	double HeadsetBodyLeanCm = 0.0;
	double HeadsetBodyFollowSpeedMps = 0.0;
	double HeadsetBodyFloorGapCm = 0.0;
	double HeadsetBodyBlockedN = 0.0;
	double HeadsetBodyStoppedN = 0.0;
	/**
	 * A thing's own surface (item 5 of the owner's list of 8 December 2026, the bounce and the roll): 1 gives every prop that names
	 * a "surface" (in its scenario or its Specs/props shape) a material of its own, its friction and restitution, and a turned
	 * thing its resistance to rolling; 0: every prop has the engine's material (friction 0.7, restitution 0.3) and none, as before. Read as a prop is
	 * made (FScenarioStage::SpawnProps).
	 */
	double PropsSurface = 0.0;
};

/**
 * Everything tunable on the player's side. The values live in Config/Tuning (effectors.json, tools.json)
 * and reach the code through FromParams; a default-constructed tuning is empty and does not validate.
 */
struct SANDBOXINTERACTION_API FSandboxInteractionTuning
{
	FSandboxEffectorTuning Hand;
	/**
	 * The kicking foot: the same body on the same kind of spring, with a leg's mass and strength. Of an
	 * effector's values it has those of the body and its spring; what makes a hand a hand (the grip, the open
	 * hand, the grab, the place on a controller) it has not, and those stay 0: a foot is always a fist.
	 */
	FSandboxEffectorTuning Foot;
	/** The player's own body: an upright capsule on a spring with a force cap, that pushes what is in its way instead of passing through it. */
	FSandboxEffectorTuning Body;
	FSandboxToolTuning Tools;

	/** Tells a parameter store the names of this module and adds the range checks of Validate to it. */
	static void DeclareParams(FSandboxParamStore& Params);

	/** False with a reason if a value is missing or does not validate. */
	static bool FromParams(const FSandboxParamStore& Params, FSandboxInteractionTuning& OutTuning, FString& OutError);

	bool Validate(FString& OutError) const;

	/** Every number by name ("effectors.hand.mass_kg"), in a fixed order. */
	void ListValues(TArray<TPair<FString, double>>& OutValues) const;
	bool HasSameValues(const FSandboxInteractionTuning& Other) const;

	/** The tuning of one kind of effector ("hand"); null for a kind that does not exist. */
	const FSandboxEffectorTuning* Effector(FName Kind) const;
};
