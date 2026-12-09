#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "SandboxGrabJoint.h"
#include "SandboxHandRig.h"
#include "SandboxInteractionTuning.h"
#include "SandboxTargetSource.h"
#include "SandboxWorldSpring.h"
#include "SandboxEffectorComponent.generated.h"

class UStaticMeshComponent;
class UPoseableMeshComponent;
class USkeletalMesh;
class USandboxEffectorComponent;
struct FCollisionShape;

/** What one effector has done since it was started. For result files and the HUD. */
struct FSandboxEffectorStats
{
	/** Sum of the sizes of all contact impulses on the effector, N*s. */
	double ContactImpulseNs = 0.0;
	/**
	 * Largest net contact impulse received within one frame, N*s. Divided by the frame time it is a force,
	 * which may well exceed the spring's cap: a moving hand that is stopped gives up its momentum too.
	 */
	double MaxFrameImpulseNs = 0.0;
	/** Net contact impulse of the last completed physics step, N*s: what the hand is pressing with now. */
	double LastFrameImpulseNs = 0.0;
	/** Frames in which the effector touched something. */
	int32 ContactFrames = 0;
	/** Contact impulse by what was touched: the bone of a skeletal body, the actor's name otherwise. N*s. */
	TMap<FName, double> ImpulseByBody;
	/** Furthest the body was from its target, cm, and the fastest it moved, cm/s. */
	double MaxGapCm = 0.0;
	double MaxSpeedCmS = 0.0;
	/** Largest force the spring law asked for before the cap, N. */
	double MaxDemandN = 0.0;
	/** Times the body was put back on its target because it was further away than the snap distance. */
	int32 Snaps = 0;
	/** Times the hand changed from the ball to the open hand's plate or back (effectors.hand.palm_collides). */
	int32 ShapeChanges = 0;
	/**
	 * Times the grip closed while the open hand lay on something, and what it lay on the last time (named as
	 * in ImpulseByBody). Such a hand does not become a fist there: it is what a grab starts from (M4 part 3).
	 */
	int32 GripsOnBody = 0;
	FName LastGripped;
	/**
	 * Grabs (effectors.hand.grab): times a closing grip took hold of a simulated body, what it held the last
	 * time (named as in ImpulseByBody), the frames it held something, the times the grip slipped because the
	 * hand was left too far behind its target, the times what it held ceased to exist, and the furthest the
	 * two held points came apart, cm.
	 */
	int32 Grabs = 0;
	FName LastGrabbed;
	int32 GrabFrames = 0;
	int32 GrabSlips = 0;
	int32 GrabsLost = 0;
	double MaxGrabStretchCm = 0.0;
	/**
	 * The times the grip was torn open by the joint's own load (effectors.hand.grab_max_force_n), the largest
	 * force the joint carried at the end of a frame it held, N, and the sum of that force over those frames
	 * (for a mean). The engine keeps a joint's force of the last substep only: a jolt in a frame's first
	 * substep is not in these.
	 */
	int32 GrabOverloads = 0;
	double MaxGrabForceN = 0.0;
	double GrabForceSumN = 0.0;
	/** Blows: times the hand, having come fast, met something and had the higher cap for a moment (effectors.hand.strike_force_n). */
	int32 Strikes = 0;
	/** Of the grabs, those that took a thing by its handle (a point the thing names; effectors.hand.grab_handle_cm). */
	int32 HandleGrabs = 0;
	/**
	 * The first thing the effector ever touched (named as in ImpulseByBody), and how fast the effector was
	 * moving at the start of the physics step in which that happened, cm/s: the speed a strike arrived with.
	 */
	FName FirstTouched;
	double FirstContactSpeedCmS = 0.0;
};

/**
 * The open hand as a body: a flat box (USandboxEffectorComponent makes one the first time its hand opens).
 * It exists as a class of its own only to let go of its spring before its body is destroyed.
 */
UCLASS()
class SANDBOXINTERACTION_API USandboxPalmComponent : public UBoxComponent
{
	GENERATED_BODY()

public:
	USandboxPalmComponent();

	virtual void PostInitProperties() override;
	virtual void OnDestroyPhysicsState() override;

	TWeakObjectPtr<USandboxEffectorComponent> Hand;
};

/**
 * One of the player's hands as the physics world sees it: a body with real mass, pulled toward a target pose
 * by a spring with a force cap (FSandboxWorldSpring). It is never kinematic while it is the hand: a kinematic
 * hand has infinite mass and launches whatever it touches. What it touches it knows nothing about; the other
 * body feels the contact through its own contact events.
 *
 * No gravity acts on it: the arm that would carry the hand is not simulated, and its strength, the force
 * cap, should not be spent on the hand's own weight. Continuous collision detection is on.
 *
 * A fist is a ball: the sphere component itself, with a mesh of the same size attached so that it can be
 * seen. An open hand (the target's grip below effectors.hand.fist_grip) is shown as a flat plate, and with
 * effectors.hand.palm_collides it is one: a second body, a box, takes the ball's place, with the ball's pose
 * and motion, its own spring and its own mass, and gives it back when the hand closes. Only one of the two
 * collides and is simulated at a time; a hand that never opens never has the second. Whoever wants to know
 * where the hand is asks GetHandTransform and its like, not the component.
 *
 * With effectors.hand.grab, a grip that closes with a simulated body within reach of the hand takes hold of it: a
 * joint keeps the hand's own point and that body together (FSandboxGrabJoint) until the grip opens, the
 * hand is left too far behind its target (the grip slips), the joint carries more than it may for too long
 * (the grip is torn open), the hand is put back on a target past snap_distance_cm, or the body is gone. A grip that closes in the
 * air is a fist. The hand knows nothing of what it holds; the held body is pulled as by any other force,
 * and the force is the hand's own spring's, with its cap. A hand that holds something collides with no
 * simulated body (it holds a point), and does again once it has let go and lies no deeper in one than
 * effectors.hand.grab_clear_cm.
 *
 * The owner gives it a target and calls Update once per frame, before the physics step.
 */
UCLASS()
class SANDBOXINTERACTION_API USandboxEffectorComponent : public USphereComponent
{
	GENERATED_BODY()

public:
	USandboxEffectorComponent();

	/**
	 * Makes the body at Pose and ties it to its spring. Call on a registered component. False with a reason
	 * if it was started already, the sphere mesh or the visible hand's mesh and bones cannot be loaded, or no physics body was created.
	 */
	bool Start(FName InId, const FSandboxEffectorTuning& InTuning, const FTransform& Pose, FString& OutError);

	/** New mass, spring and caps. The radius and the plate's size cannot change after Start. */
	void ApplyTuning(const FSandboxEffectorTuning& InTuning);

	/**
	 * The share of the spring's force cap the effector has from now on, 0 to 1. Update sets it from the
	 * target's strength (FSandboxEffectorTarget::Strength), which is 1 unless a source says otherwise.
	 */
	void SetForceShare(double Share);

	/** The pose to pull toward from the next Update on. */
	void SetTarget(const FSandboxEffectorTarget& InTarget) { Target = InTarget; }
	const FSandboxEffectorTarget& GetTarget() const { return Target; }

	/** Once per frame, before the physics step: hands the target to the spring and keeps the record. */
	void Update(float DeltaTime);

	FName GetId() const { return Id; }
	/** True while the hand is a fist: it closes above the tuning's fist grip plus fist_grip_slack and opens below it less that. A new hand is a fist. */
	bool IsFist() const { return bFist; }
	/** True while the open hand's plate is the body that collides. */
	bool IsPalmActive() const { return bPalmActive; }
	/** True while the hand holds a body, and what it holds (the bone of a skeletal body, None otherwise). */
	bool IsGrabbing() const { return Grab.IsAttached(); }
	FName GetGrabbedBone() const { return Grab.GetBone(); }
	/**
	 * True while the hand does not collide with simulated bodies: while it holds something, and after it has
	 * let go until it lies no deeper in one than effectors.hand.grab_clear_cm. Such a hand is not in anything it could have gone through.
	 */
	bool IsPassingBodies() const { return bPassesBodies; }
	/** The thing this hand held and let go of no more than Frames frames ago (a throw's), or none: for the runner's measure only. */
	const UPrimitiveComponent* GetThingLetGoWithin(int64 Frames) const { return Frame - LetGoFrame <= Frames ? LetGoThing.Get() : nullptr; }
	/** The force the hand held on with in the last physics substep, N; 0 while it holds nothing. */
	double GetGrabForceN() const { return GrabForceN; }
	/** The pull of a hold on what is held, N, world: along the way the hand's spring pulls it, as strong as the joint carries. Zero while it holds nothing. */
	FVector GetGrabPullN() const;
	UPrimitiveComponent* GetGrabbedComponent() const { return Grab.GetComponent(); }
	const FSandboxEffectorTuning& GetTuning() const { return Tuning; }
	const FSandboxEffectorStats& GetStats() const { return Stats; }
	/** Largest net contact force over one frame so far, N. */
	double GetMaxContactForceN() const { return FrameDt > 0.0 ? Stats.MaxFrameImpulseNs / FrameDt : 0.0; }
	/** Net contact force over the last completed physics step, N. A hand held against something reads its force cap. */
	double GetContactForceN() const { return FrameDt > 0.0 ? Stats.LastFrameImpulseNs / FrameDt : 0.0; }
	/** The same as a vector, N, world: the way the contacts pushed the effector (the player's body is held back by it). */
	FVector GetContactPushN() const { return FrameDt > 0.0 ? LastFrameImpulseNs / FrameDt : FVector::ZeroVector; }
	/** Distance from the body to its target now, cm. */
	double GetGapCm() const { return ActiveSpring().GetGapCm(); }
	/** The force the spring law asked for at the last Update, before its cap, N. */
	double GetDemandN() const { return ActiveSpring().GetDemandN(); }

	/** The hand's own frame in the world, from the body that is the hand now: the ball's pose, or the plate's held point. */
	FTransform GetHandTransform() const;
	/** The velocity of the hand's origin, cm/s. */
	FVector GetHandVelocity() const;
	/** The mass of the body that is the hand now, kg. */
	double GetHandMassKg() const;
	/**
	 * The hand's shape for a scene query: the shape, where its middle is and how it is turned, and half its
	 * smallest extent, cm (the ball's radius, half the plate's thickness): no body can be deeper in another
	 * than that without having gone through.
	 */
	void GetProbe(FCollisionShape& OutShape, FVector& OutCenter, FQuat& OutRotation, double& OutThinHalfCm) const;

	/**
	 * The object type of the player's own body ("PlayerBody" in Config/DefaultEngine.ini). The body has it, and every
	 * other effector, a hand's plate among them, ignores it: the player's hands and feet pass through the player's
	 * body, which blocks everything else.
	 */
	static constexpr ECollisionChannel PlayerBodyChannel = ECC_GameTraceChannel1;

	/** True for an upright capsule (effectors.body: a half height above the radius), false for a ball. */
	bool IsCapsule() const { return Tuning.HalfHeightCm > Tuning.RadiusCm; }

	/** A ball, or for the player's body an upright capsule (effectors.body.half_height_cm). */
	virtual void UpdateBodySetup() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

	/** Hands and feet are made to ignore the player's own body here, once the collision profile is applied. */
	virtual void PostInitProperties() override;
	/** The spring lets go here, while the body it holds still exists. */
	virtual void OnDestroyPhysicsState() override;
	/** The meshes and the plate that ride on the hand go with it. */
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

	/** For the plate: its spring, and a grab it holds, let go before its body is destroyed. */
	void ReleasePalmSpring();

private:
	UFUNCTION()
	void OnEffectorHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

	/** What a thing in the hand meets (effectors.hand.strike_held). */
	UFUNCTION()
	void OnHeldHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

	/** Starts and stops listening to the thing in the hand, and reads how it moves as a step begins. */
	void UpdateHeldThing();
	/** Holds and turns the thing in the hand for a blow (Share of effectors.hand.strike_hold_scale), or as usual again. */
	void SetHeldStrength(bool bBlow);

	const FSandboxWorldSpring& ActiveSpring() const { return bPalmActive ? PalmSpring : Spring; }
	FSandboxWorldSpring& ActiveSpring() { return bPalmActive ? PalmSpring : Spring; }
	FBodyInstance* ActiveBody() const;
	/** The plate's middle in the hand's own frame. */
	FVector PalmOffset() const { return FVector(Tuning.PalmForwardCm, 0.0, 0.0); }
	/** Hands the hand over from the ball to the plate or back: pose, motion, spring and mass. */
	void SwitchBody(bool bToPalm);
	/** True if the other body, put where the hand is now, would lie in something of the world or of another body. */
	bool WouldOverlap(bool bAsPalm) const;
	/** How deep the hand's shape lies in the simulated bodies that a holding hand passes, the other hand among them, cm; 0 if in none. */
	double DepthInBodiesCm() const;
	/** Whether the hand's bodies collide with simulated bodies (the character's, a prop's, the other hand). */
	void SetPassesBodies(bool bPass);
	bool MakePalmBody();
	/** Takes hold, lets go and keeps the record of a grab; once per Update, after the grip has been read. */
	void UpdateGrab(float DeltaTime, bool bGripClosed);
	/** The simulated body nearest to the hand among those within effectors.hand.grab_reach_cm of its shape; false if there is none. */
	bool FindGrabbable(UPrimitiveComponent*& OutComponent, FName& OutBone) const;

	/** What is seen of the hand: a sphere mesh without collision that rides on the body. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Visual;

	/** The open hand as it is seen: a flat plate in the hand's own frame, shown while the hand is not a fist. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PalmVisual;

	/** The open hand as a body, once the hand has opened with effectors.hand.palm_collides on. */
	UPROPERTY()
	TObjectPtr<USandboxPalmComponent> PalmBody;

	/** The visible hand (effectors.hand.mesh): the XR mannequin's hand of this side, no collision, its fingers posed by HandRig. */
	UPROPERTY()
	TObjectPtr<UPoseableMeshComponent> HandMesh;
	FSandboxHandRig HandRig;
	/** Where the mesh lies on the hand's own frame (by its bones and effectors.hand.mesh_wrist_back_cm, mesh_palm_cm). */
	FTransform HandMeshOnHand = FTransform::Identity;
	/** How far each joint of each finger is closed (the thumb first, the base joint first), 0 open to 1 a fist; it follows the grip over
	 * effectors.hand.mesh_close_s, or what a held body leaves it (effectors.hand.mesh_wrap). Read only by the mesh; -1 before the first pose. */
	double FingerCurls[5][3] = { { -1.0, -1.0, -1.0 }, { -1.0, -1.0, -1.0 }, { -1.0, -1.0, -1.0 }, { -1.0, -1.0, -1.0 }, { -1.0, -1.0, -1.0 } };
	/** The grab the fingers last told of (a log line a grab, effectors.hand.mesh_wrap). */
	bool bWrapTold = false;
	/** mesh_wrap_joints: the joints' shares worked out once the thing has come into the hand (grab_draw_s), kept while it is held. */
	double WrapKept[5][3] = {};
	bool bWrapKept = false;
	/** The hand's skin as points (decision 495): each in its bone's reference frame, with that bone (its largest weight); read from the
	 * mesh's imported model, every SkinPointStep-th vertex; empty where the model is not there. */
	TArray<FVector> SkinLocal;
	TArray<int32> SkinBone;
	/** The finger joint each point moves with (FSandboxHandRig::FingerJointOf), INDEX_NONE for the palm's. */
	TArray<int32> SkinJoint;
	/** For each finger joint (Finger * 3 + Joint), the points that tell its segment's touch: its own, past the joint it turns about. */
	TArray<int32> SkinTellers[15];
	/** Reads SkinLocal and SkinBone from the hand's mesh. */
	void ReadSkinPoints(const USkeletalMesh& Mesh);
	/** Whether a bone is one of the four fingers' joints (it moves as they close). */
	bool IsFingerBone(int32 Bone) const;
	/** How far each finger can close on the held body before it lies in it, 0 to 1 (effectors.hand.mesh_wrap; a query that reads only). */
	void WrapShares(double Wanted, double OutShares[5]) const;
	/** The same joint by joint (effectors.hand.mesh_wrap_joints): each joint's share, the base joint first. */
	void WrapJoints(double Wanted, double OutShares[5][3]) const;
	/** Loads the visible hand of this side and builds its rig, placed by mesh_wrist_back_cm and mesh_palm_cm; false, with the reason, if its
	 * mesh or a bone it needs is not there. */
	bool LoadHandRig(USkeletalMesh*& OutMesh, FString& OutError);
	/** Lays the mesh on the hand's frame with its wrist at WristOnHand (HandMeshOnHand). */
	void PlaceHandMesh(const FVector& WristOnHand);
	/** True once LoadHandRig has built HandRig. */
	bool bHandRigBuilt = false;
	/** Where a handle lies in the fist, in the hand's frame (effectors.hand.grab_handle_grip): the point and the line, toward the thumb's
	 * side; false without the hand's bones. */
	bool GripOnHand(FVector& OutPoint, FVector& OutAxis, FVector* OutPalm = nullptr) const;
	/** grab_grip_fit 2 (decision 495): the line, in the hand's frame, that a handle of HalfCm lies along in a tight grip: the four fingers
	 * posed at grab_grip_base_deg and grab_grip_middle_deg, brought together, each finger's place the circle that touches its first two
	 * segments a finger's thickness off the handle, the line through them toward the thumb's side; false without the hand's bones. */
	bool GripInFingers(double HalfCm, FVector& OutPoint, FVector& OutAxis, double& OutBaseDeg, double& OutMiddleDeg) const;
	/** grab_grip_fit 3: the line in the hand, through OutPoint along OutAxis (the hand's frame), that the five fingers close on tightest
	 * as WrapJoints closes them, a handle HalfCm thick round it, with no point of the palm's skin within it and the clearance. Kept by
	 * the handle's thickness to the millimetre (the search poses the fingers some hundred thousand times). */
	bool GripBySearch(double HalfCm, FVector& OutPoint, FVector& OutAxis, double (&OutShares)[5][3]) const;
	/** A line GripBySearch found, in the mesh's space, with how far each finger's joints close on it (shares of a fist). */
	struct FGripLine
	{
		FVector On = FVector::ZeroVector;
		FVector Way = FVector::XAxisVector;
		double Shares[5][3] = {};
	};
	mutable TMap<int32, FGripLine> GripSearchKept;
	/** Whether the thing in the fist lies on such a line, and the fingers' shares on it: the wrap is the search's. */
	bool bGripLineHeld = false;
	double GripLineShares[5][3] = {};
	/** The four fingers' base and middle angles the held thing's handle was laid for (grab_grip_fit 2), degrees; below 0 none. */
	double FitBaseDeg = -1.0;
	double FitMiddleDeg = -1.0;
	/** The box of the hand posed at Share from open to a fist (the thumb in it or not), in its own frame with the wrist at the origin, grown
	 * by mesh_fit_skin_cm. */
	void HandBox(double Share, bool bWithThumb, FBox& OutBox) const;
	/** effectors.hand.mesh_fit: the ball's radius and the plate from the mesh's bones, and the mesh laid with its fist on the ball. */
	void FitShapesToHand();
	/** The finger joints' angles with each finger at its share (0 open to 1 a fist, eased) of the way, from the effectors.hand.mesh_* angles. */
	FSandboxHandCurls CurlsAt(const double Shares[5]) const;
	/** The same with a share for each joint, the base joint first. */
	FSandboxHandCurls CurlsAtJoints(const double Shares[5][3], double ThumbOutDeg = 0.0) const;
	/** The thumb's base's open angle now, degrees: eased toward grab_grip_thumb_out_deg while the fist holds a handle on a searched line,
	 * back to 0 after, at the fingers' pace. */
	double ThumbOutNowDeg = 0.0;
	/** The share of a joint's way from OpenDeg to FistDeg that CurlsAtJoints turns to Deg (the inverse of its easing). */
	static double ShareOfDeg(double Deg, double OpenDeg, double FistDeg);
	/** Makes the visible hand's component from the mesh LoadHandRig read. */
	void MakeHandMesh(USkeletalMesh* Mesh);
	/** Puts the visible hand on whichever body is the hand now (the ball, or the plate while it is the body). */
	void AttachHandMesh();
	/** Moves the fingers toward the grip and poses them (only what is seen). */
	void UpdateHandMesh(float DeltaTime);

	FName Id;
	FSandboxEffectorTuning Tuning;
	FSandboxEffectorTarget Target;
	FSandboxWorldSpring Spring;
	FSandboxWorldSpring PalmSpring;
	/** What the hand holds, on whichever of its two bodies was the hand when the grip closed. */
	FSandboxGrabJoint Grab;
	/** For how long the hand that holds something has been too far behind its target, s. */
	double GrabSlipS = 0.0;
	/** For how long the joint of a grab has carried more than it may, s. */
	double GrabOverloadS = 0.0;
	double GrabForceN = 0.0;
	/** After a thing was taken by its handle: for how long it is still being drawn to the hand, s. */
	double GrabDrawLeftS = 0.0;
	bool bPassesBodies = false;
	double ForceShare = 1.0;
	/** A blow: how long the higher cap still lasts, s, and whether the spring has it now. */
	double StrikeLeftS = 0.0;
	bool bStrikeOn = false;
	/** The fist springs back from a blow to its target (effectors.hand.strike_return_cm): what it meets is no new blow. */
	bool bStrikeReturning = false;
	/** A blow of the thing in the hand: the thing listened to, how it moved as the step began, and the last frame it met something. */
	TWeakObjectPtr<UPrimitiveComponent> HeldThing;
	FVector HeldVelocityCmS = FVector::ZeroVector;
	FVector HeldAngularRadS = FVector::ZeroVector;
	FVector HeldComCm = FVector::ZeroVector;
	/** Decision 536: the held thing's largest inertia about the hand as it was taken, kg*m^2 (0 with nothing held). */
	double HeldTurnInertiaKgM2 = 0.0;
	/** The thing last let go of, and the frame it was let go in (GetThingLetGoWithin). */
	TWeakObjectPtr<UPrimitiveComponent> LetGoThing;
	int64 LetGoFrame = -1000;
	int64 HeldImpulseFrame = -10;
	bool bHeldBlow = false;
	/** How much of a blow's strength this one has, 0 to 1, by the speed the hand came at. */
	double StrikeShare = 0.0;
	double CapNow() const;
	double StiffnessNow() const;
	FSandboxEffectorStats Stats;
	bool bStarted = false;
	bool bFist = true;
	bool bPalmActive = false;
	/** Whether a closing grip that waits has been counted. */
	bool bGripCounted = false;
	/** What the hand touched last, and in which of its frames. */
	FName LastTouched;
	int64 LastTouchedFrame = -1;

	/** Frames counted by Update, and the frame the contact impulses in FrameImpulseNs belong to. */
	int64 Frame = 0;
	int64 ImpulseFrame = -1;
	FVector FrameImpulseNs = FVector::ZeroVector;
	/** The net contact impulse of the last completed step, N*s, world (Stats.LastFrameImpulseNs is its size). */
	FVector LastFrameImpulseNs = FVector::ZeroVector;
	double FrameDt = 0.0;
	/** Decision 521 (effectors.hand.spin_target): the target's rotation of the frame before, for its spin. */
	FQuat SpinPrevRotation = FQuat::Identity;
	bool bSpinPrev = false;
	/** Speed of the body at the last Update: at the start of the step whose contacts are reported next. */
	double StepStartSpeedCmS = 0.0;
	FVector StepStartVelocityCmS = FVector::ZeroVector;
	/** The way the fist came as its blow landed, and where it was then: the blow is carried on from there, that way. */
	FVector StrikeDirection = FVector::ZeroVector;
	FVector StrikePoint = FVector::ZeroVector;
};
